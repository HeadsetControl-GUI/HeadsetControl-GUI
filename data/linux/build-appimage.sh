#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT

cd "$work"
curl --fail --location --retry 3 --output linuxdeploy-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage
echo 'c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d  linuxdeploy-x86_64.AppImage' | sha256sum --check
curl --fail --location --retry 3 --output linuxdeploy-plugin-qt-x86_64.AppImage \
    https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage
echo '15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724  linuxdeploy-plugin-qt-x86_64.AppImage' | sha256sum --check
chmod +x linuxdeploy*.AppImage

desktop="$root/data/linux/applications/HeadsetControl-GUI.desktop"
desktop-file-validate "$desktop"
export APPIMAGE_EXTRACT_AND_RUN=1
export QMAKE="$(command -v qmake)"
export LDAI_OUTPUT=HeadsetControl-GUI_linux_x86_64.AppImage
export LDAI_VERSION="$GUI_VERSION"

install -Dm644 "$root/LICENSE" AppDir/usr/share/licenses/headsetcontrol-gui/LICENSE
# The bundled strip tool cannot handle every ELF section in Ubuntu 24.04 libraries.
NO_STRIP=true ./linuxdeploy-x86_64.AppImage \
    --appdir AppDir \
    --executable "$root/build/HeadsetControl-GUI" \
    --desktop-file "$desktop" \
    --icon-file "$root/data/linux/icons/hicolor/256x256/apps/org.headsetcontrol.HeadsetControl-GUI.png" \
    --plugin qt --output appimage
./"$LDAI_OUTPUT" --appimage-extract usr/bin/HeadsetControl-GUI
test -x squashfs-root/usr/bin/HeadsetControl-GUI
mv "$LDAI_OUTPUT" "$root/"
