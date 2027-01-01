#!/usr/bin/env bash
# Makes an AppImage of the packaged Linux game (docs/native_builds.md): one file the player makes executable and starts.
# Usage: scripts/appimage.sh <package folder> <file.AppImage>     the folder `cmake --install --component game` made
#
# An AppImage is a small program, AppImage's own runtime, with the game as a packed read only disk behind it. The runtime needs
# nothing installed but fusermount, which every desktop distribution has. mksquashfs (squashfs-tools) packs the disk.
set -euo pipefail

RUNTIME_URL=https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
RUNTIME_SHA256=2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

PACKAGE="$(cd "${1:?the package folder is missing}" && pwd)"
OUTPUT="${2:?the file to make is missing}"
LINUX_FILES="$(cd "$(dirname "${BASH_SOURCE[0]}")/../app/linux" && pwd)"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
curl --fail --location --silent --show-error --output "$WORK/runtime" "$RUNTIME_URL"
echo "$RUNTIME_SHA256  $WORK/runtime" | sha256sum --check --quiet

# What the runtime starts is AppRun; the desktop file and the icon are for the programs that show AppImages in a menu.
mkdir "$WORK/disk"
cp -r "$PACKAGE" "$WORK/disk/game"
cp "$LINUX_FILES/detip.desktop" "$LINUX_FILES/detip.png" "$WORK/disk/"
ln -s detip.png "$WORK/disk/.DirIcon"
ln -s game/detip_native "$WORK/disk/AppRun"

mksquashfs "$WORK/disk" "$WORK/disk.squashfs" -root-owned -noappend -comp zstd -Xcompression-level 19 -quiet -no-progress
cat "$WORK/runtime" "$WORK/disk.squashfs" > "$OUTPUT"
chmod +x "$OUTPUT"
echo "Made $OUTPUT"
