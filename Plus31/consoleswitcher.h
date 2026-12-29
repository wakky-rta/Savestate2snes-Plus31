// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30. Add PC preferences to the tab corner.
// 2026-12-28. Use the original USB pane without the ROM patcher or key writes.
// Based on Savestate2snes, Copyright (C) 2017 Sylvain "Skarsnik" Colinet.
#pragma once
#include "ui_usb2snesstatut.h"
#include <QTabWidget>
#include <QSpinBox>
#include <QFileInfo>

class ConsoleSwitcher final : public QWidget {
public:
    Ui::USB2SnesStatut usb;
    QPushButton *scan, *diag, *options;
    QSpinBox *port;
    explicit ConsoleSwitcher(QWidget *parent=nullptr):QWidget(parent) {
        auto layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        auto tabs=new QTabWidget;
        layout->addWidget(tabs);
        options=new QPushButton("設定…",tabs);
        options->setObjectName("optionsButton");
        options->setToolTip("セーブ・ロード前の確認と起動時の直接操作を設定します。");
        tabs->setCornerWidget(options,Qt::TopRightCorner);
        auto page=new QWidget;
        usb.setupUi(page);
        tabs->addTab(page,"USB2Snes");
        usb.horizontalLayout_4->setContentsMargins(6,4,6,4);
        usb.statusPushButton->setIconSize(QSize(46,46));
        usb.romPatchedLabel->setMinimumWidth(usb.romPatchedLabel->fontMetrics().horizontalAdvance("Super FX  Menu OFF")+3);
        usb.groupBox->setTitle("USB2snes status   /   SD2SNES+ 3.1");
        usb.romNameLabel->setTextFormat(Qt::PlainText);
        usb.romNameLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        usb.romNameLabel->setMinimumWidth(64);
        usb.horizontalLayout_2->removeItem(usb.horizontalSpacer_2);
        delete usb.horizontalSpacer_2;
        port=new QSpinBox;
        port->setObjectName("port");
        port->setToolTip("QUsb2Snes  /  127.0.0.1");
        port->setRange(1,65535);
        port->setValue(23074);
        usb.horizontalLayout_2->addWidget(port);
        scan=usb.patchROMpushButton;
        scan->setEnabled(true);
        scan->setText("接続確認");
        scan->setToolTip("実機のゲームと4番の状態を再確認します。設定の変更は行いません。");
        diag=new QPushButton("診断ログ");
        usb.horizontalLayout->addWidget(diag);
        usb.statusPushButton->setToolTip("接続状況を再確認");
        usb.shortcutLabel->setEnabled(true);
        usb.shortcutLabel->setWordWrap(true);
        reset();
    }
    void light(const QString &color) {
        usb.statusPushButton->setIcon(QIcon(":/status button "+color+".png"));
    }
    void reset() {
        usb.romNameLabel->setText("None");
        usb.romNameLabel->setToolTip({});
        usb.romPatchedLabel->setText("Not connected");
        usb.shortcutLabel->setText("ゲームを起動して「接続確認」を押してください。");
        light("red");
    }
};
