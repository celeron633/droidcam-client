@echo off
setlocal
cd /d "%~dp0"
if not defined QTDIR if defined QT_ROOT_DIR set "QTDIR=%QT_ROOT_DIR%"
if not defined QTDIR set "QTDIR=D:\Qt\6.10.3\msvc2022_64"
if not exist "%QTDIR%\bin\windeployqt.exe" (
    echo Set QTDIR to a Qt MSVC x64 installation.
    exit /b 1
)
if defined VSCMD_VER goto ready
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 1
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT exit /b 1
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" || exit /b 1
:ready
set "PATH=%QTDIR%\bin;%PATH%"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" %* || exit /b 1
cmake --build build || exit /b 1
if not exist dist mkdir dist
copy /y build\CamView.exe dist\ || exit /b 1
windeployqt --release --no-translations --no-compiler-runtime --no-opengl-sw --no-system-d3d-compiler dist\CamView.exe || exit /b 1
if not defined FFMPEG_EXE for /f "delims=" %%i in ('python -c "import imageio_ffmpeg as f; print(f.get_ffmpeg_exe())"') do set "FFMPEG_EXE=%%i"
if defined FFMPEG_EXE (
    copy /y "%FFMPEG_EXE%" dist\ffmpeg.exe || exit /b 1
)
if not exist dist\ffmpeg.exe echo Only MJPEG preview and snapshots available.
if defined VCToolsRedistDir for /d %%d in ("%VCToolsRedistDir%\x64\Microsoft.VC*.CRT") do (
    copy /y "%%d\*.dll" dist\ || exit /b 1
)
exit /b 0
