pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: mutualGroupsBox
    objectName: "mutualGroupsBox"
    visible: mutualGroupsBox.groupModel.count > 0 && !ZaloClient.profile.isSelf
    Layout.fillWidth: true
    spacing: 6
    property bool mutualExpanded: false
    readonly property int totalCount: mutualGroupsBox.groupModel.count
    readonly property int collapsedRows: 3
    readonly property int expandedRows: 5
    readonly property int rowHeight: Theme.dp(36)
    readonly property int rowGap: Theme.dp(4)
    readonly property ProfileGroupModel groupModel: ProfileGroupModel {
        rows: ZaloClient.profile.relatedGroups
        maxRows: mutualGroupsBox.mutualExpanded ? 0 : mutualGroupsBox.collapsedRows
    }
    onVisibleChanged: if (!visible) mutualExpanded = false
    Connections {
        target: ZaloClient.profile
        function onChanged(): void {
            mutualGroupsBox.mutualExpanded = false;
        }
    }

    RowLayout {
        Layout.fillWidth: true
        ZHint {
            Layout.fillWidth: true
            text: I18n.t("Nhóm chung", "Mutual groups") + " (" + mutualGroupsBox.totalCount + ")"
            font.weight: Font.DemiBold
        }
        ZText {
            visible: mutualGroupsBox.totalCount > 3
            text: mutualGroupsBox.mutualExpanded
                  ? I18n.t("Thu gọn", "Collapse")
                  : I18n.t("Xem thêm (+%1)", "Show all (+%1)").arg(mutualGroupsBox.totalCount - 3)
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontSmall
            color: Theme.zaloBlue
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: mutualGroupsBox.mutualExpanded = !mutualGroupsBox.mutualExpanded
            }
        }
    }

    ListView {
        id: mutGrpList
        objectName: "mutualGroupsList"
        Layout.fillWidth: true
        readonly property int visibleRows: Math.min(mutualGroupsBox.totalCount,
                                                    mutualGroupsBox.mutualExpanded ? mutualGroupsBox.expandedRows : mutualGroupsBox.collapsedRows)
        Layout.preferredHeight: visibleRows > 0
                                ? visibleRows * mutualGroupsBox.rowHeight + (visibleRows - 1) * mutualGroupsBox.rowGap
                                : 0
        clip: true
        reuseItems: true
        spacing: mutualGroupsBox.rowGap
        boundsBehavior: Flickable.StopAtBounds
        interactive: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
        model: mutualGroupsBox.groupModel.limited
        ZScroll.vertical: ZScrollBar {
            policy: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
                    ? ZScroll.AsNeeded : ZScroll.AlwaysOff
        }
        delegate: PersonRowItem {
            id: mutGrpRow
            objectName: "mutualGroupRow"
            required property string groupId
            required property string groupName
            required property string groupAvatar
            required property int groupMemberCount
            ListView.onPooled: mutGrpRow.reusing = true
            ListView.onReused: mutGrpRow.reusing = false
            width: mutGrpList.width - (mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3 ? Theme.dp(8) : 0)
            height: Theme.dp(36)
            radius: Theme.dp(6)
            fillColor: ThemeManager.inputFillColor
            leftInset: Theme.dp(10)
            rightInset: Theme.dp(10)
            itemSpacing: Theme.dp(8)
            avatarSize: 24
            avatarUrl: mutGrpRow.groupAvatar
            personName: mutGrpRow.groupName
            isGroup: true
            memberCount: mutGrpRow.groupMemberCount
            memberAvatars: ZaloClient.groupComposite(mutGrpRow.groupId, mutGrpRow.groupMemberCount)
            title: mutGrpRow.groupName !== "" ? mutGrpRow.groupName : mutGrpRow.groupId
            titlePixelSize: Theme.fontSmall
            onClicked: {
                ZaloClient.ui.showUserProfileModal = false;
                ZaloClient.selectConversation(mutGrpRow.groupId, mutGrpRow.groupName, mutGrpRow.groupAvatar);
            }

            Accessible.role: Accessible.ListItem
            Accessible.name: mutGrpRow.title
        }
    }
}
