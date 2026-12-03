// main.cpp - loadazy: a small JMeter-like HTTP load test monitor built with FLTK
#include <FL/Fl.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Multiline_Input.H>
#include <FL/Fl_PNG_Image.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Spinner.H>
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "engine.h"
#include "theme.h"
#include "widgets.h"

// ---- layout constants (single source of truth for drawing + widget placement)
static const int PX = 16;   // left card x
static const int PY = 68;   // left card y (below header)
static const int PW = 332;  // left card width
static const int IX = 32;   // inner x
static const int IW = 300;  // inner width
static const int COL2 = IX + 160;

static const int Y_URL_LBL = 92, Y_URL = 100;
static const int Y_METHOD_LBL = 148, Y_METHOD = 156;
static const int Y_CTYPE_LBL = 200, Y_CTYPE = 208;
static const int Y_BODY_LBL = 252, Y_BODY = 260;
static const int Y_THREADS_LBL = 354, Y_THREADS = 362;
static const int Y_DUR_LBL = 406, Y_DUR = 414;
static const int Y_THINK_LBL = 458, Y_THINK = 466;
static const int Y_BTNS = 508;
static const int Y_EXPORT = 556;
static const int Y_HINT = 598;

static void lbl(const char *s, int x, int baseline) {
  fl_font(FL_HELVETICA_BOLD, 10);
  fl_color(th::muted);
  fl_draw(s, x, baseline);
}

// ---------------------------------------------------------------- branding
// logo.png is loaded from the folder that contains the executable, so the
// artwork can be swapped without rebuilding.
static Fl_RGB_Image *g_logo32 = nullptr;  // header icon (drawn 1:1)
static Fl_RGB_Image *g_logo64 = nullptr;  // window / taskbar icon

static std::string exe_dir() {
  char buf[MAX_PATH] = {0};
  DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
  if (n == 0) return ".";
  return std::filesystem::path(std::string(buf, n)).parent_path().string();
}

// box-filtered crop + downscale (Fl_Image::draw can crop or scale, not both).
// RGBA sources stay RGBA so the rounded corners blend with whatever is behind
// them (header bar, taskbar) instead of showing a black frame.
static Fl_RGB_Image *crop_scale(Fl_RGB_Image *src, int cx, int cy, int cw, int ch, int dw,
                                int dh) {
  const int sd = src->d();
  const unsigned char *data = src->array;
  const int ld = src->ld() ? src->ld() : src->w() * sd;
  const bool alpha = (sd == 4);  // FLTK: an even channel count carries alpha
  unsigned char *out = new unsigned char[(size_t)dw * dh * 4];
  for (int y = 0; y < dh; ++y) {
    int sy0 = cy + (int)((double)y * ch / dh);
    int sy1 = cy + (int)((double)(y + 1) * ch / dh);
    if (sy1 <= sy0) sy1 = sy0 + 1;
    if (sy1 > src->h()) sy1 = src->h();
    for (int x = 0; x < dw; ++x) {
      int sx0 = cx + (int)((double)x * cw / dw);
      int sx1 = cx + (int)((double)(x + 1) * cw / dw);
      if (sx1 <= sx0) sx1 = sx0 + 1;
      if (sx1 > src->w()) sx1 = src->w();
      unsigned long r = 0, g = 0, b = 0, asum = 0;
      int n = 0;
      for (int sy = sy0; sy < sy1; ++sy) {
        const unsigned char *row = (const unsigned char *)data + (size_t)sy * ld;
        for (int sx = sx0; sx < sx1; ++sx) {
          const unsigned char *p = row + (size_t)sx * sd;
          unsigned a = alpha ? p[3] : 255;
          // weight colour by alpha so transparent pixels can't darken the edge
          r += (unsigned long)p[0] * a;
          g += (unsigned long)p[1] * a;
          b += (unsigned long)p[2] * a;
          asum += a;
          ++n;
        }
      }
      unsigned char *o = out + ((size_t)y * dw + x) * 4;
      o[0] = asum ? (unsigned char)(r / asum) : 0;
      o[1] = asum ? (unsigned char)(g / asum) : 0;
      o[2] = asum ? (unsigned char)(b / asum) : 0;
      o[3] = (unsigned char)(asum / n);
    }
  }
  return new Fl_RGB_Image(out, dw, dh, 4);  // buffer intentionally kept for app lifetime
}

static void load_logo() {
  std::string path = exe_dir() + "\\logo.png";
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) return;
  Fl_PNG_Image png(path.c_str());
  if (png.w() <= 0 || png.h() <= 0) return;

  // FLTK's Fl_Image::draw(x,y,w,h) crops instead of scaling, so bake the sizes.
  // Artwork is a square icon tile floating on a transparent canvas; trim that
  // margin first so the tile fills the 32/64 px slots whatever padding the
  // source PNG carries.
  int x0 = 0, y0 = 0, x1 = png.w() - 1, y1 = png.h() - 1;
  if (png.d() == 4) {
    const int ld = png.ld() ? png.ld() : png.w() * png.d();
    const unsigned char *px = (const unsigned char *)png.array;
    int minx = png.w(), miny = png.h(), maxx = -1, maxy = -1;
    for (int y = 0; y < png.h(); ++y) {
      const unsigned char *row = px + (size_t)y * ld;
      for (int x = 0; x < png.w(); ++x) {
        if (row[(size_t)x * 4 + 3] > 8) {  // ignore the faint outer glow
          if (x < minx) minx = x;
          if (x > maxx) maxx = x;
          if (y < miny) miny = y;
          if (y > maxy) maxy = y;
        }
      }
    }
    if (maxx > minx && maxy > miny) {
      x0 = minx;
      y0 = miny;
      x1 = maxx;
      y1 = maxy;
    }
  }

  // centre a square on the trimmed bounds (the tile is slightly wider than tall)
  int side = std::min(x1 - x0 + 1, y1 - y0 + 1);
  int cx = x0 + (x1 - x0 + 1 - side) / 2;
  int cy = y0 + (y1 - y0 + 1 - side) / 2;
  g_logo32 = crop_scale(&png, cx, cy, side, side, 32, 32);
  g_logo64 = crop_scale(&png, cx, cy, side, side, 64, 64);
}

// Background painter. It is the first child of the window, so FLTK's normal
// damage handling keeps it *under* the interactive widgets (painting the
// background from the window's own draw() would erase undamaged children).
class Backdrop : public Fl_Widget {
public:
  Backdrop(int x, int y, int w, int h) : Fl_Widget(x, y, w, h) { box(FL_NO_BOX); }
  void draw() override {
    fl_rectf(x(), y(), w(), h(), th::bg);

    // header
    fl_rectf(x(), y(), w(), 56, th::header);
    fl_color(th::line);
    fl_line(x(), y() + 55, x() + w(), y() + 55);
    // brand
    if (g_logo32) {
      g_logo32->draw(x() + 17, y() + 12);
    } else {
      rrectf(x() + 18, y() + 14, 28, 28, 8, th::accent);
      fl_color(FL_WHITE);
      fl_font(FL_HELVETICA_BOLD, 13);
      fl_draw("la", x() + 18, y() + 34, 28, 20, FL_ALIGN_CENTER);
    }
    fl_font(FL_HELVETICA_BOLD, 17);
    fl_color(th::text);
    fl_draw("loadazy", x() + 58, y() + 33);
    fl_font(FL_HELVETICA, 10);
    fl_color(th::dim);
    fl_draw("HTTP load test monitor  -  C++ / FLTK", x() + 59, y() + 46);

    // test plan card + field labels
    card(PX, PY, PW, h() - PY - 16, 12);
    lbl("TARGET URL", IX, Y_URL_LBL);
    lbl("METHOD", IX, Y_METHOD_LBL);
    lbl("TIMEOUT (MS)", COL2, Y_METHOD_LBL);
    lbl("CONTENT-TYPE", IX, Y_CTYPE_LBL);
    lbl("REQUEST BODY", IX, Y_BODY_LBL);
    lbl("THREADS", IX, Y_THREADS_LBL);
    lbl("RAMP-UP (S)", COL2, Y_THREADS_LBL);
    lbl("DURATION (S)", IX, Y_DUR_LBL);
    lbl("ITERATIONS / THREAD", COL2, Y_DUR_LBL);
    lbl("THINK TIME (MS)", IX, Y_THINK_LBL);

    fl_font(FL_HELVETICA, 10);
    fl_color(th::dim);
    fl_draw("Duration 0 = run until Stop. Iterations 0 = unlimited.\n"
            "Each worker keeps one keep-alive connection and streams a sample per request.",
            IX, Y_HINT, IW, 46, FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP);
  }
};

// Small themed modal used instead of fl_message (which is unthemed and can be
// placed partly off-screen).
class InfoDialog : public Fl_Window {
public:
  InfoDialog(const char *title, const std::string &msg) : Fl_Window(520, 200, title) {
    border(0);  // no native caption: the dialog paints its own dark chrome
    box(FL_NO_BOX);
    color(th::bg);
    msg_ = msg;
    begin();
    Fl_Button *ok = new Fl_Button(520 - 24 - 90, 200 - 24 - 30, 90, 30, "Close");
    ok->box(FL_FLAT_BOX);
    ok->color(th::accent);
    ok->labelcolor(FL_WHITE);
    ok->labelfont(FL_HELVETICA_BOLD);
    ok->labelsize(11);
    ok->clear_visible_focus();
    ok->callback([](Fl_Widget *, void *v) { ((Fl_Window *)v)->hide(); }, this);
    end();
  }
  int handle(int e) override {
    if (e == FL_KEYDOWN && Fl::event_key() == FL_Escape) {
      hide();
      return 1;
    }
    return Fl_Window::handle(e);
  }
  void draw() override {
    card(0, 0, w(), h(), 12);
    fl_font(FL_HELVETICA_BOLD, 13);
    fl_color(th::text);
    fl_draw(label(), 22, 36);
    fl_font(FL_HELVETICA, 11);
    fl_color(th::muted);
    fl_draw(msg_.c_str(), 22, 54, w() - 44, h() - 100, FL_ALIGN_TOP_LEFT | FL_ALIGN_WRAP);
    Fl_Window::draw();
  }

private:
  std::string msg_;
};

static void show_info(Fl_Window *parent, const char *title, const std::string &msg) {
  InfoDialog dlg(title, msg);
  dlg.set_modal();
  dlg.resize(parent->x() + (parent->w() - 520) / 2, parent->y() + (parent->h() - 200) / 2, 520,
             200);
  dlg.show();
  while (dlg.visible()) Fl::wait();
}

class App : public Fl_Double_Window {
public:
  App();
  void resize(int x, int y, int w, int h) override;
  void configureFromCli(const std::string &url, int threads, int duration, bool autostart);

private:
  // test plan inputs
  Fl_Input *url_ = nullptr;
  Fl_Choice *method_ = nullptr;
  Fl_Input *ctype_ = nullptr;
  Fl_Multiline_Input *body_ = nullptr;
  Fl_Spinner *threads_ = nullptr, *ramp_ = nullptr, *dur_ = nullptr;
  Fl_Spinner *iters_ = nullptr, *think_ = nullptr, *timeout_ = nullptr;
  Fl_Check_Button *redirect_ = nullptr;
  Fl_Button *start_ = nullptr, *stop_ = nullptr, *export_ = nullptr;

  // dashboard
  Backdrop *back_ = nullptr;
  StatusPill *pill_ = nullptr;
  KpiTile *kpi_[6] = {nullptr};
  SeriesChart *latChart_ = nullptr, *thrChart_ = nullptr;
  ResultTable *table_ = nullptr;

  // runtime state
  LoadEngine engine_;
  std::vector<SecBucket> buckets_;
  std::vector<double> lat_;
  long long samples_ = 0, errs_ = 0, bytesTotal_ = 0;
  double sumMs_ = 0, maxMs_ = 0, p95_ = 0, rps_ = 0;
  double prevTotal_ = 0, lastTick_ = 0;
  int pctCounter_ = 0;
  int planDuration_ = 0;
  bool running_ = false, ticking_ = false;

  static void onStart(Fl_Widget *, void *v) { ((App *)v)->startTest(); }
  static void onStop(Fl_Widget *, void *v) { ((App *)v)->stopTest(); }
  static void onExport(Fl_Widget *, void *v) { ((App *)v)->exportCsv(); }
  static void onTick(void *v) { ((App *)v)->tick(); }

  void startTest();
  void stopTest();
  void exportCsv();
  void tick();
  void updateKpis();
  void resetStats();
};

App::App() : Fl_Double_Window(1220, 800, "loadazy - HTTP Load Test Monitor") {
  box(FL_NO_BOX);
  color(th::bg);
  size_range(1040, 720);
  if (g_logo64) icon(g_logo64);  // taskbar / title bar icon from logo.png

  back_ = new Backdrop(0, 0, w(), h());

  // ---- inputs ------------------------------------------------------------
  url_ = new Fl_Input(IX, Y_URL, IW, 26, "");
  url_->value("http://localhost:8000/");
  url_->box(FL_DOWN_BOX);
  url_->color(th::input);
  url_->textcolor(th::text);
  url_->textsize(12);
  url_->selection_color(th::accent);

  method_ = new Fl_Choice(IX, Y_METHOD, 140, 26, "");
  method_->add("GET|POST|PUT|PATCH|DELETE|HEAD");
  method_->value(0);
  method_->box(FL_DOWN_BOX);
  method_->color(th::input);
  method_->textcolor(th::text);
  method_->textsize(12);
  method_->selection_color(th::accent);

  timeout_ = new Fl_Spinner(COL2, Y_METHOD, 140, 26, "");
  timeout_->type(FL_INT_INPUT);
  timeout_->range(100, 600000);
  timeout_->step(500);
  timeout_->value(10000);
  timeout_->box(FL_DOWN_BOX);
  timeout_->color(th::input);
  timeout_->textcolor(th::text);
  timeout_->textsize(12);
  timeout_->selection_color(th::accent);

  ctype_ = new Fl_Input(IX, Y_CTYPE, IW, 26, "");
  ctype_->value("application/json");
  ctype_->box(FL_DOWN_BOX);
  ctype_->color(th::input);
  ctype_->textcolor(th::text);
  ctype_->textsize(12);
  ctype_->selection_color(th::accent);

  body_ = new Fl_Multiline_Input(IX, Y_BODY, IW, 76, "");
  body_->box(FL_DOWN_BOX);
  body_->color(th::input);
  body_->textcolor(th::text);
  body_->textsize(12);
  body_->selection_color(th::accent);

  auto mkSpin = [&](int x, int y, int w, double lo, double hi, double step, double val) {
    Fl_Spinner *s = new Fl_Spinner(x, y, w, 26, "");
    s->type(FL_INT_INPUT);
    s->range(lo, hi);
    s->step(step);
    s->value(val);
    s->box(FL_DOWN_BOX);
    s->color(th::input);
    s->textcolor(th::text);
    s->textsize(12);
    s->selection_color(th::accent);
    return s;
  };
  threads_ = mkSpin(IX, Y_THREADS, 140, 1, 2000, 1, 10);
  ramp_ = mkSpin(COL2, Y_THREADS, 140, 0, 3600, 1, 0);
  dur_ = mkSpin(IX, Y_DUR, 140, 0, 86400, 5, 30);
  iters_ = mkSpin(COL2, Y_DUR, 140, 0, 1000000, 10, 0);
  think_ = mkSpin(IX, Y_THINK, 140, 0, 60000, 50, 0);

  redirect_ = new Fl_Check_Button(COL2 - 6, Y_THINK, 160, 26, "Follow redirects");
  redirect_->value(1);
  redirect_->labelsize(11);
  redirect_->labelcolor(th::text);
  redirect_->selection_color(th::accent);
  redirect_->color(th::input);

  start_ = new Fl_Button(IX, Y_BTNS, 144, 34, "Start test");
  start_->box(FL_FLAT_BOX);
  start_->color(th::accent);
  start_->labelcolor(FL_WHITE);
  start_->labelfont(FL_HELVETICA_BOLD);
  start_->labelsize(12);
  start_->clear_visible_focus();
  start_->callback(onStart, this);

  stop_ = new Fl_Button(IX + 156, Y_BTNS, 144, 34, "Stop");
  stop_->box(FL_FLAT_BOX);
  stop_->color(th::panel2);
  stop_->labelcolor(th::text);
  stop_->labelfont(FL_HELVETICA_BOLD);
  stop_->labelsize(12);
  stop_->clear_visible_focus();
  stop_->deactivate();
  stop_->callback(onStop, this);

  export_ = new Fl_Button(IX, Y_EXPORT, IW, 30, "Export results to CSV");
  export_->box(FL_FLAT_BOX);
  export_->color(th::panel2);
  export_->labelcolor(th::text);
  export_->labelfont(FL_HELVETICA);
  export_->labelsize(11);
  export_->clear_visible_focus();
  export_->callback(onExport, this);

  // ---- dashboard ---------------------------------------------------------
  pill_ = new StatusPill(w() - 16 - 170, 14, 170, 30);

  kpi_[0] = new KpiTile(0, 0, 10, 10, "SAMPLES", th::accent);
  kpi_[1] = new KpiTile(0, 0, 10, 10, "THROUGHPUT", th::green);
  kpi_[2] = new KpiTile(0, 0, 10, 10, "AVG LATENCY", th::accent);
  kpi_[3] = new KpiTile(0, 0, 10, 10, "P95 LATENCY", th::purple);
  kpi_[4] = new KpiTile(0, 0, 10, 10, "ERROR RATE", th::red);
  kpi_[5] = new KpiTile(0, 0, 10, 10, "ACTIVE THREADS", th::amber);

  latChart_ = new SeriesChart(0, 0, 10, 10, SeriesChart::Latency, &buckets_);
  thrChart_ = new SeriesChart(0, 0, 10, 10, SeriesChart::Throughput, &buckets_);
  table_ = new ResultTable(0, 0, 10, 10);

  for (int i = 0; i < 6; ++i) kpi_[i]->set("-", "");
  updateKpis();

  resize(x(), y(), w(), h());
  end();
}

void App::configureFromCli(const std::string &url, int threads, int duration, bool autostart) {
  if (!url.empty()) url_->value(url.c_str());
  if (threads > 0) threads_->value(threads);
  if (duration > 0) dur_->value(duration);
  if (autostart)
    Fl::add_timeout(0.5, [](void *p) { ((App *)p)->startTest(); }, this);
}

void App::resize(int X, int Y, int W, int H) {
  Fl_Double_Window::resize(X, Y, W, H);
  if (!url_) return;
  back_->resize(0, 0, W, H);

  url_->resize(IX, Y_URL, IW, 26);
  method_->resize(IX, Y_METHOD, 140, 26);
  timeout_->resize(COL2, Y_METHOD, 140, 26);
  ctype_->resize(IX, Y_CTYPE, IW, 26);
  body_->resize(IX, Y_BODY, IW, 76);
  threads_->resize(IX, Y_THREADS, 140, 26);
  ramp_->resize(COL2, Y_THREADS, 140, 26);
  dur_->resize(IX, Y_DUR, 140, 26);
  iters_->resize(COL2, Y_DUR, 140, 26);
  think_->resize(IX, Y_THINK, 140, 26);
  redirect_->resize(COL2 - 6, Y_THINK, 160, 26);
  start_->resize(IX, Y_BTNS, 144, 34);
  stop_->resize(IX + 156, Y_BTNS, 144, 34);
  export_->resize(IX, Y_EXPORT, IW, 30);

  int rx = PX + PW + 16, rw = W - rx - 16;
  int ky = PY, kh = 86, gap = 10;
  int tw = (rw - 5 * gap) / 6;
  for (int i = 0; i < 6; ++i) kpi_[i]->resize(rx + i * (tw + gap), ky, tw, kh);

  int thrH = 124, tableH = 210;
  int chartH = (H - PY - 16) - (kh + gap + thrH + gap + tableH + gap);
  if (chartH < 130) chartH = 130;
  int c1y = ky + kh + gap;
  latChart_->resize(rx, c1y, rw, chartH);
  thrChart_->resize(rx, c1y + chartH + gap, rw, thrH);
  int ty = c1y + chartH + gap + thrH + gap;
  table_->resize(rx, ty, rw, std::max(80, H - 16 - ty));

  pill_->resize(W - 16 - 170, 14, 170, 30);
}

void App::resetStats() {
  samples_ = errs_ = bytesTotal_ = 0;
  sumMs_ = maxMs_ = p95_ = rps_ = 0;
  prevTotal_ = lastTick_ = 0;
  pctCounter_ = 0;
  lat_.clear();
  buckets_.clear();
  table_->clear();
  updateKpis();
  latChart_->redraw();
  thrChart_->redraw();
}

void App::startTest() {
  if (running_) return;

  TestPlan p;
  p.url = url_->value();
  p.method = method_->text() ? method_->text() : "GET";
  p.body = body_->value();
  p.contentType = ctype_->value();
  p.threads = (int)threads_->value();
  p.rampUpSec = (int)ramp_->value();
  p.durationSec = (int)dur_->value();
  p.iterations = (int)iters_->value();
  p.thinkTimeMs = (int)think_->value();
  p.timeoutMs = (int)timeout_->value();
  p.followRedirects = redirect_->value() != 0;

  std::string err;
  if (!engine_.start(p, err)) {
    show_info(this, "Cannot start the test", err);
    return;
  }

  resetStats();
  planDuration_ = p.durationSec;
  running_ = true;
  start_->deactivate();
  stop_->activate();
  pill_->set("RUNNING", th::green);
  if (!ticking_) {
    ticking_ = true;
    Fl::add_timeout(0.15, onTick, this);
  }
}

void App::stopTest() {
  if (!running_) return;
  engine_.requestStop();
  pill_->set("STOPPING", th::amber);
}

void App::updateKpis() {
  char b[64];
  double avg = samples_ ? sumMs_ / (double)samples_ : 0.0;

  std::snprintf(b, sizeof(b), "%lld", samples_);
  kpi_[0]->set(b, "total requests");
  std::snprintf(b, sizeof(b), "%.1f", rps_);
  kpi_[1]->set(b, "requests / second");
  std::snprintf(b, sizeof(b), "%.0f", avg);
  kpi_[2]->set(b, "milliseconds");
  std::snprintf(b, sizeof(b), "%.0f", p95_);
  kpi_[3]->set(b, "milliseconds");
  std::snprintf(b, sizeof(b), "%.2f", samples_ ? 100.0 * (double)errs_ / (double)samples_ : 0.0);
  kpi_[4]->set(b, "percent");
  std::snprintf(b, sizeof(b), "%d", engine_.activeThreads());
  kpi_[5]->set(b, running_ ? "workers busy" : "idle");
}

void App::tick() {
  std::vector<Sample> in;
  engine_.drain(in);

  for (const Sample &s : in) {
    ++samples_;
    bytesTotal_ += s.bytes;
    sumMs_ += s.ms;
    if (s.ms > maxMs_) maxMs_ = s.ms;
    if (!s.ok) ++errs_;

    int sec = (int)std::floor(s.t);
    if (sec < 0) sec = 0;
    if ((int)buckets_.size() <= sec) buckets_.resize((size_t)sec + 1);
    SecBucket &b = buckets_[(size_t)sec];
    b.sec = sec;
    ++b.count;
    b.sumMs += s.ms;
    if (s.ms > b.maxMs) b.maxMs = s.ms;
    if (!s.ok) ++b.errors;

    if (lat_.size() < 100000) lat_.push_back(s.ms);
    table_->add(s);
  }

  double now = engine_.elapsed();
  if (lastTick_ == 0) {
    lastTick_ = now;
    prevTotal_ = (double)samples_;
  }
  double dt = now - lastTick_;
  if (dt >= 0.2) {
    double inst = (double)(samples_ - (long long)prevTotal_) / dt;
    rps_ = (rps_ <= 0.0) ? inst : rps_ * 0.55 + inst * 0.45;
    prevTotal_ = (double)samples_;
    lastTick_ = now;
  }

  if (++pctCounter_ % 3 == 0 && !lat_.empty()) {
    std::vector<double> tmp = lat_;
    size_t k = (size_t)(0.95 * (double)(tmp.size() - 1));
    std::nth_element(tmp.begin(), tmp.begin() + k, tmp.end());
    p95_ = tmp[k];
  }

  updateKpis();
  latChart_->redraw();
  thrChart_->redraw();

  if (running_ && engine_.finished()) {
    // final flush so nothing is lost
    std::vector<Sample> tail;
    engine_.drain(tail);
    for (const Sample &s : tail) {
      ++samples_;
      sumMs_ += s.ms;
      if (!s.ok) ++errs_;
      table_->add(s);
    }
    engine_.reap();
    running_ = false;
    start_->activate();
    stop_->deactivate();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "FINISHED  %.0fs", engine_.elapsed());
    pill_->set(buf, th::accent);
    updateKpis();
  } else if (running_) {
    char buf[64];
    if (planDuration_ > 0)
      std::snprintf(buf, sizeof(buf), "RUNNING  %.0f / %ds", engine_.elapsed(), planDuration_);
    else
      std::snprintf(buf, sizeof(buf), "RUNNING  %.0fs", engine_.elapsed());
    pill_->set(buf, th::green);
  }

  if (running_)
    Fl::repeat_timeout(0.15, onTick, this);
  else
    ticking_ = false;
}

void App::exportCsv() {
  if (table_->rows().empty()) {
    show_info(this, "Export results", "No samples to export yet - run a test first.");
    return;
  }
  std::time_t now = std::time(nullptr);
  std::tm tm{};
  localtime_s(&tm, &now);
  char name[128];
  std::strftime(name, sizeof(name), "loadazy-%Y%m%d-%H%M%S.csv", &tm);

  std::error_code ec;
  std::filesystem::path path = std::filesystem::absolute(name, ec);

  std::ofstream f(path, std::ios::binary);
  if (!f) {
    show_info(this, "Export results", "Cannot write to:\n" + path.string());
    return;
  }
  double avg = samples_ ? sumMs_ / (double)samples_ : 0.0;
  f << "# loadazy load test result\n";
  f << "# url," << url_->value() << "\n";
  f << "# method," << (method_->text() ? method_->text() : "GET") << "\n";
  f << "# threads," << (int)threads_->value() << "\n";
  f << "# samples," << samples_ << "\n";
  f << "# errors," << errs_ << "\n";
  f << "# avg_ms," << avg << "\n";
  f << "# p95_ms," << p95_ << "\n";
  f << "# max_ms," << maxMs_ << "\n";
  f << "# bytes," << bytesTotal_ << "\n";
  f << "# rows_exported," << (long long)table_->rows().size() << "\n";
  f << "index,time_s,thread,status,latency_ms,ttfb_ms,bytes,result\n";

  const std::deque<Sample> &rows = table_->rows();
  int n = (int)rows.size();
  for (int i = n - 1; i >= 0; --i) {
    const Sample &s = rows[(size_t)i];
    f << (n - i) << ',' << s.t << ',' << s.thread << ',' << s.status << ',' << s.ms << ','
      << s.ttfbMs << ',' << s.bytes << ',';
    if (s.ok)
      f << "OK";
    else
      f << (s.error.empty() ? "FAILED" : s.error);
    f << '\n';
  }
  f.close();
  char msg[1024];
  std::snprintf(msg, sizeof(msg), "Saved %d samples to:\n%s%s", n,
                path.string().c_str(),
                (n < samples_)
                    ? "\n(the table keeps the latest samples only - the totals above cover the whole run)"
                    : "");
  show_info(this, "Export results", msg);
}

// Optional CLI: loadazy.exe --url http://host/path --threads 20 --duration 30 --start
int main(int argc, char **argv) {
  std::string cliUrl;
  int cliThreads = 0, cliDuration = 0;
  bool cliStart = false;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&](std::string &out) {
      if (i + 1 < argc) out = argv[++i];
    };
    if (a == "--url") {
      next(cliUrl);
    } else if (a == "--threads") {
      std::string v;
      next(v);
      cliThreads = std::atoi(v.c_str());
    } else if (a == "--duration") {
      std::string v;
      next(v);
      cliDuration = std::atoi(v.c_str());
    } else if (a == "--start") {
      cliStart = true;
    }
  }

  Fl::scheme("gtk+");
  Fl::background(20, 22, 26);
  Fl::background2(37, 41, 50);
  Fl::foreground(231, 235, 243);
  Fl::set_color(FL_SELECTION_COLOR, 76, 141, 255);

  load_logo();

  App app;
  app.show();
  app.configureFromCli(cliUrl, cliThreads, cliDuration, cliStart);
  return Fl::run();
}
