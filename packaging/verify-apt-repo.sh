#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APP_NAME="ez-color-picker"
DIST_NAME="${APT_SUITE:-stable}"
COMPONENT="${APT_COMPONENT:-main}"
ARCH="${APT_ARCH:-amd64}"
REPO_DIR="${APT_REPO_DIR:-${ROOT_DIR}/dist/apt-repo}"

URI="${APT_VERIFY_URL:-file://${REPO_DIR}}"

for f in \
    "${REPO_DIR}/${APP_NAME}.gpg" \
    "${REPO_DIR}/${APP_NAME}.asc" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release.gpg" \
    "${REPO_DIR}/dists/${DIST_NAME}/InRelease" \
    "${REPO_DIR}/dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}/Packages" \
    "${REPO_DIR}/dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}/Packages.gz" \
    "${REPO_DIR}/dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}/Packages.xz" \
    "${REPO_DIR}/dists/${DIST_NAME}/${COMPONENT}/binary-${ARCH}/Release"; do
    if [[ ! -s "${f}" ]]; then
        echo "error: missing or empty repository file: ${f}" >&2
        exit 1
    fi
done

echo "=== Verifying GPG signatures with gpgv ==="
gpgv --keyring "${REPO_DIR}/${APP_NAME}.gpg" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release.gpg" \
    "${REPO_DIR}/dists/${DIST_NAME}/Release"
gpgv --keyring "${REPO_DIR}/${APP_NAME}.gpg" \
    "${REPO_DIR}/dists/${DIST_NAME}/InRelease"

echo "=== Verifying no private keys leaked into repository ==="
if grep -rq "PRIVATE KEY BLOCK" "${REPO_DIR}"; then
    echo "error: private key material detected inside ${REPO_DIR}" >&2
    exit 1
fi

echo "=== Verifying sandboxed apt-get update & apt-cache lookup ==="
TMP_DIR="$(mktemp -d)"
cleanup() {
    rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

mkdir -p \
    "${TMP_DIR}/sources.list.d" \
    "${TMP_DIR}/lists/partial" \
    "${TMP_DIR}/cache/archives/partial" \
    "${TMP_DIR}/etc-apt-empty"
chmod 0755 "${TMP_DIR}"

cat > "${TMP_DIR}/sources.list.d/${APP_NAME}.sources" <<EOF
Types: deb
URIs: ${URI}
Suites: ${DIST_NAME}
Components: ${COMPONENT}
Architectures: ${ARCH}
Signed-By: ${REPO_DIR}/${APP_NAME}.gpg
EOF

APT_OPTS=(
    -o "Dir::Etc::sourcelist=/dev/null"
    -o "Dir::Etc::sourceparts=${TMP_DIR}/sources.list.d"
    -o "Dir::State::lists=${TMP_DIR}/lists"
    -o "Dir::State::status=/dev/null"
    -o "Dir::Cache=${TMP_DIR}/cache"
    -o "Dir::Etc::trusted=/dev/null"
    -o "Dir::Etc::trustedparts=${TMP_DIR}/etc-apt-empty"
    -o "Dir::Etc::preferences=/dev/null"
    -o "Dir::Etc::preferencesparts=${TMP_DIR}/etc-apt-empty"
    -o "APT::Architectures=${ARCH}"
    -o "APT::Get::List-Cleanup=0"
)

UPDATE_OUT="$(apt-get "${APT_OPTS[@]}" update 2>&1)" || {
    echo "${UPDATE_OUT}" >&2
    exit 1
}
echo "${UPDATE_OUT}"
if echo "${UPDATE_OUT}" | grep -qE 'NO_PUBKEY|BADSIG|EXPKEYSIG|^(Err:|W:|E:)'; then
    echo "error: apt-get update reported signature or repository warnings/errors" >&2
    exit 1
fi

echo "=== apt-cache policy ${APP_NAME} ==="
POLICY_OUT="$(apt-cache "${APT_OPTS[@]}" policy "${APP_NAME}")"
echo "${POLICY_OUT}"
if ! grep -Fq "${APT_VERIFY_URL:-file:${REPO_DIR}}" <<< "${POLICY_OUT}"; then
    echo "error: ${APP_NAME} not resolved from ${URI}" >&2
    exit 1
fi

echo "=== apt-cache show ${APP_NAME} ==="
apt-cache "${APT_OPTS[@]}" show "${APP_NAME}"
if [[ -n "${APT_VERIFY_URL:-}" ]]; then
    curl -fsS "${URI}/${APP_NAME}.gpg" -o "${TMP_DIR}/published.gpg"
    cmp "${REPO_DIR}/${APP_NAME}.gpg" "${TMP_DIR}/published.gpg"
    version=$(dpkg-parsechangelog -l "${ROOT_DIR}/debian/changelog" -S Version)
    (cd "${TMP_DIR}" && apt-get "${APT_OPTS[@]}" download "${APP_NAME}=${version}")
    deb="${APP_NAME}_${version}_${ARCH}.deb"
    cmp "${TMP_DIR}/${deb}" "${REPO_DIR}/pool/${COMPONENT}/e/${APP_NAME}/${deb}"
fi
echo "APT repository verification PASSED."
