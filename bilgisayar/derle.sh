#!/bin/sh
# Linux'ta Windows programını derler: apt install g++-mingw-w64-x86-64-posix
set -e; cd "$(dirname "$0")/.."; O=${1:-Avuc-Bilgisayar.exe}; T=$(mktemp -d)
CC="x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-cast-function-type -Wno-misleading-indentation"
x86_64-w64-mingw32-gcc-posix -O2 -c ucuncu/monocypher/monocypher.c -o "$T/m.o"
$CC -shared bilgisayar/xr/avuc_xr.cpp -o "$T/avuc_xr.dll" -static -s -ld3d11 -ldxgi -ldxguid -ld3dcompiler_47 -lxinput1_4 -lwinmm -luuid
$CC bilgisayar/xr/deneme.cpp -o "$T/deneme.exe" -static -s -mwindows -ld3d11 -ldxgi -ldxguid -ld3dcompiler_47 -lshell32 -luuid -lwinmm -lgdi32 -luser32
printf '101 RCDATA "%s/avuc_xr.dll"\n102 RCDATA "%s/deneme.exe"\n' "$T" "$T" > "$T/k.rc"; x86_64-w64-mingw32-windres "$T/k.rc" "$T/k.o"
$CC bilgisayar/ana.cpp bilgisayar/yakala.cpp baglanti/protokol.cpp "$T/m.o" "$T/k.o" -o "$O" -static -mwindows -s \
  -lmfplat -lmf -lmfuuid -lole32 -loleaut32 -ld3d11 -ldxgi -ldxguid -luuid -lstrmiids -lws2_32 -liphlpapi -lbcrypt -lwinmm -lgdi32 -luser32 -lshell32 -lcomdlg32 -ladvapi32
[ -z "$2" ] || cp "$T/avuc_xr.dll" "$T/deneme.exe" "$2"
