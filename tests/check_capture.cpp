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
    return 0;
}
