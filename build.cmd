@echo off
setlocal
cd /d "%~dp0"
if not defined QTDIR set "QTDIR=D:\Qt\6.10.3\msvc2022_64"
if not defined VSCMD_VER call "C:\Program Files\Microsoft Visual Studio\18\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
set "PATH=%QTDIR%\bin;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" || exit /b 1
cmake --build build || exit /b 1
if not exist dist mkdir dist
copy /y build\CamView.exe dist\ || exit /b 1
windeployqt --release --no-translations --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler dist\CamView.exe || exit /b 1
if not defined FFMPEG_EXE for /f "delims=" %%i in ('python -c "import imageio_ffmpeg as f; print(f.get_ffmpeg_exe())"') do set "FFMPEG_EXE=%%i"
if defined FFMPEG_EXE copy /y "%FFMPEG_EXE%" dist\ffmpeg.exe
if not exist dist\ffmpeg.exe echo Only MJPEG available.
