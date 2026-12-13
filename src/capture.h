// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <QtCore>
#include <QImage>
#include <functional>

// The encoder receives decoded frames so recording can begin between keyframes.
// Its wall clock preserves the timeline even when the preview drops frames.
class Capture : public QObject {
    QProcess encoder;
    QElapsedTimer elapsed;
    QSize size;
    QString path;
    bool finishing=false;
    QByteArray errors;

    static QString destination(const QString &folder, const QString &suffix) {
        if (folder.isEmpty() || !QDir().mkpath(folder)) return {};
        auto stamp=QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
        return QDir(folder).filePath("CamView_"+stamp+suffix);
    }
    void complete(bool ok) {
        if (!busy()) return;
        auto file=path;
        path.clear();
        finishing=false;
        if (ok && QFileInfo(file).size()>0) {
            result("录像已保存",file,true);
        } else {
            errors+=encoder.readAllStandardError();
            result("录像失败",file+"\n"+QString::fromUtf8(errors.right(500)),false);
        }
    }
public:
    std::function<void(QString,QString,bool)> result;
    bool busy() const { return !path.isEmpty(); }
    bool recording() const { return busy() && !finishing; }
    QString duration() const {
        auto secs=elapsed.elapsed()/1000;
        return QString("%1:%2").arg(secs/60,2,10,QChar('0')).arg(secs%60,2,10,QChar('0'));
    }
    Capture() {
        connect(&encoder,&QProcess::readyReadStandardError,this,[this] {
            errors=(errors+encoder.readAllStandardError()).right(1024);
        });
        connect(&encoder,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e) {
            if (e==QProcess::FailedToStart) {
                errors=encoder.errorString().toUtf8();
                complete(false);
            }
        });
        connect(&encoder,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status) {
            complete(finishing && code==0 && status==QProcess::NormalExit);
        });
    }
    void snapshot(const QImage &image,const QString &folder) {
        if (image.isNull()) return;
        auto file=destination(folder,".png");
        QSaveFile out(file);
        if (file.isEmpty() || QFileInfo::exists(file) || !out.open(QIODevice::WriteOnly)
            || !image.save(&out,"PNG") || !out.commit())
            return result("截图失败",folder+"\n"+out.errorString(),false);
        result("截图已保存",file,true);
    }
    void start(const QImage &image,const QString &folder,const QString &exe) {
        if (busy() || image.isNull()) return;
        if (!QFileInfo::exists(exe)) return result("缺少 FFmpeg",exe,false);
        path=destination(folder,".mp4");
        if (path.isEmpty()) return result("无法创建目录",folder,false);
        errors.clear();
        size=image.size();
        elapsed.start();
        encoder.start(exe,{"-nostdin","-hide_banner","-loglevel","error","-n",
            "-f","rawvideo","-pixel_format","bgra","-video_size",
            QString("%1x%2").arg(size.width()).arg(size.height()),
            "-framerate","30","-use_wallclock_as_timestamps","1","-i","pipe:0",
            "-an","-vf","pad=ceil(iw/2)*2:ceil(ih/2)*2","-c:v","libx264",
            "-preset","veryfast","-bf","0","-crf","19","-pix_fmt","yuv420p","-fps_mode","vfr",
            "-movflags","+frag_keyframe+empty_moov","-g","60",path});
        append(image);
    }
    void append(const QImage &image) {
        if (!recording()) return;
        if (image.size()!=size) return stop();
        // Limit queued raw data to roughly two frames on slow machines.
        if (encoder.bytesToWrite()>qint64(size.width())*size.height()*4) return;
        const QImage pixels=image.convertToFormat(QImage::Format_RGB32);
        if (pixels.isNull() || encoder.write(reinterpret_cast<const char*>(pixels.constBits()),
                                            pixels.sizeInBytes())<0) stop();
    }
    void stop() {
        if (!recording()) return;
        finishing=true;
        encoder.closeWriteChannel();
    }
    void finish() {
        stop();
        if (busy() && !encoder.waitForFinished(15000) && busy()) {
            encoder.kill();
            encoder.waitForFinished();
        }
    }
};
