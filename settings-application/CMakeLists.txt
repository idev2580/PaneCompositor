cmake_minimum_required(VERSION 3.24)

project(PaneSettingsApplication VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 DBus)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(pane-settings
    src/main.cpp
    src/DisplaySettingsClient.cpp
    include/pane/settings/DisplaySettingsClient.hpp
)
qt_add_qml_module(pane-settings
    URI PaneSettings
    NO_IMPORT_SCAN
    QML_FILES ui/Main.qml ui/DisplayPanel.qml ui/MonitorCanvas.qml
              ui/MonitorForm.qml
)

target_compile_features(pane-settings PRIVATE cxx_std_20)
set_target_properties(pane-settings PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
)
target_compile_options(pane-settings PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
)
target_include_directories(pane-settings PRIVATE include)
target_link_libraries(pane-settings PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::DBus)

install(TARGETS pane-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(pane-settings-client-test
        tests/DisplaySettingsClientTest.cpp
        src/DisplaySettingsClient.cpp
        include/pane/settings/DisplaySettingsClient.hpp
    )
    target_include_directories(pane-settings-client-test PRIVATE include)
    target_link_libraries(pane-settings-client-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-settings-client COMMAND pane-settings-client-test)
endif()
