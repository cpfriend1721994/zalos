pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: settingRow
    property string title: ""
    property string subtitle: ""
    default property alias trailing: trailingSlot.data

    Layout.fillWidth: true
    implicitHeight: Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    Flow {
        id: settingLayout
        anchors.left: settingRow.left
        anchors.right: settingRow.right
        anchors.verticalCenter: settingRow.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        ColumnLayout {
            width: Math.max(Theme.dp(150), settingLayout.width - trailingSlot.width - settingLayout.spacing)
            spacing: Theme.dp(2)
            ZText {
                Layout.fillWidth: true
                text: settingRow.title
                font.weight: (settingRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                wrapMode: Text.WordWrap
            }
            ZText {
                Layout.fillWidth: true
                visible: settingRow.subtitle.length > 0
                text: settingRow.subtitle
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
                wrapMode: Text.WordWrap
                elide: Text.ElideMiddle
            }
        }

        RowLayout {
            id: trailingSlot
            spacing: 8
        }
    }
}
