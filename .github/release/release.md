## Savestate2snes Plus31 v0.5.2 の試験版

SD2SNES+ 3.1 専用の非公式 Windows x64 ツールです。実機での練習地点を PC に保存し、選んだ場面から再開できます。

**ダウンロードは Assets の `Savestate2snes-Plus31-v0.5.2-win64.zip` です。** ZIP を書き込み可能なフォルダーにすべて展開し、QUsb2Snes を別途起動してから `Savestate2snes-Plus31.exe` を開いてください。[実機と PC の設定](https://github.com/wakky-rta/Savestate2snes-Plus31/blob/v0.5.2/README.md) · [操作ガイド](https://github.com/wakky-rta/Savestate2snes-Plus31/blob/v0.5.2/Plus31/PLUS31.md)

- **SD のステート4番を練習用に確保し、事前にバックアップしてください。** 新規保存すると4番を上書きします。
- 初期設定は手動操作です。PC による自動入力は Mk.III の通常 SNES コア専用です。RetroAchievements を ON、モードを Softcore にしてください。実績の送信やアカウント登録は不要です。Super FX は手動操作専用です。
- v0.5.2 ではセーブとロードの確認を個別に設定できます。設定は Plus31.ini に保存され、直接操作の状態も任意で引き継げます。
- **未署名のプレリリースです。** Windows x64 向けクロスビルドの再現性、依存 DLL、Linux 上の Qt GUI と模擬通信を確認しました。GitHub Actions の Windows 環境では、起動、画面の応答、正常終了、ウィンドウ位置・サイズの保存を確認しました。**v0.5.2 の SFC 実機での動作は未確認です。**

アプリの対応ソース、GPL 本文と各種ライセンスは Windows 版 ZIP に同梱しています。動的リンクする Qt 5.15.2（LGPLv3）の対応ソースは同じページの `Qt-5.15.2-sources.zip` に収録しています。実行時にこのソース ZIP は不要です。両 ZIP のハッシュは `SHA256SUMS.txt` で確認できます。

---

## English

Unofficial Windows x64 pre-release for SD2SNES+ 3.1. Save practice points on your PC and resume from a selected scene on the console.

**Download `Savestate2snes-Plus31-v0.5.2-win64.zip` under Assets.** Extract it in full to a writable directory, start QUsb2Snes separately and open `Savestate2snes-Plus31.exe`. [Console and PC setup](https://github.com/wakky-rta/Savestate2snes-Plus31/blob/v0.5.2/README.md#english) · [User guide](https://github.com/wakky-rta/Savestate2snes-Plus31/blob/v0.5.2/Plus31/PLUS31.md#english)

- **Back up your states and reserve SD slot 4 for practice.** A new save overwrites that slot.
- Manual mode is the default. Automated input requires Mk.III with the standard SNES core. Enable RetroAchievements in Softcore mode. No account or achievement submission is required. Super FX supports manual mode only.
- In v0.5.2, configure save and load prompts independently. Settings persist in Plus31.ini. Restoring the direct-control setting is optional.
- **This pre-release is unsigned.** Windows x64 cross-builds were reproducible and DLL dependencies were checked. Qt GUI and simulated device tests passed on Linux. The GitHub Actions Windows runner verified startup, a responsive main window, clean shutdown and saving window geometry. **Testing v0.5.2 on physical SNES hardware is pending.**

The Windows ZIP includes the corresponding application source, GPL text and license notices. Corresponding sources for the dynamically linked Qt 5.15.2 libraries (LGPLv3) are in `Qt-5.15.2-sources.zip` on this release page. Only the Windows ZIP is needed to run the app. Use `SHA256SUMS.txt` to verify both ZIPs.
