#!/usr/bin/env bash
# Makes a disk image of the packaged Mac game (docs/native_builds.md): the player opens it and drags the game onto Applications.
# Usage: scripts/dmg.sh <DeTiP.app> <file.dmg>     the app `cmake --install --component game` made, already signed; on a Mac only
set -euo pipefail

APP="${1:?the app is missing}"
OUTPUT="${2:?the file to make is missing}"
TRIES=5

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir "$WORK/disk"
ditto "$APP" "$WORK/disk/$(basename "$APP")"
ln -s /Applications "$WORK/disk/Applications"

# macOS looks through a disk it has just been given, and while it does hdiutil cannot let go of it and fails ("Resource busy").
for ((try = 1; ; ++try)); do
    if hdiutil create -volname DeTiP -srcfolder "$WORK/disk" -fs HFS+ -format ULMO -ov "$OUTPUT"; then break; fi
    if ((try == TRIES)); then exit 1; fi
    sleep $((try * 5))
done
hdiutil verify -quiet "$OUTPUT"
echo "Made $OUTPUT"
