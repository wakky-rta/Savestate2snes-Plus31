// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30. Exercise the real INI serialization across process boundaries.
#include "../plus31/preferences.h"
#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
using Plus31::Preferences;
using Load = Preferences::Load;

#define VERIFY(c) do { if(!(c)) { qCritical() << "Failed at" << __LINE__ << #c; return 1; } } while(false)

static bool failWrites=false;
static int failedWrites=0;
static QSettings::SettingsMap written;
static bool testWrite(QIODevice &file, const QSettings::SettingsMap &map) {
    if(failWrites) { ++failedWrites; return false; }
    written=map;
    return file.write("test",4)==4;
}
static bool testRead(QIODevice &, QSettings::SettingsMap &map) {
    map=written;
    return true;
}
static int retry(const QString &path,QSettings::Format format,bool directOnly) {
    QSettings ini(path,format);
    Preferences p;
    ini.setValue("slotPad",2);
    ini.setValue("confirmation/load","always");
    if(directOnly) {
        p.rememberDirect=true;
        ini.setValue("startup/rememberDirectMode",true);
        ini.setValue("startup/directMode",false);
    }
    ini.sync();
    VERIFY(ini.status()==QSettings::NoError && ini.isWritable());
    const auto old=written;
    const int failures=failedWrites;
    failWrites=true;
    if(directOnly) {
        VERIFY(!p.storeDirect(ini,true) && !p.direct);
    } else {
        p.confirmSave=false;
        p.load=Load::Never;
        p.rememberDirect=p.direct=true;
        VERIFY(!p.store(ini));
    }
    failWrites=false;
    VERIFY(failedWrites>failures);
    VERIFY(ini.value("confirmation/load").toString()=="always");
    VERIFY(!ini.contains("confirmation/save"));
    VERIFY(ini.contains("startup/directMode")==directOnly);
    VERIFY(!ini.value("startup/directMode").toBool());
    ini.setValue("port",23074);
    ini.sync();
    VERIFY(written.take("port").toInt()==23074 && written==old);
    return 0;
}

static int step(const QString &path, const QString &stage) {
    QSettings ini(path, QSettings::IniFormat);
    const QString root = QStringLiteral("D:/練習/ゲーム");
    if(stage=="legacy") {
        const auto p=Preferences::read(ini);
        VERIFY(p.confirmSave && p.load==Load::First && !p.rememberDirect && !p.direct);
        VERIFY(!QFile::exists(path));
        ini.setValue("lastSaveStateDir",root);
        ini.setValue("port",23456);
        ini.setValue("savePad",1);
        ini.setValue("slotPad",2);
        ini.setValue("startup/directMode",true);
        ini.sync();
        VERIFY(ini.status()==QSettings::NoError);
        return 0;
    }
    if(stage=="broken") {
        const auto p=Preferences::read(ini);
        VERIFY(ini.status()!=QSettings::NoError);
        VERIFY(p.confirmSave && p.load==Load::First && !p.rememberDirect && !p.direct);
        VERIFY(!p.store(ini));
        return 0;
    }
    auto p=Preferences::read(ini);
    VERIFY(ini.value("lastSaveStateDir").toString()==root);
    VERIFY(ini.value("port").toInt()==23456);
    VERIFY(ini.value("savePad").toInt()==1 && ini.value("slotPad").toInt()==2);
    if(stage=="set") {
        VERIFY(p.confirmSave && p.askLoad(false) && !p.askLoad(true));
        VERIFY(!p.rememberDirect && !p.direct);
        p.confirmSave=false;
        p.load=Load::Never;
        p.rememberDirect=p.direct=true;
        VERIFY(p.store(ini));
    } else if(stage=="off") {
        VERIFY(!p.confirmSave && !p.askLoad(false) && !p.askLoad(true));
        VERIFY(p.rememberDirect && p.direct);
        VERIFY(p.storeDirect(ini,false) && !p.direct);
    } else if(stage=="on") {
        VERIFY(!p.confirmSave && p.load==Load::Never && p.rememberDirect && !p.direct);
        VERIFY(p.storeDirect(ini,true) && p.direct);
        p.load=Load::Always;
        VERIFY(p.store(ini));
    } else if(stage=="reset") {
        VERIFY(!p.confirmSave && p.askLoad(false) && p.askLoad(true));
        VERIFY(p.rememberDirect && p.direct);
        p=Preferences{};
        VERIFY(p.store(ini));
        VERIFY(p.storeDirect(ini,true) && !p.direct);
    } else if(stage=="unknown") {
        VERIFY(p.confirmSave && p.load==Load::First && !p.rememberDirect && !p.direct);
        VERIFY(!ini.contains("startup/directMode"));
        ini.setValue("confirmation/save","n/a");
        ini.setValue("confirmation/load","n/a");
        ini.setValue("startup/rememberDirectMode","n/a");
        ini.setValue("startup/directMode",true);
        ini.sync();
        VERIFY(ini.status()==QSettings::NoError);
    } else if(stage=="fallback") {
        VERIFY(p.confirmSave && p.load==Load::First && !p.rememberDirect && !p.direct);
    } else return 2;
    return 0;
}

int main(int argc, char **argv) {
    QCoreApplication app(argc,argv);
    // The subprocess may use only the temporary file created by the parent test.
    if(argc==2 && qEnvironmentVariableIsSet("PLUS31_TEST_INI"))
        return step(qEnvironmentVariable("PLUS31_TEST_INI"),app.arguments().at(1));
    VERIFY(argc==1);
    QTemporaryDir dir;
    VERIFY(dir.isValid());
    const QString path=dir.filePath("Plus31.ini");
    const auto run=[&](const QString &stage) {
        QProcess child;
        auto env=QProcessEnvironment::systemEnvironment();
        env.insert("PLUS31_TEST_INI",path);
        child.setProcessEnvironment(env);
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(app.applicationFilePath(),QStringList{stage});
        return child.waitForFinished(15000) && child.exitStatus()==QProcess::NormalExit && child.exitCode()==0;
    };
    for(const auto *name: {"legacy","set","off","on","reset","unknown","fallback"}) VERIFY(run(name));
    QFile file(path);
    VERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
    const QByteArray bad("[confirmation]\nsave=never\nload=never\n[startup]\nrememberDirectMode=true\ndirectMode=true\n[broken\n");
    VERIFY(file.write(bad)==bad.size());
    file.close();
    VERIFY(run("broken"));
    VERIFY(file.open(QIODevice::ReadOnly) && file.readAll()==bad);
    qInfo()<<"PASS: Plus31.ini across 8 child processes: legacy, independent policies, direct ON/OFF, reset, unknown, format errors, existing fields preserved";
    const auto format=QSettings::registerFormat("fault",testRead,testWrite);
    VERIFY(format!=QSettings::InvalidFormat);
    VERIFY(retry(dir.filePath("save.fault"),format,false)==0);
    VERIFY(retry(dir.filePath("toggle.fault"),format,true)==0);
    qInfo()<<"PASS: failed write followed by retry, no rejected settings left in cache or written on retry (dialog and direct toggle)";
    return 0;
}
