#!/usr/bin/env bash
set -euo pipefail

# Template packaging script for macOS Intel (to be run on macOS with Qt 6 & CMake installed).
REPO_ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build-macos"
APP_NAME="MacBookFanControlCenter"
DMG_OUT="${REPO_ROOT}/dist/${APP_NAME}-macos-x86_64.dmg"

cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" --config Release -j"$(sysctl -n hw.ncpu)"
ctest --test-dir "${BUILD_DIR}" --output-on-failure

mkdir -p "${REPO_ROOT}/dist"
if command -v macdeployqt >/dev/null 2>&1; then
    macdeployqt "${BUILD_DIR}/${APP_NAME}.app" -dmg || true
fi

if [ -f "${BUILD_DIR}/${APP_NAME}.dmg" ]; then
    mv "${BUILD_DIR}/${APP_NAME}.dmg" "${DMG_OUT}"
    echo "Created DMG: ${DMG_OUT}"
else
    echo "Build finished in ${BUILD_DIR}. Package ${APP_NAME} manually with hdiutil or macdeployqt."
fi
