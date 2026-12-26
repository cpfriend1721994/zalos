pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: noticeBar
    property string iconName: ""
    property color iconColor: ThemeManager.secondaryTextColor
    property string text: ""
    property color textColor: ThemeManager.textColor
    property string actionText: ""
    property string actionVariant: "link"
    property string actionName: ""
    property int bottomInset: 0
    readonly property bool compact: noticeBar.actionVariant === "link"
    signal triggered()
    implicitHeight: noticeRow.implicitHeight + 16
    color: ThemeManager.chatChromeColor

    RowLayout {
        id: noticeRow
        anchors.fill: noticeBar
        anchors.leftMargin: noticeBar.compact ? Theme.dp(16) : 16
        anchors.rightMargin: noticeBar.compact ? Theme.dp(12) : 16
        anchors.bottomMargin: noticeBar.bottomInset
        spacing: noticeBar.compact ? Theme.dp(8) : 12
        ZIcon { name: noticeBar.iconName; size: 16; color: noticeBar.iconColor }
        ZText {
            Layout.fillWidth: true
            text: noticeBar.text
            elide: noticeBar.compact ? Text.ElideRight : Text.ElideNone
            wrapMode: noticeBar.compact ? Text.NoWrap : Text.Wrap
            font.pixelSize: noticeBar.compact ? Theme.fontSmall : Theme.fontBody
            color: noticeBar.textColor
        }
        ZLinkText {
            objectName: noticeBar.actionName
            visible: noticeBar.compact && noticeBar.actionText !== ""
            text: noticeBar.actionText
            font.weight: Font.DemiBold
            color: noticeBar.iconColor
            hitMargin: 6
            onClicked: noticeBar.triggered()
        }
        ZButton {
            visible: !noticeBar.compact && noticeBar.actionText !== ""
            variant: noticeBar.actionVariant
            text: noticeBar.actionText
            onClicked: noticeBar.triggered()
        }
    }
}
