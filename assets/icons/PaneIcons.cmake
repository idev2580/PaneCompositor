# SPDX-FileCopyrightText: 2026 idev2580
# SPDX-License-Identifier: LicenseRef-MITNC-1.0
# Button icons shared by the shell and the settings application, served at
# qrc:/pane/icons/<name>.svg. Material Symbols (Google, Apache License 2.0,
# see LICENSE), outlined style, 24 px, files named as in Material Symbols.
set(PANE_ICON_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(PANE_ICON_FILES
    add.svg arrow_back.svg bedtime.svg bluetooth.svg cancel.svg check.svg chevron_right.svg
    cleaning_services.svg close.svg delete.svg drive_file_rename_outline.svg edit.svg keyboard.svg lan.svg
    link.svg link_off.svg lock.svg logout.svg network_wifi_1_bar.svg network_wifi_2_bar.svg
    network_wifi_3_bar.svg power_settings_new.svg refresh.svg restart_alt.svg settings.svg
    signal_wifi_0_bar.svg signal_wifi_4_bar.svg visibility.svg visibility_off.svg wifi.svg wifi_off.svg)
function(pane_add_icons target)
    set(files)
    foreach(name IN LISTS PANE_ICON_FILES)
        list(APPEND files "${PANE_ICON_DIR}/${name}")
    endforeach()
    qt_add_resources(${target} "${target}-icons" PREFIX "/pane/icons" BASE "${PANE_ICON_DIR}" FILES ${files})
endfunction()
