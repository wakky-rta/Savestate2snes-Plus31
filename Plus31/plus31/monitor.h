// SPDX-License-Identifier: GPL-3.0-or-later
// Added 2026-12-28. Read-only training timer for the Plus31 port.
#pragma once
#include <QObject>
#include <QTimer>
#include <QWebSocket>
#include <functional>

class Monitor final : public QObject {
public:
    Monitor();
    ~Monitor() override { stop(); }
    void start(int port, const QString &device, const QString &rom, quint64 offset, int length);
    void stop();
    std::function<void()> estimate, failed;
    std::function<void(quint64)> memory;
private:
    enum Stage { Idle, List, Header, State, Watch } stage=Idle;
    QWebSocket *ws=nullptr;
    QTimer sample, watchdog;
    QString expectedDevice;
    QByteArray path, bytes;
    int need=0, width=0, previous=-1;
    quint32 sequence=0, address=0;
    bool haveSequence=false, sawSave=false, pending=false;
    void fail();
    bool send(const QString &op, const QStringList &args={});
    void read(Stage next, quint32 loc, int length);
    void poll();
    void received(const QByteArray &part);
    void devices(const QString &msg);
};
