Savestate2snes Plus31 v0.5.2 | Windows x64 | Pre-release

SD2SNES+ 3.1 専用の非公式ツールです。SFC 実機でのオフライン練習にお使いください。
この版の SFC 実機での動作は未確認です。EXE は未署名です。

1. SD カードの sd2snes/states と sd2snes/saves、PC のステートをバックアップしてください。
   実機での新規保存に SD のステート4番を使います。以前の4番は上書きされます。
2. ZIP を書き込み可能なフォルダーへすべて展開してください。
   DLL とプラグインはそのまま配置します。設定は EXE の隣の Plus31.ini に保存されます。
3. source/README.md にある実機の設定を確認し、別途 QUsb2Snes を起動してください。
   Savestate2snes-Plus31.exe を開き、ゲーム起動後に「接続確認」を押します。
4. 初期設定は手動操作です。PC からの直接操作には Mk.III と通常の SNES コアが必要です。
   ゲーム設定で RetroAchievements を ON、モードを Softcore にしてください。
   実績クライアントとの同時使用はできません。アカウント登録は不要です。

操作ガイド       source/Plus31/PLUS31.md
変更履歴         source/CHANGELOG.md
ビルド・試験     source/Plus31/PUBLISH.md
ソースコード     source/
ライセンス       License-GPL3.txt、licenses/、source/Plus31/plus31/QtMain-notice.txt

本アプリは GPL-3.0-or-later、無保証です。Qt 5.15.2 は LGPLv3 で動的リンクしています。
同じプレリリースにある Qt-5.15.2-sources.zip に対応ソースを収録しています。
Qt の DLL とプラグインは同じ場所の互換ライブラリに交換できます。これらの変更を
デバッグするためのリバースエンジニアリングは認められます。
出典、ライセンスと入手先は licenses/Runtime-notices.txt、Package-sources.txt、
Toolchain-sources.txt に記載しています。

----------------------------------------------------------------

Savestate2snes Plus31 v0.5.2 | Windows x64 | Pre-release

Unofficial offline practice tool exclusively for SD2SNES+ 3.1.
This build is unsigned. Testing with a physical SNES is pending for this version.

1. Back up sd2snes/states and sd2snes/saves on the SD card and the states on your PC.
   Reserve SD slot 4 for practice. A new save overwrites the previous slot 4 state.
2. Extract the entire ZIP to a writable folder. Keep DLLs and plugin directories
   in place. Preferences use Plus31.ini next to the executable.
3. Follow source/README.md to configure the console and start QUsb2Snes separately.
   Run Savestate2snes-Plus31.exe and choose 接続確認 (check connection) after starting
   the game.
4. The default mode is manual. Direct control requires Mk.III and the standard SNES
   core. Enable RetroAchievements in Game options and select Softcore. Close any
   achievement clients. No account is required.

User guide        source/Plus31/PLUS31.md
Changelog         source/CHANGELOG.md
Build and tests   source/Plus31/PUBLISH.md
Application code  source/
Licenses          License-GPL3.txt, licenses/ and source/Plus31/plus31/QtMain-notice.txt

Based on Savestate2snes v0.9.1. Copyright (C) 2017 Sylvain "Skarsnik" Colinet.
Modified 2026-12-30 for SD2SNES+ 3.1. GPL-3.0-or-later, without warranty.
Qt 5.15.2 is dynamically linked under LGPLv3. Corresponding Qt sources are in
Qt-5.15.2-sources.zip on the same pre-release. Compatible Qt DLLs and plugins may
be substituted in place. Reverse engineering to debug modifications to these
libraries is permitted. See licenses/Runtime-notices.txt, licenses/Package-sources.txt
and licenses/Toolchain-sources.txt for further notices, locations and source hashes.
