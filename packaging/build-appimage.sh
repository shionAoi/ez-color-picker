#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_NAME="ez-color-picker"
VERSION="0.1.0"
BIN_PATH="${ROOT_DIR}/build/${APP_NAME}"
DIST_DIR="${ROOT_DIR}/dist"
OUT_APPIMAGE="${DIST_DIR}/${APP_NAME}-${VERSION}-x86_64.AppImage"
CACHE_DIR="${XDG_CACHE_HOME:-${HOME}/.cache}/ez-color-picker-build"
APPIMAGETOOL="${CACHE_DIR}/appimagetool-x86_64.AppImage"
APPIMAGETOOL_URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"

if [[ ! -x "${BIN_PATH}" ]]; then
    echo "error: binary not found at ${BIN_PATH}; run 'make build' first" >&2
    exit 1
fi

mkdir -p "${CACHE_DIR}" "${DIST_DIR}"
if [[ ! -x "${APPIMAGETOOL}" ]]; then
    echo "Downloading appimagetool to ${APPIMAGETOOL}..."
    curl -fsSL "${APPIMAGETOOL_URL}" -o "${APPIMAGETOOL}"
    chmod +x "${APPIMAGETOOL}"
fi

STAGE_DIR="$(mktemp -d)"
cleanup() {
    rm -rf "${STAGE_DIR}"
}
trap cleanup EXIT

APPDIR="${STAGE_DIR}/${APP_NAME}.AppDir"
mkdir -p \
    "${APPDIR}/usr/bin" \
    "${APPDIR}/usr/share/applications" \
    "${APPDIR}/usr/share/icons/hicolor/scalable/apps" \
    "${APPDIR}/usr/share/icons/hicolor/256x256/apps"

ICON_SVG="${ROOT_DIR}/assets/prism-picker.svg"
install -m 0755 "${BIN_PATH}" "${APPDIR}/usr/bin/${APP_NAME}"
install -m 0644 "${ROOT_DIR}/assets/${APP_NAME}.desktop" "${APPDIR}/${APP_NAME}.desktop"
install -m 0644 "${ROOT_DIR}/assets/${APP_NAME}.desktop" "${APPDIR}/usr/share/applications/${APP_NAME}.desktop"
install -m 0644 "${ICON_SVG}" "${APPDIR}/usr/share/icons/hicolor/scalable/apps/${APP_NAME}.svg"

PNG_OUT="${APPDIR}/usr/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w 256 -h 256 "${ICON_SVG}" -o "${PNG_OUT}"
elif python3 -c "import gi; gi.require_version('GdkPixbuf', '2.0'); from gi.repository import GdkPixbuf" >/dev/null 2>&1; then
    python3 - "${ICON_SVG}" "${PNG_OUT}" <<'PY'
import sys
import gi
gi.require_version("GdkPixbuf", "2.0")
from gi.repository import GdkPixbuf

pix = GdkPixbuf.Pixbuf.new_from_file_at_scale(sys.argv[1], 256, 256, True)
pix.savev(sys.argv[2], "png", [], [])
PY
elif command -v convert >/dev/null 2>&1; then
    convert -background none -resize 256x256 "${ICON_SVG}" "${PNG_OUT}"
else
    echo "error: no SVG-to-PNG converter found (install librsvg2-bin or python3-gi)" >&2
    exit 1
fi
install -m 0644 "${PNG_OUT}" "${APPDIR}/${APP_NAME}.png"
ln -sf "${APP_NAME}.png" "${APPDIR}/.DirIcon"

cat > "${APPDIR}/AppRun" <<'EOF'
#!/bin/sh
SELF="$(readlink -f "$0")"
HERE="${SELF%/*}"
export PATH="${HERE}/usr/bin:${PATH}"
export XDG_DATA_DIRS="${HERE}/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec "${HERE}/usr/bin/ez-color-picker" "$@"
EOF
chmod 0755 "${APPDIR}/AppRun"

ARCH=x86_64 "${APPIMAGETOOL}" --appimage-extract-and-run "${APPDIR}" "${OUT_APPIMAGE}"
chmod 0755 "${OUT_APPIMAGE}"
echo "Built ${OUT_APPIMAGE}"
