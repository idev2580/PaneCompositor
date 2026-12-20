import QtQuick
import org.kde.kirigami as Kirigami

// Settings window. Kirigami's page row holds two columns: the category
// list (column 0) and the selected category's page (column 1, the
// placeholder until a category is chosen). Wide windows show both
// columns, narrow windows show one at a time and the category page
// shows a back button.
Kirigami.ApplicationWindow {
    id: root

    required property var displayClient
    required property var inputClient
    required property var shellClient
    required property var shortcutClient

    width: 960
    height: 640
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: qsTr("Settings")

    // PageRow.wideMode is width >= defaultColumnWidth * 2, so 360 keeps
    // the 720 px narrow/wide breakpoint.
    pageStack.defaultColumnWidth: 360
    // Category pages draw their own text back button (DetailTitle.qml).
    pageStack.globalToolBar.showNavigationButtons: Kirigami.ApplicationHeaderStyle.NoNavigationButtons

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

    Component.onCompleted: rebuildPages()

    function categoryPage(id) {
        if (id === "display")
            return displayPage
        if (id === "inputs")
            return inputsPage
        if (id === "shell")
            return shellPage
        if (id === "shortcuts")
            return shortcutsPage
        return placeholderPage
    }

    function rebuildPages() {
        pageStack.clear()
        if (!displayClient.available) {
            pageStack.push(noDaemonPage)
            return
        }
        pageStack.push(sidebarPage)
        pageStack.push(categoryPage(currentCategory))
        if (isNarrow && currentCategory === "")
            pageStack.currentIndex = 0
    }

    function selectCategory(id) {
        currentCategory = id
        // Replace column 1 so the list column always stays.
        pageStack.currentIndex = pageStack.depth - 1
        pageStack.replace(categoryPage(id))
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
        id: shortcutsPage

        ShortcutsDetail {
            showBack: root.detailOpen
            onBackClicked: root.pageStack.goBack()
            objectName: "shortcutsPage"
            shortcutClient: root.shortcutClient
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
