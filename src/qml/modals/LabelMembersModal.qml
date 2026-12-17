pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: root
    objectName: "labelMembersDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.dp(420), T.Overlay.overlay.width - Theme.dp(32))
    title: I18n.t("Hội thoại trong thẻ “%1”", "Chats in “%1”").arg(root.labelName)
    contentSpacing: Theme.dp(10)
    onClosed: ZaloClient.ui.closeLabelMembers()

    readonly property int labelId: ZaloClient.ui.labelMembersId
    readonly property LabelView currentLabel: {
        ZaloClient.labelRows.revision;
        return ZaloClient.labelRows.labelById(root.labelId);
    }
    readonly property string labelName: root.currentLabel !== null ? root.currentLabel.text : ""
    readonly property LabelCandidateModel candidateModel: LabelCandidateModel {}

    function save(): void {
        const lid = root.labelId;
        const ids = picker.selectedIds();
        ZaloClient.labels.setMembers(lid, ids);
        ZaloClient.ui.closeLabelMembers();
    }

    Component.onCompleted: {
        root.candidateModel.setRows(ZaloClient.labelMemberCandidates());
        picker.replaceSelection(root.candidateModel.idsForLabel(root.labelId));
        root.open();
    }

    ZMultiPickList {
        id: picker
        Layout.fillWidth: true
        searchObjectName: "labelMembersSearch"
        searchShowIcon: false
        searchPlaceholder: I18n.t("Tìm hội thoại", "Search chats")
        showCountLabel: true
        countObjectName: "labelMembersCount"
        countText: I18n.t("Đã chọn %1 hội thoại", "%1 chats selected").arg(picker.selectedCount)
        listObjectName: "labelMembersList"
        listPreferredHeight: Theme.dp(340)
        model: root.candidateModel.filtered
        emptyWidth: picker.listView.contentItem.width - Theme.dp(24)
        emptyIconName: "search"
        emptyTitle: I18n.t("Không tìm thấy hội thoại", "No matching chats")
        showFooter: true
        onSearchRequested: function(query: string): void { root.candidateModel.filtered.query = query; }

        delegate: ZPickRow {
            id: memberRow
            required property string convId
            required property string convName
            required property string convAvatar
            required property bool convIsGroup
            readonly property bool chosen: picker.isSelected(memberRow.convId)
            width: picker.listView.width
            checked: memberRow.chosen
            avatarUrl: memberRow.convAvatar
            name: memberRow.convName
            title: memberRow.convName !== "" ? memberRow.convName
                   : (memberRow.convIsGroup ? I18n.t("Nhóm chưa đặt tên", "Unnamed group") : I18n.t("Người dùng Zalo", "Zalo user"))
            isGroup: memberRow.convIsGroup
            onToggled: picker.toggleId(memberRow.convId)
        }

        Item { Layout.fillWidth: true }

        ZButton {
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            onClicked: ZaloClient.ui.closeLabelMembers()
        }

        ZButton {
            objectName: "labelMembersSave"
            variant: "primary"
            text: I18n.t("Lưu", "Save")
            onClicked: root.save()
        }
    }
}
