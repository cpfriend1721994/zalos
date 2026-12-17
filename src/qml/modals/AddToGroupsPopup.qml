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
    readonly property GroupInviteModel groupModel: GroupInviteModel {}
    function openFor(uid: string, name: string): void {
        root.userId = uid;
        root.displayName = name;
        root.open();
    }
    onAboutToShow: {
        root.groupModel.setRows(ZaloClient.groupsForInvite(root.userId));
        picker.clearSelection();
        picker.clearSearch();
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
        ZMultiPickList {
            id: picker
            Layout.fillWidth: true
            Layout.fillHeight: true
            searchObjectName: "groupPickerSearch"
            searchShowIcon: false
            searchPlaceholder: I18n.t("Tìm nhóm", "Search groups")
            searchClearable: true
            searchClearObjectName: "groupPickerSearchClear"
            model: root.groupModel.filtered
            emptyWidth: picker.listView.contentItem.width - Theme.dp(24)
            emptyIconName: root.groupModel.count === 0 ? "add_to_group" : "search"
            emptyTitle: root.groupModel.count === 0 ? I18n.t("Chưa có nhóm nào", "No groups yet")
                                                    : I18n.t("Không tìm thấy nhóm", "No matching groups")
            showFooter: true
            onSearchRequested: function(query: string): void { root.groupModel.filtered.query = query; }
            delegate: ZPickRow {
                id: groupRow
                required property string groupId
                required property string groupName
                required property string groupAvatar
                required property int groupMemberCount
                required property bool groupIsMember
                readonly property bool chosen: picker.isSelected(groupRow.groupId)
                width: picker.listView.width
                opacity: groupRow.groupIsMember ? 0.6 : 1.0
                interactive: !groupRow.groupIsMember
                checkEnabled: !groupRow.groupIsMember
                checked: groupRow.groupIsMember || groupRow.chosen
                avatarUrl: groupRow.groupAvatar
                name: groupRow.groupName
                isGroup: true
                memberCount: groupRow.groupMemberCount
                memberAvatars: ZaloClient.groupComposite(groupRow.groupId, groupRow.groupMemberCount)
                horizontalInset: 6
                itemSpacing: 10
                onToggled: {
                    if (groupRow.groupIsMember) return;
                    picker.toggleId(groupRow.groupId);
                }
                ZText {
                    visible: groupRow.groupIsMember
                    text: I18n.t("Đã tham gia", "Member")
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
            }

            Item { Layout.fillWidth: true }
            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.close()
            }
            ZButton {
                enabled: picker.selectedCount > 0
                text: picker.selectedCount > 0 ? I18n.t("Thêm (%1)", "Add (%1)").arg(picker.selectedCount)
                                               : I18n.t("Thêm", "Add")
                onClicked: {
                    const uid = root.userId;
                    const ids = picker.selectedIds();
                    ZaloClient.groupAdmin.inviteToGroups(uid, ids);
                    root.close();
                }
            }
        }
    }
}
