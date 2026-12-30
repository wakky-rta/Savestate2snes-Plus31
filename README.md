# Savestate2snes Plus31 v0.5.2

[English](#english) · [Windows x64 試験版をダウンロード](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2) · [操作ガイド](Plus31/PLUS31.md) · [ビルドと試験](Plus31/PUBLISH.md) · [変更履歴](CHANGELOG.md)

## 概要

SD2SNES+ 3.1 と QUsb2Snes を使い、スーパーファミコン実機の練習地点を Windows x64 PC で管理する非公式ツールです。ゲームごとに複数の地点を PC に保存し、選んだ場面から練習を再開できます。

**練習用に SD のステートスロット4番を確保してください。** 実機のスロットは1〜4番で、Plus31 はどちらの操作方法でも4番を使います。新規セーブで以前の4番は上書きされます。PC への取り込みが失敗しても、以前の内容には戻りません。

- **手動操作（初期設定）** では、実機のコントローラーでスロットを選び、セーブ・ロードします。Super FX は手動操作専用です。
- **直接操作** では、PC から実機にショートカットを送ります。FXPAK PRO（Mk.III）と通常の SNES コアが必要です。

対象ファームウェアは **SD2SNES+ 3.1 限定** です。v0.5.2 は未署名のプレリリースで、この版の SFC 実機での動作は未確認です。

## 開発の意図・背景

RTA の練習では、難しい場面をいくつも PC に残し、試したい地点を選んですぐに再開できると便利です。[SD2SNES+ 3.1](https://github.com/ludufre/sd2snes/tree/v3.1) は [公式ファームウェア](https://sd2snes.de/blog/downloads) をベースに、ゲーム中メニュー、ゲーム別の設定、画像付きのステート一覧など、実機での練習に役立つ機能を拡充しています。

従来の Savestate2snes v0.9.1 は、3.1 ではセーブ・ロードの要求を旧方式のアドレスに送ってしまいます。**バージョン判定を直して正しいアドレスに要求を書き込んでも、コントローラーが無入力のときはセーブ・ロードが始まりません。** 3.1 は先にボタン入力を調べ、該当する入力がなければ PC からの要求を読む前に処理を終えるためです。

そこで、USB でステートデータを転送しつつ、PC だけでセーブ・ロードも開始できるように Plus31 を開発しました。原版の「Patch ROM」は不要です。

## 使い方・クイックスタート

### 1. 実機と PC を用意する

1. SD カードの `sd2snes/states` と `sd2snes/saves`、PC のステートをバックアップし、4番を練習用に確保します。
2. 未導入の場合は本体の電源を切り、[v3.1 の配布 ZIP](https://github.com/ludufre/sd2snes/releases/tag/v3.1) 内の `sd2snes` フォルダーを一式、SD カード直下にコピーします。すでに 3.1 を使用している場合は再導入不要です。
3. Windows PC に [QUsb2Snes](https://github.com/Skarsnik/QUsb2snes/releases) を別途用意し、SD2Snes サポートを有効にします。
4. [v0.5.2 の Assets](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2) から **`Savestate2snes-Plus31-v0.5.2-win64.zip`** をダウンロードし、書き込み可能なフォルダーにすべて展開します。DLL とプラグインの配置は変えません。ソースから作成する場合はリポジトリ全体を取得し、[ビルド手順](Plus31/PUBLISH.md)に従います。リポジトリのソースには EXE、DLL、QUsb2Snes、ファームウェア、ゲームデータは含まれません。

### 2. SD2SNES+ 3.1 で対象ゲームを設定する

ROM 一覧で対象の `.sfc` または `.smc` にカーソルを合わせ、**Y → ゲーム設定** を開きます。ゲーム情報画面を開いている場合は **L** でも入れます。ここでの変更は選んだゲームだけに適用されます。「標準」の項目は全体設定を引き継ぎます。「ゲーム中の設定」と「ステートセーブの設定」を全ゲームで共通にする場合は、ROM 一覧で **X → 設定** から変更できます。

| ゲーム設定内のメニュー | 項目 | 直接操作 | 手動操作 |
| --- | --- | --- | --- |
| ゲーム中の設定 | ゲーム中フック | ON | ON |
| ゲーム中の設定 | ゲーム中のボタン操作 | ON | 任意 |
| ゲーム中の設定 | 2Pコントローラーでも操作 | ON | 2P を使う場合は ON |
| ゲーム中の設定 | ゲーム中メニュー | ON | 任意 |
| ステートセーブの設定 | ゲーム中のステートセーブ | ON | ON |
| ステートセーブの設定 | ステートスロット | ON | ON |
| RetroAchievements | 有効 | ON | OFF で可 |
| RetroAchievements | モード | Softcore | 有効時は Softcore |

> **「sd2snes+ Linkが見つかりません」と表示された場合**
>
> X から開くメインメニューの「Link」は専用機器の設定画面です。ROM 一覧に戻り、**対象ゲームで Y → ゲーム設定 → RetroAchievements** と進んでください。「有効」を先に ON にし、「モード」で Softcore を選びます。

- 直接操作では、PC 側の入力元が 1P でも「2Pコントローラーでも操作」を ON にします。[PadSelect](https://github.com/wakky-rta/PadSelect) で 2P に限定する場合は「ゲーム中のステートセーブ」を `ON: 2P` にします。
- 直接操作では実績クライアントを終了し、sd2snes+ Link 機器を外してください。実績の送信はなく、アカウント登録も不要です。Hardcore では利用できません。
- 直接操作の標準キーは、セーブが **Start＋R**、ロードが **Start＋L**、スロット選択が **Select＋十字キー**、ゲーム中メニューが **L＋R＋Y＋左** です。ゲーム別の割り当てで **X＋R／X＋L** などに変わっている場合は、標準に戻すか手動操作を使います。
- A で変更を確定し、B で設定画面を閉じて ROM 一覧からゲームを起動します。設定はゲーム起動時に反映されます。実行中だった場合は起動し直してください。Link Play や自動 IPS/BPS パッチを使った状態では接続確認が通りません。

### 3. PC から接続して保存先を選ぶ

1. データ通信対応の USB ケーブルでカートリッジと PC を接続し、QUsb2Snes を起動します。タスクトレイの **Devices** で SD2SNES / FXPAK が1台だけ認識されていることを確認し、QUsb2Snes は起動したままにします。
2. 書き込み可能なフォルダーから `Savestate2snes-Plus31.exe` を起動します。接続先の初期値は `127.0.0.1:23074` です。ゲーム中メニューを閉じて **接続確認** を押し、対象の ROM 名、スロット番号、キー割り当てを確認します。「初回入力待ち」の場合は実機で一度スロットを選択し、手を離して再確認します。
3. **Path of savestates** でゲーム別フォルダーの親を指定し、**Game** と **Categories** を選びます。初めて使う場合は **New Game** でゲームを作成し、カテゴリ欄を右クリックして **Add category** を選びます。
4. 直接操作を使う場合は **Windows から直接操作** にチェックを入れます。通常は「保存・ロード」「番号変更・復帰」を両方 **2P** にします。手動操作ではチェックを外し、実機で4番（標準は **Select＋左**）を選びます。実機で保存・ロードするタイミングは[操作ガイド](Plus31/PLUS31.md#操作の違い)を参照してください。

### 4. 練習地点を保存して復元する

「接続確認」は実機への書き込みを行いません。直接操作の条件は実行時にも検査します。**4番を上書きしてよいことを確認し、処理中は電源を切ったり USB を抜いたりしないでください。** 直接操作中はパッドやマウスから手を離します。

| PC で行う操作 | 直接操作（チェックあり） | 手動操作（チェックなし・初期設定） |
| --- | --- | --- |
| F9 · Make savestate（新規保存） | PC が実機にセーブ操作を送り、4番のデータを取り込む | PC が待機を開始。待機表示後に実機で **Start＋R** を押すと PC が取り込む |
| F5 · Load savestate（復元） | PC が転送・照合後にロード操作も送り、実機がその場面に戻る | PC で転送・照合が完了したら、4番を選び直さずに実機で **Start＋L** を押すとその場面に戻る |
| F7 · Save savestate（取り込み） | PC が4番の一時データを取り込む | 実機で4番を選んだ状態で、PC が同じ取り込みを行う |

1. 覚えやすい場面で **F9** を押します。手動の場合は「待機中」と表示されてから、実機で4番にセーブします。取り込み後に地点名を入力し、Enter で確定します。続けて F7 を押す必要はありません。
2. 少し進んでから保存した地点を選び、**F5** を押すか、地点をダブルクリックします。手動の場合は転送・照合の完了後、**4番を選び直さず、メニューも開かずに** 実機でロードします。4番を選び直すと SD のデータで転送内容が置き換わることがあります。
3. 保存した場面に戻ったことを確認します。直接操作では必要に応じて自動で4番に切り替え、正常終了時に元の**選択番号**に戻します。元の番号が空きの場合は、一時領域に4番のデータが残ることがあるため、その番号で手動ロードしないでください。手動では自分で番号を戻します。表のキーは標準設定です。手動で別の割り当てを使う場合は「接続確認」に表示されるキーに従います。

**F5 と F7 には SD 上の4番のステートが必要です。** F5 が書き換えるのは実機の一時データで、SD 上のステートファイルは更新しません。F7 は既存の一時データを取り込むため、F5 の直後は転送した内容を取り込む場合があります。SD のファイルを直接取り込むには、4番を選んだ状態で「Save savestate」を右クリックし「Save from SD」を選びます。4番が空の場合や手動で保存履歴を確認できない場合は、上書きしてよいことを確かめてから F9 で新しくセーブします。

### 設定と PadSelect の併用

「USB2Snes」タブ右側の「設定…」で、直接操作の F9（初期値は毎回確認）と両モードの F5・ダブルクリック（ゲームごとに初回確認）を個別に設定できます。直接操作の状態を次回も復元する設定は初期値が OFF です。設定は全ゲーム共通で EXE の隣の `Plus31.ini` に保存します。F9 の確認を非表示にすると直接操作で直ちに4番を上書きします。

2P 限定の直接操作では「保存・ロード」「番号変更・復帰」を両方 2P にします。ゲーム側のパッド自動読取が必要です。診断ログに `PADSELECT_SLOT=P2SLOT01` と出れば、1〜3番からの自動切替・復帰に対応しています。PadSelect v0.1.2 が公式 v3.1 から生成するメニューは v0.1.1 と同一です。`UNAVAILABLE` の場合は物理 2P で先に4番を選んでください。PC 側の選択は物理パッドの設定を変えません。1P 限定なら両方を 1P にします。1P 入力は実験機能で、実機がパッドを読み直すと操作が届かない場合があります。

## 内部処理の詳細

### 原版との違いと入力のタイミング

1. **要求の送信先**　原版は[バージョン番号の第2要素](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/usb2snes.cpp#L151-L170)を使って[制御先を選択](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L28-L39)します。`3.1` では `1` と判定して `0xFC2000` を選びます。3.1 の[セーブ・ロード要求フラグ](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.i65#L7-L10)はそれぞれ `0xFE1000` と `0xFE1001` です。
2. **実機での判定順序**　3.1 にも[要求フラグを読む処理](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L920-L941)は残っています。ただし、その手前に[コントローラー入力の判定](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L718-L761)があります。無入力のまま[原版と同じ方法でフラグを書いても](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L88-L119)、そのフラグは判定されません。

SD2SNES+ 3.1 には [RetroAchievements の外部クライアント用フック](https://github.com/ludufre/sd2snes/blob/v3.1/src/cheat.c#L111-L155)があります。ゲーム中、[ステートの入力判定より前](https://github.com/ludufre/sd2snes/blob/v3.1/snes/nmihook.a65#L73-L80)に処理を実行できる仕組みです。Plus31 はこれを一時的に利用し、スロット変更・セーブ・ロードに必要な[標準ショートカットを1回ずつ入力](Plus31/plus31/cpu/client.s#L139-L158)します。[直接操作](Plus31/plus31/direct.inc)では入力やメニューの状態を確認し、[各操作の終了時](Plus31/plus31/pulses.inc)に外部処理用領域を復元・照合します。

### ステートの転送と照合

- [接続と転送](Plus31/plus31/bridge.cpp)では、ローカルの QUsb2Snes に WebSocket で接続し、ファームウェア、ROM パス、コア、スロットと保存履歴を確認します。手動の F9 は開始後に発生した4番の新しいセーブを最長約2分待ちます。Esc で待機を解除できます。
- F9・F7 は 320 KiB の一時データを2回読み、一致を確認します。[PC の保存処理](Plus31/plus31/library.cpp)では本体の `.svt` とゲーム識別子、サイズ、SHA-256 などを記録した `.svt.json` をペアで扱います。移動時は両方をコピーしてください。`.svt` 単体は一覧表示のみです。SD 上の ROM パスやコアが変わると別ゲームと判定されることがあります。
- F5 は選んだペアを照合し、実機の一時領域へ 32 KiB ずつ10回に分けて書き込みます。ブロックごとに読み戻し、最後に全体を再照合してからロードに進みます。
- 診断ログの `PARTIAL` は主操作を確認できても元の番号への復帰を確認できなかった状態です。`STOP` でも保存や転送が済んでいる場合があります。すぐに再試行や手動ロードをせず、[復旧手順](Plus31/PLUS31.md#動作確認と復旧)を確認してください。

### 検証範囲とライセンス

v0.5.2 では Linux 上の Qt で設定保存、GUI と模擬通信を試験しました。[GitHub Actions](https://github.com/wakky-rta/Savestate2snes-Plus31/actions/runs/52595701260) では Windows x64 向けビルドと、Windows 上での起動、画面の応答、正常終了、ウィンドウ位置・サイズの保存を確認済みです。[実機試験](Plus31/PLUS31.md#検証範囲と出典)では v0.5.1 と PadSelect v0.1.1 を組み合わせ、1P マウス・2P 未接続で F7、F9、F5 と番号復帰を確認しました。

[Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35) をベースに、SD2SNES+ 3.1 向けの操作、通信、設定を追加しました。2026年12月30日改変。原作は Copyright (C) 2017 Sylvain "Skarsnik" Colinet。アプリは [GPL-3.0-or-later](License-GPL3.txt) で提供し、無保証です。[QtMain の表示](Plus31/plus31/QtMain-notice.txt) も参照してください。

## 免責事項

- 本プロジェクトの成果物は現状のまま提供されます。ご自身の責任でご利用ください。利用により生じたいかなる損害や不利益についても、法令で認められる範囲で、作者は一切の責任を負わず、補償も行いません。
- 十分なテストを行っていないため、不具合が残っている可能性があります。不具合をご報告いただいても、返信・調査・修正などの対応ができない場合があります。

---

# English

[Download the Windows x64 pre-release](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2) · [User guide](Plus31/PLUS31.md#english) · [Build and tests](Plus31/PUBLISH.md#english) · [Changelog](CHANGELOG.md#english)

## Overview

Savestate2snes Plus31 is an unofficial Windows x64 tool for managing practice points on a Super NES through SD2SNES+ 3.1 and QUsb2Snes. Keep multiple states per game on the PC and resume practice from a chosen scene.

**Reserve SD slot 4 for practice.** The console has four slots numbered 1–4. Plus31 always uses slot 4 in both modes. A new save overwrites the previous state in slot 4, even if the subsequent import to the PC fails.

- **Manual mode (default)** uses the physical controller to select a slot, save and load. Super FX supports manual mode only.
- **Direct control** sends shortcuts from the PC. It requires an FXPAK PRO (Mk.III) running the standard SNES core.

**Only SD2SNES+ 3.1 is supported.** Version 0.5.2 is an unsigned pre-release. Testing this version on a physical SNES is pending.

## Motivation and background

Speedrun practice is easier when you can keep several difficult sections on a PC and jump straight to the one you want to repeat. [SD2SNES+ 3.1](https://github.com/ludufre/sd2snes/tree/v3.1) builds on the [official firmware](https://sd2snes.de/blog/downloads) with features such as an in-game menu, per-game settings and savestate thumbnails.

The original Savestate2snes v0.9.1 sends save and load requests to a legacy address when it encounters 3.1. **Even with the address corrected, writing a request flag alone cannot start a save or load while the controller is idle.** Firmware 3.1 checks the button input first. With no matching input, it returns before reading the request.

Plus31 was developed to transfer states over USB and let users trigger saves and loads from the PC alone. The original “Patch ROM” step is unnecessary.

## Quick start and usage

### 1. Prepare your console and PC

1. Back up `sd2snes/states` and `sd2snes/saves` on the SD card and your states on the PC. Reserve slot 4 for practice.
2. If needed, power down the console and copy the entire `sd2snes` folder from the [v3.1 release ZIP](https://github.com/ludufre/sd2snes/releases/tag/v3.1) to the root of the SD card. Skip this step if you already use 3.1.
3. Install [QUsb2Snes](https://github.com/Skarsnik/QUsb2snes/releases) separately on Windows and enable SD2Snes support.
4. Download **`Savestate2snes-Plus31-v0.5.2-win64.zip`** from the [v0.5.2 release assets](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2). Extract the entire archive to a writable directory, keeping the DLLs and plugins in place. To build from source, get the entire repository and follow the [build instructions](Plus31/PUBLISH.md#english). The repository excludes executables, DLLs, QUsb2Snes, firmware and game data.

### 2. Configure the game in SD2SNES+ 3.1

Highlight the target `.sfc` or `.smc` file in the ROM browser and press **Y → Game options**. You can also press **L** on the game information screen. These settings apply only to the selected game. “Default” inherits the global value. To set global defaults for In-game Settings and Savestates Settings, press **X → Configuration** in the ROM browser.

| Game options submenu | Setting | Direct control | Manual mode |
| --- | --- | --- | --- |
| In-game Settings | In-game hook | ON | ON |
| In-game Settings | In-game buttons | ON | Optional |
| In-game Settings | Buttons on controller 2 | ON | ON if using 2P |
| In-game Settings | In-game menu | ON | Optional |
| Savestates Settings | In-game savestates | ON | ON |
| Savestates Settings | Savestate slots | ON | ON |
| RetroAchievements | Enabled | ON | May stay OFF |
| RetroAchievements | Mode | Softcore | Softcore if enabled |

> **If you see “sd2snes+ Link not found”**
>
> The Link entry in the X main menu is for the hardware accessory. Return to the ROM browser, highlight the game and use **Y → Game options → RetroAchievements**. Set Enabled to ON first, then select Softcore under Mode.

- Enable “Buttons on controller 2” for direct control even if the PC uses 1P. For 2P-only operation with [PadSelect](https://github.com/wakky-rta/PadSelect), set “In-game savestates” to `On: P2` (`ON: 2P` in Japanese).
- For direct control, close achievement clients and disconnect the sd2snes+ Link accessory. Plus31 does not submit achievements or require an account. Hardcore mode is unsupported.
- Direct control requires the standard shortcuts. Save with **Start + R**, load with **Start + L**, select a slot with **Select + D-pad** and open the in-game menu with **L + R + Y + Left**. If the game overrides the shortcuts with combinations such as **X + R / X + L**, restore the defaults or use manual mode.
- Confirm changes with A, back out with B and launch the game from the ROM browser. Settings take effect at game launch. Relaunch the game if it was already running. The connection check rejects Link Play and games with an automatic IPS/BPS patch applied.

### 3. Connect from the PC and choose a save directory

1. Use a data-capable USB cable to connect the cartridge to your PC and start QUsb2Snes. Check that exactly one SD2SNES / FXPAK is listed under **Devices** in the system tray. Leave QUsb2Snes running.
2. Start `Savestate2snes-Plus31.exe` from a writable directory. The default endpoint is `127.0.0.1:23074`. Close the in-game menu and select **接続確認** (check connection). Check the ROM name, slot number and shortcuts. If the app reports 初回入力待ち (waiting for first input), select a slot on the console, release the controls and check the connection again.
3. Set **Path of savestates** to the directory containing the game folders, then select a game under **Game** and a category under **Categories**. For a new library, choose **New Game**, then right-click in the category panel and choose **Add category**.
4. For direct control, check **Windows から直接操作**. Normally set both 保存・ロード (save/load) and 番号変更・復帰 (slot selection/return) to **2P**. For manual mode, clear the checkbox and select slot 4 on the console (**Select + Left** by default). See the [user guide](Plus31/PLUS31.md#actions) for when to save and load on the console.

### 4. Save and restore a practice point

The connection check does not write to the console. Plus31 also checks direct control requirements at execution time. **Confirm that you can overwrite slot 4. Leave the power and USB cable connected during operations.** Keep your hands off the controller and mouse during direct control.

| PC action | Direct control (checked) | Manual mode (unchecked by default) |
| --- | --- | --- |
| F9 · Make savestate | The PC triggers a save on the console and imports slot 4. | The PC starts waiting. Press **Start + R** on the controller when prompted to save and start the import. |
| F5 · Load savestate | The PC transfers and verifies the state, then triggers the load on the console. | The PC transfers and verifies the state. After verification, press **Start + L** on the controller without reselecting slot 4. |
| F7 · Save savestate | The PC imports the current slot 4 buffer. | Select slot 4 on the console first. The PC performs the same import. |

1. At a recognizable point, press **F9**. In manual mode, wait until you see 待機中 (waiting), then save to slot 4 on the console. After the import, name the point and press Enter. No additional F7 press is needed.
2. Play a little further. Select the point and press **F5**, or double-click it. In manual mode, wait for transfer and verification to finish, then load on the console **without reselecting slot 4 or opening the menu**. Reselecting the slot can replace the transferred state with the copy on the SD card.
3. Check that you are back at the saved scene. Direct control automatically switches to slot 4 if needed and restores the previous **slot number** on success. If the original slot was empty, the buffer may still contain slot 4 data. Avoid manually loading that empty slot. In manual mode you switch back yourself. The table shows the default bindings. For custom shortcuts in manual mode, follow the keys shown by 接続確認.

**F5 and F7 require a state in SD slot 4.** F5 replaces the console buffer and leaves the state file on the SD card unchanged. F7 imports the current buffer, so immediately after F5 it may capture the transferred state. To read the SD file directly, select slot 4, right-click “Save savestate” and choose “Save from SD”. If slot 4 is empty or the app cannot verify the save history in manual mode, confirm you can overwrite slot 4 before making a fresh save with F9.

### Preferences and PadSelect

Open 設定… (settings) to the right of the USB2Snes tab. The defaults ask before each direct F9 save and the first F5 or double-click load per game in both modes. Configure these prompts independently. Restoring the previous direct-control setting at startup is off by default. Settings apply to all games and persist in `Plus31.ini` next to the EXE. Disabling the F9 prompt lets direct saves overwrite slot 4 immediately.

For 2P-only direct control, set both save/load and slot selection/return to 2P. The game must enable automatic controller reading. If the diagnostic log shows `PADSELECT_SLOT=P2SLOT01`, automatic switching from slots 1–3 and back is supported. For the official v3.1 input, PadSelect v0.1.2 produces the same menu as v0.1.1. If the log shows `UNAVAILABLE`, first select slot 4 with the physical 2P controller. PC settings leave physical controller settings unchanged. For 1P-only operation, set both to 1P. This input is experimental and can be lost if the console reads the physical controller again.

## Implementation details

### Request handling and input timing

1. The original client uses the [minor version](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/usb2snes.cpp#L151-L170) to [choose the control address](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L28-L39). For `3.1` it reads `1` and selects `0xFC2000`. The [save and load flags in 3.1](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.i65#L7-L10) are at `0xFE1000` and `0xFE1001` respectively.
2. The [request flag check](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L920-L941) still exists in 3.1, but the [controller input check](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L718-L761) runs first. With the controller idle, the handler never reaches the flag written by the [original request method](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L88-L119).

Firmware 3.1 provides a [hook for external RetroAchievements clients](https://github.com/ludufre/sd2snes/blob/v3.1/src/cheat.c#L111-L155) that runs [before the savestate handler checks input](https://github.com/ludufre/sd2snes/blob/v3.1/snes/nmihook.a65#L73-L80). Plus31 temporarily uses this hook to [send each required shortcut once](Plus31/plus31/cpu/client.s#L139-L158) for slot selection, saving or loading. [Direct control](Plus31/plus31/direct.inc) checks input and menu status. At the end of [each operation](Plus31/plus31/pulses.inc), it restores and verifies the external client memory area.

### State transfer and verification

- The [USB bridge](Plus31/plus31/bridge.cpp) opens a WebSocket to the local QUsb2Snes server and checks firmware, ROM path, core, slot and save history. Manual F9 waits up to about two minutes for a new slot 4 save made after the wait begins. Press Esc to cancel the wait.
- F9 and F7 read the 320 KiB buffer twice and compare both copies. The [PC library](Plus31/plus31/library.cpp) pairs the `.svt` state with a `.svt.json` file containing the game ID, size, SHA-256 and other metadata. Copy both files when moving states. A standalone `.svt` can only be listed. Changing the ROM path on the SD card or switching cores can change the game ID.
- F5 validates the selected pair and writes the state to the console buffer in ten 32 KiB blocks. It reads back each block and then compares the entire buffer again before loading.
- A diagnostic result of `PARTIAL` means the main operation succeeded but the previous slot selection could not be verified. A save or transfer may already have occurred even with `STOP`. Follow the [recovery instructions](Plus31/PLUS31.md#verification-and-recovery) before retrying or loading manually.

### Test coverage and license

Version 0.5.2 was tested on Linux with Qt for settings persistence, GUI behavior and simulated communication. [GitHub Actions](https://github.com/wakky-rta/Savestate2snes-Plus31/actions/runs/52595701260) built the Windows x64 release and verified startup, window responsiveness, clean shutdown and saving window position and size on Windows. The [physical console test](Plus31/PLUS31.md#test-coverage-and-credits) covered F7, F9, F5 and slot restoration using v0.5.1 with PadSelect v0.1.1, a 1P mouse and no 2P controller.

Based on [Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35). Modified 2026-12-30 to add controls, communication and preferences for SD2SNES+ 3.1. Original work Copyright (C) 2017 Sylvain "Skarsnik" Colinet. The application is provided under [GPL-3.0-or-later](License-GPL3.txt) without warranty. See also the [QtMain notice](Plus31/plus31/QtMain-notice.txt).

## Disclaimer

- This project is provided “as is”. Use it at your own risk. To the extent permitted by applicable law, the author accepts no liability and provides no compensation for any damage, loss or other adverse consequences arising from its use.
- Testing has been limited, and bugs may remain. The author may be unable to respond to bug reports, investigate issues or provide fixes.
