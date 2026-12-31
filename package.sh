#!/bin/sh
# Builds a release ZIP the way CI (.github/workflows/release.yml) does, into dist/.
#   ./package.sh          macOS: dist/libfpv-reVC.zip
#   ./package.sh --win    PC version, from Linux or WSL: dist/libfpv-VC.zip
# Variables: LIBFPV_DIR, LIBFPV_BUILD (as build.sh). Always a release build:
# REVC_FPV_KAMIKAZE is OFF whatever the machine, and build.sh refuses split
# and dev-runtime libfpv builds and one that isn't the checkout's version.
# CI builds from libfpv's main; build from a clean checkout of it (or of a
# release tag) for a ZIP to hand out.
set -e
cd "$(dirname "$0")"
WIN=0
[ "${1:-}" = "--win" ] && WIN=1
LIBFPV_DIR="${LIBFPV_DIR:-$HOME/Projects/libfpv}"
export LIBFPV_DIR
[ -z "$(git -C "$LIBFPV_DIR" status --porcelain --untracked-files=no 2>/dev/null)" ] ||
  echo "warning: $LIBFPV_DIR has uncommitted changes: this libfpv isn't one CI would build" >&2

if [ "$WIN" = 1 ]; then
  LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/win32}"
  export LIBFPV_BUILD
  BUILD=build/win32-release
  MOD_BUILD=$BUILD REVC_FPV_KAMIKAZE=OFF ./build.sh --win
else
  LIBFPV_BUILD="${LIBFPV_BUILD:-$LIBFPV_DIR/build/mac}"
  export LIBFPV_BUILD
  BUILD=build/release
  MOD_BUILD=$BUILD REVC_FPV_KAMIKAZE=OFF ./build.sh
fi
[ "$(sed -n 's/^REVC_FPV_KAMIKAZE:BOOL=//p' "$BUILD/CMakeCache.txt")" = OFF ] || {
  echo "$BUILD was configured with REVC_FPV_KAMIKAZE on: not a release build" >&2; exit 1; }

rm -rf dist/pkg
if [ "$WIN" = 1 ]; then
  pkg=dist/pkg/libfpv
  mkdir -p "$pkg"
  cp "$BUILD/libfpv-VC.asi" "$BUILD/libfpv-VC.core.dll" "$LIBFPV_BUILD/libfpv.dll" "$pkg/"
  cp "$LIBFPV_DIR/LICENSE" "$pkg/libfpv.LICENSE.txt"
  cp LICENSE "$pkg/LICENSE.txt"
  zip_name=libfpv-VC.zip
  dir=libfpv
else
  pkg=dist/pkg/libfpv-reVC
  mkdir -p "$pkg"
  cp "$BUILD/libfpv-reVC.dylib" install.sh uninstall.sh "$pkg/"
  # libfpv.dylib is a symlink chain: ship the real file under the plain name.
  cp -L "$LIBFPV_BUILD/libfpv.dylib" "$pkg/libfpv.dylib"
  cp "$LIBFPV_DIR/LICENSE" "$pkg/libfpv.LICENSE.txt"
  chmod +x "$pkg/install.sh" "$pkg/uninstall.sh"
  zip_name=libfpv-reVC.zip
  dir=libfpv-reVC
fi
rm -f "dist/$zip_name"
(cd dist/pkg && zip -9 -r "../$zip_name" "$dir" >/dev/null)
rm -rf dist/pkg
echo "dist/$zip_name"
