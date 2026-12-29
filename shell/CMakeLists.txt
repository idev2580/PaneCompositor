# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)
project(PaneShell VERSION 0.1.0 LANGUAGES C CXX)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 WaylandClient DBus)
find_package(LayerShellQt 6 REQUIRED)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0 gio-unix-2.0)
qt_standard_project_setup(REQUIRES 6.8)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(NOT TARGET pane-input)
    add_subdirectory(../common pane-input)
endif()
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
set(FOREIGN_PROTOCOL "${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-foreign-toplevel-management-unstable-v1.xml")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-client.h"
    COMMAND ${WAYLAND_SCANNER} client-header ${FOREIGN_PROTOCOL} "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-client.h"
    DEPENDS ${FOREIGN_PROTOCOL} VERBATIM)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-code.c"
    COMMAND ${WAYLAND_SCANNER} private-code ${FOREIGN_PROTOCOL} "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-code.c"
    DEPENDS ${FOREIGN_PROTOCOL} VERBATIM)
set(TRAY_SOURCES src/TrayWatcher.cpp src/TrayItem.cpp
    include/pane/shell/TrayWatcher.hpp include/pane/shell/TrayItem.hpp)
qt_add_executable(pane-shell
    ${TRAY_SOURCES}
    ../common/PowerProfiles.cpp ../common/PowerProfiles.hpp
    src/main.cpp src/ShellApplication.cpp src/ApplicationModel.cpp src/ApplicationSection.cpp src/LayerSurface.cpp
    src/WindowModel.cpp src/WindowConnection.cpp src/SessionController.cpp
    src/ShellSettings.cpp src/BarScreens.cpp src/DesktopScreens.cpp src/CompositorWindows.cpp
    src/CompositorEvents.cpp
    src/SettingsClient.cpp src/KeyedListModel.cpp src/NetworkControl.cpp src/BluetoothControl.cpp
    src/LockControl.cpp include/pane/shell/LockControl.hpp
    src/RotationControl.cpp src/BrightnessControl.cpp src/AudioControl.cpp src/BatteryControl.cpp
    src/NotificationServer.cpp src/OskControl.cpp src/PortalStatusControl.cpp src/SettingsLauncher.cpp
    include/pane/shell/WindowModel.hpp include/pane/shell/SessionController.hpp
    "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-client.h"
    "${CMAKE_CURRENT_BINARY_DIR}/foreign-toplevel-code.c"
    include/pane/shell/ApplicationModel.hpp
    include/pane/shell/ShellSettings.hpp include/pane/shell/BarScreens.hpp
    include/pane/shell/DesktopScreens.hpp
    include/pane/shell/CompositorWindows.hpp include/pane/shell/CompositorEvents.hpp
    include/pane/shell/SettingsClient.hpp include/pane/shell/KeyedListModel.hpp
    include/pane/shell/NetworkControl.hpp
    include/pane/shell/BluetoothControl.hpp include/pane/shell/RotationControl.hpp
    include/pane/shell/BrightnessControl.hpp include/pane/shell/AudioControl.hpp
    include/pane/shell/BatteryControl.hpp include/pane/shell/NotificationServer.hpp
    include/pane/shell/OskControl.hpp include/pane/shell/PortalStatusControl.hpp include/pane/shell/SettingsLauncher.hpp
)
# One colour scheme object shared by every shell QML file (ui/Theme.qml).
set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pane-shell
    URI PaneShell
    NO_IMPORT_SCAN
    QML_FILES ui/Main.qml ui/LevelToast.qml ui/DesktopBackground.qml ui/TopBar.qml ui/ClockWidget.qml
              ui/BarPopup.qml ui/ClockPanel.qml ui/TrayStrip.qml ui/TrayMenu.qml
              ui/BarHintWindow.qml ui/ShellSwitch.qml
              ui/LauncherPanel.qml ui/ControlPanel.qml ui/ControlPanelReveal.qml ui/ConnectivityTile.qml ui/PanelWindow.qml
              ui/Taskbar.qml ui/WindowList.qml ui/WindowListEntry.qml ui/LauncherHeader.qml
              ui/AppTile.qml ui/FavoritesView.qml ui/AllAppsView.qml
              ui/CategoryChips.qml ui/LauncherClock.qml ui/PowerMenu.qml ui/AppListEntry.qml
              ui/FavoriteTile.qml ui/LauncherReveal.qml ui/DismissArea.qml ui/LauncherExitZone.qml ui/LauncherTabs.qml
              ui/DeviceSlider.qml ui/WifiPage.qml ui/BluetoothPage.qml ui/OskPage.qml ui/WifiStatusIcon.qml
              ui/MuteIcon.qml ui/BluetoothStatusIcon.qml ui/BatteryIcon.qml
              ui/NotificationIndicator.qml ui/HiddenNetworkForm.qml
              ui/Theme.qml
              ui/ShellSurface.qml
              ui/ShellButtonBackground.qml
              ui/ShellButton.qml
              ui/ShellToolButton.qml
              ui/ShellToolTip.qml
              ui/ShellItemDelegate.qml
              ui/ShellMenuItem.qml
              ui/ShellMenu.qml
              ui/ShellFieldBackground.qml
              ui/ShellComboBox.qml
              ui/WifiPasswordBox.qml ui/WifiNetworkDetails.qml
              ui/NotificationList.qml ui/AppsIcon.qml ui/GearIcon.qml ui/PortalStatusPanel.qml
    RESOURCES ui/icons/compositor-icon.svg
)
include("${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/PaneIcons.cmake")
pane_add_icons(pane-shell)
target_compile_definitions(pane-shell PRIVATE QT_NO_KEYWORDS PANE_SHELL_VERSION="${PROJECT_VERSION}")
target_compile_features(pane-shell PRIVATE cxx_std_20)
set_target_properties(pane-shell PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(pane-shell PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_include_directories(pane-shell PRIVATE include ../common "${CMAKE_CURRENT_BINARY_DIR}")
target_sources(pane-shell PRIVATE $<TARGET_OBJECTS:pane-input>)
target_link_libraries(pane-shell PRIVATE Qt6::Quick Qt6::QuickControls2
    LayerShellQt::Interface PkgConfig::GIO Qt6::WaylandClient Qt6::DBus PkgConfig::WAYLAND_CLIENT)
install(TARGETS pane-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS QuickTest Test)
    qt_add_executable(pane-shell-ui-test tests/main.cpp ${TRAY_SOURCES})
    target_include_directories(pane-shell-ui-test PRIVATE include)
    target_sources(pane-shell-ui-test PRIVATE $<TARGET_OBJECTS:pane-input>)
    target_link_libraries(pane-shell-ui-test PRIVATE Qt6::QuickTest Qt6::Quick Qt6::DBus)
    pane_add_icons(pane-shell-ui-test)
    target_compile_definitions(pane-shell-ui-test PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    qt_add_executable(pane-shell-model-test tests/ApplicationModelTest.cpp
        src/ApplicationModel.cpp src/ApplicationSection.cpp include/pane/shell/ApplicationModel.hpp)
    target_include_directories(pane-shell-model-test PRIVATE include)
    target_compile_definitions(pane-shell-model-test PRIVATE QT_NO_KEYWORDS)
    target_link_libraries(pane-shell-model-test PRIVATE Qt6::Test PkgConfig::GIO)
    add_test(NAME pane-shell-model COMMAND pane-shell-model-test)
    qt_add_executable(pane-shell-keyed-list-test tests/KeyedListModelTest.cpp
        src/KeyedListModel.cpp include/pane/shell/KeyedListModel.hpp)
    target_include_directories(pane-shell-keyed-list-test PRIVATE include)
    target_compile_definitions(pane-shell-keyed-list-test PRIVATE QT_NO_KEYWORDS)
    target_compile_options(pane-shell-keyed-list-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-shell-keyed-list-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-shell-keyed-list COMMAND pane-shell-keyed-list-test)
    qt_add_executable(pane-shell-notification-server-test tests/NotificationServerTest.cpp
        src/NotificationServer.cpp include/pane/shell/NotificationServer.hpp
        src/KeyedListModel.cpp include/pane/shell/KeyedListModel.hpp)
    target_include_directories(pane-shell-notification-server-test PRIVATE include)
    target_compile_definitions(pane-shell-notification-server-test PRIVATE QT_NO_KEYWORDS
        PANE_SHELL_VERSION="${PROJECT_VERSION}")
    target_compile_options(pane-shell-notification-server-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-shell-notification-server-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-shell-notification-server COMMAND pane-shell-notification-server-test)
    find_program(TRAY_DBUS_RUN_SESSION dbus-run-session)
    find_program(TRAY_PYTHON python3)
    if(TRAY_DBUS_RUN_SESSION AND TRAY_PYTHON)
        add_test(NAME pane-shell-tray COMMAND "${TRAY_DBUS_RUN_SESSION}" --
            "${TRAY_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/tray.py" $<TARGET_FILE:pane-shell-ui-test>)
        add_test(NAME pane-shell-tray-existing-watcher COMMAND "${TRAY_DBUS_RUN_SESSION}" --
            "${TRAY_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/tray.py" $<TARGET_FILE:pane-shell-ui-test>
            --existing-watcher)
        set_tests_properties(pane-shell-tray pane-shell-tray-existing-watcher
            PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)
    endif()
    add_test(NAME pane-shell-ui COMMAND pane-shell-ui-test -platform offscreen)
    set_tests_properties(pane-shell-ui PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software")
    qt_add_executable(pane-shell-bar-screens-test tests/BarScreensTest.cpp
        src/BarScreens.cpp src/DesktopScreens.cpp src/ShellSettings.cpp src/CompositorWindows.cpp src/LayerSurface.cpp
        include/pane/shell/BarScreens.hpp include/pane/shell/DesktopScreens.hpp include/pane/shell/ShellSettings.hpp
        include/pane/shell/CompositorWindows.hpp include/pane/shell/LayerSurface.hpp)
    target_include_directories(pane-shell-bar-screens-test PRIVATE include)
    target_compile_definitions(pane-shell-bar-screens-test PRIVATE QT_NO_KEYWORDS)
    target_compile_options(pane-shell-bar-screens-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-shell-bar-screens-test PRIVATE Qt6::Test Qt6::Gui Qt6::DBus LayerShellQt::Interface)
    add_test(NAME pane-shell-bar-screens COMMAND pane-shell-bar-screens-test -platform offscreen)

    qt_add_executable(pane-shell-portal-status-test tests/PortalStatusControlTest.cpp
        src/PortalStatusControl.cpp include/pane/shell/PortalStatusControl.hpp)
    target_include_directories(pane-shell-portal-status-test PRIVATE include)
    target_compile_definitions(pane-shell-portal-status-test PRIVATE QT_NO_KEYWORDS)
    target_compile_options(pane-shell-portal-status-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-shell-portal-status-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-shell-portal-status COMMAND pane-shell-portal-status-test)
endif()

if(BUILD_TESTING AND TARGET pane-compositor AND TRAY_DBUS_RUN_SESSION AND TRAY_PYTHON)
    pkg_check_modules(TEST_EI QUIET IMPORTED_TARGET libei-1.0)
    if(TEST_EI_FOUND)
        pkg_get_variable(TEST_PROTOCOLS wayland-protocols pkgdatadir)
        set(TEST_XDG "${TEST_PROTOCOLS}/stable/xdg-shell/xdg-shell.xml")
        add_custom_command(OUTPUT xdg-shell-client-protocol.h xdg-shell-protocol.c
            COMMAND ${WAYLAND_SCANNER} client-header "${TEST_XDG}" xdg-shell-client-protocol.h
            COMMAND ${WAYLAND_SCANNER} private-code "${TEST_XDG}" xdg-shell-protocol.c
            DEPENDS "${TEST_XDG}" VERBATIM)
        add_executable(pane-focus-client tests/focus/focus_client.c
            xdg-shell-client-protocol.h xdg-shell-protocol.c)
        target_include_directories(pane-focus-client PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(pane-focus-client PRIVATE PkgConfig::WAYLAND_CLIENT)
        add_executable(pane-focus-input tests/focus/ei_driver.c)
        target_link_libraries(pane-focus-input PRIVATE PkgConfig::TEST_EI)
        add_test(NAME pane-taskbar-focus COMMAND "${TRAY_DBUS_RUN_SESSION}" --
            "${TRAY_PYTHON}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/focus/check.py"
            $<TARGET_FILE:pane-compositor> $<TARGET_FILE:pane-shell>
            $<TARGET_FILE:pane-focus-client> $<TARGET_FILE:pane-focus-input>)
        set_tests_properties(pane-taskbar-focus PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
        # The hint runner creates a private bus for each output configuration.
        add_test(NAME pane-wayland-hints COMMAND "${TRAY_PYTHON}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/wayland_hints/check.py"
            $<TARGET_FILE:pane-compositor> $<TARGET_FILE:pane-shell>
            $<TARGET_FILE:pane-focus-client> $<TARGET_FILE:pane-focus-input>)
        set_tests_properties(pane-wayland-hints PROPERTIES TIMEOUT 180 SKIP_RETURN_CODE 77)
    endif()
endif()
