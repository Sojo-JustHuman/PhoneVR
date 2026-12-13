#!/usr/bin/env bash
# PhoneVR Hands: bağımlılıkları sabit sürümlerle hazırlar.
#
# Orijinal prepare-alvr-deps.sh her derlemede "cargo update" çalıştırıyor ve
# araçların en son sürümlerini kuruyor. 2024'te yazılmış ALVR 20.8 kodu bunlarla
# zamanla bozulabilir. Burada her şeyi o döneme ait sürümlere sabitliyoruz ki
# derleme yıllar sonra da aynı şekilde çalışsın.
set -euo pipefail

CARGO_NDK_VERSION="3.5.4"
CBINDGEN_VERSION="0.27.0"
CARDBOARD_COMMIT="cc08791"   # nift4/cardboard, 2024-09-27

rustup target add \
    aarch64-linux-android \
    armv7-linux-androideabi \
    x86_64-linux-android \
    i686-linux-android

cargo install cargo-ndk --version "$CARGO_NDK_VERSION" --locked
cargo install cbindgen --version "$CBINDGEN_VERSION" --locked

# Cardboard SDK (sabit commit)
rm -rf cardboard cardboard-src
git clone https://github.com/nift4/cardboard.git cardboard-src
git -C cardboard-src checkout "$CARDBOARD_COMMIT"
pushd cardboard-src
# Maven sunucusu geçici 429 hatası verebiliyor: 3 kez dene
ok=0
for i in 1 2 3; do
    if ./gradlew sdk:assembleRelease -Parm64-v8a; then ok=1; break; fi
    echo "Cardboard derleme denemesi $i başarısız, 60 sn sonra tekrar"; sleep 60
done
[ "$ok" = 1 ] || exit 1
popd

mkdir cardboard
mv cardboard-src/sdk/build/outputs/aar/sdk-release.aar cardboard/cardboard-sdk.aar
cp cardboard-src/sdk/include/cardboard.h cardboard/cardboard.h
rm -rf cardboard-src
