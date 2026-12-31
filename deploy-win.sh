#!/bin/sh
# Developer loop for the PC version (from Linux or WSL): builds libfpv and the
# mod for 32-bit Windows (build.sh --win), copies them into the game's
# modloader folder and checks that it now holds exactly what was built.
#   ./deploy-win.sh
# Variables:
#   GAME               the game folder (default /mnt/d/Games/Grand Theft Auto - Vice City)
#   LIBFPV_DIR         the libfpv checkout (default ~/Projects/libfpv)
#   LIBFPV_BUILD       another libfpv build folder (default $LIBFPV_DIR/build/win32)
#   REVC_FPV_KAMIKAZE  ON or OFF (build.sh); default ON on a kamikaze dev
#                      machine (LIBFPV_KAMIKAZE_DEV=1 or true), else OFF
# A running game holds the loader and libfpv.dll: they are moved aside into
# $GAME/libfpv-old/ (outside modloader, which would load them again) and the
# new ones copied in; the next start loads them. The core is hot-reloaded
# within a second of its copy.
set -e
cd "$(dirname "$0")"
GAME="${GAME:-/mnt/d/Games/Grand Theft Auto - Vice City}"
DEST="$GAME/modloader/libfpv"
OLD="$GAME/libfpv-old"
LIBFPV_DIR="${LIBFPV_DIR:-$HOME/Projects/libfpv}"
LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/win32}"
export LIBFPV_DIR LIBFPV_BUILD
[ -d "$GAME/modloader" ] || { echo "no modloader folder in $GAME: install Mod Loader first (or set GAME)" >&2; exit 1; }
# Refuses a stale, split or foreign libfpv build before anything is copied.
./build.sh --win
LIB="$LIBFPV_BUILD/libfpv.dll"
BUILD=build/win32

# What earlier deploys moved aside; whatever a running game still holds stays.
rm -f "$OLD"/* 2>/dev/null || true
mkdir -p "$DEST"
STAMP=$(date +%Y%m%d-%H%M%S)
RESTART=""
put() {  # source, name in $DEST: a file the game holds is renamed away first
  if ! cp "$1" "$DEST/$2" 2>/dev/null; then
    mkdir -p "$OLD"
    mv "$DEST/$2" "$OLD/$2.old-$STAMP" || { echo "can't replace $DEST/$2" >&2; exit 1; }
    cp "$1" "$DEST/$2"
    RESTART="$RESTART $2"
  fi
  cmp -s "$1" "$DEST/$2" || { echo "$DEST/$2 is not $1" >&2; exit 1; }
}
# libfpv before the core: a hot-reloaded core must find the libfpv it was built for.
put "$LIB" libfpv.dll
put "$BUILD/libfpv-VC.asi" libfpv-VC.asi
put "$BUILD/libfpv-VC.core.dll" libfpv-VC.core.dll
cp "$LIBFPV_DIR/LICENSE" "$DEST/libfpv.LICENSE.txt"
cp LICENSE "$DEST/LICENSE.txt"
# Earlier deploys named libfpv's license differently.
rm -f "$DEST/libfpv-LICENSE.txt"

VERSION=$(sed -nE 's/^#define LIBFPV_VERSION_(MAJOR|MINOR|PATCH) +([0-9]+)$/\2/p' "$LIBFPV_DIR/include/libfpv.h" | paste -sd. -)
KAMIKAZE=$(sed -n 's/^REVC_FPV_KAMIKAZE:BOOL=//p' "$BUILD/CMakeCache.txt")
STATE="the game isn't running"
if command -v tasklist.exe >/dev/null 2>&1 && tasklist.exe /FI "IMAGENAME eq gta-vc.exe" 2>/dev/null | grep -qi gta-vc.exe; then
  if [ -n "$RESTART" ]; then
    STATE="the game is running: the core reloads by itself, but RESTART THE GAME for the new$RESTART"
  else
    STATE="the game is running: the core reloads by itself"
  fi
fi
echo "deployed to $DEST: the mod (kamikaze $KAMIKAZE) and libfpv $VERSION (whole, from $LIBFPV_BUILD); $STATE"
