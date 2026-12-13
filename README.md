# <img src="res/CamView.svg" width="36" alt=""> CamView

**在 Windows 上直接预览手机的 DroidCam 画面。** 在同一局域网内输入手机 IP 和端口即可连接，无需安装 OBS、虚拟摄像头驱动或后台服务。客户端以普通用户权限运行。

CamView 是独立开发的非官方客户端，使用 C++17 和 Qt 6。支持预览、截图和本地录像。仅接收视频，不接收音频，也不向其他应用提供系统摄像头。

![CamView 实时预览，Midnight Cyan 主题，1280 × 720 MJPEG](docs/screenshots/preview.png)

*截图中的分形图案来自本机发送的测试视频流。连接手机时，请使用 DroidCam 显示的地址。*

## 下载 Windows x64 版

打开 [GitHub Actions · Windows x64](https://github.com/celeron633/droidcam-client/actions/workflows/windows.yml)，选择一次成功的构建，在页面底部的 **Artifacts** 中下载 **CamView-Windows-x64**。登录 GitHub 后可以下载，构建产物保留 30 天。解压整个 ZIP，再运行 `CamView.exe`。

推送代码、提交 Pull Request 或手动运行工作流都会触发构建。工作流使用 Windows Server 2022、Qt 6.8.3 和 MSVC，验证截图、录像及三种视频编码后才上传程序。

## 快速开始

1. 在手机上打开 DroidCam，让手机和电脑接入互通的局域网。iPhone 需要允许应用访问本地网络，使用时请保持应用在前台。
2. 运行 `CamView.exe`。如果从源码开始，请先按下方的[编译说明](#从源码编译)生成 `dist` 目录。
3. 填写手机显示的 IP 和端口（默认 `4747`），首次连接建议选 **1280×720、H.264**。
4. 点击 **连接**。左上角显示 `LIVE` 后，底栏会显示实际解码分辨率、编码和帧率。更换设备或视频参数前先断开。

| 连接设置 · Phosphor Green | 切换配置 · Paper Light |
| :---: | :---: |
| [![连接设置](docs/screenshots/connection.png)](docs/screenshots/connection.png) | [![切换配置](docs/screenshots/profiles.png)](docs/screenshots/profiles.png) |

## 日常使用

- **截图**　点击「截图」或按 `F8` 保存当前原始帧为 PNG，默认目录为「图片」下的 `CamView`。点击「文件」可打开或更改目录。截图不含控件，不受镜像影响。

- **录像**　点击「录像」或按 `F9` 开始或停止，默认保存在「视频」下的 `CamView`。点击「文件」可打开或更改目录。录像为无声 H.264 MP4，需要带 `libx264` 的 FFmpeg。红色 REC 计时、镜像和窗口控件不会写入视频。断线、分辨率变化或退出时自动结束录像，重连后需要手动重新开始。高分辨率录制时，编码速度不足可能导致丢帧。
- **保存配置**　按 `Ctrl+S` 或点击「保存」，为 IP、端口、分辨率、编码、镜像和自动重连选项命名。断开后从顶部下拉框切换。修改参数会切回「自定义」，保存为同名配置时会提示确认覆盖。
- **全屏与镜像**　双击画面或按 `F11` 切换全屏，按 `Esc` 退出。镜像只影响本地显示。
- **自动重连**　勾选后，掉线时每隔 3 秒重试。点击「断开」停止重试。
- **主题**　点击右上角调色板「主题」按钮，可选 Phosphor Green、Amber CRT、DOS Blue、Midnight Cyan 和 Paper Light。主题和上次使用的参数会自动保留。

### 视频与网络

| 编码 | 最高可选分辨率 | 解码方式 |
| --- | --- | --- |
| H.264 / AVC | 3840×2160 | FFmpeg |
| H.265 / HEVC | 3840×2160 | FFmpeg |
| MJPEG | 1920×1080 | Qt JPEG 插件 |

实际分辨率、编码和帧率取决于手机及 DroidCam 版本。已在 iPhone 上验证 H.264 720p 预览，三种编码均有本机回环测试。

客户端使用 DroidCam v5 视频协议，主动向指定地址建立 TCP 连接，不监听入站端口。视频未加密，请在可信局域网内使用。偏好和命名配置存储在当前用户的注册表项 `HKEY_CURRENT_USER\Software\CamView\CamView`。

## 从源码编译

使用 Windows x64、带 C++ 桌面开发工具和 Windows SDK 的 Visual Studio、CMake 3.22+、Ninja 和 Qt 6 的 MSVC x64 套件。Qt 6.8 或更高版本，已在本地验证 Qt 6.10.3，需包含 Widgets、Network 和 JPEG 图像插件。

在 **x64 Native Tools Command Prompt for VS** 中进入项目根目录，按实际安装位置修改以下路径。

```bat
set "QTDIR=C:\Qt\6.10.3\msvc2022_64"
set "FFMPEG_EXE=C:\ffmpeg\bin\ffmpeg.exe"
build.cmd
dist\CamView.exe
```

- 脚本通过 CMake 和 Ninja 编译 Release 版本，再用 `windeployqt` 部署 Qt 组件。移动客户端时请保留整个 `dist` 目录。脚本会尝试从 Visual Studio 复制 MSVC x64 运行库。
- 未指定 `FFMPEG_EXE` 时，脚本尝试使用 Python 包 `imageio-ffmpeg` 提供的程序。没有 `ffmpeg.exe` 时只能使用 MJPEG 预览和截图，不能录像。
- 图标已包含在源码中。仅在修改 `res/CamView.svg` 后才需要安装 Node.js 和 `sharp`，运行 `node tools/icon.cjs` 重新生成多尺寸 ICO。

## 测试与诊断

编译后运行下列命令。回环测试不需要手机，要求 Python 3 和带有 `mjpeg`、`libx264`、`libx265` 编码器的 FFmpeg。

```bat
python tests/test_stream.py
```

可以从命令行直接连接，也可以无窗口检查视频流。将示例地址换成手机 IP。编码参数为 `avc`、`hevc` 或 `jpg`。

```bat
dist\CamView.exe --connect 192.0.2.10 4747 avc 1280x720
dist\CamView.exe --probe 192.0.2.10 4747 avc 1280x720 > probe.log
```

`--probe` 输出四组解码统计后退出，成功时退出码为 0，不修改已保存的偏好。

| 现象 | 建议 |
| --- | --- |
| 连接被拒绝或立即断开 | 检查端口、手机应用是否在前台，以及是否有其他客户端占用。 |
| 连接超时 | 检查手机的本地网络权限，以及路由器是否启用了客户端隔离。 |
| 已收到数据但没有画面 | 尝试降低分辨率或切换到 MJPEG，检查 `ffmpeg.exe` 是否与客户端在同一目录。 |

### 本地运行截图和录像测试

在项目根目录打开 cmd，配置 Qt 和 FFmpeg 后执行以下命令。测试使用临时目录，验证 PNG 像素、MP4 正常停止和退出时的保存，以及录像回放。

```bat
build.cmd -DCAMVIEW_TESTS=ON
set "PATH=%CD%\dist;%PATH%"
build\check_capture.exe dist\ffmpeg.exe
```

## 项目结构

| 目录 | 内容 |
| --- | --- |
| `src/` | Qt 界面、视频接收、主题与截图录像 |
| `res/` | 应用图标、调色板 SVG 和 Windows 资源 |
| `tests/` | 视频流和文件保存测试 |
| `tools/` | 图标生成脚本 |
| `docs/screenshots/` | 界面截图 |

## 致谢与许可

视频请求和帧格式参考 DEV47APPS 的 [DroidCam OBS Plugin](https://github.com/dev47apps/droidcam-obs-plugin)。终端风格界面与配色参考 EasyTunnel GUI。

CamView 源代码采用 [GNU General Public License v2.0](LICENSE)（`GPL-2.0-only`）。Qt 和 FFmpeg 是独立的第三方组件，各自适用其发行版本的许可。
