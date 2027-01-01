pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: mutualGroupsBox
    objectName: "mutualGroupsBox"
    readonly property bool shown: mutualGroupsBox.groupModel.count > 0 && !ZaloClient.profile.isSelf
    visible: mutualGroupsBox.shown
    Layout.fillWidth: true
    spacing: 6
    property bool mutualExpanded: false
    readonly property int totalCount: mutualGroupsBox.groupModel.count
    property int rowLimit: 5
    readonly property int collapsedRows: Math.max(1, Math.min(3, mutualGroupsBox.rowLimit))
    readonly property int expandedRows: Math.max(1, Math.min(5, mutualGroupsBox.rowLimit))
    readonly property int wantedRows: Math.min(mutualGroupsBox.totalCount, mutualGroupsBox.mutualExpanded ? 5 : 3)
    readonly property real wantedListHeight: mutualGroupsBox.wantedRows * (mutualGroupsBox.rowHeight + mutualGroupsBox.rowGap)
    readonly property real headHeight: groupsHead.implicitHeight + mutualGroupsBox.spacing
    readonly property int rowHeight: Theme.dp36
    readonly property int rowGap: Theme.dp4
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
        id: groupsHead
        Layout.fillWidth: true
        ZHint {
            Layout.fillWidth: true
            text: I18n.t("Nhóm chung", "Mutual groups") + " (" + mutualGroupsBox.totalCount + ")"
            font.weight: Font.DemiBold
        }
        ZText {
            visible: mutualGroupsBox.totalCount > mutualGroupsBox.collapsedRows
            text: mutualGroupsBox.mutualExpanded
                  ? I18n.t("Thu gọn", "Collapse")
                  : I18n.t("Xem thêm (+%1)", "Show all (+%1)").arg(mutualGroupsBox.totalCount - mutualGroupsBox.collapsedRows)
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontCaption
            color: Theme.linkColor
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
        interactive: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > mutualGroupsBox.collapsedRows
        model: mutualGroupsBox.groupModel.limited
        ZScroll.vertical: ZScrollBar {
            policy: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > mutualGroupsBox.collapsedRows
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
            width: mutGrpList.width - (mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > mutualGroupsBox.collapsedRows ? Theme.dp8 : 0)
            height: Theme.dp36
            radius: Theme.dp6
            fillColor: ThemeManager.inputFillColor
            leftInset: Theme.dp10
            rightInset: Theme.dp10
            itemSpacing: Theme.dp8
            avatarSize: 24
            avatarUrl: mutGrpRow.groupAvatar
            personName: mutGrpRow.groupName
            isGroup: true
            memberCount: mutGrpRow.groupMemberCount
            memberAvatars: ZaloClient.groupComposite(mutGrpRow.groupId, mutGrpRow.groupMemberCount)
            title: mutGrpRow.groupName !== "" ? mutGrpRow.groupName : mutGrpRow.groupId
            titlePixelSize: Theme.fontCaption
            onClicked: {
                ZaloClient.ui.showUserProfileModal = false;
                ZaloClient.selectConversation(mutGrpRow.groupId, mutGrpRow.groupName, mutGrpRow.groupAvatar);
            }

            Accessible.role: Accessible.ListItem
            Accessible.name: mutGrpRow.title
        }
    }
}
