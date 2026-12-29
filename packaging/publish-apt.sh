#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

project="${PAGES_PROJECT:-ez-color-picker-apt}"
wrangler=(npx --yes wrangler@4.177.0)
repo=dist/apt-repo
url=https://apt.deztyn.com

# Never upload a different directory than the one we built and verified.
export APT_REPO_DIR="$PWD/$repo" APT_REPO_URL="$url"
unset APT_VERIFY_URL
export APT_SUITE=stable APT_COMPONENT=main APT_ARCH=amd64
version=$(dpkg-parsechangelog -S Version)
export APT_DEB="$PWD/dist/ez-color-picker_${version}_amd64.deb"
bash packaging/build-apt-repo.sh
bash packaging/verify-apt-repo.sh

if [[ -n $(find "$repo" -type f -size +26214400c -print -quit) ]]; then
    echo "An asset exceeds the Cloudflare Pages limit of 25 MiB." >&2
    exit 1
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
case "${1:-}" in
    setup-apt)
        "${wrangler[@]}" login
        "${wrangler[@]}" pages project create "$project" --production-branch=main
        ;;
    publish-apt)
        # An absent local key would otherwise silently generate a new identity.
        curl -fsS "$url/dists/stable/InRelease" -o InRelease
        gpgv --keyring "$APT_REPO_DIR/ez-color-picker.gpg" InRelease
        ;;
    *) exit 2 ;;
esac

# Do not pass a local SHA-256 Git commit ID to Pages.
"${wrangler[@]}" pages deploy "$APT_REPO_DIR" --project-name="$project" --branch=main
