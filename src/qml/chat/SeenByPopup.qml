pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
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
    titlePixelSize: Theme.fontTitle
    title: I18n.t("Người đã xem (%1)", "Seen by (%1)").arg(seenPopup.uids.length)

    ListView {
        id: seenList
        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        reuseItems: true
        spacing: Theme.dp2
        model: seenPopup.uids
        delegate: PersonRowItem {
            id: seenPersonRow
            required property string modelData
            readonly property string uid: seenPersonRow.modelData
            width: seenList.width
            height: Math.max(Theme.dp(46), seenPersonRow.contentHeight + Theme.dp8)
            radius: Theme.dp8
            avatarSize: 34
            leftInset: Theme.dp6
            rightInset: Theme.dp6
            itemSpacing: Theme.dp10
            avatarUrl: ZaloClient.avatarOf(seenPersonRow.uid)
            personName: ZaloClient.displayNameOf(seenPersonRow.uid) || seenPersonRow.uid
            colorKey: seenPersonRow.uid
            identityTitleColor: true
            title: seenPersonRow.personName
            titlePixelSize: Theme.fontCaption
            titleBold: true
            onClicked: {
                seenPopup.close();
                ZaloClient.viewProfile(seenPersonRow.uid);
            }

            Accessible.role: Accessible.ListItem
            Accessible.name: seenPersonRow.title
        }
    }
}
