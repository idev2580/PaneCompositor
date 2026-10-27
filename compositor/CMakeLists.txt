cmake_minimum_required(VERSION 3.24)

project(PaneCompositor VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)

pkg_check_modules(WLROOTS REQUIRED IMPORTED_TARGET wlroots-0.20)
pkg_check_modules(WAYLAND_SERVER REQUIRED IMPORTED_TARGET wayland-server)
pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)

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
        wlr/types/wlr_layer_shell_v1.h)
    get_filename_component(header_dir "${header}" DIRECTORY)
    file(MAKE_DIRECTORY "${WLROOTS_CXX_COMPAT_DIR}/${header_dir}")
    file(READ "${WLROOTS_HEADER_ROOT}/${header}" header_contents)
    string(REGEX REPLACE "\\[static ([0-9]+)\\]" "[\\1]"
        header_contents "${header_contents}")
    string(REPLACE "char *namespace;" "char *namespace_;"
        header_contents "${header_contents}")
    file(WRITE "${WLROOTS_CXX_COMPAT_DIR}/${header}" "${header_contents}")
endforeach()

add_executable(pane-compositor
    src/main.cpp
    src/Server.cpp
    src/Output.cpp
    src/View.cpp
    src/Cursor.cpp
    src/Pointer.cpp
    src/Keyboard.cpp
    src/LayerSurface.cpp
    src/ShellProcess.cpp
    src/Placement.cpp
)

target_compile_features(pane-compositor PRIVATE cxx_std_20)
set_target_properties(pane-compositor PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)
target_compile_definitions(pane-compositor PRIVATE WLR_USE_UNSTABLE)
target_compile_options(pane-compositor PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
)
target_include_directories(pane-compositor SYSTEM BEFORE PRIVATE
    "${WLROOTS_CXX_COMPAT_DIR}"
)
target_include_directories(pane-compositor PRIVATE include)
target_link_libraries(pane-compositor PRIVATE
    PkgConfig::WLROOTS
    PkgConfig::WAYLAND_SERVER
    PkgConfig::XKBCOMMON
)

install(TARGETS pane-compositor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

include(CTest)
if(BUILD_TESTING)
    add_executable(test-placement
        tests/test_placement.cpp
        src/Placement.cpp
    )
    target_compile_features(test-placement PRIVATE cxx_std_20)
    set_target_properties(test-placement PROPERTIES
        CXX_EXTENSIONS OFF
        CXX_STANDARD_REQUIRED ON
    )
    target_compile_definitions(test-placement PRIVATE WLR_USE_UNSTABLE)
    target_compile_options(test-placement PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
    )
    target_include_directories(test-placement SYSTEM BEFORE PRIVATE
        "${WLROOTS_CXX_COMPAT_DIR}"
    )
    target_include_directories(test-placement PRIVATE include)
    target_link_libraries(test-placement PRIVATE PkgConfig::WLROOTS)
    add_test(NAME placement COMMAND test-placement)
endif()
