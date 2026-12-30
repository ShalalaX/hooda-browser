#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
STAGE_DIR="/tmp/hooda_dmg_stage"
APP_NAME="Hooda.app"
DMG_NAME="Hooda-0.3.0-arm64.dmg"
DMG_PATH="${ROOT_DIR}/${DMG_NAME}"

CMAKE_BIN="$(command -v cmake || echo /opt/homebrew/bin/cmake)"
MACDEPLOYQT_BIN="$(command -v macdeployqt6 || echo "$(brew --prefix qtbase)/bin/macdeployqt")"

echo "==> Building ${APP_NAME}..."
"${CMAKE_BIN}" --build "${BUILD_DIR}" --target neo-nexus

echo "==> Staging ${APP_NAME} in ${STAGE_DIR}..."
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}"
ditto --norsrc --noextattr "${BUILD_DIR}/app/${APP_NAME}" "${STAGE_DIR}/${APP_NAME}"

echo "==> Bundling Qt 6 frameworks & libraries..."
"${MACDEPLOYQT_BIN}" "${STAGE_DIR}/${APP_NAME}" \
    -libpath=/opt/homebrew/lib \
    -always-overwrite || true
rm -f "${STAGE_DIR}/${APP_NAME}/Contents/PlugIns/imageformats/libqsvg.dylib" \
      "${STAGE_DIR}/${APP_NAME}/Contents/PlugIns/iconengines/libqsvgicon.dylib"
printf '[Paths]\nPrefix = ..\nPlugins = PlugIns\n' > "${STAGE_DIR}/${APP_NAME}/Contents/Resources/qt.conf"

echo "==> Stripping extended attributes & ad-hoc signing..."
xattr -cr "${STAGE_DIR}/${APP_NAME}"
codesign --force --deep --sign - "${STAGE_DIR}/${APP_NAME}"
codesign --verify --deep --strict "${STAGE_DIR}/${APP_NAME}"

echo "==> Creating ${DMG_NAME}..."
ln -sfn /Applications "${STAGE_DIR}/Applications"
rm -f "/tmp/${DMG_NAME}" "${DMG_PATH}"
hdiutil create \
    -volname "Hooda" \
    -srcfolder "${STAGE_DIR}" \
    -ov \
    -format UDZO \
    "/tmp/${DMG_NAME}"
cp "/tmp/${DMG_NAME}" "${DMG_PATH}"

echo "==> Done: ${DMG_PATH}"
ls -lh "${DMG_PATH}"
