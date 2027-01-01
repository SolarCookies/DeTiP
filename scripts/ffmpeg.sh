#!/usr/bin/env bash
# Builds the part of FFmpeg the game plays its movies with, on Linux and on a Mac (docs/native_builds.md): four small shared
# libraries that only read and decode. The first run fetches the source, later ones find the libraries made.
# Usage: scripts/ffmpeg.sh <folder>     the folder gets include, lib and FFmpeg's licence; the build is given it as DETIP_FFMPEG_FOLDER
#
# What is in it: the game's own movies (ASF with WMV3 video and WMA 2 or WMA Pro sound), and the mp4 with H.264 and AAC that an
# install made on Windows has. Nothing under the GPL is, so the libraries are LGPL 2.1 or later.
set -euo pipefail

VERSION=8.1.4
SHA256=8155bdaf6640bfcec206d543a152832d1737a225eb64edf7d9e4f912f0f04bac
URL="https://ffmpeg.org/releases/ffmpeg-$VERSION.tar.xz"

mkdir -p "${1:?the folder to build into is missing}"
FOLDER="$(cd "$1" && pwd)"
[ "$(cat "$FOLDER/version" 2> /dev/null)" != "$VERSION" ] || exit 0

WORK="$FOLDER/work"
rm -rf "$WORK"
mkdir -p "$WORK"
echo "Fetching FFmpeg from $URL"
curl --fail --location --silent --show-error --output "$WORK/ffmpeg.tar.xz" "$URL"
# The sums are compared here, as a Mac's sha256sum knows other options than Linux's.
SUM="$(sha256sum < "$WORK/ffmpeg.tar.xz" | cut -d ' ' -f 1)"
[ "$SUM" = "$SHA256" ] || { echo "The file fetched is not the one expected: its sum is $SUM"; exit 1; }
tar -xf "$WORK/ffmpeg.tar.xz" -C "$WORK"

OPTIONS=(
    --prefix="$FOLDER" --cc=clang --enable-shared --disable-static
    --disable-autodetect --disable-everything --disable-programs --disable-doc --disable-network
    --disable-avdevice --disable-avfilter --disable-swscale
    --enable-protocol=file --enable-demuxer=asf,mov --enable-parser=vc1,h264,aac
    --enable-decoder=wmv3,vc1,wmav2,wmapro,h264,aac
)
if [ "$(uname)" = Darwin ]; then
    export MACOSX_DEPLOYMENT_TARGET=14.0  # as in CMakePresets.json
    OPTIONS+=(--install-name-dir=@rpath)
elif ! command -v nasm > /dev/null; then
    OPTIONS+=(--disable-x86asm)  # decodes slower, and still well above the movies' speed
fi

echo "Building FFmpeg $VERSION"
cd "$WORK/ffmpeg-$VERSION"
./configure "${OPTIONS[@]}" > "$WORK/build.log" 2>&1 && make -j "$(getconf _NPROCESSORS_ONLN)" install >> "$WORK/build.log" 2>&1 || { tail -30 "$WORK/build.log"; exit 1; }
cp COPYING.LGPLv2.1 "$FOLDER/"
cd "$FOLDER"
rm -rf "$WORK" share
echo "$VERSION" > version
