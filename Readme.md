# PaneCompositor

A simple, lightweight, configuratble and automatable compositor + shell project based on GTK + wlroots.

## Current milestone

The repository contains a minimal wlroots 0.20 compositor and a GTK 4 desktop
shell, both written in C++20. It supports:

- automatic nested or direct backend selection;
- wlroots scene-graph rendering on multiple outputs;
- XDG toplevel creation, mapping, focus, move, and resize;
- pointer cursor images and client-provided cursor surfaces;
- keyboard input and clipboard selection;
- layer-shell surfaces ordered into background, bottom, top, and overlay scene
  layers;
- an always-visible GTK TopBar and toggleable left/right side panels;
- application discovery and launching from desktop application metadata;
- automatic Shell startup and shutdown with the compositor;
- clean shutdown through `Alt+Escape`, `SIGINT`, or `SIGTERM`;
- focus cycling with `Alt+F1`;
- new windows cascade into the usable area below the TopBar.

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

The Shell lives under `shell/` and has its own CMake project. Its C++ objects are
split into `ShellApplication`, `TopBar`, `LauncherPanel`, and `ControlPanel`.
Widget trees are declared in Blueprint files and compiled into embedded GResource
UI files. The TopBar reserves the upper screen edge; LauncherPanel and
ControlPanel use the overlay layer and open below it. The quick-control widgets
are currently UI placeholders for later settings-daemon integration.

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
    wayland-devel libxkbcommon-devel gtkmm4-devel \
    gtk4-layer-shell-devel blueprint-compiler
```

PaneCompositor currently targets the `wlroots-0.20` pkg-config module.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

This produces both `build/pane-compositor` and `build/pane-shell`.
To build only one of them:

```sh
cmake -S . -B build -DPANE_BUILD_SHELL=OFF        # compositor only
cmake -S . -B build -DPANE_BUILD_COMPOSITOR=OFF   # shell only
```

Each project can also be configured standalone (`cmake -S compositor ...` or
`cmake -S shell ...`). The standalone `pane-shell-ui-lint` target checks all
Blueprint sources.

## Run

From an existing Wayland or X11 desktop, run the compositor as a nested window:

```sh
./build/pane-compositor
```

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
