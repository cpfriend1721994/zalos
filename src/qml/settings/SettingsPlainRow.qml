pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Flow {
    id: plainRow
    property string title: ""
    property string hint: ""
    default property alias trailing: trailingSlot.data

    Layout.fillWidth: true
    spacing: Theme.dp(12)

    readonly property real titleSpace: plainRow.width - trailingSlot.width - plainRow.spacing

    ColumnLayout {
        width: plainRow.titleSpace >= Theme.dp(150) ? plainRow.titleSpace : plainRow.width
        spacing: Theme.dp(4)

        SettingsSectionTitle { text: plainRow.title }

        SettingsSectionHint { text: plainRow.hint }
    }

    Row {
        id: trailingSlot
        topPadding: Theme.dp(6)
        rightPadding: Theme.dp(12)
        spacing: Theme.dp(10)
    }
}
