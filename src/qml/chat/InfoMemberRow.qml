pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: memberRow
    required property string memberId
    required property string memberName
    required property string memberAvatar
    required property string memberRole
    required property bool memberIsMe
    required property string myRole
    property string menuOpenFor: ""
    readonly property bool canManage: !memberRow.memberIsMe
        && (memberRow.myRole === "owner" || (memberRow.myRole === "admin" && memberRow.memberRole === "member"))
    signal menuRequested(Item anchor)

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
            visible: memberRow.canManage && (memberHover.hovered || (memberRow.menuOpenFor !== "" && memberRow.menuOpenFor === memberRow.memberId))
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
                onClicked: memberRow.menuRequested(moreBtn)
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
