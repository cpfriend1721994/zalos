pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    visible: ZaloClient.ui.showCreateGroupModal
    anchors.fill: parent
    z: 200

    readonly property int selectedCount: picker.selectedCount
    MemberRoster {
        id: friendRoster
    }
    property string filterText: ""
    readonly property int friendCount: friendRoster.allCount
    property bool creating: false
    property string resultMessage: ""
    property bool resultOk: false
    readonly property string addGroupId: ZaloClient.ui.addMembersGroupId
    readonly property string trimmedGroupName: TextUtils.trimmed(groupNameInput.text)
    readonly property bool addMode: root.addGroupId !== ""
    readonly property int minMembers: root.addMode ? 1 : 2
    readonly property bool canCreate: root.selectedCount >= root.minMembers && !root.creating

    function updateFilteredFriends(): void {
        if (TextUtils.isBlank(root.filterText)) friendRoster.showAll();
        else friendRoster.setShown(ZaloClient.friendsForCard(TextUtils.trimmed(root.filterText), root.addGroupId));
    }

    function resetState(): void {
        picker.clearSelection();
        root.filterText = "";
        root.creating = false;
        root.resultMessage = "";
        root.resultOk = false;
        groupNameInput.text = "";
        picker.clearSearch();
        friendRoster.setAll(ZaloClient.friendsForCard("", root.addGroupId));
        root.updateFilteredFriends();
    }

    function closeModal(): void {
        root.resetState();
        ZaloClient.ui.closeCreateGroup();
    }

    function submit(): void {
        if (!root.canCreate)
            return;
        root.creating = true;
        root.resultMessage = "";
        if (root.addMode) {
            const memberIds = picker.selectedIds();
            const gid = root.addGroupId;
            ZaloClient.addMembersToGroup(gid, memberIds);
        } else {
            const memberIds = picker.selectedIds();
            ZaloClient.createGroup(root.trimmedGroupName, memberIds);
        }
    }

    Component.onCompleted: visibleChanged()
    onVisibleChanged: {
        if (visible)
            root.resetState();
    }
    onAddGroupIdChanged: {
        if (visible)
            root.resetState();
    }

    Connections {
        target: ZaloClient
        function onGroupCreateFinished(ok: bool, message: string): void {
            if (!root.creating)
                return;
            root.creating = false;
            root.resultOk = ok;
            if (ok) {
                root.closeModal();
            } else {
                root.resultMessage = (message && message.length > 0)
                        ? message
                        : I18n.t("Không thể tạo nhóm. Vui lòng thử lại.",
                                 "Could not create the group. Please try again.");
            }
        }
        function onGroupMembersAddFinished(ok: bool, message: string): void {
            if (!root.creating)
                return;
            root.creating = false;
            root.resultOk = ok;
            if (ok) {
                ZaloClient.showNotice(message);
                root.closeModal();
            } else {
                root.resultMessage = message;
            }
        }
    }

    ZModalScrim {
        onDismissed: root.closeModal()
    }

    ZModalCard {
        id: modalCard
        width: Math.min(root.width - Theme.dp(32), Theme.dp(480))
        height: Math.min(root.height - Theme.dp(32), Theme.dp(560))
        title: root.addMode ? I18n.t("Thêm thành viên", "Add members") : I18n.t("Tạo nhóm", "Create group")
        headerDivider: true
        onCloseRequested: root.closeModal()

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            visible: !root.addMode

            Rectangle {
                Layout.preferredWidth: Theme.dp(40)
                Layout.preferredHeight: Theme.dp(40)
                radius: Theme.dp(20)
                color: (ThemeManager.hoverColor)
                border.color: ThemeManager.borderColor
                border.width: 1

                ZIcon {
                    anchors.centerIn: parent
                    name: root.addMode ? "user_add" : "group_add"
                    size: 20
                    color: ThemeManager.secondaryTextColor
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(40)
                radius: Theme.dp(8)
                color: (ThemeManager.hoverColor)
                border.color: groupNameInput.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: groupNameInput.activeFocus ? 2 : 1

                TextInput {
                    id: groupNameInput
                    selectionColor: ThemeManager.accentColor
                    selectedTextColor: ThemeManager.selectionTextColor
                    ZEditMenu {
                        id: groupNameInputEditMenu
                        target: groupNameInput
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: function(point: QEventPoint): void { groupNameInputEditMenu.openAt(point.position); }
                    }
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    color: ThemeManager.textColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    verticalAlignment: TextInput.AlignVCenter
                    selectByMouse: true
                    clip: true

                    ZText {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        text: I18n.t("Đặt tên nhóm", "Group name")
                        color: ThemeManager.secondaryTextColor
                        elide: Text.ElideRight
                        visible: !groupNameInput.text && !groupNameInput.activeFocus
                    }
                }
            }
        }

        ZMultiPickList {
            id: picker
            Layout.fillWidth: true
            Layout.fillHeight: true
            searchCornerRadius: Theme.dp(8)
            searchFillColor: ThemeManager.hoverColor
            searchIdleBorderColor: ThemeManager.borderColor
            searchFontPixelSize: Theme.fontSmall
            searchPlaceholder: I18n.t("Tìm bạn bè theo tên", "Search friends by name")
            searchPlaceholderTextColor: ThemeManager.secondaryTextColor
            model: friendRoster.shown
            emptyObjectName: "createGroupEmptyState"
            emptyBusy: ZaloClient.isSyncing && root.friendCount === 0
            emptyIconName: root.friendCount === 0 ? "user_add" : "search"
            emptyTitle: (ZaloClient.isSyncing && root.friendCount === 0)
                        ? I18n.t("Đang tải danh sách bạn bè…", "Loading friends…")
                        : (root.friendCount === 0
                           ? I18n.t("Chưa có bạn bè nào", "No friends yet")
                           : I18n.t("Không tìm thấy bạn bè phù hợp", "No matching friends"))
            emptySubtitle: (!ZaloClient.isSyncing && root.friendCount === 0)
                           ? I18n.t("Hãy kết bạn trước khi tạo nhóm.", "Add some friends before creating a group.") : ""
            onSearchRequested: function(query: string): void {
                root.filterText = query;
                root.updateFilteredFriends();
            }
        }

        ZText {
            visible: root.resultMessage !== ""
            Layout.fillWidth: true
            text: root.resultMessage
            font.pixelSize: Theme.fontSmall
            color: root.resultOk ? Theme.onlineGreen : Theme.badgeRed
            wrapMode: Text.WordWrap
        }

        Rectangle {
            antialiasing: true
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ThemeManager.borderColor
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            ZText {
                Layout.fillWidth: true
                text: root.selectedCount >= root.minMembers
                      ? I18n.t("Đã chọn " + root.selectedCount + " bạn", root.selectedCount + " friends selected")
                      : I18n.t("Chọn ít nhất " + root.minMembers + " bạn", "Select at least " + root.minMembers + " friends")
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
                elide: Text.ElideRight
            }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.closeModal()
            }

            ZButton {
                variant: "primary"
                enabled: root.canCreate
                text: root.creating ? (root.addMode ? I18n.t("Đang thêm...", "Adding...") : I18n.t("Đang tạo...", "Creating..."))
                                    : (root.addMode ? I18n.t("Thêm", "Add") : I18n.t("Tạo nhóm", "Create group"))
                onClicked: root.submit()
            }
        }
    }
}
