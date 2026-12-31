#!/bin/sh
# Developer loop (macOS): builds libfpv and the plugin (build.sh), installs
# both into the game (install.sh) and checks that the game now holds exactly
# what was built.
#   ./deploy.sh
# Variables:
#   LIBFPV_DIR         the libfpv checkout (default ~/Projects/libfpv)
#   LIBFPV_BUILD       another libfpv build folder (default $LIBFPV_DIR/build/mac)
#   GTAVC_APP          the game (default /Applications/GTA Vice City.app)
#   REVC_FPV_KAMIKAZE  ON or OFF (build.sh); default ON on a kamikaze dev
#                      machine (LIBFPV_KAMIKAZE_DEV=1 or true), else OFF
# The PC version has deploy-win.sh. dylibs are loaded once, at launch: restart
# the game afterwards.
set -e
cd "$(dirname "$0")"
LIBFPV_DIR="${LIBFPV_DIR:-$HOME/Projects/libfpv}"
LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/mac}"
APP="${GTAVC_APP:-/Applications/GTA Vice City.app}"
export LIBFPV_DIR LIBFPV_BUILD
# Refuses a stale, split or foreign libfpv build before anything is copied.
./build.sh
LIB="$LIBFPV_BUILD/libfpv.dylib"

LIBFPV_DYLIB="$LIB" LIBFPV_LICENSE="$LIBFPV_DIR/LICENSE" ./install.sh "$APP"

FRAMEWORKS="$APP/Contents/Frameworks"
cmp -s build/libfpv-reVC.dylib "$FRAMEWORKS/libfpv-reVC.dylib" || {
  echo "$FRAMEWORKS/libfpv-reVC.dylib is not the plugin just built" >&2; exit 1; }
cmp -s "$LIB" "$FRAMEWORKS/libfpv.dylib" || {
  echo "$FRAMEWORKS/libfpv.dylib is not $LIB" >&2; exit 1; }
# Names from before the libfpv label would load a second copy.
[ ! -e "$FRAMEWORKS/reVC-fpv.dylib" ] || { echo "can't remove the old $FRAMEWORKS/reVC-fpv.dylib" >&2; exit 1; }

VERSION=$(sed -nE 's/^#define LIBFPV_VERSION_(MAJOR|MINOR|PATCH) +([0-9]+)$/\2/p' "$LIBFPV_DIR/include/libfpv.h" | paste -sd. -)
KAMIKAZE=$(sed -n 's/^REVC_FPV_KAMIKAZE:BOOL=//p' build/CMakeCache.txt)
STATE="the game isn't running"
pgrep -f "$APP/Contents/MacOS/" >/dev/null 2>&1 && STATE="THE GAME IS RUNNING: RESTART IT to load the new plugin and libfpv"
echo "deployed to $FRAMEWORKS: the plugin (kamikaze $KAMIKAZE) and libfpv $VERSION (whole, from $LIBFPV_BUILD); $STATE"
