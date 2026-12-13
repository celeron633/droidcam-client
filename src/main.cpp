// SPDX-License-Identifier: GPL-2.0-only
#include <QtWidgets>
#include "stream.h"
#include "theme.h"
#include "capture.h"

class Preview : public QWidget {
public:
    QImage picture;
    QString message;
    bool mirror = false;
    const Theme *theme=&themes.first();
    std::function<void()> toggle;
    void mouseDoubleClickEvent(QMouseEvent *) override { toggle(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), picture.isNull()?QColor(theme->bg):QColor(Qt::black));
        if (!picture.isNull()) {
            if (mirror) { p.translate(width(),0); p.scale(-1,1); }
            QSize s = picture.size().scaled(size(),Qt::KeepAspectRatio);
            QRect dst(QPoint(),s);
            dst.moveCenter(rect().center());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(dst,picture);
            return;
        }
        const auto &t=*theme;
        const int w=width(), h=height();
        p.setPen(QColor(t.tint));
        for (int y=h/2%24;y<h;y+=24)
            for (int x=w/2%24;x<w;x+=24) p.drawPoint(x,y);
        p.setPen(QColor(t.border));
        p.drawRect(rect().adjusted(0,0,-1,-1));
        for (int x : {1,-1}) for(int y : {1,-1}) {
            p.save();
            p.translate(x==1?16:w-17,y==1?16:h-17);
            p.scale(x,y);
            p.drawPolyline(QPolygon{{0,20},{0,0},{20,0}});
            p.restore();
        }
        p.translate(rect().center());
        p.setPen(QPen(QColor(t.accent),3));
        p.drawRect(-32,-58,44,32);
        p.drawPolygon(QPolygon{{20,-49},{33,-57},{33,-27},{20,-35}});
        p.fillRect(-25,-51,7,7,QColor(t.accent));
        p.setPen(QColor(t.text));
        p.setFont(QFont("Consolas",14,QFont::Bold));
        p.drawText(QRect(-w/2,-7,w,35),Qt::AlignCenter,message);
        p.setFont(QFont("Consolas",11));
        p.setPen(QColor(t.muted));
        p.drawText(QRect(-w/2,35,w,36),Qt::AlignCenter,
                   "在同一局域网内打开 DroidCam，输入手机 IP 和端口");
    }
};

class Window : public QWidget {
    QSettings settings{"CamView","CamView"};
    QWidget top, bottom;
    TerminalCombo profiles;
    QPushButton themeButton{"主题"}, snapshot{"截图"}, record{"录像"}, folders{"文件"};
    QMenu themeMenu, fileMenu;

    Capture capture;
    QTimer recTimer;
    QPushButton storeButton{"保存"}, removeButton{"删除"};
    QVariantMap saved;
    QLabel feedback;
    QTimer notice;
    bool loading=false;
    QLineEdit ip;
    QSpinBox port;
    TerminalCombo res, codec;
    QCheckBox mirror{"镜像"}, retry{"自动重连"};
    QPushButton action{"连接"}, full{"F11  全屏"};
    QLabel status, info;
    Preview preview;
    QLabel recBadge{&preview};
    Stream *stream = nullptr;
    QTimer reconnect, stats;
    QElapsedTimer elapsed;
    int frames=0;
    bool active=false, wasMax=false;
    const bool probe = qApp->arguments().contains("--probe");
    const bool test = probe || qApp->arguments().contains("--smoke");
    int samples=0;
    void report(QString line) {
        if (!probe) return;
        QFile output;
        if (output.open(stdout,QIODevice::WriteOnly)) {
            output.write(line.toUtf8()+"\n");
            output.flush();
        }
    }
    QVariantMap current() const {
        return {{"ip",ip.text().trimmed()},{"port",port.value()},
                {"resolution",res.currentText()},{"codec",codec.currentText()},
                {"mirror",mirror.isChecked()},{"retry",retry.isChecked()}};
    }
    void save() {
        if (test || loading) return;
        auto values=current();
        for (auto it=values.cbegin();it!=values.cend();++it)
            settings.setValue(it.key(),it.value());
        settings.setValue("theme",preview.theme->name);
        settings.setValue("profile",profiles.currentData().toString());
        settings.sync();
    }
    void flash(QString text) {
        feedback.setText(text);
        notice.start(2500);
    }
    void refreshProfiles(QString name) {
        QSignalBlocker block(profiles);
        profiles.clear();
        profiles.addItem("自定义",QString());
        for (const auto &key:saved.keys()) profiles.addItem(key,key);
        profiles.setCurrentIndex(qMax(0,profiles.findData(name)));
        profiles.setToolTip(Qt::convertFromPlainText(profiles.currentText()));
        removeButton.setEnabled(profiles.currentIndex()>0 && !active);
    }
    void selectProfile() {
        auto name=profiles.currentData().toString();
        removeButton.setEnabled(!name.isEmpty() && !active);
        if (name.isEmpty()) { save(); return; }
        loading=true;
        auto m=saved.value(name).toMap();
        ip.setText(m.value("ip").toString());
        port.setValue(m.value("port").toInt());
        codec.setCurrentText(m.value("codec").toString());
        res.setCurrentText(m.value("resolution").toString());
        mirror.setChecked(m.value("mirror").toBool());
        retry.setChecked(m.value("retry").toBool());
        loading=false;
        save();
    }
    void edited() {
        if (loading || test) return;
        if (profiles.currentIndex()>0 && current()!=saved.value(profiles.currentData().toString()).toMap()) {
            QSignalBlocker block(profiles);
            profiles.setCurrentIndex(0);
            removeButton.setEnabled(false);
        }
        save();
    }
    void writeProfiles(QVariantMap next, QString name) {
        settings.setValue("profiles",next);
        settings.sync();
        if (settings.status()!=QSettings::NoError)
            return flash("无法写入配置");
        saved=next;
        refreshProfiles(name);
        save();
        flash(name.isEmpty()?"已删除配置":"已保存配置");
    }
    void storeProfile() {
        if (QHostAddress(ip.text().trimmed()).isNull()) {
            ip.setFocus();
            return flash("请先填写有效 IP");
        }
        bool ok=false;
        auto name=QInputDialog::getText(this,"保存配置","配置名称（最多 24 字）",
            QLineEdit::Normal,profiles.currentData().toString(),&ok).trimmed();
        if (!ok) return;
        if (name.isEmpty() || name.size()>24 || name=="自定义") return flash("配置名称无效");
        if (saved.contains(name) && QMessageBox::question(this,"覆盖配置",
            "覆盖已有的同名配置？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        auto next=saved;
        next.insert(name,current());
        writeProfiles(next,name);
    }
    void removeProfile() {
        if (profiles.currentIndex()<1 || QMessageBox::question(this,"删除配置",
            "删除选中的配置？当前参数会保留。",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        auto next=saved;
        next.remove(profiles.currentData().toString());
        writeProfiles(next,{});
    }
    void applyTheme() {
        themeButton.setToolTip("切换主题 · "+preview.theme->name);
        QImage icon(":/theme.svg");
        if (icon.isNull()) icon.load(":/theme.png");
        auto pix=QPixmap::fromImage(icon);
        QPainter painter(&pix);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(pix.rect(),QColor(preview.theme->accent));
        painter.end();
        themeButton.setIcon(QIcon(pix));
        themeButton.setIconSize(QSize(19,19));
        preview.theme->apply();
        preview.update();
    }
    QString folder(bool video) const {
        auto base=QStandardPaths::writableLocation(video?QStandardPaths::MoviesLocation:QStandardPaths::PicturesLocation);
        if (base.isEmpty()) base=QDir::homePath();
        return settings.value(video?"videoDir":"imageDir",base+"/CamView").toString();
    }
    void updateCapture() {
        bool live=!preview.picture.isNull();
        snapshot.setEnabled(live);
        record.setEnabled(capture.recording() || (live && !capture.busy()));
        record.setText(capture.recording()?"停止":capture.busy()?"收尾中":"录像");
        record.setProperty("recording",capture.recording());
        refresh(record);
        recBadge.setVisible(capture.recording());
        if (capture.recording()) {
            recBadge.setText("REC  00:00");
            recBadge.adjustSize();
            recTimer.start(500);
        } else recTimer.stop();
    }
    void setupCapture() {
        recBadge.setStyleSheet("background:#b82540;color:white;font:bold 11pt Consolas;padding:4px 8px;");
        recBadge.move(12,12);
        recBadge.setAttribute(Qt::WA_TransparentForMouseEvents);
        connect(&recTimer,&QTimer::timeout,this,[this]{
            recBadge.setText("REC  "+capture.duration());
            recBadge.adjustSize();
        });
        capture.result=[this](QString msg,QString details,bool ok){
            updateCapture();
            feedback.setToolTip(Qt::convertFromPlainText(details));
            flash(msg);
            if (!ok) {
                auto box=new QMessageBox(QMessageBox::Warning,msg,msg,QMessageBox::Ok,this);
                box->setTextFormat(Qt::PlainText);
                box->setInformativeText(details);
                box->setAttribute(Qt::WA_DeleteOnClose);
                box->open();
            }
        };
        snapshot.setToolTip("保存当前原始画面为 PNG (F8)");
        record.setToolTip("开始或停止 MP4 录像 (F9)");
        folders.setToolTip("打开或更改保存目录");
        connect(&snapshot,&QPushButton::clicked,this,[this]{
            capture.snapshot(preview.picture,folder(false));
        });
        connect(&record,&QPushButton::clicked,this,[this]{
            if (capture.recording()) capture.stop();
            else capture.start(preview.picture,folder(true),Stream::executable());
            updateCapture();
        });
        new QShortcut(Qt::Key_F8,this,[this]{snapshot.click();});
        new QShortcut(Qt::Key_F9,this,[this]{record.click();});
        folders.setMenu(&fileMenu);
        for (bool video:{false,true}) {
            const QString type=video?"录像":"截图";
            if (video) fileMenu.addSeparator();
            fileMenu.addAction("打开"+type+"目录",this,[this,video]{
                auto dir=folder(video);
                if (!QDir().mkpath(dir) || !QDesktopServices::openUrl(QUrl::fromLocalFile(dir)))
                    flash("无法打开目录");
            });
            fileMenu.addAction("更改"+type+"目录…",this,[this,video,type]{
                auto dir=QFileDialog::getExistingDirectory(this,"选择"+type+"目录",folder(video),
                    QFileDialog::ShowDirsOnly|QFileDialog::DontUseNativeDialog);
                if (!dir.isEmpty()) {
                    settings.setValue(video?"videoDir":"imageDir",dir);
                    settings.sync();
                    flash("已更新保存目录");
                }
            });
        }
    }
    void refresh(QWidget &widget) {
        widget.style()->unpolish(&widget);
        widget.style()->polish(&widget);
        widget.update();
    }
    void state(QString label,QString msg={}) {
        status.setText(label);
        status.setProperty("mode",label=="LIVE"?"live":label=="ERROR"?"error":"idle");
        refresh(status);
        preview.message=msg;
        preview.update();
    }
    void clearStream() {
        capture.stop();
        stats.stop();
        info.setText("-- × --    -- FPS");
        if (stream) {
            stream->stop();
            stream->deleteLater();
            stream=nullptr;
        }
        preview.picture={};
        updateCapture();
        preview.update();
    }
    void setActive(bool on) {
        active=on;
        ip.setDisabled(on); port.setDisabled(on);
        res.setDisabled(on); codec.setDisabled(on);
        profiles.setDisabled(on);
        removeButton.setEnabled(!on && profiles.currentIndex()>0);
        action.setText(on?"断开":"连接");
        action.setProperty("online",on);
        refresh(action);
    }
    void stop(QString reason="等待连接") {
        reconnect.stop();
        clearStream();
        setActive(false);
        state(reason=="等待连接"?"OFFLINE":"ERROR",reason);
    }
    void start() {
        QHostAddress address(ip.text().trimmed());
        if (address.isNull() || address.isMulticast() || address == QHostAddress::Broadcast
            || address.isEqual(QHostAddress::AnyIPv4) || address.isEqual(QHostAddress::AnyIPv6)) {
            ip.setFocus();
            return stop("请输入有效的手机 IP 地址");
        }
        if (codec.currentData()!="jpg" && !QFileInfo::exists(Stream::executable()))
            return stop("缺少 ffmpeg.exe，请选择 MJPEG");
        save();
        setActive(true);
        state("CONNECTING","正在连接手机…");
        stream=new Stream(this);
        stream->connected=[this] { state("BUFFERING","等待第一帧画面…"); };
        stream->error=[this](QString why) {
            if (test) { report(why); QCoreApplication::exit(2); return; }
            if (!retry.isChecked()) return stop(why);
            clearStream();
            state("RETRY 3s",why);
            reconnect.start(3000);
        };
        stream->frame=[this](QImage image) {
            bool wasRecording=capture.recording();
            capture.append(image);
            if (wasRecording && !capture.recording()) updateCapture();
            preview.picture=std::move(image);
            preview.update();
            if (!stats.isActive()) {
                state("LIVE");
                updateCapture();
                frames=0;
                elapsed.start();
                stats.start(1000);
                updateStats();
            }
            ++frames;
            if (test && !probe && frames>=2) QCoreApplication::exit(preview.picture.size()==QSize(640,480)?0:3);
        };
        stream->start(address,quint16(port.value()),res.currentText(),codec.currentData().toString());
    }
    void updateStats() {
        auto size=preview.picture.size();
        info.setText(QString("%1 × %2    %3    %4 FPS").arg(size.width()).arg(size.height())
                     .arg(codec.currentText()).arg(qRound(frames*1000.0/qMax<qint64>(1,elapsed.restart()))));
        if (probe && frames>0) {
            report(info.text());
            if (++samples>=4) QCoreApplication::exit(0);
        }
        frames=0;
    }
    void toggleFull() {
        bool enter=!isFullScreen();
        top.setHidden(enter);
        bottom.setHidden(enter);
        if (enter) { wasMax=isMaximized(); showFullScreen(); }
        else if (wasMax) showMaximized();
        else showNormal();
    }
public:
    Window() {
        setWindowTitle("CamView  ·  DroidCam 视频客户端");
        resize(QSize(1080,748).boundedTo(screen()->availableGeometry().size()-QSize(24,64)));
        setMinimumSize(800,420);
        auto layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        layout->setSpacing(0);
        layout->addWidget(&top);
        layout->addWidget(&preview,1);
        layout->addWidget(&bottom);
        auto stack=new QVBoxLayout(&top);
        stack->setContentsMargins(0,0,0,0);
        stack->setSpacing(0);
        auto header=new QFrame;
        header->setObjectName("header");
        stack->addWidget(header);
        auto row=new QHBoxLayout(header);
        row->setContentsMargins(16,9,16,9);
        row->setSpacing(10);
        auto logo=new QLabel;
        logo->setPixmap(windowIcon().pixmap(QSize(32,32),devicePixelRatioF()));
        row->addWidget(logo);
        auto brand=new QLabel("CamView");
        brand->setObjectName("brand");
        row->addWidget(brand);
        status.setObjectName("badge");
        row->addWidget(&status,0,Qt::AlignVCenter);
        row->addStretch();
        row->addWidget(new QLabel("配置"));
        profiles.setMinimumWidth(136);
        connect(&profiles,&QComboBox::currentTextChanged,this,[this](const QString &name){
            profiles.setToolTip(Qt::convertFromPlainText(name));
        });
        profiles.setMaximumWidth(260);
        profiles.setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        profiles.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        row->addWidget(&profiles,2);
        row->addWidget(&storeButton);
        row->addWidget(&removeButton);
        row->addSpacing(8);
        themeButton.setMenu(&themeMenu);
        auto group=new QActionGroup(this);
        auto selected=settings.value("theme",themes.first().name).toString();
        for (const auto &t:themes) {
            auto item=themeMenu.addAction(t.name);
            item->setCheckable(true);
            group->addAction(item);
            if (t.name==selected) {
                item->setChecked(true);
                preview.theme=&t;
            }
            connect(item,&QAction::triggered,this,[this,choice=&t]{
                preview.theme=choice;
                applyTheme();
                save();
            });
        }
        row->addWidget(&themeButton);
        auto controls=new QHBoxLayout;
        stack->addLayout(controls);
        controls->setContentsMargins(16,13,16,13);
        controls->setSpacing(7);
        QStringList names={"手机 IP","端口","分辨率","编码"};
        QList<QWidget*> fields={&ip,&port,&res,&codec};
        for (int i=0;i<fields.size();++i) {
            if (i) controls->addSpacing(3);
            controls->addWidget(new QLabel(names[i]));
            controls->addWidget(fields[i],i==0?3:i==2?1:0);
        }
        port.setButtonSymbols(QAbstractSpinBox::NoButtons);
        port.setMinimumWidth(72);
        action.setObjectName("action");
        action.setMinimumWidth(78);
        controls->addSpacing(3);
        controls->addWidget(&action);
        ip.setPlaceholderText("例如 192.168.1.100");
        ip.setText(settings.value("ip").toString());
        ip.setMinimumWidth(158);
        port.setRange(1,65535);
        port.setValue(settings.value("port",4747).toInt());
        res.addItems({"640x480","1024x768","1280x720","1920x1080","1920x1440","2560x1440","3840x2160"});
        codec.addItem("H.264","avc");
        codec.addItem("MJPEG","jpg");
        codec.addItem("H.265","hevc");
        codec.setCurrentText(settings.value("codec",QFileInfo::exists(Stream::executable())?"H.264":"MJPEG").toString());
        res.setCurrentText(settings.value("resolution","1280x720").toString());
        auto limit=[this] {
            bool jpg=codec.currentData()=="jpg";
            if (jpg && res.currentIndex()>3) res.setCurrentIndex(3);
            for(int i=4;i<res.count();++i)
                static_cast<QStandardItemModel*>(res.model())->item(i)->setEnabled(!jpg);
        };
        connect(&codec,&QComboBox::currentIndexChanged,this,limit);
        limit();
        auto bar=new QHBoxLayout(&bottom);
        bottom.setObjectName("footer");
        bottom.setAttribute(Qt::WA_StyledBackground);
        bar->setContentsMargins(16,9,16,9);
        bar->setSpacing(9);
        info.setObjectName("metrics");
        bar->addWidget(&info);
        feedback.setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        bar->addWidget(&feedback,1);
        bar->addWidget(&retry);
        bar->addWidget(&mirror);
        bar->addWidget(&snapshot);
        bar->addWidget(&record);
        bar->addWidget(&folders);
        bar->addWidget(&full);
        setupCapture();
        retry.setChecked(settings.value("retry",false).toBool());
        preview.mirror=settings.value("mirror",false).toBool();
        mirror.setChecked(preview.mirror);
        reconnect.setSingleShot(true);
        connect(&reconnect,&QTimer::timeout,this,&Window::start);
        connect(&stats,&QTimer::timeout,this,&Window::updateStats);
        connect(&mirror,&QCheckBox::toggled,this,[this](bool on){preview.mirror=on;preview.update();});
        connect(&retry,&QCheckBox::toggled,this,[this](bool on){if (!on && reconnect.isActive()) stop();});
        connect(&action,&QPushButton::clicked,this,[this]{if(active) stop(); else start();});
        connect(&ip,&QLineEdit::returnPressed,&action,&QPushButton::click);
        connect(&full,&QPushButton::clicked,this,&Window::toggleFull);
        preview.toggle=[this]{toggleFull();};
        new QShortcut(Qt::Key_F11,this,[this]{toggleFull();});
        new QShortcut(Qt::Key_Escape,this,[this]{if(isFullScreen()) toggleFull();});
        saved=settings.value("profiles").toMap();
        refreshProfiles(settings.value("profile").toString());
        applyTheme();
        notice.setSingleShot(true);
        connect(&notice,&QTimer::timeout,&feedback,&QLabel::clear);

        connect(&profiles,&QComboBox::currentIndexChanged,this,&Window::selectProfile);
        connect(&storeButton,&QPushButton::clicked,this,&Window::storeProfile);
        connect(&removeButton,&QPushButton::clicked,this,&Window::removeProfile);
        storeButton.setToolTip("将当前参数保存为配置 (Ctrl+S)");
        new QShortcut(QKeySequence::Save,this,[this]{storeProfile();});
        connect(&ip,&QLineEdit::textEdited,this,&Window::edited);
        connect(&port,&QSpinBox::valueChanged,this,&Window::edited);
        connect(&codec,&QComboBox::currentIndexChanged,this,&Window::edited);
        connect(&res,&QComboBox::currentIndexChanged,this,&Window::edited);
        connect(&mirror,&QCheckBox::toggled,this,&Window::edited);
        connect(&retry,&QCheckBox::toggled,this,&Window::edited);
        stop();
        if (probe || qApp->arguments().contains("--connect")) {
            profiles.setCurrentIndex(0);
            ip.setText(qApp->arguments().value(2));
            port.setValue(qApp->arguments().value(3,"4747").toInt());
            codec.setCurrentIndex(qMax(0,codec.findData(qApp->arguments().value(4,"avc"))));
            res.setCurrentText(qApp->arguments().value(5,"1280x720"));
            QTimer::singleShot(0,this,&Window::start);
            if (probe) QTimer::singleShot(20000,this,[]{QCoreApplication::exit(4);});
        } else if (test) {
            ip.setText("127.0.0.1");
            port.setValue(qApp->arguments().value(2).toInt());
            codec.setCurrentIndex(codec.findData(qApp->arguments().value(3)));
            res.setCurrentIndex(0);
            QTimer::singleShot(0,this,&Window::start);
        }
    }
    void closeEvent(QCloseEvent *event) override {
        if (capture.busy()) {
            capture.finish();
            if (auto message=findChild<QMessageBox*>(); message && message->isVisible()) {
                event->ignore();
                return;
            }
        }
        QWidget::closeEvent(event);
    }
    ~Window() override { save(); clearStream(); capture.finish(); }
};

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    QFontDatabase::addApplicationFallbackFontFamily(QChar::Script_Han,"Microsoft YaHei UI");
    app.setStyle("Fusion");
    app.setFont(QFont("Consolas",11));
    app.setWindowIcon(QIcon(":/CamView.ico"));
    Window window;
    if (!app.arguments().contains("--smoke") && !app.arguments().contains("--probe")) window.show();
    return app.exec();
}
