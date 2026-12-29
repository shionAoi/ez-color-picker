# ez-color-picker

A lightweight Linux desktop color picker inspired by **Windows PowerToys Color Picker**, written in the **Blood** programming language with a native GTK3 UI, Wayland XDG Desktop Portal integration, a non-blocking Floating Pick Bar, a GNOME/Ubuntu top-bar tray indicator, and an interactive zoomed pixel-grid Magnifier Loupe.

## Features

- **Switch freely between apps while picking**
  - **Floating Pick Bar** (default on launch): compact, draggable, always-on-top pill window that never grabs focus. Freely `Alt+Tab`, click the dock, switch workspaces, or open menus in any app, then click **Pick Now** or **Loupe**.
  - **Countdown delay (`0s` / `3s` / `5s` or `--delay N`)**: switch windows or hover over dynamic tooltips/menus before the picker activates. Countdown shows in both the Floating Pick Bar and the top-bar tray label.
  - **Multi-pick mode (`Multi`)**: stay on the Floating Pick Bar after each pick to sample colors across multiple apps in a row; every pick auto-copies HEX and saves to history.
  - **Top-Bar System Tray Indicator** (optional via `libayatana-appindicator3-1`, loaded with `dlopen`): stays accessible from any app, workspace, or fullscreen window with `Pick Color`, `Pick with Loupe`, `Pick in 3 Seconds...`, `Show Floating Pick Bar`, `Open Color Editor`, `Copy Last (#RRGGBB)`, and `Quit`.
- **Native desktop color picking**
  - **Wayland**: uses `org.freedesktop.portal.Screenshot.PickColor` natively (works across monitors and GNOME/KDE compositors).
  - **Magnifier Loupe (`--loupe`)**: fullscreen pixel-grid magnifier overlay with scroll-wheel zoom (7x7 to 21x21), arrow-key 1px nudging, contrasting center reticle, and live HEX/RGB HUD. Uses instant X11 root capture on X11 and Portal `Screenshot` fallback on Wayland.
- **PowerToys-style Color Editor (GTK3)**
  - 5-shade interactive swatch strip (2 lighter tints, active center color with automatic contrast, 2 darker shades).
  - One-click copy rows for **HEX**, **RGB**, **HSL**, **HSV**, **CMYK**, and **Float**, with clipboard toast feedback.
  - **Pin** toggle to keep the editor on top while switching apps, plus **Pick (Any App)** to jump back to the Floating Pick Bar.
  - Live fine-tuning via HEX input and R/G/B sliders.
  - Persistent recent colors palette (up to 16 deduplicated colors stored in `~/.config/ez-color-picker/history.txt`).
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
make check     # Type- and effect-check Blood code
make test      # Run Blood unit tests
make build     # Compile build/ez-color-picker
make deb       # Build dist/ez-color-picker_0.1.0_amd64.deb
make appimage  # Build dist/ez-color-picker-0.1.0-x86_64.AppImage
make package   # Build both .deb and .AppImage
make clean     # Remove build/ and dist/
```

## License

See [LICENSE](LICENSE).
