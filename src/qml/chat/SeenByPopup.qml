pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: seenPopup
    required property list<string> uids
    required property real areaWidth
    required property real areaHeight

    focus: true
    anchors.centerIn: parent
    width: Math.min(seenPopup.areaWidth - 32, 340)
    height: Math.min(seenPopup.areaHeight - 60, 400)
    padding: 14
    cornerRadius: 12
    contentSpacing: 10
    titlePixelSize: Theme.fontSubtitle
    title: I18n.t("Người đã xem (%1)", "Seen by (%1)").arg(seenPopup.uids.length)

    ListView {
        id: seenList
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        reuseItems: true
        spacing: Theme.dp(2)
        model: seenPopup.uids
        delegate: Rectangle {
            id: seenPersonRow
            required property string modelData
            readonly property string uid: seenPersonRow.modelData
            readonly property string name: ZaloClient.displayNameOf(seenPersonRow.uid) || seenPersonRow.uid
            readonly property string avatar: ZaloClient.avatarOf(seenPersonRow.uid)
            width: seenList.width
            height: Math.max(Theme.dp(46), seenRowLayout.implicitHeight + Theme.dp(8))
            radius: Theme.dp(8)
            color: seenPersonHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            HoverHandler { id: seenPersonHover }
            RowLayout {
                id: seenRowLayout
                anchors.fill: seenPersonRow
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(6)
                spacing: Theme.dp(10)
                ZAvatar {
                    size: 34
                    avatarUrl: seenPersonRow.avatar
                    name: seenPersonRow.name
                }
                ZText {
                    Layout.fillWidth: true
                    text: seenPersonRow.name
                    elide: Text.ElideRight
                    font.weight: Font.Normal
                }
            }
            MouseArea {
                anchors.fill: seenPersonRow
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    seenPopup.close();
                    ZaloClient.viewProfile(seenPersonRow.uid);
                }
            }
        }
    }
}
