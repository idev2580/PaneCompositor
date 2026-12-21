# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)

project(PaneSettingsDaemon VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Network)
# Quick control backends (docs/design/ControlPanel.md D8/D9/D11).
find_package(KF6NetworkManagerQt REQUIRED)
find_package(KF6BluezQt REQUIRED)
find_package(Qt6Keychain CONFIG REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBPULSE REQUIRED IMPORTED_TARGET libpulse)
pkg_check_modules(LIBUDEV REQUIRED IMPORTED_TARGET libudev)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(pane-settings-daemon
    src/main.cpp
    src/Daemon.cpp
    src/ApplicationCatalog.cpp
    src/DefaultApplicationsService.cpp
    include/pane/daemon/DefaultApplicationsService.hpp
    src/DisplayService.cpp
    src/HiDpiScale.cpp
    src/CompositorClient.cpp
    src/CompositorConfigKeys.cpp
    src/SensorMonitor.cpp
    src/SettingsStore.cpp
    src/MonitorId.cpp
    src/RotationOffset.cpp
    src/TouchRestore.cpp
    src/InputClient.cpp
    src/CompositorShellClient.cpp
    src/InputService.cpp
    src/VirtualKeyboardCatalog.cpp
    src/ShellService.cpp
    src/PortalSettingsService.cpp
    src/LockService.cpp
    src/SessionClient.cpp
    src/OutputKind.cpp
    src/NetworkService.cpp
    src/NetworkOrder.cpp
    src/NetworkConnections.cpp
    src/ConnectionForm.cpp
    src/WifiScanner.cpp
    src/WifiSecretAgent.cpp
    src/WifiStoredSecrets.cpp
    src/BluetoothService.cpp
    src/PairingAgent.cpp
    src/BrightnessScale.cpp
    src/BacklightDevice.cpp
    src/BacklightMonitor.cpp
    src/DdcClient.cpp
    src/BrightnessService.cpp
    src/PulseAudioClient.cpp
    src/AudioService.cpp
    src/BatteryService.cpp
    src/ShortcutClient.cpp
    src/ShortcutService.cpp
    src/PowerClient.cpp
    src/PowerService.cpp
    include/pane/daemon/Daemon.hpp
    include/pane/daemon/DisplayService.hpp
    include/pane/daemon/HiDpiScale.hpp
    include/pane/daemon/CompositorClient.hpp
    include/pane/daemon/SensorMonitor.hpp
    include/pane/daemon/SettingsStore.hpp
    include/pane/daemon/MonitorId.hpp
    include/pane/daemon/RotationOffset.hpp
    include/pane/daemon/TouchRestore.hpp
    include/pane/daemon/InputClient.hpp
    include/pane/daemon/CompositorShellClient.hpp
    include/pane/daemon/InputService.hpp
    include/pane/daemon/VirtualKeyboardCatalog.hpp
    include/pane/daemon/ShellService.hpp
    include/pane/daemon/PortalSettingsService.hpp
    include/pane/daemon/PowerClient.hpp
    include/pane/daemon/PowerService.hpp
    include/pane/daemon/LockService.hpp
    include/pane/daemon/SessionClient.hpp
    include/pane/daemon/OutputKind.hpp
    include/pane/daemon/CompositorConfigKeys.hpp
    include/pane/daemon/NetworkService.hpp
    include/pane/daemon/NetworkOrder.hpp
    include/pane/daemon/NetworkConnections.hpp
    include/pane/daemon/ConnectionForm.hpp
    include/pane/daemon/WifiScanner.hpp
    include/pane/daemon/WifiSecretAgent.hpp
    include/pane/daemon/WifiStoredSecrets.hpp
    include/pane/daemon/BluetoothService.hpp
    include/pane/daemon/PairingAgent.hpp
    include/pane/daemon/BrightnessScale.hpp
    include/pane/daemon/BacklightDevice.hpp
    include/pane/daemon/BacklightMonitor.hpp
    include/pane/daemon/DdcClient.hpp
    include/pane/daemon/BrightnessService.hpp
    include/pane/daemon/PulseAudioClient.hpp
    include/pane/daemon/AudioService.hpp
    include/pane/daemon/BatteryService.hpp
    include/pane/daemon/ShortcutClient.hpp
    include/pane/daemon/ShortcutService.hpp
)

target_compile_features(pane-settings-daemon PRIVATE cxx_std_20)
set_target_properties(pane-settings-daemon PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
)
target_compile_options(pane-settings-daemon PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
)
target_include_directories(pane-settings-daemon PRIVATE include)
# PIN hash file and PAM password check, shared with pane-lockscreen.
if(NOT TARGET pane-lockscreen-auth)
    message(FATAL_ERROR "pane-settings-daemon needs the lockscreen/ directory (PANE_BUILD_LOCKSCREEN)")
endif()
target_link_libraries(pane-settings-daemon PRIVATE Qt6::Core Qt6::DBus Qt6::Network pane-lockscreen-auth
    KF6::NetworkManagerQt KF6::BluezQt Qt6Keychain::Qt6Keychain PkgConfig::LIBPULSE PkgConfig::LIBUDEV PkgConfig::GLIB)

install(TARGETS pane-settings-daemon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(pane-default-applications-test
        tests/DefaultApplicationsTest.cpp
        src/DefaultApplicationsService.cpp
        src/ApplicationCatalog.cpp
        include/pane/daemon/DefaultApplicationsService.hpp
    )
    target_include_directories(pane-default-applications-test PRIVATE include)
    target_link_libraries(pane-default-applications-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-default-applications COMMAND dbus-run-session -- $<TARGET_FILE:pane-default-applications-test>)

    qt_add_executable(pane-settings-store-test
        tests/SettingsStoreTest.cpp
        src/SettingsStore.cpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-settings-store-test PRIVATE include)
    target_link_libraries(pane-settings-store-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-settings-store COMMAND pane-settings-store-test)

    qt_add_executable(pane-sensor-mapping-test
        tests/SensorMappingTest.cpp
        src/SensorMonitor.cpp
        include/pane/daemon/SensorMonitor.hpp
    )
    target_include_directories(pane-sensor-mapping-test PRIVATE include)
    target_link_libraries(pane-sensor-mapping-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-sensor-mapping COMMAND pane-sensor-mapping-test)

    qt_add_executable(pane-monitor-id-test
        tests/MonitorIdTest.cpp
        src/MonitorId.cpp
        include/pane/daemon/MonitorId.hpp
    )
    target_include_directories(pane-monitor-id-test PRIVATE include)
    target_link_libraries(pane-monitor-id-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-monitor-id COMMAND pane-monitor-id-test)

    qt_add_executable(pane-rotation-offset-test
        tests/RotationOffsetTest.cpp
        src/RotationOffset.cpp
        include/pane/daemon/RotationOffset.hpp
    )
    target_include_directories(pane-rotation-offset-test PRIVATE include)
    target_link_libraries(pane-rotation-offset-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-rotation-offset COMMAND pane-rotation-offset-test)

    qt_add_executable(pane-touch-restore-test
        tests/TouchRestoreTest.cpp
        src/TouchRestore.cpp
        include/pane/daemon/TouchRestore.hpp
    )
    target_include_directories(pane-touch-restore-test PRIVATE include)
    target_link_libraries(pane-touch-restore-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-touch-restore COMMAND pane-touch-restore-test)

    qt_add_executable(pane-shell-service-test
        tests/ShellServiceTest.cpp
        src/ShellService.cpp
        src/SettingsStore.cpp
        include/pane/daemon/ShellService.hpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-shell-service-test PRIVATE include)
    target_link_libraries(pane-shell-service-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-shell-service COMMAND pane-shell-service-test)

    qt_add_executable(pane-power-service-test
        tests/PowerServiceTest.cpp
        src/PowerService.cpp
        src/PowerClient.cpp
        src/SettingsStore.cpp
        include/pane/daemon/PowerService.hpp
        include/pane/daemon/PowerClient.hpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-power-service-test PRIVATE include)
    target_link_libraries(pane-power-service-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-power-service COMMAND pane-power-service-test)

    qt_add_executable(pane-output-kind-test
        tests/OutputKindTest.cpp
        src/OutputKind.cpp
        include/pane/daemon/OutputKind.hpp
    )
    target_include_directories(pane-output-kind-test PRIVATE include)
    target_link_libraries(pane-output-kind-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-output-kind COMMAND pane-output-kind-test)

    qt_add_executable(pane-brightness-scale-test
        tests/BrightnessScaleTest.cpp
        src/BrightnessScale.cpp
        include/pane/daemon/BrightnessScale.hpp
    )
    target_include_directories(pane-brightness-scale-test PRIVATE include)
    target_link_libraries(pane-brightness-scale-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-brightness-scale COMMAND pane-brightness-scale-test)

    qt_add_executable(pane-compositor-config-keys-test
        tests/CompositorConfigKeysTest.cpp
        src/CompositorConfigKeys.cpp
        include/pane/daemon/CompositorConfigKeys.hpp
    )
    target_include_directories(pane-compositor-config-keys-test PRIVATE include)
    target_link_libraries(pane-compositor-config-keys-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-compositor-config-keys COMMAND pane-compositor-config-keys-test)

    qt_add_executable(pane-network-order-test
        tests/NetworkOrderTest.cpp
        src/NetworkOrder.cpp
        include/pane/daemon/NetworkOrder.hpp
    )
    target_include_directories(pane-network-order-test PRIVATE include)
    target_link_libraries(pane-network-order-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-network-order COMMAND pane-network-order-test)

    qt_add_executable(pane-wifi-stored-secrets-test
        tests/WifiStoredSecretsTest.cpp
        src/WifiStoredSecrets.cpp
        include/pane/daemon/WifiStoredSecrets.hpp
    )
    target_include_directories(pane-wifi-stored-secrets-test PRIVATE include)
    target_link_libraries(pane-wifi-stored-secrets-test PRIVATE Qt6::Test Qt6::Core
        KF6::NetworkManagerQt)
    add_test(NAME pane-wifi-stored-secrets COMMAND pane-wifi-stored-secrets-test)

    qt_add_executable(pane-connection-form-test
        tests/ConnectionFormTest.cpp
        src/ConnectionForm.cpp
        include/pane/daemon/ConnectionForm.hpp
    )
    target_include_directories(pane-connection-form-test PRIVATE include)
    target_link_libraries(pane-connection-form-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus Qt6::Network
        KF6::NetworkManagerQt)
    add_test(NAME pane-connection-form COMMAND pane-connection-form-test)

    qt_add_executable(pane-virtual-keyboard-catalog-test
        tests/VirtualKeyboardCatalogTest.cpp
        src/VirtualKeyboardCatalog.cpp
        include/pane/daemon/VirtualKeyboardCatalog.hpp
    )
    target_include_directories(pane-virtual-keyboard-catalog-test PRIVATE include)
    target_link_libraries(pane-virtual-keyboard-catalog-test PRIVATE Qt6::Test Qt6::Core PkgConfig::GLIB)
    add_test(NAME pane-virtual-keyboard-catalog COMMAND pane-virtual-keyboard-catalog-test)

    qt_add_executable(pane-hidpi-scale-test
        tests/HiDpiScaleTest.cpp
        src/HiDpiScale.cpp
        include/pane/daemon/HiDpiScale.hpp
    )
    target_include_directories(pane-hidpi-scale-test PRIVATE include)
    target_link_libraries(pane-hidpi-scale-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-hidpi-scale COMMAND pane-hidpi-scale-test)

    qt_add_executable(pane-portal-settings-service-test
        tests/PortalSettingsServiceTest.cpp
        src/PortalSettingsService.cpp
        src/ShellService.cpp
        src/SettingsStore.cpp
        include/pane/daemon/PortalSettingsService.hpp
        include/pane/daemon/ShellService.hpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-portal-settings-service-test PRIVATE include)
    target_link_libraries(pane-portal-settings-service-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-portal-settings-service COMMAND pane-portal-settings-service-test)
endif()
