# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
cmake_minimum_required(VERSION 3.24)

project(PaneSettingsApplication VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 DBus)
# UI components (docs/design/SettingsAppKirigami.md S1). Used from QML only;
# 6.16 adds ColumnView.interactiveResizeEnabled for the resizable sidebar.
find_package(KF6Kirigami 6.16 REQUIRED)
qt_standard_project_setup(REQUIRES 6.8)
if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
endif()
if(NOT TARGET pane-input)
    add_subdirectory(../common pane-input)
endif()

qt_add_executable(pane-settings
    ../common/PowerProfiles.cpp ../common/PowerProfiles.hpp
    src/main.cpp
    src/DisplaySettingsClient.cpp
    src/InputSettingsClient.cpp
    src/ShellSettingsClient.cpp
    src/ShortcutSettingsClient.cpp
    src/DaemonObject.cpp
    include/pane/settings/DaemonObject.hpp
    include/pane/settings/ShortcutSettingsClient.hpp
    src/PowerSettingsClient.cpp
    include/pane/settings/PowerSettingsClient.hpp
    src/LockSettingsClient.cpp
    include/pane/settings/DisplaySettingsClient.hpp
    include/pane/settings/InputSettingsClient.hpp
    include/pane/settings/ShellSettingsClient.hpp
    include/pane/settings/LockSettingsClient.hpp
)
# The shell's colour scheme (ui/Theme.qml links to shell/ui/Theme.qml).
set_source_files_properties(ui/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(pane-settings
    URI PaneSettings
    NO_IMPORT_SCAN
    QML_FILES ui/Main.qml ui/SettingsSidebar.qml ui/PlaceholderPage.qml
              ui/SettingsSwitch.qml ui/SettingsSpinBox.qml ui/SettingsHint.qml
              ui/DetailTitle.qml ui/DisplayDetail.qml ui/NoDaemonPage.qml
              ui/MonitorCanvas.qml ui/MonitorForm.qml
              ui/InputsDetail.qml ui/ShellDetail.qml
              ui/ShortcutsDetail.qml
              ui/DefaultApplicationsDetail.qml ui/ApplicationPicker.qml
              ui/NetworkDetail.qml ui/ConnectionEditor.qml ui/IpSettings.qml
              ui/BluetoothDetail.qml ui/SoundDetail.qml ui/SoundDeviceList.qml
              ui/BrightnessDetail.qml
              ui/PowerDetail.qml
              ui/LockDetail.qml ui/Theme.qml
              ui/ShellSurface.qml
              ui/ShellButtonBackground.qml
              ui/ShellButton.qml
              ui/ShellToolButton.qml
              ui/ShellItemDelegate.qml
              ui/ShellFieldBackground.qml
              ui/ShellComboBox.qml
    RESOURCES ui/icons/pin-set.svg ui/icons/pin-change.svg ui/icons/pin-remove.svg
              ui/icons/dialog-ok.svg ui/icons/dialog-cancel.svg
)
include("${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/PaneIcons.cmake")
pane_add_icons(pane-settings)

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
target_include_directories(pane-settings PRIVATE include ../common)
target_sources(pane-settings PRIVATE $<TARGET_OBJECTS:pane-input>)
target_link_libraries(pane-settings PRIVATE Qt6::Quick Qt6::QuickControls2 Qt6::DBus)

install(FILES ../packaging/pane-settings.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(TARGETS pane-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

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

    qt_add_executable(pane-settings-shell-client-test
        tests/ShellSettingsClientTest.cpp
        src/ShellSettingsClient.cpp
        include/pane/settings/ShellSettingsClient.hpp
    )
    target_include_directories(pane-settings-shell-client-test PRIVATE include)
    target_link_libraries(pane-settings-shell-client-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-settings-shell-client COMMAND pane-settings-shell-client-test)

    qt_add_executable(pane-settings-daemon-object-test
        tests/DaemonObjectTest.cpp
        src/DaemonObject.cpp
        include/pane/settings/DaemonObject.hpp
    )
    target_include_directories(pane-settings-daemon-object-test PRIVATE include)
    target_link_libraries(pane-settings-daemon-object-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-settings-daemon-object COMMAND pane-settings-daemon-object-test)
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(DBUS_RUN_SESSION)
        qt_add_executable(pane-power-profiles-test tests/PowerProfilesTest.cpp
            ../common/PowerProfiles.cpp ../common/PowerProfiles.hpp)
        target_include_directories(pane-power-profiles-test PRIVATE ../common)
        target_link_libraries(pane-power-profiles-test PRIVATE Qt6::Test Qt6::DBus)
        add_test(NAME pane-power-profiles COMMAND ${DBUS_RUN_SESSION} --
            ${CMAKE_COMMAND} -E env PANE_PRIVATE_BUS=1 $<TARGET_FILE:pane-power-profiles-test>)
    endif()
    qt_add_executable(pane-settings-power-client-test
        tests/PowerSettingsClientTest.cpp
        src/PowerSettingsClient.cpp
        include/pane/settings/PowerSettingsClient.hpp
    )
    target_include_directories(pane-settings-power-client-test PRIVATE include)
    target_link_libraries(pane-settings-power-client-test PRIVATE Qt6::Test Qt6::DBus)
    add_test(NAME pane-settings-power-client COMMAND pane-settings-power-client-test)

    find_package(Qt6 6.8 REQUIRED COMPONENTS QuickTest)
    qt_add_executable(pane-settings-navigation-test tests/main.cpp)
    target_sources(pane-settings-navigation-test PRIVATE $<TARGET_OBJECTS:pane-input>)
    target_link_libraries(pane-settings-navigation-test PRIVATE Qt6::QuickTest Qt6::Quick)
    pane_add_icons(pane-settings-navigation-test)
    target_compile_definitions(pane-settings-navigation-test PRIVATE
        QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    add_test(NAME pane-settings-navigation
        COMMAND pane-settings-navigation-test -platform offscreen)
    # Full hover and hold coverage took ~1758 s in separate runs. Allow
    # for slower machines without shortening delays or dropping cases.
    set_tests_properties(pane-settings-navigation PROPERTIES
        TIMEOUT 3600
        ENVIRONMENT "QT_QUICK_BACKEND=software")
endif()
