cmake_minimum_required(VERSION 3.24)

project(PaneCompositor VERSION 0.1.0 LANGUAGES CXX)

# Keep the shell next to the compositor for ShellProcess's sibling lookup.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
include(CTest)

option(PANE_BUILD_COMPOSITOR "Build the wlroots compositor" ON)
option(PANE_BUILD_SHELL "Build the Qt Quick Pane Shell" ON)

if(PANE_BUILD_COMPOSITOR)
    add_subdirectory(compositor)
endif()

if(PANE_BUILD_SHELL)
    add_subdirectory(shell)
endif()
