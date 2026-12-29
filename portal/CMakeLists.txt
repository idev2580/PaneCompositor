# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)
project(PanePortal VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 DBus Gui)
find_package(LayerShellQt 6 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
pkg_check_modules(LIBPIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)
pkg_check_modules(WAYLAND_PROTOCOLS REQUIRED wayland-protocols)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
pkg_check_modules(WAYLAND_SCANNER REQUIRED wayland-scanner)
pkg_get_variable(WAYLAND_SCANNER_BIN wayland-scanner wayland_scanner)

qt_standard_project_setup(REQUIRES 6.8)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(NOT TARGET pane-input)
    add_subdirectory(../common pane-input)
endif()

set(PORTAL_PROTOCOLS_DIR "${CMAKE_CURRENT_BINARY_DIR}/protocols")
file(MAKE_DIRECTORY "${PORTAL_PROTOCOLS_DIR}")

function(pane_portal_wayland_protocol xml_rel base_name)
    set(xml_path "${WAYLAND_PROTOCOLS_DIR}/${xml_rel}")
    set(hdr "${PORTAL_PROTOCOLS_DIR}/${base_name}-client-protocol.h")
    set(src "${PORTAL_PROTOCOLS_DIR}/${base_name}-protocol.c")
    add_custom_command(
        OUTPUT "${hdr}"
        COMMAND "${WAYLAND_SCANNER_BIN}" client-header "${xml_path}" "${hdr}"
        DEPENDS "${xml_path}"
        VERBATIM
    )
    add_custom_command(
        OUTPUT "${src}"
        COMMAND "${WAYLAND_SCANNER_BIN}" private-code "${xml_path}" "${src}"
        DEPENDS "${xml_path}"
        VERBATIM
    )
    set(PORTAL_PROTOCOL_FILES ${PORTAL_PROTOCOL_FILES} "${hdr}" "${src}" PARENT_SCOPE)
endfunction()

set(PORTAL_PROTOCOL_FILES "")
pane_portal_wayland_protocol(
    "unstable/xdg-output/xdg-output-unstable-v1.xml"
    "xdg-output-unstable-v1"
)
pane_portal_wayland_protocol(
    "staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml"
    "ext-foreign-toplevel-list-v1"
)
pane_portal_wayland_protocol(
    "staging/ext-image-capture-source/ext-image-capture-source-v1.xml"
    "ext-image-capture-source-v1"
)
pane_portal_wayland_protocol(
    "staging/ext-image-copy-capture/ext-image-copy-capture-v1.xml"
    "ext-image-copy-capture-v1"
)

qt_add_executable(pane-portal
    src/main.cpp
    src/PortalTypes.cpp
    src/ColorSchemeClient.cpp
    src/SettingsPortal.cpp
    src/PortalRequest.cpp
    src/RestoreTokenStore.cpp
    src/PipeWireContext.cpp
    src/PipeWireStream.cpp
    src/WaylandCaptureClient.cpp
    src/PortalSession.cpp
    src/SessionManager.cpp
    src/ConsentDialogController.cpp
    src/ConsentWindow.cpp
    src/ScreenshotPortal.cpp
    src/ScreenCastPortal.cpp
    src/RemoteDesktopPortal.cpp
    src/PortalSessionsDbus.cpp
    include/pane/portal/PortalTypes.hpp
    include/pane/portal/ColorSchemeClient.hpp
    include/pane/portal/SettingsPortal.hpp
    include/pane/portal/PortalRequest.hpp
    include/pane/portal/RestoreTokenStore.hpp
    include/pane/portal/PipeWireContext.hpp
    include/pane/portal/PipeWireStream.hpp
    include/pane/portal/WaylandCaptureClient.hpp
    include/pane/portal/PortalSession.hpp
    include/pane/portal/SessionManager.hpp
    include/pane/portal/ConsentDialogController.hpp
    include/pane/portal/ConsentWindow.hpp
    include/pane/portal/ScreenshotPortal.hpp
    include/pane/portal/ScreenCastPortal.hpp
    include/pane/portal/RemoteDesktopPortal.hpp
    include/pane/portal/PortalSessionsDbus.hpp
    ${PORTAL_PROTOCOL_FILES}
)

set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pane-portal
    URI PanePortal
    NO_IMPORT_SCAN
    QML_FILES ui/ConsentDialog.qml ui/Theme.qml
)

target_compile_definitions(pane-portal PRIVATE QT_NO_KEYWORDS)
target_compile_features(pane-portal PRIVATE cxx_std_20)
set_target_properties(pane-portal PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(pane-portal PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic -Wshadow -Wconversion>
)
target_include_directories(pane-portal PRIVATE include "${PORTAL_PROTOCOLS_DIR}")
target_sources(pane-portal PRIVATE $<TARGET_OBJECTS:pane-input>)
target_link_libraries(pane-portal PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::DBus
    Qt6::Gui
    LayerShellQt::Interface
    PkgConfig::WAYLAND_CLIENT
    PkgConfig::LIBPIPEWIRE
)

install(TARGETS pane-portal RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test QuickTest)

    qt_add_executable(pane-portal-restore-tokens-test
        tests/RestoreTokenStoreTest.cpp
        src/RestoreTokenStore.cpp
        include/pane/portal/RestoreTokenStore.hpp
    )
    target_compile_definitions(pane-portal-restore-tokens-test PRIVATE QT_NO_KEYWORDS)
    target_include_directories(pane-portal-restore-tokens-test PRIVATE include)
    target_link_libraries(pane-portal-restore-tokens-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-portal-restore-tokens COMMAND pane-portal-restore-tokens-test)

    qt_add_executable(pane-portal-settings-test
        tests/SettingsPortalTest.cpp
        src/SettingsPortal.cpp
        src/ColorSchemeClient.cpp
        src/PortalTypes.cpp
        include/pane/portal/SettingsPortal.hpp
        include/pane/portal/ColorSchemeClient.hpp
        include/pane/portal/PortalTypes.hpp
    )
    target_compile_definitions(pane-portal-settings-test PRIVATE QT_NO_KEYWORDS)
    target_include_directories(pane-portal-settings-test PRIVATE include)
    target_link_libraries(pane-portal-settings-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-portal-settings COMMAND pane-portal-settings-test)

    qt_add_executable(pane-portal-consent-dialog-test
        tests/ConsentDialogTestMain.cpp
    )
    target_sources(pane-portal-consent-dialog-test PRIVATE $<TARGET_OBJECTS:pane-input>)
    target_link_libraries(pane-portal-consent-dialog-test PRIVATE Qt6::QuickTest Qt6::Quick)
    target_compile_definitions(pane-portal-consent-dialog-test PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    add_test(NAME pane-portal-consent-dialog
        COMMAND pane-portal-consent-dialog-test -platform offscreen)
    set_tests_properties(pane-portal-consent-dialog PROPERTIES
        ENVIRONMENT "QT_QUICK_BACKEND=software")
endif()
