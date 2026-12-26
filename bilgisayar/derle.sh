#!/bin/sh
# Linux'ta Windows programını derler: apt install g++-mingw-w64-x86-64-posix
set -e; cd "$(dirname "$0")/.."; O=${1:-Avuc-Bilgisayar.exe}; T=$(mktemp -d)
x86_64-w64-mingw32-gcc-posix -O2 -c ucuncu/monocypher/monocypher.c -o "$T/m.o"
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -Wno-cast-function-type bilgisayar/ana.cpp bilgisayar/yakala.cpp baglanti/protokol.cpp "$T/m.o" -o "$O" -static -mwindows -s \
  -lmfplat -lmf -lmfuuid -lole32 -loleaut32 -ld3d11 -ldxgi -ldxguid -luuid -lstrmiids -lws2_32 -liphlpapi -lbcrypt -lwinmm -lgdi32 -luser32 -lshell32
