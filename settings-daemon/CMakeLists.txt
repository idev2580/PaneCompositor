cmake_minimum_required(VERSION 3.24)

project(PaneSettingsDaemon VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(pane-settings-daemon
    src/main.cpp
    src/Daemon.cpp
    src/DisplayService.cpp
    src/CompositorClient.cpp
    src/SensorMonitor.cpp
    src/SettingsStore.cpp
    src/MonitorId.cpp
    src/RotationOffset.cpp
    src/TouchRestore.cpp
    src/InputClient.cpp
    src/InputService.cpp
    src/ShellService.cpp
    include/pane/daemon/Daemon.hpp
    include/pane/daemon/DisplayService.hpp
    include/pane/daemon/CompositorClient.hpp
    include/pane/daemon/SensorMonitor.hpp
    include/pane/daemon/SettingsStore.hpp
    include/pane/daemon/MonitorId.hpp
    include/pane/daemon/RotationOffset.hpp
    include/pane/daemon/TouchRestore.hpp
    include/pane/daemon/InputClient.hpp
    include/pane/daemon/InputService.hpp
    include/pane/daemon/ShellService.hpp
)

target_compile_features(pane-settings-daemon PRIVATE cxx_std_20)
set_target_properties(pane-settings-daemon PROPERTIES
    CXX_EXTENSIONS OFF
    CXX_STANDARD_REQUIRED ON
)
target_compile_options(pane-settings-daemon PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
)
target_include_directories(pane-settings-daemon PRIVATE include)
target_link_libraries(pane-settings-daemon PRIVATE Qt6::Core Qt6::DBus)

install(TARGETS pane-settings-daemon RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(pane-settings-store-test
        tests/SettingsStoreTest.cpp
        src/SettingsStore.cpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-settings-store-test PRIVATE include)
    target_link_libraries(pane-settings-store-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-settings-store COMMAND pane-settings-store-test)

    qt_add_executable(pane-sensor-mapping-test
        tests/SensorMappingTest.cpp
        src/SensorMonitor.cpp
        include/pane/daemon/SensorMonitor.hpp
    )
    target_include_directories(pane-sensor-mapping-test PRIVATE include)
    target_link_libraries(pane-sensor-mapping-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-sensor-mapping COMMAND pane-sensor-mapping-test)

    qt_add_executable(pane-monitor-id-test
        tests/MonitorIdTest.cpp
        src/MonitorId.cpp
        include/pane/daemon/MonitorId.hpp
    )
    target_include_directories(pane-monitor-id-test PRIVATE include)
    target_link_libraries(pane-monitor-id-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-monitor-id COMMAND pane-monitor-id-test)

    qt_add_executable(pane-rotation-offset-test
        tests/RotationOffsetTest.cpp
        src/RotationOffset.cpp
        include/pane/daemon/RotationOffset.hpp
    )
    target_include_directories(pane-rotation-offset-test PRIVATE include)
    target_link_libraries(pane-rotation-offset-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-rotation-offset COMMAND pane-rotation-offset-test)

    qt_add_executable(pane-touch-restore-test
        tests/TouchRestoreTest.cpp
        src/TouchRestore.cpp
        include/pane/daemon/TouchRestore.hpp
    )
    target_include_directories(pane-touch-restore-test PRIVATE include)
    target_link_libraries(pane-touch-restore-test PRIVATE Qt6::Test Qt6::Core)
    add_test(NAME pane-touch-restore COMMAND pane-touch-restore-test)

    qt_add_executable(pane-shell-service-test
        tests/ShellServiceTest.cpp
        src/ShellService.cpp
        src/SettingsStore.cpp
        include/pane/daemon/ShellService.hpp
        include/pane/daemon/SettingsStore.hpp
    )
    target_include_directories(pane-shell-service-test PRIVATE include)
    target_link_libraries(pane-shell-service-test PRIVATE Qt6::Test Qt6::Core Qt6::DBus)
    add_test(NAME pane-shell-service COMMAND pane-shell-service-test)
endif()
