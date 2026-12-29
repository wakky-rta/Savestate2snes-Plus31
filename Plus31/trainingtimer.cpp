// SPDX-License-Identifier: GPL-3.0-or-later
// Modified 2026-12-28 for SD2SNES+ 3.1 from Savestate2snes v0.9.1.
// Copyright (C) 2017 Sylvain "Skarsnik" Colinet
#include "trainingtimer.h"
#include "ui_trainingtimer.h"
#include <QSettings>
#include <QSignalBlocker>

static QString duration(const QElapsedTimer &clock) {
    const qint64 n=clock.isValid()?clock.elapsed()/10:0;
    return QString("%1:%2:%3").arg(n/6000,2,10,QChar('0')).arg(n/100%60,2,10,QChar('0')).arg(n%100,2,10,QChar('0'));
}
TrainingTimer::TrainingTimer(QWidget *parent) : QWidget(parent),ui(new Ui::TrainingTimer),configDialog(this) {
    ui->setupUi(this);
    ui->label_3->setText(tr("Previous interval (est.)"));
    ui->label_3->setToolTip("前回と今回のロード完了を PC が確認した時刻の間隔です。通信やスロットを戻す時間を含みます。"
                             "手動時はセーブを誤検出したり短い処理を見逃したりする場合があります。");
    ui->lastLoadClock->setToolTip(ui->label_3->toolTip());
    timer.setInterval(20);
    connect(&timer,&QTimer::timeout,this,&TrainingTimer::refresh);
    monitor.estimate=[this] { recordLoad(false); };
    monitor.memory=[this](quint64 value) {
        if (!first && value!=previous) {
            ui->memoryClock->setText(duration(changed));
            changed.start();
        }
        first=false;
        previous=value;
    };
    monitor.failed=[this] {
        paused=true;
        timer.stop();
        ui->mainClock->setText("--:--:--");
        setToolTip("タイマー監視停止。接続と起動中のゲームを確認し、再接続してください。");
        setEnabled(false);
    };
    clearSession();
}
void TrainingTimer::recordLoad(bool direct) {
    ui->lastLoadClock->setText(duration(loaded));
    loaded.start();
    first=true;
    timer.start();
    ui->mainClock->setToolTip(direct?
        "PC でロードとスロット復帰処理を確認してからの経過時間です。実際のプレイ再開より遅れて始まる練習用の目安です。":
        "実機の処理終了を検出してからの経過時間の目安です。");
    refresh();
}
void TrainingTimer::directLoadCompleted() {
    if(!id.isEmpty() && !paused) recordLoad(true);
}
TrainingTimer::~TrainingTimer() {
    monitor.stop();
    delete ui;
}
bool TrainingTimer::loadPreset(const QString &file) {
    return configDialog.loadPresets(file);
}
void TrainingTimer::clearSession() {
    pause();
    timer.stop();
    loaded.invalidate();
    changed.invalidate();
    id.clear();
    preset={};
    const QSignalBlocker blocker(ui->memoryCheckcheckBox);
    ui->memoryCheckcheckBox->setChecked(false);
    ui->lastLoadClock->setText("00:00:00");
    ui->mainClock->setToolTip({});
    ui->memoryClock->setText("-");
    refresh();
    setEnabled(false);
}
void TrainingTimer::pause() {
    paused=true;
    monitor.stop();
}
void TrainingTimer::resume() {
    if (id.isEmpty() || !paused) return;
    paused=false;
    setEnabled(true);
    setToolTip({});
    first=true;
    const bool watch=ui->memoryCheckcheckBox->isChecked() && preset.size;
    ui->memoryClock->setEnabled(watch);
    ui->memoryCheckcheckBox->setEnabled(preset.size!=0);
    ui->memoryCheckcheckBox->setText(watch || preset.size ? tr("Check a change of memory value") : tr("Set a memory address first"));
    if (watch && !changed.isValid()) changed.start();
    if (!watch) changed.invalidate();
    if (watch || loaded.isValid()) timer.start();
    refresh();
    monitor.start(port,device,path,preset.address,watch?preset.size:0);
}
void TrainingTimer::begin(int p,const QString &dev,const QString &rom,const QString &game,const QString &file) {
    if (game==id && port==p && dev==device && rom==path && ini==file) { resume(); return; }
    clearSession();
    if (game.isEmpty() || file.isEmpty()) return;
    port=p;
    device=dev;
    path=rom;
    id=game;
    ini=file;
    QSettings cfg(ini,QSettings::IniFormat);
    cfg.beginGroup("timer/"+id);
    bool ok=false;
    quint64 address=cfg.value("address").toULongLong(&ok);
    const int width=cfg.value("width").toInt();
    if (ok && width>=1 && width<=8 && address<=quint64(0x20000-width)) {
        preset={"Manual","WRAM",address,quint8(width)};
        const QSignalBlocker blocker(ui->memoryCheckcheckBox);
        ui->memoryCheckcheckBox->setChecked(cfg.value("active",false).toBool());
    }
    resume();
}
void TrainingTimer::refresh() {
    ui->mainClock->setText(duration(changed.isValid()?changed:loaded));
}
void TrainingTimer::store() {
    if (id.isEmpty() || !preset.size) return;
    QSettings cfg(ini,QSettings::IniFormat);
    cfg.beginGroup("timer/"+id);
    cfg.setValue("address",preset.address);
    cfg.setValue("width",int(preset.size));
    cfg.setValue("active",ui->memoryCheckcheckBox->isChecked());
    changed.invalidate();
    ui->memoryClock->setText(ui->memoryCheckcheckBox->isChecked()?"00:00:00":"-");
    if (!paused) { pause(); resume(); }
}
void TrainingTimer::on_configPushButton_clicked() {
    if (paused || id.isEmpty()) return;
    configDialog.setPreset(preset);
    if (configDialog.exec()==QDialog::Accepted && !paused) {
        preset=configDialog.currentPreset();
        store();
    }
}
void TrainingTimer::on_memoryCheckcheckBox_stateChanged(int) {
    store();
}
