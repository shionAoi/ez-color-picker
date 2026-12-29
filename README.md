<div align="center">
  <img src="assets/prism-picker.svg" width="112" height="112" alt="EZ Color Picker">
  <h1>ez-color-picker</h1>
  <p>A lightweight Linux desktop color picker inspired by <strong>Windows PowerToys Color Picker</strong>, written in the <strong>Blood</strong> programming language with a native GTK3 UI, Wayland XDG Desktop Portal integration, a non-blocking Floating Pick Bar, a top-bar tray indicator, and a zoomed pixel-grid Magnifier Loupe.</p>
</div>

[Install with APT](#install-with-apt) · [Other packages](#install--run-packages) · [Build from source](#build-from-source)

## How It Works

### 1. Switch freely across apps with the Floating Pick Bar
Launch `ez-color-picker` to open the compact, draggable Floating Pick Bar (plus the optional GNOME/Ubuntu top-bar tray icon). It never grabs focus, so you can `Alt+Tab`, click the dock, switch workspaces, or open menus in any window before clicking **Pick Now** or **Loupe**. Toggle **Delay** (`0s` / `3s` / `5s`) to capture hover states, or **Multi** to pick colors across multiple apps in a row.

<p align="center">
  <img src="docs/screenshots/floating-pick-bar.png" width="460" alt="EZ Color Picker Floating Pick Bar">
</p>

### 2. Inspect exact pixels with the Magnifier Loupe
Use **Loupe** (`--loupe` or `Ctrl+L`) for a fullscreen pixel-grid overlay. Scroll to zoom between `7×7` and `21×21`, nudge 1px with the arrow keys, and read live **HEX** and **RGB** values formatted by Blood before clicking to pick.

<p align="center">
  <img src="docs/screenshots/magnifier-loupe.png" width="680" alt="EZ Color Picker Magnifier Loupe">
</p>

### 3. Copy any format, explore shades, and fine-tune in the Color Editor
After picking, the Color Editor displays a 5-shade strip (2 lighter tints, active center swatch with automatic contrast, 2 darker shades), one-click copy rows for **HEX**, **RGB**, **HSL**, **HSV**, **CMYK**, and **Float**, live HEX input and R/G/B sliders, a **Pin** always-on-top toggle, and a persistent recent-colors strip (`~/.config/ez-color-picker/history.txt`).

<p align="center">
  <img src="docs/screenshots/color-editor.png" width="380" alt="EZ Color Picker Color Editor">
</p>

## Features

- **Cross-app picking**: non-blocking Floating Pick Bar, optional `libayatana-appindicator3-1` top-bar tray menu (`Pick Color`, `Pick with Loupe`, `Pick in 3 Seconds...`, `Show Floating Pick Bar`, `Open Color Editor`, `Copy Last (#RRGGBB)`, `Quit`), countdown delay (`0s`–`30s`), and continuous **Multi** mode.
- **Native Wayland & X11 capture**: uses `org.freedesktop.portal.Screenshot.PickColor` natively on Wayland and instant X11 root capture (with Wayland Portal `Screenshot` fallback) for the Magnifier Loupe.
- **Core logic in Blood**: color conversions, hex parsing, WCAG luminance contrast, shade generation, CLI parsing, history persistence (tested with `std.sys.MemFs`), and FFI bridge callbacks are written and unit-tested in Blood.

## CLI Usage

```sh
ez-color-picker              # Open Floating Pick Bar + Top-Bar Tray to switch apps freely
ez-color-picker --editor     # Open Color Editor directly (with Top-Bar Tray)
ez-color-picker --pick-now   # Pick immediately (ideal for a desktop shortcut), then edit
ez-color-picker --loupe      # Pick with zoomed pixel Magnifier Loupe, then edit
ez-color-picker --delay N    # Wait N seconds (0-30) before picking
ez-color-picker --print      # Pick one color, print #RRGGBB to stdout, and exit
ez-color-picker --version    # Print version and exit
ez-color-picker --help       # Show help and exit
```

> **Tip (GNOME custom shortcut):** Bind `Super+Shift+C` in *Settings -> Keyboard -> Custom Shortcuts* to `ez-color-picker --pick-now` to trigger the eyedropper immediately over whichever app you are currently using.

### Keyboard Shortcuts (Color Editor)

| Shortcut | Action |
|---|---|
| `Ctrl+P` / `Space` | Open Floating Pick Bar (switch to any app, then pick) |
| `Ctrl+L` | Open Magnifier Loupe |
| `Ctrl+C` | Copy HEX (when not typing in the HEX field) |
| `Esc` | Unfocus HEX field or quit |

## Install & Run Packages

### Install with APT

For **amd64** Ubuntu and Debian desktops, add the signed repository once. You need `curl` and CA certificates. If the custom domain returns HTTP 403, the commands below try the same signed repository on Cloudflare Pages. If only APT gets a 403, set `repo=https://ez-color-picker-apt.pages.dev` in the block and run it again. Both addresses use the same signing key.

```sh
(
set -e
repo=https://apt.deztyn.com
key=$(mktemp)
trap 'rm -f "$key"' EXIT
if ! curl -fsS "$repo/ez-color-picker.gpg" -o "$key" ||
   ! curl -fsS "$repo/dists/stable/InRelease" -o /dev/null; then
    repo=https://ez-color-picker-apt.pages.dev
    curl -fsS "$repo/ez-color-picker.gpg" -o "$key"
fi
echo "Using $repo"
sudo install -d -m 0755 /etc/apt/keyrings
sudo install -m 0644 "$key" /etc/apt/keyrings/ez-color-picker.gpg
sudo tee /etc/apt/sources.list.d/ez-color-picker.sources >/dev/null <<EOF
Types: deb
URIs: $repo
Suites: stable
Components: main
Architectures: amd64
Signed-By: /etc/apt/keyrings/ez-color-picker.gpg BC20396B7163E83396A8B63CBEECE8CE370FB6A4
EOF
sudo apt update
sudo apt install ez-color-picker
)
```

Launch with `ez-color-picker`. Future updates arrive through the usual `sudo apt update && sudo apt upgrade`. To upgrade just this package, run `sudo apt update && sudo apt install --only-upgrade ez-color-picker`.

To uninstall and remove the APT source, run:

```sh
sudo apt remove ez-color-picker
sudo rm -f /etc/apt/sources.list.d/ez-color-picker.sources /etc/apt/keyrings/ez-color-picker.gpg
```

### Direct Debian / Ubuntu Package (`.deb`)

```sh
sudo apt install ./dist/ez-color-picker_0.1.0-1_amd64.deb
ez-color-picker
```

### Portable AppImage

```sh
chmod +x ./dist/ez-color-picker-0.1.0-x86_64.AppImage
./dist/ez-color-picker-0.1.0-x86_64.AppImage
```

> On Ubuntu 24.04+, if `libfuse2t64` is not installed, run the AppImage with `--appimage-extract-and-run` (or install `libfuse2t64`).

## Build from Source

### Prerequisites

- [Blood](https://blood-lang.org) 0.0.26+ (`~/.blood/bin/blood`)
- Clang 16+
- GTK3, GLib, Cairo, GdkPixbuf, GIO, and X11 development packages (`libgtk-3-dev libx11-dev libdbus-1-dev`)
- Optional runtime for GNOME/Ubuntu top-bar tray icon: `libayatana-appindicator3-1` (already installed on Ubuntu Desktop)
- For packaging: `dpkg-dev`, `apt-utils`, `gnupg`, `xz-utils`, `desktop-file-validate`, `python3-gi` (or `librsvg2-bin` / `imagemagick`), and `curl` (downloads `appimagetool` into `~/.cache/ez-color-picker-build`)

### Commands

```sh
make check           # Type- and effect-check Blood code
make test            # Run Blood unit tests
make build           # Compile build/ez-color-picker
make screenshots     # Regenerate docs/screenshots/*.png at 2x scale
make deb             # Build dist/ez-color-picker_0.1.0-1_amd64.deb
make appimage        # Build dist/ez-color-picker-0.1.0-x86_64.AppImage
make apt-repo        # Build signed self-hosted APT repo in dist/apt-repo/
make verify-apt-repo # Verify GPG signatures and sandboxed apt-get update
make package         # Build .deb, .AppImage, and signed APT repository
make clean           # Remove build/ and dist/
```

### Publish the APT repository (maintainers only)

Use a Linux amd64 build machine with the prerequisites above, `gpgv`, Node.js 24 and npm. Build on the oldest distribution you support and test on each target. The binary links to system libraries.

1. Run `make setup-apt` once on the release machine. This runs checks and tests, builds the current Debian version, signs and verifies the repository, opens Cloudflare login, creates the `ez-color-picker-apt` Pages project and uploads only `dist/apt-repo/`. Select the account that owns `deztyn.com`.
2. In **Workers & Pages → ez-color-picker-apt → Custom domains → Set up a custom domain**, add `apt.deztyn.com`. Confirm the DNS record for `apt` and wait for HTTPS to become active. Leave the apex domain unchanged. Use [Direct Upload](https://developers.cloudflare.com/pages/get-started/direct-upload/) because [Pages Git integration](https://developers.cloudflare.com/pages/configuration/git-integration/github-integration/) requires SHA-1 repositories.
3. Run `make verify-live-apt` from the same checkout. It checks the hosted public key, reads the signed index in an isolated APT environment and compares the downloaded package with the local build.
4. For each update, increase the version in `debian/changelog`, then run `make publish-apt && make verify-live-apt`. Publishing checks that the local key verifies the previous live release. Only the current version is published.

If `make verify-live-apt` reports a 403 on `InRelease`, compare the same deployment directly from the release checkout:

```sh
APT_VERIFY_URL=https://ez-color-picker-apt.pages.dev bash packaging/verify-apt-repo.sh
```

If this passes, check [Cloudflare Security Events](https://developers.cloudflare.com/waf/analytics/security-events/) for `apt.deztyn.com`. APT cannot complete browser challenges. Keep signature checks enabled and retest the custom domain with `make verify-live-apt` after adjusting the matching rule.

Back up `~/.local/share/ez-color-picker-gpg` securely. The default local signing key expires after two years. Renew it before expiry and keep the same fingerprint. To use an existing signing identity, export `GPG_KEY_ID` with its full fingerprint before the first release and keep using it. Never commit the private key or upload it to Pages.

For an offline build, run `make verify-apt-repo`. If the Pages project exists but the first upload failed, upload the verified `dist/apt-repo/` folder as a production deployment in the Pages dashboard. No GitHub or Cloudflare secrets are needed in the repository.

## License

See [LICENSE](LICENSE).
