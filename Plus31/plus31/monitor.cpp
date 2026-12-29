// SPDX-License-Identifier: GPL-3.0-or-later
// Added 2026-12-28. No trigger, payload or settings writes.
#include "monitor.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QtEndian>

Monitor::Monitor() {
    sample.setSingleShot(true);
    watchdog.setSingleShot(true);
    connect(&sample,&QTimer::timeout,this,&Monitor::poll);
    connect(&watchdog,&QTimer::timeout,this,&Monitor::fail);
}

void Monitor::stop() {
    sample.stop();
    watchdog.stop();
    stage=Idle;
    if (ws) {
        disconnect(ws,nullptr,this,nullptr);
        ws->abort();
        ws->deleteLater();
        ws=nullptr;
    }
}
void Monitor::fail() {
    stop();
    if (failed) failed();
}
void Monitor::start(int port, const QString &device, const QString &rom, quint64 offset, int length) {
    stop();
    if (port<=0 || port>65535 || device.isEmpty() || rom.isEmpty() ||
        length<0 || length>8 || (length && offset>quint64(0x20000-length))) return fail();
    width=length;
    address=length?0xF50000+quint32(offset):0;
    path=rom.toUtf8()+'\0';
    expectedDevice=device;
    previous=-1;
    haveSequence=sawSave=pending=false;
    ws=new QWebSocket(QString(),QWebSocketProtocol::VersionLatest,this);
    ws->setProxy(QNetworkProxy::NoProxy);
    connect(ws,&QWebSocket::connected,this,[this]{ stage=List; send("DeviceList"); });
    connect(ws,&QWebSocket::disconnected,this,&Monitor::fail);
    connect(ws,QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error),this,&Monitor::fail);
    connect(ws,&QWebSocket::textMessageReceived,this,&Monitor::devices);
    connect(ws,&QWebSocket::binaryMessageReceived,this,&Monitor::received);
    watchdog.start(5000);
    ws->open(QUrl("ws://127.0.0.1:"+QString::number(port)));
}
bool Monitor::send(const QString &op,const QStringList &args) {
    const QJsonObject msg{{"Opcode",op},{"Space","SNES"},{"Operands",QJsonArray::fromStringList(args)}};
    if (!ws || ws->sendTextMessage(QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact)))<=0) {
        if (ws) fail();
        return false;
    }
    return ws!=nullptr;
}
void Monitor::devices(const QString &msg) {
    if (stage!=List) return fail();
    QStringList carts;
    for (const auto &v:QJsonDocument::fromJson(msg.toUtf8()).object()["Results"].toArray()) {
        const QString name=v.toString();
        if (name.contains("SD2SNES",Qt::CaseInsensitive) || name.contains("FXPAK",Qt::CaseInsensitive))
            carts<<name;
    }
    if (carts.size()!=1 || carts.first()!=expectedDevice) return fail();
    if (send("Attach",{expectedDevice}) && send("Name",{"Savestate2snes Plus31 Timer"})) poll();
}
void Monitor::read(Stage next, quint32 loc,int length) {
    stage=next;
    need=length;
    bytes.clear();
    watchdog.start(5000);
    send("GetAddress",{QString::number(loc,16).toUpper(),QString::number(length,16).toUpper()});
}
void Monitor::poll() {
    if (ws) read(Header,0xFF41C0,512);
}
void Monitor::received(const QByteArray &part) {
    if (stage==Idle || stage==List || part.isEmpty() || bytes.size()+part.size()>need) return fail();
    bytes+=part;
    if (bytes.size()<need) return;
    watchdog.stop();
    if (stage==Header) {
        // v3.1 NETBLK ABI 2. Read a single snapshot before each short sample.
        const auto *b=bytes.constData();
        if (bytes.left(6)!=QByteArray::fromHex("4e4202020002") || bytes.at(7)!=8 ||
            bytes.mid(16,8)!=QByteArray::fromHex("a000c0006000c001") ||
            bytes.mid(160,4)!=QByteArray("3.1\0",4) || path.size()>256 || bytes.mid(192,path.size())!=path ||
            bytes.at(26)!=0 || bytes.at(29)!=0 || (quint8(b[6])&0x6b)!=2) return fail();
        quint32 now=qFromLittleEndian<quint32>(b+8);
        sawSave=false;
        if (haveSequence) {
            if (now-sequence>8) return fail();
            for (quint32 n=sequence;n!=now;++n) {
                const char *e=b+32+8*(n%8);
                if (qFromLittleEndian<quint16>(e+2)!=quint16(n+1) || e[1]!=2 || quint8(e[0])<4)
                    return fail();
                if (e[0]==4 && e[4]==2) sawSave=true;
            }
        }
        sequence=now;
        haveSequence=true;
        return read(State,0xFE100C,1);
    }
    if (stage==State) {
        int now=quint8(bytes.at(0));
        if (now>15) return fail();
        // Saves and loads share the same busy/cooldown sequence. Suppress
        // known saves and require a completed transition, like the original.
        if (previous==0 && now>0) pending=true;
        if (sawSave) pending=false;
        previous=now;
        if (pending && now==0) {
            pending=false;
            if (estimate) estimate();
        }
        if (width && ws) return read(Watch,address,width);
    } else if (stage==Watch) {
        quint64 v=0;
        for (int i=0;i<width;++i) v|=quint64(quint8(bytes.at(i)))<<(8*i);
        if (memory) memory(v);
    }
    stage=Idle;
    if (ws) sample.start(70);
}
