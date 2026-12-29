<div align="center">
  <img src="assets/prism-picker.svg" width="112" height="112" alt="EZ Color Picker">
  <h1>ez-color-picker</h1>
  <p>A lightweight Linux desktop color picker inspired by <strong>Windows PowerToys Color Picker</strong>, written in the <strong>Blood</strong> programming language with a native GTK3 UI, Wayland XDG Desktop Portal integration, a non-blocking Floating Pick Bar, a top-bar tray indicator, and a zoomed pixel-grid Magnifier Loupe.</p>
</div>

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

### Debian / Ubuntu (`.deb`)

```sh
sudo apt install ./dist/ez-color-picker_0.1.0_amd64.deb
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
- For packaging: `dpkg-deb`, `desktop-file-validate`, `python3-gi` (or `librsvg2-bin` / `imagemagick`), and `curl` (downloads `appimagetool` into `~/.cache/ez-color-picker-build`)

### Commands

```sh
make check        # Type- and effect-check Blood code
make test         # Run Blood unit tests
make build        # Compile build/ez-color-picker
make screenshots  # Regenerate docs/screenshots/*.png at 2x scale
make deb          # Build dist/ez-color-picker_0.1.0_amd64.deb
make appimage     # Build dist/ez-color-picker-0.1.0-x86_64.AppImage
make package      # Build both .deb and .AppImage
make clean        # Remove build/ and dist/
```

## License

See [LICENSE](LICENSE).
