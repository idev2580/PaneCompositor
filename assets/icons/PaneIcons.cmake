# Button icons shared by the shell and the settings application, served at
# qrc:/pane/icons/<name>.svg. Breeze icons (LGPL, see COPYING-ICONS).
set(PANE_ICON_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(PANE_ICON_FILES
    configure.svg dialog-cancel.svg dialog-ok-apply.svg dialog-ok.svg document-edit.svg
    edit-clear-all.svg edit-delete-remove.svg edit-rename.svg go-next.svg go-previous.svg
    list-add.svg network-bluetooth.svg network-connect.svg network-disconnect.svg
    network-wireless-0.svg network-wireless-20.svg network-wireless-40.svg
    network-wireless-60.svg network-wireless-80.svg network-wireless-100.svg
    network-wireless-0-locked.svg network-wireless-20-locked.svg network-wireless-40-locked.svg
    network-wireless-60-locked.svg network-wireless-80-locked.svg network-wireless-100-locked.svg
    network-wireless-off.svg network-wireless-on.svg security-high.svg security-low.svg
    view-hidden.svg view-refresh.svg view-visible.svg window-close.svg)
function(pane_add_icons target)
    set(files)
    foreach(name IN LISTS PANE_ICON_FILES)
        list(APPEND files "${PANE_ICON_DIR}/${name}")
    endforeach()
    qt_add_resources(${target} "${target}-icons" PREFIX "/pane/icons" BASE "${PANE_ICON_DIR}" FILES ${files})
endfunction()
