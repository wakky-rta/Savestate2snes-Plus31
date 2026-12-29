// SPDX-License-Identifier: GPL-3.0-or-later
// Modified 2026-12-28 for SD2SNES+ 3.1 from Savestate2snes v0.9.1.
// Copyright (C) 2017 Sylvain "Skarsnik" Colinet
#pragma once
#include "trainingconfigdialog.h"
#include "plus31/monitor.h"
#include <QElapsedTimer>
#include <QTimer>

namespace Ui { class TrainingTimer; }

class TrainingTimer : public QWidget {
    Q_OBJECT
public:
    explicit TrainingTimer(QWidget *parent=nullptr);
    ~TrainingTimer() override;
    bool loadPreset(const QString &path);
    void begin(int port, const QString &device, const QString &romPath, const QString &gameId, const QString &iniFile);
    void pause();
    void resume();
    void clearSession();
    void directLoadCompleted();
private slots:
    void on_configPushButton_clicked();
    void on_memoryCheckcheckBox_stateChanged(int state);
private:
    Ui::TrainingTimer *ui;
    TrainingConfigDialog configDialog;
    Monitor monitor;
    QTimer timer;
    QElapsedTimer loaded, changed;
    quint64 previous=0;
    int port=0;
    QString device, path, id, ini;
    MemoryPreset preset{};
    bool first=true, paused=true;
    void recordLoad(bool direct);
    void refresh();
    void store();
};
