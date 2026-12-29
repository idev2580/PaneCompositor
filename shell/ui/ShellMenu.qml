// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import QtQuick.Controls

Menu {
    padding: Theme.menuPadding
    background: ShellSurface { implicitWidth: 200 }
    delegate: ShellMenuItem {}
}
