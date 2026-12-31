pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: popups

    required property real chatColumnWidth
    required property bool headerSearchOverflow
    required property bool canAddMembers
    required property bool toolsOnTop
    required property bool attachHovered
    required property bool isFormattingActive
    required property Item composerBox
    required property ZTextArea input
    required property int selectedCount

    signal searchRequested()
    signal addToGroupsRequested()
    signal toolRequested(string toolId)
    signal styleChosen(string st)
    signal jumpRequested(string msgId, string cliMsgId, int after)
    signal viewerRequested(string msgId)
    signal selectionRequested(string msgId)
    signal saveImageRequested(string url)
    signal saveFileRequested(string url, string name)
    signal deleteSelectedAccepted()

    property string reactionMsgId: ""
    readonly property ReactionDetailView reactionView: popups.reactionMsgId !== "" ? ZaloClient.reactionBoard.detailView(popups.reactionMsgId) : null
    Binding { target: popups.reactionView; when: popups.reactionView !== null; property: "tab"; value: popups.reactionTab }
    property string reactionTab: ""
    property list<string> seenDetailsUids: []

    property real mapPickerLat: 0
    property real mapPickerLng: 0
    property string mapPickerLabel: ""
    property string mapPickerFallbackHref: ""

    property string deleteEveryoneMsgId: ""
    property string reportText: ""
    property string translateMsgId: ""
    property string translateText: ""

    property string pinDetailTopicId: ""
    property var pinMenuTopicValue: ({})
    property int pinMenuTopicIndex: 0
    property var menuMessage: null

    Timer { id: composerRepositionTimer; interval: 0; onTriggered: popups.repositionComposerMore() }

    onChatColumnWidthChanged: popups.repositionComposerMore()
    onWidthChanged: popups.repositionComposerMore()
    onHeightChanged: popups.repositionComposerMore()

    function mappedPoint(item: Item, x: real, y: real): point {
        return popups.mapFromItem(item, x, y);
    }

    function placePopup(menu: ZPopupBase, px: real, py: real): void {
        const w = menu.width;
        const h = Math.max(menu.height, menu.implicitHeight);
        const x = px + w > popups.width - 8 ? px - w : px;
        const y = py + h > popups.height - 8 ? py - h : py;
        menu.x = Math.max(8, Math.min(x, popups.width - w - 8));
        menu.y = Math.max(8, Math.min(y, popups.height - h - 8));
    }

    function placeComposerMore(menu: ComposerMoreMenu, anchor: Item): void {
        if (!popups.toolsOnTop || !anchor || !anchor.visible) return;
        const h = Math.max(menu.height, menu.implicitHeight);
        const ax = PopupPlacement.aboveLeft(anchor, popups, menu.width, popups.chatColumnWidth, Theme.menuGap);
        const ay = PopupPlacement.aboveTop(anchor, popups, h, Theme.menuGap);
        menu.anchoredX = ax;
        menu.anchoredY = ay;
    }

    function repositionComposerMore(): void {
        const menu = composerMoreMenuLazy.item as ComposerMoreMenu;
        if (menu && menu.opened) popups.placeComposerMore(menu, menu.anchorItem);
    }

    readonly property alias composerMoreOpened: composerMoreMenuLazy.opened
    readonly property alias reactionDetailsOpened: reactionPopupLazy.opened
    function closeComposerMoreSoon(): void {
        if (composerMoreMenuLazy.item) (composerMoreMenuLazy.item as ComposerMoreMenu).scheduleClose();
    }
    function closeReactionDetails(): void { reactionPopupLazy.close(); }
    function closePinDetail(): void { pinDetailLazy.close(); }

    function openDeleteSelected(): void { deleteSelectedDialogLazy.open(); }

    function openHeaderMore(anchor: Item): void {
        const menu = headerMoreMenuLazy.ensure() as ZPopupMenu;
        const p = popups.mappedPoint(anchor, anchor.width, anchor.height);
        const menuWidth = menu.width;
        popups.placePopup(menu, p.x - menuWidth, p.y + 4);
        menu.open();
    }

    function openComposerMore(anchor: Item): void {
        const menu = composerMoreMenuLazy.ensure() as ComposerMoreMenu;
        menu.anchorItem = anchor;
        popups.placeComposerMore(menu, anchor);
        menu.open();
        composerRepositionTimer.restart();
    }

    function openMapPicker(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void {
        popups.mapPickerLat = lat;
        popups.mapPickerLng = lng;
        popups.mapPickerLabel = label;
        popups.mapPickerFallbackHref = fallbackHref;
        const menu = mapPickerMenuLazy.ensure() as ZPopupMenu;
        const p = popups.mappedPoint(anchor, 0, anchor.height + Theme.dp(4));
        popups.placePopup(menu, p.x, p.y);
        menu.open();
    }

    function openReactionDetails(msgId: string, anchor: Item): void {
        popups.reactionMsgId = msgId;
        popups.reactionTab = "";
        ZaloClient.reactionBoard.detailView(msgId);
        const popup = reactionPopupLazy.ensure() as ReactionDetailsPopup;
        const pill = anchor as ChatReactionPill;
        const h = anchor.height;
        const p = popups.mappedPoint(anchor, anchor.width / 2, 0);
        popup.openAt(pill, p.x, p.y, p.y + h);
    }

    function openSeenDetails(uids: list<string>): void {
        popups.seenDetailsUids = uids || [];
        seenPopupLazy.open();
    }

    function openQuickMessage(): void {
        quickMsgPopupLazy.open();
    }

    function openQuickMessageWithText(text: string): void {
        popups.openQuickMessage();
        (quickMsgPopupLazy.item as ChatQuickMessagePopup).openQuickForm(0, "", text);
    }

    function openReminder(): void {
        reminderPopupLazy.open();
    }

    function openTool(toolId: string): void {
        if (toolId === "Reminder") popups.openReminder();
        else if (toolId === "QuickMessage") popups.openQuickMessage();
        else if (toolId === "Note") createNoteDialogLazy.open();
    }

    function requestTranslation(msgId: string, text: string): void {
        if (ZaloClient.translator.mode !== "ask") {
            ZaloClient.translator.translate(msgId, text);
            return;
        }
        popups.translateMsgId = msgId;
        popups.translateText = text;
        translateConsentDialogLazy.open();
    }

    function openFormatMenu(kind: string, anchor: Item): void {
        const menu = (kind === "size" ? fontSizePopupLazy.ensure() : textColorPopupLazy.ensure()) as ZPopupMenu;
        menu.parent = anchor;
        menu.x = 0;
        menu.y = -menu.implicitHeight - 6;
        menu.open();
    }

    function openMessageMenu(item: Item, msg: var, mx: real, my: real): void {
        popups.menuMessage = null;
        popups.menuMessage = msg;
        const menu = messageMenuLazy.ensure() as ChatMessageMenu;
        if (!menu.hasRows) return;
        const p = popups.mappedPoint(item, mx, my);
        popups.placePopup(menu, p.x, p.y);
        menu.open();
    }

    function openPinDetail(topicId: string): void {
        if (topicId === "") return;
        popups.pinDetailTopicId = "";
        popups.pinDetailTopicId = topicId;
        pinDetailLazy.open();
    }

    function copyPinText(text: string): void {
        ZaloClient.copyText(text);
        ZaloClient.showNotice(I18n.t("Đã sao chép", "Copied"));
    }

    function openPinMenu(topic: var, index: int, anchorItem: Item): void {
        popups.pinMenuTopicValue = topic;
        popups.pinMenuTopicIndex = index;
        const menu = pinItemMenuLazy.ensure() as ZPopupMenu;
        const p = popups.mappedPoint(anchorItem, anchorItem.width, anchorItem.height);
        popups.placePopup(menu, p.x - menu.width, p.y + 4);
        menu.open();
    }

    LazyPopup {
        id: headerMoreMenuLazy
        destroyOnClose: true
        ChatHeaderMoreMenu {
            searchOverflow: popups.headerSearchOverflow
            canAddMembers: popups.canAddMembers
            onSearchRequested: popups.searchRequested()
            onAddToGroupsRequested: popups.addToGroupsRequested()
        }
    }

    LazyPopup {
        id: composerMoreMenuLazy
        ComposerMoreMenu {
            toolsOnTop: popups.toolsOnTop
            composerTop: PopupPlacement.mapY(popups.composerBox, popups, 0, 0)
            composerBox: popups.composerBox
            attachHovered: popups.attachHovered
            isFormattingActive: popups.isFormattingActive
            onRepositionRequested: popups.repositionComposerMore()
            onToolRequested: function(toolId: string): void { popups.toolRequested(toolId); }
        }
    }

    LazyPopup {
        id: pinDetailLazy
        destroyOnClose: true
        PinDetailPopup {
            topicId: popups.pinDetailTopicId
            hostWidth: popups.width
            hostHeight: popups.height
            onJumpRequested: function(msgId: string, cliMsgId: string): void {
                popups.jumpRequested(msgId, cliMsgId, ChatRevealFlow.ClosePin);
            }
            onCopyRequested: function(text: string): void {
                popups.copyPinText(text);
            }
        }
    }

    LazyPopup {
        id: pinItemMenuLazy
        destroyOnClose: true
        ZPopupMenu {
            id: pinItemMenu
            objectName: "pinItemMenu"
            PinTopicView {
                id: pinMenuTopic
                source: pinItemMenu.topic
            }
            readonly property var topic: popups.pinMenuTopicValue
            readonly property int topicIndex: popups.pinMenuTopicIndex
            readonly property string topicId: pinMenuTopic.topicId
            readonly property string topicMsgId: pinMenuTopic.msgId
            readonly property string topicCliMsgId: pinMenuTopic.cliMsgId
            readonly property string topicTitle: pinMenuTopic.title
            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                ZMenuRow {
                    visible: pinItemMenu.topicMsgId !== ""
                    icon: "open_external"
                    label: I18n.t("Xem trong chat", "Show in chat")
                    onTriggered: popups.jumpRequested(pinItemMenu.topicMsgId, pinItemMenu.topicCliMsgId, ChatRevealFlow.CollapsePin)
                }
                ZMenuRow {
                    visible: pinItemMenu.topicTitle !== ""
                    icon: "copy"
                    label: I18n.t("Sao chép", "Copy")
                    onTriggered: popups.copyPinText(ZaloClient.pins.detailText(pinItemMenu.topicId) || pinItemMenu.topicTitle)
                }
                ZMenuRow {
                    visible: pinItemMenu.topicIndex > 0
                    icon: "vertical_align_top"
                    label: I18n.t("Đưa lên đầu", "Pin to top")
                    onTriggered: ZaloClient.pins.moveToTop(pinItemMenu.topicId)
                }
                ZMenuRow {
                    icon: "pin"
                    danger: true
                    label: I18n.t("Bỏ ghim", "Unpin")
                    onTriggered: ZaloClient.pins.unpin(pinItemMenu.topicId)
                }
            }
        }
    }

    LazyPopup {
        id: reactionPopupLazy
        ReactionDetailsPopup {
            messageId: popups.reactionMsgId
            view: popups.reactionView
            tab: popups.reactionTab
            areaWidth: popups.width
            areaHeight: popups.height
            onTabSelected: function(emoji: string): void { popups.reactionTab = emoji; }
        }
    }

    LazyPopup {
        id: seenPopupLazy
        destroyOnClose: true
        SeenByPopup {
            uids: popups.seenDetailsUids
            areaWidth: popups.width
            areaHeight: popups.height
        }
    }

    LazyPopup {
        id: mapPickerMenuLazy
        destroyOnClose: true
        ZHoverMenu {
            objectName: "locationMapPickerMenu"
            closeOnLeave: false
            minMenuWidth: Theme.dp(180)
            ChatMapProviderRows {
                namePrefix: "mapPickItem_"
                onChosen: function(provider: string): void {
                    ZaloClient.links.openLocationInMap(provider, popups.mapPickerLat, popups.mapPickerLng,
                                                 popups.mapPickerLabel, popups.mapPickerFallbackHref);
                }
            }
        }
    }

    LazyPopup {
        id: messageMenuLazy
        destroyOnClose: true
        ChatMessageMenu {
            input: popups.input
            pickedMessage: popups.menuMessage
            onViewerRequested: function(msgId: string): void { popups.viewerRequested(msgId); }
            onSelectionRequested: function(msgId: string): void { popups.selectionRequested(msgId); }
            onQuickMessageRequested: function(text: string): void { popups.openQuickMessageWithText(text); }
            onTranslateRequested: function(msgId: string, text: string): void { popups.requestTranslation(msgId, text); }
            onSaveImageRequested: function(url: string): void { popups.saveImageRequested(url); }
            onSaveFileRequested: function(url: string, name: string): void { popups.saveFileRequested(url, name); }
            onDeleteForEveryoneRequested: function(msgId: string): void {
                popups.deleteEveryoneMsgId = msgId;
                deleteEveryoneDialogLazy.open();
            }
            onReportRequested: function(text: string): void {
                popups.reportText = text;
                reportDialogLazy.open();
            }
        }
    }

    LazyPopup {
        id: fontSizePopupLazy
        destroyOnClose: true
        ComposerFontSizePopup {
            onStyleChosen: function(st: string): void { popups.styleChosen(st); }
        }
    }

    LazyPopup {
        id: textColorPopupLazy
        destroyOnClose: true
        ComposerTextColorPopup {
            onStyleChosen: function(st: string): void { popups.styleChosen(st); }
        }
    }

    LazyPopup {
        id: quickMsgPopupLazy
        destroyOnClose: true
        ChatQuickMessagePopup {
            host: popups
            input: popups.input
        }
    }

    LazyPopup {
        id: reminderPopupLazy
        destroyOnClose: true
        ChatReminderPopup {
            objectName: "reminderPopup"
            host: popups
            input: popups.input
        }
    }

    ZLazyConfirm {
        id: deleteEveryoneDialogLazy
        dialogName: "deleteEveryoneDialog"
        danger: true
        title: I18n.t("Xóa tin nhắn với mọi người?", "Delete for everyone?")
        message: I18n.t("Tin nhắn sẽ bị xóa khỏi nhóm với tất cả thành viên.", "The message is removed from the group for every member.")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.removal.deleteMessageForEveryone(popups.deleteEveryoneMsgId)
    }

    ZLazyConfirm {
        id: reportDialogLazy
        dialogName: "reportMessageConfirmDialog"
        maxWidth: 340
        danger: true
        title: I18n.t("Báo cáo tin nhắn này?", "Report this message?")
        message: I18n.t("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review.")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, ZaloClient.currentConversationIsGroup, 0, popups.reportText)
    }

    ZLazyConfirm {
        id: translateConsentDialogLazy
        dialogName: "translateConsentDialog"
        title: I18n.t("Dịch tin nhắn bằng Google?", "Translate messages with Google?")
        message: I18n.t("Nội dung tin bạn chọn dịch sẽ được gửi tới Google. Zalos không gửi tin nào khác. Bạn có thể tắt trong Cài đặt → Trò chuyện.",
                        "The text of messages you choose to translate is sent to Google. Zalos sends no other messages. You can turn this off in Settings → Chat.")
        okText: I18n.t("Đồng ý và dịch", "Agree and translate")
        onAccepted: {
            ZaloClient.translator.acceptConsent();
            ZaloClient.translator.translate(popups.translateMsgId, popups.translateText);
        }
    }

    LazyPopup {
        id: createNoteDialogLazy
        ZConfirmDialog {
            id: createNoteDialog
            objectName: "createNoteDialog"
            parent: popups
            maxWidth: 360
            title: I18n.t("Tạo ghi chú", "Create note")
            okText: I18n.t("Tạo", "Create")
            okEnabled: TextUtils.trimmed(createNoteInput.text) !== ""
            onAboutToShow: createNoteInput.text = ""
            onOpened: createNoteInput.forceActiveFocus()
            onAccepted: ZaloClient.pins.createNote(TextUtils.trimmed(createNoteInput.text))
            ZTextField {
                id: createNoteInput
                objectName: "createNoteInput"
                Layout.fillWidth: true
                placeholderText: I18n.t("Nội dung ghi chú", "Note text")
            }
        }
    }

    ZLazyConfirm {
        id: deleteSelectedDialogLazy
        dialogName: "deleteSelectedDialog"
        danger: true
        title: I18n.t("Xóa %1 tin nhắn ở phía bạn?", "Delete %1 messages for you?").arg(popups.selectedCount)
        message: I18n.t("Người khác vẫn thấy các tin nhắn này.", "Other people still see these messages.")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: popups.deleteSelectedAccepted()
    }
}
