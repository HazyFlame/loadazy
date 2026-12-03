// widgets.cpp - custom drawn dashboard widgets
#include "widgets.h"

#include <FL/Fl_Scrollbar.H>
#include <FL/fl_draw.H>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "theme.h"

static void txt(const char *s, int x, int ycenter, int size, bool bold, Fl_Color c) {
  fl_font(bold ? FL_HELVETICA_BOLD : FL_HELVETICA, size);
  fl_color(c);
  fl_draw(s, x, ycenter + (int)(size * 0.36));
}

static int txtw(const char *s, int size, bool bold) {
  fl_font(bold ? FL_HELVETICA_BOLD : FL_HELVETICA, size);
  return (int)fl_width(s);
}

// smallest "nice" step >= v (1, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10 x 10^k)
static double nice_step(double v) {
  if (v <= 1e-9) return 1.0;
  double e = std::pow(10.0, std::floor(std::log10(v)));
  double f = v / e;
  double nf;
  if (f <= 1.0) nf = 1.0;
  else if (f <= 1.5) nf = 1.5;
  else if (f <= 2.0) nf = 2.0;
  else if (f <= 2.5) nf = 2.5;
  else if (f <= 3.0) nf = 3.0;
  else if (f <= 4.0) nf = 4.0;
  else if (f <= 5.0) nf = 5.0;
  else if (f <= 6.0) nf = 6.0;
  else if (f <= 8.0) nf = 8.0;
  else nf = 10.0;
  return nf * e;
}

static std::string fmt_size(long long b) {
  char buf[32];
  if (b < 1024)
    std::snprintf(buf, sizeof(buf), "%lld B", b);
  else if (b < 1024 * 1024)
    std::snprintf(buf, sizeof(buf), "%.1f KB", b / 1024.0);
  else
    std::snprintf(buf, sizeof(buf), "%.1f MB", b / 1048576.0);
  return buf;
}

static Fl_Color status_color(int code) {
  if (code == 0) return th::red;
  if (code < 300) return th::green;
  if (code < 400) return th::accent;
  if (code < 500) return th::amber;
  return th::red;
}

// ---------------------------------------------------------------- KpiTile
KpiTile::KpiTile(int x, int y, int w, int h, const char *label, Fl_Color accent)
    : Fl_Widget(x, y, w, h), label_(label), accent_(accent) {}

void KpiTile::set(const std::string &value, const std::string &sub) {
  if (value == value_ && sub == sub_) return;
  value_ = value;
  sub_ = sub;
  redraw();
}

void KpiTile::draw() {
  card(x(), y(), w(), h(), 10);
  rrectf(x() + 1, y() + 12, 3, h() - 24, 2, accent_);
  txt(label_.c_str(), x() + 16, y() + 20, 10, true, th::muted);
  txt(value_.c_str(), x() + 16, y() + h() / 2 + 8, 23, true, th::text);
  txt(sub_.c_str(), x() + 16, y() + h() - 15, 10, false, th::dim);
}

// -------------------------------------------------------------- StatusPill
StatusPill::StatusPill(int x, int y, int w, int h) : Fl_Widget(x, y, w, h), c_(th::dim) {}

void StatusPill::set(const std::string &text, Fl_Color c) {
  if (text == text_ && c == c_) return;
  text_ = text;
  c_ = c;
  redraw();
}

void StatusPill::draw() {
  rrectf(x(), y(), w(), h(), h() / 2, blend(c_, th::panel, 0.82));
  rrectf(x() + 1, y() + 1, w() - 2, h() - 2, h() / 2 - 1, blend(c_, th::bg, 0.86));
  fl_color(c_);
  fl_pie(x() + 12, y() + h() / 2 - 4, 8, 8, 0, 360);
  txt(text_.c_str(), x() + 26, y() + h() / 2, 11, true, c_);
}

// ------------------------------------------------------------- SeriesChart
SeriesChart::SeriesChart(int x, int y, int w, int h, Mode mode, const std::vector<SecBucket> *data)
    : Fl_Widget(x, y, w, h), mode_(mode), data_(data) {}

void SeriesChart::draw() {
  card(x(), y(), w(), h(), 10);
  const bool lat = (mode_ == Latency);
  txt(lat ? "RESPONSE TIME (ms)" : "THROUGHPUT (req/s)", x() + 14, y() + 15, 10, true, th::muted);

  // legend (top right)
  int lx = x() + w() - 14;
  if (lat) {
    lx -= txtw("max", 10, false) + 18;
    txt("max", lx, y() + 15, 10, false, th::purple);
    fl_color(th::purple);
    fl_rectf(lx - 10, y() + 11, 7, 2);
    lx -= txtw("avg", 10, false) + 22;
    txt("avg", lx, y() + 15, 10, false, th::accent);
    fl_color(th::accent);
    fl_rectf(lx - 10, y() + 11, 7, 2);
  } else {
    lx -= txtw("errors", 10, false) + 18;
    txt("errors", lx, y() + 15, 10, false, th::red);
    fl_color(th::red);
    fl_rectf(lx - 10, y() + 11, 7, 7);
    lx -= txtw("ok", 10, false) + 22;
    txt("ok", lx, y() + 15, 10, false, th::green);
    fl_color(th::green);
    fl_rectf(lx - 10, y() + 11, 7, 7);
  }

  int px = x() + 54, py = y() + 30, pw = w() - 70, ph = h() - 56;
  if (pw < 24 || ph < 24) return;

  if (!data_ || data_->empty()) {
    txt("waiting for samples...", px + 6, py + ph / 2, 11, false, th::dim);
    return;
  }

  int cap = std::max(20, pw / 8);
  int total = (int)data_->size();
  int first = std::max(0, total - cap);
  int n = total - first;

  // scale: latency ignores rare outliers (90th percentile of per-second maxima)
  double peak = 0, avgPeak = 0;
  std::vector<double> maxes;
  for (int i = first; i < total; ++i) {
    const SecBucket &b = (*data_)[i];
    if (b.count <= 0) continue;
    if (lat) {
      maxes.push_back(b.maxMs);
      avgPeak = std::max(avgPeak, b.sumMs / (double)b.count);
    } else {
      peak = std::max(peak, (double)b.count);
    }
  }
  if (lat && !maxes.empty()) {
    size_t k = (size_t)(0.9 * (double)(maxes.size() - 1));
    std::nth_element(maxes.begin(), maxes.begin() + k, maxes.end());
    peak = std::max(avgPeak * 1.3, maxes[k] * 1.15);
  }
  if (peak <= 0) peak = 1;
  double step = nice_step(peak / 4.0);
  if (step < 1.0) step = 1.0;
  double maxY = step * 4.0;

  // grid + y labels
  for (int i = 0; i <= 4; ++i) {
    double v = step * i;
    int yy = py + ph - (int)((v / maxY) * ph);
    fl_color(blend(th::line, th::panel, 0.5));
    fl_line(px, yy, px + pw, yy);
    char b[24];
    std::snprintf(b, sizeof(b), "%.0f", v);
    fl_font(FL_HELVETICA, 10);
    fl_color(th::dim);
    fl_draw(b, px - 8 - (int)fl_width(b), yy + 3);
  }

  // x labels
  fl_font(FL_HELVETICA, 10);
  fl_color(th::dim);
  for (int k = 0; k < 3; ++k) {
    int idx = first + (int)((long long)(n - 1) * k / 2);
    char b[24];
    std::snprintf(b, sizeof(b), "%ds", (*data_)[idx].sec);
    int w2 = (int)fl_width(b);
    int xx = px + (n > 1 ? (int)((double)pw * (idx - first) / (n - 1)) : 0);
    if (k == 0) xx = px;
    else if (k == 2) xx = px + pw - w2;
    else xx -= w2 / 2;
    fl_draw(b, xx, py + ph + 15);
  }

  if (lat)
    drawLatency(px, py, pw, ph, maxY);
  else
    drawThroughput(px, py, pw, ph, maxY);
}

void SeriesChart::drawLatency(int px, int py, int pw, int ph, double maxY) {
  int total = (int)data_->size();
  int cap = std::max(20, pw / 8);
  int first = std::max(0, total - cap);
  int n = total - first;
  double dx = (n > 1) ? (double)pw / (n - 1) : (double)pw;

  auto yof = [&](double v) {
    if (v < 0) v = 0;
    if (v > maxY) v = maxY;
    return (double)(py + ph) - (v / maxY) * ph;
  };

  // area under the average line
  fl_color(blend(th::accent, th::panel, 0.74));
  fl_begin_polygon();
  fl_vertex((double)px, (double)(py + ph));
  double carry = 0;
  for (int i = 0; i < n; ++i) {
    const SecBucket &b = (*data_)[first + i];
    double avg = (b.count > 0) ? b.sumMs / (double)b.count : carry;
    carry = avg;
    fl_vertex(px + i * dx, yof(avg));
  }
  fl_vertex(px + (n - 1) * dx, (double)(py + ph));
  fl_end_polygon();

  // max line (thin)
  fl_line_style(FL_SOLID, 1);
  fl_color(blend(th::purple, th::panel, 0.15));
  fl_begin_line();
  carry = 0;
  for (int i = 0; i < n; ++i) {
    const SecBucket &b = (*data_)[first + i];
    double mx = (b.count > 0) ? b.maxMs : carry;
    carry = mx;
    fl_vertex(px + i * dx, yof(mx));
  }
  fl_end_line();

  // average line
  fl_line_style(FL_SOLID, 2);
  fl_color(th::accent);
  fl_begin_line();
  carry = 0;
  for (int i = 0; i < n; ++i) {
    const SecBucket &b = (*data_)[first + i];
    double avg = (b.count > 0) ? b.sumMs / (double)b.count : carry;
    carry = avg;
    fl_vertex(px + i * dx, yof(avg));
  }
  fl_end_line();
  fl_line_style(0);
}

void SeriesChart::drawThroughput(int px, int py, int pw, int ph, double maxY) {
  int total = (int)data_->size();
  int cap = std::max(20, pw / 8);
  int first = std::max(0, total - cap);
  int n = total - first;
  double step = (double)pw / (double)n;
  int bw = std::max(2, (int)step - 1);

  for (int i = 0; i < n; ++i) {
    const SecBucket &b = (*data_)[first + i];
    if (b.count == 0) continue;
    int hTot = (int)(((double)b.count / maxY) * ph);
    int hErr = (int)(((double)b.errors / maxY) * ph);
    if (hTot < 1) hTot = 1;
    if (hErr > hTot) hErr = hTot;
    int bx = px + (int)(i * step);
    fl_color(th::green);
    fl_rectf(bx, py + ph - hTot, bw, hTot - hErr);
    if (hErr > 0) {
      fl_color(th::red);
      fl_rectf(bx, py + ph - hTot, bw, hErr);
    }
  }
  fl_color(blend(th::line, th::panel, 0.5));
  fl_line(px, py + ph, px + pw, py + ph);
}

// ------------------------------------------------------------- ResultTable
static const struct {
  const char *title;
  double frac;
} COLS[] = {{"#", 0.07},     {"TIME", 0.09},   {"THD", 0.07},  {"STATUS", 0.10},
            {"LATENCY", 0.12}, {"SIZE", 0.10}, {"RESULT", 0.45}};
static const int NCOLS = 7;
static const int SB_W = 16;

ResultTable::ResultTable(int x, int y, int w, int h) : Fl_Group(x, y, w, h) {
  box(FL_NO_BOX);
  end();
}

int ResultTable::visible() const {
  int v = (h() - 2 - headH_) / rowH_;
  return v > 0 ? v : 1;
}

int ResultTable::maxTop() const {
  int n = (int)rows_.size();
  int v = visible();
  return n > v ? n - v : 0;
}

void ResultTable::clampTop() {
  int m = maxTop();
  if (top_ > m) top_ = m;
  if (top_ < 0) top_ = 0;
}

void ResultTable::add(const Sample &s) {
  rows_.push_front(s);
  if ((int)rows_.size() > maxRows_) rows_.pop_back();
  clampTop();
  redraw();  // FLTK coalesces damage flags, so this is cheap even at high rates
}

void ResultTable::clear() {
  rows_.clear();
  top_ = 0;
  dragging_ = false;
  redraw();
}

void ResultTable::resize(int x, int y, int w, int h) {
  Fl_Group::resize(x, y, w, h);
  clampTop();
}

int ResultTable::handle(int event) {
  switch (event) {
    case FL_MOUSEWHEEL: {
      int dy = Fl::event_dy();
      if (dy != 0) {
        top_ += dy * 3;
        clampTop();
        redraw();
      }
      return 1;
    }
    case FL_PUSH: {
      if (Fl::event_x() > x() + w() - SB_W - 2) {
        dragging_ = true;
        dragY_ = Fl::event_y();
        dragTop_ = top_;
        return 1;
      }
      return 1;
    }
    case FL_DRAG: {
      if (dragging_) {
        int trackY = y() + headH_ + 6;
        int trackH = h() - headH_ - 14;
        int n = (int)rows_.size(), v = visible();
        if (n > v && trackH > 12) {
          int thumbH = std::max(18, (int)((double)trackH * v / n));
          int span = std::max(1, trackH - thumbH);
          double frac = (double)(Fl::event_y() - dragY_) / (double)span;
          top_ = dragTop_ + (int)(frac * maxTop());
          clampTop();
          redraw();
        }
      }
      return 1;
    }
    case FL_RELEASE:
      dragging_ = false;
      return 1;
    default:
      break;
  }
  return Fl_Group::handle(event);
}

void ResultTable::draw() {
  card(x(), y(), w(), h(), 10);
  int px = x() + 1, py = y() + 1, pw = w() - 2;
  int cw = pw - SB_W;

  // header strip (rounded top, square bottom)
  rrectf(px, py, pw, headH_ + 12, 9, th::panel2);
  fl_rectf(px, py + headH_ - 2, pw, 12, th::panel2);
  fl_color(th::line);
  fl_line(px, py + headH_ - 1, px + pw, py + headH_ - 1);

  int xs[NCOLS + 1];
  xs[0] = px;
  double acc = 0;
  for (int c = 0; c < NCOLS; ++c) {
    acc += COLS[c].frac;
    xs[c + 1] = px + (int)(acc * cw);
  }
  for (int c = 0; c < NCOLS; ++c)
    txt(COLS[c].title, xs[c] + 8, py + headH_ / 2, 10, true, th::muted);

  int vis = visible();
  int n = (int)rows_.size();
  int cy = py + headH_;
  for (int i = 0; i < vis; ++i) {
    int idx = top_ + i;
    if (idx >= n) break;
    const Sample &s = rows_[idx];
    int ry = cy + i * rowH_;
    if (ry + rowH_ > y() + h() - 1) break;

    fl_color((idx % 2) ? th::panel : blend(th::panel2, th::panel, 0.55));
    fl_rectf(px, ry, cw, rowH_);
    fl_color(blend(th::line, th::panel, 0.55));
    fl_line(px, ry + rowH_ - 1, px + cw, ry + rowH_ - 1);

    char b0[16], b1[16], b2[16], b3[16], b4[16];
    std::snprintf(b0, sizeof(b0), "%d", n - idx);
    std::snprintf(b1, sizeof(b1), "%.2f", s.t);
    std::snprintf(b2, sizeof(b2), "%d", s.thread);
    std::snprintf(b3, sizeof(b3), "%d", s.status);
    std::snprintf(b4, sizeof(b4), "%.0f", s.ms);
    std::string size = fmt_size(s.bytes);

    int mid = ry + rowH_ / 2;
    fl_push_clip(xs[0], ry, cw, rowH_);
    txt(b0, xs[0] + 8, mid, 11, false, th::dim);
    txt(b1, xs[1] + 8, mid, 11, false, th::muted);
    txt(b2, xs[2] + 8, mid, 11, false, th::muted);
    txt(b3, xs[3] + 8, mid, 11, true, status_color(s.status));
    txt(b4, xs[4] + 8, mid, 11, false, th::text);
    txt(size.c_str(), xs[5] + 8, mid, 11, false, th::muted);
    txt(s.ok ? "OK" : (s.error.empty() ? "FAILED" : s.error.c_str()), xs[6] + 8, mid, 11, false,
        s.ok ? th::green : th::red);
    fl_pop_clip();
  }

  if (n == 0) {
    txt("no samples yet - press Start to begin the load test", px + 14, cy + 22, 11, false,
        th::dim);
  }

  // slim custom scrollbar
  if (n > vis) {
    int trackX = x() + w() - 10;
    int trackY = y() + headH_ + 6;
    int trackH = h() - headH_ - 14;
    if (trackH > 12) {
      rrectf(trackX, trackY, 5, trackH, 2, blend(th::line, th::panel, 0.3));
      int thumbH = std::max(18, (int)((double)trackH * vis / n));
      int span = trackH - thumbH;
      int mt = maxTop();
      int thumbY = trackY + (mt > 0 ? (int)((double)span * top_ / mt) : 0);
      rrectf(trackX, thumbY, 5, thumbH, 2, blend(th::accent, th::panel, 0.45));
    }
  }

  Fl_Group::draw();
}
