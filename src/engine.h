// engine.h - multi-threaded load generator
#pragma once
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "http_client.h"

struct TestPlan {
  std::string url = "http://localhost:8000/";
  std::string method = "GET";
  std::string body;
  std::string contentType = "application/json";
  int threads = 10;
  int rampUpSec = 0;
  int durationSec = 30;   // 0 = run until stopped
  int iterations = 0;     // per thread, 0 = unlimited
  int thinkTimeMs = 0;
  int timeoutMs = 10000;
  bool followRedirects = true;
};

struct Sample {
  double t = 0;        // seconds since test start
  int status = 0;
  double ms = 0;
  double ttfbMs = 0;
  long long bytes = 0;
  int thread = 0;
  bool ok = false;
  std::string error;
};

class LoadEngine {
public:
  LoadEngine() = default;
  ~LoadEngine();

  bool start(const TestPlan &plan, std::string &err);
  void requestStop();
  void reap();  // join worker threads once they are all done

  bool finished() const { return active_.load() == 0; }
  double elapsed() const;
  void drain(std::vector<Sample> &out);

  long long total() const { return total_.load(); }
  long long errors() const { return errors_.load(); }
  long long bytes() const { return bytes_.load(); }
  int activeThreads() const { return active_.load(); }

private:
  void worker(int index);

  TestPlan plan_;
  std::vector<std::thread> threads_;
  std::atomic<long long> total_{0};
  std::atomic<long long> errors_{0};
  std::atomic<long long> bytes_{0};
  std::atomic<int> active_{0};
  std::atomic<bool> stop_{false};
  std::chrono::steady_clock::time_point t0_{};

  mutable std::mutex mtx_;
  std::vector<Sample> queue_;
};
