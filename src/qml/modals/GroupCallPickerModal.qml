pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    readonly property string groupId: ZaloClient.ui.groupCallPickerId
    visible: root.groupId !== ""
    anchors.fill: parent
    z: 200

    readonly property int maxOthers: 7
    readonly property int memberCount: memberRoster.allCount
    readonly property int selectedCount: picker.selectedCount
    MemberRoster {
        id: memberRoster
    }
    property string filterText: ""
    readonly property bool canCall: root.selectedCount > 0
    readonly property int visibleRows: Math.max(3, Math.min(7, picker.count))

    function loadMembers(): void {
        memberRoster.setAll(ZaloClient.groupMembers(root.groupId));
        root.updateFilter();
    }

    function updateFilter(): void {
        memberRoster.filterByName(root.filterText);
    }

    function resetState(): void {
        root.filterText = "";
        picker.clearSearch();
        root.loadMembers();
        if (memberRoster.allCount <= root.maxOthers) picker.replaceSelection(memberRoster.ids());
        else picker.clearSelection();
    }

    function closeModal(): void {
        ZaloClient.ui.closeGroupCallPicker();
    }

    function submit(): void {
        if (!root.canCall) return;
        const gid = root.groupId;
        const ids = picker.selectedIds();
        ZaloClient.startGroupCallWith(gid, ids);
        root.closeModal();
    }

    Component.onCompleted: if (visible) root.resetState()
    onGroupIdChanged: if (visible) root.resetState()

    Connections {
        target: ZaloClient
        function onGroupMembersChanged(changedId: string): void {
            if (root.visible && changedId === root.groupId) root.loadMembers();
        }
    }

    ZModalScrim {
        onDismissed: root.closeModal()
    }

    ZModalCard {
        id: modalCard
        objectName: "groupCallPickerCard"
        width: Math.min(root.width - Theme.dp(32), Theme.dp(440))
        height: Math.min(root.height - Theme.dp(32), modalCard.contentImplicitHeight + modalCard.contentMargins * 2)
        title: I18n.t("Chọn người tham gia cuộc gọi", "Choose who to call")
        headerDivider: true
        onCloseRequested: root.closeModal()

        ZMultiPickList {
            id: picker
            Layout.fillWidth: true
            Layout.fillHeight: true
            maxCount: root.maxOthers
            searchCornerRadius: Theme.dp(8)
            searchFillColor: ThemeManager.hoverColor
            searchIdleBorderColor: ThemeManager.borderColor
            searchFontPixelSize: Theme.fontSmall
            searchPlaceholder: I18n.t("Tìm thành viên theo tên", "Search members by name")
            searchPlaceholderTextColor: ThemeManager.secondaryTextColor
            listPreferredHeight: root.visibleRows * picker.rowHeight + (root.visibleRows - 1) * picker.listSpacing
            model: memberRoster.shown
            emptyObjectName: "groupCallPickerEmptyState"
            emptyBusy: root.memberCount === 0 && ZaloClient.currentConversationMemberCount > 1
            emptyIconName: root.memberCount === 0 ? "group" : "search"
            emptyTitle: root.memberCount === 0
                        ? (ZaloClient.currentConversationMemberCount > 1
                           ? I18n.t("Đang tải danh sách thành viên…", "Loading members…")
                           : I18n.t("Không có thành viên khác trong nhóm", "No other members in this group"))
                        : I18n.t("Không tìm thấy thành viên phù hợp", "No matching members")
            showFooter: true
            showFooterDivider: true
            onSearchRequested: function(query: string): void {
                root.filterText = query;
                root.updateFilter();
            }

            ZText {
                Layout.fillWidth: true
                text: I18n.t("Đã chọn " + root.selectedCount + "/" + root.maxOthers,
                             root.selectedCount + "/" + root.maxOthers + " selected")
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
                objectName: "groupCallPickerSubmit"
                variant: "primary"
                enabled: root.canCall
                text: I18n.t("Gọi video", "Video call")
                onClicked: root.submit()
            }
        }
    }
}
