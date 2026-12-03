// tools/shot.cpp - tiny GDI screen/window grabber (BMP out), used to verify the UI
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

static void save_bmp(const char *out, int x, int y, int w, int h) {
  HDC screen = GetDC(NULL);
  HDC mem = CreateCompatibleDC(screen);
  HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
  HGDIOBJ old = SelectObject(mem, bmp);
  BitBlt(mem, 0, 0, w, h, screen, x, y, SRCCOPY);

  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = w;
  bi.bmiHeader.biHeight = -h;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 24;
  bi.bmiHeader.biCompression = BI_RGB;

  int rowBytes = ((w * 3 + 3) / 4) * 4;
  std::vector<unsigned char> pixels((size_t)rowBytes * h);
  GetDIBits(mem, bmp, 0, (UINT)h, pixels.data(), &bi, DIB_RGB_COLORS);

  BITMAPFILEHEADER fh{};
  BITMAPINFOHEADER ih = bi.bmiHeader;
  ih.biSizeImage = (DWORD)pixels.size();
  fh.bfType = 0x4D42;
  fh.bfOffBits = sizeof(fh) + sizeof(ih);
  fh.bfSize = fh.bfOffBits + (DWORD)pixels.size();

  FILE *f = nullptr;
  if (fopen_s(&f, out, "wb") == 0 && f) {
    fwrite(&fh, sizeof(fh), 1, f);
    fwrite(&ih, sizeof(ih), 1, f);
    fwrite(pixels.data(), 1, pixels.size(), f);
    fclose(f);
    std::printf("saved %s (%dx%d)\n", out, w, h);
  }

  SelectObject(mem, old);
  DeleteObject(bmp);
  DeleteDC(mem);
  ReleaseDC(NULL, screen);
}

int main(int argc, char **argv) {
  const char *out = (argc > 1) ? argv[1] : "shot.bmp";
  const char *title = (argc > 2) ? argv[2] : nullptr;

  HDC dc = GetDC(NULL);
  int dpi = GetDeviceCaps(dc, LOGPIXELSX);
  ReleaseDC(NULL, dc);
  std::printf("screen %dx%d dpi=%d\n", GetSystemMetrics(SM_CXSCREEN),
              GetSystemMetrics(SM_CYSCREEN), dpi);

  if (title) {
    HWND hwnd = FindWindowA("FLTK", title);
    if (!hwnd) hwnd = FindWindowA(nullptr, title);
    if (!hwnd) {
      std::printf("window not found: %s\n", title);
      return 3;
    }
    RECT r{};
    GetWindowRect(hwnd, &r);
    std::printf("window rect %ld,%ld %ldx%ld\n", r.left, r.top, r.right - r.left,
                r.bottom - r.top);
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
    Sleep(500);
    GetWindowRect(hwnd, &r);
    if (argc >= 7) {  // optional crop: x y w h (relative to the window)
      int cx = atoi(argv[3]), cy = atoi(argv[4]);
      int cw = atoi(argv[5]), ch = atoi(argv[6]);
      save_bmp(out, r.left + cx, r.top + cy, cw, ch);
    } else {
      save_bmp(out, r.left, r.top, r.right - r.left, r.bottom - r.top);
    }
    return 0;
  }

  save_bmp(out, GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
           GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN));
  return 0;
}
