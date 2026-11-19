import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root

    required property var displayClient
    required property var inputClient
    required property var shellClient

    width: 960
    height: 640
    minimumWidth: 320
    minimumHeight: 480
    visible: true
    title: qsTr("Settings")

    readonly property bool isNarrow: width < 720
    // Empty means no category selected (shows the placeholder in wide mode).
    property string currentCategory: ""
    // Narrow-mode navigation: false shows the list, true the detail page.
    property bool detailOpen: false

    onIsNarrowChanged: {
        if (isNarrow)
            detailOpen = false
    }

    function selectCategory(id) {
        currentCategory = id
        if (isNarrow)
            detailOpen = true
    }

    function goBack() {
        detailOpen = false
    }

    NoDaemonPage {
        objectName: "noDaemonPage"
        anchors.fill: parent
        visible: !displayClient.available
        displayClient: root.displayClient
    }

    OverviewPage {
        id: overview

        objectName: "overviewPage"
        anchors.fill: parent
        visible: displayClient.available
        displayClient: root.displayClient
        inputClient: root.inputClient
        shellClient: root.shellClient
        isNarrow: root.isNarrow
        currentCategory: root.currentCategory
        detailOpen: root.detailOpen
        onCategorySelected: function (id) { root.selectCategory(id) }
        onBackRequested: root.goBack()
    }
}
