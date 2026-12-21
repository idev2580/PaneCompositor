# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)
# C: the wayland-scanner protocol code (qt_generate_wayland_protocol_client_sources).
project(PaneLockscreen VERSION 0.1.0 LANGUAGES C CXX)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
# WaylandClientPrivate: QtWaylandClient's shell integration API, the way
# LayerShellQt attaches its own Wayland role to a Qt window.
# 6.9: QWaylandWindow::updateExposure (used by the lock surface).
find_package(Qt6 6.9 REQUIRED COMPONENTS Quick QuickControls2 WaylandClient)
find_package(Qt6 6.8 REQUIRED COMPONENTS WaylandClientPrivate GuiPrivate)
pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
pkg_check_modules(XCRYPT REQUIRED IMPORTED_TARGET libxcrypt)
find_path(PAM_INCLUDE_DIR security/pam_appl.h REQUIRED)
find_library(PAM_LIBRARY pam REQUIRED)
qt_standard_project_setup(REQUIRES 6.8)

# The PAM service pane-lockscreen checks passwords with. openSUSE keeps
# vendor PAM files in /usr/lib/pam.d.
set(PANE_PAM_DIR "/usr/lib/pam.d" CACHE PATH "Where the PAM service file is installed")

qt_add_library(pane-lockscreen-auth STATIC
    src/PinHash.cpp
    src/PamCheck.cpp
    include/pane/lockscreen/PinHash.hpp
    include/pane/lockscreen/PamCheck.hpp
)
target_include_directories(pane-lockscreen-auth PUBLIC include ${PAM_INCLUDE_DIR})
target_compile_features(pane-lockscreen-auth PUBLIC cxx_std_20)
target_compile_definitions(pane-lockscreen-auth PRIVATE QT_NO_KEYWORDS)
target_compile_options(pane-lockscreen-auth PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_link_libraries(pane-lockscreen-auth PUBLIC Qt6::Core PkgConfig::XCRYPT ${PAM_LIBRARY})

qt_add_executable(pane-lockscreen
    src/main.cpp
    src/SessionLockIntegration.cpp
    src/SessionLockSurface.cpp
    src/LockController.cpp
    src/LockWindows.cpp
    include/pane/lockscreen/SessionLockIntegration.hpp
    include/pane/lockscreen/SessionLockSurface.hpp
    include/pane/lockscreen/LockController.hpp
    include/pane/lockscreen/LockWindows.hpp
)
qt_generate_wayland_protocol_client_sources(pane-lockscreen
    PRIVATE_CODE
    FILES ${WAYLAND_PROTOCOLS_DIR}/staging/ext-session-lock/ext-session-lock-v1.xml
)
qt_add_qml_module(pane-lockscreen
    URI PaneLockscreen
    NO_IMPORT_SCAN
    QML_FILES
        ui/LockScreen.qml
        ui/PinPad.qml
        ui/PadKey.qml
        ui/IconKey.qml
    RESOURCES
        ui/icons/go-next.svg
        ui/icons/backspace.svg
        ui/icons/view-visible.svg
        ui/icons/view-hidden.svg
        ui/icons/key.svg
        ui/icons/dialpad.svg
        ui/icons/user.svg
)
set_target_properties(pane-lockscreen PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(pane-lockscreen PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_compile_definitions(pane-lockscreen PRIVATE QT_NO_KEYWORDS)
target_link_libraries(pane-lockscreen PRIVATE pane-lockscreen-auth
    Qt6::Quick Qt6::QuickControls2 Qt6::WaylandClient
    Qt6::WaylandClientPrivate Qt6::GuiPrivate)
install(TARGETS pane-lockscreen RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES pam/pane-lockscreen DESTINATION ${PANE_PAM_DIR})

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(pane-lockscreen-pin-hash-test tests/PinHashTest.cpp)
    target_compile_options(pane-lockscreen-pin-hash-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-lockscreen-pin-hash-test PRIVATE pane-lockscreen-auth Qt6::Test)
    add_test(NAME pane-lockscreen-pin-hash COMMAND pane-lockscreen-pin-hash-test)
endif()
