cmake_minimum_required(VERSION 3.24)
project(PaneShell VERSION 0.1.0 LANGUAGES CXX)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
find_package(LayerShellQt 6 REQUIRED)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)
qt_standard_project_setup(REQUIRES 6.8)
qt_add_executable(pane-shell
    src/main.cpp src/ShellApplication.cpp src/ApplicationModel.cpp src/LayerSurface.cpp
    include/pane/shell/ApplicationModel.hpp
)
qt_add_qml_module(pane-shell
    URI PaneShell
    NO_IMPORT_SCAN
    QML_FILES ui/Main.qml ui/TopBar.qml ui/ClockWidget.qml
              ui/LauncherPanel.qml ui/ControlPanel.qml ui/PanelWindow.qml
)
target_compile_definitions(pane-shell PRIVATE QT_NO_KEYWORDS)
target_compile_features(pane-shell PRIVATE cxx_std_20)
set_target_properties(pane-shell PROPERTIES CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_compile_options(pane-shell PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
target_include_directories(pane-shell PRIVATE include)
target_link_libraries(pane-shell PRIVATE Qt6::Quick Qt6::QuickControls2
    LayerShellQt::Interface PkgConfig::GIO)
install(TARGETS pane-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS QuickTest Test)
    qt_add_executable(pane-shell-ui-test tests/main.cpp)
    target_link_libraries(pane-shell-ui-test PRIVATE Qt6::QuickTest)
    target_compile_definitions(pane-shell-ui-test PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    qt_add_executable(pane-shell-model-test tests/ApplicationModelTest.cpp
        src/ApplicationModel.cpp include/pane/shell/ApplicationModel.hpp)
    target_include_directories(pane-shell-model-test PRIVATE include)
    target_compile_definitions(pane-shell-model-test PRIVATE QT_NO_KEYWORDS)
    target_link_libraries(pane-shell-model-test PRIVATE Qt6::Test PkgConfig::GIO)
    add_test(NAME pane-shell-model COMMAND pane-shell-model-test)
    add_test(NAME pane-shell-ui COMMAND pane-shell-ui-test -platform offscreen)
    set_tests_properties(pane-shell-ui PROPERTIES ENVIRONMENT "QT_QUICK_BACKEND=software")
endif()
