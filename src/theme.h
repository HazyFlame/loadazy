// theme.h - dark palette + small drawing helpers shared by all custom widgets
#pragma once
#include <FL/Fl.H>
#include <FL/fl_draw.H>

inline Fl_Color hexc(unsigned v) {
  return fl_rgb_color((uchar)((v >> 16) & 0xFF), (uchar)((v >> 8) & 0xFF), (uchar)(v & 0xFF));
}

namespace th {
inline const Fl_Color bg     = hexc(0x14161A);
inline const Fl_Color header = hexc(0x191C22);
inline const Fl_Color panel  = hexc(0x1D2027);
inline const Fl_Color panel2 = hexc(0x252932);
inline const Fl_Color input  = hexc(0x272C36);
inline const Fl_Color line   = hexc(0x2E3441);
inline const Fl_Color text   = hexc(0xE7EBF3);
inline const Fl_Color muted  = hexc(0x8B94A7);
inline const Fl_Color dim    = hexc(0x5D6577);
inline const Fl_Color accent = hexc(0x4C8DFF);
inline const Fl_Color green  = hexc(0x3DDC97);
inline const Fl_Color amber  = hexc(0xFFB020);
inline const Fl_Color red    = hexc(0xFF5D5D);
inline const Fl_Color purple = hexc(0xA98BFA);
} // namespace th

inline Fl_Color blend(Fl_Color a, Fl_Color b, double t) {
  uchar ar, ag, ab, br, bg, bb;
  Fl::get_color(a, ar, ag, ab);
  Fl::get_color(b, br, bg, bb);
  return fl_rgb_color((uchar)(ar + (br - ar) * t), (uchar)(ag + (bg - ag) * t),
                      (uchar)(ab + (bb - ab) * t));
}

// filled rounded rectangle (works without fl_rounded_rectf)
inline void rrectf(int x, int y, int w, int h, int r, Fl_Color c) {
  if (w <= 0 || h <= 0) return;
  if (r > h / 2) r = h / 2;
  if (r > w / 2) r = w / 2;
  fl_color(c);
  fl_rectf(x + r, y, w - 2 * r, h);
  fl_rectf(x, y + r, r, h - 2 * r);
  fl_rectf(x + w - r, y + r, r, h - 2 * r);
  if (r > 0) {
    fl_pie(x, y, 2 * r, 2 * r, 90, 180);
    fl_pie(x + w - 2 * r, y, 2 * r, 2 * r, 0, 90);
    fl_pie(x, y + h - 2 * r, 2 * r, 2 * r, 180, 270);
    fl_pie(x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 270, 360);
  }
}

// rounded card: 1px border + fill
inline void card(int x, int y, int w, int h, int r = 10) {
  rrectf(x, y, w, h, r, th::line);
  rrectf(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, th::panel);
}

inline void text_at(const char *s, int x, int y, int w, int h, Fl_Color c, int size,
                    bool bold = false, Fl_Align a = FL_ALIGN_LEFT | FL_ALIGN_INSIDE) {
  fl_font(bold ? FL_HELVETICA_BOLD : FL_HELVETICA, size);
  fl_color(c);
  fl_draw(s, x, y, w, h, a);
}
