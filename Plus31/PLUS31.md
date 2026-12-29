# Savestate2snes Plus31 v0.5.2 操作ガイド

SD2SNES+ 3.1 と QUsb2Snes を使って、オフライン練習用のステートを Windows PC で管理します。[概要](../README.md) · [ビルドと試験](PUBLISH.md)

**どちらの操作方法でも、SD2SNES+ 3.1 標準のステートセーブスロット1〜4番のうち、4番を使います。** 実機でセーブすると SD の4番が上書きされ、PC への取り込みに失敗しても元に戻せません。事前に SD の `sd2snes/states`、`sd2snes/saves` と PC のステートをバックアップしてください。

違いは **実機のショートカットを誰が入力するか** です。PC はどちらでもデータを転送・照合します。

- **直接操作（「Windows から直接操作」ON）** では、PC が4番の選択、セーブ・ロード、元の番号への復帰を自動で行います。
- **手動操作（OFF・初期設定）** では、自分で実機のコントローラーを使います。F9 はセーブを待つ操作、F5 はロードするデータを実機に送る操作です。[操作の違い](#操作の違い) で手順を確認してください。

## 起動と保存先

1. 書き込み可能なフォルダーから `Savestate2snes-Plus31.exe` を起動します。v0.5.1 からの移行時は旧版を終了し、EXE と `Plus31.ini` をバックアップします。別フォルダーに移す場合は初回起動前に旧 INI を新しい EXE の隣にコピーし、旧ステートも残します。データ変換や PadSelect の更新は不要です。
2. **Path of savestates** のフォルダーアイコンで、ゲーム別フォルダーの親を選びます。例として `Savestates/Game/Practice/A.svt` を使う場合は `Savestates` を選択します。
3. **Game** と **Categories** を選ぶと地点が表示されます。新規作成には **New Game** とカテゴリ欄の右クリックメニュー **Add category** を使います。USB 接続時にゲームフォルダーは自動で作成・切替されません。保存前に選択を確認します。

既存の `States` や日本語名のカテゴリも参照できます。移動時は `.svt` と `.svt.json` をペアでコピーします。灰色の `.svt` 単体はゲームを照合できず実機へ転送できません。SD 上の ROM パスやコアを変えると別ゲームと判定される場合があります。削除した地点は `.Plus31-Recycle` に移ります。

## 実行前の確認と設定の保存

画面左上の **USB2Snes** タブ右側で **設定…** を開きます。実機未接続でも設定できます。

| 項目 | 初期値 | その他の選択肢 |
| --- | --- | --- |
| セーブ（F9・直接操作） | 毎回表示 | 表示しない |
| ロード（F5・ダブルクリック） | ゲームごとに初回のみ | 毎回表示、表示しない |
| 「Windows から直接操作」の ON／OFF を次回も復元する | OFF | ON |

![確認メッセージと直接操作の設定画面](../Options.png)

**保存** で全ゲーム共通の設定を EXE 隣の `Plus31.ini` に記録します。**キャンセル** で変更を破棄します。**初期設定に戻す** → **保存** はこの画面だけをリセットし、現在の直接操作のチェックは維持します。

- 「表示しない」では対応するボタンやキーで直ちに処理が始まります。エラー、スロット復帰失敗、削除確認は引き続き表示します。
- ロードの確認は両モードに適用します。初回に承認した記録は終了時に消えます。ゲーム、接続先、モードの変更後にも再確認する場合があります。
- 起動時の初期設定は手動操作です。状態の復元を有効にすると、保存時の直接操作の状態とその後の切替を記録します。

## 直接操作を使う

1. 通常の SNES コアで Mk.III を1台だけ QUsb2Snes に接続します。初期接続先は `127.0.0.1:23074` です。他の実機操作ツールと実績クライアントを終了します。
2. フック、ゲーム中のボタン操作、ステート、スロット、ゲーム内メニュー、「2Pコントローラーでも操作」を ON にし、標準キーを使います。「RetroAchievements」で「有効」を ON、「モード」を Softcore にし、実績ホストは接続しません。
3. ゲーム内メニューを閉じて **接続確認** を押します。初回入力待ちなら実機で番号を選んで手を離し、再確認します。左上の `#` は直近に確認した番号です。
4. **Windows から直接操作** にチェックし、「保存・ロード」「番号変更・復帰」をそれぞれ実機の設定に合わせます。標準版では両方 2P を推奨します。PC 側の指定は物理パッドのショートカットを制限しません。
5. 操作が終わるまでマウスやパッドから手を離し、メニュー表示、リセット、USB の抜き差し、電源 OFF を避けます。

### PadSelect と入力元

実機の設定が `ON: 2P` の場合は両方を 2P にし、ゲーム側のパッド自動読取が有効な状態で **診断ログ** を確認します。

- `PADSELECT_SLOT=P2SLOT01` なら PadSelect v0.1.1 などで自動切替と復帰が使えます。
- `PADSELECT_SLOT=UNAVAILABLE` なら1〜3番からの操作は書き込み前に停止します。v0.1.0 などでは物理 2P の **Select＋左** で4番にし、手を離して再度 **接続確認** を押します。

標準版と `ON: 1P` では上記の行は出ません。1P 限定では使う入力元を 1P にします。1P は実験機能で、実機のパッド再読取により入力が届かない場合があります。自動再送や 2P への自動切替はありません。

## 操作の違い

| PC の操作 | 直接操作（PC が入力） | 手動操作（実機のパッドで入力） |
| --- | --- | --- |
| F9 · Make savestate | 現在の場面を SD の4番へ保存し、PC に取り込む | PC に待機表示が出たら、実機でセーブ（標準は Start＋R）。その場面を PC が取り込む |
| F5 · Load savestate、地点をダブルクリック | 4番の一時領域へ転送・照合し、実機でその場面をロードする | 転送・照合の完了後に実機でロード（標準は Start＋L）。この入力で場面が変わる |
| F7 · Save savestate | 4番の既存の一時データを取り込む | 実機で4番を選んだ状態で、同じ取り込みを行う |

F9 後は地点名を入力して Enter で確定します。F7 を続けて押す必要はありません。F5 と F7 には SD 上の4番のファイルが必要です。F5 はこのファイルを更新しません。4番のまま F5 の後に F7 を使うと、転送した内容を取り込む場合があります。

直接操作は必要に応じて4番へ移動し、処理後に元の**選択番号**へ戻します。元の場面はロードしません。最初から4番なら切り替えません。空き番号に戻った場合は一時領域に4番のデータが残ることがあるため、手動ロードを避けます。

手動操作では **Windows から直接操作** のチェックを外し、実機で4番を選びます（標準は Select＋左）。ゲーム別のキーは「接続確認」の表示に従います。F5・F7 で4番の保存履歴が確認できない場合は、4番を上書きしてよいことを確認してから、F9 の待機中に実機で4番へセーブしてください。

**手動の F5 では、照合が完了したら4番を選び直さず、そのまま実機でロードしてください。** 4番を再選択すると SD の内容が再び読み込まれ、転送したデータが置き換わることがあります。ロードまでゲーム中メニューも開かないでください。元の番号には自動で戻りません。

Super FX は手動操作専用です。SA-1 などの特殊コアへの直接操作には対応していません。

## 動作確認と復旧

- 通常コアでバックアップ済みの1番から始め、4番を上書きしてよい場合に F9 で地点 A を作ります。場面を変えて A を F5 で復元し、映像・音・入力と選択番号を確認します。診断ログの `RESTORE_RESULT` と `DIRECT_RESULT` が `PASS` か確認します。
- `STOP` では再試行や手動ロードを控えます。保存や転送だけが完了している場合があります。`PARTIAL` は主処理の完了後、元の番号への復帰を確認できなかった状態です。一覧と実機の番号を確認し、接続を再確認します。
- 外部処理の解除や復元が未確認なら、通信と SD 処理が終わってから ROM 一覧でゲームを起動し直します。転送中断後はそのままロードせず、再起動後に実機で4番へ新しく保存して接続を確認します。`.plus31-transfer-` で始まる中断記録は残してください。診断ログはアプリ終了前にコピーし、共有前に個人情報を除いてください。

## 検証範囲と出典

v0.5.2 は Linux 上の Qt で設定、模擬機器との通信と v0.5.1 との保存互換性を試験しました。Windows x64 版はビルドの再現性と依存関係を静的に検査しました。公開前に GitHub Actions で Windows 上の起動と終了を検査します。v0.5.2 での実機操作は未確認です。1P マウス・2P 未接続で F7、F9、F5 と番号復帰を実機確認した組み合わせは v0.5.1 と PadSelect v0.1.1 です。

Savestate2snes v0.9.1 を基にした非公式版。Copyright (C) 2017 Sylvain "Skarsnik" Colinet。2026年12月30日 SD2SNES+ 3.1 向け改変。[GPL-3.0-or-later](../License-GPL3.txt)。無保証。

---

# English

## Savestate2snes Plus31 v0.5.2 operator guide

Manage offline practice states on Windows using SD2SNES+ 3.1 and QUsb2Snes. [Overview](../README.md#english) · [Build and tests](PUBLISH.md#english)

**Both modes use slot 4 of the four built-in savestate slots in SD2SNES+ 3.1.** A new save on the console overwrites slot 4 on the SD card. A failed PC import cannot undo the overwrite. Back up `sd2snes/states`, `sd2snes/saves` and your PC states first.

The modes differ in **who enters the console shortcuts**. The PC transfers and verifies data in both modes.

- **Direct control (Windows から直接操作 checked)** lets the PC select slot 4, trigger the save or load and return to the original slot number automatically.
- **Manual mode (unchecked by default)** uses your physical controller. F9 waits for a save and F5 sends the data that you will load on the console. See [Actions](#actions) for the sequence.

## Startup and storage

1. Run `Savestate2snes-Plus31.exe` from a writable folder. When upgrading from v0.5.1, close the older app and back up its EXE and `Plus31.ini`. If moving to a new folder, copy the INI beside the new EXE before first launch and keep the old states. No conversion or PadSelect update is required.
2. Use the folder icon beside **Path of savestates** to select the parent of the game folders. For `Savestates/Game/Practice/A.svt`, select `Savestates`.
3. Select a **Game** and a category under **Categories** to see saved locations. Use **New Game** and right-click the category pane for **Add category**. USB connection does not create or switch game folders automatically. Check the selection before saving.

You can browse existing `States` folders and Japanese category names. Copy `.svt` and `.svt.json` together. Gray standalone `.svt` files lack the game identity required for transfer. A different ROM path on the SD card or a different core may change the detected game. Deleted entries move to `.Plus31-Recycle`.

## Confirmation prompts and saved preferences

Open **設定…** (Settings) to the right of the **USB2Snes** tab at the upper left. This works without a connected console.

| Setting | Default | Other choices |
| --- | --- | --- |
| Save (direct F9) | Always ask | Never ask |
| Load (F5 or double-click) | Ask once per game | Always ask, never ask |
| Restore the previous state of Windows direct mode | Off | On |

![Confirmation and direct mode preferences](../Options.png)

**保存** (Save) writes the preferences for all games to `Plus31.ini` beside the EXE. **キャンセル** (Cancel) discards edits. **初期設定に戻す** (Restore defaults) followed by **保存** resets only this dialog and leaves the current direct mode checkbox unchanged.

- **表示しない** (Never ask) starts the corresponding action immediately. Errors, failed slot restoration and deletion prompts remain visible.
- Load preferences apply to both modes. The app forgets previous approvals on exit. Switching games, connections or modes may also prompt again.
- The default startup mode is manual. Opting into restoration records the current direct mode setting when you save and tracks subsequent changes.

## Direct mode

1. Connect one Mk.III to QUsb2Snes and run a regular SNES core. The default endpoint is `127.0.0.1:23074`. Close other console tools and achievement clients.
2. Enable the in-game hook, buttons, states, slots, in-game menu and 2P controller operation. Use the default shortcuts. Under RetroAchievements, set Enabled to ON and Mode to Softcore. Leave achievement hosts disconnected.
3. Close the in-game menu and click **接続確認** (Check connection). If awaiting initial input, select a slot on the console, release the controls and check again. The upper-left `#` shows the last confirmed slot.
4. Check **Windows から直接操作** (Windows direct mode). Match **保存・ロード** (Save/load) and **番号変更・復帰** (Switch/return) to the console configuration. Both default to the recommended 2P for stock firmware. PC input choices do not restrict physical controller shortcuts.
5. Leave the mouse and controllers untouched until completion. Do not open menus, reset, disconnect USB or power off during a transfer.

### PadSelect and input sources

For `ON: 2P`, set both selectors to 2P, ensure the game uses automatic controller reading and check **診断ログ** (Diagnostics).

- `PADSELECT_SLOT=P2SLOT01` enables automatic slot switching and return with compatible versions such as PadSelect v0.1.1.
- `PADSELECT_SLOT=UNAVAILABLE` stops operations from slots 1–3 before writing. With v0.1.0 or similar, select slot 4 with **Select + Left** on a physical 2P pad, release it and click **接続確認** again.

Stock firmware and `ON: 1P` omit those lines. Use 1P sources for 1P-only mode. Experimental 1P input can be missed when the console rereads a physical controller. The app does not retry or fall back to 2P.

## Actions

| PC action | Direct control (PC enters shortcuts) | Manual mode (you use the controller) |
| --- | --- | --- |
| F9 · Make savestate | Save the current scene to SD slot 4 and import it to the PC. | Wait for the PC prompt, then save on the console (default Start + R). The PC imports that scene. |
| F5 · Load savestate or double-click a location | Transfer and verify the state in the slot 4 buffer, then load it on the console. | After transfer and verification, trigger the load on the console (default Start + L). This is when the scene changes. |
| F7 · Save savestate | Import the existing slot 4 buffer. | With slot 4 selected on the console, perform the same import. |

After F9, enter a name and press Enter. No additional F7 is needed. F5 and F7 require an existing slot 4 file on the SD card. F5 leaves that file unchanged. If slot 4 stays selected, F7 after F5 may import the data just transferred.

Direct mode switches to slot 4 as needed and returns to the original **slot number** without loading its scene. Starting in slot 4 skips switching. Avoid a manual load from an empty slot after returning to it, as the buffer may still hold slot 4 data.

For manual mode, uncheck **Windows から直接操作** and select slot 4 on the console (default Select + Left). Use the game's bindings shown by 接続確認 (check connection). If F5 or F7 cannot verify a recent slot 4 save, confirm that you can overwrite it, press F9 and wait for the prompt before saving to slot 4 on the console.

**For manual F5, load on the console immediately after verification without reselecting slot 4.** Reselecting it can reload the SD copy and replace the data just transferred. Keep the in-game menu closed until the load finishes. There is no automatic slot return.

Super FX requires manual mode. Direct control does not support special cores such as SA-1.

## Verification and recovery

- On a regular core, start in a backed-up slot 1. If slot 4 can be overwritten, save A with F9. Change scenes and load A with F5. Check the image, sound, controls and selected slot. Look for `PASS` on `RESTORE_RESULT` and `DIRECT_RESULT` in Diagnostics.
- On `STOP`, avoid retries and manual loads. The save or transfer alone may have completed. `PARTIAL` means the main action completed but the return to the original slot was unconfirmed. Check the PC list and console slot, then recheck the connection.
- If release or restoration of the external routine is unconfirmed, wait for communication and SD activity to finish before reopening the game from the ROM list. After an interrupted transfer, avoid loading, restart the game, save a fresh slot 4 on the console and check the connection. Keep records beginning with `.plus31-transfer-`. Copy diagnostics before closing the app and redact personal information before sharing.

## Test coverage and credits

v0.5.2 was tested with Qt on Linux for preferences, simulated device communication and storage compatibility with v0.5.1. Windows x64 checks covered reproducible builds and static dependency analysis. GitHub Actions checks Windows startup and shutdown before publication. Console testing is pending for v0.5.2. The hardware test of F7, F9, F5 and slot restoration with a 1P mouse and no 2P controller used v0.5.1 with PadSelect v0.1.1.

Unofficial derivative of Savestate2snes v0.9.1. Copyright (C) 2017 Sylvain "Skarsnik" Colinet. Modified 2026-12-30 for SD2SNES+ 3.1. [GPL-3.0-or-later](../License-GPL3.txt). No warranty.
