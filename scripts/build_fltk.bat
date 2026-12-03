@echo off
setlocal
set "MSVC=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.51.36231"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"
set "PATH=%MSVC%\bin\Hostx64\x64;%SDK%\bin\%SDKVER%\x64;C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "INCLUDE=%MSVC%\include;%SDK%\Include\%SDKVER%\ucrt;%SDK%\Include\%SDKVER%\um;%SDK%\Include\%SDKVER%\shared;%SDK%\Include\%SDKVER%\winrt"
set "LIB=%MSVC%\lib\x64;%SDK%\Lib\%SDKVER%\ucrt\x64;%SDK%\Lib\%SDKVER%\um\x64"

cd /d "%~dp0..\third_party"

rem --- fetch FLTK source on a clean checkout ------------------------------
if not exist fltk-1.4.5 (
  echo Downloading FLTK 1.4.5 source...
  curl -L -o fltk.tar.gz "https://github.com/fltk/fltk/releases/download/release-1.4.5/fltk-1.4.5-source.tar.gz"
  if errorlevel 1 exit /b 1
  tar xzf fltk.tar.gz
  if errorlevel 1 exit /b 1
  del fltk.tar.gz
)

if exist fltk-build rmdir /s /q fltk-build

cmake -S fltk-1.4.5 -B fltk-build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl ^
  -DFLTK_BUILD_SHARED_LIBS=OFF ^
  -DFLTK_BUILD_TEST=OFF ^
  -DFLTK_BUILD_EXAMPLES=OFF ^
  -DFLTK_BUILD_FLUID=OFF ^
  -DFLTK_BUILD_FLUTTER=OFF ^
  -DFLTK_BUILD_FORMS=OFF ^
  -DFLTK_BUILD_GL=OFF ^
  -DFLTK_BUILD_GL_MODULE=OFF
if errorlevel 1 exit /b 1

rem fltk_images is required for Fl_PNG_Image (logo.png)
cmake --build fltk-build --target fltk fltk_images
if errorlevel 1 exit /b 1
echo FLTK_BUILD_OK
