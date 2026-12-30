pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: loadingRow
    property alias text: label.text

    Layout.fillWidth: true
    spacing: Theme.dp(8)

    ZBusyIndicator {
        width: Theme.dp(16)
        height: Theme.dp(16)
        running: loadingRow.visible
    }

    ZText {
        id: label
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
}
