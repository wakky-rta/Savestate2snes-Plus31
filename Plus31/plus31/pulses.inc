// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 0.5.1. Included within Bridge. The twelve
// immutable SD2SNES+ 3.1 clients implement fixed 1P and 2P button gestures.
using Bytes=QByteArray;
static void delayFor(int ms) { QThread::msleep(ms); }
static quint32 dwordAt(const Bytes &b,int k){ return le32(b,k); }
static int wordAt(const Bytes &b,int k){ return le16(b,k); }
static int byteAt(const Bytes &b,int k){ return u8(b,k); }
static bool host(const Bytes &b){ return b.mid(448,2)=="HS"; }
static void require(bool condition,const QString &msg){check(condition,msg);}
static bool newState4(const Bytes &nb,quint32 baseline) {
    quint32 n=dwordAt(nb,8);
    int k=32+int((n-1u)&7u)*8;
    return n==baseline+1u && byteAt(nb,k)==4 && byteAt(nb,k+1)==2 &&
           wordAt(nb,k+2)==int(n&65535u) && dwordAt(nb,k+4)==0x402u;
}
static bool shortcutHeld(const Bytes &s) {
    const int w=wordAt(s,8);
    return (w&0x1010)==0x1010 || (w&0x1020)==0x1020;
}
static QString hexWord(int w) { return QString("%1").arg(w,4,16,QChar('0')).toUpper(); }
static bool padIdle(int p) { return !p || p==1 || p==0x11 || p==0x21; }
static QString words(int a,int b,int c) {
    return QString("%1 / %2 / %3").arg(a,4,16,QChar('0')).arg(b,4,16,QChar('0')).arg(c,4,16,QChar('0')).toUpper();
}
static bool idleState(const Bytes &s) { return !wordAt(s,0) && !wordAt(s,12); }
static bool standard(const Bytes &s) {
    return wordAt(s,2)==0x1010 && wordAt(s,4)==0x1020 &&
           wordAt(s,16)==0x2000 && (byteAt(s,18)==1 || byteAt(s,18)==3);
}
// v3.1 sets the handler to idle and clears SS_DIAG_WHOLE in ss_init,
// but does not reset CS_SA1_LOAD there. The save path writes 0 later.
// 0x55 is an observed residual byte, not a documented hardware status.
static int selectKeys(int n){
    static const int combo[5]={0,0x2800,0x2100,0x2400,0x2200};
    require(n>=1 && n<=4,"スロット番号が不正です。");
    return combo[n];
}
static bool knownBefore(const Bytes &s,const Bytes &diag){
    if(!idleState(s)||!standard(s)||diag[1]) return false;
    const int flag=byteAt(s,19),last=wordAt(diag,2);
    if(flag==0 || flag==1) return true;
    if(flag!=0x55) return false;
    if(!last) return true;
    // A confirmed Select + direction records its combo in SS_DIAG_WHOLE,
    // without setting the save/load flag.
    const int n=byteAt(s,15);
    return n>=1 && n<=4 && last==selectKeys(n);
}
enum class Pulse { Save, Load, Slot };
static Bytes clientImage(int nmi,Pulse action,int target,const Bytes &g,int oldFlag,int startSlot,int pad,int control) {
    struct Fixed {const char *body, *digest;};
    static const Fixed known[] = {
        {
#include "cpu/save4.inc"
        , "3cf8956a3b0c97cd5bff153e2a7eff5d23bf886853adbe0cadb16f9b9691a0d3"},
        {
#include "cpu/load4.inc"
        , "4353a759006f64fd95890064fff54d7307f64b73e9cb926777d591ea65fed61d"},
        {
#include "cpu/switch1.inc"
        , "a3cb02cc8e1fc63e0907f3d7c4e2dccfa36db667d3ff63829650b2d5a3440b92"},
        {
#include "cpu/switch2.inc"
        , "875fcbfe13b2fb4a8865b1b4a8f8a3ace6f4918cf86be23f07cbfc67a43b38e5"},
        {
#include "cpu/switch3.inc"
        , "b6ce187d2ab5ffc767964441af3806bb7c71c4cf4ab1b2452b98c9a0947b29e3"},
        {
#include "cpu/switch4.inc"
        , "5ce5ae6aee0bd6d333d50bc04726c87a1cc5ce0b7eb6a7fcf058b38a19c1ea0d"},
        {
#include "cpu/p1_save4.inc"
        , "0d15c90f1d0663b777c7e3f748e87ea6ceb7be300dc00b7d5617ff94e17e0bcd"},
        {
#include "cpu/p1_load4.inc"
        , "caedbb6ae74fdbead232af3e10c666ff3f3d9fa9fe6c74abe0cbcb8c0a1ccfac"},
        {
#include "cpu/p1_switch1.inc"
        , "98a2ccc28987863acda966135e8ecb6e470305fe31d37bb1d8c6ced2b6295cea"},
        {
#include "cpu/p1_switch2.inc"
        , "55972154e35714778cc615a7b9737726e6937e516ae48b3bad7c6afae2481d7d"},
        {
#include "cpu/p1_switch3.inc"
        , "b69e2ab654126b7a307e67b704508877f3ee6f23f2d5190a114ec40e73af4a61"},
        {
#include "cpu/p1_switch4.inc"
        , "11c90bc21cabc3f4db626c4c9435d35e97e43f6dcb6af424fc7bb30ab2465cff"}
    };
    const bool sw=action==Pulse::Slot;
    require(startSlot>=1 && startSlot<=4 && target>=1 && target<=4 &&
            (sw ? target!=startSlot : startSlot==4 && target==4),"対象スロットが不正です。");
    require(oldFlag==0 || oldFlag==1 || oldFlag==0x55,"フラグが不正です。");
    require((pad==2 && control==1) || (pad==1 && (control==1 || control==3)),
            "選択された入力元を使用できません。");
    const int offset=pad==2 ? 0 : 6;
    const auto &code=known[offset+(sw?target+1:(action==Pulse::Save?0:1))];
    Bytes b=Bytes::fromHex(code.body);
    require(b.size()==320 && sha(b)==code.digest, "固定処理の照合に失敗しました。");
    b.append(Bytes(6,0)); // pulse count, result, idle markers
    b.append(char(nmi&255)).append(char(nmi>>8));
    b.append(Bytes(2,0)); // phase 1: saw 0001, phase 2: also saw 0000
    // Match all four preflight values on every callback.
    b.append(g.at(6)).append(char(0)).append(g.at(11)).append(char(0));
    b.append(char(control)).append(char(oldFlag)).append(char(startSlot)).append(char(0));
    b.append("P204");
    while(b.size()<352) b.append(char(QRandomGenerator::global()->bounded(256)));
    return b;
}

struct Probe {
    Bridge &c;
    Result &r;
    const Bytes nb,oldGates,id,dispatch,entry,ctl,hx;
    const Job &job;
    const Pulse action;
    const int startSlot,target,oldFlag;
    const bool saving=action==Pulse::Save, switching=action==Pulse::Slot;
    const int pad=switching?job.slotPad:job.pad;
    const QString port=QString::number(pad)+"P";
    const int combination=switching?selectKeys(target):saving?0x1010:0x1020;
    const QString gesture=buttons(combination);
    int residentAfter() const {
        if(!switching) return 4;
        return (byteAt(oldGates,6)&(1<<(target-1)))?target:byteAt(oldGates,11);
    }
    bool matchesEnd(const Bytes &g) const {
        return byteAt(g,6)==(byteAt(oldGates,6)|(saving?8:0)) &&
               byteAt(g,11)==residentAfter();
    }
    void progress(const QString &s) {if(job.progress) job.progress(port+" "+gesture+"　"+s);}
    bool cancelled() const {return job.cancelled && job.cancelled();}
    Bytes block={},original={},savedBlock={};
    bool staged=false,armed=false,released=false,restored=false,forced=false,sawBusy=false;
    int lastFE=byteAt(ctl,0),lastFF=byteAt(ctl,1),transitions=0,checks=0;
    int t0=0, beforeArm=0, seenSlot=-1, lastSel=-1, shown=-1, reason=-1, markers=-1, handshake=-1;
    QElapsedTimer since={};
    void line(const QString &s) { r.log+=s+"\n"; }
    void session() {
        for(int attempt=0;;++attempt){
            const auto now=c.read("FF41C0",512);
            const auto view=now.left(448);
            require(!host(now),"実績ホストの登録を検出しました。");
            if(!saving || !armed || !savedBlock.isEmpty()){
                require(view==(savedBlock.isEmpty()?nb.left(448):savedBlock),
                        "ゲーム・イベント履歴・接続先の変化を検出しました。書き込みを停止します。");
                return;
            }
            if(view==nb.left(448)){
                require(attempt==0,"更新中の保存記録が元に戻りました。");
                return;
            }
            // v3.1 publishes the filename, the next eight-byte entry, then seq.
            // Only a partial publication with seq still unchanged permits a
            // bounded read-only recheck. Never repeat a gesture or a write.
            const quint32 seq=dwordAt(nb,8);
            const int k=32+int(seq&7u)*8;
            require(view.left(8)==nb.left(8) && view.mid(12,k-12)==nb.mid(12,k-12) &&
                    view.mid(k+8,96-k-8)==nb.mid(k+8,96-k-8) && view.mid(160)==nb.mid(160,288),
                    "ゲームまたは別のイベントの変化を検出しました。");
            if(dwordAt(view,8)==seq){
                require(attempt<5,"4番の保存イベントの更新完了を確認できません。");
                if(!attempt) line("保存記録の更新中です。読み取りのみで再確認します。");
                delayFor(25);
                continue;
            }
            require(newState4(view,seq),"新しい記録が4番への保存成功と一致しません。");
            savedBlock=view;
            line(QString("4番のSD保存 = 成功記録あり / イベント番号 %1 → %2").arg(seq).arg(dwordAt(view,8)));
            return;
        }
    }
    // Only $2BFF is the routine count. $2BFE may change at NMI exit.
    void checkChain() {
        const auto b=c.read("2BFE",2,"CMD");
        ++checks;
        if(byteAt(b,0)!=lastFE){++transitions;lastFE=byteAt(b,0);}
        lastFF=byteAt(b,1);
        require(lastFF==1 && c.read("2AD8",7,"CMD")==entry,
                "外部処理の登録数または入口が変わりました。書き込みを停止します。");
    }
    int tick(){ return wordAt(c.read("F90440",2),0); }
    int selector(){ return lastSel=byteAt(c.read("DF0040",1),0); }
    Bytes area(){ return c.read("DF0100",352); }
    Bytes owned() {
        auto a=area();
        require(a.left(320)==block.left(320) && a.mid(326,2)==block.mid(326,2) && a.mid(330)==block.mid(330),
                "外部処理領域の固定処理または識別子が一致しません。書き込みを停止します。");
        shown=wordAt(a,320);reason=wordAt(a,322);
        markers=wordAt(a,324);handshake=wordAt(a,328);
        require(shown<=1 && reason<=7 && markers<=8 && handshake<=2,"外部処理領域の応答が範囲外です。");
        return a;
    }
    bool pads() {
        int p=wordAt(c.read("2BF0",2,"CMD"),0);
        auto b=c.read("FF07E2",4);
        line("入力 / 入力元 / 2P = "+words(p,wordAt(b,0),wordAt(b,2)));
        return padIdle(p) && b==Bytes(4,0);
    }
    Bytes guard(bool before) {
        session();
        checkChain();
        const auto g=c.read("FF0710",16);
        for(int k:{0,2,3,4,8,9,15})
            require(g[k]==oldGates[k],"コア・メニューまたはファイル情報が変わりました。");
        require(c.read("2BC0",8,"CMD")==id && c.read("DF0000",25)==dispatch &&
                c.read("FF0364",2).toHex()=="0100" && c.read("2A18",4,"CMD")==hx &&
                wordAt(c.read("FF0704",2),0)==0x4230,"外部処理や入力の設定が変わりました。");
        auto s=c.read("FE1000",20);
        seenSlot=byteAt(s,15);
        require(standard(s) && byteAt(s,18)==c.directMode && idleState(s),"ステート処理中か、ボタン設定が異なります。");
        const bool initial=g[6]==oldGates[6] && g[11]==oldGates[11];
        require(before ? (seenSlot==startSlot && initial) :
                ((seenSlot==target && matchesEnd(g)) || (seenSlot==startSlot && initial)),
                "選択番号または一時データの常駐情報が変わりました。");
        if(before) {
            c.verifySlotProfile();
            const auto cfg=c.read("FF0100",512);
            require(byteAt(cfg,0xa3)==c.directMode && byteAt(cfg,0xb8)==c.directTag &&
                    byteAt(cfg,0x1d3)==1 && (c.directTag!=0xa5 || (byteAt(c.read("F90700",1),0)&1)),
                    "入力元の設定が変わったため、操作を中止しました。");
            const auto diag=c.read("FF0C00",4);
            require(byteAt(s,19)==oldFlag && !shortcutHeld(s) && knownBefore(s,diag) &&
                    (action!=Pulse::Load || ((g[6]&8) && g[11]==4)),
                    "開始前にステート情報、入力、常駐または復帰監視値が変わりました。");
            require(pads(),"実機の入力を検出したため、要求は送りません。");
        }
        return g;
    }
    void checkCancel() {
        require(!cancelled(),"要求を送る前に中止しました。");
    }
    void install() {
        progress("外部処理領域が使われていないことを確認しています…");
        checkCancel();
        guard(true);
        require(selector()==0,"外部処理が使用中です。");
        original=area();
        require(original!=Bytes(352,char(255)),"全てFFの領域のため中止しました。");
        delayFor(120);
        session();checkChain();
        c.verifySlotProfile();
        require(area()==original && selector()==0,"外部処理領域が使用中です。");
        checkCancel();
        progress("外部処理用RAMに352バイトを配置・照合しています…");
        since.start();t0=tick();
        block=clientImage(t0,action,target,oldGates,oldFlag,startSlot,pad,c.directMode);
        checkCancel();
        staged=true;
        c.writeArea(block);
        require(area()==block,"外部処理領域の読み戻しが一致しません。起動しません。");
        line("外部処理の配置 = 352バイト照合済み");
    }
    void arm() {
        guard(true);
        require(owned()==block,"起動前に応答が変化しました。");
        session();
        beforeArm=tick();
        require(selector()==0,"起動前に他の処理が選択されました。");
        if(cancelled() || ((beforeArm-t0)&65535)>=20 || since.elapsed()>=320) {
            const bool stop=cancelled();
            finish(false);
            throw QString(stop?"要求を送る前に中止しました。":"開始前の通信に時間がかかったため送信しませんでした。");
        }
        progress("実機での入力の受け付けを確認中です。実機を操作せずにお待ちください…");
        armed=true;
        c.setSelector(true);
        line(port+"操作 = 入力の受け付けを確認後、"+gesture+" は最大1回（再送なし）");
    }
    // A single presentation releases itself before the firmware's save-state handler.
    // Do not rely on observing selector==1 or a particular duration of CS_STATE.
    int lastState=-1,lastMode=oldFlag;
    void record(const Bytes &ss) {
        const int state=wordAt(ss,12);
        const int mode=byteAt(ss,19);
        seenSlot=byteAt(ss,15);
        if(lastState!=state || mode!=lastMode) {
            line(QString("経過 %1 ms　処理状態 = %2 / ロードフラグ = %3 / 選択 = %4")
                 .arg(since.elapsed()).arg(state).arg(mode).arg(seenSlot));
            lastState=state;
        }
        if(switching) {
            require(standard(ss) && byteAt(ss,18)==c.directMode && idleState(ss) && mode==oldFlag &&
                    (seenSlot==startSlot || seenSlot==target || seenSlot==(target|128)),
                    "スロット切替中に想定外の状態を検出しました。");
            if(seenSlot==(target|128)) sawBusy=true;
            return;
        }
        require(standard(ss) && byteAt(ss,18)==c.directMode && state<=15 && wordAt(ss,0)==0 && seenSlot==4,
                "処理状態、選択番号または設定の変化を検出しました。");
        // The save handler may set CS_STATE before clearing FE1013. Until
        // then only the exact pre-save byte may persist. No 55 -> 1 or
        // 0 -> 55 transition, including after a successful save event.
        const bool validMode=saving ? (mode==0 || mode==lastMode) :
                                      (mode==1 || mode==lastMode);
        require(validMode,"処理中にロードフラグが想定外の値に変わりました。");
        lastMode=mode;
        if(state) sawBusy=true;
    }
    void awaitRelease() {
        QElapsedTimer waiting;waiting.start();
        for(;;) {
            delayFor(35);
            session();checkChain();
            const int s=selector();
            require(s<=1,"他の外部処理が選択されています。");
            if(!s) break;
            owned();
            if(waiting.elapsed()<1400) continue;
            // If this client's selector is still live and its ownership is
            // unambiguous, turn it off once. Do not retry the gesture.
            guard(false);
            owned();session();
            int now=selector();
            require(now<=1,"解除前に他の処理を検出しました。");
            if(now==1) {
                forced=true;
                c.setSelector(false);
                require(selector()==0,"PCからの解除を確認できません。");
            }
            break;
        }
        released=true;
        const auto a=owned();
        line(forced?"外部処理の選択 = 0（PCから解除）":"外部処理の選択 = 0");
        const QStringList why{"応答なし",gesture+" 提示","スロットの条件が不一致","提示済み",
                              "実機入力あり","処理中または設定変更","期限切れ","入力の受け付け未確認"};
        line(QString("準備入力 = %1回 / 実機の入力履歴 = %2")
             .arg(markers).arg(handshake==2?"0001 → 0000 を確認":handshake==1?"0001 まで確認":"未確認"));
        line(QString("入力の提示 = %1 / 1　終了理由 = %2（%3）").arg(shown).arg(reason).arg(why.at(reason)));
        if(!forced && reason) line("実機の自動解除 = 確認");
        progress(switching?"スロット切替の完了を待っています…":saving?"SDの保存記録と待機復帰を確認しています。電源を切らないでください…":
                        "ロード開始と実機の待機状態への復帰を確認しています…");
        // Sample FE1013 even if USB was busy for the entire load. This sticky
        // byte is explicitly set on the normal-core load path, too.
        QElapsedTimer settle;settle.start();
        for(;;) {
            const auto ss=c.read("FE1000",20);
            record(ss);
            if(switching && (seenSlot&128)) {
                require(settle.elapsed()<12000,"スロット切替が完了しません。");
            }
            const bool seen=switching ? (seenSlot==target && wordAt(ss,8)!=combination) :
                saving ? (!savedBlock.isEmpty() && lastMode==0) :
                         (lastMode==1 && (oldFlag!=1 || sawBusy));
            if(!(seenSlot&128) && idleState(ss) && (seen || reason!=1 || settle.elapsed()>=(saving?7500:2000))) break;
            require(settle.elapsed()<(saving?20000:12000),"実機が待機状態に戻ったことを確認できません。");
            delayFor(switching?55:35);
            session();checkChain();
            require(selector()==0 && owned()==a,"解除後に外部処理領域の状態が変わりました。");
        }
    }
    void finish(bool checkResult) {
        progress("入力解除とNMIの進行を確認し、外部処理領域を元に戻しています…");
        require(selector()==0,"解除後に別の外部処理が選択されました。");
        const auto a=owned();
        // Compare the ticks only after the console has returned to idle.
        const int t=tick();
        delayFor(220);
        const int delta=(tick()-t)&65535;
        require(delta>=2 && delta<32768,"待機復帰後のNMI進行を確認できません。");
        require(owned()==a && selector()==0,"解除後の応答が安定していません。");
        line(QString("停止確認 = 応答不変 / 待機後のNMI +%1").arg(delta));
        guard(false);
        const bool quiet=pads();
        const auto ss=c.read("FE1000",20);
        record(ss);
        const auto diag=c.read("FF0C00",4);
        const auto g=c.read("FF0710",16);
        const bool savedResident=seenSlot==target && matchesEnd(g);
        require(idleState(ss) && (savedResident || (seenSlot==startSlot && g[11]==oldGates[11] && g[6]==oldGates[6])),
                "スロットの常駐または処理状態が変わりました。");
        line(QString("選択 = %1 → %2 / RAM上の番号 = %3 / 使用マスク = %4")
             .arg(startSlot).arg(seenSlot).arg(byteAt(g,11)).arg(byteAt(g,6)));
        line(QString("直近の組み合わせ = %1 / 復帰監視値 = %2 / 拒否回数 = %3")
             .arg(hexWord(wordAt(diag,2))).arg(byteAt(diag,1)).arg(byteAt(diag,0)));
        line(QString("ロードフラグ = %1 → %2 / 処理中の観測 = %3 / 最終状態 = 0")
             .arg(oldFlag).arg(byteAt(ss,19)).arg(sawBusy?"あり":"なし"));
        line("入力履歴 = "+words(wordAt(ss,8),wordAt(ss,10),wordAt(ss,6))+"（現在 / 前回 / 作業値）");
        checkChain();
        require(owned()==a,"復元前に外部処理領域が変化しました。");
        session();
        require(selector()==0,"復元前に別の処理と競合しました。");
        c.writeArea(original);
        require(area()==original && selector()==0,"元の外部処理領域との照合に失敗しました。");
        session();restored=true;
        line("外部処理領域 = 元の352バイトと一致");
        if(!checkResult) return;
        line(QString("配置からの経過 = %1 ms").arg(since.elapsed()));
        require(reason!=7,port+"入力の受け付けを確認できず、"+gesture+" は提示していません。"+
                (pad==1?QString("自動読取中は実機の1P入力が優先されることがあります。"):QString()));
        require(markers>=2 && markers<=8 && handshake==2,"実機での準備入力の確認が不足しています。");
        require(!forced && released && shown==1 && reason==1,"1回の入力提示と自動解除の両方を確認できません。");
        require(quiet && !shortcutHeld(ss),"実機入力の解放を確認できません。");
        require(diag[1]==0,"実機で復帰処理のタイムアウトが記録されました。");
        require(savedResident,"選択番号または常駐番号を確認できません。");
        require(wordAt(diag,2)==combination,port+"の入力履歴が要求と一致しません。");
        if(switching) {
            require(wordAt(ss,8)!=combination,"スロット入力の解除を確認できません。");
            return;
        }
        if(saving) {
            require(!savedBlock.isEmpty(),"4番への新しい保存成功の記録がありません。ロードできません。");
            require(byteAt(ss,19)==0,"保存後にロードフラグが0になったことを確認できません。ロードは行いません。");
            require(wordAt(diag,2)==0x1010,"実機が記録した組み合わせが Start＋R と一致しません。");
            return;
        }
        require(oldFlag!=1 || sawBusy,"連続ロードの処理中状態を観測できません。再送せず実機の画面を確認してください。");
        require(byteAt(ss,19)==1,"ロードフラグの変化を確認できません。実機の画面をご確認ください。");
        require(wordAt(diag,2)==0x1020,"実機が記録したボタンの組み合わせが Start＋L と一致しません。");
    }
    void details() {
        line(QString("CMD 2BFE = %1回変化（参考） / 2BFF = %2件 / 照合 %3回")
             .arg(transitions).arg(lastFF).arg(checks));
    }
    void execute() {
        try {
            install();arm();awaitRelease();finish(true);
        } catch(const QString &why) {
            if(!armed) line(gesture+" = 未送信");
            if(armed && released && shown==0 && reason>=2) line(gesture+" は提示せずに停止しました。");
            else if(armed) line("再送しません。実機の画面とログを確認してください。");
            if(armed && saving) line("中断時もSDの4番が更新された可能性があります。電源を切らず、再送しないでください。");
            if(armed && !released) line(QString("外部処理の解除 = 未確認 / 最終選択値 = %1").arg(lastSel<0?"不明":QString::number(lastSel)));
            if(staged && !restored) line("外部処理領域の復元 = 未確認。再実行せず、通信とSD処理の終了後、ROM一覧からゲームを起動し直してください。");
            details();throw;
        }
        details();
    }
};
