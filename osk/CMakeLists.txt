# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)
project(PaneOsk VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 WaylandClient DBus)
find_package(LayerShellQt 6 REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
qt_standard_project_setup(REQUIRES 6.8)

set(VK_PROTOCOL "${CMAKE_CURRENT_SOURCE_DIR}/protocols/virtual-keyboard-unstable-v1.xml")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-client.h"
    COMMAND "${WAYLAND_SCANNER}" client-header "${VK_PROTOCOL}"
        "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-client.h"
    DEPENDS "${VK_PROTOCOL}"
    VERBATIM
)
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-code.c"
    COMMAND "${WAYLAND_SCANNER}" private-code "${VK_PROTOCOL}"
        "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-code.c"
    DEPENDS "${VK_PROTOCOL}"
    VERBATIM
)

qt_add_executable(pane-osk
    src/main.cpp
    src/OskApplication.cpp
    src/OskController.cpp
    src/VirtualKeyboardClient.cpp
    include/pane/osk/OskApplication.hpp
    include/pane/osk/OskController.hpp
    include/pane/osk/VirtualKeyboardClient.hpp
    "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-client.h"
    "${CMAKE_CURRENT_BINARY_DIR}/virtual-keyboard-code.c"
)

set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pane-osk
    URI PaneOsk
    NO_IMPORT_SCAN
    QML_FILES
        ui/OskWindow.qml
        ui/KeyLayout.js
        ui/KeyButton.qml
        ui/Theme.qml
)

target_compile_definitions(pane-osk PRIVATE QT_NO_KEYWORDS)
target_compile_features(pane-osk PRIVATE cxx_std_20)
set_target_properties(pane-osk PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
)
target_compile_options(pane-osk PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Wshadow;-Wconversion>
)
target_include_directories(pane-osk PRIVATE
    include
    "${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(pane-osk PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::WaylandClient
    Qt6::DBus
    LayerShellQt::Interface
    PkgConfig::WAYLAND_CLIENT
    PkgConfig::XKBCOMMON
)

install(TARGETS pane-osk RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
