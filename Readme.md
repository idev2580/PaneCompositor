# PaneCompositor

A simple, lightweight, configurable and automatable compositor + shell project based on Qt Quick + wlroots.

## Current milestone

The repository contains a minimal wlroots 0.20 compositor and a Qt Quick desktop
shell, using C++20 and QML. It supports:

- automatic nested or direct backend selection;
- wlroots scene-graph rendering on multiple outputs;
- XDG toplevel creation, mapping, focus, move, and resize;
- pointer cursor images and client-provided cursor surfaces;
- keyboard input and clipboard selection;
- layer-shell surfaces ordered into background, bottom, top, and overlay scene
  layers;
- an always-visible Qt Quick TopBar and toggleable left/right side panels;
- application discovery and launching from desktop application metadata;
- automatic Shell startup and shutdown with the compositor;
- clean shutdown through `Alt+Escape`, `SIGINT`, or `SIGTERM`;
- focus cycling with `Alt+F1`.

The compositor lives under `compositor/` and is split into C++ classes by
object responsibility:

- `Server`: display, backend, renderer, protocols, and shared object ownership;
- `Output`: output mode setup and frame rendering;
- `View`: XDG toplevel lifetime and focus;
- `Cursor`: logical cursor, hit testing, move, and resize interactions;
- `Pointer`: individual pointer device lifetime;
- `Keyboard`: individual keyboard device, keymap, and shortcuts.
- `LayerSurface`: layer-shell surface placement, scene lifetime, and focus;
- `ShellProcess`: compositor-owned Shell process startup and reaping.

The Shell lives under `shell/` and uses Qt 6 Quick Controls with LayerShellQt.
Its QML components are split into `TopBar`, `ClockWidget`, `LauncherPanel`,
`ControlPanel`, and a shared `PanelWindow`. C++ configures each Wayland layer
surface before it is shown. `ApplicationModel` uses GIO (without GTK) for desktop
application discovery, filtering, and launching.

The TopBar reserves the upper screen edge; LauncherPanel and ControlPanel use
the overlay layer and open below it. Only one side panel is shown at a time.
Quick controls (Wi-Fi, Bluetooth, auto-rotate, brightness, volume) go through
the settings daemon; see `docs/design/ControlPanel.md`.

wlroots remains a C library. `Wlroots.hpp` is the explicit C ABI boundary, and
Wayland listeners are managed through a small C++ RAII wrapper. CMake also
generates build-local C++-compatible declarations for wlroots 0.20 headers
that contain C99-only syntax or C++ keyword collisions, plus the two layer-shell
protocol enums omitted by some distribution packages. System headers are not
modified.

The D-Bus control API remains a later milestone. Public compositor operations
such as view focus and close are kept outside event callbacks so a future D-Bus
adapter can invoke them without owning compositor state.

## Build requirements

On openSUSE Tumbleweed:

```sh
sudo zypper install gcc-c++ cmake pkgconf-pkg-config wlroots-devel \
    wayland-devel libxkbcommon-devel qt6-declarative-devel \
    qt6-waylandclient-devel layer-shell-qt6-devel glib2-devel \
    kf6-networkmanager-qt-devel kf6-bluez-qt-devel libpulse-devel \
    kf6-kirigami-devel libpolkit-qt6-1-devel qtkeychain-qt6-devel \
    libxcb-devel xcb-util-wm-devel libpixman-1-0-devel cairo-devel \
    pango-devel wayland-protocols-devel
```

X11 apps run through Xwayland (`docs/design/Xwayland.md`), which is a
runtime package:

```sh
sudo zypper install xwayland
```

`pane-polkit-agent` is the session's polkit authentication agent: it shows
the password dialog when an action needs authentication (for example
adding a Wi-Fi connection for all users). The compositor starts it after the
shell; see `docs/design/PolkitAgent.md`.

Quick controls use NetworkManager, BlueZ, systemd-logind (built-in panel
brightness), and a PulseAudio-compatible sound server at runtime. External
monitor brightness additionally needs `ddcutil-service` with the `i2c-dev`
module loaded and `/dev/i2c-*` access. Each one is optional: a missing
backend only disables its control.

PaneCompositor currently targets the `wlroots-0.20` pkg-config module.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

The root CMake project builds `compositor/` and `shell/` independently and produces
both `build/pane-compositor` and `build/pane-shell`. Each subdirectory owns only
its own target and dependencies.

If `build/` was configured with the old `-S compositor` command, migrate its
generated CMake cache once with:

```sh
cmake --fresh -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

Use `-DPANE_BUILD_COMPOSITOR=OFF` or `-DPANE_BUILD_SHELL=OFF` with the root
configuration to build only one component. Both directories also support
standalone builds. For example, to build only the Shell:

```sh
cmake -S shell -B build-shell -DCMAKE_BUILD_TYPE=Debug
cmake --build build-shell --parallel
```

The `pane-shell_qmllint` target checks QML sources. Run tests from the root build
directory with `ctest --test-dir build --output-on-failure` (or `build-shell` for
a standalone Shell build). They use the offscreen platform and software
rendering; actual layer-shell placement still needs a Wayland runtime check.

## Run

From an existing Wayland or X11 desktop, run the compositor as a nested window:

```sh
./build/pane-compositor
```

The Shell requires the Qt Wayland platform plugin and the LayerShellQt runtime
plugin (`layer-shell-qt6` on openSUSE); a Plasma session is not required.

The compositor logs the newly allocated `WAYLAND_DISPLAY` name and starts the
sibling `pane-shell` executable automatically. The Shell displays the TopBar;
its left button toggles the application launcher and its right button toggles
quick controls. Only one side panel is shown at a time.

To use another Shell executable, set `PANE_SHELL_EXECUTABLE` to its path before
starting the compositor. To start another client manually, use the logged
Wayland display value from another terminal:

```sh
WAYLAND_DISPLAY=wayland-1 foot
```

For a direct DRM session, run it from a TTY with a working logind session. The
wlroots backend is selected automatically.

For a renderer-only smoke test without a physical display:

```sh
WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 WLR_RENDERER=pixman \
    ./build/pane-compositor
```

## Responsibility split for each project

- Shell: Interaction UI
- Compositor: Executor
- Settings-application: Policy changing tool
- Settings-daemon: Policy provider
- (DELAYED)Extension manager: DBus API proxy for external app/extensions. Must check permissions via settings daemon

## Core feature of compositor

For shell and scripting, the compositor should contain below features and expose these features to DBus.

- Screen rotation
- Window control
    - Minimize / Restore
    - Maximize
    - Move
    - Size control
    - Window Snap
    - Focus
- Window space control
    - Minimize / Restore
- Workspace control
    - Swap to other workspace

### Window space?

Kind of generalized concept of "App pair" in iPadOS.

By grouping some windows as one app, minimize/restore them at once.

## License

PaneCompositor is licensed under the **MIT + NO CLAUDE License (MITNC-1.0)** (`SPDX-License-Identifier: LicenseRef-MITNC-1.0`). See [`LICENSE`](LICENSE) for the full text.

Third-party assets and Wayland protocol definitions keep their own licenses:
- `assets/icons/`: Apache-2.0 (`assets/icons/LICENSE`)
- `shell/protocols/wlr-foreign-toplevel-management-unstable-v1.xml` and `osk/protocols/virtual-keyboard-unstable-v1.xml`: permissive notices embedded in each XML file.
