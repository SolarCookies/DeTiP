# Shared by build.sh, install.sh and run.sh: where the native program is built, installed and kept (env.bat on Windows).
# Usage: source env.sh "$@"
#   A first argument of debug or release picks the build (release without one). Everything after it, or all of them when the
#   first is not a build, is left in DETIP_ARGS for the program the caller starts.

DETIP_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

DETIP_CONFIG=release
case "${1:-}" in
    debug | release) DETIP_CONFIG=$1; shift ;;
esac
DETIP_ARGS=("$@")

DETIP_PRESET="linux-amd64-$DETIP_CONFIG"
DETIP_BIN="$DETIP_ROOT/out/native/$DETIP_PRESET/bin"
DETIP_INSTALL="$DETIP_ROOT/out/install/full"
DETIP_SAVES="$DETIP_ROOT/out/native/saves"
