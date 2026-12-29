# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)

# C: wayland-scanner protocol code built by pane-lockscreen.
project(PaneCompositor VERSION 0.1.0 LANGUAGES C CXX)

# Keep the shell next to the compositor for ShellProcess's sibling lookup.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
include(CTest)
include(GNUInstallDirs)

option(PANE_BUILD_COMPOSITOR "Build the wlroots compositor" ON)
option(PANE_BUILD_SHELL "Build the Qt Quick Pane Shell" ON)
option(PANE_BUILD_SETTINGS_DAEMON "Build the Pane settings daemon" ON)
option(PANE_BUILD_SETTINGS_APPLICATION "Build the Pane settings application" ON)
option(PANE_BUILD_POLKIT_AGENT "Build the Pane polkit authentication agent" ON)
option(PANE_BUILD_PORTAL "Build the Pane xdg-desktop-portal backend" ON)
option(PANE_BUILD_LOCKSCREEN "Build the Pane lock screen" ON)
option(PANE_BUILD_OSK "Build the Pane on-screen keyboard" ON)
option(PANE_INSTALL_SESSION "Install SDDM Wayland session and xdg-desktop-portal files" ON)

set(PANE_WAYLAND_SESSIONS_DIR "/usr/local/share/wayland-sessions"
    CACHE PATH "Directory for Wayland session .desktop files (SDDM)")
set(PANE_PORTAL_DATA_DIR "/usr/local/share/xdg-desktop-portal"
    CACHE PATH "Directory for xdg-desktop-portal configuration and .portal files")
set(PANE_DBUS_SERVICES_DIR "/usr/local/share/dbus-1/services"
    CACHE PATH "Directory for D-Bus session activation service files")

if(BUILD_TESTING)
    add_executable(pane-button-press-test common/tests/ButtonPress.cpp)
    target_compile_features(pane-button-press-test PRIVATE cxx_std_20)
    add_test(NAME pane-button-press COMMAND pane-button-press-test)

    # Only report runtime coverage when all six UI test binaries are built.
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    set(PANE_COVERAGE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/common/tests/button_coverage.py")
    if(PANE_BUILD_SHELL AND PANE_BUILD_SETTINGS_APPLICATION AND PANE_BUILD_POLKIT_AGENT
            AND PANE_BUILD_PORTAL AND PANE_BUILD_LOCKSCREEN AND PANE_BUILD_OSK)
        add_test(NAME pane-button-coverage COMMAND "${Python3_EXECUTABLE}" "${PANE_COVERAGE_SCRIPT}"
            --build-dir "$<TARGET_FILE_DIR:pane-shell-ui-test>")
        set_tests_properties(pane-button-coverage PROPERTIES TIMEOUT 7200)
    else()
        add_test(NAME pane-button-coverage-static
            COMMAND "${Python3_EXECUTABLE}" "${PANE_COVERAGE_SCRIPT}" --static)
    endif()
endif()

if(PANE_BUILD_COMPOSITOR)
    add_subdirectory(compositor)
endif()

if(PANE_BUILD_SHELL)
    add_subdirectory(shell)
endif()

if(PANE_BUILD_LOCKSCREEN)
    add_subdirectory(lockscreen)
endif()

if(PANE_BUILD_SETTINGS_DAEMON)
    add_subdirectory(settings-daemon)
endif()

if(PANE_BUILD_SETTINGS_APPLICATION)
    add_subdirectory(settings-application)
endif()

if(PANE_BUILD_POLKIT_AGENT)
    add_subdirectory(polkit-agent)
endif()

if(PANE_BUILD_PORTAL)
    add_subdirectory(portal)
endif()

if(PANE_BUILD_OSK)
    add_subdirectory(osk)
endif()

if(PANE_INSTALL_SESSION)
    set(PANE_INSTALL_FULL_BINDIR "${CMAKE_INSTALL_FULL_BINDIR}")
    set(PANE_SESSION_DATADIR "${CMAKE_INSTALL_FULL_DATADIR}")
    set(PANE_SESSION_MENU_ROOT "${PANE_SESSION_DATADIR}/pane/xdg")
    set(PANE_SESSION_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/pane-session")
    set(PANE_COMPOSITOR_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/pane-compositor")
    set(PANE_SETTINGS_DAEMON_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/pane-settings-daemon")
    set(PANE_PORTAL_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/pane-portal")

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/pane-session.in"
        "${CMAKE_CURRENT_BINARY_DIR}/packaging/pane-session"
        @ONLY
    )
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/pane-compositor.desktop.in"
        "${CMAKE_CURRENT_BINARY_DIR}/packaging/pane-compositor.desktop"
        @ONLY
    )
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/dbus-1/services/org.freedesktop.impl.portal.desktop.pane.service.in"
        "${CMAKE_CURRENT_BINARY_DIR}/packaging/org.freedesktop.impl.portal.desktop.pane.service"
        @ONLY
    )

    install(FILES packaging/pane-session.target DESTINATION "/usr/local/lib/systemd/user")
    install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/packaging/pane-session"
        DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(PROGRAMS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/umbriel"
        DESTINATION "${CMAKE_INSTALL_BINDIR}/pane-compat")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/packaging/pane-compositor.desktop"
        DESTINATION "${PANE_WAYLAND_SESSIONS_DIR}")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/xdg-desktop-portal/pane-portals.conf"
        DESTINATION "${PANE_PORTAL_DATA_DIR}")
    install(FILES packaging/pane-mimeapps.list DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
    install(FILES packaging/applications.menu DESTINATION "${CMAKE_INSTALL_DATADIR}/pane/xdg/menus")
    if(BUILD_TESTING)
        add_test(NAME pane-session-environment COMMAND sh
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging/tests/SessionEnvironmentTest.sh"
            "${CMAKE_CURRENT_SOURCE_DIR}/packaging")
    endif()
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/packaging/xdg-desktop-portal/portals/pane.portal"
        DESTINATION "${PANE_PORTAL_DATA_DIR}/portals")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/packaging/org.freedesktop.impl.portal.desktop.pane.service"
        DESTINATION "${PANE_DBUS_SERVICES_DIR}")
endif()
