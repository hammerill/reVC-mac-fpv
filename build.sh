#!/bin/sh
# Builds libfpv and the mod, and checks that they belong together.
#   ./build.sh          macOS (arm64): libfpv's build/mac, the plugin in build/
#   ./build.sh --win    32-bit Windows, from Linux or WSL: libfpv's build/win32,
#                       the mod in build/win32
# Variables:
#   LIBFPV_DIR         the libfpv checkout (default ~/Projects/libfpv)
#   LIBFPV_BUILD       another libfpv build folder (configured if it has no
#                      CMakeCache.txt)
#   MOD_BUILD          the mod's build folder (default build, or build/win32)
#   REVC_FPV_KAMIKAZE  ON or OFF: the mod asks libfpv for its warhead
#                      (FPV_INIT_KAMIKAZE). Default ON on a kamikaze dev machine
#                      (LIBFPV_KAMIKAZE_DEV=1 or true, libfpv AGENTS.md), else
#                      OFF. libfpv itself is built the same way either way.
# Refuses a libfpv build that isn't the checkout's version (the mod is
# compiled against the checkout's libfpv.h), a split build (the mod ships the
# whole library) and a dev-runtime build.
set -e
cd "$(dirname "$0")"
WIN=0
for arg in "$@"; do
  case "$arg" in
    --win) WIN=1 ;;
    *) echo "usage: $0 [--win]" >&2; exit 2 ;;
  esac
done
LIBFPV_DIR="${LIBFPV_DIR:-$HOME/Projects/libfpv}"
[ -f "$LIBFPV_DIR/include/libfpv.h" ] || { echo "no libfpv checkout at $LIBFPV_DIR (set LIBFPV_DIR)" >&2; exit 1; }
if [ -z "${REVC_FPV_KAMIKAZE:-}" ]; then
  case "${LIBFPV_KAMIKAZE_DEV:-}" in
    1|true) REVC_FPV_KAMIKAZE=ON ;;
    *) REVC_FPV_KAMIKAZE=OFF ;;
  esac
fi
if [ "$WIN" = 1 ]; then
  LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/win32}"
  LIB="$LIBFPV_BUILD/libfpv.dll"
  MOD_BUILD="${MOD_BUILD:-build/win32}"
  LIB_TOOLCHAIN="-DCMAKE_TOOLCHAIN_FILE=$LIBFPV_DIR/cmake/toolchains/mingw-w64-i686.cmake"
  MOD_TOOLCHAIN="-DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686.cmake"
else
  LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/mac}"
  LIB="$LIBFPV_BUILD/libfpv.dylib"
  MOD_BUILD="${MOD_BUILD:-build}"
  LIB_TOOLCHAIN=""
  MOD_TOOLCHAIN=""
fi
JOBS=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 4)

# libfpv: configured if new, always rebuilt (a second when up to date), so a
# stale binary is never what gets deployed.
if [ ! -f "$LIBFPV_BUILD/CMakeCache.txt" ]; then
  cmake -S "$LIBFPV_DIR" -B "$LIBFPV_BUILD" $LIB_TOOLCHAIN -DCMAKE_BUILD_TYPE=Release \
    -DLIBFPV_BUILD_TESTS=OFF -DLIBFPV_BUILD_EXAMPLES=OFF >/dev/null
fi
cache_on() {  # a CMake boolean in libfpv's cache is on
  case "$(sed -n "s/^$1:[A-Z]*=//p" "$LIBFPV_BUILD/CMakeCache.txt" | tr '[:lower:]' '[:upper:]')" in
    ON|1|TRUE|YES|Y) return 0 ;;
    *) return 1 ;;
  esac
}
if cache_on LIBFPV_SPLIT_PROCESS; then
  echo "$LIBFPV_BUILD is a split build (LIBFPV_SPLIT_PROCESS=ON); the mod ships the whole library:" >&2
  echo "  LIBFPV_BUILD=<a build without it> $0 $*" >&2
  exit 1
fi
if cache_on LIBFPV_DEV_RUNTIME; then
  echo "$LIBFPV_BUILD is a dev-runtime build (LIBFPV_DEV_RUNTIME=ON), never for this mod" >&2
  exit 1
fi
cmake --build "$LIBFPV_BUILD" --target fpv -j"$JOBS"
[ -f "$LIB" ] || { echo "the libfpv build made no $LIB" >&2; exit 1; }
VERSION=$(sed -nE 's/^#define LIBFPV_VERSION_(MAJOR|MINOR|PATCH) +([0-9]+)$/\2/p' "$LIBFPV_DIR/include/libfpv.h" | paste -sd. -)
strings -a "$LIB" | grep -qx "$VERSION" || {
  echo "$LIB is not libfpv $VERSION (the checkout's version): is $LIBFPV_BUILD from another checkout?" >&2
  exit 1; }

# The mod, against the checkout's headers.
cmake -S . -B "$MOD_BUILD" $MOD_TOOLCHAIN -DCMAKE_BUILD_TYPE=Release -DLIBFPV_DIR="$LIBFPV_DIR" \
  -DREVC_FPV_KAMIKAZE="$REVC_FPV_KAMIKAZE" >/dev/null
if [ "$WIN" = 1 ]; then
  cmake --build "$MOD_BUILD" -j"$JOBS"
else
  # check_libfpv: the dylib has every function the plugin loads, and its ABI.
  cmake --build "$MOD_BUILD" -j"$JOBS" --target revc_fpv check_libfpv
  "$MOD_BUILD/check_libfpv" "$LIB" >&2
fi
echo "built: libfpv $VERSION ($LIB), the mod in $MOD_BUILD (kamikaze $REVC_FPV_KAMIKAZE)"
