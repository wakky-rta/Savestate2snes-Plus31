// SPDX-License-Identifier: GPL-3.0-or-later
// Included by Bridge. Each run owns one loopback session and one operation.
// Never update a slot number, presence mask, staging flag, or input setting by USB.
void writeArea(const Bytes &b) {
    require(directTx && b.size()==352,"外部処理用データのサイズが一致しません。");
    send("PutAddress",{"DF0100","160"});
    require(ws.sendBinaryMessage(b)==352,"外部処理用データを送れません。");
}
void setSelector(bool active) {
    require(directTx,"直接操作を開始できません。");
    send("PutAddress",{"DF0040","1"});
    require(ws.sendBinaryMessage(Bytes(1,char(active)))==1,"外部処理の選択を送れません。");
}
// A5 identifies the 2P filter, not the list of accepted external gestures.
// Read the *loaded* menu in the SNES space. Never write the descriptor or JSL.
bool externalSlotSupport(bool describe) {
    const auto marker=read("C1F516",16).toHex(),init=read("C0B22A",4).toHex();
    const bool ok=marker=="5032534c4f5430310028002100240022" && init=="2226f5c1";
    if(describe || !ok)
        r.log+=QString("PADSELECT_SLOT=%1  C1F516=%2  C0B22A=%3\n")
            .arg(ok?"P2SLOT01":"UNAVAILABLE").arg(QString::fromLatin1(marker)).arg(QString::fromLatin1(init));
    return ok;
}
void verifySlotProfile() {
    // Keep using the *original* number until the return has been verified.
    if(directTag==0xa5 && r.slot!=4)
        require(externalSlotSupport(false),"2P番号切替の識別情報が変化しました。操作を中止します。");
}
void directCheck() {
    const auto &cfg=cfgNow, &g=gNow, &s=ssNow, &nb=nbNow;
    require(r.gameId==expectedGame && !expectedGame.isEmpty(),"接続確認時とゲームが異なります。");
    require(r.core=="SNES" && !(byteAt(nb,6)&0x04),"Windowsからの直接操作は通常コア限定です。");
    require(!host(nb) && (nb[24]&1) && !(nb[6]&16) && read("FF0364",2).toHex()=="0100",
            "RAをON、HardcoreをOFFにし、実績ホストや他のUSBツールを閉じてください。");
    require(g[0]==1 && cfg[0x13d]==1 && cfg[18]==1 && cfg[0x1d3]==1 &&
            wordAt(cfg,0x147)==0x4230 && wordAt(read("FF0704",2),0)==0x4230,
            "ゲーム中メニュー・ボタン・2Pでも操作をON、メニューキーを標準にしてください。");
    require(standard(s),"直接操作は標準割り当てと3.1標準の制御値に限ります。");
    require(byteAt(s,15)>=1 && byteAt(s,15)<=4 && byteAt(g,6)<16 && byteAt(g,11)<=4,
            "待機中のステート番号を確認できません。");
    require(wordAt(s,0)!=0x0101,"実機の初回入力処理が未完了です。ゲーム内メニューを閉じてください。実機で一度スロットを選択し、選択番号を確認してください。");
    const auto &request=*currentJob;
    const int controller=byteAt(s,18),tag=byteAt(cfg,0xb8);
    require((request.pad==1 || request.pad==2) && (request.slotPad==1 || request.slotPad==2),
            "入力元の指定が正しくありません。");
    // Match the per-game runtime values. Never synthesize a physical second pad.
    require((controller==1 && (tag==0 || tag==0xa5)) || (controller==3 && tag==0),
            "対応していないコントローラー設定です。");
    const bool stateAction=request.action==Action::Push || request.action==Action::Make;
    const bool slotAction=r.slot!=4;
    const bool usesP1=(stateAction && request.pad==1) || (slotAction && request.slotPad==1);
    if(controller==3)
        require((!stateAction || request.pad==1) && (!slotAction || request.slotPad==1),
                "実機が1P限定です。必要な操作の入力元を1Pに合わせてください。");
    if(tag==0xa5) {
        require(!stateAction || request.pad==2,"実機が2P限定です。保存・ロードの入力元を2Pにしてください。");
        require(!slotAction || request.slotPad==2,"実機が2P限定です。番号変更・復帰の入力元を2Pにしてください。");
        require(!slotAction || r.externalSlots,"PadSelect の2P限定で自動切替の対応を確認できません。実機の2Pで先に4番を選んでください。");
        verifySlotProfile();
        require(!(stateAction || slotAction) || (byteAt(read("F90700",1),0)&1),
                "PadSelect の2P限定設定にはゲーム側のパッド自動読取が必要です。");
    }
    if(directMode<0) {
        directMode=controller;directTag=tag;
        r.log+=QString("SAVE/LOAD=%1P  SLOT/RETURN=%2P  CTRL=%3  TAG=%4\n")
            .arg(request.pad).arg(request.slotPad).arg(controller).arg(tag,2,16,QChar('0'));
        if(usesP1 && (byteAt(read("F90700",1),0)&1))
            r.log+="1P実験機能  自動読取が有効です。実パッドの再読取で入力が反映されない場合があります。\n";
    } else require(controller==directMode && tag==directTag,"入力元の設定が変わりました。");
    const auto diag=read("FF0C00",4);
    require(knownBefore(s,diag) && !shortcutHeld(s),"待機中のステート情報、入力履歴または復帰監視値を確認できません。");
    require(!(g[11]==4 && !(g[6]&8)),"SDに4番がないのにRAMの番号が4です。操作を中止します。");
    const auto id=read("2BC0",8,"CMD"), hx=read("2A18",4,"CMD");
    const auto menu=read("C0FF02",7);
    const int board=byteAt(id,4)&15;
    require(id.left(3).toHex()=="53ac03" && (board==1 || board==2) && (id[3]&1) && !(id[3]&0x14),
            "対応するMk.IIIのフックを識別できません。");
    require(menu.left(2)=="S2" && byteAt(menu,2)>0 && byteAt(menu,2)<255 && (menu[3]&1) &&
            (menu[3]&8) && byteAt(menu,6)==0xc1 && hx[0]==0x22 && hx.mid(1)==menu.mid(4),
            "2P入力の呼び出しを確認できません。別の入力元には切り替えません。");
    const auto entry=read("2AD8",7,"CMD"), code=read("DF0000",25);
    require(entry.toHex()=="220000dfeaea60" && byteAt(read("2BFE",2,"CMD"),1)==1 &&
            sha(code)=="49db54540b3ad15ba8014681e875532cb2bcd8c40abd77cfdf821e256e616be1" &&
            !read("DF0040",1).at(0),"3.1の外部処理が使用中か設定が異なります。");
    if(directId.isEmpty()) {
        directId=id;directEntry=entry;directDispatch=code;directHx=hx;
        const int start=wordAt(read("F90440",2),0);
        delayFor(160);
        const int dt=(wordAt(read("F90440",2),0)-start)&65535;
        require(dt>=2 && dt<32768,"NMIの進行を確認できません。ゲーム中メニューを閉じてください。");
        r.log+=QString("DIRECT  Mk.III  NMI +%1  original=%2  flag=%3\n").arg(dt).arg(r.slot).arg(byteAt(s,19));
    } else {
        require(id==directId && entry==directEntry && code==directDispatch && hx==directHx,
                "実機または外部処理の設定が変化しました。");
    }
    require(padIdle(wordAt(read("2BF0",2,"CMD"),0)) && read("FF07E2",4)==Bytes(4,0),
            "実機入力を検出しました。マウスとパッドから手を離してください。");
    const auto after=read("FF41C0",512);
    require(!host(after) && after.left(448)==nb.left(448),"ゲームまたはイベント履歴が変わりました。");
    const auto post=read("FE1000",20),endG=read("FF0710",16);
    require(idleState(post) && standard(post) && post[15]==s[15] && post[19]==s[19] &&
            endG[6]==g[6] && endG[11]==g[11] && !shortcutHeld(post) &&
            !read("DF0040",1).at(0),"直接操作の確認中に実機の状態が変わりました。");
}
Snapshot pulse(const Job &job,Pulse action,int target,const Snapshot &from) {
    require(snapshot()==from,"直接操作の直前にゲームや記録が変化しました。");
    const int selected=byteAt(ssNow,15),flag=byteAt(ssNow,19);
    require(action==Pulse::Slot ? (selected!=target && (selected==4 || target==4)) :
            target==4 && selected==4,"想定外のスロット変更を中止しました。");
    require(action!=Pulse::Load || ((gNow[6]&8) && byteAt(gNow,11)==4),"4番の一時データを確認できません。");
    const auto ctl=read("2BFE",2,"CMD");
    require(ctl[1]==1,"外部処理の件数が変わりました。");
    Probe probe{*this,r,nbNow,gNow,directId,directDispatch,directEntry,ctl,directHx,
                job,action,selected,target,flag};
    const auto label=action==Pulse::Slot?QString("SLOT%1").arg(target):
                     action==Pulse::Save?QString("SAVE"):QString("LOAD");
    r.log+="\n【"+probe.port+" "+label+"】 "+probe.gesture+"\n";
    try {
        probe.execute();
        const auto post=snapshot();
        const auto published=probe.saving?probe.savedBlock:probe.nb.left(448);
        require(post.id==from.id && nbNow.left(448)==published && byteAt(ssNow,15)==target &&
                probe.matchesEnd(gNow) && byteAt(ssNow,19)==probe.lastMode,
                "直接操作後のゲーム、履歴、選択、常駐のいずれかが変わりました。");
        r.log+=label+"_RESULT=PASS\n";
        return post;
    } catch(const QString &) {
        r.log+=label+"_RESULT=STOP\n";
        throw;
    }
}
void directExecute(const Job &job, Snapshot current) {
    auto progress=[&](const QString &text){ if(job.progress) job.progress(text); };
    const int original=r.slot;
    const bool make=job.action==Action::Make, load=job.action==Action::Push;
    require(make || load || job.action==Action::Pull,"未対応の操作です。");
    if(load) require(sane(job.payload),"320 KiBのステートを確認できません。");
    if(!make) {
        require(gNow[6]&8,"SDの4番が空きです。先にMakeで練習用の保存を作成してください。");
        if(original==4) require(byteAt(gNow,11)==4,"4番がRAMにありません。メニューを閉じて4番を選び直してください。");
    }
    const bool originalEmpty=!(byteAt(gNow,6)&(1<<(original-1)));
    bool switched=false;
    try {
        if(original!=4) {
            progress(QString("%1Pで4番を選択しています…").arg(job.slotPad));
            current=pulse(job,Pulse::Slot,4,current);
            switched=true;
        } else r.log+="4番選択済み。再選択を省略します。\n";
        if(make) {
            progress("4番を保存しています。実機を操作しないでください。");
            current=pulse(job,Pulse::Save,4,current);
        }
        require(byteAt(ssNow,15)==4 && (gNow[6]&8) && byteAt(gNow,11)==4,
                "4番のファイルと実機の一時データの一致を確認できません。");
        if(load) {
            progress("4番の一時領域へ転送し、320 KiBを照合しています…");
            readImage(0x10000);
            require(snapshot()==current,"転送準備中に状態が変わりました。");
            put(job.payload,current);
            r.putStarted=false;
            r.log+="TRANSFER=VERIFIED (320 KiB)\n";
            // Never select 4 again after staging. That would read back SD.
            current=pulse(job,Pulse::Load,4,current);
        } else {
            progress("4番のステートをPCに取り込み、2回の読み取りを照合しています…");
            const auto data=readImage(0x10000);
            require(snapshot()==current,"取り込み中に実機の状態が変わりました。");
            require(data==readImage(0x8000),"2回の読み取りが一致しません。");
            require(snapshot()==current,"取り込みの照合中に状態が変わりました。");
            r.payload=data;
            r.log+="CAPTURE=VERIFIED (320 KiB)\n";
        }
    } catch(const QString &why) {
        if(switched || original!=4)
            throw why+QString("\n元の番号は%1番です。現在の番号を確認してください。異常時の自動再送はありません。").arg(original);
        throw;
    }
    // Restore the original selection only after checking the completed action.
    // A verified capture must not be discarded just because restoration failed.
    if(switched) {
        progress(QString("%1Pで元の%2番に戻しています…").arg(job.slotPad).arg(original));
        try { current=pulse(job,Pulse::Slot,original,current); }
        catch(const QString &why) {
            r.warning=QString("主操作は確認済みですが元の%1番への復帰は未確認です。再送せず番号と診断ログを確認し、「接続確認」を押してください。\n%2")
                .arg(original).arg(why);
            r.log+="RESTORE_RESULT=STOP\n"+r.warning+"\nDIRECT_RESULT=PARTIAL\n";
            return;
        }
        if(originalEmpty)
            r.warning=QString("元の%1番は空きです。番号だけ戻りました。RAMには4番の内容が残る場合があります。空き番号を手動ロードしないでください。").arg(original);
    }
    r.restored=true;
    r.log+=QString("元の番号 = %1 / 最終選択 = %2\n").arg(original).arg(byteAt(ssNow,15));
    if(!r.warning.isEmpty()) r.log+=r.warning+"\n";
    r.log+="RESTORE_RESULT=PASS\nDIRECT_RESULT=PASS\n";
}
