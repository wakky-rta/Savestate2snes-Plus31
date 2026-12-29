// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 fork, test-only CLI added 2026-12-28. No warranty.
#include "bridge.h"
#include "library.h"
#include <QCoreApplication>
#include <QDebug>
using namespace Plus31;
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    auto a=app.arguments();
    if (a.size()!=5) return 2;
    Job job;
    job.port=a[1].toInt();
    job.guardRoot=QDir::currentPath();
    Result r=run(job);
    if (!r.ok()) { qWarning().noquote()<<r.error<<r.log; return 1; }
    if (a[2]=="scan") { qInfo().noquote()<<r.log<<r.preparation; return 0; }
    PracticeLibrary lib;
    if (!lib.select(a[3],r.gameId,"Practice")) return 2;
    job.gameId=r.gameId;
    QString error;
    if (a[2]=="push") {
        job.action=Action::Push;
        error=lib.retrieve(a[4],job.payload);
    } else if (a[2]=="pull") job.action=Action::Pull;
    else if (a[2]=="sd") job.action=Action::PullSD;
    else if (a[2]=="make") {
        job.action=Action::Make;
        job.device=r.device;
        job.waiting=[](bool waiting){ qInfo()<<(waiting?"ARMED":"CAPTURED"); };
        job.cancelled=[](){ return QFileInfo::exists("cancel-make"); };
    }
    else return 2;
    if (error.isEmpty()) {
        r=run(job);
        if (job.action==Action::Make)
            qInfo().noquote()<<r.log<<(r.cancelled?"CANCELLED":"DONE")<<r.saveEvent;
        error=r.error;
        if (error.isEmpty() && job.action!=Action::Push) error=lib.store(a[4],r);
    }
    if (!error.isEmpty()) { qWarning().noquote()<<error; return 1; }
    return 0;
}
