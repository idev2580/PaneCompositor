// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import org.kde.kirigami as Kirigami

// Column 1 before any category is chosen.
Kirigami.Page {
    Kirigami.PlaceholderMessage {
        objectName: "detailPlaceholder"
        anchors.centerIn: parent
        width: parent.width - Kirigami.Units.gridUnit * 4
        text: qsTr("Select a category from the list")
    }
}
