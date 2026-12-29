// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 v0.5.2, modified 2026-12-30. No warranty.
#include "savestate2snesw.h"
#include <QApplication>
#include <QLockFile>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QFile>

int main(int argc, char **argv) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication a(argc,argv);
    a.setApplicationName("Savestate2snes Plus31");
    a.setApplicationVersion("v0.5.2");
    a.setWindowIcon(QIcon(":/icon64x64.png"));
#ifdef PLUS31_GUI_TEST
    QTemporaryDir tmp;
    if(!tmp.isValid() || a.arguments().size()!=2) return 2;
    const int port=a.arguments().value(1).toInt();
    if(port<=0 || port>65535) return 2;
    QSettings settings(tmp.path()+"/Plus31.ini",QSettings::IniFormat);
    settings.setValue("port",port);
    settings.setValue("lastSaveStateDir",tmp.path()+"/Savestates");
    settings.sync();
    Savestate2snesw window(tmp.path());
    window.show();
    return testGui(window,port);
#else
    const QString base=a.applicationDirPath();
    QLockFile lock(base+"/.plus31.lock");
    lock.setStaleLockTime(0);
    if(!lock.tryLock()) {
        QMessageBox::warning(nullptr,a.applicationName(),"既に起動しているか、アプリのフォルダーに書き込めません。");
        return 1;
    }
    Savestate2snesw window(base);
    window.show();
    return a.exec();
#endif
}
