pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: section
    required property list<var> memberPreview
    required property int membersCount
    required property string myRole
    required property string menuOpenFor
    signal detailRequested()
    signal memberMenuRequested(Item anchor, string id, string name, string role)
    spacing: Theme.dp(4)

    InfoSectionHeader {
        objectName: "infoSectionMembers"
        iconName: "group"
        title: I18n.t("Thành viên", "Members")
        count: Math.max(ZaloClient.currentConversationMemberCount, section.membersCount)
        onActivated: section.detailRequested()
    }

    RowLayout {
        id: membersLoadingRow
        visible: section.membersCount === 0
        Layout.fillWidth: true
        Layout.leftMargin: Theme.dp(4)
        Layout.rightMargin: Theme.dp(4)
        spacing: Theme.dp(8)
        ZBusyIndicator {
            visible: ZaloClient.isLoggedIn && ZaloClient.currentConversationMemberCount > 0
            width: Theme.dp(16)
            height: Theme.dp(16)
            running: membersLoadingRow.visible && visible
        }
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !ZaloClient.isLoggedIn ? I18n.t("Cần kết nối để xem thành viên", "Connect to see members")
                  : ZaloClient.currentConversationMemberCount > 0 ? I18n.t("Đang tải danh sách thành viên…", "Loading members…")
                  : I18n.t("Chưa có thành viên nào", "No members yet")
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
    }

    ListView {
        id: membersList
        Layout.fillWidth: true
        Layout.preferredHeight: contentHeight
        clip: true
        interactive: false
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: 160
        reuseItems: true
        model: section.memberPreview
        delegate: InfoMemberRow {
            id: memberItem
            required property var modelData
            MemberView {
                id: memberView
                source: memberItem.modelData
            }
            objectName: "infoMemberRow"
            memberId: memberView.memberId
            memberName: memberView.memberName
            memberAvatar: memberView.memberAvatar
            memberRole: memberView.memberRole || "member"
            memberIsMe: memberView.memberIsMe
            myRole: section.myRole
            menuOpenFor: section.menuOpenFor
            width: membersList.width
            onMenuRequested: function(anchor: Item): void {
                section.memberMenuRequested(anchor, memberItem.memberId, memberItem.memberName, memberItem.memberRole);
            }
        }
    }
}
