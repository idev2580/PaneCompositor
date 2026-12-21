# PaneCompositor

A simple, lightweight, configurable, and automatable Wayland compositor and desktop shell built with **wlroots 0.20** and **Qt 6 Quick / Kirigami 6**.

## Overview

PaneCompositor separates desktop responsibilities into small, focused executables that communicate over Wayland protocols and D-Bus. It targets both desktop/laptop systems and touch-friendly 2-in-1 devices.

### Components

| Executable | Directory | Responsibility |
| --- | --- | --- |
| `pane-compositor` | `compositor/` | wlroots 0.20 Wayland compositor (executor: outputs, windows, input, shortcuts, session lock, Xwayland, D-Bus control API) |
| `pane-shell` | `shell/` | Qt Quick + LayerShellQt desktop shell (top/bottom bar, taskbar, wallpaper, application launcher, quick controls, notification center) |
| `pane-settings-daemon` | `settings-daemon/` | D-Bus policy provider (`org.pane.Settings`); persists settings and bridges hardware services |
| `pane-settings` | `settings-application/` | Kirigami 6 settings application (Display, Inputs, Sound, Brightness, Network, Bluetooth, Shell, Shortcuts, Lock Screen, Power) |
| `pane-lockscreen` | `lockscreen/` | `ext-session-lock-v1` lock screen supporting PAM password and dedicated PIN unlock across all monitors |
| `pane-polkit-agent` | `polkit-agent/` | Qt Quick PolicyKit authentication agent |
| `pane-portal` | `portal/` | Unified `xdg-desktop-portal` backend (`Settings`, `Screenshot`, `ScreenCast` via `libpipewire`, `RemoteDesktop` via `libeis` with `restore_token` and Qt Quick consent UI) |
| `pane-osk` | `osk/` | Standalone Wayland on-screen keyboard (`zwp_virtual_keyboard_v1`) compatible with Wayland input methods such as Fcitx 5 |

All compositor-managed helper processes (`pane-shell`, `pane-settings-daemon`, `pane-polkit-agent`, `pane-portal`, `pane-lockscreen`, `pane-osk`) are started and reaped automatically by `pane-compositor`.

## Features

- **Window management & Xwayland**
  - Multi-output wlroots 0.20 scene-graph rendering with automatic nested (Wayland/X11) or direct DRM backend selection.
  - XDG toplevel windows with move, resize, minimize/restore, maximize, left/right half snapping with split ratio adjustment, and touch snap gestures.
  - Rootless Xwayland support with compositor-drawn X11 title bars and HiDPI `Xft.dpi` synchronization.
  - Layer-shell surface ordering (`background`, `bottom`, `top`, `overlay`) and `wp_viewporter` support.
- **Desktop shell**
  - Configurable top or bottom bar (primary monitor or all monitors) with taskbar, clock, battery indicator, and notification badge.
  - Application launcher with favorites, categories, and GIO-based desktop entry discovery.
  - Quick control panel and `org.freedesktop.Notifications` notification center (Wi-Fi, Bluetooth, on-screen keyboard mode, auto-rotation, per-monitor brightness, audio volume/output switching, power menu).
  - Per-output desktop wallpaper (solid color or image with fit modes) and light/dark color scheme synchronized with `xdg-desktop-portal` (`org.freedesktop.appearance`).
- **Display, HiDPI & input**
  - Multi-monitor layout, resolution/refresh rate, rotation, EDID-based automatic HiDPI scaling, and per-output manual scale.
  - Automatic screen rotation via `iio-sensor-proxy` and touch-to-output mapping.
  - Wayland input method support (`zwp_text_input_v3`, `zwp_input_method_v2`, `zwp_virtual_keyboard_v1`) using `X-KDE-Wayland-VirtualKeyboard=true` desktop entries (such as Fcitx 5).
  - Built-in Wayland on-screen keyboard (`pane-osk`) with `disabled` / `auto` / `enabled` / `pinned` visibility modes.
  - Physical keyboard key remapping (for example `Right Alt` → `Hangul`), hardware volume/brightness media keys, and customizable keyboard shortcuts.
- **Security, power & portals**
  - `ext-session-lock-v1` lock screen with PAM password and yescrypt-hashed PIN support, lock-on-screen-off delay, and pre-suspend locking via `systemd-logind`.
  - Screen auto-off, lid switch handling, power button actions, and automatic suspend after screen-off timeout.
  - Full-screen and window screenshots, monitor/window PipeWire screen recording & sharing, `libeis` remote desktop input (`ConnectToEIS`), `wp_security_context_v1` sandbox isolation, `ext-data-control-v1` / `wlr-data-control-v1` clipboard control, and integrated `pane-portal` (`Settings`, `Screenshot`, `ScreenCast`, `RemoteDesktop`) with `TopBar` active-session controls.
- **D-Bus automation**
  - Compositor and settings daemon expose structured D-Bus interfaces (`org.pane.Compositor.*` and `org.pane.Settings.*`); see [`docs/Dbus.md`](docs/Dbus.md).

## Installation & Quick Start

For full OS-specific **User (runtime)** and **Development (build)** dependency lists on **Debian**, **Fedora**, **Arch Linux**, and **openSUSE Tumbleweed**, see **[`Install.md`](Install.md)**.

### Build

Limit builds to 4–8 parallel jobs (`-j4` to `-j8`) to avoid running out of memory. Use `-j4` on machines with limited RAM.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

Run the test suite (uses the Qt offscreen platform and software rendering):

```sh
ctest --test-dir build --output-on-failure
```

### Install (SDDM session, portals, PAM)

```sh
./scripts/install.sh
```

By default this installs prebuilt binaries to `/opt/pane-compositor` (pass `--usr-local` for `/usr/local`) and registers the Wayland session for SDDM, `xdg-desktop-portal`, D-Bus, and PAM. To uninstall, run `./scripts/uninstall.sh`. See [`Install.md`](Install.md) for distribution-specific details (including PAM setup on Fedora and Arch Linux).

### Run

- **Nested window** (from an existing Wayland or X11 session):

  ```sh
  ./build/pane-compositor
  ```

  The compositor logs its allocated `WAYLAND_DISPLAY` and automatically starts the sibling `pane-shell` and helper processes. To launch a client into the nested session:

  ```sh
  WAYLAND_DISPLAY=wayland-1 foot
  ```

  Set `PANE_SHELL_EXECUTABLE` to override the shell binary path.

- **Direct DRM session**: choose **Pane Compositor** in SDDM (after installing), or run `pane-session` / `pane-compositor` from a TTY with an active `systemd-logind` session.

- **Headless smoke test** (without a physical display):

  ```sh
  WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=pixman \
      ./build/pane-compositor
  ```

## Default Keyboard Shortcuts

All shortcuts can be customized in `pane-settings` under **Shortcuts**:

| Shortcut | Action |
| --- | --- |
| `Super` | Toggle application launcher |
| `Alt+F1` | Focus next window |
| `Ctrl+Super+Left` / `Ctrl+Super+Right` | Snap window to left / right half |
| `Ctrl+Super+Up` | Maximize window |
| `Super+L` | Lock screen |
| `Print` | Take full-screen screenshot |
| `XF86AudioRaiseVolume` / `LowerVolume` / `Mute` | Adjust / mute audio volume (5% steps) |
| `XF86MonBrightnessUp` / `Down` | Adjust built-in display brightness (5% steps) |
| `Alt+Escape` | Quit compositor |

## Documentation

- [`Install.md`](Install.md) — OS-specific dependencies (Debian, Fedora, Arch Linux, openSUSE Tumbleweed), build, install, and uninstall instructions.
- [`docs/Dbus.md`](docs/Dbus.md) — Compositor and settings daemon D-Bus API reference.
- [`docs/controls/QuickControlsDbus.md`](docs/controls/QuickControlsDbus.md) — Quick controls D-Bus API.
- [`docs/DisplaySettings.md`](docs/DisplaySettings.md) — Display configuration overview.

## Roadmap

Planned features beyond the current implementation:

- **Window space**: group multiple windows into a single logical unit (similar to iPadOS App Pairs) to minimize and restore them together.
- **Workspaces**: switching and organizing windows across multiple workspaces.
- **Extension manager**: D-Bus API proxy for external applications and extensions with permission checks via `pane-settings-daemon`.

## License

PaneCompositor is licensed under the **MIT + NO CLAUDE License (MITNC-1.0)** (`SPDX-License-Identifier: LicenseRef-MITNC-1.0`). See [`LICENSE`](LICENSE) for the full text.

Third-party assets and Wayland protocol definitions keep their own licenses:
- `assets/icons/`: Apache-2.0 (`assets/icons/LICENSE`)
- `shell/protocols/wlr-foreign-toplevel-management-unstable-v1.xml` and `osk/protocols/virtual-keyboard-unstable-v1.xml`: permissive notices embedded in each XML file.
