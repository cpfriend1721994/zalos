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
        delegate: Rectangle {
            id: memberRow
            MemberView {
                id: memberView
                source: memberRow.modelData
            }
            objectName: "infoMemberRow"
            required property var modelData
            readonly property string memberId: memberView.memberId
            readonly property string memberName: memberView.memberName
            readonly property string memberAvatar: memberView.memberAvatar
            readonly property string memberRole: memberView.memberRole || "member"
            readonly property bool memberIsMe: memberView.memberIsMe
            readonly property bool canManage: !memberRow.memberIsMe
                && (section.myRole === "owner" || (section.myRole === "admin" && memberRow.memberRole === "member"))
            width: membersList.width
            height: Math.max(Theme.dp(44), memberRowLayout.implicitHeight + Theme.dp(8))
            radius: Theme.dp(6)
            color: memberHover.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            HoverHandler { id: memberHover }

            RowLayout {
                id: memberRowLayout
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(4)
                anchors.rightMargin: Theme.dp(4)
                spacing: Theme.dp(8)
                ZAvatar {
                    objectName: "infoMemberAvatar"
                    size: 32
                    avatarUrl: memberRow.memberAvatar
                    name: memberRow.memberName
                    showStatusDot: false
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    ZText {
                        Layout.fillWidth: true
                        text: (memberRow.memberName !== "" ? memberRow.memberName : I18n.t("Đang tải tên…", "Loading name…"))
                              + (memberRow.memberIsMe ? I18n.t(" (Bạn)", " (You)") : "")
                        elide: Text.ElideRight
                        color: memberRow.memberName !== "" ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                    }
                    ZText {
                        visible: memberRow.memberRole !== "member"
                        text: memberRow.memberRole === "owner" ? I18n.t("Trưởng nhóm", "Owner") : I18n.t("Phó nhóm", "Deputy")
                        font.pixelSize: Theme.fontCaption
                        color: Theme.zaloBlue
                    }
                }
                Rectangle {
                    id: moreBtn
                    visible: memberRow.canManage && (memberHover.hovered || (section.menuOpenFor !== "" && section.menuOpenFor === memberRow.memberId))
                    Layout.preferredWidth: Theme.dp(26)
                    Layout.preferredHeight: Theme.dp(26)
                    radius: width / 2
                    color: moreMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverClearColor
                    ZIcon { anchors.centerIn: parent; name: "more_horiz"; size: 16; color: ThemeManager.secondaryTextColor }
                    MouseArea {
                        id: moreMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: section.memberMenuRequested(moreBtn, memberRow.memberId, memberRow.memberName, memberRow.memberRole)
                    }
                }
            }
            MouseArea {
                anchors.fill: parent
                z: -1
                cursorShape: Qt.PointingHandCursor
                onClicked: if (!memberRow.memberIsMe) ZaloClient.viewProfile(memberRow.memberId)
            }
        }
    }
}
