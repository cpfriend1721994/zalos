pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    cardName: "groupCallPickerCard"
    cardWidth: Theme.dp(440)
    edgeMargin: Theme.dp32
    title: root.inviting ? I18n.t("Thêm người vào cuộc gọi", "Add people to the call")
                         : I18n.t("Chọn người tham gia cuộc gọi", "Choose who to call")
    headerDivider: true
    onCloseRequested: ZaloClient.ui.closeGroupCallPicker()
    readonly property string groupId: ZaloClient.ui.groupCallPickerId

    readonly property bool inviting: ZaloClient.ui.groupCallInviting
    readonly property int maxOthers: root.inviting ? ZaloClient.calls.inviteRoom : 7
    readonly property int memberCount: memberRoster.allCount
    readonly property int selectedCount: picker.selectedCount
    MemberRoster {
        id: memberRoster
    }
    property string filterText: ""
    property bool rosterLoaded: false
    readonly property bool canCall: root.selectedCount > 0 && root.selectedCount <= root.maxOthers
    readonly property bool loadingMembers: root.inviting ? !root.rosterLoaded : ZaloClient.currentConversationMemberCount > 1
    readonly property int visibleRows: Math.max(3, Math.min(7, picker.count))

    function loadMembers(): void {
        memberRoster.setAll(ZaloClient.groupCallCandidates(root.groupId));
        root.rosterLoaded = ZaloClient.groupRosterLoaded(root.groupId);
        if (root.inviting) picker.replaceSelection(memberRoster.present(picker.selectedIds()));
        root.updateFilter();
    }

    function updateFilter(): void {
        memberRoster.filterByName(root.filterText);
    }

    function resetState(): void {
        root.filterText = "";
        picker.clearSearch();
        root.loadMembers();
        if (!root.inviting && memberRoster.allCount <= root.maxOthers) picker.replaceSelection(memberRoster.ids());
        else picker.clearSelection();
    }

    function submit(): void {
        if (root.canCall) ZaloClient.submitGroupCallPicker(picker.selectedIds());
    }

    Component.onCompleted: root.resetState()
    onGroupIdChanged: if (root.groupId !== "") root.resetState()
    onInvitingChanged: if (root.groupId !== "") root.resetState()

    Connections {
        target: ZaloClient
        function onGroupMembersChanged(changedId: string): void {
            if (changedId === root.groupId) root.loadMembers();
        }
    }

    Connections {
        target: ZaloClient.calls
        enabled: root.inviting
        function onInviteChanged(): void {
            root.loadMembers();
        }
    }

    ZMultiPickList {
        id: picker
        Layout.fillWidth: true
        Layout.fillHeight: true
        maxCount: Math.max(1, root.maxOthers)
        searchCornerRadius: Theme.dp8
        searchFillColor: ThemeManager.hoverColor
        searchIdleBorderColor: ThemeManager.borderColor
        searchFontPixelSize: Theme.fontCaption
        searchPlaceholder: I18n.t("Tìm thành viên theo tên", "Search members by name")
        searchPlaceholderTextColor: ThemeManager.secondaryTextColor
        listPreferredHeight: root.visibleRows * picker.rowHeight + (root.visibleRows - 1) * picker.listSpacing
        model: memberRoster.shown
        emptyObjectName: "groupCallPickerEmptyState"
        emptyBusy: root.memberCount === 0 && root.loadingMembers
        emptyIconName: root.memberCount === 0 ? "group" : "search"
        emptyTitle: root.memberCount === 0
                    ? (root.loadingMembers
                       ? I18n.t("Đang tải danh sách thành viên…", "Loading members…")
                       : root.inviting ? I18n.t("Không có thành viên nào để mời", "No members to invite")
                                       : I18n.t("Không có thành viên khác trong nhóm", "No other members in this group"))
                    : I18n.t("Không tìm thấy thành viên phù hợp", "No matching members")
        showFooter: true
        showFooterDivider: true
        onSearchRequested: function(query: string): void {
            root.filterText = query;
            root.updateFilter();
        }

        ZHint {
            Layout.fillWidth: true
            text: I18n.t("Đã chọn " + root.selectedCount + "/" + root.maxOthers,
                         root.selectedCount + "/" + root.maxOthers + " selected")
            elide: Text.ElideRight
        }

        ZButton {
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.ui.closeGroupCallPicker()
        }

        ZButton {
            objectName: "groupCallPickerSubmit"
            variant: "primary"
            enabled: root.canCall
            text: root.inviting ? I18n.t("Mời", "Invite") : I18n.t("Gọi video", "Video call")
            onClicked: root.submit()
        }
    }
}
