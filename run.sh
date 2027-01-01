#!/usr/bin/env bash
# Starts the native program on the installed content, on Linux.
# Usage: ./run.sh [debug|release] [game options]
#   ./run.sh                           the release build
#   ./run.sh --vsync off               the frame rate uncapped
#   ./run.sh debug --fps off           the debug build without the frame rate display
# ./run.sh --help lists the game's options.
# Saves go to out/native/saves, not to Documents, so the real saves are safe while the native program is unfinished. Give
# --saves with another folder to change that.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/scripts/env.sh" "$@"

if [ ! -x "$DETIP_BIN/detip_native" ]; then
    echo "No detip_native in $DETIP_BIN. Run ./build.sh $DETIP_CONFIG first."
    exit 1
fi
if [ ! -f "$DETIP_INSTALL/content/index.csv" ]; then
    echo "No installed content in $DETIP_INSTALL. Run ./install.sh first."
    exit 1
fi
mkdir -p "$DETIP_SAVES"

exec "$DETIP_BIN/detip_native" --content "$DETIP_INSTALL/content" --saves "$DETIP_SAVES" "${DETIP_ARGS[@]}"
