// SPDX-FileCopyrightText: 2026 idev2580
// SPDX-License-Identifier: LicenseRef-MITNC-1.0
import QtQuick
import Pane.Input 1.0
import org.kde.kirigami as Kirigami

// Settings window. Kirigami's page row holds two columns: the category
// list (column 0) and the selected category's page (column 1, the
// placeholder until a category is chosen). Wide windows show both
// columns, narrow windows show one at a time and the category page
// shows a back button.
Kirigami.ApplicationWindow {
    id: root
    property var powerProfiles: null

    required property var displayClient
    required property var inputClient
    required property var shellClient
    required property var shortcutClient
    // DaemonObject instances for the Network, Bluetooth, Audio and
    // Brightness objects of the settings daemon.
    required property var applicationsObject
    required property var networkObject
    required property var bluetoothObject
    required property var audioObject
    required property var brightnessObject
    // Command line (main.cpp): category to open first, and on the Network
    // page a saved connection to edit or a Wi-Fi network to add. The
    // control panel opens the application this way.
    property string startPage: ""
    property string startConnection: ""
    property string startNewWifi: ""
    required property var powerClient
    required property var lockClient

    width: 960
    height: 640
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: qsTr("Settings")
    color: Theme.background
    footer: Item {
        implicitHeight: slot.implicitHeight + 4
        HintSlot {
            id: slot
            objectName: "settingsHintSlot"
            anchors.bottom: parent.bottom
            width: parent.width
            blocked: root.pageStack.columnView.moving
        }
    }

    // PageRow.wideMode is width >= defaultColumnWidth * 2, so 360 keeps
    // the 720 px narrow/wide breakpoint.
    pageStack.defaultColumnWidth: 360
    // Category pages draw their own back icon (DetailTitle.qml).
    pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.NoNavigationButtons

    // Colour scheme shared with the shell (requirement 23): dark or light,
    // purple (default) or blue, as stored by the daemon.
    Binding {
        target: Theme
        property: "dark"
        value: root.shellClient.colorScheme !== "light"
    }
    Binding {
        target: Theme
        property: "mainColor"
        value: root.shellClient.mainColor === "blue" ? "blue" : "purple"
    }
    // Controls (Qt Quick Controls default style) draw from this palette.
    // Text roles per colour group: a bare palette.text binding writes every
    // group again on a theme change and would wipe out the disabled colour.
    palette.window: Theme.background
    palette.base: Theme.surface
    palette.alternateBase: Theme.surfaceHover
    palette.button: Theme.surface
    // Shades the default style draws borders, scroll bars, groove and
    // shadows with; left unset they would stay the system greys.
    palette.light: Theme.surfaceHover
    palette.midlight: Theme.surface
    // mid is also the scroll bar thumb and the unselected monitor outline
    // (MonitorCanvas.qml), so it must show on the background.
    palette.mid: Theme.textDisabled
    palette.dark: Theme.textSecondary
    palette.shadow: Theme.shadow
    palette.active.windowText: Theme.text
    palette.active.text: Theme.text
    palette.active.buttonText: Theme.text
    palette.inactive.windowText: Theme.text
    palette.inactive.text: Theme.text
    palette.inactive.buttonText: Theme.text
    palette.brightText: Theme.textOnAccent
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.textOnAccent
    palette.accent: Theme.accent
    palette.placeholderText: Theme.textSecondary
    palette.toolTipBase: Theme.background
    palette.toolTipText: Theme.text
    palette.link: Theme.accentText
    palette.disabled.windowText: Theme.textDisabled
    palette.disabled.text: Theme.textDisabled
    palette.disabled.buttonText: Theme.textDisabled

    // Kirigami draws pages, lists and headers from Kirigami.Theme, not from
    // the palette. A theme that does not inherit owns its colours and
    // passes local overrides on to every inheriting child; pages that set
    // their own colour set (ScrollablePage) own theirs too, so each page
    // gets the same overrides.
    function applyThemeColors(item) {
        if (!item)
            return
        const theme = item.Kirigami.Theme
        theme.inherit = false
        theme.backgroundColor = Qt.binding(() => Theme.background)
        theme.alternateBackgroundColor = Qt.binding(() => Theme.surface)
        theme.textColor = Qt.binding(() => Theme.text)
        theme.disabledTextColor = Qt.binding(() => Theme.textDisabled)
        theme.highlightColor = Qt.binding(() => Theme.accent)
        theme.highlightedTextColor = Qt.binding(() => Theme.textOnAccent)
        theme.hoverColor = Qt.binding(() => Theme.accentText)
        theme.focusColor = Qt.binding(() => Theme.focusRing)
        theme.activeTextColor = Qt.binding(() => Theme.accentText)
        theme.activeBackgroundColor = Qt.binding(() => Theme.surfaceHover)
        theme.linkColor = Qt.binding(() => Theme.accentText)
        // Do not set visitedLinkColor: Kirigami's PlatformTheme writes custom
        // visitedLinkColor into textColor, which turns every Heading and
        // FormLayout label into accentText.
        theme.negativeTextColor = Qt.binding(() => Theme.error)
    }
    function applyThemeToPages() {
        // The window's own content item too, for anything outside the
        // page row that draws with Kirigami.Theme.
        applyThemeColors(root.contentItem)
        applyThemeColors(pageStack)
        for (let i = 0; i < pageStack.depth; ++i) {
            const page = pageStack.get(i)
            applyThemeColors(page)
            if (page) {
                applyThemeColors(page.header)
                applyThemeColors(page.globalToolBarItem)
            }
        }
    }

    readonly property bool isNarrow: !pageStack.wideMode
    // Empty means no category selected (shows the placeholder).
    property string currentCategory: ""
    // Narrow mode: true while the category page is shown instead of the list.
    readonly property bool detailOpen: isNarrow && pageStack.depth > 1 && pageStack.currentIndex > 0

    // Wide mode lets the list column be resized by dragging the column
    // separator; that needs DynamicColumns (PageRow's default is FixedColumns).
    Binding {
        target: root.pageStack.columnView
        property: "columnResizeMode"
        value: root.pageStack.wideMode ? Kirigami.ColumnView.DynamicColumns : Kirigami.ColumnView.SingleColumn
    }

    onIsNarrowChanged: {
        if (isNarrow && displayClient.available)
            pageStack.currentIndex = 0
    }

    Connections {
        target: root.displayClient

        function onAvailableChanged() {
            root.rebuildPages()
        }
    }

    Component.onCompleted: {
        if (startPage !== "")
            currentCategory = startPage
        rebuildPages()
    }

    function categoryPage(id) {
        if (id === "display")
            return displayPage
        if (id === "inputs")
            return inputsPage
        if (id === "shell")
            return shellPage
        if (id === "default-apps")
            return applicationsPage
        if (id === "shortcuts")
            return shortcutsPage
        if (id === "network")
            return networkPage
        if (id === "bluetooth")
            return bluetoothPage
        if (id === "sound")
            return soundPage
        if (id === "brightness")
            return brightnessPage
        if (id === "power")
            return powerPage
        if (id === "lock")
            return lockPage
        return placeholderPage
    }

    function rebuildPages() {
        slot.dismiss()
        pageStack.clear()
        if (!displayClient.available) {
            pageStack.push(noDaemonPage)
            applyThemeToPages()
            return
        }
        pageStack.push(sidebarPage)
        pageStack.push(categoryPage(currentCategory))
        applyThemeToPages()
        if (isNarrow && currentCategory === "")
            pageStack.currentIndex = 0
    }

    function selectCategory(id) {
        slot.dismiss()
        currentCategory = id
        // Replace column 1 so the list column always stays.
        pageStack.currentIndex = pageStack.depth - 1
        pageStack.replace(categoryPage(id))
        applyThemeToPages()
    }

    Component {
        id: sidebarPage

        SettingsSidebar {
            objectName: "sidebarPage"
            currentCategory: root.currentCategory
            onSelected: function (id) { root.selectCategory(id) }
        }
    }

    Component {
        id: placeholderPage

        PlaceholderPage {
            objectName: "placeholderPage"
        }
    }

    Component {
        id: displayPage

        DisplayDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "displayPage"
            displayClient: root.displayClient
        }
    }

    Component {
        id: inputsPage

        InputsDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "inputsPage"
            inputClient: root.inputClient
        }
    }

    Component {
        id: shellPage

        ShellDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "shellPage"
            shellClient: root.shellClient
        }
    }

    Component {
        id: applicationsPage

        DefaultApplicationsDetail {
            objectName: "applicationsPage"
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            service: root.applicationsObject
        }
    }

    Component {
        id: shortcutsPage

        ShortcutsDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "shortcutsPage"
            shortcutClient: root.shortcutClient
        }
    }

    Component {
        id: networkPage

        NetworkDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "networkPage"
            network: root.networkObject
            Component.onCompleted: {
                // Only the first time the page opens.
                reload()
                if (root.startConnection !== "" && connections.some(each => each.uuid === root.startConnection))
                    edit(root.startConnection)
                else if (root.startNewWifi !== "")
                    // The panel sends here the networks it cannot set up:
                    // enterprise ones.
                    add(networks.find(each => each.ssid === root.startNewWifi)
                        || {ssid: root.startNewWifi, secured: true, needsPassword: false, passwordKind: "", enterprise: true})
                root.startConnection = ""
                root.startNewWifi = ""
            }
        }
    }

    Component {
        id: bluetoothPage

        BluetoothDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "bluetoothPage"
            bluetooth: root.bluetoothObject
        }
    }

    Component {
        id: soundPage

        SoundDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "soundPage"
            audio: root.audioObject
        }
    }

    Component {
        id: brightnessPage

        BrightnessDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "brightnessPage"
            brightness: root.brightnessObject
        }
    }

    Component {
        id: powerPage

        PowerDetail {
            powerProfiles: root.powerProfiles
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "powerPage"
            powerClient: root.powerClient
        }
    }

    Component {
        id: lockPage

        LockDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "lockPage"
            lockClient: root.lockClient
        }
    }

    Component {
        id: noDaemonPage

        NoDaemonPage {
            objectName: "noDaemonPage"
            displayClient: root.displayClient
        }
    }
}
