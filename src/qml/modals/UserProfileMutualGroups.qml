pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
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
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Nhóm chung", "Mutual groups") + " (" + mutualGroupsBox.totalCount + ")"
            font.weight: Font.DemiBold
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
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
        spacing: mutualGroupsBox.rowGap
        boundsBehavior: Flickable.StopAtBounds
        interactive: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
        model: mutualGroupsBox.groupModel.limited
        T.ScrollBar.vertical: ZScrollBar {
            policy: mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3
                    ? T.ScrollBar.AsNeeded : T.ScrollBar.AlwaysOff
        }
        delegate: Rectangle {
            id: mutGrpRow
            objectName: "mutualGroupRow"
            required property string groupId
            required property string groupName
            required property string groupAvatar
            required property int groupMemberCount
            width: mutGrpList.width - (mutualGroupsBox.mutualExpanded && mutualGroupsBox.totalCount > 3 ? Theme.dp(8) : 0)
            height: Theme.dp(36)
            radius: Theme.dp(6)
            color: mutGrpMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.inputFillColor

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(10)
                anchors.rightMargin: Theme.dp(10)
                spacing: Theme.dp(8)
                ZAvatar {
                    size: 24
                    avatarUrl: mutGrpRow.groupAvatar
                    name: mutGrpRow.groupName
                    isGroup: true
                    memberCount: mutGrpRow.groupMemberCount
                    memberAvatars: ZaloClient.groupComposite(mutGrpRow.groupId, mutGrpRow.groupMemberCount)
                }
                ZText {
                    Layout.fillWidth: true
                    text: mutGrpRow.groupName !== "" ? mutGrpRow.groupName : mutGrpRow.groupId
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                }
            }

            MouseArea {
                id: mutGrpMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    ZaloClient.ui.showUserProfileModal = false;
                    ZaloClient.selectConversation(mutGrpRow.groupId, mutGrpRow.groupName, mutGrpRow.groupAvatar);
                }
            }
        }
    }
}
