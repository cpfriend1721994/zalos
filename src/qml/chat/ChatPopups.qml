pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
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
    signal imageRequested()
    signal fileRequested()
    signal drawingRequested()
    signal formattingToggleRequested()
    signal styleChosen(string st)
    signal jumpRequested(string msgId, string cliMsgId, int after)
    signal viewerRequested(string msgId)
    signal selectionRequested(string msgId)
    signal saveImageRequested()
    signal saveFileRequested()
    signal deleteSelectedAccepted()

    MessageMenuMessageView { id: menuSource }
    MessageMenuInfoView { id: menuInfoSource }

    property string menuMessageId: ""
    property string menuMessageText: ""
    property bool menuMessageIsMine: false
    property string menuMessageType: ""
    property string menuMessageUrl: ""

    property string reactionMsgId: ""
    readonly property ReactionDetailView reactionView: ZaloClient.reactionBoard.detailView(popups.reactionMsgId)
    Binding { target: popups.reactionView; property: "tab"; value: popups.reactionTab }
    property string reactionTab: ""
    property list<string> seenDetailsUids: []

    property real mapPickerLat: 0
    property real mapPickerLng: 0
    property string mapPickerLabel: ""
    property string mapPickerFallbackHref: ""

    property string deleteEveryoneMsgId: ""
    property string translateMsgId: ""
    property string translateText: ""

    property string pinDetailTopicId: ""
    property var pinMenuTopicValue: ({})
    property int pinMenuTopicIndex: 0

    property ZPopupMenu headerMoreMenuItem: null
    property ComposerMoreMenu composerMoreMenuItem: null
    property PinDetailPopup pinDetailItem: null
    property ZPopupMenu pinMenuItem: null
    property ReactionDetailsPopup reactionPopupItem: null
    property ZPopup seenPopupItem: null
    property ZPopupMenu mapPickerMenuItem: null
    property ChatMessageMenu messageMenuItem: null
    property ZPopupMenu fontSizePopupItem: null
    property ZPopupMenu textColorPopupItem: null
    property ZPopup quickMsgPopupItem: null
    property ZPopup reminderPopupItem: null
    property ZConfirmDialog deleteEveryoneDialogItem: null
    property ZConfirmDialog translateConsentDialogItem: null
    property ZConfirmDialog createNoteDialogItem: null
    property ZConfirmDialog deleteSelectedDialogItem: null

    Timer { id: composerRepositionTimer; interval: 0; onTriggered: popups.repositionComposerMore() }

    onChatColumnWidthChanged: popups.repositionComposerMore()
    onWidthChanged: popups.repositionComposerMore()
    onHeightChanged: popups.repositionComposerMore()

    function mappedPoint(item: Item, x: real, y: real): point {
        return popups.mapFromItem(item, x, y);
    }

    function placePopup(menu: T.Popup, px: real, py: real): void {
        const w = menu.width;
        const h = Math.max(menu.height, menu.implicitHeight);
        const x = px + w > popups.width - 8 ? px - w : px;
        const y = py + h > popups.height - 8 ? py - h : py;
        menu.x = Math.max(8, Math.min(x, popups.width - w - 8));
        menu.y = Math.max(8, Math.min(y, popups.height - h - 8));
    }

    function placeComposerMore(menu: ComposerMoreMenu, anchor: Item): void {
        if (!popups.toolsOnTop || !anchor || !anchor.visible) return;
        const px = PopupPlacement.mapX(anchor, popups, 0, 0);
        const py = PopupPlacement.mapY(anchor, popups, 0, 0);
        const h = Math.max(menu.height, menu.implicitHeight);
        const w = menu.width;
        const x = px + w > popups.chatColumnWidth - Theme.menuGap ? px - w : px;
        const ax = Math.max(8, Math.min(x, popups.chatColumnWidth - w - Theme.menuGap));
        const ay = Math.max(8, Math.min(py - h - Theme.menuGap, popups.height - h - 8));
        menu.anchoredX = ax;
        menu.anchoredY = ay;
    }

    function repositionComposerMore(): void {
        const menu = popups.composerMoreMenuItem;
        if (menu && menu.opened) popups.placeComposerMore(menu, menu.anchorItem);
    }

    function ensureComposerMore(): void {
        if (!popups.composerMoreMenuItem) popups.composerMoreMenuItem = composerMoreMenuComponent.createObject(popups, { parent: popups }) as ComposerMoreMenu;
    }

    function headerMorePopup(): ZPopupMenu {
        if (!popups.headerMoreMenuItem) popups.headerMoreMenuItem = headerMoreMenuComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.headerMoreMenuItem;
    }

    function pinDetailWindow(): PinDetailPopup {
        if (!popups.pinDetailItem) popups.pinDetailItem = pinDetailComponent.createObject(popups) as PinDetailPopup;
        return popups.pinDetailItem;
    }

    function pinMenuPopup(): ZPopupMenu {
        if (!popups.pinMenuItem) popups.pinMenuItem = pinItemMenuComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.pinMenuItem;
    }

    function reactionPopupWindow(): ReactionDetailsPopup {
        if (!popups.reactionPopupItem) popups.reactionPopupItem = reactionPopupComponent.createObject(popups, { parent: popups }) as ReactionDetailsPopup;
        return popups.reactionPopupItem;
    }

    function seenPopupWindow(): ZPopup {
        if (!popups.seenPopupItem) popups.seenPopupItem = seenPopupComponent.createObject(popups, { parent: popups }) as ZPopup;
        return popups.seenPopupItem;
    }

    function mapPickerMenuPopup(): ZPopupMenu {
        if (!popups.mapPickerMenuItem) popups.mapPickerMenuItem = mapPickerMenuComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.mapPickerMenuItem;
    }

    function messageMenuPopup(): ChatMessageMenu {
        if (!popups.messageMenuItem) popups.messageMenuItem = messageMenuComponent.createObject(popups, { parent: popups }) as ChatMessageMenu;
        return popups.messageMenuItem;
    }

    function fontSizeMenu(): ZPopupMenu {
        if (!popups.fontSizePopupItem) popups.fontSizePopupItem = fontSizePopupComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.fontSizePopupItem;
    }

    function textColorMenu(): ZPopupMenu {
        if (!popups.textColorPopupItem) popups.textColorPopupItem = textColorPopupComponent.createObject(popups, { parent: popups }) as ZPopupMenu;
        return popups.textColorPopupItem;
    }

    function deleteEveryonePopup(): ZConfirmDialog {
        if (!popups.deleteEveryoneDialogItem) popups.deleteEveryoneDialogItem = deleteEveryoneDialogComponent.createObject(popups, { parent: popups }) as ZConfirmDialog;
        return popups.deleteEveryoneDialogItem;
    }

    function deleteSelectedPopup(): ZConfirmDialog {
        if (!popups.deleteSelectedDialogItem) popups.deleteSelectedDialogItem = deleteSelectedDialogComponent.createObject(popups, { parent: popups }) as ZConfirmDialog;
        return popups.deleteSelectedDialogItem;
    }

    function openHeaderMore(anchor: Item): void {
        const menu = popups.headerMorePopup();
        const p = popups.mappedPoint(anchor, anchor.width, anchor.height);
        const menuWidth = menu.width;
        popups.placePopup(menu, p.x - menuWidth, p.y + 4);
        menu.open();
    }

    function openComposerMore(anchor: Item): void {
        popups.ensureComposerMore();
        const menu = popups.composerMoreMenuItem;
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
        const menu = popups.mapPickerMenuPopup();
        const p = popups.mappedPoint(anchor, 0, anchor.height + Theme.dp(4));
        popups.placePopup(menu, p.x, p.y);
        menu.open();
    }

    function openReactionDetails(msgId: string, anchor: Item): void {
        popups.reactionMsgId = msgId;
        popups.reactionTab = "";
        ZaloClient.reactionBoard.detailView(msgId);
        const popup = popups.reactionPopupWindow();
        const pill = anchor as ChatReactionPill;
        const h = anchor.height;
        const p = popups.mappedPoint(anchor, anchor.width / 2, 0);
        popup.openAt(pill, p.x, p.y, p.y + h);
    }

    function openSeenDetails(uids: list<string>): void {
        popups.seenDetailsUids = uids || [];
        popups.seenPopupWindow().open();
    }

    function openQuickMessage(): void {
        if (!popups.quickMsgPopupItem) popups.quickMsgPopupItem = quickMsgPopupComponent.createObject(popups, { parent: popups }) as ZPopup;
        popups.quickMsgPopupItem.open();
    }

    function openQuickMessageWithText(text: string): void {
        popups.openQuickMessage();
        (popups.quickMsgPopupItem as ChatQuickMessagePopup).openQuickForm(0, "", text);
    }

    function openReminder(): void {
        if (!popups.reminderPopupItem) popups.reminderPopupItem = reminderPopupComponent.createObject(popups, { parent: popups }) as ZPopup;
        popups.reminderPopupItem.open();
    }

    function openCreateNote(): void {
        if (!popups.createNoteDialogItem) popups.createNoteDialogItem = createNoteDialogComponent.createObject(popups, { parent: popups }) as ZConfirmDialog;
        popups.createNoteDialogItem.open();
    }

    function requestTranslation(msgId: string, text: string): void {
        if (ZaloClient.translator.mode !== "ask") {
            ZaloClient.translator.translate(msgId, text);
            return;
        }
        popups.translateMsgId = msgId;
        popups.translateText = text;
        if (!popups.translateConsentDialogItem) popups.translateConsentDialogItem = translateConsentDialogComponent.createObject(popups, { parent: popups }) as ZConfirmDialog;
        popups.translateConsentDialogItem.open();
    }

    function openFormatPopup(popup: ZPopupMenu, anchor: Item): void {
        popup.parent = anchor;
        popup.x = 0;
        popup.y = -popup.implicitHeight - 6;
        popup.open();
    }

    function openMessageMenu(item: Item, msg: var, mx: real, my: real): void {
        menuSource.source = msg;
        menuInfoSource.source = ZaloClient.chatController.menuInfoFor(menuSource.messageId);
        if (!menuInfoSource.hasMenu) return;
        const menu = popups.messageMenuPopup();
        menu.canReact = menuInfoSource.canReact;
        menu.canReply = menuInfoSource.canReply;
        menu.canForward = menuInfoSource.canForward;
        menu.canCopy = menuInfoSource.canCopy;
        menu.albumCount = menuInfoSource.albumCount;
        menu.messageHasCoords = menuInfoSource.hasCoords;
        menu.messageLat = menuInfoSource.lat;
        menu.messageLng = menuInfoSource.lng;
        menu.messageBankBin = Math.round(menuInfoSource.bankBin);
        menu.messageBankName = menuInfoSource.bankName;
        menu.messageBankAccount = menuInfoSource.bankAccount;
        menu.messageBankHolder = menuInfoSource.bankHolder;
        popups.menuMessageId = menuSource.messageId;
        popups.menuMessageText = menuSource.text;
        popups.menuMessageIsMine = menuSource.isMine;
        popups.menuMessageType = menuSource.messageType;
        popups.menuMessageUrl = menuSource.url;
        menu.canModerate = ZaloClient.canModerateCurrent();
        const p = popups.mappedPoint(item, mx, my);
        popups.placePopup(menu, p.x, p.y);
        menu.open();
    }

    function openPinDetail(topicId: string): void {
        if (topicId === "") return;
        popups.pinDetailTopicId = "";
        popups.pinDetailTopicId = topicId;
        popups.pinDetailWindow().open();
    }

    function copyPinText(text: string): void {
        ZaloClient.copyText(text);
        ZaloClient.showNotice(I18n.t("Đã sao chép", "Copied"));
    }

    function openPinMenu(topic: var, index: int, anchorItem: Item): void {
        popups.pinMenuTopicValue = topic;
        popups.pinMenuTopicIndex = index;
        const menu = popups.pinMenuPopup();
        const p = popups.mappedPoint(anchorItem, anchorItem.width, anchorItem.height);
        popups.placePopup(menu, p.x - menu.width, p.y + 4);
        menu.open();
    }

    Component {
        id: headerMoreMenuComponent
        ChatHeaderMoreMenu {
            searchOverflow: popups.headerSearchOverflow
            canAddMembers: popups.canAddMembers
            onSearchRequested: popups.searchRequested()
            onAddToGroupsRequested: popups.addToGroupsRequested()
        }
    }

    Component {
        id: composerMoreMenuComponent
        ComposerMoreMenu {
            toolsOnTop: popups.toolsOnTop
            composerTop: PopupPlacement.mapY(popups.composerBox, popups, 0, 0)
            composerBox: popups.composerBox
            attachHovered: popups.attachHovered
            isFormattingActive: popups.isFormattingActive
            onRepositionRequested: popups.repositionComposerMore()
            onImageRequested: popups.imageRequested()
            onFileRequested: popups.fileRequested()
            onDrawingRequested: popups.drawingRequested()
            onReminderRequested: popups.openReminder()
            onNoteRequested: popups.openCreateNote()
            onQuickMessageRequested: popups.openQuickMessage()
            onFormattingToggleRequested: popups.formattingToggleRequested()
        }
    }

    Component {
        id: pinDetailComponent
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

    Component {
        id: pinItemMenuComponent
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
                    onTriggered: {
                        pinItemMenu.close();
                        popups.jumpRequested(pinItemMenu.topicMsgId, pinItemMenu.topicCliMsgId, ChatRevealFlow.CollapsePin);
                    }
                }
                ZMenuRow {
                    visible: pinItemMenu.topicTitle !== ""
                    icon: "copy"
                    label: I18n.t("Sao chép", "Copy")
                    onTriggered: {
                        pinItemMenu.close();
                        popups.copyPinText(ZaloClient.pins.detailText(pinItemMenu.topicId) || pinItemMenu.topicTitle);
                    }
                }
                ZMenuRow {
                    visible: pinItemMenu.topicIndex > 0
                    icon: "vertical_align_top"
                    label: I18n.t("Đưa lên đầu", "Pin to top")
                    onTriggered: { ZaloClient.pins.moveToTop(pinItemMenu.topicId); pinItemMenu.close(); }
                }
                ZMenuRow {
                    icon: "pin"
                    danger: true
                    label: I18n.t("Bỏ ghim", "Unpin")
                    onTriggered: { ZaloClient.pins.unpin(pinItemMenu.topicId); pinItemMenu.close(); }
                }
            }
        }
    }

    Component {
        id: reactionPopupComponent
        ReactionDetailsPopup {
            messageId: popups.reactionMsgId
            view: popups.reactionView
            tab: popups.reactionTab
            areaWidth: popups.width
            areaHeight: popups.height
            onTabSelected: function(emoji: string): void { popups.reactionTab = emoji; }
        }
    }

    Component {
        id: seenPopupComponent
        SeenByPopup {
            uids: popups.seenDetailsUids
            areaWidth: popups.width
            areaHeight: popups.height
        }
    }

    Component {
        id: mapPickerMenuComponent
        ChatMapPickerMenu {
            onProviderChosen: function(provider: string): void {
                ZaloClient.openLocationInMap(provider, popups.mapPickerLat, popups.mapPickerLng,
                                             popups.mapPickerLabel, popups.mapPickerFallbackHref);
            }
        }
    }

    Component {
        id: messageMenuComponent
        ChatMessageMenu {
            input: popups.input
            messageId: popups.menuMessageId
            messageText: popups.menuMessageText
            messageIsMine: popups.menuMessageIsMine
            messageType: popups.menuMessageType
            messageUrl: popups.menuMessageUrl
            onViewerRequested: function(msgId: string): void { popups.viewerRequested(msgId); }
            onSelectionRequested: function(msgId: string): void { popups.selectionRequested(msgId); }
            onQuickMessageRequested: function(text: string): void { popups.openQuickMessageWithText(text); }
            onTranslateRequested: function(msgId: string, text: string): void { popups.requestTranslation(msgId, text); }
            onSaveImageRequested: popups.saveImageRequested()
            onSaveFileRequested: popups.saveFileRequested()
            onDeleteForEveryoneRequested: function(msgId: string): void {
                popups.deleteEveryoneMsgId = msgId;
                popups.deleteEveryonePopup().open();
            }
        }
    }

    Component {
        id: fontSizePopupComponent
        ComposerFontSizePopup {
            onStyleChosen: function(st: string): void { popups.styleChosen(st); }
        }
    }

    Component {
        id: textColorPopupComponent
        ComposerTextColorPopup {
            onStyleChosen: function(st: string): void { popups.styleChosen(st); }
        }
    }

    Component {
        id: quickMsgPopupComponent
        ChatQuickMessagePopup {
            host: popups
            input: popups.input
        }
    }

    Component {
        id: reminderPopupComponent
        ChatReminderPopup {
            host: popups
            input: popups.input
        }
    }

    Component {
        id: deleteEveryoneDialogComponent
        ZConfirmDialog {
            objectName: "deleteEveryoneDialog"
            danger: true
            title: I18n.t("Xóa tin nhắn với mọi người?", "Delete for everyone?")
            message: I18n.t("Tin nhắn sẽ bị xóa khỏi nhóm với tất cả thành viên.", "The message is removed from the group for every member.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.removal.deleteMessageForEveryone(popups.deleteEveryoneMsgId)
        }
    }

    Component {
        id: translateConsentDialogComponent
        ZConfirmDialog {
            objectName: "translateConsentDialog"
            title: I18n.t("Dịch tin nhắn bằng Google?", "Translate messages with Google?")
            message: I18n.t("Nội dung tin bạn chọn dịch sẽ được gửi tới Google. Zalos không gửi tin nào khác. Bạn có thể tắt trong Cài đặt → Trò chuyện.",
                            "The text of messages you choose to translate is sent to Google. Zalos sends no other messages. You can turn this off in Settings → Chat.")
            okText: I18n.t("Đồng ý và dịch", "Agree and translate")
            onAccepted: {
                ZaloClient.translator.acceptConsent();
                ZaloClient.translator.translate(popups.translateMsgId, popups.translateText);
            }
        }
    }

    Component {
        id: createNoteDialogComponent
        ZConfirmDialog {
            objectName: "createNoteDialog"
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

    Component {
        id: deleteSelectedDialogComponent
        ZConfirmDialog {
            objectName: "deleteSelectedDialog"
            danger: true
            title: I18n.t("Xóa %1 tin nhắn ở phía bạn?", "Delete %1 messages for you?").arg(popups.selectedCount)
            message: I18n.t("Người khác vẫn thấy các tin nhắn này.", "Other people still see these messages.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: popups.deleteSelectedAccepted()
        }
    }
}
