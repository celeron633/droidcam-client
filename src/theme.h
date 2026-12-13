// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <QtWidgets>

// CamView palette derived from EasyTunnel's five terminal color schemes.
struct Theme {
    QString name, bg, panel, bar, border, text, muted, accent, tint, danger;
    void apply() const {
        QPalette p;
        p.setColor(QPalette::Window,QColor(bg));
        p.setColor(QPalette::Base,QColor(panel));
        p.setColor(QPalette::Button,QColor(bar));
        p.setColor(QPalette::Highlight,QColor(accent));
        p.setColor(QPalette::HighlightedText,QColor(bg));
        p.setColor(QPalette::PlaceholderText,QColor(muted));
        for (auto role : {QPalette::WindowText,QPalette::ButtonText,QPalette::Text}) {
            p.setColor(role,QColor(text));
            p.setColor(QPalette::Disabled,role,QColor(muted));
        }
        qApp->setPalette(p);
        qApp->setStyleSheet(QString(R"(
            #header {background:%3; border-bottom:1px solid %4;}
            #footer {background:%2; border-top:1px solid %4;}
            QLabel {background:transparent;color:%6;}
            #brand {font-size:16pt;font-weight:bold;color:%7;}
            #badge {color:%1;background:%6;padding:3px 8px;font-weight:bold;}
            #badge[mode="live"] {background:%7;}
            #badge[mode="error"] {background:%9;}
            #metrics {color:%7;font-weight:bold;}
            QLineEdit,QSpinBox,QComboBox,QPushButton {
                background:%2;color:%5;border:1px solid %4;padding:4px 8px;min-height:22px;
                selection-color:%1;selection-background-color:%7;
            }
            QComboBox {padding-right:22px;}
            QComboBox::drop-down {width:21px;background:%3;border-left:1px solid %4;}
            QComboBox QAbstractItemView {background:%2;color:%5;border:1px solid %4;
                selection-color:%1;selection-background-color:%7;outline:none;}
            QComboBox QAbstractItemView::item {min-height:26px;padding:0 6px;}
            QLineEdit:focus,QSpinBox:focus,QComboBox:focus,QComboBox:hover {border-color:%7;}
            QPushButton {background:%3;font-weight:bold;padding:4px 12px;}
            QPushButton#action {background:%7;color:%1;border-color:%7;}
            QPushButton#action[online="true"] {background:%9;border-color:%9;}
            QPushButton:hover,QPushButton:focus,QPushButton#action:hover {
                color:%7;border-color:%7;background:%8;}
            QPushButton[recording="true"] {background:%9;color:%1;border-color:%9;}
            QPushButton::menu-indicator {width:0;height:0;}
            QMenu {background:%2;color:%5;border:1px solid %4;padding:4px;}
            QMenu::item {padding:6px 18px 6px 28px;}
            QMenu::item:selected {background:%8;color:%7;}
            QMenu::separator {height:1px;background:%4;margin:4px;}
            QPushButton:pressed {background:%5;color:%1;}
            QCheckBox {spacing:7px;}
            QCheckBox:hover {color:%7;}
            QLineEdit:disabled,QSpinBox:disabled,QComboBox:disabled,QPushButton:disabled {
                background:%3;color:%6;border-color:%8;}
            QToolTip {color:%5;background:%2;border:1px solid %4;padding:4px;}
        )").arg(bg,panel,bar,border,text,muted,accent,tint,danger));
    }
};
inline const QList<Theme> themes{
    {"Phosphor Green","#07120f","#0a1b16","#102a21","#548669","#d3fbe3","#92bca5","#69f6a5","#15462e","#ff8787"},
    {"Amber CRT","#160f08","#21180e","#302214","#946837","#ffedcb","#d4ad79","#ffbe55","#503412","#ff8e7d"},
    {"DOS Blue","#071748","#0a205d","#102f78","#7598dc","#f2f6ff","#b3c9fa","#65f5ff","#17488e","#ff9898"},
    {"Midnight Cyan","#0a101a","#101a28","#182638","#577590","#e3effa","#9fb7ce","#60d8ff","#173e56","#ff899b"},
    {"Paper Light","#eaf0f5","#ffffff","#edf3f8","#8199af","#152a45","#506681","#135aa9","#d8ebff","#b8263a"}
};

class TerminalCombo : public QComboBox {
public:
    TerminalCombo() { setView(new QListView); }
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter painter(this);
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette().buttonText());
        painter.translate(width()-11,height()/2);
        painter.drawPolygon(QPolygon{{-5,-2},{5,-2},{0,3}});
    }
};
