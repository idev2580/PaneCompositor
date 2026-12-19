pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: favorites
    objectName: "favoritesView"
    required property var applications
    required property var windows
    required property bool portrait
    // Grid geometry source: the stack height as if the clock were fully
    // expanded. The live height animates during tab switches; using the
    // reference keeps tiles from reflowing mid-animation.
    required property real referenceHeight
    signal launched()
    signal browseRequested()
    signal backgroundClicked()
    readonly property int tileSize: Math.max(76, Math.min(136, width / 2 - 16))
    readonly property int gap: 12
    readonly property real pageExtent: Math.max(1, (portrait ? referenceHeight : width) * 2 / 3)
    readonly property int columns: Math.max(1, Math.floor((portrait ? width : pageExtent - gap) / (tileSize + gap)))
    readonly property int rows: Math.max(1, Math.floor((portrait ? pageExtent - gap : referenceHeight) / (tileSize + gap)))
    readonly property int pageSize: columns * rows
    readonly property int pageCount: Math.ceil(applications.favorites.length / pageSize)
    property var dragApp: null
    property point dragPosition: Qt.point(0, 0)
    property int dropIndex: -1
    function tileX(index) {
        return (portrait ? 0 : Math.floor(index / pageSize) * pageExtent) + (index % columns) * (tileSize + gap)
    }
    function tileY(index) {
        return (portrait ? Math.floor(index / pageSize) * pageExtent : 0) + Math.floor((index % pageSize) / columns) * (tileSize + gap)
    }
    function updateTarget() {
        if (dragPosition.x < 0 || dragPosition.y < 0 || dragPosition.x > width || dragPosition.y > height) {
            dropIndex = -1
            return
        }
        const x = dragPosition.x + pages.contentX
        const y = dragPosition.y + pages.contentY
        const page = Math.min(pageCount - 1, Math.floor((portrait ? y : x) / pageExtent))
        const col = Math.max(0, Math.min(columns - 1, Math.floor((x - (portrait ? 0 : page * pageExtent)) / (tileSize + gap))))
        const row = Math.max(0, Math.min(rows - 1, Math.floor((y - (portrait ? page * pageExtent : 0)) / (tileSize + gap))))
        dropIndex = Math.min(applications.favorites.length - 1, page * pageSize + row * columns + col)
    }
    function cancelDrag() { dragApp = null; dropIndex = -1 }
    function finishDrag() {
        const source = dragApp
        const target = dropIndex >= 0 ? applications.favorites[dropIndex] : null
        // Clear visual state before resetting the model, which destroys delegates.
        cancelDrag()
        if (source && target) applications.moveFavorite(source.appId, target.appId)
    }
    onVisibleChanged: { if (!visible) cancelDrag() }
    onPortraitChanged: cancelDrag()
    onReferenceHeightChanged: cancelDrag()
    Flickable {
        id: pages
        objectName: "favoritePages"
        anchors.fill: parent
        clip: true
        interactive: favorites.dragApp === null
        contentWidth: favorites.portrait ? width : Math.max(width, favorites.pageCount * favorites.pageExtent)
        contentHeight: favorites.portrait ? Math.max(height, favorites.pageCount * favorites.pageExtent) : height
        flickableDirection: favorites.portrait ? Flickable.VerticalFlick : Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.horizontal: ScrollBar { policy: favorites.portrait ? ScrollBar.AlwaysOff : ScrollBar.AsNeeded }
        ScrollBar.vertical: ScrollBar { policy: favorites.portrait ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        DismissArea {
            objectName: "favoritesBackground"
            z: 0
            width: Math.max(pages.width, pages.contentWidth)
            height: Math.max(pages.height, pages.contentHeight)
            onDismissed: favorites.backgroundClicked()
        }
        Repeater {
            model: favorites.applications.favorites
            FavoriteTile {
                id: tile
                required property var modelData
                required property int index
                objectName: "favoriteTile-" + modelData.appId
                app: modelData
                applications: favorites.applications
                windows: favorites.windows
                x: favorites.tileX(index)
                y: favorites.tileY(index)
                width: favorites.tileSize
                height: favorites.tileSize
                opacity: favorites.dragApp && favorites.dragApp.appId === app.appId ? 0.3 : 1
                onLaunched: favorites.launched()
                onReorderStarted: function(position) {
                    favorites.dragApp = app
                    favorites.dragPosition = tile.mapToItem(favorites, position.x, position.y)
                    favorites.updateTarget()
                }
                onReorderMoved: function(position) {
                    favorites.dragPosition = tile.mapToItem(favorites, position.x, position.y)
                    favorites.updateTarget()
                }
                onReorderFinished: favorites.finishDrag()
                onReorderCanceled: favorites.cancelDrag()
            }
        }
        Rectangle {
            visible: favorites.dragApp !== null && favorites.dropIndex >= 0
            x: favorites.tileX(favorites.dropIndex) - 3
            y: favorites.tileY(favorites.dropIndex) - 3
            width: favorites.tileSize + 6
            height: favorites.tileSize + 6
            color: "transparent"
            border.color: Theme.accentText
            border.width: 3
            radius: 3
        }
    }
    Loader {
        active: favorites.dragApp !== null
        x: favorites.dragPosition.x - width / 2
        y: favorites.dragPosition.y - height / 2
        width: favorites.tileSize
        height: favorites.tileSize
        z: 2
        rotation: 3
        opacity: 0.9
        sourceComponent: AppTile {
            app: favorites.dragApp || ({appId: "", name: "", iconName: "", iconSource: ""})
            applications: favorites.applications
            windows: favorites.windows
            enabled: false
        }
    }
    Timer {
        interval: 16
        repeat: true
        running: favorites.dragApp !== null
        onTriggered: {
            const position = favorites.portrait ? favorites.dragPosition.y : favorites.dragPosition.x
            const extent = favorites.portrait ? pages.height : pages.width
            const step = position < 48 ? -16 : position > extent - 48 ? 16 : 0
            if (favorites.portrait) pages.contentY = Math.max(0, Math.min(pages.contentHeight - pages.height, pages.contentY + step))
            else pages.contentX = Math.max(0, Math.min(pages.contentWidth - pages.width, pages.contentX + step))
            favorites.updateTarget()
        }
    }
    ColumnLayout {
        anchors.centerIn: parent
        visible: favorites.applications.favorites.length === 0
        Label { text: qsTr("Your favorite apps, within reach"); font.pixelSize: 22; Layout.alignment: Qt.AlignHCenter }
        Label { text: qsTr("Right-click or hold an app in All apps to add it here."); wrapMode: Text.Wrap; Layout.maximumWidth: favorites.width * 0.85 }
        Button { text: qsTr("Browse all apps"); Layout.alignment: Qt.AlignHCenter; onClicked: favorites.browseRequested() }
    }
}
