// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 fork, added 2026-12-28. No warranty.
#pragma once
#include <QByteArray>
#include <QString>
#include <functional>
namespace Plus31 {
constexpr int size = 0x50000;
enum class Action { Scan, Pull, PullSD, Push, Make };
struct Job {
    Action action = Action::Scan;
    int port = 23074;
    QString gameId, guardRoot, device;
    // Called on the worker thread, never from inside a PUT.
    std::function<void(bool)> waiting;
    std::function<void(QString)> progress;
    int pad = 2, slotPad = 2; // state gestures and slot gestures, respectively
    bool direct = false;
    std::function<bool()> cancelled;
    QByteArray payload;
};
struct Result {
    QString gameId, path, device, core, error, log, keys, preparation;
    bool menuEnabled = false;
    bool padSelect2 = false, externalSlots = false;
    bool direct = false, restored = false, initialWait = false;
    int slot = 0;
    QString warning;
    quint32 saveEvent = 0, sequence = 0;
    QString saveKeys, loadKeys, slotKeys;
    bool cancelled = false;
    QByteArray payload;
    bool putStarted = false;
    bool ok() const { return error.isEmpty() && !gameId.isEmpty(); }
};
Result run(const Job &);
QString sha(const QByteArray &data);
bool sane(const QByteArray &data);
}
