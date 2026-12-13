// SPDX-License-Identifier: GPL-2.0-only
#include "capture.h"

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return 1;
    Capture capture;
    QString output;
    capture.result=[&](QString msg,QString file,bool ok) {
        if (!ok) qCritical()<<msg<<file;
        output=ok ? file : QString();
    };
    QImage image(641,479,QImage::Format_RGB32);
    image.fill(Qt::cyan);
    auto folder=temp.filePath("示例");
    capture.snapshot(image,folder);
    if (output.isEmpty() || QImage(output)!=image) return 2;
    if (argc!=2) return 3;
    auto ffmpeg=QFileInfo(app.arguments().at(1)).absoluteFilePath();
    for (bool disconnect : {false,true}) {
        output.clear();
        capture.start(image,folder,ffmpeg);
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed()<1200) {
            app.processEvents();
            image.fill(timer.elapsed()<550 ? Qt::red : Qt::blue);
            capture.append(image);
            QThread::msleep(35);
        }
        if (disconnect) capture.stop();
        capture.finish();
        if (capture.busy() || !output.endsWith(".mp4")) return 4;
        QProcess decoder;
        decoder.start(ffmpeg,{"-v","error","-xerror","-i",output,
            "-vf","scale=1:1","-pix_fmt","rgb24","-f","rawvideo","pipe:1"});
        if (!decoder.waitForFinished() || decoder.exitCode()!=0) return 5;
        auto bytes=decoder.readAllStandardOutput();
        qInfo()<<"Decoded video frames"<<bytes.size()/3;
        if (bytes.size()<3*15 || uchar(bytes.back())<180) return 6;
    }
    return 0;
}
