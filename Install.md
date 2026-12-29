# Installing and Building PaneCompositor

This guide covers runtime (**User**) and build (**Development**) dependencies for **Debian**, **Fedora**, **Arch Linux**, and **openSUSE Tumbleweed**, followed by building, testing, installing, and uninstalling PaneCompositor.

## Minimum Version Requirements

| Dependency | Minimum version | Notes |
| --- | --- | --- |
| CMake | 3.24 | With a C and C++20 compiler (GCC or Clang) and `pkg-config` / `pkgconf` |
| Python | 3.8 | The default top-level build (`BUILD_TESTING=ON`) requires a Python 3 interpreter for `pane-button-coverage`. |
| wlroots | 0.20 | `wlroots-0.20` pkg-config module, built with Xwayland support (`wlr/xwayland/xwayland.h`) |
| Qt 6 | 6.9 | `Core`, `Gui`, `GuiPrivate`, `DBus`, `Network`, `Quick`, `QuickControls2`, `WaylandClient`, `WaylandClientPrivate` (`Test`, `QuickTest` for unit tests) |
| KDE Frameworks 6 | Kirigami 6.16+ | Plus `LayerShellQt` 6, `NetworkManagerQt`, `BluezQt` |
| System & Graphics | — | `wayland-server`, `wayland-client`, `wayland-protocols`, `wayland-scanner`, `xkbcommon`, `libsystemd`, `libinput`, `libudev`, `libeis-1.0` (`libei`), `libpipewire-0.3` (`pipewire`), `glib-2.0` / `gio-2.0` / `gio-unix-2.0`, `xcb` (`xcb-ewmh`, `xcb-icccm`), `cairo`, `pangocairo`, `pixman-1`, `libpulse`, `libxcrypt`, `libpam`, `PolkitQt6-1`, `Qt6Keychain` |

## Supported Distributions

| Distribution | Supported release | Notes |
| --- | --- | --- |
| **Debian** | Testing (`forky`) or Unstable (`sid`) | Debian 13 (`trixie`) ships older `wlroots`, Qt 6, and KF6 versions and does not satisfy the requirements above. |
| **Fedora** | Fedora 44 or newer (including Rawhide) | Fedora 43 ships `wlroots 0.19`. |
| **Arch Linux** | Current rolling release | Uses the versioned `wlroots0.20` package. `ddcutil-service` is optional via AUR. |
| **openSUSE Tumbleweed** | Current rolling snapshot | Reference development platform. |

---

## Optional Runtime Feature Matrix

The packages listed under **Optional runtime packages** in each OS section enable individual desktop features. Every optional backend degrades gracefully if absent (its corresponding control or feature is simply disabled):

| Feature | Runtime package / service |
| --- | --- |
| X11 application support | `Xwayland` |
| Full-screen screenshots (`Print` / D-Bus) | `grim` |
| Desktop portals (ScreenCast, RemoteDesktop, Screenshot, Settings, FileChooser) | `xdg-desktop-portal`, `pipewire`, `wireplumber`, `xdg-desktop-portal-kde` (or `xdg-desktop-portal-gtk` fallback for FileChooser/AppChooser/Print) |
| Desktop accessibility tree (AT-SPI2) | `at-spi2-core` |
| Wi-Fi & Ethernet management | `NetworkManager` (plus KWallet + `pam_kwallet` for storing/auto-unlocking Wi-Fi secrets via `QtKeychain`) |
| Bluetooth management | `bluez` |
| Volume & audio output switching | PulseAudio-compatible sound server (`pipewire-pulse` / `pipewire-pulseaudio` or `pulseaudio`) |
| Battery status & percentage | `upower` |
| Tablet / 2-in-1 auto-rotation | `iio-sensor-proxy` |
| External monitor brightness (DDC/CI) | `ddcutil-service` (with the `i2c-dev` kernel module loaded and `/dev/i2c-*` access) |
| CJK / Wayland input methods | `fcitx5` (or another Wayland IME shipping a `.desktop` file with `X-KDE-Wayland-VirtualKeyboard=true`) |
| Display manager login (optional) | `sddm` (or launch directly from a TTY) |

---

## OS-Specific Dependencies

Each distribution below is split into:
- **User (Runtime)**: packages needed to run prebuilt PaneCompositor binaries.
- **Development (Build)**: packages needed to compile PaneCompositor from source and run tests (install the **User** packages as well if you plan to run the built binaries on the same machine).

---

### Debian (Testing `forky` / Unstable `sid`)

#### User (Runtime)

Required runtime libraries, Qt 6 / QML modules, and session tools:

```sh
sudo apt update
sudo apt install \
    libwlroots-0.20 \
    libwayland-server0 libwayland-client0 libxkbcommon0 \
    libsystemd0 libinput10 libudev1 libeis1 libpipewire-0.3-0 libglib2.0-0t64 \
    libxcb1 libxcb-ewmh2 libxcb-icccm4 libpixman-1-0 \
    libcairo2 libpangocairo-1.0-0 libpulse0 libcrypt1 libpam0g \
    qt6-wayland libqt6svg6 qt6-svg-plugins \
    qml6-module-qtcore qml6-module-qtquick qml6-module-qtquick-controls \
    qml6-module-qtquick-dialogs qml6-module-qtquick-layouts \
    liblayershellqtinterface6 qml6-module-org-kde-kirigami \
    libkf6networkmanagerqt6 libkf6bluezqt6 \
    libpolkit-qt6-1-1 libqt6keychain1 \
    dbus-bin dbus-user-session polkitd
```

Optional runtime packages (install the ones you need):

```sh
sudo apt install \
    xwayland grim \
    xdg-desktop-portal xdg-desktop-portal-kde pipewire wireplumber at-spi2-core \
    network-manager bluez pipewire-pulse upower iio-sensor-proxy \
    ddcutil-service kwallet6 libpam-kwallet5 fcitx5
```

#### Development (Build)

Build toolchain and development headers (includes private Qt 6 headers required by `pane-lockscreen` and test modules for `ctest`):

```sh
sudo apt update
sudo apt install \
    build-essential cmake ninja-build pkg-config python3 \
    libwlroots-0.20-dev \
    libwayland-dev libwayland-bin wayland-protocols \
    libxkbcommon-dev libsystemd-dev libinput-dev libudev-dev \
    libeis-dev libpipewire-0.3-dev \
    libglib2.0-dev libxcb1-dev libxcb-ewmh-dev libxcb-icccm4-dev \
    libpixman-1-dev libcairo2-dev libpango1.0-dev \
    libpulse-dev libcrypt-dev libpam0g-dev \
    qt6-base-dev qt6-base-private-dev qt6-declarative-dev \
    qt6-wayland-dev qt6-wayland-private-dev \
    liblayershellqtinterface-dev libkirigami-dev \
    libkf6networkmanagerqt-dev libkf6bluezqt-dev \
    libpolkit-qt6-1-dev qtkeychain-qt6-dev
```

---

### Fedora (44+)

#### User (Runtime)

Required runtime libraries, Qt 6 / QML modules, and session tools:

```sh
sudo dnf install \
    wlroots \
    libwayland-server libwayland-client libxkbcommon \
    systemd-libs libinput libeis pipewire-libs glib2 \
    libxcb xcb-util-wm pixman cairo pango \
    pulseaudio-libs libxcrypt pam \
    qt6-qtbase qt6-qtdeclarative qt6-qtwayland qt6-qtsvg \
    layer-shell-qt kf6-kirigami \
    kf6-networkmanager-qt kf6-bluez-qt \
    polkit-qt6-1 qtkeychain-qt6 \
    dbus-daemon dbus-tools polkit
```

Optional runtime packages (install the ones you need):

```sh
sudo dnf install \
    xorg-x11-server-Xwayland grim \
    xdg-desktop-portal xdg-desktop-portal-kde pipewire wireplumber at-spi2-core \
    NetworkManager bluez pipewire-pulseaudio upower iio-sensor-proxy \
    kf6-kwallet pam-kwallet fcitx5
```

> **Note:** `ddcutil-service` (external monitor DDC/CI brightness) is not in the default Fedora repository and must be installed from COPR or built from source if needed.

#### Development (Build)

Build toolchain and development headers:

```sh
sudo dnf install \
    gcc gcc-c++ cmake ninja-build pkgconf-pkg-config python3 \
    wlroots-devel \
    wayland-devel wayland-protocols-devel \
    libxkbcommon-devel systemd-devel libinput-devel \
    libei-devel pipewire-devel \
    glib2-devel libxcb-devel xcb-util-wm-devel \
    pixman-devel cairo-devel pango-devel \
    pulseaudio-libs-devel libxcrypt-devel pam-devel \
    qt6-qtbase-devel qt6-qtbase-private-devel \
    qt6-qtdeclarative-devel qt6-qtwayland-devel \
    layer-shell-qt-devel kf6-kirigami-devel \
    kf6-networkmanager-qt-devel kf6-bluez-qt-devel \
    polkit-qt6-1-devel qtkeychain-qt6-devel
```

---

### Arch Linux

Arch Linux does not split `-dev` / `-devel` packages: library headers are bundled in the runtime packages.

#### User (Runtime)

Required runtime packages:

```sh
sudo pacman -S --needed \
    wlroots0.20 \
    wayland libxkbcommon systemd-libs libinput libei pipewire glib2 \
    libxcb xcb-util-wm pixman cairo pango \
    libpulse libxcrypt pam \
    qt6-base qt6-declarative qt6-wayland qt6-svg \
    layer-shell-qt kirigami \
    networkmanager-qt bluez-qt \
    polkit-qt6 qtkeychain-qt6 \
    dbus polkit
```

Optional runtime packages (install the ones you need):

```sh
sudo pacman -S --needed \
    xorg-xwayland grim \
    xdg-desktop-portal xdg-desktop-portal-kde wireplumber at-spi2-core \
    networkmanager bluez pipewire-pulse upower iio-sensor-proxy \
    kwallet kwallet-pam fcitx5
```

For external monitor brightness over DDC/CI, install `ddcutil-service` from the AUR (for example with `yay -S ddcutil-service` or `paru -S ddcutil-service`).

#### Development (Build)

Install the **User (Runtime)** required packages above, plus the build toolchain and Wayland protocol XMLs:

```sh
sudo pacman -S --needed \
    base-devel cmake ninja pkgconf wayland-protocols python
```

---

### openSUSE Tumbleweed

#### User (Runtime)

Required runtime libraries, Qt 6 / QML modules, and session tools:

```sh
sudo zypper install \
    libwlroots-0_20 \
    libwayland-server0 libwayland-client0 libxkbcommon0 \
    libsystemd0 libinput10 libudev1 libeis1 libpipewire-0_3-0 libglib-2_0-0 libgio-2_0-0 \
    libxcb1 libxcb-ewmh2 libxcb-icccm4 libpixman-1-0 \
    libcairo2 libpango-1_0-0 libpulse0 libcrypt1 pam \
    qt6-wayland qt6-declarative-imports libQt6Svg6 \
    layer-shell-qt6 kf6-kirigami-imports \
    libKF6NetworkManagerQt6 libKF6BluezQt6 \
    libpolkit-qt6-1-1 libqt6keychain1 \
    dbus-1-daemon dbus-1-tools polkit
```

Optional runtime packages (install the ones you need):

```sh
sudo zypper install \
    xwayland grim \
    xdg-desktop-portal xdg-desktop-portal-kde6 pipewire wireplumber at-spi2-core \
    NetworkManager bluez pipewire-pulseaudio upower iio-sensor-proxy \
    ddcutil-service kwalletd6 pam_kwallet6 fcitx5
```

#### Development (Build)

Build toolchain and development headers (including `qt6-declarative-tools` for `qmllint`):

```sh
sudo zypper install \
    gcc gcc-c++ cmake ninja pkgconf-pkg-config python3 \
    wlroots-devel \
    wayland-devel wayland-protocols-devel \
    libxkbcommon-devel systemd-devel libinput-devel \
    libei-devel pipewire-devel \
    glib2-devel libxcb-devel xcb-util-wm-devel \
    libpixman-1-0-devel cairo-devel pango-devel \
    libpulse-devel libxcrypt-devel pam-devel \
    qt6-base-devel qt6-base-private-devel \
    qt6-declarative-devel qt6-declarative-tools \
    qt6-waylandclient-devel qt6-waylandclient-private-devel \
    layer-shell-qt6-devel kf6-kirigami-devel \
    kf6-networkmanager-qt-devel kf6-bluez-qt-devel \
    libpolkit-qt6-1-devel qtkeychain-qt6-devel
```

---

## Building from Source

For power profile selection, install and enable power-profiles-daemon or a compatible service. Only supported profiles appear in Settings and Quick Controls.

Configure and build all eight components (`pane-compositor`, `pane-shell`, `pane-settings-daemon`, `pane-settings`, `pane-lockscreen`, `pane-polkit-agent`, `pane-portal`, `pane-osk`):

Use at most four build jobs (`-j4`). On machines with limited RAM, use `-j1` or `-j2`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

Both Release and Debug builds enable tests by default. Top-level builds require
Python 3.8 or newer unless configured with `-DBUILD_TESTING=OFF`. When all six
Qt UIs are enabled, `pane-button-coverage` runs their tests from that build.
Partial UI builds register `pane-button-coverage-static` instead, which only
checks the source inventory. Install `Xwayland` and
`dbus-run-session` before configuring to include the headless
`pane-xwayland-titlebar-handlers` test.

For `pane-taskbar-focus` and [the Wayland hint test](shell/tests/wayland_hints/README.md),
enable both compositor and shell and install the `libei-1.0` development files
(client library, in addition to `libeis-1.0`), `dbus-run-session`, and `python3`
before configuring. On Linux, use Python 3.9+ with `dbus` (dbus-python), `gi`
(PyGObject), and `PIL` (Pillow). Put `grim` and, for `pane-wayland-hints`, `qml6`
on `PATH`. The hint test uses Linux pidfds and starts its own session buses.
CTest reports missing runtime dependencies (exit 77) as skipped, not passed.

**Run exhaustive hover tests for all buttons only on rare, explicit requests, not
as a routine check.** These tests are retained and can run as part of an
unfiltered `ctest` invocation, including the example below. See
[Button coverage](docs/design/ButtonCoverage.md) for details.

For a debug build with tests:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

To skip building unit tests (for release packaging):

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build -j4
```

To run QML static checks:

```sh
cmake --build build -j4 --target pane-shell_qmllint pane-settings_qmllint pane-osk_qmllint
```

`Pane.Input` types such as `ClickArea` are registered at runtime. `qmllint`
can report them as unresolved; run the UI tests to check the actual registration.

### Component Build Options

All components are enabled by default and can be toggled individually:

| CMake option | Default | Target |
| --- | --- | --- |
| `PANE_BUILD_COMPOSITOR` | `ON` | `pane-compositor` |
| `PANE_BUILD_SHELL` | `ON` | `pane-shell` |
| `PANE_BUILD_SETTINGS_DAEMON` | `ON` | `pane-settings-daemon` (requires `PANE_BUILD_LOCKSCREEN=ON`) |
| `PANE_BUILD_SETTINGS_APPLICATION` | `ON` | `pane-settings` |
| `PANE_BUILD_LOCKSCREEN` | `ON` | `pane-lockscreen` |
| `PANE_BUILD_POLKIT_AGENT` | `ON` | `pane-polkit-agent` |
| `PANE_BUILD_PORTAL` | `ON` | `pane-portal` |
| `PANE_BUILD_OSK` | `ON` | `pane-osk` |
| `PANE_INSTALL_SESSION` | `ON` | `pane-session`, `pane-session.target`, SDDM `.desktop`, `xdg-desktop-portal` and D-Bus service files |

---

## Installing and Registering with a Display Manager (SDDM)

### Option 1: Install script (recommended)

`scripts/install.sh` installs prebuilt binaries from `build/` without invoking CMake or a compiler, and registers the SDDM Wayland session, `xdg-desktop-portal` configuration, D-Bus activation service, and PAM service file:

```sh
./scripts/install.sh
```

Useful options:
- Default install prefix is `/opt/pane-compositor` (automatically falls back to `/usr/local` if `/opt` cannot be used).
- `--usr-local` or `--prefix <dir>`: install to `/usr/local` or a custom prefix.
- `--build-dir <dir>`: install binaries from a specific build directory (default: `./build`).
- `--pam-dir <dir>`: override PAM directory (default: `/etc/pam.d`).
- `--destdir <dir>`: stage into a packaging root directory.

### Option 2: CMake install

```sh
sudo cmake --install build --prefix /usr/local
```

When using `cmake --install`, you can customize `PANE_WAYLAND_SESSIONS_DIR`, `PANE_PORTAL_DATA_DIR`, `PANE_DBUS_SERVICES_DIR`, and `PANE_PAM_DIR` at configure time.

### PAM Configuration Note (Fedora and Arch Linux)

The bundled [`lockscreen/pam/pane-lockscreen`](lockscreen/pam/pane-lockscreen) file uses Debian / openSUSE PAM includes:

```text
#%PAM-1.0
auth     include  common-auth
account  include  common-account
```

On **Fedora** and **Arch Linux**, PAM uses `system-auth` instead of `common-auth` / `common-account`. After installing on Fedora or Arch, update `/etc/pam.d/pane-lockscreen` to:

```text
#%PAM-1.0
auth     include  system-auth
account  include  system-auth
```

---

## Graphical session

The SDDM launcher keeps the compositor in the login session. Once the Wayland socket is ready, the compositor exports the session environment and starts `pane-session.target` from `/usr/local/lib/systemd/user/`. This activates `graphical-session.target` for portal requests. The launcher stops the Pane target when the compositor exits, including after a crash. To check a live session, run `systemctl --user is-active pane-session.target graphical-session.target`. The portal itself starts on demand.

## Uninstalling

To remove PaneCompositor from `/opt/pane-compositor`, `/usr/local`, SDDM, `xdg-desktop-portal`, D-Bus, and PAM:

```sh
# Preview what will be removed
./scripts/uninstall.sh --dry-run

# Remove installed files
./scripts/uninstall.sh
```
