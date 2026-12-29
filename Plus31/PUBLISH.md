# Savestate2snes Plus31 v0.5.2 のビルド・試験・配布

2026年12月30日更新。[Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35) を基にした SD2SNES+ 3.1 用の非公式改変版です。

[概要](../README.md) · [操作ガイド](PLUS31.md) · [変更履歴](../CHANGELOG.md)

## ビルドの準備

各手順は `Plus31/` と `memorypreset.json` が並ぶツールのルートで始めます。上流のサブモジュールは不要です。ルート直下の Qt フォームとアイコンもビルドに使います。

C++17、Qt 5.15 の Core、Gui、Widgets、Network、WebSockets と、qmake、moc、uic、rcc を用意してください。通常のビルドには同梱の 12 個の `.inc` を使います。

## Windows x64 でのビルド例

Qt 5.15.2 MinGW x64 のコマンドプロンプトで実行します。出力先は `build-plus\release` です。

~~~bat
mkdir build-plus
cd build-plus
qmake ..\Plus31\Savestate2snes-Plus31.pro CONFIG+=release
mingw32-make -j4
windeployqt --release --no-translations release\Savestate2snes-Plus31.exe
copy /Y ..\memorypreset.json release\
cd ..
~~~

## Linux から Windows x64 向けにビルドする

v0.5.2 の確認には MinGW-w64 GCC 14.2.0 POSIX x64、Windows 用 Qt 5.15.2 MinGW 8.1 x64、Linux 用 Qt 5.15.15 のツールを使いました。`QTDIR` を Windows 用 Qt の `include` と `lib` を含むディレクトリに設定してください。Linux 用のツールを PATH から実行できない場合は `MOC`、`UIC`、`RCC` にそれぞれのパスを設定します。

~~~bash
export CXX=x86_64-w64-mingw32-g++-posix
export WINDRES=x86_64-w64-mingw32-windres
export SOURCE_DATE_EPOCH=1798556400
bash Plus31/plus31/cross-win64.sh out-win64
cp memorypreset.json out-win64/
sha256sum out-win64/Savestate2snes-Plus31.exe
~~~

このスクリプトは EXE を生成します。実行に必要な DLL と Qt プラグインは別途用意してください。Windows 向けには `platforms/qwindows.dll` も必要です。

## Linux での模擬試験

Qt 5.15.15、Qt Test、Qt の offscreen プラグイン、Python 3.12 と venv、GNU Make を使います。最後の再アセンブル照合だけは cc65 の `ca65` / `ld65` も使います。テスト用プログラムは付属の模擬サーバーと合成データで動かします。実機には接続しないでください。各コマンドが正常終了することを確認します。

~~~bash
python3 -m venv build-venv
source build-venv/bin/activate
python3 -m pip install websockets==16.0

mkdir -p build-preferences build-probe build-gui build-direct
(cd build-preferences && qmake ../Plus31/tests/preferences.pro && make -j4 && ./preferences-test)

(cd build-probe && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=probe && make -j4)
python3 -B Plus31/tests/startup.py build-probe/probe
python3 -B Plus31/tests/run.py build-probe/probe
python3 -B Plus31/tests/menu_cycle.py build-probe/probe
python3 -B Plus31/tests/make.py build-probe/probe

(cd build-gui && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=guitest && make -j4)
cp memorypreset.json build-gui/
python3 -B Plus31/tests/gui.py build-gui/gui-test all

(cd build-direct && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=directprobe && make -j4)
python3 -B Plus31/tests/direct04.py build-direct/directprobe
python3 -B Plus31/plus31/cpu/cpu04.py
python3 -B Plus31/plus31/cpu/assemble.py --check
~~~

設定画面の試験だけを繰り返す場合は `python3 -B Plus31/tests/gui.py build-gui/gui-test options` を実行します。v0.5.1 の probe を別途ビルドしてある場合は、その実行ファイルのパスを `OLD_PROBE` に設定し、`python3 -B Plus31/tests/compat.py "$OLD_PROBE" build-probe/probe` で保存データの双方向の互換性を確認できます。

v0.5.2 では設定保存、GUI、模擬通信、固定入力処理、v0.5.1 とのデータ互換性を確認しました。Windows x64 向けのクロスビルドは 2 回の出力が一致し、依存関係を静的に検査しました。公開前に GitHub Actions で、配布用 ZIP を展開して Windows 上での起動、画面の応答、正常終了と Plus31.ini へのウィンドウ位置・サイズの保存を確認します。Windows でのネイティブビルドと、この版の SFC 実機での動作は未確認です。

## 配布前の確認

1. ソース一式、ビルド手順、変更内容と日付、上流の著作権表示、[GPL 本文](../License-GPL3.txt)、[QtMain の表示](plus31/QtMain-notice.txt) を残します。原作は Copyright (C) 2017 Sylvain "Skarsnik" Colinet。アプリは GPL-3.0-or-later、無保証です。
2. バイナリを配布する場合は対応するソースとビルド設定を用意し、実際に同梱する Qt、MinGW、GCC ランタイムなどのバージョン、許諾表示、対応ソースの提供方法を確認します。互換 Qt DLL を交換できる構成を維持してください。
3. 公開対象のファイルを確認し、テスト用実行ファイル、設定、ステート、ログ、ROM、ファームウェア、QUsb2Snes 本体を除外します。配布物のハッシュと検証環境を記録します。

---

# English

## Building, testing and distributing Savestate2snes Plus31 v0.5.2

Updated 2026-12-30. This unofficial adaptation for SD2SNES+ 3.1 is based on [Savestate2snes v0.9.1](https://github.com/Skarsnik/Savestate2snes/tree/2df18bff2ee82d9a7a86edcb64eaa4350e6bce35).

[Overview](../README.md#english) · [User guide](PLUS31.md#english) · [Changelog](../CHANGELOG.md#english)

### Build prerequisites

Start each procedure in the tool root containing both `Plus31/` and `memorypreset.json`. No upstream submodules are required. The build also uses the Qt forms and icons at the root.

Use a C++17 compiler, Qt 5.15 Core, Gui, Widgets, Network and WebSockets, plus qmake, moc, uic and rcc. Normal builds use the 12 supplied `.inc` files.

### Example Windows x64 build

Run these commands in the Qt 5.15.2 MinGW x64 command prompt. The output directory is `build-plus\release`.

~~~bat
mkdir build-plus
cd build-plus
qmake ..\Plus31\Savestate2snes-Plus31.pro CONFIG+=release
mingw32-make -j4
windeployqt --release --no-translations release\Savestate2snes-Plus31.exe
copy /Y ..\memorypreset.json release\
cd ..
~~~

### Cross-compiling for Windows x64 on Linux

The v0.5.2 checks used MinGW-w64 GCC 14.2.0 POSIX x64, Qt 5.15.2 for Windows MinGW 8.1 x64 and Qt 5.15.15 host tools on Linux. Set `QTDIR` to the Windows Qt directory containing `include` and `lib`. If the host tools are unavailable on PATH, set `MOC`, `UIC` and `RCC` to their respective paths.

~~~bash
export CXX=x86_64-w64-mingw32-g++-posix
export WINDRES=x86_64-w64-mingw32-windres
export SOURCE_DATE_EPOCH=1798556400
bash Plus31/plus31/cross-win64.sh out-win64
cp memorypreset.json out-win64/
sha256sum out-win64/Savestate2snes-Plus31.exe
~~~

The script produces the EXE. Supply the runtime DLLs and Qt plugins separately, including `platforms/qwindows.dll` for Windows.

### Simulated tests on Linux

Use Qt 5.15.15, Qt Test, the Qt offscreen plugin, Python 3.12 with venv and GNU Make. Only the final reassembly check also needs `ca65` and `ld65` from cc65. Use the included mock servers and synthetic data for test executables. Keep physical hardware disconnected. Check each command for a successful exit.

~~~bash
python3 -m venv build-venv
source build-venv/bin/activate
python3 -m pip install websockets==16.0

mkdir -p build-preferences build-probe build-gui build-direct
(cd build-preferences && qmake ../Plus31/tests/preferences.pro && make -j4 && ./preferences-test)

(cd build-probe && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=probe && make -j4)
python3 -B Plus31/tests/startup.py build-probe/probe
python3 -B Plus31/tests/run.py build-probe/probe
python3 -B Plus31/tests/menu_cycle.py build-probe/probe
python3 -B Plus31/tests/make.py build-probe/probe

(cd build-gui && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=guitest && make -j4)
cp memorypreset.json build-gui/
python3 -B Plus31/tests/gui.py build-gui/gui-test all

(cd build-direct && qmake ../Plus31/Savestate2snes-Plus31.pro CONFIG+=directprobe && make -j4)
python3 -B Plus31/tests/direct04.py build-direct/directprobe
python3 -B Plus31/plus31/cpu/cpu04.py
python3 -B Plus31/plus31/cpu/assemble.py --check
~~~

To rerun only the settings dialog tests, use `python3 -B Plus31/tests/gui.py build-gui/gui-test options`. If you have separately built the v0.5.1 probe, set `OLD_PROBE` to its executable path and run `python3 -B Plus31/tests/compat.py "$OLD_PROBE" build-probe/probe` to check two-way save data compatibility.

The v0.5.2 checks covered preference storage, GUI operations, simulated transfers, fixed input routines and data compatibility with v0.5.1. Two Windows x64 cross-builds produced identical output, and dependencies were inspected statically. Before publication, GitHub Actions extracts the Windows ZIP and tests startup, window responsiveness, clean shutdown and writing window geometry to Plus31.ini. Native Windows compilation and testing this version on a physical SNES remain unverified.

### Before distribution

1. Keep the complete source, build instructions, dated description of changes, upstream copyright notices, [GPL text](../License-GPL3.txt) and [QtMain notice](plus31/QtMain-notice.txt). Original work Copyright (C) 2017 Sylvain "Skarsnik" Colinet. The application is GPL-3.0-or-later and comes with no warranty.
2. For binary releases, prepare the corresponding source and build configuration. Check versions, license notices and source availability for the specific Qt, MinGW, GCC and other runtime components included. Keep compatible Qt DLLs replaceable.
3. Review the files selected for distribution. Exclude test executables, local settings, saved states, logs, ROMs, firmware and QUsb2Snes itself. Record the distribution hashes and test environment.
