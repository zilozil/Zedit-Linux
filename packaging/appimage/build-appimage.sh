#!/usr/bin/env bash
# Build a self-contained Zedit AppImage.
#
# Prerequisites: cmake, ninja, a Qt 6 dev toolchain (qt6-base-dev,
# qt6-declarative-dev, qt6-quickcontrols2-dev, qt6-svg-dev, libgl1-mesa-dev),
# FFmpeg development libraries (libavcodec/libavformat/libswscale/libswresample/
# libavutil dev), and linuxdeploy (downloaded automatically).
#
# Usage: ./packaging/appimage/build-appimage.sh [build-dir]
set -euo pipefail

APP_NAME="Zedit"
APP_ID="com.zedit.Zedit"
VERSION="${VERSION:-$(git -C "$(dirname "$0")/../.." describe --tags --always 2>/dev/null || echo 0.1.0)}"
BUILD_DIR="${1:-build-appimage}"
REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
STAGE="$REPO_ROOT/$BUILD_DIR/appdir"

command -v cmake >/dev/null || { echo "cmake is required"; exit 1; }
command -v linuxdeploy >/dev/null || {
    echo "linuxdeploy not found; downloading to /tmp..."
    curl -L -o /tmp/linuxdeploy \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
    chmod +x /tmp/linuxdeploy
    LINUXDEPLOY=/tmp/linuxdeploy
}
LINUXDEPLOY="${LINUXDEPLOY:-linuxdeploy}"

cd "$REPO_ROOT"
cmake -B "$BUILD_DIR/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$STAGE/usr" \
    -DZEDIT_BUILD_APP=ON \
    -DZEDIT_BUILD_TESTS=OFF
cmake --build "$BUILD_DIR/build" -j"$(nproc)"
cmake --install "$BUILD_DIR/build"

install -Dm644 packaging/linux/com.zedit.Zedit.desktop \
    "$STAGE/usr/share/applications/$APP_ID.desktop"
install -Dm644 packaging/linux/com.zedit.Zedit.svg \
    "$STAGE/usr/share/icons/hicolor/scalable/apps/$APP_ID.svg"

# linuxdeploy bundles Qt libraries and FFmpeg dependencies and generates the AppImage.
VERSION="$VERSION" "$LINUXDEPLOY" \
    --appdir "$STAGE" \
    --desktop-file "$STAGE/usr/share/applications/$APP_ID.desktop" \
    --icon-file "$STAGE/usr/share/icons/hicolor/scalable/apps/$APP_ID.svg" \
    --executable "$STAGE/usr/bin/zedit" \
    --output appimage

echo "AppImage written to $REPO_ROOT/${APP_NAME}-${VERSION}-x86_64.AppImage"
