pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: settingRow
    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property bool grouped: false
    default property alias trailing: trailingSlot.data

    Layout.fillWidth: true
    implicitHeight: settingRow.grouped ? Math.max(Theme.dp(42), settingLayout.implicitHeight + Theme.dp(16))
                                       : Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
    radius: settingRow.grouped ? 0 : Theme.radiusMedium
    color: settingRow.grouped ? ThemeManager.hoverClearColor : ThemeManager.cardBackgroundColor

    Rectangle {
        antialiasing: true
        visible: settingRow.grouped && settingRow.y > 0
        x: Theme.dp(16)
        width: Math.max(0, settingRow.width - Theme.dp(28))
        height: 1
        color: ThemeManager.dividerColor
    }

    Flow {
        id: settingLayout
        anchors.left: settingRow.left
        anchors.right: settingRow.right
        anchors.verticalCenter: settingRow.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        Rectangle {
            id: iconBadge
            visible: settingRow.iconName !== ""
            width: Theme.dp(36)
            height: Theme.dp(36)
            radius: width / 2
            color: Theme.zaloBlueLight

            ZIcon {
                anchors.centerIn: parent
                name: settingRow.iconName
                size: 18
                color: Theme.zaloBlueTonalText
            }
        }

        ColumnLayout {
            readonly property real badgeSpace: iconBadge.visible ? iconBadge.width + settingLayout.spacing : 0
            height: settingRow.subtitle === "" ? Math.max(implicitHeight, trailingSlot.height) : implicitHeight
            width: Math.max(Theme.dp(150), settingLayout.width - badgeSpace - trailingSlot.width - settingLayout.spacing)
            spacing: Theme.dp(2)
            ZText {
                Layout.fillWidth: true
                text: settingRow.title
                font.weight: settingRow.subtitle.length > 0 && !settingRow.grouped ? Font.DemiBold : Font.Normal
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
