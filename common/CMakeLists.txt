# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Every UI needs the startup registration, even in a build without pane-shell.
# Include objects directly so an archive linker cannot discard the initializer.
add_library(pane-input OBJECT ClickArea.cpp ClickAreaWindow.hpp ButtonHint.cpp)
target_compile_features(pane-input PRIVATE cxx_std_20)
target_link_libraries(pane-input PRIVATE Qt6::Quick)

if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    qt_add_executable(pane-click-area-test tests/ClickAreaTest.cpp)
    target_link_libraries(pane-click-area-test PRIVATE pane-input Qt6::Test Qt6::Quick)
    add_test(NAME pane-click-area COMMAND pane-click-area-test)
    qt_add_executable(pane-button-hint-test tests/HintTest.cpp)
    target_link_libraries(pane-button-hint-test PRIVATE pane-input Qt6::Test Qt6::Quick)
    add_test(NAME pane-button-hint COMMAND pane-button-hint-test)
    set_tests_properties(pane-click-area pane-button-hint PROPERTIES ENVIRONMENT
        "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_QUICK_CONTROLS_STYLE=Basic")
endif()
