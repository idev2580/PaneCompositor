# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)
project(PanePolkitAgent VERSION 0.1.0 LANGUAGES CXX)
include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 DBus)
find_package(LayerShellQt 6 REQUIRED)
# polkit authentication agent API (docs/design/PolkitAgent.md P1).
find_package(PolkitQt6-1 REQUIRED)
qt_standard_project_setup(REQUIRES 6.8)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(NOT TARGET pane-input)
    add_subdirectory(../common pane-input)
endif()

qt_add_executable(pane-polkit-agent
    src/main.cpp
    src/AuthenticationListener.cpp
    src/AuthenticationRequest.cpp
    src/AuthenticationWindow.cpp
    src/IdentityLabel.cpp
    src/ColorSchemeClient.cpp
    include/pane/polkit/AuthenticationListener.hpp
    include/pane/polkit/AuthenticationRequest.hpp
    include/pane/polkit/AuthenticationWindow.hpp
    include/pane/polkit/IdentityLabel.hpp
    include/pane/polkit/ColorSchemeClient.hpp
)
# The shell's colour scheme (ui/Theme.qml links to shell/ui/Theme.qml).
set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pane-polkit-agent
    URI PanePolkitAgent
    NO_IMPORT_SCAN
    QML_FILES ui/AuthenticationDialog.qml ui/Theme.qml
)
target_compile_definitions(pane-polkit-agent PRIVATE QT_NO_KEYWORDS)
target_compile_features(pane-polkit-agent PRIVATE cxx_std_20)
set_target_properties(pane-polkit-agent PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(pane-polkit-agent PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_include_directories(pane-polkit-agent PRIVATE include)
target_sources(pane-polkit-agent PRIVATE $<TARGET_OBJECTS:pane-input>)
target_link_libraries(pane-polkit-agent PRIVATE Qt6::Quick Qt6::QuickControls2
    LayerShellQt::Interface PolkitQt6-1::Agent Qt6::DBus)
install(TARGETS pane-polkit-agent RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test QuickTest)
    qt_add_executable(pane-polkit-request-test tests/AuthenticationRequestTest.cpp
        src/AuthenticationRequest.cpp include/pane/polkit/AuthenticationRequest.hpp)
    target_include_directories(pane-polkit-request-test PRIVATE include)
    target_compile_definitions(pane-polkit-request-test PRIVATE QT_NO_KEYWORDS)
    target_compile_options(pane-polkit-request-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-polkit-request-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-polkit-request COMMAND pane-polkit-request-test)

    qt_add_executable(pane-polkit-identity-label-test tests/IdentityLabelTest.cpp
        src/IdentityLabel.cpp include/pane/polkit/IdentityLabel.hpp)
    target_include_directories(pane-polkit-identity-label-test PRIVATE include)
    target_compile_definitions(pane-polkit-identity-label-test PRIVATE QT_NO_KEYWORDS)
    target_compile_options(pane-polkit-identity-label-test PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    target_link_libraries(pane-polkit-identity-label-test PRIVATE Qt6::Test Qt6::Core PolkitQt6-1::Core)
    add_test(NAME pane-polkit-identity-label COMMAND pane-polkit-identity-label-test)

    qt_add_executable(pane-polkit-dialog-test tests/main.cpp)
    target_sources(pane-polkit-dialog-test PRIVATE $<TARGET_OBJECTS:pane-input>)
    target_link_libraries(pane-polkit-dialog-test PRIVATE Qt6::QuickTest Qt6::Quick)
    target_compile_definitions(pane-polkit-dialog-test PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    add_test(NAME pane-polkit-dialog COMMAND pane-polkit-dialog-test -platform offscreen)
    set_tests_properties(pane-polkit-dialog PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
endif()
