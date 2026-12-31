pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: loadingRow
    property alias text: label.text
    property alias textSize: label.font.pixelSize

    Layout.fillWidth: true
    spacing: Theme.dp(8)

    ZBusyIndicator {
        width: Theme.dp(16)
        height: Theme.dp(16)
        running: loadingRow.visible
    }

    ZNote {
        id: label
    }
}
