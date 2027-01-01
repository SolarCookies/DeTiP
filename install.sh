#!/usr/bin/env bash
# Converts your copy of the game into the native formats, into out/install/full, on Linux. What is installed already and up to
# date is skipped, so running it again is quick.
# Usage: ./install.sh [disc image or game folder] [installer options]
#   ./install.sh                       from the game_files folder (default.xex and Beta)
#   ./install.sh ~/game.iso            from a disc image
#   ./install.sh --redo textures       the textures converted again
# The installer's options are listed by ./install.sh --help. It always uses the release build.
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/scripts/env.sh"

if [ ! -x "$DETIP_BIN/detip_install" ]; then
    echo "No detip_install in $DETIP_BIN. Run ./build.sh first."
    exit 1
fi

# A first argument that is not an option is where the game is.
SOURCE="$DETIP_ROOT/game_files"
if [ $# -gt 0 ] && [[ "$1" != --* ]]; then
    SOURCE=$1
    shift
fi
exec "$DETIP_BIN/detip_install" --out "$DETIP_INSTALL" --source "$SOURCE" "$@"
