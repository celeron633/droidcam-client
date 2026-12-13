// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <QtCore>
#include <QImage>
#include <functional>

class Capture : public QObject {
    static QString destination(const QString &folder, const QString &suffix) {
        if (folder.isEmpty() || !QDir().mkpath(folder)) return {};
        auto stamp=QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz");
        return QDir(folder).filePath("CamView_"+stamp+suffix);
    }
public:
    std::function<void(QString,QString,bool)> result;
    void snapshot(const QImage &image,const QString &folder) {
        if (image.isNull()) return;
        auto file=destination(folder,".png");
        QSaveFile out(file);
        if (file.isEmpty() || QFileInfo::exists(file) || !out.open(QIODevice::WriteOnly)
            || !image.save(&out,"PNG") || !out.commit())
            return result("截图失败",folder+"\n"+out.errorString(),false);
        result("截图已保存",file,true);
    }
};
