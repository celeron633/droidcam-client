// SPDX-License-Identifier: GPL-2.0-only
// Wire format from DEV47APPS/droidcam-obs-plugin, source.cc and plugin_properties.h.
#pragma once
#include <QtNetwork/QTcpSocket>
#include <QtNetwork/QHostAddress>
#include <QtCore/QProcess>
#include <QtCore/QTimer>
#include <QtCore/QCoreApplication>
#include <QtCore/QtEndian>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QtCore/QBuffer>
#include <functional>

class Stream : public QObject {
    QTcpSocket socket;
    QProcess decoder;
    QTimer watchdog;
    QByteArray input, config, images;
    QString format;
    bool stopped = false;
    bool receivedData = false;
    bool decoded = false;

    void fail(QString reason) {
        if (stopped) return;
        stop();
        error(reason);
    }

    void showFrame(QImage image) {
        if (image.isNull()) return fail("视频帧解码失败，请尝试其他编码");
        decoded = true;
        watchdog.start(8000);
        frame(std::move(image));
    }

    // BMP frames carry their own dimensions, including when the phone scales video.
    void readImages() {
        images += decoder.readAllStandardOutput();
        qsizetype offset = 0;
        QImage last;
        while (images.size() - offset >= 6) {
            const char *p = images.constData() + offset;
            const auto n = qFromLittleEndian<quint32>(p + 2);
            if (p[0] != 'B' || p[1] != 'M' || n < 54 || n > 40*1024*1024)
                return fail("解码器输出格式错误");
            if (images.size() - offset < n) break;
            last = QImage::fromData(reinterpret_cast<const uchar*>(p), int(n), "BMP");
            offset += n;
        }
        if (offset) {
            images.remove(0,offset);
            showFrame(std::move(last));
        }
    }

    void receive() {
        receivedData = true;
        input += socket.readAll();
        QByteArray jpeg;
        while (input.size() >= 12) {
            if (input.startsWith("HTTP/")) return fail("收到 HTTP 响应，请确认 DroidCam 版本和端口");
            const auto pts = qFromBigEndian<quint64>(input.constData());
            const auto n = qFromBigEndian<quint32>(input.constData()+8);
            if (!n || n > 16*1024*1024)
                return fail("无效的视频数据，请核对端口或切换编码");
            if (pts == UINT64_MAX && (n > 1024 || !config.isEmpty()))
                return fail("视频配置包异常");
            if (input.size() < 12+n) break;
            if (pts == UINT64_MAX) {
                config = input.mid(12,n);
            } else {
                config.append(input.constData()+12,n);
                if (format == "jpg") jpeg = std::move(config);
                else if (decoder.bytesToWrite() > 16*1024*1024 || decoder.write(config) < 0)
                    return fail("解码器积压，请降低分辨率");
                config.clear();
            }
            input.remove(0,12+n);
        }
        if (!jpeg.isEmpty()) {
            QBuffer buf(&jpeg);
            buf.open(QIODevice::ReadOnly);
            QImageReader reader(&buf,"JPEG");
            auto size = reader.size();
            if (!size.isValid() || size.width()>4096 || size.height()>4096)
                return fail("MJPEG 数据异常，请尝试 H.264");
            showFrame(reader.read());
        }
    }

public:
    static QString executable() { return QCoreApplication::applicationDirPath()+"/ffmpeg.exe"; }
    std::function<void(QImage)> frame;
    std::function<void(QString)> error;
    std::function<void()> connected;
    explicit Stream(QObject *parent) : QObject(parent) {}
    ~Stream() override { stop(); }
    void stop() {
        stopped = true;
        watchdog.stop();
        socket.abort();
        if (decoder.state()!=QProcess::NotRunning) decoder.kill();
    }
    void start(QHostAddress address, quint16 port, QString res, QString codec) {
        format = codec;
        socket.setReadBufferSize(2*1024*1024);
        connect(&watchdog,&QTimer::timeout,this,[this] {
            if (socket.state()!=QAbstractSocket::ConnectedState)
                fail("连接超时，请检查 IP 和局域网");
            else if (!receivedData) fail("手机已连接但未发送数据，请保持应用在前台");
            else if (!decoded) fail("已收到数据但未解出画面，请切换编码");
            else fail("视频流中断，请检查手机和网络");
        });
        connect(&socket,&QTcpSocket::errorOccurred,this,[this](auto code) {
            if (code==QAbstractSocket::RemoteHostClosedError) fail("手机已断开连接");
            else if (code==QAbstractSocket::ConnectionRefusedError) fail("连接被拒绝，请确认应用已打开并检查端口");
            else fail(socket.errorString());
        });
        connect(&socket,&QTcpSocket::readyRead,this,&Stream::receive);
        connect(&socket,&QTcpSocket::connected,this,[this,res] {
            if (format!="jpg") {
                connect(&decoder,&QProcess::readyReadStandardOutput,this,&Stream::readImages);
                connect(&decoder,&QProcess::errorOccurred,this,[this] (auto) {
                    fail("FFmpeg 无法运行，请检查文件或使用 MJPEG");
                });
                connect(&decoder,&QProcess::finished,this,[this] {
                    fail("解码器已退出，请切换编码重试");
                });
                decoder.setStandardErrorFile(QProcess::nullDevice());
                decoder.start(executable(),{"-hide_banner","-loglevel","error","-nostdin",
                    "-probesize","32","-analyzeduration","0","-flags","low_delay",
                    "-threads","2","-f",format=="avc"?"h264":"hevc","-i","pipe:0",
                    "-an","-fps_mode","passthrough","-c:v","bmp","-pix_fmt","bgr24",
                    "-f","image2pipe","pipe:1"});
            }
            if (stopped) return;
            // Wi-Fi has no forwarded USB port. The request ends at the trailing slash.
            socket.write(QString("GET /v5/video/%1/%2/port/0/os/win10.0.%3/obs//client/100/hdr/0/nonce/5912/")
                .arg(format,res,QSysInfo::kernelVersion().section('.',2,2)).toLatin1());
            watchdog.start(12000);
            connected();
        });
        watchdog.start(6000);
        socket.connectToHost(address,port);
    }
};
