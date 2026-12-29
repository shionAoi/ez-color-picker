#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_NAME="ez-color-picker"
ARCH="amd64"
BIN_PATH="${ROOT_DIR}/build/${APP_NAME}"
DIST_DIR="${ROOT_DIR}/dist"
DEBIAN_DIR="${ROOT_DIR}/debian"
ICON_SVG="${ROOT_DIR}/assets/prism-picker.svg"

if [[ ! -x "${BIN_PATH}" ]]; then
    echo "error: binary not found at ${BIN_PATH}; run 'make build' first" >&2
    exit 1
fi

VERSION="$(dpkg-parsechangelog -l "${DEBIAN_DIR}/changelog" -S Version)"
OUT_DEB="${DIST_DIR}/${APP_NAME}_${VERSION}_${ARCH}.deb"

STAGE_DIR="$(mktemp -d)"
cleanup() {
    rm -rf "${STAGE_DIR}"
}
trap cleanup EXIT

PKG_DIR="${STAGE_DIR}/${APP_NAME}_${VERSION}_${ARCH}"
install -d -m 0755 \
    "${PKG_DIR}/DEBIAN" \
    "${PKG_DIR}/usr/bin" \
    "${PKG_DIR}/usr/share/applications" \
    "${PKG_DIR}/usr/share/icons/hicolor/scalable/apps" \
    "${PKG_DIR}/usr/share/icons/hicolor/256x256/apps" \
    "${PKG_DIR}/usr/share/man/man1" \
    "${PKG_DIR}/usr/share/doc/${APP_NAME}"

install -m 0755 "${BIN_PATH}" "${PKG_DIR}/usr/bin/${APP_NAME}"
install -m 0644 "${ROOT_DIR}/assets/${APP_NAME}.desktop" "${PKG_DIR}/usr/share/applications/${APP_NAME}.desktop"
install -m 0644 "${ICON_SVG}" "${PKG_DIR}/usr/share/icons/hicolor/scalable/apps/${APP_NAME}.svg"
install -m 0644 "${DEBIAN_DIR}/copyright" "${PKG_DIR}/usr/share/doc/${APP_NAME}/copyright"
gzip -9n -c "${DEBIAN_DIR}/changelog" > "${PKG_DIR}/usr/share/doc/${APP_NAME}/changelog.Debian.gz"
chmod 0644 "${PKG_DIR}/usr/share/doc/${APP_NAME}/changelog.Debian.gz"
gzip -9n -c "${DEBIAN_DIR}/${APP_NAME}.1" > "${PKG_DIR}/usr/share/man/man1/${APP_NAME}.1.gz"
chmod 0644 "${PKG_DIR}/usr/share/man/man1/${APP_NAME}.1.gz"

PNG_OUT="${PKG_DIR}/usr/share/icons/hicolor/256x256/apps/${APP_NAME}.png"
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
chmod 0644 "${PNG_OUT}"

# Enforce Debian Policy permissions across all staged directories and files.
find "${PKG_DIR}/usr" -type d -exec chmod 0755 {} +

install -m 0755 "${DEBIAN_DIR}/postinst" "${PKG_DIR}/DEBIAN/postinst"
install -m 0755 "${DEBIAN_DIR}/postrm" "${PKG_DIR}/DEBIAN/postrm"

(cd "${PKG_DIR}" && find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums)
chmod 0644 "${PKG_DIR}/DEBIAN/md5sums"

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
Maintainer: Javier Cornejo <javier.jail.cornejo@gmail.com>
Homepage: https://github.com/shionAoi/ez-color-picker
Description: Linux desktop color picker inspired by Windows PowerToys
 Pick colors from any Linux desktop (Wayland via XDG Desktop Portal or
 interactive zoomed Magnifier Loupe overlay) and switch freely between apps
 using the non-blocking Floating Pick Bar and optional top-bar tray icon.
 Inspect and copy HEX, RGB, HSL, HSV, CMYK, and Float values with live
 fine-tuning, a 5-shade palette strip, and persistent color history.
 Built with the Blood programming language and GTK3.
EOF
chmod 0644 "${PKG_DIR}/DEBIAN/control"

mkdir -p "${DIST_DIR}"
rm -f "${DIST_DIR}/${APP_NAME}_0.1.0_${ARCH}.deb"
dpkg-deb --build --root-owner-group "${PKG_DIR}" "${OUT_DEB}"
echo "Built ${OUT_DEB}"
