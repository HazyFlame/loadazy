// widgets.h - custom drawn dashboard widgets
#pragma once
#include <FL/Fl_Group.H>
#include <FL/Fl_Scrollbar.H>
#include <FL/Fl_Widget.H>

#include <deque>
#include <string>
#include <vector>

#include "engine.h"

// one second of aggregated samples (used by the live charts)
struct SecBucket {
  int sec = 0;
  long long count = 0;
  long long errors = 0;
  double sumMs = 0;
  double maxMs = 0;
};

class KpiTile : public Fl_Widget {
public:
  KpiTile(int x, int y, int w, int h, const char *label, Fl_Color accent);
  void set(const std::string &value, const std::string &sub);
  void draw() override;

private:
  std::string label_, value_ = "-", sub_;
  Fl_Color accent_;
};

class StatusPill : public Fl_Widget {
public:
  StatusPill(int x, int y, int w, int h);
  void set(const std::string &text, Fl_Color c);
  void draw() override;

private:
  std::string text_ = "IDLE";
  Fl_Color c_;
};

class SeriesChart : public Fl_Widget {
public:
  enum Mode { Latency, Throughput };
  SeriesChart(int x, int y, int w, int h, Mode mode, const std::vector<SecBucket> *data);
  void draw() override;

private:
  Mode mode_;
  const std::vector<SecBucket> *data_;
  void drawLatency(int px, int py, int pw, int ph, double maxY);
  void drawThroughput(int px, int py, int pw, int ph, double maxY);
};

class ResultTable : public Fl_Group {
public:
  ResultTable(int x, int y, int w, int h);
  void add(const Sample &s);
  void clear();
  const std::deque<Sample> &rows() const { return rows_; }
  void draw() override;
  void resize(int x, int y, int w, int h) override;
  int handle(int event) override;

private:
  std::deque<Sample> rows_;
  int top_ = 0;
  int rowH_ = 22;
  int headH_ = 26;
  int maxRows_ = 20000;
  bool dragging_ = false;
  int dragY_ = 0, dragTop_ = 0;
  int visible() const;
  int maxTop() const;
  void clampTop();
};
