pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: settingRow
    property string title: ""
    property string subtitle: ""
    property bool outlined: false
    property bool flat: false
    default property alias trailing: trailingSlot.data

    Layout.fillWidth: true
    implicitHeight: Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
    radius: Theme.radiusMedium
    color: settingRow.flat ? "transparent" : ThemeManager.cardBackgroundColor
    border.color: outlined ? ThemeManager.borderColor : "transparent"
    border.width: outlined ? 1 : 0

    Flow {
        id: settingLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(12)

        ColumnLayout {
            width: Math.max(Theme.dp(150), settingLayout.width - trailingSlot.width - settingLayout.spacing)
            spacing: Theme.dp(2)
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: settingRow.title
                font.family: Theme.fontFamily
                font.weight: (settingRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
                wrapMode: Text.WordWrap
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                visible: settingRow.subtitle.length > 0
                text: settingRow.subtitle
                font.family: Theme.fontFamily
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
