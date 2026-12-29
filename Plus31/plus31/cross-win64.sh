#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-30. Linux cross-build using the original Qt forms, no test code.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:-out-win64}")
: "${QTDIR:?Set QTDIR to the Windows Qt 5.15.2 MinGW 64 kit}"
CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
MOC=${MOC:-moc}
UIC=${UIC:-uic}
RCC=${RCC:-rcc}
JOBS=${JOBS:-4}
[[ "$JOBS" =~ ^[1-9][0-9]*$ ]] || { echo "JOBS must be a positive integer" >&2; exit 2; }
flags=(-DPLUS31 -std=c++17 -O2 -Wall -Wextra -I"$root" -I"$root/plus31" -I"$out"
  -DUNICODE -D_UNICODE -DWIN32 -DWIN64 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -DQT_NO_DEBUG
  -I"$QTDIR/include" -I"$QTDIR/mkspecs/win32-g++" -include limits)
for mod in Core Gui Widgets Network WebSockets; do
  flags+=(-I"$QTDIR/include/Qt$mod" -DQT_${mod^^}_LIB)
done
mkdir -p "$out"
cd "$out"
for name in savestate2snesw trainingtimer trainingconfigdialog usb2snesstatut; do
  "$UIC" "$root/../$name.ui" -o "ui_$name.h"
done
"$RCC" --name plus31 --no-compress "$root/plus31/plus31.qrc" -o qrc_plus31.cpp
"$WINDRES" -I "$root/.." -i "$root/../savestate2snes.rc" -O coff -o icon.o
sources=("$root"/{handlestuff,savestatelistview,savestate2snesw,trainingtimer,trainingconfigdialog}.cpp
         "$root"/plus31/{library,bridge,monitor,preferences,main}.cpp qrc_plus31.cpp)
for name in handlestuff savestate2snesw trainingtimer trainingconfigdialog; do
  "$MOC" -DPLUS31 -I"$root" -I"$root/plus31" -I"$out" "$root/$name.h" -o "moc_$name.cpp"
  sources+=("moc_$name.cpp")
done
objects=(icon.o)
jobs=()
compile_batch() {
  local pid failed=0
  for pid in "${jobs[@]}"; do wait "$pid" || failed=1; done
  jobs=()
  return "$failed"
}
for src in "${sources[@]}"; do
  obj=$(basename "$src" .cpp).o
  "$CXX" "${flags[@]}" -c "$src" -o "$obj" &
  jobs+=("$!")
  objects+=("$obj")
  if (( ${#jobs[@]} >= JOBS )); then compile_batch; fi
done
compile_batch
"$CXX" -o Savestate2snes-Plus31.exe "${objects[@]}" -s -mwindows -Wl,--no-insert-timestamp -L"$QTDIR/lib" \
  -lmingw32 -lqtmain -lQt5Widgets -lQt5Gui -lQt5WebSockets -lQt5Network -lQt5Core -lshell32
