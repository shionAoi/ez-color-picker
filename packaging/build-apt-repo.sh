#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_NAME="ez-color-picker"
DIST_NAME="${APT_SUITE:-stable}"
COMPONENT="${APT_COMPONENT:-main}"
ARCH="${APT_ARCH:-amd64}"
DIST_DIR="${ROOT_DIR}/dist"
REPO_DIR="${APT_REPO_DIR:-${DIST_DIR}/apt-repo}"
REPO_URL="${APT_REPO_URL:-https://apt.deztyn.com}"
GPG_KEY_ID="${GPG_KEY_ID:-}"
APT_GNUPGHOME="${APT_GNUPGHOME:-${HOME}/.local/share/ez-color-picker-gpg}"

shopt -s nullglob
DEBS=("${DIST_DIR}/${APP_NAME}_"*"_${ARCH}.deb")
shopt -u nullglob
# A release must not pick up stale builds from a developer's dist directory.
if [[ -n "${APT_DEB:-}" ]]; then
    DEBS=("$APT_DEB")
fi
if [[ ${#DEBS[@]} -eq 0 || ! -f "${DEBS[0]}" ]]; then
    echo "error: no .deb found matching ${DIST_DIR}/${APP_NAME}_*_${ARCH}.deb; run 'make deb' first" >&2
    exit 1
fi

for cmd in dpkg-scanpackages apt-ftparchive gpg gzip xz; do
    if ! command -v "${cmd}" >/dev/null 2>&1; then
        echo "error: required tool '${cmd}' not found" >&2
        exit 1
    fi
done

# Configure GPG environment (never store private keys inside the repo or dist/).
if [[ -n "${GPG_KEY_ID}" ]]; then
    GPG_CMD=(gpg)
    KEY_FP="${GPG_KEY_ID}"
else
    mkdir -p "${APT_GNUPGHOME}"
    chmod 0700 "${APT_GNUPGHOME}"
    GPG_CMD=(env "GNUPGHOME=${APT_GNUPGHOME}" gpg)

    KEY_FP="$("${GPG_CMD[@]}" --list-secret-keys --with-colons 2>/dev/null \
        | awk -F: '$1 == "fpr" { print $10; exit }' || true)"

    if [[ -z "${KEY_FP}" ]]; then
        echo "Generating local APT signing key in ${APT_GNUPGHOME} (outside repository)..."
        KEY_SPEC="$(mktemp)"
        trap 'rm -f "${KEY_SPEC}"' EXIT
        cat > "${KEY_SPEC}" <<'EOF'
%echo Generating RSA-4096 signing key for ez-color-picker APT repository
Key-Type: RSA
Key-Length: 4096
Subkey-Type: RSA
Subkey-Length: 4096
Name-Real: EZ Color Picker APT Repository
Name-Comment: Self-hosted APT signing key
Name-Email: javier.jail.cornejo@gmail.com
Expire-Date: 2y
%no-protection
%commit
%echo Done
EOF
        "${GPG_CMD[@]}" --batch --gen-key "${KEY_SPEC}"
        rm -f "${KEY_SPEC}"
        KEY_FP="$("${GPG_CMD[@]}" --list-secret-keys --with-colons \
            | awk -F: '$1 == "fpr" { print $10; exit }')"
    fi
fi

if [[ -z "${KEY_FP}" ]]; then
    echo "error: could not determine GPG signing key fingerprint" >&2
    exit 1
fi

BIN_META_DIR="${REPO_DIR}/dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}"
POOL_PKG_DIR="${REPO_DIR}/pool/${COMPONENT}/e/${APP_NAME}"

rm -rf "${REPO_DIR}"
mkdir -p "${BIN_META_DIR}" "${POOL_PKG_DIR}"

for deb in "${DEBS[@]}"; do
    install -m 0644 "${deb}" "${POOL_PKG_DIR}/$(basename "${deb}")"
done

# Generate Packages index and compressed variants via dpkg-scanpackages.
(
    cd "${REPO_DIR}"
    dpkg-scanpackages --multiversion --arch "${ARCH}" pool > "dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}/Packages"
)
gzip -9n -k -f "${BIN_META_DIR}/Packages"
xz -9 -k -f "${BIN_META_DIR}/Packages"

cat > "${BIN_META_DIR}/Release" <<EOF
Archive: ${DIST_NAME}
Origin: ${APP_NAME}
Label: EZ Color Picker
Component: ${COMPONENT}
Architecture: ${ARCH}
EOF

# Generate suite-level Release file with MD5/SHA1/SHA256/SHA512 checksums.
(
    cd "${REPO_DIR}/dists/${DIST_NAME}"
    rm -f Release Release.gpg InRelease Release.tmp
    apt-ftparchive \
        -o APT::FTPArchive::Release::Origin="${APP_NAME}" \
        -o APT::FTPArchive::Release::Label="EZ Color Picker" \
        -o APT::FTPArchive::Release::Suite="${DIST_NAME}" \
        -o APT::FTPArchive::Release::Codename="${DIST_NAME}" \
        -o APT::FTPArchive::Release::Architectures="${ARCH}" \
        -o APT::FTPArchive::Release::Components="${COMPONENT}" \
        -o APT::FTPArchive::Release::Description="Self-hosted APT repository for EZ Color Picker" \
        release . > Release.tmp
    mv Release.tmp Release
)

# Sign Release -> Release.gpg (detached) and InRelease (clearsigned).
"${GPG_CMD[@]}" --batch --yes --digest-algo SHA512 -u "${KEY_FP}" \
    --armor --detach-sign \
    -o "${REPO_DIR}/dists/${DIST_NAME}/Release.gpg" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release"

"${GPG_CMD[@]}" --batch --yes --digest-algo SHA512 -u "${KEY_FP}" \
    --clearsign \
    -o "${REPO_DIR}/dists/${DIST_NAME}/InRelease" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release"

# Export PUBLIC keys only (binary keyring for Signed-By and ASCII-armored copy).
"${GPG_CMD[@]}" --batch --yes --export "${KEY_FP}" > "${REPO_DIR}/${APP_NAME}.gpg"
"${GPG_CMD[@]}" --batch --yes --armor --export "${KEY_FP}" > "${REPO_DIR}/${APP_NAME}.asc"

# Cloudflare Pages otherwise returns the home page for missing APT paths.
printf '%s\n' '<!doctype html><title>404</title>File not found.' > "${REPO_DIR}/404.html"
cat > "${REPO_DIR}/_headers" <<'HEADERS'
/dists/*
  Cache-Control: no-cache, no-transform
HEADERS

# Minimal landing page for static HTTPS hosting.
cat > "${REPO_DIR}/index.html" <<EOF
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <title>EZ Color Picker APT Repository</title>
  <style>
    body { font-family: system-ui, sans-serif; max-width: 760px; margin: 3rem auto; padding: 0 1.25rem; background: #141722; color: #eceff4; }
    pre { background: #1e2230; border: 1px solid #34384a; border-radius: 8px; padding: 1rem; overflow-x: auto; }
    code { font-family: ui-monospace, monospace; }
    a { color: #60a5fa; }
  </style>
</head>
<body>
  <h1>EZ Color Picker — APT Repository</h1>
  <p>Suite: <code>${DIST_NAME}</code> &middot; Component: <code>${COMPONENT}</code> &middot; Arch: <code>${ARCH}</code> &middot; Key Fingerprint: <code>${KEY_FP}</code></p>
  <h2>Install (amd64)</h2>
  <pre><code>(
set -e
key=\$(mktemp)
trap 'rm -f "\$key"' EXIT
curl -fsS ${REPO_URL}/${APP_NAME}.gpg -o "\$key"
sudo install -d -m 0755 /etc/apt/keyrings
sudo install -m 0644 "\$key" /etc/apt/keyrings/${APP_NAME}.gpg
sudo tee /etc/apt/sources.list.d/${APP_NAME}.sources &gt;/dev/null &lt;&lt;'SOURCES'
Types: deb
URIs: ${REPO_URL}
Suites: ${DIST_NAME}
Components: ${COMPONENT}
Architectures: ${ARCH}
Signed-By: /etc/apt/keyrings/${APP_NAME}.gpg
SOURCES
sudo apt update
sudo apt install ${APP_NAME}
)</code></pre>
  <p>Public keys: <a href="${APP_NAME}.gpg">${APP_NAME}.gpg</a> &middot; <a href="${APP_NAME}.asc">${APP_NAME}.asc</a></p>
</body>
</html>
EOF

echo "Built signed APT repository at ${REPO_DIR}"
echo "Signing key fingerprint: ${KEY_FP}"
