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
