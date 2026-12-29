# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)

project(PaneCompositor VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)

pkg_check_modules(WLROOTS REQUIRED IMPORTED_TARGET wlroots-0.20)
pkg_check_modules(WAYLAND_SERVER REQUIRED IMPORTED_TARGET wayland-server)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
pkg_check_modules(SYSTEMD REQUIRED IMPORTED_TARGET libsystemd)
pkg_check_modules(LIBINPUT REQUIRED IMPORTED_TARGET libinput)
pkg_check_modules(LIBUDEV REQUIRED IMPORTED_TARGET libudev)
pkg_check_modules(LIBEIS REQUIRED IMPORTED_TARGET libeis-1.0)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)
# XWayland support: wlroots' Xwayland header includes the xcb headers, and the
# compositor draws X11 title bars with cairo and pango.
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-ewmh xcb-icccm)
pkg_check_modules(PANGOCAIRO REQUIRED IMPORTED_TARGET cairo pangocairo)
# XwaylandSceneSurface builds pixman regions itself.
pkg_check_modules(PIXMAN REQUIRED IMPORTED_TARGET pixman-1)
pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
pkg_check_modules(WAYLAND_SCANNER REQUIRED wayland-scanner)
pkg_get_variable(WAYLAND_SCANNER_BIN wayland-scanner wayland_scanner)

# Xwayland gets its own xdg-output global (XwaylandOutputs), so the
# compositor needs the protocol's server header and interface code.
set(PROTOCOL_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/protocols")
file(MAKE_DIRECTORY "${PROTOCOL_OUTPUT_DIR}")
set(XDG_OUTPUT_XML
    "${WAYLAND_PROTOCOLS_DIR}/unstable/xdg-output/xdg-output-unstable-v1.xml")
add_custom_command(
    OUTPUT "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.h"
    COMMAND "${WAYLAND_SCANNER_BIN}" server-header "${XDG_OUTPUT_XML}"
        "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.h"
    DEPENDS "${XDG_OUTPUT_XML}"
    VERBATIM
)
add_custom_command(
    OUTPUT "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.c"
    COMMAND "${WAYLAND_SCANNER_BIN}" private-code "${XDG_OUTPUT_XML}"
        "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.c"
    DEPENDS "${XDG_OUTPUT_XML}"
    VERBATIM
)

# wlroots 0.20 exposes a handful of C99 `array[static N]` declarations in two
# public headers. They have pointer ABI in C but aren't valid C++ syntax. Create
# build-local declaration-compatible copies without modifying system headers.
set(WLROOTS_HEADER_ROOT "")
foreach(include_dir IN LISTS WLROOTS_INCLUDE_DIRS)
    if(EXISTS "${include_dir}/wlr/render/color.h")
        set(WLROOTS_HEADER_ROOT "${include_dir}")
        break()
    endif()
endforeach()
if(NOT WLROOTS_HEADER_ROOT)
    message(FATAL_ERROR "Could not locate wlroots public headers")
endif()

if(NOT EXISTS "${WLROOTS_HEADER_ROOT}/wlr/xwayland/xwayland.h")
    message(FATAL_ERROR "wlroots was built without Xwayland support "
        "(wlr/xwayland/xwayland.h is missing)")
endif()

set(WLROOTS_CXX_COMPAT_DIR "${CMAKE_CURRENT_BINARY_DIR}/wlroots-cxx-compat")
# Some distributions ship wlr_layer_shell_v1.h without the generated protocol
# header it includes. Only these two protocol enums are part of the wlroots
# public declarations used by the compositor.
file(WRITE "${WLROOTS_CXX_COMPAT_DIR}/wlr-layer-shell-unstable-v1-protocol.h"
"#pragma once\n
enum zwlr_layer_shell_v1_layer {\n
    ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND = 0,\n
    ZWLR_LAYER_SHELL_V1_LAYER_BOTTOM = 1,\n
    ZWLR_LAYER_SHELL_V1_LAYER_TOP = 2,\n
    ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY = 3,\n
};\n
enum zwlr_layer_surface_v1_keyboard_interactivity {\n
    ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE = 0,\n
    ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE = 1,\n
    ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_ON_DEMAND = 2,\n
};\n")
foreach(header IN ITEMS
        wlr/render/color.h
        wlr/types/wlr_scene.h
        wlr/types/wlr_layer_shell_v1.h
        wlr/types/wlr_input_method_v2.h
        wlr/xwayland/xwayland.h)
    get_filename_component(header_dir "${header}" DIRECTORY)
    file(MAKE_DIRECTORY "${WLROOTS_CXX_COMPAT_DIR}/${header_dir}")
    file(READ "${WLROOTS_HEADER_ROOT}/${header}" header_contents)
    string(REGEX REPLACE "\\[static ([0-9]+)\\]" "[\\1]"
        header_contents "${header_contents}")
    string(REPLACE "char *namespace;" "char *namespace_;"
        header_contents "${header_contents}")
    # wlr_xwayland_surface's WM_CLASS field is named after a C++ keyword.
    string(REPLACE "char *class;" "char *class_;"
        header_contents "${header_contents}")
    # wlr_input_method_v2_state names its delete-surrounding-text field `delete`.
    string(REPLACE "delete;" "delete_;"
        header_contents "${header_contents}")
    file(WRITE "${WLROOTS_CXX_COMPAT_DIR}/${header}" "${header_contents}")
endforeach()

# The headless titlebar test exercises the same compositor objects as production.
add_library(pane-compositor-core OBJECT
    src/Server.cpp
    src/SessionLock.cpp
    src/SessionDbus.cpp
    src/LockscreenProcess.cpp
    src/ScreenOffLock.cpp
    src/SleepLock.cpp
    src/TestInput.cpp
    src/Output.cpp
    src/View.cpp
    src/XdgView.cpp
    src/Popup.cpp
    src/ForeignToplevel.cpp
    src/ExtForeignToplevel.cpp
    src/ToplevelCapture.cpp
    src/VirtualPointerManager.cpp
    src/SecurityContext.cpp
    src/RemoteInputPolicy.cpp
    src/EisInputBridge.cpp
    src/EisClient.cpp
    src/EisServer.cpp
    src/RemoteInputDbus.cpp
    src/Cursor.cpp
    src/SnapGesture.cpp
    src/SnapLayout.cpp
    src/MaximizePreview.cpp
    src/MainColor.cpp
    src/WindowRestoreAnimation.cpp
    src/Touch.cpp
    src/TouchId.cpp
    src/TouchMapping.cpp
    src/TouchMapper.cpp
    src/PointerGestures.cpp
    src/Pointer.cpp
    src/CursorShapeFallbacks.cpp
    src/InputManager.cpp
    src/InputDbus.cpp
    src/DesktopExec.cpp
    src/InputMethodProcess.cpp
    src/InputMethodPopup.cpp
    src/InputMethodRelay.cpp
    src/OskPolicy.cpp
    src/OskProcess.cpp
    src/TouchPressRing.cpp
    src/TouchPointTracker.cpp
    src/KeymapBuilder.cpp
    src/Keyboard.cpp
    src/FallbackKeyboard.cpp
    src/EventLoopMonitor.cpp
    src/LayerSurface.cpp
    src/LauncherCapture.cpp
    src/DisplayModes.cpp
    src/DisplayConfigWire.cpp
    src/ChildProcess.cpp
    src/ShellProcess.cpp
    src/SettingsDaemonProcess.cpp
    src/PolkitAgentProcess.cpp
    src/PortalProcess.cpp
    src/PortalEnvironment.cpp
    src/DisplayDbus.cpp
    src/WindowsDbus.cpp
    src/BusWait.cpp
    src/ShellDbus.cpp
    src/CairoBuffer.cpp
    src/SceneSurfaceOrigin.cpp
    src/XwaylandManager.cpp
    src/XwaylandOutputs.cpp
    src/XwaylandSceneSurface.cpp
    src/XwaylandTitleBar.cpp
    src/XwaylandUnmanaged.cpp
    src/XwaylandView.cpp
    "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.h"
    "${PROTOCOL_OUTPUT_DIR}/xdg-output-unstable-v1-protocol.c"
    src/ShortcutKey.cpp
    src/ShortcutTable.cpp
    src/ShortcutActions.cpp
    src/Shortcuts.cpp
    src/ShortcutDbus.cpp
    src/ScreenshotDbus.cpp
    src/ScreenshotPath.cpp
    src/GrimCapture.cpp
    src/ScreencopyAccess.cpp
    src/PowerAction.cpp
    src/LogindInhibitor.cpp
    src/PowerManager.cpp
    src/PowerDbus.cpp
    src/Switch.cpp
)

target_compile_features(pane-compositor-core PUBLIC cxx_std_20)
set_target_properties(pane-compositor-core PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
)
target_compile_definitions(pane-compositor-core PUBLIC WLR_USE_UNSTABLE
    PANE_INSTALL_BINDIR="${CMAKE_INSTALL_FULL_BINDIR}")
target_compile_options(pane-compositor-core PUBLIC
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
)
target_include_directories(pane-compositor-core SYSTEM BEFORE PUBLIC
    "${WLROOTS_CXX_COMPAT_DIR}"
)
target_include_directories(pane-compositor-core PUBLIC include
    "${PROTOCOL_OUTPUT_DIR}")
target_link_libraries(pane-compositor-core PUBLIC
    PkgConfig::WLROOTS
    PkgConfig::XCB
    PkgConfig::PANGOCAIRO
    PkgConfig::PIXMAN
    PkgConfig::WAYLAND_SERVER
    PkgConfig::XKBCOMMON
    PkgConfig::SYSTEMD
    PkgConfig::LIBINPUT
    PkgConfig::LIBUDEV
    PkgConfig::LIBEIS
    PkgConfig::GLIB
)

add_executable(pane-compositor src/main.cpp)
set_target_properties(pane-compositor PROPERTIES CXX_EXTENSIONS OFF CXX_STANDARD_REQUIRED ON)
target_link_libraries(pane-compositor PRIVATE pane-compositor-core)
install(TARGETS pane-compositor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    add_executable(pane-snap-gesture-test
        tests/SnapGestureTest.cpp src/SnapGesture.cpp)
    target_compile_features(pane-snap-gesture-test PRIVATE cxx_std_20)
    target_include_directories(pane-snap-gesture-test PRIVATE include)
    add_test(NAME pane-snap-gesture COMMAND pane-snap-gesture-test)

    add_executable(pane-snap-layout-test
        tests/SnapLayoutTest.cpp src/SnapLayout.cpp)
    target_compile_features(pane-snap-layout-test PRIVATE cxx_std_20)
    target_include_directories(pane-snap-layout-test PRIVATE include)
    add_test(NAME pane-snap-layout COMMAND pane-snap-layout-test)

    add_executable(pane-display-modes-test
        tests/DisplayModesTest.cpp src/DisplayModes.cpp)
    target_compile_features(pane-display-modes-test PRIVATE cxx_std_20)
    target_compile_definitions(pane-display-modes-test PRIVATE WLR_USE_UNSTABLE)
    target_include_directories(pane-display-modes-test PRIVATE include)
    target_include_directories(pane-display-modes-test SYSTEM BEFORE PRIVATE
        "${WLROOTS_CXX_COMPAT_DIR}"
    )
    target_link_libraries(pane-display-modes-test PRIVATE PkgConfig::WLROOTS
        PkgConfig::WAYLAND_SERVER)
    add_test(NAME pane-display-modes COMMAND pane-display-modes-test)

    add_executable(pane-display-config-wire-test
        tests/DisplayConfigWireTest.cpp src/DisplayConfigWire.cpp)
    target_compile_features(pane-display-config-wire-test PRIVATE cxx_std_20)
    target_include_directories(pane-display-config-wire-test PRIVATE include)
    target_link_libraries(pane-display-config-wire-test PRIVATE
        PkgConfig::SYSTEMD)
    add_test(NAME pane-display-config-wire
        COMMAND pane-display-config-wire-test)

    add_executable(pane-touch-mapping-test
        tests/TouchMappingTest.cpp src/TouchMapping.cpp)
    target_compile_features(pane-touch-mapping-test PRIVATE cxx_std_20)
    target_include_directories(pane-touch-mapping-test PRIVATE include)
    add_test(NAME pane-touch-mapping COMMAND pane-touch-mapping-test)

    add_executable(pane-touch-id-test
        tests/TouchIdTest.cpp src/TouchId.cpp)
    target_compile_features(pane-touch-id-test PRIVATE cxx_std_20)
    target_compile_definitions(pane-touch-id-test PRIVATE WLR_USE_UNSTABLE)
    target_include_directories(pane-touch-id-test PRIVATE include)
    target_include_directories(pane-touch-id-test SYSTEM BEFORE PRIVATE
        "${WLROOTS_CXX_COMPAT_DIR}"
    )
    target_link_libraries(pane-touch-id-test PRIVATE PkgConfig::WLROOTS
        PkgConfig::LIBINPUT PkgConfig::LIBUDEV)
    add_test(NAME pane-touch-id COMMAND pane-touch-id-test)

    add_executable(pane-touch-cursor-semantics-test
        tests/TouchCursorSemanticsTest.cpp)
    target_compile_features(pane-touch-cursor-semantics-test PRIVATE cxx_std_20)
    target_compile_definitions(pane-touch-cursor-semantics-test PRIVATE WLR_USE_UNSTABLE)
    target_include_directories(pane-touch-cursor-semantics-test PRIVATE include)
    target_include_directories(pane-touch-cursor-semantics-test SYSTEM BEFORE PRIVATE
        "${WLROOTS_CXX_COMPAT_DIR}"
    )
    target_link_libraries(pane-touch-cursor-semantics-test PRIVATE PkgConfig::WLROOTS
        PkgConfig::WAYLAND_SERVER)
    add_test(NAME pane-touch-cursor-semantics COMMAND pane-touch-cursor-semantics-test)

    add_executable(pane-touch-press-ring-test
        tests/TouchPressRingTest.cpp src/TouchPressRing.cpp)
    target_compile_features(pane-touch-press-ring-test PRIVATE cxx_std_20)
    target_include_directories(pane-touch-press-ring-test PRIVATE include)
    add_test(NAME pane-touch-press-ring COMMAND pane-touch-press-ring-test)

    add_executable(pane-main-color-test
        tests/MainColorTest.cpp src/MainColor.cpp)
    target_compile_features(pane-main-color-test PRIVATE cxx_std_20)
    target_include_directories(pane-main-color-test PRIVATE include)
    add_test(NAME pane-main-color COMMAND pane-main-color-test)

    add_executable(pane-xwayland-titlebar-render-test
        tests/XwaylandTitleBarRenderTest.cpp
        src/XwaylandTitleBar.cpp
        src/CairoBuffer.cpp
        src/MainColor.cpp)
    target_compile_features(pane-xwayland-titlebar-render-test PRIVATE cxx_std_20)
    target_compile_definitions(pane-xwayland-titlebar-render-test PRIVATE WLR_USE_UNSTABLE)
    target_include_directories(pane-xwayland-titlebar-render-test PRIVATE
        include "${WLROOTS_CXX_COMPAT_DIR}" "${PROTOCOL_OUTPUT_DIR}")
    target_link_libraries(pane-xwayland-titlebar-render-test PRIVATE
        PkgConfig::WLROOTS PkgConfig::PANGOCAIRO)
    add_test(NAME pane-xwayland-titlebar-render COMMAND pane-xwayland-titlebar-render-test)

    add_executable(pane-xwayland-titlebar-input-test tests/TitlebarInput.cpp)
    target_compile_features(pane-xwayland-titlebar-input-test PRIVATE cxx_std_20)
    target_include_directories(pane-xwayland-titlebar-input-test PRIVATE include)
    add_test(NAME pane-xwayland-titlebar-input COMMAND pane-xwayland-titlebar-input-test)

    add_executable(pane-bus-wait-test
        tests/BusWaitTest.cpp src/BusWait.cpp)
    target_compile_features(pane-bus-wait-test PRIVATE cxx_std_20)
    target_include_directories(pane-bus-wait-test PRIVATE include)
    target_link_libraries(pane-bus-wait-test PRIVATE PkgConfig::SYSTEMD)
    add_test(NAME pane-bus-wait COMMAND pane-bus-wait-test)

    add_executable(pane-touch-point-tracker-test
        tests/TouchPointTrackerTest.cpp src/TouchPointTracker.cpp)
    target_compile_features(pane-touch-point-tracker-test PRIVATE cxx_std_20)
    target_include_directories(pane-touch-point-tracker-test PRIVATE include)
    add_test(NAME pane-touch-point-tracker COMMAND pane-touch-point-tracker-test)

    add_executable(pane-cursor-shape-fallbacks-test
        tests/CursorShapeFallbacksTest.cpp src/CursorShapeFallbacks.cpp)
    target_compile_features(pane-cursor-shape-fallbacks-test PRIVATE cxx_std_20)
    target_include_directories(pane-cursor-shape-fallbacks-test PRIVATE include)
    add_test(NAME pane-cursor-shape-fallbacks COMMAND pane-cursor-shape-fallbacks-test)

    add_executable(pane-shortcut-table-test
        tests/ShortcutTableTest.cpp src/ShortcutKey.cpp src/ShortcutTable.cpp)
    target_compile_features(pane-shortcut-table-test PRIVATE cxx_std_20)
    target_include_directories(pane-shortcut-table-test PRIVATE include)
    target_link_libraries(pane-shortcut-table-test PRIVATE PkgConfig::XKBCOMMON)
    add_test(NAME pane-shortcut-table COMMAND pane-shortcut-table-test)
    add_executable(pane-screenshot-path-test
        tests/ScreenshotPathTest.cpp src/ScreenshotPath.cpp)
    target_compile_features(pane-screenshot-path-test PRIVATE cxx_std_20)
    target_include_directories(pane-screenshot-path-test PRIVATE include)
    add_test(NAME pane-screenshot-path COMMAND pane-screenshot-path-test)
    add_executable(pane-power-action-test
        tests/PowerActionTest.cpp src/PowerAction.cpp)
    target_compile_features(pane-power-action-test PRIVATE cxx_std_20)
    target_include_directories(pane-power-action-test PRIVATE include)
    add_test(NAME pane-power-action COMMAND pane-power-action-test)

    add_executable(pane-desktop-exec-test
        tests/DesktopExecTest.cpp src/DesktopExec.cpp)
    target_compile_features(pane-desktop-exec-test PRIVATE cxx_std_20)
    target_include_directories(pane-desktop-exec-test PRIVATE include)
    target_link_libraries(pane-desktop-exec-test PRIVATE PkgConfig::GLIB)
    add_test(NAME pane-desktop-exec COMMAND pane-desktop-exec-test)

    add_executable(pane-osk-policy-test
        tests/OskPolicyTest.cpp src/OskPolicy.cpp)
    target_compile_features(pane-osk-policy-test PRIVATE cxx_std_20)
    target_include_directories(pane-osk-policy-test PRIVATE include)
    add_test(NAME pane-osk-policy COMMAND pane-osk-policy-test)

    add_executable(pane-keymap-builder-test
        tests/KeymapBuilderTest.cpp src/KeymapBuilder.cpp)
    target_compile_features(pane-keymap-builder-test PRIVATE cxx_std_20)
    target_include_directories(pane-keymap-builder-test PRIVATE include)
    target_link_libraries(pane-keymap-builder-test PRIVATE PkgConfig::XKBCOMMON)
    add_test(NAME pane-keymap-builder COMMAND pane-keymap-builder-test)

    add_executable(pane-security-context-test
        tests/SecurityContextTest.cpp src/SecurityContext.cpp)
    target_compile_features(pane-security-context-test PRIVATE cxx_std_20)
    target_compile_definitions(pane-security-context-test PRIVATE WLR_USE_UNSTABLE)
    target_include_directories(pane-security-context-test PRIVATE include)
    target_include_directories(pane-security-context-test SYSTEM BEFORE PRIVATE
        "${WLROOTS_CXX_COMPAT_DIR}"
    )
    target_link_libraries(pane-security-context-test PRIVATE
        PkgConfig::WLROOTS PkgConfig::WAYLAND_SERVER)
    add_test(NAME pane-security-context COMMAND pane-security-context-test)

    # The test supplies its own sd-bus functions.
    add_executable(pane-dbus-watch-test tests/DbusWatchTest.cpp)
    target_compile_features(pane-dbus-watch-test PRIVATE cxx_std_20)
    target_include_directories(pane-dbus-watch-test PRIVATE include ${SYSTEMD_INCLUDE_DIRS})
    target_link_libraries(pane-dbus-watch-test PRIVATE PkgConfig::WAYLAND_SERVER)
    add_test(NAME pane-dbus-watch COMMAND pane-dbus-watch-test)

    find_program(DBUS_RUN_SESSION dbus-run-session)
    find_program(PANE_XWAYLAND Xwayland)
    if(DBUS_RUN_SESSION AND PANE_XWAYLAND)
        add_executable(pane-xwayland-titlebar-handlers-test tests/TitlebarHandlers.cpp)
        set_target_properties(pane-xwayland-titlebar-handlers-test PROPERTIES
            CXX_EXTENSIONS OFF CXX_STANDARD_REQUIRED ON)
        target_link_libraries(pane-xwayland-titlebar-handlers-test PRIVATE pane-compositor-core)
        add_test(NAME pane-xwayland-titlebar-handlers COMMAND sh
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/TitlebarHandlers.sh"
            $<TARGET_FILE:pane-xwayland-titlebar-handlers-test>)
        set_tests_properties(pane-xwayland-titlebar-handlers PROPERTIES TIMEOUT 30)
    endif()

    find_program(BUSCTL busctl)
    if(DBUS_RUN_SESSION AND BUSCTL)
        find_program(DBUS_SEND dbus-send)
        find_program(DBUS_UPDATE_ENV dbus-update-activation-environment)
        if(DBUS_SEND AND DBUS_UPDATE_ENV)
            add_test(NAME pane-session-activation COMMAND sh
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/SessionActivationTest.sh"
                $<TARGET_FILE:pane-compositor>)
        endif()
        add_test(NAME pane-session-logout
            COMMAND "${DBUS_RUN_SESSION}" -- sh
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/SessionLogoutTest.sh"
                $<TARGET_FILE:pane-compositor>)

        add_library(pane-output-recovery-probe MODULE tests/OutputRecovery.c)
        target_compile_definitions(pane-output-recovery-probe PRIVATE WLR_USE_UNSTABLE)
        target_link_libraries(pane-output-recovery-probe PRIVATE
            PkgConfig::WLROOTS PkgConfig::WAYLAND_SERVER ${CMAKE_DL_LIBS})
        add_test(NAME pane-output-recovery
            COMMAND "${DBUS_RUN_SESSION}" -- sh
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/SessionLogoutTest.sh"
                $<TARGET_FILE:pane-compositor> $<TARGET_FILE:pane-output-recovery-probe>)
    endif()

    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(DBUS_RUN_SESSION AND Python3_Interpreter_FOUND)
        execute_process(COMMAND "${Python3_EXECUTABLE}" -c "import dbus, gi"
            RESULT_VARIABLE PANE_PYTHON_DBUS ERROR_QUIET)
        if(PANE_PYTHON_DBUS EQUAL 0)
            add_test(NAME pane-remote-launcher
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/RemoteLauncherTest.py"
                    $<TARGET_FILE:pane-compositor>)
        endif()
    endif()

    add_executable(pane-eis-input-bridge-test
        tests/EisInputBridgeTest.cpp src/RemoteInputPolicy.cpp)
    target_compile_features(pane-eis-input-bridge-test PRIVATE cxx_std_20)
    target_include_directories(pane-eis-input-bridge-test PRIVATE include)
    add_test(NAME pane-eis-input-bridge COMMAND pane-eis-input-bridge-test)
endif()
