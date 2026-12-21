# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)

# C: wayland-scanner protocol code built by pane-lockscreen.
project(PaneCompositor VERSION 0.1.0 LANGUAGES C CXX)

# Keep the shell next to the compositor for ShellProcess's sibling lookup.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
include(CTest)

option(PANE_BUILD_COMPOSITOR "Build the wlroots compositor" ON)
option(PANE_BUILD_SHELL "Build the Qt Quick Pane Shell" ON)
option(PANE_BUILD_SETTINGS_DAEMON "Build the Pane settings daemon" ON)
option(PANE_BUILD_SETTINGS_APPLICATION "Build the Pane settings application" ON)
option(PANE_BUILD_POLKIT_AGENT "Build the Pane polkit authentication agent" ON)
option(PANE_BUILD_LOCKSCREEN "Build the Pane lock screen" ON)
option(PANE_BUILD_OSK "Build the Pane on-screen keyboard" ON)

if(PANE_BUILD_COMPOSITOR)
    add_subdirectory(compositor)
endif()

if(PANE_BUILD_SHELL)
    add_subdirectory(shell)
endif()

if(PANE_BUILD_LOCKSCREEN)
    add_subdirectory(lockscreen)
endif()

if(PANE_BUILD_SETTINGS_DAEMON)
    add_subdirectory(settings-daemon)
endif()

if(PANE_BUILD_SETTINGS_APPLICATION)
    add_subdirectory(settings-application)
endif()

if(PANE_BUILD_POLKIT_AGENT)
    add_subdirectory(polkit-agent)
endif()

if(PANE_BUILD_OSK)
    add_subdirectory(osk)
endif()
