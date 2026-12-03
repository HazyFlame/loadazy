# loadazy — công cụ test tải HTTP kiểu JMeter (C++ / FLTK)

Ứng dụng desktop Windows viết bằng **C++17 + FLTK 1.4**, dùng **WinHTTP** (có sẵn của Windows,
không cần thư viện mạng bên thứ ba) để bắn tải và **theo dõi quá trình test theo thời gian thực**
trên một dashboard tự vẽ.

![giao diện](docs/screenshot.png)

## Tính năng

**Cấu hình test plan**
- URL, method (GET/POST/PUT/PATCH/DELETE/HEAD), body, Content-Type, timeout
- Số thread (1–2000), ramp-up (giây), duration (giây) hoặc số iteration mỗi thread
- Think time giữa các request, tuỳ chọn follow redirect

**Theo dõi realtime (cập nhật ~7 lần/giây)**
- 6 ô KPI: tổng request, throughput (req/s), latency trung bình, p95, tỉ lệ lỗi, số thread đang chạy
- Chart **Response time**: đường trung bình (có fill) + đường max, trục tự co giãn theo p90 để
  không bị 1 spike làm "dẹt" đồ thị
- Chart **Throughput**: cột req/s theo từng giây, phần lỗi tô đỏ
- Bảng log từng request: thời điểm, thread, status (tô màu theo nhóm 2xx/3xx/4xx/5xx), latency,
  kích thước, kết quả/lỗi; cuộn bằng chuột hoặc thanh cuộn
- Thanh trạng thái: IDLE → RUNNING (kèm elapsed/tổng thời gian) → STOPPING → FINISHED

**Khác**
- Nút Stop dừng mềm (worker thoát ở ranh giới request, UI không bị treo)
- Export CSV: phần summary + toàn bộ log (tối đa 20.000 sample gần nhất)
- Chạy được từ CLI để tự động hoá/CI

## Build

Yêu cầu: MSVC (Visual Studio 2022/2026) + CMake + Ninja. FLTK được build từ source vào
`third_party/` (static, không cần cài đặt gì thêm); script tự tải FLTK 1.4.5 nếu chưa có.

```bat
scripts\build_fltk.bat   :: tải (nếu cần) + build FLTK -> third_party\fltk-build\lib\*.lib
scripts\build.bat        :: build app             -> build\loadazy.exe
```

Hai script tự set `INCLUDE`/`LIB` của MSVC + Windows SDK (không gọi `vcvars`, nên chạy được cả
trong môi trường bị hạn chế quyền). Nếu path toolchain khác, sửa biến `MSVC`/`SDK` ở đầu file.

Hoặc dùng CMake trực tiếp khi đã có môi trường VS:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Chạy

```bat
build\loadazy.exe
```

Tuỳ chọn CLI (tự điền form và bắt đầu test):

```bat
loadazy.exe --url http://127.0.0.1:8000/ --threads 20 --duration 30 --start
```

Có sẵn target demo (threaded, thêm 3–30ms latency):

```bat
python demo\server.py
```

## Logo

`logo.png` (1536×1024) được **load lúc chạy từ thư mục chứa exe**, nên thay logo không cần build
lại — chỉ cần copy file mới cạnh `loadazy.exe`. App tự cắt phần icon vuông ở giữa ảnh, tạo
2 kích thước (32px cho header, 64px cho icon taskbar/title bar). Nếu thiếu `logo.png`, app vẫn
chạy với badge mặc định.

Logo khuyến nghị: PNG nền trong suốt, icon vuông đặt giữa khung. App tự **trim viền trong suốt**
(alpha ≤ 8) để icon lấp đầy ô 32/64px, và giữ nguyên kênh alpha khi downscale nên 4 góc bo tròn
hòa vào nền header/taskbar thay vì hiện khung đen.

## Cấu trúc source

| File | Nội dung |
|---|---|
| `src/http_client.*` | HTTP client trên WinHTTP: parse URL, keep-alive, đo TTFB + tổng thời gian |
| `src/engine.*` | `LoadEngine`: sinh thread, ramp-up, duration/iteration, hàng đợi sample thread-safe |
| `src/widgets.*` | Widget tự vẽ: `KpiTile`, `SeriesChart`, `ResultTable`, `StatusPill` |
| `src/theme.h` | Palette tối + helper vẽ (rounded rect, blend màu, text) |
| `src/main.cpp` | Layout cửa sổ, form test plan, vòng lặp UI 150ms, logo, export CSV, dialog |
| `tools/` | Helper dev: chụp màn hình & click theo toạ độ (dùng để kiểm tra UI) |

## Cách hoạt động

- Mỗi thread giữ một `HttpClient` riêng (một session + connection handle WinHTTP) nên có
  keep-alive, không phải bắt tay TCP/TLS lại cho mỗi request.
- Sample được đẩy vào hàng đợi có mutex; UI drain mỗi 150ms → tính KPI, gom theo giây cho chart,
  đẩy vào bảng. Percentile tính bằng `nth_element` trên bản copy (mỗi ~450ms) để không chặn UI.
- Toàn bộ widget dashboard vẽ bằng FLTK drawing API (không dùng ảnh), nên app chỉ là 1 file exe
  ~690KB + `logo.png`, không phụ thuộc runtime ngoài.

## Giới hạn / hướng mở rộng

- Chỉ HTTP/1.1 qua WinHTTP (không có HTTP/2 tuỳ chọn, không WebSocket), chưa có assertion,
  correlation, CSV data-set, distributed test.
- Log trên bảng giữ 20.000 sample gần nhất; số liệu tổng hợp (samples/errors/avg/p95/max) luôn
  tính trên toàn bộ lần chạy.
- Có thể thêm: profile test (.json), nhiều sampler trong 1 plan, biểu đồ percentile theo thời gian,
  so sánh nhiều lần chạy.
