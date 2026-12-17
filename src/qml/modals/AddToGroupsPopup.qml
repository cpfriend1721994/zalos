pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: root
    objectName: "addToGroupsPopup"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(T.Overlay.overlay.width - 32, 380)
    height: Math.min(T.Overlay.overlay.height - 40, 520)
    modal: true
    padding: 16
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    property string userId: ""
    property string displayName: ""
    readonly property SelectionSet pickedSet: SelectionSet {}
    readonly property GroupInviteModel groupModel: GroupInviteModel {}
    function openFor(uid: string, name: string): void {
        root.userId = uid;
        root.displayName = name;
        root.open();
    }
    onAboutToShow: {
        root.groupModel.setRows(ZaloClient.groupsForInvite(root.userId));
        root.pickedSet.clear();
        groupSearch.text = "";
        root.groupModel.filtered.query = "";
    }
    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: 12
        border.color: ThemeManager.borderColor
    }
    contentItem: ColumnLayout {
        spacing: 10
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Thêm %1 vào nhóm", "Add %1 to groups").arg(root.displayName)
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSubtitle
            font.weight: Font.DemiBold
        }
        ZSearchField {
            id: groupSearch
            objectName: "groupPickerSearch"
            Layout.fillWidth: true
            showIcon: false
            placeholderText: I18n.t("Tìm nhóm", "Search groups")
            clearable: true
            clearObjectName: "groupPickerSearchClear"
            onSearchRequested: function(query: string): void { root.groupModel.filtered.query = query; }
            Keys.onEscapePressed: function(event: KeyEvent): void {
                if (groupSearch.length > 0) {
                    groupSearch.text = "";
                    event.accepted = true;
                } else {
                    event.accepted = false;
                }
            }
        }
        ListView {
            id: groupList
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            reuseItems: true
            spacing: 2
            model: root.groupModel.filtered
            delegate: Rectangle {
                id: groupRow
                required property string groupId
                required property string groupName
                required property string groupAvatar
                required property int groupMemberCount
                required property bool groupIsMember
                readonly property bool chosen: root.pickedSet.count > 0 && root.pickedSet.contains(groupRow.groupId)
                width: groupList.width
                height: Theme.dp(44)
                radius: Theme.dp(6)
                color: groupRowMouse.containsMouse && !groupRow.groupIsMember ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                opacity: groupRow.groupIsMember ? 0.6 : 1.0
                function flip(): void {
                    if (groupRow.groupIsMember) return;
                    root.pickedSet.toggle(groupRow.groupId);
                }
                MouseArea {
                    id: groupRowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: groupRow.groupIsMember ? Qt.ArrowCursor : Qt.PointingHandCursor
                    onClicked: groupRow.flip()
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 10
                    ZCheckBox {
                        round: true
                        enabled: !groupRow.groupIsMember
                        checked: groupRow.groupIsMember || groupRow.chosen
                        onToggled: groupRow.flip()
                    }
                    ZAvatar {
                        size: 32
                        avatarUrl: groupRow.groupAvatar
                        name: groupRow.groupName
                        isGroup: true
                        memberCount: groupRow.groupMemberCount
                        memberAvatars: ZaloClient.groupComposite(groupRow.groupId, groupRow.groupMemberCount)
                        showStatusDot: false
                    }
                    ZText {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: groupRow.groupName
                    }
                    ZText {
                        visible: groupRow.groupIsMember
                        text: I18n.t("Đã tham gia", "Member")
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }
            ZEmptyState {
                anchors.centerIn: parent
                width: groupList.contentItem.width - Theme.dp(24)
                visible: groupList.count === 0
                iconName: root.groupModel.count === 0 ? "add_to_group" : "search"
                title: root.groupModel.count === 0 ? I18n.t("Chưa có nhóm nào", "No groups yet")
                                                  : I18n.t("Không tìm thấy nhóm", "No matching groups")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }
            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.close()
            }
            ZButton {
                enabled: root.pickedSet.count > 0
                text: root.pickedSet.count > 0 ? I18n.t("Thêm (%1)", "Add (%1)").arg(root.pickedSet.count)
                                               : I18n.t("Thêm", "Add")
                onClicked: {
                    ZaloClient.groupAdmin.inviteToGroups(root.userId, root.pickedSet.ids());
                    root.close();
                }
            }
        }
    }
}
