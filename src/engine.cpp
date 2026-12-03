// engine.cpp - worker threads + sample queue
#include "engine.h"

#include <algorithm>
#include <cmath>

using Clock = std::chrono::steady_clock;

LoadEngine::~LoadEngine() {
  requestStop();
  for (auto &t : threads_)
    if (t.joinable()) t.join();
}

bool LoadEngine::start(const TestPlan &plan, std::string &err) {
  if (!finished()) {
    err = "a test is already running";
    return false;
  }
  UrlParts u;
  if (!parse_url(plan.url, u, err)) return false;
  if (plan.threads < 1 || plan.threads > 2000) {
    err = "threads must be between 1 and 2000";
    return false;
  }
  if (plan.durationSec <= 0 && plan.iterations <= 0) {
    err = "set a duration or an iteration count";
    return false;
  }

  reap();
  plan_ = plan;
  {
    std::lock_guard<std::mutex> lk(mtx_);
    queue_.clear();
  }
  total_ = 0;
  errors_ = 0;
  bytes_ = 0;
  stop_ = false;
  active_ = plan_.threads;
  t0_ = Clock::now();

  threads_.reserve((size_t)plan_.threads);
  for (int i = 0; i < plan_.threads; ++i)
    threads_.emplace_back(&LoadEngine::worker, this, i);
  return true;
}

void LoadEngine::requestStop() {
  stop_ = true;
}

void LoadEngine::reap() {
  if (!finished()) return;
  for (auto &t : threads_)
    if (t.joinable()) t.join();
  threads_.clear();
}

double LoadEngine::elapsed() const {
  if (t0_.time_since_epoch().count() == 0) return 0.0;
  return std::chrono::duration<double>(Clock::now() - t0_).count();
}

void LoadEngine::drain(std::vector<Sample> &out) {
  std::vector<Sample> tmp;
  {
    std::lock_guard<std::mutex> lk(mtx_);
    if (queue_.empty()) return;
    tmp.swap(queue_);
  }
  out.insert(out.end(), std::make_move_iterator(tmp.begin()), std::make_move_iterator(tmp.end()));
}

void LoadEngine::worker(int index) {
  HttpClient client;
  client.open(plan_.timeoutMs);

  // ramp-up: spread thread starts evenly over rampUpSec
  if (plan_.rampUpSec > 0 && plan_.threads > 0) {
    double delay = (double)plan_.rampUpSec * (double)index / (double)plan_.threads;
    auto startAt = t0_ + std::chrono::microseconds((long long)(delay * 1e6));
    while (!stop_.load()) {
      if (Clock::now() >= startAt) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  }

  int iter = 0;
  while (!stop_.load()) {
    if (plan_.durationSec > 0 && elapsed() >= (double)plan_.durationSec) break;
    if (plan_.iterations > 0 && iter >= plan_.iterations) break;

    HttpResult r = client.request(plan_.method, plan_.url, plan_.body, plan_.contentType,
                                  plan_.timeoutMs, plan_.followRedirects);

    Sample s;
    s.t = elapsed();
    s.status = r.status;
    s.ms = r.totalMs;
    s.ttfbMs = r.ttfbMs;
    s.bytes = r.bytes;
    s.thread = index;
    s.ok = r.ok && r.status >= 200 && r.status < 400;
    if (!s.ok) s.error = r.ok ? ("HTTP " + std::to_string(r.status)) : r.error;

    {
      std::lock_guard<std::mutex> lk(mtx_);
      if (queue_.size() < 200000) queue_.push_back(std::move(s));
    }
    total_++;
    if (!s.ok) errors_++;
    bytes_ += r.bytes;
    ++iter;

    if (plan_.thinkTimeMs > 0 && !stop_.load()) {
      int slept = 0;
      while (slept < plan_.thinkTimeMs && !stop_.load()) {
        int chunk = std::min(25, plan_.thinkTimeMs - slept);
        std::this_thread::sleep_for(std::chrono::milliseconds(chunk));
        slept += chunk;
      }
    }
  }

  client.close();
  --active_;
}
