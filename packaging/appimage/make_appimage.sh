#!/bin/sh
# Makes the AppImage from a built release tree. The result holds what the .tar.gz does, in usr/bin.
#
#   make_appimage.sh BUILD_DIR APPIMAGETOOL RUNTIME OUTPUT
#
# APPIMAGETOOL and RUNTIME are those of github.com/AppImage (appimagetool, type2-runtime).
set -eu
[ $# -eq 4 ] || { echo "usage: $0 BUILD_DIR APPIMAGETOOL RUNTIME OUTPUT" >&2; exit 2; }
source_dir=$(cd "$(dirname "$0")/../.." && pwd)
app=$(mktemp -d)/GoonDocks.AppDir

cmake --install "$1" --prefix "$app/usr/bin"
install -m 755 "$source_dir/packaging/appimage/AppRun" "$app/AppRun"
install -m 644 "$source_dir/packaging/appimage/goondocks.desktop" "$app/goondocks.desktop"
install -m 644 "$source_dir/images/icon.png" "$app/goondocks.png"
ln -s goondocks.png "$app/.DirIcon"
# RecompLauncher reads it from the root of the image.
install -m 644 "$source_dir/packaging/recomplauncher.json" "$app/recomplauncher.json"

# Unpacked rather than mounted, so that build machines without FUSE can run it.
ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "$2" --no-appstream --runtime-file "$3" "$app" "$4"
