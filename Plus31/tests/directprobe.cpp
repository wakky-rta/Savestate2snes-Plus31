// SPDX-License-Identifier: GPL-3.0-or-later
// Offline test-only probe, loopback test servers only. Not shipped as an executable.
#include "bridge.h"
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
using namespace Plus31;
int main(int argc, char **argv){
    QCoreApplication app(argc,argv);auto a=app.arguments();
    // PORT ACTION PATH [11|12|21|22]. The first digit is save/load, the
    // second is slot selection/restoration. Omission tests the app defaults.
    if(a.size()!=4 && a.size()!=5) return 2;
    Job job;job.port=a[1].toInt();
    if(job.port<=0 || job.port>65535) return 2;
    if(a.size()==5) {
        const auto p=a[4];
        if(p!="11" && p!="12" && p!="21" && p!="22") return 2;
        job.pad=p[0].digitValue();
        job.slotPad=p[1].digitValue();
    }
    auto r=run(job);
    if(!r.ok()){qInfo().noquote()<<r.log<<r.error;return 1;}
    if(a[2]=="scan"){qInfo().noquote()<<r.log;return 0;}
    QFile f(a[3]);
    job.gameId=r.gameId;job.device=r.device;job.direct=true;
    job.guardRoot=QFileInfo(f).absolutePath();
    if(a[2]=="push") {
        job.action=Action::Push;
        if(!f.open(QIODevice::ReadOnly)) return 2;
        job.payload=f.readAll();f.close();
    } else if(a[2]=="make") job.action=Action::Make;
    else if(a[2]=="pull") job.action=Action::Pull;
    else return 2;
    r=run(job);
    qInfo().noquote()<<r.log<<r.error<<r.warning;
    if(!r.ok())return 1;
    if(a[2]!="push"){
        if(!f.open(QIODevice::WriteOnly) || f.write(r.payload)!=size) return 2;
        f.close();
    }
    return r.restored?0:3;
}
