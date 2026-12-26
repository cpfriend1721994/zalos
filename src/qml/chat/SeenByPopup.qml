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
        delegate: PersonRowItem {
            id: seenPersonRow
            required property string modelData
            readonly property string uid: seenPersonRow.modelData
            width: seenList.width
            height: Math.max(Theme.dp(46), seenPersonRow.contentHeight + Theme.dp(8))
            radius: Theme.dp(8)
            avatarSize: 34
            leftInset: Theme.dp(6)
            rightInset: Theme.dp(6)
            itemSpacing: Theme.dp(10)
            avatarUrl: ZaloClient.avatarOf(seenPersonRow.uid)
            personName: ZaloClient.displayNameOf(seenPersonRow.uid) || seenPersonRow.uid
            title: seenPersonRow.personName
            onClicked: {
                seenPopup.close();
                ZaloClient.viewProfile(seenPersonRow.uid);
            }

            Accessible.role: Accessible.ListItem
            Accessible.name: seenPersonRow.title
        }
    }
}
