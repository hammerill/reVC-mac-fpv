#!/bin/sh
# Developer loop for the PC version (from Linux or WSL): builds the mod for
# 32-bit Windows and copies it into the game's modloader folder.
#   ./deploy-win.sh
#   GAME=/path/to/Vice\ City ./deploy-win.sh   # another install
# libfpv comes from build/win32 of the libfpv checkout (LIBFPV_DIR, default
# ~/Projects/libfpv), or build/win32-kamikaze on a kamikaze dev machine
# (LIBFPV_KAMIKAZE_DEV=1 or true, libfpv AGENTS.md); LIBFPV_DLL picks another
# one. The mod is built for the same kind (REVC_FPV_KAMIKAZE): fpv_frame's
# layout differs, so a mismatched pair is refused.
# A running game picks up a new core within a second (the loader hot-reloads
# it); a new loader or libfpv.dll needs a restart.
set -e
cd "$(dirname "$0")"
GAME="${GAME:-/mnt/d/Games/Grand Theft Auto - Vice City}"
DEST="$GAME/modloader/libfpv"
LIBFPV_DIR="${LIBFPV_DIR:-$HOME/Projects/libfpv}"
case "${LIBFPV_KAMIKAZE_DEV:-}" in
    1|true) KAMIKAZE=ON; BUILD=build/win32-kamikaze; LIB_DEFAULT="$LIBFPV_DIR/build/win32-kamikaze/libfpv.dll" ;;
    *) KAMIKAZE=OFF; BUILD=build/win32; LIB_DEFAULT="$LIBFPV_DIR/build/win32/libfpv.dll" ;;
esac
LIB="${LIBFPV_DLL:-$LIB_DEFAULT}"
[ -f "$LIB" ] || { echo "missing $LIB: build libfpv for win32 first" >&2; exit 1; }
# A stale build next to a newer checkout: the mod is built with the newer header.
VER=$(sed -n 's/^#define LIBFPV_VERSION_\(MAJOR\|MINOR\|PATCH\) *\([0-9]*\)$/\2/p' "$LIBFPV_DIR/include/libfpv.h" | paste -sd.)
strings "$LIB" | grep -qx "$VER" || {
  echo "$LIB is not libfpv $VER (the checkout's version): rebuild it (cmake --build $(dirname "$LIB"))" >&2
  exit 1; }
# The kind of the libfpv.dll at hand: only kamikaze builds export the warhead.
LIB_KAMIKAZE=OFF
grep -q fpv_kamikaze_poll_detonation "$LIB" && LIB_KAMIKAZE=ON
[ -z "${LIBFPV_DLL:-}" ] || KAMIKAZE=$LIB_KAMIKAZE
[ "$KAMIKAZE" = "$LIB_KAMIKAZE" ] || {
  echo "LIBFPV_KAMIKAZE_DEV asks for kamikaze=$KAMIKAZE but $LIB is kamikaze=$LIB_KAMIKAZE" >&2
  exit 1; }
cmake -S . -B "$BUILD" -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-i686.cmake -DCMAKE_BUILD_TYPE=Release \
  -DLIBFPV_DIR="$LIBFPV_DIR" -DREVC_FPV_KAMIKAZE=$KAMIKAZE >/dev/null
cmake --build "$BUILD" -j
MOD_KAMIKAZE=$(sed -n 's/^REVC_FPV_KAMIKAZE:BOOL=//p' "$BUILD/CMakeCache.txt")
[ "$MOD_KAMIKAZE" = "$LIB_KAMIKAZE" ] || {
  echo "the mod is built with REVC_FPV_KAMIKAZE=${MOD_KAMIKAZE:-<unset>} but $LIB is kamikaze=$LIB_KAMIKAZE" >&2
  exit 1; }
[ -d "$GAME/modloader" ] || { echo "no modloader folder in $GAME: install Mod Loader first" >&2; exit 1; }
mkdir -p "$DEST"
# The loader is locked while the game runs; it only changes rarely.
cp "$BUILD/libfpv-VC.asi" "$DEST/" 2>/dev/null || echo "loader in use, kept the running one"
# The running game hot-reloads the core within a second of this copy.
cp "$BUILD/libfpv-VC.core.dll" "$DEST/"
cp "$LIB" "$DEST/" 2>/dev/null || echo "libfpv.dll in use, kept the running one (restart the game for a new libfpv)"
cp "$LIBFPV_DIR/LICENSE" "$DEST/libfpv-LICENSE.txt" 2>/dev/null || true
echo "deployed to $DEST (kamikaze=$LIB_KAMIKAZE, libfpv from $LIB)"
