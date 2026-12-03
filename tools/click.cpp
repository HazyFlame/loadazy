// tools/click.cpp - click at client coordinates of a window (UI smoke test helper)
#include <windows.h>
#include <cstdio>
#include <cstdlib>

int main(int argc, char **argv) {
  if (argc < 4) {
    std::printf("usage: click <window-title> <client-x> <client-y>\n");
    return 1;
  }
  HWND hwnd = FindWindowA("FLTK", argv[1]);
  if (!hwnd) hwnd = FindWindowA(nullptr, argv[1]);
  if (!hwnd) {
    std::printf("window not found\n");
    return 2;
  }
  POINT p{atoi(argv[2]), atoi(argv[3])};
  ClientToScreen(hwnd, &p);
  SetForegroundWindow(hwnd);
  Sleep(150);
  SetCursorPos(p.x, p.y);
  Sleep(120);
  mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
  Sleep(60);
  mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
  std::printf("clicked client(%d,%d) -> screen(%ld,%ld)\n", atoi(argv[2]), atoi(argv[3]), p.x,
              p.y);
  return 0;
}
