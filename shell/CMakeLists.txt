cmake_minimum_required(VERSION 3.24)

project(PaneShell VERSION 0.1.0 LANGUAGES C CXX)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_program(BLUEPRINT_COMPILER blueprint-compiler REQUIRED)
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)

pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
pkg_check_modules(GTK4_LAYER_SHELL REQUIRED IMPORTED_TARGET gtk4-layer-shell-0)

set(BLUEPRINT_NAMES
    top-bar
    clock-widget
    launcher-panel
    control-panel
)
set(GENERATED_UI_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/ui")
file(MAKE_DIRECTORY "${GENERATED_UI_DIR}")

set(GENERATED_UI_FILES)
foreach(name IN LISTS BLUEPRINT_NAMES)
    set(input "${CMAKE_CURRENT_SOURCE_DIR}/ui/${name}.blp")
    set(output "${GENERATED_UI_DIR}/${name}.ui")
    add_custom_command(
        OUTPUT "${output}"
        COMMAND "${BLUEPRINT_COMPILER}" compile --output "${output}" "${input}"
        DEPENDS "${input}"
        COMMENT "Compiling ${name}.blp"
        VERBATIM
    )
    list(APPEND GENERATED_UI_FILES "${output}")
endforeach()

set(RESOURCE_C "${CMAKE_CURRENT_BINARY_DIR}/generated/pane-shell-resources.c")
add_custom_command(
    OUTPUT "${RESOURCE_C}"
    COMMAND "${GLIB_COMPILE_RESOURCES}"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/pane-shell.gresource.xml"
        --target=${RESOURCE_C}
        --generate-source
        --sourcedir=${GENERATED_UI_DIR}
        --sourcedir=${CMAKE_CURRENT_SOURCE_DIR}/resources
    DEPENDS
        ${GENERATED_UI_FILES}
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/pane-shell.gresource.xml"
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/style.css"
    COMMENT "Generating Pane Shell resources"
    VERBATIM
)
set_source_files_properties("${RESOURCE_C}" PROPERTIES GENERATED TRUE)

add_executable(pane-shell
    src/main.cpp
    src/ShellApplication.cpp
    src/TopBar.cpp
    src/ClockWidget.cpp
    src/LauncherPanel.cpp
    src/ControlPanel.cpp
    "${RESOURCE_C}"
)

target_compile_features(pane-shell PRIVATE cxx_std_20)
set_target_properties(pane-shell PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
target_include_directories(pane-shell PRIVATE include)
target_compile_options(pane-shell PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic;-Wshadow;-Wconversion>
)
# gtk4-layer-shell must precede GTK/Wayland libraries in the final link line.
target_link_libraries(pane-shell PRIVATE
    PkgConfig::GTK4_LAYER_SHELL
    PkgConfig::GTKMM
)

add_custom_target(pane-shell-ui-lint
    COMMAND "${BLUEPRINT_COMPILER}" lint
        "${CMAKE_CURRENT_SOURCE_DIR}/ui/top-bar.blp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui/clock-widget.blp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui/launcher-panel.blp"
        "${CMAKE_CURRENT_SOURCE_DIR}/ui/control-panel.blp"
    COMMENT "Linting Pane Shell Blueprint files"
    VERBATIM
)

install(TARGETS pane-shell RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
