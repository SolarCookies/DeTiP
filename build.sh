#!/usr/bin/env bash
# Builds the native program (detip_native) and its installer (detip_install) into out/native, on Linux.
# Usage: ./build.sh [debug|release] [more cmake --build options]
#   ./build.sh                         the release build
#   ./build.sh debug                   the debug build
#   ./build.sh release --clean-first   everything built again
# DETIP_CMAKE_ARGS in the environment are more options for the first configure, DETIP_TARGETS other targets than the two.
# What has to be installed first is in docs/native_linux.md. The shader compiler and FFmpeg are fetched the first time.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/scripts/env.sh" "$@"

# Ubuntu keeps its newer compilers in folders of their own: the newest one is used.
for folder in $(ls -d /usr/lib/llvm-*/bin 2> /dev/null | sort -V); do
    if [ -x "$folder/clang++" ]; then PATH="$folder:$PATH"; fi
done

for tool in cmake ninja make clang++ curl; do
    command -v "$tool" > /dev/null || { echo "$tool is not installed. docs/native_linux.md lists what the build needs."; exit 1; }
done

# Microsoft's DirectX Shader Compiler, the release the Windows build has in thirdparty/dxc.
DXC_URL=https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.8.2407/linux_dxc_2024_07_31.x86_64.tar.gz
DXC_SHA256=b58725ac191df0686994fb9d54d27ee8dd3f180b023d562733112a499ea1195c
DXC_FOLDER="$DETIP_ROOT/out/tools/dxc_1.8.2407"
if [ ! -x "$DXC_FOLDER/bin/dxc" ]; then
    echo "Fetching the shader compiler from $DXC_URL"
    mkdir -p "$DXC_FOLDER"
    curl --fail --location --silent --show-error --output "$DXC_FOLDER.tar.gz" "$DXC_URL"
    echo "$DXC_SHA256  $DXC_FOLDER.tar.gz" | sha256sum --check --quiet
    tar -xzf "$DXC_FOLDER.tar.gz" -C "$DXC_FOLDER"
    chmod +x "$DXC_FOLDER/bin/dxc"
    rm "$DXC_FOLDER.tar.gz"
fi

FFMPEG_FOLDER="$DETIP_ROOT/out/tools/ffmpeg"
bash "$DETIP_ROOT/scripts/ffmpeg.sh" "$FFMPEG_FOLDER"

cd "$DETIP_ROOT"
[ -f "$DETIP_BIN/../build.ninja" ] || cmake --preset "$DETIP_PRESET" -DDETIP_DXC="$DXC_FOLDER/bin/dxc" -DDETIP_FFMPEG_FOLDER="$FFMPEG_FOLDER" ${DETIP_CMAKE_ARGS:-}
cmake --build --preset "$DETIP_PRESET" --target ${DETIP_TARGETS:-detip_native detip_install} "${DETIP_ARGS[@]}"
echo "Built into $DETIP_BIN"
