cmake_minimum_required(VERSION 3.24)

project(PaneCompositor VERSION 0.1.0 LANGUAGES C CXX)

enable_testing()

option(PANE_BUILD_COMPOSITOR "Build the wlroots compositor" ON)
option(PANE_BUILD_SHELL "Build the GTK Pane Shell" ON)

if(PANE_BUILD_COMPOSITOR)
    add_subdirectory(compositor)
endif()

if(PANE_BUILD_SHELL)
    add_subdirectory(shell)
endif()
