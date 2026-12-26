pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

SettingsRowItem {
    id: settingRow
    default property alias trailing: trailingSlot.data

    Layout.fillWidth: true
    trailingWidth: trailingSlot.width
    trailingHeight: trailingSlot.height

    RowLayout {
        id: trailingSlot
        x: settingRow.trailingX
        y: settingRow.trailingY
        spacing: 8
    }
}
