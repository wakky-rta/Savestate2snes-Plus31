// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 fork, added 2026-12-28. No warranty.
// ludufre/sd2snes tag v3.1: src/{netblk,memmap,savestate}.h,
// src/{savestate,netblk}.c and snes/savestate.a65 (ss_ld_chk).
#include "bridge.h"
#include <QCryptographicHash>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxy>
#include <QTimer>
#include <QWebSocket>
#include <QtEndian>
#include <QThread>
#include <QElapsedTimer>
#include <QDir>
#include <QSaveFile>
#include <QFileInfo>
#include <QLockFile>
#include <QRandomGenerator>


namespace Plus31 {
QString sha(const QByteArray &data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}
bool sane(const QByteArray &data) {
    return data.size() == size && data != QByteArray(size, data[0]);
}
namespace {
void check(bool ok, const QString &why) { if (!ok) throw why; }
int u8(const QByteArray &b, int i) { return quint8(b.at(i)); }
int le16(const QByteArray &b, int i) { return qFromLittleEndian<quint16>(b.constData()+i); }
quint32 le32(const QByteArray &b, int i) { return qFromLittleEndian<quint32>(b.constData()+i); }
QString hex(int v) { return QString::number(v,16).toUpper(); }
QByteArray field(const QByteArray &b, int start, int len) {
    const auto bytes = b.mid(start,len);
    const int n = bytes.indexOf('\0');
    check(n > 0 && n < len-1, "NETBLK の文字列が空、または長すぎます。");
    return bytes.left(n);
}
QString buttons(int word) {
    static const QStringList labels={"B","Y","Select","Start","↑","↓","←","→","A","X","L","R"};
    QStringList keys;
    for (int i=0;i<labels.size();++i) if (word & (0x8000 >> i)) keys << labels[i];
    return keys.isEmpty() ? QString("未設定") : keys.join("+");
}
struct Snapshot {
    QString id;
    quint32 saveEvent;
    bool menu;
    QByteArray seal;
    bool operator==(const Snapshot &s) const { return id == s.id && saveEvent == s.saveEvent && menu == s.menu && seal == s.seal; }
};

// One connection per operation, strictly one outstanding response. Never route
// traffic to a proxy or to a remote host. Run on a worker with its own event loop.
class Bridge {
    Result &r;
    QEventLoop loop;
    QWebSocket ws;
    QTimer timer;
    QByteArray bytes;
    QString response, failure, stage;
    int need = 0;
    bool textExpected = false, fileHeader = false;
    int snapCount = 0;
    QString guardRoot;
    QByteArray nbNow,gNow,ssNow,cfgNow;
    bool directTx=false;
    const Job *currentJob=nullptr;
    int directMode=-1, directTag=-1;
    QByteArray directId,directEntry,directDispatch,directHx;
    QString expectedGame;
    Action operation = Action::Scan;
    void fail(const QString &reason) {
        if (failure.isEmpty()) failure = reason;
        loop.quit();
    }
    void wait(int ms = 5000) {
        timer.start(ms);
        if (failure.isEmpty() && (textExpected || need > 0 || ws.state()!=QAbstractSocket::ConnectedState))
            loop.exec();
        timer.stop();
        check(failure.isEmpty(), stage + " / " + failure);
        check(!textExpected && need == 0 && ws.state()==QAbstractSocket::ConnectedState,
              stage + " / 応答がありません。");
    }
    void send(QString op, QStringList args = {},QString space="SNES") {
        check(failure.isEmpty() && ws.state()==QAbstractSocket::ConnectedState,"通信が切断されました。");
        stage = op + " " + (op=="GetFile" ? QString("slot 4") : args.join(" "));
        QJsonObject msg{{"Opcode",op},{"Space",space},{"Operands",QJsonArray::fromStringList(args)}};
        check(ws.sendTextMessage(QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact)))>0,
              stage+" / 送信失敗");
    }
    QStringList ask(const QString &op) {
        textExpected = true;
        send(op);
        wait();
        const auto value = QJsonDocument::fromJson(response.toUtf8()).object().value("Results");
        check(value.isArray(), op+" / 不正な応答");
        QStringList items;
        for (const auto &v : value.toArray()) items << v.toString();
        return items;
    }
    QByteArray read(const char *address,int length,QString space="SNES") {
        bool ok=false;
        int n=QString::fromLatin1(address).toInt(&ok,16);
        check(ok && length>0 && length<=512,"不正な読み取り要求です。");
        return read(n,length,space);
    }
    QByteArray read(int address, int length,QString space="SNES") {
        bytes.clear();
        need = length;
        send("GetAddress",{hex(address),hex(length)},space);
        wait(length > 512 ? 20000 : directTx?12000:5000);
        return bytes;
    }
    // 3.1 only uses this memory for the resident 320 KiB state while the
    // in-game menu is CLOSED. Opening it invalidates SS_STAGED_SLOT, even
    // after it closes. Never write to the flags to simulate a valid slot.
    QByteArray readImage(int block) {
        QByteArray data;
        data.reserve(size);
        for(int i=0; i<size; i+=block)
            data += read(0xf00000+i,qMin(block,size-i));
        check(sane(data),"ステートを読み取れません。一様な応答です。USB 接続と実機の保存を確認してください。");
        return data;
    }
    QByteArray cardImage() {
        // fileops.c path_asset(), savestate.c ss_slot_path(). The WS server
        // uses Latin-1 for paths. Never send a lossy filename.
        const QString leaf=r.path.section('/',-1);
        const QString stem=leaf.left(leaf.lastIndexOf('.'));
        check(!stem.isEmpty() && !stem.contains('\\') && !stem.contains(':'),
              "SD 上のファイル名を確認できません。");
        for(auto c:stem)
            check(c.unicode()>=32 && c.unicode()<127,
                  "SD 読取は半角英数字のファイル名を推奨します。「実機の一時データ」を選んでください。");
        QString bucket;
        for (auto c:leaf.left(2)) bucket+=c.isLetterOrNumber()?c.toUpper():QChar('_');
        const QString path="/sd2snes/states/"+bucket+"/"+stem+"04.state";
        check(path.size()<240,"SD のパスが長すぎます。「実機の一時データ」で取り込んでください。");
        // The length and first binary messages can be dispatched in the same
        // event-loop pass. Arm both before sending and validate header first.
        bytes.clear();
        need=size;
        fileHeader=textExpected=true;
        send("GetFile",{path});
        wait(30000);
        check(sane(bytes),"SD 上の 4 番が空か、データが不正です。");
        return bytes;
    }
    QString marker() const {
        return QDir(guardRoot).filePath(".plus31-transfer-"+r.gameId);
    }
    void ensureClean() {
        if(guardRoot.isEmpty()) return;
        QFile file(marker());
        if(!file.exists()) return;
        check(file.open(QIODevice::ReadOnly),"前の転送の記録を確認できません。保存先を確認してください。");
        bool ok=false;
        const auto prev=file.read(32).trimmed().toUInt(&ok);
        check(ok && prev && r.saveEvent && prev!=r.saveEvent,
              "前の転送が完了していません。ロードせずに実機で 4 番に新しく保存し、再確認してください。");
        file.close();
        check(file.remove(),"転送記録を更新できません。アプリのフォルダーへの書き込み権限を確認してください。");
    }
    void startMarker() {
        if(guardRoot.isEmpty()) return;
        QSaveFile file(marker());
        check(r.saveEvent || r.sequence,
              "転送中断時の基準となるイベント番号を確認できません。転送は中止しました。");
        const auto n=QByteArray::number(r.saveEvent?r.saveEvent:r.sequence);
        check(file.open(QIODevice::WriteOnly) && file.write(n)==n.size() && file.commit(),
              "中断に備えた記録を作成できません。空き容量と書き込み権限を確認してください。");
    }
    void put(const QByteArray &payload,const Snapshot &initial) {
        check(sane(payload),"ステートのサイズまたは内容が不正です。");
        constexpr int block=0x8000;
        const QString path=marker();
        for(int off=0;off<size;off+=block) {
            // Re-check the launch, save event, slot and menu before every
            // write. No automatic retry, including after a partial write.
            check(snapshot()==initial,"転送前にゲーム、メニューまたは保存履歴が変化しました。");
            const int addr=0xf00000+off;
            r.log+="PUT "+hex(addr)+" "+hex(block)+"\n";
            if(!off) startMarker();
            r.putStarted=true;
            send("PutAddress",{hex(addr),hex(block)});
            for(int k=0;k<block;k+=1024)
                check(ws.sendBinaryMessage(payload.mid(off+k,1024))==1024,
                      "ステート送信中に切断されました。");
            check(read(addr,block)==payload.mid(off,block),
                  "実機の読み戻し不一致。アドレス "+hex(addr));
        }
        check(snapshot()==initial,"書き込み中にゲーム、スロットまたは保存履歴が変化しました。");
        check(readImage(0x10000)==payload,"ステート全体の再照合に失敗しました。");
        check(snapshot()==initial,"最終照合中にゲーム、スロットまたは保存履歴が変化しました。");
        if(!guardRoot.isEmpty()) check(QFile::remove(path),"転送の完了記録を更新できません。");
    }
#include "pulses.inc"
#include "direct.inc"
    Snapshot snapshot() {
        ++snapCount;
        const auto info = ask("Info");
        check(info.size()>=3 && !info.at(2).isEmpty(),"Info で起動中の ROM を取得できません。");
        if(snapCount==1) r.log += "Info  "+info.mid(0,2).join("  ")+"\n";
        check(info.at(0).trimmed()=="3.1","Info の FW バージョンが 3.1 ではありません。");
        const auto nb = read(0xff41c0,512);
        if(snapCount==1) r.log += "NETBLK  "+nb.left(32).toHex(' ')+"\n";
        check(nb!=QByteArray(512,char(0xff)),"実機の管理情報がすべて FF です。USB を確認し、ゲームを起動し直してください。");
        check(nb.left(3)==QByteArray("NB\x02",3) && le16(nb,4)==512 && u8(nb,7)==8 &&
              nb.mid(16,8)==QByteArray::fromHex("a000c0006000c001"),
              "3.1 の NETBLK (ABI 2) を認識できません。");
        const auto version = field(nb,160,32);
        check(version=="3.1","対象は SD2SNES+ 3.1 のみです。NETBLK = "+QString::fromLatin1(version));
        check(u8(nb,3)==2 && !u8(nb,26),"実機でゲームを起動してから再確認してください。");
        const auto path = field(nb,192,256);
        r.path = QString::fromUtf8(path);
        QString reported = info.at(2).section(QChar(0),0,0);
        reported.replace('\\','/');
        // QUsb2Snes reads at most 100 bytes of the current filename.
        check(r.path.toUtf8()==path && (reported==r.path || reported==r.path.section('/',-1) ||
              "/"+reported==r.path || (path.size()>100 && reported==QString::fromUtf8(path.left(100)))) &&
              (r.path.endsWith(".sfc",Qt::CaseInsensitive)||r.path.endsWith(".smc",Qt::CaseInsensitive)),
              "Info と NETBLK の ROM が一致しないか、.sfc / .smc 以外です。");
        const int flags = u8(nb,6);
        check((flags & 2)!=0,"In-game hook を ON にしてゲームを再起動してください。");
        check(!(flags & 0x69) && !u8(nb,29),
              "パッチ適用、Hardcore、Link Play、GB、SDK 等の状態では利用できません。");
        const auto cfg = read(0xff0100,512);
        const auto gates = read(0xff0710,16);
        const auto ctrl = read(0xfe1000,20);
        check(gates!=QByteArray(16,char(0xff)) && ctrl!=QByteArray(20,char(0xff)),
              "実機の制御情報がすべて FF です。USB 接続を確認してください。");
        if(snapCount==1) r.log += "CFG  hook="+hex(u8(cfg,17))+" states="+hex(u8(cfg,163))+" slots="+hex(u8(cfg,165))+
                 " menu="+hex(u8(cfg,317))+"\nFF0710  "+gates.toHex(' ')+"\nFE1000  "+ctrl.toHex(' ')+"\n";
        r.slotKeys=buttons(le16(ctrl,16) | 0x0200);
        r.saveKeys=buttons(le16(ctrl,2));
        r.loadKeys=buttons(le16(ctrl,4));
        r.keys = "4 番  "+buttons(le16(ctrl,16) | 0x0200)+"     保存  "+buttons(le16(ctrl,2))+
                 "     ロード  "+buttons(le16(ctrl,4));
        if(snapCount==1) r.log += r.keys+"\n";
        check(u8(gates,0)<=1 && u8(gates,0)==u8(cfg,317),
              "ゲーム中メニューの設定が一致しません。ROM 一覧から起動し直してください。");
        r.menuEnabled=u8(gates,0)!=0;
        const int mode=u8(cfg,0xa3),tag=u8(cfg,0xb8);
        if(mode==5 && u8(ctrl,18)==5)
            check(false,"PadSelect の ON: 2P をまだ確認できません。2P設定を ON にし、ゲーム内メニューを一度開閉して接続確認してください。");
        check(u8(cfg,17)==1 && (mode==1 || (mode==3 && !tag)) && u8(cfg,165)==1 && u8(ctrl,18)==mode,
              "In-game hook・セーブステート・スロットを ON にしてください。非対応ゲームでも停止します。");
        check(!u8(gates,2) && !u8(gates,3) && !u8(gates,8) && !u8(gates,9) && !u8(gates,15) &&
              u8(gates,4)<=1 && bool(flags&4)==bool(u8(gates,4)), "この特殊チップには対応していません。");
        r.core = u8(gates,4) ? "Super FX" : "SNES";
        // v3.1 MCU clears FE100C only; FE100D is unallocated before the
        // first handler entry. ss_init clears the whole word and FE1000/1.
        // Read the MCU state as a byte. Require completed init independently
        // of the save event and the slot residency before any data transfer.
        const int state=u8(ctrl,12), spare=u8(ctrl,13), request=le16(ctrl,0);
        const int slot=u8(ctrl,15), resident=u8(gates,11);
        const bool init=request==0x0101 && state==0;
        const bool pending=request!=0 || spare!=0;
        const QString phase=init?"init":pending?"pending":state==1?"busy":
                            state==0?"idle":state<=15?"cooldown":"invalid";
        r.log+=QString("#%1 state=%2 slot=%3 staged=%4 mask=%5 menu=%6")
            .arg(snapCount).arg(state).arg(slot).arg(resident).arg(hex(u8(gates,6))).arg(int(r.menuEnabled));
        r.log+=QString(" phase=%1 FE100D=%2 request=%3").arg(phase)
            .arg(hex(spare).rightJustified(2,'0')).arg(QString::fromLatin1(ctrl.left(2).toHex()));
        if(state>15 || resident>4 || (slot&127)>4) {
            r.log+=" ready=0\n";
            check(false,"実機のステート管理情報が範囲外です。診断ログを確認してください。");
        }
        const quint32 seq = le32(nb,8);
        r.sequence=seq;
        bool saved = false;
        r.saveEvent=0;
        for (quint32 n=seq; n && seq-n<8; --n) {
            const int off = 32+int((n-1)%8)*8;
            const int kind = u8(nb,off);
            if (le16(nb,off+2)!=quint16(n) || u8(nb,off+1)!=2 || kind<=3) break;
            if (kind==4 && (le32(nb,off+4)&0xff)==2) {
                saved = le32(nb,off+4)==0x402;
                if (saved) r.saveEvent=n;
                break;
            }
        }
        r.log+=QString(" seq=%1 save4=%2").arg(seq).arg(r.saveEvent);
        r.preparation.clear();
        if(state==1 || (slot&128))
            r.preparation="セーブ／ロード処理中です。完了を待って再確認してください。";
        else if(pending && !init)
            r.preparation="ステートの初期化完了を確認できません。操作を止め、再確認してください。";
        else if(init || !saved || !(u8(gates,6)&8))
            r.preparation=QString("現在 %1 番。%2 で 4 番を選び、いったん離して %3 でセーブしてください。SD の 4 番を上書きします。")
                .arg(slot).arg(buttons(le16(ctrl,16) | 0x0200)).arg(buttons(le16(ctrl,2)));
        else if(slot!=4 || resident!=4)
            r.preparation="ゲーム中メニューを閉じ、実機で 4 番を選び直してから再確認してください。";
        r.log+=r.preparation.isEmpty() ? " ready=1\n":" ready=0\n";
        if(operation!=Action::Scan) check(r.preparation.isEmpty(),r.preparation);
        const auto lo = read(0x7fc0,64);
        const auto hi = read(0xffc0,64);
        check((lo!=QByteArray(64,lo[0])) || (hi!=QByteArray(64,hi[0])),
              "ROM ヘッダを読み取れません。");
        QByteArray key = "plus31-v1";
        key += path + '\0' + r.core.toUtf8() + '\0' + lo + hi;
        if (flags & 128) key += nb.mid(12,4);
        r.gameId = sha(key);
        if(snapCount==1) r.log += "ID  "+r.gameId+"  "+r.core+"  event="+QString::number(seq)+"\n";
        nbNow=nb; ssNow=ctrl; gNow=gates; cfgNow=cfg;
        if(snapCount==1 || !directTx) {
            r.slot=slot&127;
            r.initialWait=init;
            r.padSelect2=mode==1 && tag==0xa5 && r.core=="SNES";
            if(r.padSelect2 && (directTx || currentJob->action==Action::Scan))
                r.externalSlots=externalSlotSupport(true);
        }
        if(directTx) {
            directCheck();
            // Only session, controller configuration, slot, mask, residency and
            // FE1013 must stay equal across the image transfer. Ignore live pads.
            return {r.gameId,r.saveEvent,r.menuEnabled,nb.left(448)+gates.mid(6,1)+
                    gates.mid(11,1)+ctrl.mid(15,5)+directId+directHx};
        }
        return {r.gameId, r.saveEvent, r.menuEnabled,{}};
    }
    // Original Make requested a capture over USB. On 3.1, arm a read-only
    // listener instead. Only accept a NEW save from slot 4 on this launch.
    // A timer, SRAM save, slot select or pre-existing valid image is insufficient.
    Snapshot nextCapture(const Job &job, const Snapshot &start) {
        const auto base=r.sequence;
        quint32 previous=base;
        if (job.waiting) job.waiting(true);
        r.log+="Make armed at seq="+QString::number(base)+"\n";
        QElapsedTimer clock;
        clock.start();
        auto cancel=[&] {
            if (job.cancelled && job.cancelled()) {
                r.cancelled=true;
                throw QString("新しい 4 番のセーブ待ちを中止しました。");
            }
        };
        while (clock.elapsed()<120000) {
            cancel();
            QThread::msleep(200);
            cancel();
            const auto nb=read(0xff41c0,512);
            check(nb.left(3)==QByteArray("NB\x02",3) && u8(nb,3)==2 && !u8(nb,26)
                  && field(nb,192,256)==r.path.toUtf8() && field(nb,160,32)=="3.1",
                  "ゲームまたは接続が変わりました。接続を確認してください。");
            const auto now=le32(nb,8);
            if (now==previous) continue;
            check(now>previous && now-previous<=8,"保存履歴が途切れました。もう一度 Make を押してください。");
            quint32 captured=0;
            for(quint32 delta=0;delta<now-previous;++delta) {
                const auto n=previous+delta+1;
                const int off=32+int((n-1)%8)*8;
                const int kind=u8(nb,off);
                check(le16(nb,off+2)==quint16(n) && kind>3 && u8(nb,off+1)==2,
                      "ゲームを起動し直したか、保存履歴が変わりました。接続を確認してください。");
                if(kind==4 && (le32(nb,off+4)&255)==2) {
                    check(!captured,"保存が重複しました。Save で現在の 4 番を取り込んでください。");
                    if(le32(nb,off+4)==0x402) captured=n;
                }
            }
            previous=now;
            if(!captured) continue;
            cancel();
            if(job.waiting) job.waiting(false);
            QThread::msleep(250);
            cancel();
            // Allow the save handler to finish. Never fall through to a
            // different game or a newer capture during the handoff.
            for(int attempt=0;attempt<8;++attempt) {
                auto current=snapshot();
                cancel();
                check(current.id==start.id && current.menu==start.menu && current.saveEvent==captured,
                      "待機中にゲームまたは保存内容が変わりました。もう一度確認してください。");
                if (r.preparation.isEmpty()) return current;
                QThread::msleep(180);
            }
            throw r.preparation;
        }
        r.cancelled=true;
        throw QString("2 分以内に 4 番への新しい保存を確認できませんでした。もう一度 Make を押してください。");
    }
public:
    explicit Bridge(Result &result) : r(result) {
        ws.setProxy(QNetworkProxy::NoProxy);
        timer.setSingleShot(true);
        QObject::connect(&timer,&QTimer::timeout,&loop,[this]{fail("タイムアウト。QUsb2Snes と USB 接続を確認してください。");});
        QObject::connect(&ws,&QWebSocket::connected,&loop,&QEventLoop::quit);
        QObject::connect(&ws,&QWebSocket::disconnected,&loop,[this]{fail("切断されました。"+ws.closeReason().left(150));});
        QObject::connect(&ws,QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error),
                         &loop,[this](QAbstractSocket::SocketError){fail(ws.errorString());});
        QObject::connect(&ws,&QWebSocket::textMessageReceived,&loop,[this](const QString &s){
            if (!textExpected) return fail("予期しないテキスト応答");
            if(fileHeader) {
                const auto items=QJsonDocument::fromJson(s.toUtf8()).object()["Results"].toArray();
                bool valid=false;
                const int len=items.size()==1 ? items.at(0).toString().toInt(&valid,16) : -1;
                if(!valid || len!=size) return fail("SD の 4 番を取得できません。320 KiB の保存データが必要です。");
                textExpected=fileHeader=false;
                return;
            }
            response = s;
            textExpected = false;
            loop.quit();
        });
        QObject::connect(&ws,&QWebSocket::binaryMessageReceived,&loop,[this](const QByteArray &b){
            if (textExpected || need<=0 || b.isEmpty() || b.size()>need) return fail("不正なバイナリ応答長");
            bytes += b;
            need -= b.size();
            if (!need) loop.quit();
        });
    }
    ~Bridge() {
        QObject::disconnect(&ws,nullptr,&loop,nullptr);
        ws.abort();
    }
    void execute(const Job &job) {
        currentJob=&job;
        guardRoot=job.guardRoot;
        directTx=job.direct && job.action!=Action::Scan && job.action!=Action::PullSD;
        r.direct=directTx;
        expectedGame=job.gameId;
        operation=(directTx || job.action==Action::Make)?Action::Scan:job.action;
        stage = "127.0.0.1:"+QString::number(job.port);
        ws.open(QUrl("ws://"+stage));
        wait();
        const auto devices = ask("DeviceList");
        QStringList carts;
        for (auto d:devices)
            if (d.contains("SD2SNES",Qt::CaseInsensitive) || d.contains("FXPAK",Qt::CaseInsensitive)) carts << d;
        r.log += "DeviceList  "+devices.join(" / ")+"\n";
        check(carts.size()==1,"QUsb2Snes で SD2SNES / FXPAK を1台だけ接続してください。");
        r.device = carts.first();
        check(job.device.isEmpty() || job.device==r.device,"接続先が変わりました。もう一度接続確認してください。");
        send("Attach",{r.device});
        send("Name",{"Savestate2snes Plus31"});
        auto before = snapshot();
        if(job.action!=Action::Scan)
            check(before.id==job.gameId,"接続確認時と ROM が異なります。もう一度接続確認してください。");
        ensureClean();
        if(job.action==Action::Scan) return;
        if(directTx){ directExecute(job,before); return; }
        if(job.action==Action::Make) {
            before=nextCapture(job,before);
            operation=Action::Pull;
        }
        QThread::msleep(120);
        check(snapshot()==before,"ゲームまたは保存履歴が変化しました。");
        if(job.action==Action::Push) {
            readImage(0x10000);
            check(snapshot()==before,"転送準備中にゲームまたは保存履歴が変化しました。");
            put(job.payload,before);
        } else {
            const bool sd=job.action==Action::PullSD;
            r.log+=sd?"Source=GetFile\n":"Source=PSRAM\n";
            const auto image=sd?cardImage():readImage(0x10000);
            check(snapshot()==before,"取り込み中にゲームまたは保存履歴が変化しました。");
            check((sd?cardImage():readImage(0x8000))==image,
                  "2回の読み取りが一致しません。操作を止めて再試行してください。");
            check(snapshot()==before,"照合中にゲームまたは保存履歴が変化しました。");
            r.payload=image;
        }
    }
};
} // namespace
Result run(const Job &job) {
    Result r;
    try {
        QLockFile lock(QDir::temp().absoluteFilePath("Plus31-PlanA-Heartbeat-v4.lock"));
        lock.setStaleLockTime(0);
        if(job.action!=Action::Scan)
            check(lock.tryLock(0),"他のステート操作が進行中です。");
        Bridge(r).execute(job);
    }
    catch (const QString &msg) {
        r.error = msg;
        if(r.direct) r.log+="DIRECT_RESULT=STOP  "+msg+"\n";
        if (r.putStarted) r.error += "\n転送が不完全な可能性があります。ロードせず、実機でゲームを再起動し4番に保存し直してください。";
    }
    return r;
}
}
