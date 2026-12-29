#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run from the repository root in debian:trixie-slim (amd64).
set -euo pipefail
export LC_ALL=C.UTF-8 SOURCE_DATE_EPOCH=1798556400
[[ $(dpkg --print-architecture) == amd64 ]]
manifest=.github/release/licenses/Package-sources.txt
[[ -s $manifest && -f Plus31/plus31/cross-win64.sh ]]
mkdir -p build/cache
if (( EUID == 0 )); then
    # Use the runner's CA bundle to bootstrap HTTPS in the minimal container.
    export CURL_CA_BUNDLE=/tmp/host-ca.crt
    test -s "$CURL_CA_BUNDLE"
    echo 'deb https://deb.debian.org/debian trixie main' > build/host.list
    apt=(apt-get -o "Acquire::https::CaInfo=$CURL_CA_BUNDLE" -o Acquire::Retries=3
         -o "Dir::Etc::sourcelist=$PWD/build/host.list" -o Dir::Etc::sourceparts=-)
    "${apt[@]}" update -o APT::Update::Error-Mode=any
    DEBIAN_FRONTEND=noninteractive "${apt[@]}" install -y --no-install-recommends \
        curl python3 xz-utils libqt5core5t64 libatomic1 libisl23 libmpc3 libzstd1 zlib1g
fi

fetch() {
    local url=$1 sha=$2 file="build/cache/${1##*/}" mirror base
    local -a mirrors
    if [[ -f $file ]] && echo "$sha  $file" | sha256sum -c -; then
        return
    fi
    case "$url" in
        https://deb.debian.org/debian/*)
            base=https://deb.debian.org/debian/
            mirrors=("$base" https://ftp.debian.org/debian/ https://ftp.us.debian.org/debian/) ;;
        https://download.qt.io/*)
            base=https://download.qt.io/
            mirrors=("$base" https://qt.mirror.constant.com/ https://ftp.fau.de/qtproject/) ;;
        *) echo "Unexpected archive URL: $url" >&2; return 1 ;;
    esac
    for mirror in "${mirrors[@]}"; do
        echo "Downloading ${mirror}${url#"$base"}"
        if curl --proto '=https' --proto-redir '=https' -fsSL --retry 2 \
                --connect-timeout 15 --max-time 300 -o "$file.part" "${mirror}${url#"$base"}" &&
            echo "$sha  $file.part" | sha256sum -c -; then
            mv "$file.part" "$file"
            return
        fi
    done
    echo "No verified download for $url" >&2
    return 1
}

# Use only verified cache entries referenced by this release.
debs=() kits=() sources=()
while read -r url algorithm hash || [[ -n $url ]]; do
    [[ $algorithm == SHA256 && $hash =~ ^[0-9a-f]{64}$ ]]
    fetch "$url" "$hash"
    case "$url" in
        *.deb) debs+=("build/cache/${url##*/}") ;;
        *.7z) kits+=("build/cache/${url##*/}") ;;
        *.tar.xz) sources+=("build/cache/${url##*/}") ;;
        *) exit 1 ;;
    esac
done < "$manifest"
# Linux moc, uic and rcc are build tools only.
host_tools=https://deb.debian.org/debian/pool/main/q/qtbase-opensource-src/qtbase5-dev-tools_5.15.15+dfsg-6+deb13u1_amd64.deb
fetch "$host_tools" bfe299df4bf1a3654ec58df0a0258f8f44b8bfb578a3fc3c525d212ac5707a67
debs+=("build/cache/${host_tools##*/}")

mkdir -p build/{sysroot,zzqt,runtime,qt-src}
cp "${sources[@]}" build/qt-src/
for package in "${debs[@]}"; do dpkg-deb -x "$package" build/sysroot; done
usr="$PWD/build/sysroot/usr"
ln -sf x86_64-w64-mingw32-gcc-posix "$usr/bin/x86_64-w64-mingw32-gcc"
# GNU ld sorts imports by path. Keep the Qt kit after sysroot lexically.
for archive in "${kits[@]}"; do "$usr/lib/7zip/7z" x -y -obuild/zzqt "$archive"; done
export QTDIR="$PWD/build/zzqt/5.15.2/mingw81_64"
export PATH="$usr/lib/qt5/bin:$usr/bin:$PATH"
export CXX=x86_64-w64-mingw32-g++-posix WINDRES=x86_64-w64-mingw32-windres
bash Plus31/plus31/cross-win64.sh "$PWD/build/win"
cp build/win/Savestate2snes-Plus31.exe build/runtime/
cp "$QTDIR"/bin/Qt5{Core,Gui,Widgets,Network,WebSockets}.dll build/runtime/
for plugin in bearer/qgenericbearer imageformats/qico platforms/qwindows styles/qwindowsvistastyle; do
    install -Dm644 "$QTDIR/plugins/$plugin.dll" "build/runtime/$plugin.dll"
done
for dll in "$usr"/lib/gcc/x86_64-w64-mingw32/14-posix/{libgcc_s_seh-1,libstdc++-6}.dll \
           "$usr/x86_64-w64-mingw32/lib/libwinpthread-1.dll"; do
    x86_64-w64-mingw32-strip --strip-unneeded -o "build/runtime/${dll##*/}" "$dll"
done

# strip uses the wall clock. Match the original runtime's PE timestamp
# and recompute the PE checksum, including the last byte of odd-length files.
python3 - <<'PY'
from pathlib import Path
import struct

for dll in Path("build/runtime").glob("lib*.dll"):
    data = bytearray(dll.read_bytes())
    pe, = struct.unpack_from("<I", data, 0x3C)
    if data[pe:pe+4] != b"PE\0\0":
        raise ValueError(dll)
    struct.pack_into("<I", data, pe + 8, 0x6B319083)
    struct.pack_into("<I", data, pe + 88, 0)
    padded = data + bytes(len(data) % 2)
    total = sum(word for word, in struct.iter_unpack("<H", padded))
    while total >> 16:
        total = (total >> 16) + (total & 0xFFFF)
    struct.pack_into("<I", data, pe + 88, total + len(data))
    dll.write_bytes(data)
PY
