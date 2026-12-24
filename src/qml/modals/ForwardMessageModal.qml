pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    visible: ZaloClient.ui.showForwardModal
    anchors.fill: parent
    z: 220

    property string filterText: ""
    readonly property string mode: ZaloClient.ui.forwardMode
    readonly property IdSet sentIds: IdSet {}
    readonly property ForwardTargetModel targetModel: ForwardTargetModel {}
    MemberRoster {
        id: friendRoster
    }

    function closeModal(): void {
        ZaloClient.ui.closeForwardModal()
        picker.clearSearch()
        root.filterText = ""
        picker.clearSelection()
    }


    readonly property IdSet pendingIds: IdSet {}
    readonly property bool canPickMany: root.mode !== "pickContact"

    function sendPicked(): void {
        const ids = picker.selectedIds();
        ZaloClient.sendForwardToMany(ids);
        root.closeModal();
    }

    Connections {
        target: ZaloClient
        function onForwardResult(threadId: string, ok: bool): void {
            root.pendingIds.toggle(threadId);
            if (!ok) return;
            root.sentIds.add(threadId);
        }
    }

    function focusRows(): void {
        if (root.mode === "pickContact") {
            friendList.forceActiveFocus();
            if (friendList.currentIndex < 0 && friendList.count > 0) friendList.currentIndex = 0;
        } else {
            picker.focusList();
        }
    }

    function sendTo(id: string, name: string): void {
        if (id === "" || root.sentIds.contains(id) || root.pendingIds.contains(id)) return;
        if (root.mode === "card") {
            ZaloClient.sendContactCard(id, ZaloClient.ui.forwardCardUid, "");
        } else if (root.mode === "qrImage") {
            ZaloClient.sendFileToConversation(id, ZaloClient.ui.forwardFilePath);
        } else if (root.mode === "pickContact") {
            ZaloClient.sendContactCard(ZaloClient.currentConversationId, id, name);
        } else {
            root.pendingIds.add(id);
            if (root.mode === "messages") ZaloClient.forwardMessagesTo(id);
            else if (root.mode === "share") ZaloClient.shareMessage(id, ZaloClient.ui.forwardSourceMsgId);
            else ZaloClient.forwardMessage(id, ZaloClient.ui.forwardSourceMsgId);
            return;
        }
        root.sentIds.add(id);
        if (root.mode === "pickContact") root.closeModal();
    }

    onModeChanged: root.refreshAll()
    onFilterTextChanged: root.applyFilter()
    Component.onCompleted: {
        root.targetModel.watch(ZaloClient.conversationModel);
        visibleChanged();
    }
    onVisibleChanged: {
        if (visible) {
            picker.clearSearch()
            root.filterText = ""
            root.sentIds.clear()
            picker.clearSelection()
            picker.focusSearch()
        }
        root.refreshAll()
    }

    function loadTargets(): void {
        if (root.visible && root.mode !== "pickContact") root.targetModel.setRows(ZaloClient.conversationsForForward());
        else root.targetModel.clear();
    }

    function loadFriends(): void {
        friendRoster.setShown(root.visible && root.mode === "pickContact" ? ZaloClient.friendsForCard(root.filterText) : ZaloClient.social.noMembers);
    }

    function refreshAll(): void {
        root.loadTargets();
        root.targetModel.filtered.query = root.filterText;
        root.loadFriends();
    }

    function applyFilter(): void {
        if (root.targetModel.stale()) root.loadTargets();
        root.targetModel.filtered.query = root.filterText;
        picker.listView.currentIndex = -1;
        picker.listView.positionViewAtBeginning();
        root.loadFriends();
    }

    ZModalScrim {
        onDismissed: root.closeModal()
    }

    ZModalCard {
        id: card
        width: Math.min(root.width - Theme.dp(32), Theme.dp(480))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(560))
        title: root.mode === "qrImage" ? I18n.t("Chia sẻ mã QR", "Share QR code")
               : root.mode === "card" ? I18n.t("Chia sẻ danh thiếp", "Share contact card")
               : root.mode === "pickContact" ? I18n.t("Gửi danh thiếp", "Send a contact card")
               : root.mode === "share" ? I18n.t("Chia sẻ tin nhắn", "Share message")
               : I18n.t("Chuyển tiếp tin nhắn", "Forward message")
        onCloseRequested: root.closeModal()

        Rectangle {
            Layout.fillWidth: true
            id: forwardPreviewCard
            height: Math.min(68, previewCol.implicitHeight + 16)
            radius: 6
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.borderColor
            border.width: 1

            Rectangle {
                anchors.left: forwardPreviewCard.left
                anchors.top: forwardPreviewCard.top
                anchors.bottom: forwardPreviewCard.bottom
                width: 3
                radius: 1.5
                color: ThemeManager.accentColor
            }

            ColumnLayout {
                id: previewCol
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 2

                ZText {
                    text: root.mode === "message" || root.mode === "messages" ? I18n.t("Nội dung tin nhắn:", "Message content:")
                                                  : I18n.t("Danh thiếp:", "Contact card:")
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }

                ZText {
                    Layout.fillWidth: true
                    text: ZaloClient.ui.forwardSourcePreview !== ""
                          ? ZaloClient.ui.forwardSourcePreview
                          : I18n.t("[Tin nhắn / Tệp đính kèm]", "[Message / Attachment]")
                    elide: Text.ElideRight
                    maximumLineCount: 2
                    wrapMode: Text.Wrap
                }
            }
        }

        ZMultiPickList {
            id: picker
            Layout.fillWidth: true
            Layout.fillHeight: true
            searchObjectName: "forwardSearch"
            listObjectName: "forwardTargetList"
            searchCornerRadius: Theme.dp(6)
            searchIconSize: 16
            searchIdleBorderColor: ThemeManager.borderColor
            searchFocusBorderColor: ThemeManager.accentColor
            searchPlaceholder: root.mode === "pickContact" ? I18n.t("Tìm bạn bè...", "Search friends...")
                                                           : I18n.t("Tìm kiếm hội thoại hoặc liên hệ...", "Search conversations or contacts...")
            searchPlaceholderTextColor: ThemeManager.secondaryTextColor
            searchClearable: true
            searchClearSize: Theme.dp(32)
            searchClearInset: Theme.dp(10)
            searchClearGap: Theme.dp(8)
            searchClearIconColor: ThemeManager.secondaryTextColor
            searchClearTooltip: I18n.t("Xóa nội dung tìm kiếm", "Clear search")
            searchRefocusOnClear: false
            showCountLabel: true
            countText: root.mode === "pickContact" ? I18n.t("Bạn bè", "Friends") : I18n.t("Gần đây", "Recent")
            countFontPixelSize: Theme.fontSmall
            countFontWeight: Font.DemiBold
            listVisible: root.mode !== "pickContact"
            listSpacing: 4
            model: root.targetModel.filtered
            emptyVisible: root.mode !== "pickContact" && picker.count === 0
            emptyWidth: picker.listView.width - 32
            emptyBusy: ZaloClient.isSyncing && root.filterText === ""
            emptyIconName: root.filterText !== "" ? "search" : "chat"
            emptyTitle: (ZaloClient.isSyncing && root.filterText === "")
                        ? I18n.t("Đang tải danh sách trò chuyện…", "Loading conversations…")
                        : (root.filterText !== "" ? I18n.t("Không tìm thấy hội thoại phù hợp", "No matching conversations")
                                                  : I18n.t("Chưa có hội thoại nào", "No conversations yet"))
            showFooter: true
            onSearchRequested: function(query: string): void {
                root.filterText = ZaloClient.social.normalizedQuery(query);
            }
            onRowActivated: function(index: int): void {
                const row = picker.listView.currentItem as TargetRow;
                if (row) row.activate();
            }
            Keys.onDownPressed: function(event: KeyEvent): void {
                root.focusRows();
                event.accepted = true;
            }
            delegate: TargetRow {
                id: targetRow
                required property string convId
                required property string convName
                required property string convAvatar
                required property bool convIsGroup
                required property int convMemberCount
                required property var convMemberAvatars
                required property string convLastMessage
                width: picker.listView.width
                rowId: targetRow.convId
                rowName: targetRow.convName !== "" ? targetRow.convName : (targetRow.convIsGroup ? I18n.t("Nhóm", "Group") : I18n.t("Người dùng Zalo", "Zalo user"))
                rowAvatar: targetRow.convAvatar
                rowIsGroup: targetRow.convIsGroup
                rowMemberCount: targetRow.convMemberCount
                rowMembers: targetRow.convMemberAvatars
                rowSub: targetRow.convLastMessage !== "" ? targetRow.convLastMessage : (targetRow.convIsGroup ? I18n.t("Nhóm", "Group") : I18n.t("Cá nhân", "Direct"))
            }
            listOverlay: [
                ZKeyList {
                    id: friendList
                    onActivated: function(index: int): void {
                        const row = friendList.currentItem as TargetRow;
                        if (row) row.activate();
                    }
                    visible: root.mode === "pickContact"
                    anchors.fill: parent
                    clip: true
                    model: friendRoster.shown
                    spacing: 4
                    T.ScrollBar.vertical: ZScrollBar { active: true; width: 6 }
                    delegate: TargetRow {
                        required property SocialMemberView modelData
                        width: friendList.width
                        rowId: modelData.id
                        rowName: modelData.name
                        rowAvatar: modelData.avatar
                    }
                },
                ZEmptyState {
                    anchors.centerIn: parent
                    visible: root.mode === "pickContact" && friendList.count === 0
                    width: friendList.width - 32
                    busy: ZaloClient.isSyncing && root.filterText === ""
                    iconName: root.filterText !== "" ? "search" : "user_add"
                    title: (ZaloClient.isSyncing && root.filterText === "")
                           ? I18n.t("Đang tải danh sách bạn bè…", "Loading friends…")
                           : (root.filterText !== "" ? I18n.t("Không tìm thấy bạn bè phù hợp", "No matching friends")
                                                     : I18n.t("Chưa có bạn bè nào", "No friends yet"))
                }
            ]

            Item { Layout.fillWidth: true }

            ZButton {
                objectName: "forwardSendPicked"
                visible: root.canPickMany && picker.selectedCount > 0
                variant: "primary"
                text: I18n.t("Gửi (%1)", "Send (%1)").arg(picker.selectedCount)
                onClicked: root.sendPicked()
            }

            ZButton {
                variant: "secondary"
                text: I18n.t("Đóng", "Close")
                onClicked: root.closeModal()
            }
        }

        component TargetRow: Rectangle {
            id: rowItem
            property string rowId: ""
            property string rowName: ""
            property string rowAvatar: ""
            property string rowSub: ""
            property bool rowIsGroup: false
            property var rowMembers: ZaloClient.social.noMembers
            property int rowMemberCount: 0
            property bool rowHidden: false
            readonly property bool sent: root.sentIds.count > 0 && root.sentIds.contains(rowItem.rowId)
            readonly property bool pending: root.pendingIds.count > 0 && root.pendingIds.contains(rowItem.rowId)
            readonly property bool picked: picker.isSelected(rowItem.rowId)
            function activate(): void {
                root.sendTo(rowItem.rowId, rowItem.rowName);
            }
            radius: 8
            color: (rowHover.containsMouse || (ListView.isCurrentItem && ListView.view.activeFocus)) ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            visible: !rowItem.rowHidden
            height: visible ? 52 : 0

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 10
                Rectangle {
                    objectName: "forwardPickMark"
                    visible: root.canPickMany
                    Layout.preferredWidth: Theme.dp(20)
                    Layout.preferredHeight: Theme.dp(20)
                    radius: width / 2
                    color: rowItem.picked ? Theme.zaloBlue : "transparent"
                    border.width: rowItem.picked ? 0 : 1
                    border.color: ThemeManager.borderColor
                    ZIcon {
                        anchors.centerIn: parent
                        visible: rowItem.picked
                        name: "check"
                        size: 14
                        color: Theme.textOnColor
                    }
                }
                ZAvatar {
                    size: 38
                    avatarUrl: rowItem.rowAvatar
                    name: rowItem.rowName
                    isGroup: rowItem.rowIsGroup
                    memberCount: rowItem.rowMemberCount
                    memberAvatars: rowItem.rowMembers
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    ZText {
                        Layout.fillWidth: true
                        text: rowItem.rowName
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    ZText {
                        visible: rowItem.rowSub.length > 0
                        Layout.fillWidth: true
                        text: TextUtils.flattenLines(rowItem.rowSub)
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                        elide: Text.ElideRight
                        wrapMode: Text.NoWrap
                        maximumLineCount: 1
                    }
                }
                ZButton {
                    variant: rowItem.sent ? "secondary" : "primary"
                    enabled: !rowItem.sent && !rowItem.pending
                    text: rowItem.sent ? I18n.t("Đã gửi", "Sent")
                          : rowItem.pending ? I18n.t("Đang gửi", "Sending") : I18n.t("Gửi", "Send")
                    onClicked: root.sendTo(rowItem.rowId, rowItem.rowName)
                }
            }
            MouseArea {
                id: rowHover
                anchors.fill: parent
                z: -1
                hoverEnabled: true
                cursorShape: root.canPickMany && !rowItem.sent ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: if (root.canPickMany && !rowItem.sent && !rowItem.pending) picker.toggleId(rowItem.rowId)
            }
        }
    }
}
