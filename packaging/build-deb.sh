#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_NAME="ez-color-picker"
VERSION="0.1.0"
ARCH="amd64"
BIN_PATH="${ROOT_DIR}/build/${APP_NAME}"
DIST_DIR="${ROOT_DIR}/dist"
OUT_DEB="${DIST_DIR}/${APP_NAME}_${VERSION}_${ARCH}.deb"

if [[ ! -x "${BIN_PATH}" ]]; then
    echo "error: binary not found at ${BIN_PATH}; run 'make build' first" >&2
    exit 1
fi

STAGE_DIR="$(mktemp -d)"
cleanup() {
    rm -rf "${STAGE_DIR}"
}
trap cleanup EXIT

PKG_DIR="${STAGE_DIR}/${APP_NAME}_${VERSION}_${ARCH}"
mkdir -p \
    "${PKG_DIR}/DEBIAN" \
    "${PKG_DIR}/usr/bin" \
    "${PKG_DIR}/usr/share/applications" \
    "${PKG_DIR}/usr/share/icons/hicolor/scalable/apps" \
    "${PKG_DIR}/usr/share/icons/hicolor/256x256/apps" \
    "${PKG_DIR}/usr/share/doc/${APP_NAME}"

install -m 0755 "${BIN_PATH}" "${PKG_DIR}/usr/bin/${APP_NAME}"
install -m 0644 "${ROOT_DIR}/assets/${APP_NAME}.desktop" "${PKG_DIR}/usr/share/applications/${APP_NAME}.desktop"
install -m 0644 "${ROOT_DIR}/assets/${APP_NAME}.svg" "${PKG_DIR}/usr/share/icons/hicolor/scalable/apps/${APP_NAME}.svg"
install -m 0644 "${ROOT_DIR}/LICENSE" "${PKG_DIR}/usr/share/doc/${APP_NAME}/copyright"

PNG_OUT="${PKG_DIR}/usr/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
if command -v rsvg-convert >/dev/null 2>&1; then
    rsvg-convert -w 256 -h 256 "${ROOT_DIR}/assets/${APP_NAME}.svg" -o "${PNG_OUT}"
elif python3 -c "import gi; gi.require_version('GdkPixbuf', '2.0'); from gi.repository import GdkPixbuf" >/dev/null 2>&1; then
    python3 - "${ROOT_DIR}/assets/${APP_NAME}.svg" "${PNG_OUT}" <<'PY'
import sys
import gi
gi.require_version("GdkPixbuf", "2.0")
from gi.repository import GdkPixbuf

pix = GdkPixbuf.Pixbuf.new_from_file_at_scale(sys.argv[1], 256, 256, True)
pix.savev(sys.argv[2], "png", [], [])
PY
elif command -v convert >/dev/null 2>&1; then
    convert -background none -resize 256x256 "${ROOT_DIR}/assets/${APP_NAME}.svg" "${PNG_OUT}"
else
    echo "error: no SVG-to-PNG converter found (install librsvg2-bin or python3-gi)" >&2
    exit 1
fi

INSTALLED_SIZE="$(du -sk "${PKG_DIR}/usr" | awk '{print $1}')"

cat > "${PKG_DIR}/DEBIAN/control" <<EOF
Package: ${APP_NAME}
Version: ${VERSION}
Section: graphics
Priority: optional
Architecture: ${ARCH}
Installed-Size: ${INSTALLED_SIZE}
Depends: libgtk-3-0t64 | libgtk-3-0, libcairo2, libgdk-pixbuf-2.0-0, libglib2.0-0t64 | libglib2.0-0, libx11-6
Recommends: libayatana-appindicator3-1
Maintainer: ez-color-picker maintainers <noreply@example.com>
Description: Linux desktop color picker inspired by Windows PowerToys
 Pick colors from any Linux desktop (Wayland via XDG Desktop Portal or
 interactive zoomed Magnifier Loupe overlay) and inspect/copy HEX, RGB,
 HSL, HSV, CMYK, and Float values with live fine-tuning and color history.
 Built with the Blood programming language and GTK3.
EOF

mkdir -p "${DIST_DIR}"
dpkg-deb --build --root-owner-group "${PKG_DIR}" "${OUT_DEB}"
echo "Built ${OUT_DEB}"
