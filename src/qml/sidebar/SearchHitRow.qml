import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: root

    property int avatarSize: 36
    property string avatarUrl: ""
    property string title: ""
    property string subtitle: ""
    property string dateText: ""
    property bool isGroup: false

    anchors.leftMargin: Theme.dp(16)
    anchors.rightMargin: Theme.dp(12)
    spacing: Theme.dp(10)

    ZAvatar {
        size: root.avatarSize
        avatarUrl: root.avatarUrl
        name: root.title
        isGroup: root.isGroup
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2

        RowLayout {
            Layout.fillWidth: true

            ZText {
                Layout.fillWidth: true
                text: root.title
                elide: Text.ElideRight
                font.weight: Font.DemiBold
            }

            ZText {
                text: root.dateText
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
        }

        ZText {
            Layout.fillWidth: true
            text: root.subtitle
            maximumLineCount: 1
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }
}
