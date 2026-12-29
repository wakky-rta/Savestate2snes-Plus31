# Savestate2snes Plus31 v0.5.2

SD2SNES+ 3.1 と QUsb2Snes を使い、スーパーファミコン実機の練習地点を Windows PC で管理する非公式ツールです。ゲームごとに複数の地点を PC に保存し、選んだ場面から練習を再開できます。

**Plus31 は、SD2SNES+ 3.1 標準の4つのステートセーブスロット（1〜4番）のうち、4番を固定で使います。** 新しい場面をセーブすると SD カードの4番を上書きするため、大切なデータは先にバックアップしてください。

[Windows x64 試験版をダウンロード](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2) · [操作ガイド](Plus31/PLUS31.md) · [ビルドと試験](Plus31/PUBLISH.md) · [変更履歴](CHANGELOG.md) · [English](#english)

## 「直接操作」と「手動操作」の違い

違いは **実機のショートカットを誰が入力するか** です。どちらも PC が4番を使ってステートの転送と照合を行います。メイン画面の「Windows から直接操作」で切り替えます。

| PC で行う操作 | 直接操作（チェックあり） | 手動操作（チェックなし・初期設定） |
| --- | --- | --- |
| F9 · Make savestate（新規保存） | PC が実機にセーブ操作を送り、4番のデータを取り込む | PC が待機を開始。待機表示後に実機で **Start＋R** を押すと PC が取り込む |
| F5 · Load savestate（復元） | PC が転送・照合後にロード操作も送り、実機がその場面に戻る | PC で転送・照合が完了したら、4番を選び直さずに実機で **Start＋L** を押すとその場面に戻る |
| F7 · Save savestate（取り込み） | PC が4番の一時データを取り込む | 実機で4番を選んだ状態で、PC が同じ取り込みを行う |

- **直接操作** では、必要に応じて PC が4番を選び、処理が正常に終わると元の選択番号に戻します。例えば1番から F5 を使うと、選択は1番に戻り、画面は PC からロードした場面のままです。
- **手動操作** では、先に実機のコントローラーで4番を選びます（標準は **Select＋左**）。元の番号に戻す操作も自分で行います。表のボタンは標準設定です。ゲーム別に異なる場合は「接続確認」に表示されたキーを使います。

**F5 は4番の一時データを置き換えますが、SD 上の4番のファイルは更新しません。** F7 は既存データの取り込み専用です。4番が空の場合は、先に F9 で練習用のステートを作ります。

## 開発の経緯

RTA の練習では、難しい場面をいくつも PC に残し、試したい地点を選んですぐに再開できると便利です。[SD2SNES+ 3.1](https://github.com/ludufre/sd2snes/tree/v3.1) は [公式ファームウェア](https://sd2snes.de/blog/downloads) をベースに、ゲーム中メニュー、ゲーム別の設定、画像付きのステート一覧など、実機での練習に役立つ機能を拡充しています。

従来の Savestate2snes v0.9.1 は、3.1 ではセーブ・ロードの要求を旧方式のアドレスに送ってしまいます。**バージョン判定を直して正しいアドレスに要求を書き込んでも、コントローラーが無入力のときはセーブ・ロードが始まりません。** 3.1 は先にボタン入力を調べ、該当する入力がなければ PC からの要求を読む前に処理を終えるためです。

そこで、USB でステートデータを転送しつつ、PC だけでセーブ・ロードも開始できるように Plus31 を開発しました。原版の「Patch ROM」は不要です。

<details>
<summary>バージョン判定だけでは解決しない理由（ソースコード）</summary>

1. **要求の送信先**　原版は[バージョン番号の第2要素](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/usb2snes.cpp#L151-L170)を使って[制御先を選択](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L28-L39)します。`3.1` では `1` と判定して `0xFC2000` を選びます。3.1 の[セーブ・ロード要求フラグ](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.i65#L7-L10)はそれぞれ `0xFE1000` と `0xFE1001` です。
2. **実機での判定順序**　3.1 にも[要求フラグを読む処理](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L920-L941)は残っています。ただし、その手前に[コントローラー入力の判定](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L718-L761)があります。無入力のまま[原版と同じ方法でフラグを書いても](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L88-L119)、そのフラグは判定されません。

</details>

## 直接操作で RetroAchievements を有効にする理由

3.1 には [RetroAchievements の外部クライアント用フック](https://github.com/ludufre/sd2snes/blob/v3.1/src/cheat.c#L111-L155)があります。ゲーム中、[ステートの入力判定より前](https://github.com/ludufre/sd2snes/blob/v3.1/snes/nmihook.a65#L73-L80)に処理を実行できる仕組みです。Plus31 はこれを一時的に利用し、スロット変更・セーブ・ロードに必要な[標準ショートカットを1回ずつ入力](Plus31/plus31/cpu/client.s#L139-L158)します。処理後は使用した領域を元に戻します。

- **直接操作**では、実機の **RetroAchievements を ON、モードを Softcore** にします。Hardcore では直接操作を使用できません。アカウント登録やログインは不要で、実績の送信も行いません。実績クライアントは終了し、sd2snes+ Link 機器は接続せず、カートリッジの USB 端子を PC に接続してください。
- **手動操作**では、実機のコントローラーで入力するため、RetroAchievements は OFF のままで使えます。Super FX は手動操作専用です。

## 初回の準備

### 1. 実機と PC を用意する

1. SD カードの `sd2snes/states` と `sd2snes/saves`、PC のステートをバックアップし、4番を練習用に確保します。
2. 直接操作には FXPAK PRO（Mk.III）と通常の SNES コアで動くゲームを使います。対象ファームは **3.1 限定** です。未導入の場合は電源を切り、[v3.1 の配布 ZIP](https://github.com/ludufre/sd2snes/releases/tag/v3.1) 内の `sd2snes` フォルダーを一式、SD カード直下にコピーします。すでに 3.1 を使用している場合は再導入不要です。
3. Windows PC に [QUsb2Snes](https://github.com/Skarsnik/QUsb2snes/releases) を用意し、SD2Snes サポートを有効にします。Plus31 をソースから使う場合は、このフォルダー全体を取得し、[ビルド手順](Plus31/PUBLISH.md) に従って Windows x64 版を作成します。ソース版には EXE、DLL、QUsb2Snes、ファームウェア、ゲームデータは含まれません。

### 2. SD2SNES+ 3.1 で対象ゲームを設定する

ROM 一覧で対象の `.sfc` または `.smc` にカーソルを合わせ、**Y → ゲーム設定** を開きます。ゲーム情報画面を開いている場合は **L** でも入れます。ここでの変更は選んだゲームだけに適用されます。「標準」の項目は全体設定を引き継ぎます。「ゲーム中の設定」と「ステートセーブの設定」を全ゲームで共通にする場合は、ROM 一覧で **X → 設定** から変更できます。

| ゲーム設定内のメニュー | 項目 | 直接操作 | 手動操作 |
| --- | --- | --- | --- |
| ゲーム中の設定 | ゲーム中フック | ON | ON |
| ゲーム中の設定 | ゲーム中のボタン操作 | ON | 任意 |
| ゲーム中の設定 | 2Pコントローラーでも操作 | ON | 任意 |
| ゲーム中の設定 | ゲーム中メニュー | ON | 任意 |
| ステートセーブの設定 | ゲーム中のステートセーブ | ON | ON |
| ステートセーブの設定 | ステートスロット | ON | ON |
| RetroAchievements | 有効 | ON | OFF で可 |
| RetroAchievements | モード | Softcore | 有効時は Softcore |

> **「sd2snes+ Linkが見つかりません」と表示された場合**
>
> X から開くメインメニューの「Link」は専用機器の設定画面です。ROM 一覧に戻り、**対象ゲームで Y → ゲーム設定 → RetroAchievements** と進んでください。「有効」を先に ON にし、「モード」で Softcore を選びます。

- 直接操作では PC 側の入力元が 1P でも「2Pコントローラーでも操作」を ON にします。PadSelect v0.1.1 で 2P 限定にする場合のみ「ゲーム中のステートセーブ」を `ON: 2P` にします。通常の 3.1 では ON を使います。
- 直接操作の標準キーは、セーブが **Start＋R**、ロードが **Start＋L**、スロット選択が **Select＋十字キー**、ゲーム中メニューが **L＋R＋Y＋左** です。ゲーム別の割り当てで **X＋R／X＋L** などに変わっている場合は、標準に戻すか手動操作を使います。
- A で変更を確定し、B で設定画面を閉じて ROM 一覧からゲームを起動します。設定はゲーム起動時に反映されます。実行中だった場合は起動し直してください。Link Play や自動 IPS/BPS パッチを使った状態では接続確認が通りません。

### 3. PC から接続して保存先を選ぶ

1. データ通信対応の USB ケーブルでカートリッジと PC を接続し、QUsb2Snes を起動します。タスクトレイの **Devices** で SD2SNES / FXPAK が1台だけ認識されていることを確認し、QUsb2Snes は起動したままにします。
2. 書き込み可能なフォルダーから `Savestate2snes-Plus31.exe` を起動します。接続先の初期値は `127.0.0.1:23074` です。ゲーム中メニューを閉じて **接続確認** を押し、対象の ROM 名、スロット番号、キー割り当てを確認します。「初回入力待ち」の場合は実機で一度スロットを選択し、手を離して再確認します。
3. **Path of savestates** でゲーム別フォルダーの親を指定し、**Game** と **Categories** を選びます。初めて使う場合は **New Game** でゲームを作成し、カテゴリ欄を右クリックして **Add category** を選びます。
4. 直接操作を使う場合は **Windows から直接操作** にチェックを入れます。通常は「保存・ロード」「番号変更・復帰」を両方 **2P** にします。手動操作ではチェックを外し、実機で4番（標準は **Select＋左**）を選びます。実機で保存・ロードするタイミングは[操作ガイド](Plus31/PLUS31.md#操作の違い)を参照してください。

### 4. 直接操作で保存と復元を確認する

「接続確認」は読み取りのみです。4番を上書きしてよいことを確認したら、下の手順で直接操作を試せます。処理が終わるまでパッドやマウスから手を離し、電源を切らないでください。

1. 覚えやすい場面で **F9** を押し、取り込み後に地点名を入力して Enter で確定します。F7 を続けて押す必要はありません。
2. 少し進んでから保存した地点を選び、**F5** を押します。保存した場面に戻り、スロット番号も操作前の番号に戻れば成功です。F5 は現在のプレイ状況を置き換えます。

## 確認メッセージの設定

「USB2Snes」タブ右側の「設定…」から、直接操作の F9 と両モードの F5 の確認を個別に設定できます。設定は全ゲーム共通で、EXE の隣の `Plus31.ini` に保存されます。F9 の確認を非表示にすると、直接操作では確認なしで SD の4番を上書きします。

## 対応範囲と検証

PadSelect v0.1.1 の `P2SLOT01` に対応します。2P 限定で番号を自動切替する場合は、保存・ロードと番号変更・復帰の両方を 2P にします。PC 側の選択は物理パッドの設定に影響しません。

v0.5.2 は Linux 上で設定保存、GUI と模擬通信を試験し、Windows x64 向けにクロスビルドしました。公開前に GitHub Actions の Windows 環境で起動、画面の応答、正常終了と設定の書き込みを自動検査します。この版の SFC 実機での動作は未確認です。

## 出典とライセンス

[Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35) をベースに、SD2SNES+ 3.1 向けの操作、通信、設定を追加しました。2026年12月30日改変。原作は Copyright (C) 2017 Sylvain "Skarsnik" Colinet。アプリは [GPL-3.0-or-later](License-GPL3.txt) で提供し、無保証です。[QtMain の表示](Plus31/plus31/QtMain-notice.txt) も参照してください。

---

# English

## Savestate2snes Plus31 v0.5.2

An unofficial Windows tool for managing practice points on a Super NES through SD2SNES+ 3.1 and QUsb2Snes. Keep multiple states per game on the PC and resume practice from a chosen scene.

**SD2SNES+ 3.1 provides four built-in savestate slots, numbered 1–4. Both modes in Plus31 use slot 4 to exchange states between the PC and console.** This slot is fixed. Saving a new state on the console overwrites slot 4 on the SD card, so back up anything you want to keep first.

[Download the Windows x64 pre-release](https://github.com/wakky-rta/Savestate2snes-Plus31/releases/tag/v0.5.2) · [User guide](Plus31/PLUS31.md#english) · [Build and tests](Plus31/PUBLISH.md#english) · [Changelog](CHANGELOG.md#english)

### Direct control and manual mode

The difference is **who enters the console shortcuts**. The PC transfers and verifies the state data in both modes. Use the **Windows から直接操作** (direct control from Windows) checkbox on the main screen to switch between them.

| PC action | Direct control (checked) | Manual mode (unchecked by default) |
| --- | --- | --- |
| F9 · Make savestate | The PC triggers a save on the console and imports slot 4. | The PC starts waiting. Press **Start + R** on the controller when prompted to save and start the import. |
| F5 · Load savestate | The PC transfers and verifies the state, then triggers the load on the console. | The PC transfers and verifies the state. After verification, press **Start + L** on the controller without reselecting slot 4. |
| F7 · Save savestate | The PC imports the current slot 4 buffer. | Select slot 4 on the console first. The PC performs the same import. |

- **Direct control** selects slot 4 if needed and returns to the previous slot number after a successful operation. For example, if you start in slot 1 and press F5, slot 1 is selected again while the scene loaded from the PC stays on screen.
- In **manual mode**, first select slot 4 with the controller (**Select + Left** by default). You also switch back yourself. The table shows the default buttons. If a game has custom bindings, follow the shortcuts shown by 接続確認 (check connection).

**F5 replaces the slot 4 buffer and leaves the slot 4 file on the SD card unchanged.** F7 imports existing data without making a new save of the current scene. If slot 4 is empty, use F9 to create a practice state first.

### Why Plus31 exists

RTA practice is easier when you can keep several difficult sections on a PC and jump straight to the one you want to repeat. [SD2SNES+ 3.1](https://github.com/ludufre/sd2snes/tree/v3.1) builds on the [official firmware](https://sd2snes.de/blog/downloads) with features such as an in-game menu, per-game settings and savestate thumbnails.

The original Savestate2snes v0.9.1 sends save and load requests to a legacy address when it encounters 3.1. **Even with the address corrected, writing a request flag alone cannot start a save or load while the controller is idle.** Firmware 3.1 checks the button input first. With no matching input, it returns before reading the request.

Plus31 was developed to transfer states over USB and let users trigger saves and loads from the PC alone. The original “Patch ROM” step is unnecessary.

<details>
<summary>Why fixing version detection alone is insufficient</summary>

1. **Request address.** The original client uses the [minor version](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/usb2snes.cpp#L151-L170) to [choose the control address](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L28-L39). For `3.1` it reads `1` and selects `0xFC2000`. The [save and load flags in 3.1](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.i65#L7-L10) are at `0xFE1000` and `0xFE1001` respectively.
2. **Order of checks.** The [request flag check](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L920-L941) still exists in 3.1, but the [controller input check](https://github.com/ludufre/sd2snes/blob/v3.1/snes/savestate.a65#L718-L761) runs first. With the controller idle, the handler never reaches the flag written by the [original request method](https://github.com/Skarsnik/Savestate2snes/blob/v0.9.1/handlestuffusb2snes.cpp#L88-L119).

</details>

### Why direct control needs RetroAchievements

Firmware 3.1 provides a [hook for external RetroAchievements clients](https://github.com/ludufre/sd2snes/blob/v3.1/src/cheat.c#L111-L155) that runs [before the savestate handler checks input](https://github.com/ludufre/sd2snes/blob/v3.1/snes/nmihook.a65#L73-L80). Plus31 temporarily uses this hook to [send each required shortcut once](Plus31/plus31/cpu/client.s#L139-L158) for slot selection, saving or loading. It then restores the memory it used.

- For **direct control**, set **RetroAchievements to ON and Mode to Softcore** on the console. Direct control is unavailable in Hardcore mode. No account or login is required. Plus31 does not submit achievements. Close achievement clients, leave the sd2snes+ Link accessory disconnected and connect the cartridge's USB port to your PC.
- In **manual mode**, you enter the shortcuts on the controller, so RetroAchievements can remain OFF. Super FX requires manual mode.

### First-time setup

#### 1. Prepare your console and PC

1. Back up `sd2snes/states` and `sd2snes/saves` on the SD card and your states on the PC. Reserve slot 4 for practice.
2. Direct control requires an FXPAK PRO (Mk.III) and a game running on the standard SNES core. **Only firmware 3.1 is supported.** If you need to install it, power down and copy the entire `sd2snes` folder from the [v3.1 release ZIP](https://github.com/ludufre/sd2snes/releases/tag/v3.1) to the root of the SD card. Skip this step if 3.1 is already installed.
3. Install [QUsb2Snes](https://github.com/Skarsnik/QUsb2snes/releases) on Windows and enable SD2Snes support. To build Plus31 from source, get this entire directory and follow the [Windows x64 build instructions](Plus31/PUBLISH.md#english). The source distribution excludes executables, DLLs, QUsb2Snes, firmware and game data.

#### 2. Configure the game in SD2SNES+ 3.1

Highlight the target `.sfc` or `.smc` file in the ROM browser and press **Y → Game options**. You can also press **L** on the game information screen. These settings apply only to the selected game. “Default” inherits the global value. To set global defaults for In-game Settings and Savestates Settings, press **X → Configuration** in the ROM browser.

| Game options submenu | Setting | Direct control | Manual mode |
| --- | --- | --- | --- |
| In-game Settings | In-game hook | ON | ON |
| In-game Settings | In-game buttons | ON | Optional |
| In-game Settings | Buttons on controller 2 | ON | Optional |
| In-game Settings | In-game menu | ON | Optional |
| Savestates Settings | In-game savestates | ON | ON |
| Savestates Settings | Savestate slots | ON | ON |
| RetroAchievements | Enabled | ON | May stay OFF |
| RetroAchievements | Mode | Softcore | Softcore if enabled |

> **If you see “sd2snes+ Link not found”**
>
> The Link entry in the X main menu is for the hardware accessory. Return to the ROM browser, highlight the game and use **Y → Game options → RetroAchievements**. Set Enabled to ON first, then select Softcore under Mode.

- Direct control requires “Buttons on controller 2” to be ON even when the PC uses 1P. Use `ON: 2P` for “In-game savestates” only when setting up 2P-only operation with PadSelect v0.1.1. Use ON with unmodified 3.1.
- Direct control requires the standard shortcuts. Save with **Start + R**, load with **Start + L**, select a slot with **Select + D-pad** and open the in-game menu with **L + R + Y + Left**. If the game overrides the shortcuts with combinations such as **X + R / X + L**, restore the defaults or use manual mode.
- Confirm changes with A, back out with B and launch the game from the ROM browser. Settings take effect at game launch. Relaunch the game if it was already running. The connection check rejects Link Play and games with an automatic IPS/BPS patch applied.

#### 3. Connect from the PC and choose a save directory

1. Use a data-capable USB cable to connect the cartridge to your PC and start QUsb2Snes. Check that exactly one SD2SNES / FXPAK is listed under **Devices** in the system tray. Leave QUsb2Snes running.
2. Start `Savestate2snes-Plus31.exe` from a writable directory. The default endpoint is `127.0.0.1:23074`. Close the in-game menu and select **接続確認** (check connection). Check the ROM name, slot number and shortcuts. If the app reports 初回入力待ち (waiting for first input), select a slot on the console, release the controls and check the connection again.
3. Set **Path of savestates** to the directory containing the game folders, then select a game under **Game** and a category under **Categories**. For a new library, choose **New Game**, then right-click in the category panel and choose **Add category**.
4. For direct control, check **Windows から直接操作**. Normally set both 保存・ロード (save/load) and 番号変更・復帰 (slot selection/return) to **2P**. For manual mode, clear the checkbox and select slot 4 on the console (**Select + Left** by default). See the [user guide](Plus31/PLUS31.md#actions) for when to save and load on the console.

#### 4. Check a direct save and restore

The connection check is read-only. Once you have confirmed that slot 4 can be overwritten, try the steps below. Keep your hands off the controller and mouse and leave the console powered on until each operation finishes.

1. At a recognizable point, press **F9**. When capture finishes, enter a name and press Enter. No additional F7 press is needed.
2. Play a little further, select the saved point and press **F5**. Check that the saved scene returns and the original slot number is selected again. F5 replaces the current gameplay state.

### Confirmation prompts

Use 設定… (settings) to the right of the USB2Snes tab to configure direct F9 saves and F5 loads in both modes independently. The settings apply to all games and persist in `Plus31.ini` next to the EXE. Disabling the F9 prompt lets direct saves overwrite SD slot 4 without asking.

### Compatibility and testing

PadSelect v0.1.1 with `P2SLOT01` is supported. For automatic slot changes in 2P-only mode, choose 2P for both save/load and slot selection/return. The PC controls leave physical controller settings unchanged.

Version 0.5.2 was tested on Linux for preferences, GUI behavior and simulated device communication, then cross-compiled for Windows x64. Before publication, GitHub Actions checks startup, window responsiveness, clean exit and settings persistence on Windows. Testing this version on a physical SNES is pending.

### Attribution and license

Based on [Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35). Modified 2026-12-30 to add controls, communication and preferences for SD2SNES+ 3.1. Original work Copyright (C) 2017 Sylvain "Skarsnik" Colinet. The application is provided under [GPL-3.0-or-later](License-GPL3.txt) without warranty. See also the [QtMain notice](Plus31/plus31/QtMain-notice.txt).
