// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

Rectangle {
    implicitWidth: 200
    implicitHeight: 40
    radius: Theme.controlRadius
    color: Theme.buttonColor(false, parent.hovered)
    border.color: parent.activeFocus ? Theme.focusRing : Theme.border
}
