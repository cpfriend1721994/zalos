pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    property bool docsView: false
    readonly property bool docsMode: root.docsView && ZaloClient.currentConversationId === ZaloClient.myCloudId
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    objectName: "chatArea"
    color: ThemeManager.chatBackgroundColor
    signal focusSidebarRequested()
    function focusComposer(): void {
        msgInput.forceActiveFocus();
    }

    property bool showInChatSearch: false
    property bool isFormattingActive: false
    property bool isEditorExpanded: false
    MessageMenuMessageView { id: menuSource }
    MessageMenuInfoView { id: menuInfoSource }
    onIsFormattingActiveChanged: {
        if (messageList.stickToBottom || messageList.distanceToEnd < 48) followEndTimer.restart();
    }
    onIsEditorExpandedChanged: {
        if (messageList.stickToBottom || messageList.distanceToEnd < 48) followEndTimer.restart();
    }
    Timer { id: followEndTimer; interval: 0; onTriggered: messageList.scrollToEnd() }
    property real floatingDateTs: -1
    function updateFloatingDate(distance: real): void {
        if (distance <= 48 || messageList.count === 0) {
            floatingDatePill.shown = false;
            return;
        }
        const viewTop = messageList.contentY + floatingDatePill.anchors.topMargin;
        const row = messageList.itemAt(messageList.width / 2, viewTop + floatingDatePill.height + 4) as ChatMessageRow;
        if (!row) return;
        const ts = row.ts || 0;
        if (ts !== root.floatingDateTs) {
            const label = TextUtils.dayLabel(ts, I18n.currentLanguage === "en");
            if (label === "") return;
            root.floatingDateTs = ts;
            floatingDatePill.label = label;
        }
        const separatorAtTop = row.dateSeparator && row.y >= viewTop - 8;
        floatingDatePill.shown = !separatorAtTop;
        floatingDateTimer.restart();
    }

    Timer { id: resettingClearTimer; interval: 0; onTriggered: messageList.resetting = false }
    component DeferredRowScroll: Timer {
        property int row: 0
        interval: 0
        onTriggered: messageList.positionViewAtIndex(row, ListView.Beginning)
    }
    DeferredRowScroll { id: markerScrollTimer }
    DeferredRowScroll { id: convScrollTimer }
    DeferredRowScroll { id: resetScrollTimer }

    function followEndIfSticky(): void {
        if (messageList.stickToBottom) messageList.scrollToEnd();
    }
    Timer { id: stickyFollowTimer; interval: 0; onTriggered: root.followEndIfSticky() }
    readonly property int infoPanelWidth: root.compactWindow ? width : Math.min(Theme.dp(280), width)
    readonly property bool infoOverlay: ZaloClient.ui.showConversationInfo && (root.compactWindow || width < Theme.dp(620))
    readonly property real chatColumnWidth: width - (ZaloClient.ui.showConversationInfo && !root.infoOverlay ? root.infoPanelWidth : 0)
    readonly property bool headerSearchOverflow: root.chatColumnWidth < Theme.dp(420)
    readonly property bool headerOverflow: root.compactWindow || root.headerSearchOverflow
    readonly property bool composerOverflow: root.chatColumnWidth < Theme.dp(ZaloClient.currentConversationIsGroup ? 600 : 520)
    readonly property int composerLineHeight: Math.ceil(composerMetrics.height)
    readonly property real composerMinTextHeight: composerLineHeight * 2 + Theme.dp(16)
    readonly property real composerOneLineHeight: Math.round((composerLineHeight + Theme.dp(16)) * 1.1)
    readonly property bool composerCompact: ZaloClient.composerCompact
    readonly property bool hasComposerDraft: !TextUtils.isBlank(msgInput.text) || !TextUtils.isBlank(msgInput.preeditText) || draftAttachments.count > 0
    readonly property real composerMaxTextHeight: composerLineHeight * (root.shortWindow ? 4 : 8) + Theme.dp(16)
    TextMetrics {
        id: composerHintMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSubtitle
        text: I18n.t("Nhấn Enter để gửi, Shift + Enter để xuống dòng", "Press Enter to send, Shift + Enter for new line")
    }
    FontMetrics { id: composerMetrics; font.family: Theme.fontFamily; font.pixelSize: Theme.fontSubtitle }
    property alias searchHits: chatSearchBar.hits
    property alias searchCursor: chatSearchBar.cursor
    readonly property string searchFocusId: chatSearchBar.focusId

    function showSearchHit(): void {
        const id = root.searchFocusId;
        if (id !== "") root.startReveal("search", id, "", "");
    }
    property string menuMessageId: ""
    property string menuMessageText: ""
    property bool menuMessageIsMine: false
    property string menuMessageType: ""
    property string menuMessageUrl: ""

    function openSearch(): void {
        root.foundMsgId = "";
        root.showInChatSearch = true;
        chatSearchBar.focusInput();
    }

    function closeSearch(): void {
        chatSearchBar.reset();
        root.showInChatSearch = false;
    }

    property int bankHintBin: 0
    property string bankHintName: ""
    property string bankHintNumber: ""
    property string bankHintHolder: ""

    BankHintsView {
        id: bankHints
        directory: ZaloClient.bankDirectory
    }

    function refreshBankHint(): void {
        const text = msgInput.text;
        root.bankHintNumber = "";
        if (!root.suggestSource.hasDigitRun(text, 6)) return;
        bankHints.text = text;
        if (bankHints.count === 0) return;
        const hint = bankHints.first;
        root.bankHintBin = hint.bin;
        root.bankHintName = hint.bankName;
        root.bankHintNumber = hint.accountNumber;
        root.bankHintHolder = hint.holderName;
    }

    function handleEscape(): bool {
        if (selection.selectionMode) { selection.exit(); return true; }
        if (chatSearchBar.resultsOpen) { chatSearchBar.closeResults(); return true; }
        if (root.showInChatSearch) { root.closeSearch(); return true; }
        if (ZaloClient.replyTarget.id !== undefined) { ZaloClient.clearReplyTarget(); return true; }
        if (root.infoOverlay && ZaloClient.ui.showConversationInfo) { ZaloClient.ui.showConversationInfo = false; return true; }
        return false;
    }

    function compactBack(): bool {
        if (!UiWindow.isChatFocused || UiWindow.anyModalOpen || ZaloClient.appLock.locked || ImageViewerState.open) return false;
        if (ZaloClient.ui.showConversationInfo) {
            ZaloClient.ui.showConversationInfo = false;
            return true;
        }
        ZaloClient.openWelcomeScreen();
        return true;
    }

    Keys.onEscapePressed: function(event: KeyEvent): void { event.accepted = root.compactBack(); }

    property string reactionMsgId: ""
    readonly property ReactionDetailView reactionView: ZaloClient.reactionDetailView(root.reactionMsgId)
    Binding { target: root.reactionView; property: "tab"; value: root.reactionTab }
    property string reactionTab: ""
    property ZPopup reactionPopupItem: null
    property ZPopup seenPopupItem: null
    property ChatMessageMenu messageMenuItem: null
    property ZPopupMenu mapPickerMenuItem: null
    property real mapPickerLat: 0
    property real mapPickerLng: 0
    property string mapPickerLabel: ""
    property string mapPickerFallbackHref: ""
    function mapPickerMenuPopup(): ZPopupMenu {
        if (!root.mapPickerMenuItem) root.mapPickerMenuItem = mapPickerMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.mapPickerMenuItem;
    }
    function openMapPicker(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void {
        root.mapPickerLat = lat;
        root.mapPickerLng = lng;
        root.mapPickerLabel = label;
        root.mapPickerFallbackHref = fallbackHref;
        const menu = root.mapPickerMenuPopup();
        const p = root.mappedPoint(anchor, 0, anchor.height + Theme.dp(4));
        root.placePopup(menu, p.x, p.y);
        menu.open();
    }
    function reactionPopupWindow(): ZPopup {
        if (!root.reactionPopupItem) root.reactionPopupItem = reactionPopupComponent.createObject(root, { parent: root }) as ZPopup;
        return root.reactionPopupItem;
    }
    function seenPopupWindow(): ZPopup {
        if (!root.seenPopupItem) root.seenPopupItem = seenPopupComponent.createObject(root, { parent: root }) as ZPopup;
        return root.seenPopupItem;
    }
    function messageMenuPopup(): ChatMessageMenu {
        if (!root.messageMenuItem) root.messageMenuItem = messageMenuComponent.createObject(root, { parent: root }) as ChatMessageMenu;
        return root.messageMenuItem;
    }
    function openReactionDetails(msgId: string, anchor: Item): void {
        root.reactionMsgId = msgId;
        root.reactionTab = "";
        root.reactionPopupWindow().open();
    }

    property list<string> seenDetailsUids: []
    function openSeenDetails(uids: list<string>): void {
        root.seenDetailsUids = uids || [];
        root.seenPopupWindow().open();
    }

    function openHeaderTarget(): void {
        if (!ZaloClient.currentConversationIsGroup) ZaloClient.viewProfile(ZaloClient.currentConversationId);
        else ZaloClient.ui.toggleConversationInfo();
    }

    property string deleteEveryoneMsgId: ""
    property ZPopupMenu headerMoreMenuItem: null
    property ComposerMoreMenu composerMoreMenuItem: null
    property ZPopupMenu fontSizePopupItem: null
    property ZPopupMenu textColorPopupItem: null
    property ZConfirmDialog deleteEveryoneDialogItem: null
    property ZPopup quickMsgPopupItem: null
    property ZPopup reminderPopupItem: null
    property ZConfirmDialog createNoteDialogItem: null
    property ZConfirmDialog deleteSelectedDialogItem: null

    function headerMorePopup(): ZPopupMenu {
        if (!root.headerMoreMenuItem) root.headerMoreMenuItem = headerMoreMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.headerMoreMenuItem;
    }
    function itemTopInRoot(item: Item): real {
        let y = 0;
        for (let p = item; p && p !== root; p = p.parent) y += p.y;
        return y;
    }
    function mappedPoint(item: Item, x: real, y: real): point {
        return root.mapFromItem(item, x, y);
    }
    function placeComposerMore(menu: ComposerMoreMenu, anchor: Item): void {
        if (root.composerCompact || !anchor || !anchor.visible) return;
        const px = PopupPlacement.mapX(anchor, root, 0, 0);
        const py = PopupPlacement.mapY(anchor, root, 0, 0);
        const h = Math.max(menu.height, menu.implicitHeight);
        const w = menu.width;
        const x = px + w > root.chatColumnWidth - Theme.menuGap ? px - w : px;
        const ax = Math.max(8, Math.min(x, root.chatColumnWidth - w - Theme.menuGap));
        const ay = Math.max(8, Math.min(py - h - Theme.menuGap, root.height - h - 8));
        menu.anchoredX = ax;
        menu.anchoredY = ay;
    }
    function openComposerMore(anchor: Item): void {
        root.ensureComposerMore();
        const menu = root.composerMoreMenuItem;
        menu.anchorItem = anchor;
        root.placeComposerMore(menu, anchor);
        menu.open();
        composerRepositionTimer.restart();
    }

    function repositionComposerMore(): void {
        const menu = root.composerMoreMenuItem;
        if (menu && menu.opened) root.placeComposerMore(menu, menu.anchorItem);
    }
    Timer { id: composerRepositionTimer; interval: 0; onTriggered: root.repositionComposerMore() }

    function ensureComposerMore(): void {
        if (!root.composerMoreMenuItem) root.composerMoreMenuItem = composerMoreMenuComponent.createObject(root, { parent: root }) as ComposerMoreMenu;
    }
    function fontSizeMenu(): ZPopupMenu {
        if (!root.fontSizePopupItem) root.fontSizePopupItem = fontSizePopupComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.fontSizePopupItem;
    }
    function textColorMenu(): ZPopupMenu {
        if (!root.textColorPopupItem) root.textColorPopupItem = textColorPopupComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.textColorPopupItem;
    }
    function openQuickMessage(): void {
        if (!root.quickMsgPopupItem) root.quickMsgPopupItem = quickMsgPopupComponent.createObject(root, { parent: root }) as ZPopup;
        root.quickMsgPopupItem.open();
    }
    function openQuickMessageWithText(text: string): void {
        root.openQuickMessage();
        (root.quickMsgPopupItem as ChatQuickMessagePopup).openQuickForm(0, "", text);
    }
    function openDrawing(): void {
        const blank = ZaloClient.blankDrawingUrl();
        if (blank === "") {
            ZaloClient.showNotice(I18n.t("Không tạo được khung vẽ.", "Couldn't create a drawing canvas."));
            return;
        }
        ImageViewerState.openDrawing(blank);
    }
    function openReminder(): void {
        if (!root.reminderPopupItem) root.reminderPopupItem = reminderPopupComponent.createObject(root, { parent: root }) as ZPopup;
        root.reminderPopupItem.open();
    }
    function openCreateNote(): void {
        if (!root.createNoteDialogItem) root.createNoteDialogItem = createNoteDialogComponent.createObject(root, { parent: root }) as ZConfirmDialog;
        root.createNoteDialogItem.open();
    }
    function deleteEveryonePopup(): ZConfirmDialog {
        if (!root.deleteEveryoneDialogItem) root.deleteEveryoneDialogItem = deleteEveryoneDialogComponent.createObject(root, { parent: root }) as ZConfirmDialog;
        return root.deleteEveryoneDialogItem;
    }
    function deleteSelectedPopup(): ZConfirmDialog {
        if (!root.deleteSelectedDialogItem) root.deleteSelectedDialogItem = deleteSelectedDialogComponent.createObject(root, { parent: root }) as ZConfirmDialog;
        return root.deleteSelectedDialogItem;
    }
    function openFormatPopup(popup: ZPopupMenu, anchor: Item): void {
        popup.parent = anchor;
        popup.x = 0;
        popup.y = -popup.implicitHeight - 6;
        popup.open();
    }

    function placePopup(menu: T.Popup, px: real, py: real): void {
        const w = menu.width;
        const h = Math.max(menu.height, menu.implicitHeight);
        const x = px + w > root.width - 8 ? px - w : px;
        const y = py + h > root.height - 8 ? py - h : py;
        menu.x = Math.max(8, Math.min(x, root.width - w - 8));
        menu.y = Math.max(8, Math.min(y, root.height - h - 8));
    }

    function openMessageMenu(item: Item, msg: var, mx: real, my: real): void {
        menuSource.source = msg;
        menuInfoSource.source = ZaloClient.messageModel.getMessageById(menuSource.messageId);
        if (!menuInfoSource.hasMenu) return;
        const menu = root.messageMenuPopup();
        menu.canReact = menuInfoSource.canReact;
        menu.canReply = menuInfoSource.canReply;
        menu.canForward = menuInfoSource.canForward;
        menu.canCopy = menuInfoSource.canCopy;
        menu.messageHasCoords = menuInfoSource.hasCoords;
        menu.messageLat = menuInfoSource.lat;
        menu.messageLng = menuInfoSource.lng;
        menu.messageBankBin = Math.round(menuInfoSource.bankBin);
        menu.messageBankName = menuInfoSource.bankName;
        menu.messageBankAccount = menuInfoSource.bankAccount;
        menu.messageBankHolder = menuInfoSource.bankHolder;
        root.menuMessageId = menuSource.messageId;
        root.menuMessageText = menuSource.text;
        root.menuMessageIsMine = menuSource.isMine;
        root.menuMessageType = menuSource.messageType;
        root.menuMessageUrl = menuSource.url;
        menu.canModerate = ZaloClient.canModerateCurrent();
        const p = root.mappedPoint(item, mx, my);
        root.placePopup(menu, p.x, p.y);
        menu.open();
    }

    property string draftConvId: ""
    property string touchActionMsgId: ""
    property double convSwitchAt: 0
    ChatMessageSelection {
        id: selection
    }
    readonly property string undoShortcut: ZaloClient.shortcuts.primaryText("edit.undo")
    readonly property string redoShortcut: ZaloClient.shortcuts.primaryText("edit.redo")

    Timer {
        id: scrollAnchorTimer
        interval: 400
        onTriggered: {
            const convId = ZaloClient.currentConversationId;
            if (convId === "" || TextUtils.nowMs() - root.convSwitchAt < 1000) return;
            if (messageList.stickToBottom || messageList.distanceToEnd < 48) {
                ZaloClient.setScrollAnchor(convId, "");
                return;
            }
            const idx = messageList.indexAt(20, messageList.contentY + messageList.topMargin + 4);
            const item = idx >= 0 ? (messageList.itemAtIndex(idx) as ChatMessageRow) : null;
            if (item && item.msgId) ZaloClient.setScrollAnchor(convId, item.msgId);
        }
    }
    Connections {
        target: ZaloClient
        function onTextTooLong(): void { composerShake.restart(); }
    }

    Connections {
        target: messageList
        function onMovementEnded(): void { scrollAnchorTimer.restart(); }
        function onViewportYChanged(): void {
            if (!messageList.moving && !messageList.flicking && !messageList.autoScrolling && !messageList.resetting) {
                scrollAnchorTimer.restart();
            }
        }
    }
    property bool loadingDraft: false
    property int newBelow: 0

    Timer {
        id: draftSaveTimer
        interval: 400
        onTriggered: if (root.draftConvId !== "") ZaloClient.setDraft(root.draftConvId, msgInput.text)
    }

    function swapDraft(): void {
        draftSaveTimer.stop();
        if (root.draftConvId !== "") ZaloClient.setDraft(root.draftConvId, msgInput.text);
        root.draftConvId = ZaloClient.currentConversationId;
        root.loadingDraft = true;
        ZaloClient.composer.resetPreedit();
        msgInput.text = root.draftConvId !== "" ? ZaloClient.draftFor(root.draftConvId) : "";
        msgInput.cursorPosition = msgInput.text.length;
        ZaloClient.composer.clearFormatting(0, 0);
        root.loadingDraft = false;
    }

    property string flashMsgId: ""
    property string revealKind: ""
    property string revealMsgId: ""
    property string revealCliMsgId: ""
    property string revealAction: ""
    property int reactionBudget: 0
    property string revealFlashId: ""
    property int revealDoneRow: -1
    property var viewerMediaItems: null
    property string composeTrimmed: ""
    property list<var> composeStyles: []
    function jumpToMessage(msgId: string, cliMsgId: string, action: string): void {
        root.startReveal("jump", msgId, cliMsgId, action);
    }
    function startReveal(kind: string, msgId: string, cliMsgId: string, action: string): void {
        root.revealKind = kind;
        root.revealMsgId = msgId;
        root.revealCliMsgId = cliMsgId;
        root.revealAction = action;
        ZaloClient.requestReveal(msgId);
    }
    function showRevealedRow(row: int, msgId: string): void {
        const rowMsgId = ZaloClient.messageModel.messageIdAt(row);
        root.revealFlashId = rowMsgId !== "" ? rowMsgId : msgId;
        messageList.stickToBottom = false;
        root.revealMessageAtRow(row);
        root.flashMessage(root.revealFlashId);
    }
    function onRevealDone(msgId: string, outcome: int): void {
        if (root.revealKind === "" || msgId !== root.revealMsgId) return;
        const kind = root.revealKind;
        const row = ZaloClient.messageModel.rowOfMessage(msgId);
        if (row < 0 && kind === "jump" && root.revealCliMsgId !== "") {
            const cliId = root.revealCliMsgId;
            root.revealMsgId = cliId;
            root.revealCliMsgId = "";
            ZaloClient.requestReveal(root.revealMsgId);
            return;
        }
        root.revealDoneRow = row;
        root.revealKind = "";
        const revealRow = root.revealDoneRow;
        if (kind === "reaction") {
            if (revealRow >= 0) root.showRevealedRow(revealRow, msgId);
            else if (root.reactionBudget > 0) {
                root.reactionBudget -= 1;
                root.nextReactionStep();
            }
            return;
        }
        if (revealRow < 0) {
            if (kind === "jump") {
                const notice = I18n.t("Tin nhắn này không có trong lịch sử đã lưu trên máy.",
                                      "This message is not in the history stored on this device.");
                ZaloClient.showNotice(notice);
            }
            return;
        }
        if (kind === "found") {
            const foundId = ZaloClient.messageModel.messageIdAt(revealRow);
            root.foundMsgId = foundId !== "" ? foundId : msgId;
        }
        root.showRevealedRow(root.revealDoneRow, msgId);
        if (kind !== "jump") return;
        if (root.revealAction === "closePin") {
            pinDetailPopup.close();
            pinBar.expanded = false;
        } else if (root.revealAction === "collapsePin") {
            pinBar.expanded = false;
        }
    }
    function flashMessage(msgId: string): void {
        root.flashMsgId = "";
        root.flashMsgId = msgId;
        flashTimer.restart();
    }
    Timer { id: flashTimer; interval: 900; onTriggered: root.flashMsgId = "" }
    property string foundMsgId: ""
    Timer { id: revealSearchTimer; property string msgId: ""; interval: 0; onTriggered: root.startReveal("found", msgId, "", "") }

    function revealMessageAtRow(row: int): void {
        root.revealMessageAttempt(row, 0);
    }
    function revealMessageAttempt(row: int, attempt: int): void {
        if (row < 0 || row >= messageList.count) return;
        const item = messageList.itemAtIndex(row);
        if (!item) {
            if (attempt >= 5) return;
            messageList.positionViewAtIndex(row, ListView.Center);
            revealRetryTimer.row = row;
            revealRetryTimer.attempt = attempt + 1;
            revealRetryTimer.restart();
            return;
        }
        const overlayTop = (pinBar.visible ? pinBar.height : 0) + (root.showInChatSearch ? 42 + 12 : 0) + 12;
        const visibleHeight = Math.max(0, messageList.height - overlayTop - messageList.bottomMargin);
        const offset = Math.min(Math.max(0, (visibleHeight - item.height) / 2), visibleHeight / 3);
        const minY = messageList.originY - messageList.topMargin;
        const maxY = Math.max(minY, messageList.originY + messageList.contentHeight + messageList.bottomMargin
                                    - messageList.height);
        messageList.contentY = Math.max(minY, Math.min(item.y - overlayTop - offset, maxY));
        if (attempt < 2) {
            revealRetryTimer.row = row;
            revealRetryTimer.attempt = attempt + 1;
            revealRetryTimer.restart();
        }
    }
    Timer { id: revealRetryTimer; property int row: 0; property int attempt: 0; interval: 0; onTriggered: root.revealMessageAttempt(row, attempt) }

    function goToNextUnreadReaction(): void {
        root.reactionBudget = 20;
        root.nextReactionStep();
    }
    function nextReactionStep(): void {
        const id = root.nextUnreadReactionId();
        if (id === "") return;
        root.startReveal("reaction", id, "", "");
        ZaloClient.markReactionsSeen(id);
    }
    Connections {
        target: ZaloClient.messageSearch
        function onCountChanged(): void {
            if (ZaloClient.messageSearch.count === 0) root.foundMsgId = "";
        }
    }
    Connections {
        target: ZaloClient
        function onReactionJumpRequested(msgId: string): void {
            root.startReveal("reactionJump", msgId, "", "");
            ZaloClient.markReactionsSeen(msgId);
        }
    }

    function jumpToBottom(): void {
        messageList.stickToBottom = true;
        messageList.scrollToEnd();
        root.newBelow = 0;
    }

    Component.onCompleted: {
        ZaloClient.screenshot.registerChatItem(root);
        if (ZaloClient.currentConversationId !== "") root.swapDraft();
        draftAttachments.drainPending();
    }

    onVisibleChanged: {
        if (visible) draftAttachments.drainPending();
    }

    Component.onDestruction: {
        ZaloClient.screenshot.registerChatItem(null);
        if (draftSaveTimer.running && root.draftConvId !== "") ZaloClient.setDraft(root.draftConvId, msgInput.text);
    }

    ChatDraftAttachments {
        id: draftAttachments
    }


    function fileUrlText(u: url): string {
        return "" + u;
    }

    function nextUnreadReactionId(): string {
        return ZaloClient.nextUnreadReactionMsgId();
    }

    function stepReplyId(direction: int): string {
        return ZaloClient.stepReplyTarget(direction);
    }

    function copiedText(): string {
        return ZaloClient.copyMessages(selection.selectedIds);
    }

    function composerComposedText(): string {
        const t = msgInput.text;
        const pre = msgInput.preeditText;
        if (!pre || pre === "") return t;
        const pos = Math.max(0, Math.min(msgInput.cursorPosition, t.length));
        return TextUtils.substring(t, 0, pos) + pre + TextUtils.substring(t, pos, t.length);
    }

    function handleComposerSubmit(): void {
        if (suggest.count > 0) {
            root.acceptSuggestion(suggest.index);
            return;
        }
        if (suggest.mode === "gif") return;
        root.sendComposer();
    }

    function handleComposerReturn(event: KeyEvent): void {
        event.accepted = true;
        ZaloClient.composer.flushPreedit();
        if (event.modifiers & Qt.ShiftModifier) {
            msgInput.insert(msgInput.cursorPosition, "\n");
            return;
        }
        root.handleComposerSubmit();
    }

    readonly property list<var> emptyMentions: []
    property list<var> composeMentions: []
    function sendComposerText(): bool {
        if (ZaloClient.currentConversationIsGroup) {
            root.composeMentions = root.suggestSource.collectMentions(msgInput.text);
            return ZaloClient.sendComposedMessage(msgInput.text, root.composeMentions, root.composeStyles);
        }
        return ZaloClient.sendComposedMessage(msgInput.text, root.emptyMentions, root.composeStyles);
    }
    function sendComposer(): void {
        ZaloClient.composer.flushPreedit();
        const text = msgInput.text;
        const trimmed = TextUtils.trimmed(text);
        const attCount = draftAttachments.count;
        if (trimmed === "" && attCount === 0) return;
        root.composeTrimmed = trimmed;
        root.composeStyles = ZaloClient.composer.styles();

        if (draftAttachments.count > 0) {
            const singleImage = draftAttachments.count === 1 && root.composeTrimmed !== "" && draftAttachments.rows.isImageAt(0);
            if (singleImage && ZaloClient.textFitsOneMessage(root.composeTrimmed, root.composeStyles)) {
                ZaloClient.sendFile(draftAttachments.rows.urlAt(0), root.composeTrimmed);
            } else {
                if (root.composeTrimmed !== "") {
                    if (!root.sendComposerText()) return;
                }
                ZaloClient.sendPhotoAlbum(draftAttachments.rows.urls());
            }
            draftAttachments.clear();
        } else {
            if (!root.sendComposerText()) return;
        }
        ZaloClient.composer.resetPreedit();
        msgInput.text = "";
        ZaloClient.composer.clearFormatting(0, 0);
        root.suggestSource.clearMentionPicks();
        suggest.close();
    }

    readonly property ChatComposerView suggestSource: ChatComposerView {
        client: ZaloClient
        groupId: ZaloClient.currentConversationId
    }
    ChatSuggestController {
        id: suggest
        source: root.suggestSource
        isGroup: ZaloClient.currentConversationIsGroup
        onTextReplaced: function(text: string, cursor: int): void {
            root.applySuggestionText(text, cursor);
        }
    }
    Connections {
        target: ImageViewerState
        function onDrawingReady(filePath: string): void {
            draftAttachments.addFile(filePath);
        }
    }

    property int pendingCursor: 0
    Timer {
        id: pendingCursorTimer
        interval: 0
        onTriggered: root.placeComposerCursor(root.pendingCursor)
    }
    function placeComposerCursor(pos: int): void {
        msgInput.cursorPosition = pos;
    }
    function applySuggestionText(text: string, cursor: int): void {
        msgInput.text = text;
        if (cursor < 0) return;
        root.pendingCursor = cursor;
        pendingCursorTimer.restart();
    }
    function composerCursorPos(): int {
        return msgInput.cursorPosition + (msgInput.preeditText ? msgInput.preeditText.length : 0);
    }
    function updateSuggestions(): void {
        suggest.update(root.composerComposedText(), root.composerCursorPos());
    }
    function acceptSuggestion(at: int): void {
        suggest.accept(at, root.composerComposedText(), root.composerCursorPos());
    }

    function mediaItemsOf(): var {
        return ZaloClient.messageModel.mediaItems();
    }
    function openViewer(msgId: string): void {
        root.viewerMediaItems = root.mediaItemsOf();
        const idx = ZaloClient.messageModel.mediaIndexOf(msgId);
        const start = Math.max(0, idx);
        ImageViewerState.show(root.viewerMediaItems, start);
    }

    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.find")
        enabled: root.visible
        onActivated: root.openSearch()
    }
    function revealAndFlash(row: int, msgId: string): void {
        messageList.stickToBottom = false;
        root.revealMessageAtRow(row);
        root.flashMessage(msgId);
    }
    function stepReply(direction: int): void {
        const id = root.stepReplyId(direction);
        if (id !== "") {
            const row = ZaloClient.messageModel.rowOfMessage(id);
            if (row >= 0) {
                root.revealAndFlash(row, id);
            }
        } else if (direction > 0) {
            messageList.scrollToEnd();
        }
        msgInput.forceActiveFocus();
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("composer.replyPrevious")
        enabled: root.visible && composerBox.visible && !UiWindow.anyModalOpen
        onActivated: root.stepReply(-1)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("composer.replyNext")
        enabled: root.visible && composerBox.visible && !UiWindow.anyModalOpen && ZaloClient.replyTarget.id !== undefined
        onActivated: root.stepReply(1)
    }
    Shortcut {
        sequence: "Esc"
        enabled: root.visible && !UiWindow.anyModalOpen && !ImageViewerState.open
                 && !(ZaloClient.calls.screenPickerOpen)
                 && (selection.selectionMode || root.showInChatSearch || ZaloClient.replyTarget.id !== undefined)
        onActivated: root.handleEscape()
    }
    Connections {
        target: ZaloClient
        function onRevealRequested(msgId: string): void { revealSearchTimer.msgId = msgId; revealSearchTimer.restart(); }
        function onRevealFinished(msgId: string, outcome: int): void { root.onRevealDone(msgId, outcome); }
        function onSwipeBackRequested(): void { root.compactBack(); }
        function onCurrentConversationChanged(): void {
            root.foundMsgId = "";
            if (ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === root.draftConvId) return;
            root.closeSearch();
            selection.exit();
            root.suggestSource.clearMentionPicks();
            suggest.close();
            draftAttachments.clear();
            root.swapDraft();
            root.newBelow = 0;
            pinBar.expanded = false;
            const markerRow = ZaloClient.messageModel.unreadMarkerRow();
            root.convSwitchAt = TextUtils.nowMs();
            const anchorId = markerRow < 0 ? ZaloClient.scrollAnchor(ZaloClient.currentConversationId) : "";
            const anchorRow = anchorId !== "" ? ZaloClient.messageModel.rowOfMessage(anchorId) : -1;
            messageList.stickToBottom = markerRow < 0 && anchorRow < 0;
            messageList.endReached = false;
            root.floatingDateTs = -1;
            floatingDatePill.shown = false;
            root.updateFloatingDate(messageList.distanceToEnd);
            const scrollRow = markerRow >= 0 ? markerRow : anchorRow;
            if (scrollRow >= 0) {
                convScrollTimer.row = scrollRow;
                convScrollTimer.restart();
            }
        }
        function onNavigationTabChanged(): void {
            if (ZaloClient.currentNavigationTab !== "messages" || root.draftConvId === "") return;
            const d = ZaloClient.draftFor(root.draftConvId);
            if (d !== msgInput.text) {
                root.loadingDraft = true;
                msgInput.text = d;
                msgInput.cursorPosition = msgInput.text.length;
                root.loadingDraft = false;
            }
        }
        function onGroupMembersChanged(groupId: string): void {
            if (suggest.mode === "mention" && groupId === ZaloClient.currentConversationId) {
                suggest.lastText = "";
                suggest.lastCursor = -1;
                root.updateSuggestions();
            }
        }
        function onClipboardAttachmentsReady(items: var): void {
            draftAttachments.addRows(items);
        }
    }

    Connections {
        target: ZaloClient.composer
        function onSubmitRequested(): void { root.handleComposerSubmit(); }
    }

    function applyStyle(st: string): void {
        if (!ZaloClient.composer.apply(st, msgInput.selectionStart, msgInput.selectionEnd))
            ZaloClient.showNotice(I18n.t("Chọn đoạn chữ cần định dạng", "Select the text to format"));
        msgInput.forceActiveFocus();
    }

    function toggleList(st: string): void {
        ZaloClient.composer.toggleList(st, msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    function changeIndent(delta: int): void {
        ZaloClient.composer.changeIndent(delta, msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    function clearFormatting(): void {
        ZaloClient.composer.clearFormatting(msgInput.selectionStart, msgInput.selectionEnd);
        msgInput.forceActiveFocus();
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            ChatHeaderBar {
                id: chatHeaderBar
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(56)
                docsOpen: root.docsMode
                onDocsToggleRequested: root.docsView = !root.docsView
                compactWindow: root.compactWindow
                headerOverflow: root.headerOverflow
                headerSearchOverflow: root.headerSearchOverflow
                searchOpen: root.showInChatSearch
                onHeaderTargetRequested: root.openHeaderTarget()
                onSearchToggled: root.showInChatSearch ? root.closeSearch() : root.openSearch()
                onMoreRequested: function(anchor: Item): void {
                    const menu = root.headerMorePopup();
                    const p = root.mapFromItem(anchor, anchor.width, anchor.height);
                    const menuWidth = menu.width;
                    root.placePopup(menu, p.x - menuWidth, p.y + 4);
                    menu.open();
                }
            }

            ChatSearchBar {
                id: chatSearchBar
                visible: root.showInChatSearch
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(42)
                availableHeight: root.height
                onHitRequested: root.showSearchHit()
                onCloseRequested: root.closeSearch()
            }

        Rectangle {
            visible: ZaloClient.antiPeeking
            Layout.fillWidth: true
            implicitHeight: Theme.dp(32)
            color: Theme.zaloBlueLight
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(16)
                anchors.rightMargin: Theme.dp(12)
                spacing: Theme.dp(8)
                ZIcon { name: "eye_off"; size: 16; color: Theme.zaloBlueTonalText }
                ZText {
                    Layout.fillWidth: true
                    readonly property string shortcutKey: ZaloClient.primaryShortcutKey("privacy.antiPeeking") || "Ctrl+Shift+H"
                    text: I18n.t("Đang bật chống nhìn lén · rê chuột vào tin nhắn để xem (%1 để tắt)",
                                 "Anti-peeking is on · hover a message to read it (%1 to turn off)").arg(shortcutKey)
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSmall
                    color: Theme.zaloBlueTonalText
                }
                ZText {
                    text: I18n.t("Tắt", "Turn off")
                    font.pixelSize: Theme.fontSmall
                    font.weight: Font.DemiBold
                    font.underline: offMouse.containsMouse
                    color: Theme.zaloBlueTonalText
                    MouseArea {
                        id: offMouse
                        anchors.fill: parent
                        anchors.margins: -6
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.setAntiPeeking(false)
                    }
                }
            }
        }

        ChatPendingJoinBanner {
            id: pendingJoinBanner
            Layout.fillWidth: true
            Layout.preferredHeight: pendingJoinBanner.implicitHeight
            count: ZaloClient.currentConversationIsGroup ? ZaloClient.currentGroupPendingCount : 0
            onReviewRequested: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId, "pending")
        }

        Item {
            id: chatBodyArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                id: chatLoadingCenter
                anchors.centerIn: parent
                visible: messageList.count === 0 && (ZaloClient.isLoadingHistory || ZaloClient.isSyncing)
                spacing: Theme.dp(10)
                ZBusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    width: Theme.dp(26)
                    height: Theme.dp(26)
                    running: chatLoadingCenter.visible
                }
                ZText {
                    Layout.alignment: Qt.AlignHCenter
                    text: I18n.t("Đang tải tin nhắn…", "Loading messages…")
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                }
            }

            ChatEmptyState {
                anchors.centerIn: chatBodyArea
                visible: messageList.count === 0 && !ZaloClient.isLoadingHistory && !ZaloClient.isSyncing
                width: Math.min(chatBodyArea.width - 40, 360)
                nameMaxWidth: root.width - Theme.dp(48)
                onHelloRequested: ZaloClient.sendMessage("👋 Xin chào!")
            }

            DropArea {
                id: dropArea
                anchors.fill: parent
                z: 50
                keys: ["text/uri-list", "text/plain"]
                onDropped: function(drop: DropEvent): void {
                    if (drop.hasUrls && drop.urls.length > 0) {
                        draftAttachments.addFiles(drop.urls);
                    } else if (drop.hasText && drop.text !== "") {
                        msgInput.insert(msgInput.cursorPosition, drop.text);
                    }
                    msgInput.forceActiveFocus();
                    drop.acceptProposedAction();
                }
                Rectangle {
                    visible: dropArea.containsDrag
                    anchors.fill: parent
                    anchors.margins: 8
                    radius: 8
                    color: Theme.dropOverlay
                    opacity: 0.95
                    border.width: 2
                    border.color: Theme.zaloBlue
                    ZText {
                        anchors.centerIn: parent
                        text: I18n.t("Thả tệp, ảnh hoặc chữ vào đây để thêm vào tin nhắn", "Drop files, photos or text here to add them to your message")
                        font.pixelSize: Theme.fontTitleLarge
                        font.weight: Font.DemiBold
                        color: Theme.zaloBlue
                    }
                }
            }

            Image {
                id: bgImage
                parent: messageList.parent
                z: -1
                anchors.fill: messageList
                clip: true
                visible: status === Image.Ready && ZaloClient.chatBackgroundMode === "custom" && ZaloClient.currentConversationBackground !== ""
                opacity: ZaloClient.chatBackgroundOpacity
                source: ZaloClient.chatBackgroundMode === "custom" && ZaloClient.currentConversationBackground !== ""
                        ? "image://cover/" + TextUtils.urlEncode(ZaloClient.currentConversationBackground) : ""
                sourceSize.width: 96
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
            }

            ZRoundedImage {
                id: avatarBgImage
                parent: messageList.parent
                z: -1
                anchors.fill: messageList
                clip: true
                visible: status === Image.Ready && ZaloClient.chatBackgroundMode === "avatar" && ZaloClient.currentConversationBackground !== ""
                opacity: ZaloClient.chatBackgroundOpacity
                source: ZaloClient.chatBackgroundMode === "avatar" ? ZaloClient.currentConversationBackground : ""
                radius: 0
                blur: Theme.glassBlur
                tint: Theme.glassTint
                tintContrast: 45
                errorGlyph: false
                fillMode: Image.PreserveAspectCrop
            }

            ChatJumpDownButton {
                id: jumpDownButton
                parent: messageList.parent
                z: 10
                anchors.right: messageList.right
                anchors.bottom: messageList.bottom
                anchors.rightMargin: 16
                anchors.bottomMargin: 14
                newCount: root.newBelow
                shown: messageList.count > 0 && messageList.distanceToEnd > Math.max(160, messageList.height * 0.35)
                onClicked: root.jumpToBottom()
            }

            ChatReactionJumpButton {
                id: mentionJumpButton
                objectName: "mentionJumpButton"
                parent: messageList.parent
                z: 10
                anchors.right: messageList.right
                anchors.bottom: messageList.bottom
                anchors.rightMargin: 16
                anchors.bottomMargin: (jumpDownButton.shown ? 14 + jumpDownButton.height + 18 : 14)
                                      + (reactionJumpButton.shown ? reactionJumpButton.height + 12 : 0)
                count: ZaloClient.currentMentionIds.length
                emoji: "@"
                tipText: I18n.t("Tới tin nhắn nhắc đến bạn", "Go to messages that mention you")
                shown: messageList.count > 0 && ZaloClient.currentMentionIds.length > 0
                onClicked: {
                    const id = ZaloClient.currentMentionIds[0];
                    root.jumpToMessage(id, "", "");
                    ZaloClient.consumeMention(id);
                }
            }

            ChatReactionJumpButton {
                id: reactionJumpButton
                parent: messageList.parent
                z: 10
                anchors.right: messageList.right
                anchors.bottom: messageList.bottom
                anchors.rightMargin: 16
                anchors.bottomMargin: jumpDownButton.shown ? 14 + jumpDownButton.height + 18 : 14
                count: ZaloClient.currentUnreadReactionCount
                emoji: ZaloClient.currentUnreadReactionIcon
                shown: messageList.count > 0 && ZaloClient.currentUnreadReactionCount > 0
                onClicked: root.goToNextUnreadReaction()
            }

            ChatPinBar {
                id: pinBar
                parent: messageList.parent
                z: 11
                anchors.top: messageList.top
                anchors.left: messageList.left
                anchors.right: messageList.right
                onDetailRequested: function(topicId: string): void { root.openPinDetail(topicId); }
                onMenuRequested: function(topic: var, anchor: Item): void { root.openPinMenu(topic, 0, anchor); }
            }

            ChatPinOverlay {
                id: pinOverlay
                parent: messageList.parent
                z: 12
                anchors.fill: messageList
                visible: pinBar.visible && pinBar.expanded
                onCollapseRequested: pinBar.expanded = false
                onPinActivated: function(pinId: string): void { root.openPinDetail(pinId); }
                onPinMenuRequested: function(topic: var, index: int, anchor: Item): void { root.openPinMenu(topic, index, anchor); }
            }

            Rectangle {
                id: floatingDatePill
                objectName: "floatingDatePill"
                property string label: ""
                property bool shown: false
                z: 5
                anchors.top: messageList.top
                anchors.topMargin: pinBar.visible ? Theme.dp(56) + Theme.dp(8) : Theme.dp(8)
                anchors.horizontalCenter: messageList.horizontalCenter
                width: floatingDateText.implicitWidth + 20
                height: Theme.dp(22)
                radius: Theme.dp(10)
                color: Theme.timestampPill
                opacity: shown ? 1 : 0
                visible: opacity > 0 && label !== ""
                Behavior on opacity { NumberAnimation { duration: 180 } }

                ZText {
                    id: floatingDateText
                    anchors.centerIn: parent
                    text: floatingDatePill.label
                    color: "#FFFFFF"
                    font.pixelSize: Theme.fontSmall
                }

                Timer {
                    id: floatingDateTimer
                    interval: 1200
                    onTriggered: floatingDatePill.shown = false
                }
            }

            ListView {
                id: messageList
                visible: !root.docsMode
                objectName: "messageList"
                activeFocusOnTab: true
                anchors.fill: parent
                clip: true
                TapHandler {
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: messageList.forceActiveFocus()
                }
                model: ZaloClient.messageModel
                reuseItems: false
                cacheBuffer: Math.round(Math.max(Theme.dp(600), height * 0.75))
                readonly property real viewportY: Math.floor(contentY / 120) * 120
                spacing: 0
                topMargin: pinBar.visible ? Theme.dp(16) + Theme.dp(56) : Theme.dp(16)
                bottomMargin: 5

                function scrollMessagesBy(deltaY: real): void {
                    if (messageList.count <= 0) return;
                    const minY = messageList.originY;
                    const maxY = messageList.originY + Math.max(0, messageList.contentHeight + messageList.bottomMargin - messageList.height);
                    const nextY = Math.max(minY, Math.min(maxY, messageList.contentY + deltaY));
                    messageList.contentY = nextY;
                    messageList.stickToBottom = (maxY - nextY) < 48;
                    if (deltaY < 0 && nextY <= minY + Theme.dp(80)) ZaloClient.loadOlderMessages();
                }
                Keys.onUpPressed: function(event: KeyEvent): void { messageList.scrollMessagesBy(-Theme.dp(64)); event.accepted = true; }
                Keys.onDownPressed: function(event: KeyEvent): void { messageList.scrollMessagesBy(Theme.dp(64)); event.accepted = true; }
                Keys.onPressed: function(event: KeyEvent): void {
                    const page = Math.max(Theme.dp(120), messageList.height * 0.85);
                    if (event.key === Qt.Key_PageUp) {
                        messageList.scrollMessagesBy(-page);
                        event.accepted = true;
                    } else if (event.key === Qt.Key_PageDown) {
                        messageList.scrollMessagesBy(page);
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Home) {
                        messageList.scrollMessagesBy(-(messageList.contentHeight + messageList.height));
                        event.accepted = true;
                    } else if (event.key === Qt.Key_End) {
                        root.jumpToBottom();
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        msgInput.forceActiveFocus();
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Left && event.modifiers === Qt.NoModifier && !UiWindow.isChatFocused) {
                        root.focusSidebarRequested();
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Escape && !UiWindow.isChatFocused) {
                        if (!root.handleEscape()) root.focusSidebarRequested();
                        event.accepted = true;
                    } else if (event.text !== "" && event.text >= " "
                               && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0) {
                        msgInput.forceActiveFocus();
                        msgInput.insert(msgInput.cursorPosition, event.text);
                        event.accepted = true;
                    }
                }

                T.ScrollBar.vertical: ZScrollBar {
                    id: verticalScrollBar
                    objectName: "messageScrollBar"
                    policy: T.ScrollBar.AsNeeded
                }

                add: Transition {
                    NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 150; easing.type: Easing.OutQuad }
                }

                property bool autoScrolling: false
                function scrollToEnd(): void {
                    messageList.autoScrolling = true;
                    messageList.positionViewAtEnd();
                    const end = messageList.originY + messageList.contentHeight + messageList.bottomMargin - messageList.height;
                    if (end > messageList.contentY) messageList.contentY = end;
                    messageList.autoScrolling = false;
                    messageList.stickToBottom = true;
                    messageList.endReached = true;
                }

                property bool stickToBottom: true
                property bool endReached: false
                property int countBeforeReset: 0
                readonly property real distanceToEnd: Math.max(0, originY + contentHeight + bottomMargin - height - contentY)
                property real lastContentY: 0
                property bool resetting: false
                onContentYChanged: {
                    const previous = lastContentY;
                    lastContentY = contentY;
                    if (autoScrolling || resetting || count === 0) return;
                    const distance = Math.max(0, originY + contentHeight + bottomMargin - height - contentY);
                    if (distance <= 2) endReached = true;
                    if (contentY < previous - 0.5 && distance > 2 && endReached) stickToBottom = false;
                    else if (distance <= 2 || (contentY > previous + 0.5 && distance < 48)) stickToBottom = true;
                    if (contentY < previous - 0.5 && (contentY - originY) < height * 1.5
                            && !stickToBottom && !ZaloClient.isLoadingHistory && !ZaloClient.historyExhausted) {
                        ZaloClient.loadOlderMessages();
                    }
                }
                onViewportYChanged: {
                    if (autoScrolling || resetting || count === 0) return;
                    root.updateFloatingDate(distanceToEnd);
                }
                onMovementEnded: {
                    if (autoScrolling || resetting || count === 0) return;
                    root.updateFloatingDate(distanceToEnd);
                }
                onAtYEndChanged: if (atYEnd) root.newBelow = 0
                onCountChanged: {
                    if (stickToBottom) stickyFollowTimer.restart();
                }
                onContentHeightChanged: {
                    if (stickToBottom && !moving) stickyFollowTimer.restart();
                }
                onHeightChanged: {
                    if (stickToBottom || distanceToEnd < 48) {
                        messageList.scrollToEnd();
                    }
                }
                onAtYBeginningChanged: {
                    if (atYBeginning && count > 0 && !stickToBottom && !ZaloClient.isLoadingHistory
                            && !ZaloClient.historyExhausted) {
                        ZaloClient.loadOlderMessages();
                    }
                }
                Connections {
                    target: ZaloClient.messageModel
                    function onIncomingAppended(count: int): void {
                        if (!messageList.stickToBottom) root.newBelow += count;
                    }
                    function onUnreadMarkerChanged(row: int): void {
                        if (row < 0) return;
                        messageList.stickToBottom = false;
                        markerScrollTimer.row = row;
                        markerScrollTimer.restart();
                    }
                    function onModelAboutToBeReset(): void {
                        messageList.countBeforeReset = messageList.count;
                        messageList.resetting = true;
                    }
                    function onModelReset(): void {
                        resettingClearTimer.restart();
                        const added = messageList.count - messageList.countBeforeReset;
                        if (!messageList.stickToBottom && added > 0 && messageList.countBeforeReset > 0) {
                            resetScrollTimer.row = added;
                            resetScrollTimer.restart();
                        }
                    }
                }

                header: Item {
                    width: messageList.width
                    height: ZaloClient.isLoadingHistory ? Theme.dp(36) : 0
                    ZBusyIndicator {
                        anchors.centerIn: parent
                        width: Theme.dp(24)
                        height: Theme.dp(24)
                        visible: ZaloClient.isLoadingHistory
                        running: visible && root.visible && UiWindow.showing
                    }
                }

                delegate: ChatMessageRow {
                    listWidth: messageList.width
                    viewportY: messageList.viewportY
                    viewportHeight: messageList.height
                    scrolling: messageList.moving || messageList.flicking
                    selectionMode: selection.selectionMode
                    selected: selection.selectionMode && selection.contains(msgId)
                    onSelectionToggled: function(id: string): void { selection.toggle(id); }
                    searchFocusId: root.searchFocusId !== "" ? root.searchFocusId : root.foundMsgId
                    flashMsgId: root.flashMsgId
                    touchActionMsgId: root.touchActionMsgId
                    onTouchActionRequested: function(touchMsgId: string): void { root.touchActionMsgId = touchMsgId; }
                    onFocusComposerRequested: msgInput.forceActiveFocus()
                    onOpenMessageMenuRequested: function(item: Item, msg: var, mx: real, my: real): void { root.openMessageMenu(item, msg, mx, my); }
                    onOpenMapPickerRequested: function(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void { root.openMapPicker(anchor, lat, lng, label, fallbackHref); }
                    onOpenReactionDetailsRequested: function(msgId: string, anchor: Item): void { root.openReactionDetails(msgId, anchor); }
                    onOpenSeenDetailsRequested: function(uids: var): void { root.openSeenDetails(uids); }
                    onOpenViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
                    onJumpToMessageRequested: function(msgId: string, cliMsgId: string): void { root.jumpToMessage(msgId, cliMsgId, ""); }
                }
            }

            ChatTypingPill {
                anchors.left: chatBodyArea.left
                anchors.bottom: chatBodyArea.bottom
                anchors.leftMargin: 16
                anchors.bottomMargin: 3
                z: 10
            }

        }

        ChatScheduledStrip {
            Layout.fillWidth: true
            visible: ZaloClient.scheduledMessages.length > 0
        }

        ChatReplyBar {
            Layout.fillWidth: true
            visible: ZaloClient.replyTarget.id !== undefined
            onJumpRequested: {
                if (ZaloClient.replyTarget.id)
                    root.jumpToMessage(ZaloClient.replyTarget.id, "", "");
            }
            onCancelRequested: ZaloClient.clearReplyTarget()
        }

        ChatDraftAttachmentsBar {
            Layout.fillWidth: true
            visible: draftAttachments.count > 0 && ZaloClient.composerLockReason === ""
            rows: draftAttachments.rows
            count: draftAttachments.count
            onRemoveRequested: function(index: int): void { draftAttachments.removeAt(index); }
            onClearRequested: draftAttachments.clear()
        }

        ChatBlockedBanner {
            id: blockedBanner
            visible: ZaloClient.currentConversationBlocked && ZaloClient.composerLockReason === ""
            Layout.fillWidth: true
            Layout.preferredHeight: blockedBanner.implicitHeight
            onUnblockRequested: ZaloClient.unblockUser(ZaloClient.currentConversationId)
        }

        ChatComposerLockBar {
            visible: ZaloClient.composerLockReason !== ""
            Layout.fillWidth: true
            Layout.preferredHeight: 64
            reason: ZaloClient.composerLockReason
            deletable: ZaloClient.composerLockDeletable
            onDeleteRequested: ZaloClient.deleteConversationWithUndo(ZaloClient.currentConversationId)
        }

        ChatSelectionBar {
            visible: selection.selectionMode
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)
            selectedCount: selection.selectedIds.length
            onExitRequested: selection.exit()
            onCopyRequested: {
                if (root.copiedText() !== "") ZaloClient.showNotice(I18n.t("Đã sao chép", "Copied"));
                selection.exit();
            }
            onForwardRequested: {
                ZaloClient.openForwardModalMulti(selection.selectedIds);
                selection.exit();
            }
            onDeleteRequested: root.deleteSelectedPopup().open()
        }

        ChatStickerSuggestStrip {
            id: stickerSuggestStrip
            Layout.fillWidth: true
            suggestions: ZaloClient.stickerSuggestions
            active: ZaloClient.composerLockReason === "" && !selection.selectionMode
            onStickerPicked: function(sticker: var): void {
                ZaloClient.stickers.send(sticker);
                msgInput.forceActiveFocus();
            }
        }

        Rectangle {
            id: phoneCardSuggest
            objectName: "phoneCardSuggest"
            Layout.fillWidth: true
            visible: ZaloClient.phoneCardUid !== "" && ZaloClient.composerLockReason === "" && !selection.selectionMode
            Layout.preferredHeight: visible ? Theme.dp(48) : 0
            radius: Theme.dp(8)
            color: ThemeManager.inputFillColor
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(10)
                anchors.rightMargin: Theme.dp(6)
                spacing: Theme.dp(8)
                ZAvatar {
                    size: 32
                    avatarUrl: ZaloClient.phoneCardAvatar
                    name: ZaloClient.phoneCardName
                }
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Gửi danh thiếp của ", "Send the contact card of ") + ZaloClient.phoneCardName
                    elide: Text.ElideRight
                }
                ZButton {
                    objectName: "phoneCardSend"
                    variant: "primary"
                    iconName: "contact_card"
                    text: I18n.t("Gửi", "Send")
                    onClicked: {
                        if (ZaloClient.sendPhoneCardSuggestion()) msgInput.clear();
                        msgInput.forceActiveFocus();
                    }
                }
                ZIconButton {
                    objectName: "phoneCardDismiss"
                    iconName: "close"
                    tooltip: I18n.t("Bỏ qua", "Dismiss")
                    onClicked: ZaloClient.dismissPhoneCardSuggestion()
                }
            }
        }

        Rectangle {
            id: composerBox
            objectName: "composerBox"
            visible: ZaloClient.composerLockReason === "" && !selection.selectionMode
            Layout.fillWidth: true
            readonly property real textAreaHeight: root.isEditorExpanded
                ? Math.min(Theme.dp(230), Math.max(Theme.dp(110), Math.floor(root.height * 0.38)))
                : Math.max(root.composerCompact ? root.composerOneLineHeight : root.composerMinTextHeight,
                           Math.min(root.composerMaxTextHeight, msgInput.contentHeight + Theme.dp(16)))
            readonly property real barsHeight: (root.isFormattingActive ? Theme.dp(34) : 0) + (ZaloClient.composerUrgency > 0 ? Theme.dp(26) : 0) + (bankChipBar.visible ? bankChipBar.implicitHeight + Theme.dp(4) : 0)
            readonly property real calculatedHeight: root.composerCompact ? barsHeight + textAreaHeight + Theme.dp(4) : Theme.dp(32) + 1 + barsHeight + textAreaHeight + Theme.dp(32)
            height: calculatedHeight
            implicitHeight: calculatedHeight
            Layout.preferredHeight: calculatedHeight

            Behavior on Layout.preferredHeight {
                NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
            }
            color: ThemeManager.surfaceColor

            Rectangle {
                anchors.left: composerBox.left
                anchors.right: composerBox.right
                anchors.top: composerBox.top
                height: 1
                z: 60
                color: ThemeManager.dividerColor
            }

            ComposerRecordingBar {
                anchors.fill: composerBox
                z: 50
                visible: ZaloClient.voiceRecorder.recording
                animate: root.visible && UiWindow.showing
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                ChatComposerToolbar {
                    visible: !root.composerCompact
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(32)
                    overflow: root.composerOverflow
                    emojiPickerOpen: root.emojiPickerOpen
                    emojiPickerTab: root.emojiPickerTab
                    formattingActive: root.isFormattingActive
                    editorExpanded: root.isEditorExpanded
                    moreMenuOpen: root.composerMoreMenuItem !== null && root.composerMoreMenuItem.opened
                    onEmojiPickerRequested: function(tab: int): void { root.openEmojiPicker(tab); }
                    onImageRequested: imageFileDialog.open()
                    onFileRequested: documentFileDialog.open()
                    onMentionRequested: {
                        msgInput.forceActiveFocus();
                        msgInput.insert(msgInput.cursorPosition, "@");
                    }
                    onReminderRequested: root.openReminder()
                    onQuickMessageRequested: root.openQuickMessage()
                    onDoodleRequested: root.openDrawing()
                    onFormattingToggled: root.isFormattingActive = !root.isFormattingActive
                    onExpandToggled: root.isEditorExpanded = !root.isEditorExpanded
                    onMoreRequested: function(anchor: Item): void { root.openComposerMore(anchor); }
                }

                    ComposerBankChips {
                        id: bankChipBar
                        visible: root.bankHintNumber !== ""
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.dp(12)
                        Layout.rightMargin: Theme.dp(12)
                        Layout.topMargin: Theme.dp(4)
                        Layout.preferredHeight: bankChipBar.visible ? bankChipBar.implicitHeight : 0
                        bin: root.bankHintBin
                        bankName: root.bankHintName
                        accountNumber: root.bankHintNumber
                        canSend: root.bankHintBin > 0 && ZaloClient.currentConversationId !== ""
                        onSendRequested: {
                            ZaloClient.sendBankCard(root.bankHintBin, root.bankHintNumber, root.bankHintHolder);
                            msgInput.clear();
                        }
                        onSaveRequested: ZaloClient.ui.openBankAccounts(msgInput.text)
                    }

                    ComposerUrgencyChip {
                        id: urgencyChip
                        visible: ZaloClient.composerUrgency > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: urgencyChip.visible ? 26 : 0
                        urgency: ZaloClient.composerUrgency
                        onClearRequested: ZaloClient.setComposerUrgency(0)
                    }

                    ComposerFormatToolbar {
                        id: rtfToolbar
                        Layout.fillWidth: true
                        active: root.isFormattingActive
                        undoShortcut: root.undoShortcut
                        redoShortcut: root.redoShortcut
                        onCloseRequested: root.isFormattingActive = false
                        onActionTriggered: function(st: string, anchor: Item): void {
                            if (st === "size") root.openFormatPopup(root.fontSizeMenu(), anchor);
                            else if (st === "color") root.openFormatPopup(root.textColorMenu(), anchor);
                            else if (st === "lst_1" || st === "lst_2") root.toggleList(st);
                            else if (st === "ind_inc") root.changeIndent(1);
                            else if (st === "ind_dec") root.changeIndent(-1);
                            else if (st === "undo") { msgInput.undo(); msgInput.forceActiveFocus(); }
                            else if (st === "redo") { msgInput.redo(); msgInput.forceActiveFocus(); }
                            else if (st === "clear") root.clearFormatting();
                            else root.applyStyle(st);
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 0

                        ZIconButton {
                            id: attachButton
                            objectName: "composerAttachButton"
                            visible: root.composerCompact
                            Layout.alignment: Qt.AlignVCenter
                            Layout.leftMargin: Theme.dp(6)
                            iconName: "more_horiz"
                            iconFilled: false
                            onHoveredChanged: {
                                if (hovered && root.composerCompact && !(root.composerMoreMenuItem && root.composerMoreMenuItem.opened)) root.openComposerMore(attachButton);
                                else if (!hovered && root.composerMoreMenuItem) root.composerMoreMenuItem.scheduleClose();
                            }
                            onClicked: root.openComposerMore(attachButton)
                        }

                    Item {
                        id: composerLayer
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        MouseArea {
                            objectName: "msgInputPadding"
                            anchors.fill: parent
                            cursorShape: Qt.IBeamCursor
                            acceptedButtons: Qt.LeftButton
                            onPressed: {
                                if (!msgInput.activeFocus) msgInput.cursorPosition = msgInput.length;
                                msgInput.forceActiveFocus();
                            }
                        }

                        Text {
                            id: composerHintLabel
                            visible: root.composerCompact && msgInput.length === 0 && msgInput.preeditText === ""
                                && composerLayer.width > composerHintMetrics.advanceWidth + Theme.dp(24)
                            x: flickArea.x
                            y: flickArea.y + msgInput.cursorRectangle.y
                            height: msgInput.cursorRectangle.height
                            verticalAlignment: Text.AlignVCenter
                            text: composerHintMetrics.text
                            color: ThemeManager.placeholderColor
                            font: msgInput.font
                            textFormat: Text.PlainText
                        }

                        Flickable {
                            id: flickArea
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(12)
                            anchors.rightMargin: Theme.dp(12)
                            transform: Translate { id: composerShift }
                            SequentialAnimation {
                                id: composerShake
                                NumberAnimation { target: composerShift; property: "x"; to: -Theme.dp(6); duration: 40 }
                                NumberAnimation { target: composerShift; property: "x"; to: Theme.dp(6); duration: 80 }
                                NumberAnimation { target: composerShift; property: "x"; to: -Theme.dp(4); duration: 70 }
                                NumberAnimation { target: composerShift; property: "x"; to: 0; duration: 60 }
                            }
                            anchors.topMargin: root.composerCompact ? Math.max(0, (composerLayer.height - msgInput.contentHeight) / 2) : Theme.dp(6)
                            anchors.bottomMargin: root.composerCompact ? Math.max(0, (composerLayer.height - msgInput.contentHeight) / 2) : Theme.dp(4)
                            contentWidth: width
                            contentHeight: msgInput.contentHeight
                            clip: true

                            T.TextArea.flickable: ZTextArea {
                                id: msgInput
                                ZEditMenu {
                                    id: msgInputEditMenu
                                    target: msgInput
                                    formattingEnabled: true
                                    onFormatStyleRequested: function(st: string): void { root.applyStyle(st); }
                                    onFormatListRequested: function(st: string): void { root.toggleList(st); }
                                    onClearFormattingRequested: root.clearFormatting()
                                }
                                TapHandler {
                                    acceptedButtons: Qt.RightButton
                                    onTapped: function(point: QEventPoint): void { msgInputEditMenu.openAt(point.position); }
                                }
                                objectName: "msgInput"
                                wrapMode: TextEdit.Wrap
                                color: ThemeManager.textColor
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSubtitle
                                persistentSelection: true
                                Component.onCompleted: ZaloClient.composer.attach(msgInput.textDocument, msgInput)
                                onCursorRectangleChanged: {
                                    const r = msgInput.cursorRectangle;
                                    if (r.y < flickArea.contentY) flickArea.contentY = r.y;
                                    else if (r.y + r.height > flickArea.contentY + flickArea.height)
                                        flickArea.contentY = r.y + r.height - flickArea.height;
                                }
                                onSelectionStartChanged: ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd)
                                onSelectionEndChanged: ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd)
                                padding: 0
                                background: null
                                placeholderText: root.composerCompact
                                    ? ""
                                    : I18n.t("Nhập @, tin nhắn tới ", "Type @, message to ") + ZaloClient.currentConversationName
                                placeholderTextColor: ThemeManager.placeholderColor

                                Keys.onPressed: function(event: KeyEvent): void {
                                    if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_V) {
                                        if (ZaloClient.pasteClipboardToDraft()) {
                                            event.accepted = true;
                                            return;
                                        }
                                    } else if (event.key === Qt.Key_Escape && draftAttachments.count > 0) {
                                        draftAttachments.removeAt(draftAttachments.count - 1);
                                        event.accepted = true;
                                        return;
                                    } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_B) {
                                        event.accepted = true;
                                        root.applyStyle("b");
                                    } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_I) {
                                        event.accepted = true;
                                        root.applyStyle("i");
                                    } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_U) {
                                        event.accepted = true;
                                        root.applyStyle("u");
                                    } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_X) {
                                        event.accepted = true;
                                        root.applyStyle("s");
                                    } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_N) {
                                        event.accepted = true;
                                        root.clearFormatting();
                                    } else if ((event.modifiers & Qt.ControlModifier) && (event.modifiers & Qt.ShiftModifier) && event.key === Qt.Key_Z) {
                                        event.accepted = true;
                                        msgInput.redo();
                                    } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Z) {
                                        event.accepted = true;
                                        msgInput.undo();
                                    } else if ((event.modifiers & Qt.ControlModifier) && event.key === Qt.Key_Y) {
                                        event.accepted = true;
                                        msgInput.redo();
                                    } else if (event.modifiers === Qt.NoModifier && event.key === Qt.Key_PageUp) {
                                        messageList.scrollMessagesBy(-Math.max(Theme.dp(120), messageList.height * 0.85));
                                        event.accepted = true;
                                    } else if (event.modifiers === Qt.NoModifier && event.key === Qt.Key_PageDown) {
                                        messageList.scrollMessagesBy(Math.max(Theme.dp(120), messageList.height * 0.85));
                                        event.accepted = true;
                                    }
                                }

                                onTextChanged: {
                                    root.updateSuggestions();
                                    root.refreshBankHint();
                                    if (msgInput.preeditText === "") {
                                        ZaloClient.updateStickerSuggestions(msgInput.text);
                                        ZaloClient.updatePhoneCardSuggestion(msgInput.text);
                                    }
                                    if (!root.loadingDraft) {
                                        draftSaveTimer.restart();
                                        if (msgInput.activeFocus && (msgInput.text !== "" || msgInput.preeditText !== "")) {
                                            ZaloClient.notifyTyping();
                                        }
                                    }
                                }
                                onPreeditTextChanged: {
                                    root.updateSuggestions();
                                    if (!root.loadingDraft && msgInput.activeFocus && msgInput.preeditText !== "") {
                                        ZaloClient.notifyTyping();
                                    }
                                }
                                onCursorPositionChanged: {
                                    ZaloClient.composer.refresh(msgInput.selectionStart, msgInput.selectionEnd);
                                    if (suggest.mode !== "") root.updateSuggestions();
                                }
                                Keys.onUpPressed: function(event: KeyEvent): void {
                                    if (suggest.count === 0 && msgInput.text === "" && msgInput.preeditText === ""
                                            && event.modifiers === Qt.NoModifier && messageList.visible) {
                                        messageList.forceActiveFocus();
                                        messageList.scrollMessagesBy(-Theme.dp(64));
                                        event.accepted = true;
                                        return;
                                    }
                                    if (suggest.count === 0) { event.accepted = false; return; }
                                    suggest.index = (suggest.index + suggest.count - 1) % suggest.count;
                                }
                                Keys.onDownPressed: function(event: KeyEvent): void {
                                    if (suggest.count === 0) { event.accepted = false; return; }
                                    suggest.index = (suggest.index + 1) % suggest.count;
                                }
                                Keys.onTabPressed: function(event: KeyEvent): void {
                                    if (suggest.count === 0) { event.accepted = false; return; }
                                    root.acceptSuggestion(suggest.index);
                                }

                                Keys.onReturnPressed: function(event: KeyEvent): void {
                                    root.handleComposerReturn(event);
                                }
                                Keys.onEnterPressed: function(event: KeyEvent): void {
                                    root.handleComposerReturn(event);
                                }
                                Keys.onEscapePressed: function(event: KeyEvent): void {
                                    if (suggest.count > 0) {
                                        event.accepted = true;
                                        suggest.close();
                                        return;
                                    }
                                    if (root.handleEscape()) {
                                        event.accepted = true;
                                        return;
                                    }
                                    if (!UiWindow.isChatFocused) {
                                        root.focusSidebarRequested();
                                        event.accepted = true;
                                        return;
                                    }
                                    event.accepted = false;
                                }
                            }
                        }

                        ChatGifSuggestPopup {
                            count: suggest.count
                            mode: suggest.mode
                            items: suggest.items
                            index: suggest.index
                            composerFocused: msgInput.activeFocus
                            composerY: composerBox.y
                            hostWidth: composerLayer.width
                            areaHeight: root.height
                            onChosen: function(index: int): void { root.acceptSuggestion(index); }
                        }

                        ChatSuggestPopup {
                            count: suggest.count
                            mode: suggest.mode
                            items: suggest.items
                            index: suggest.index
                            composerFocused: msgInput.activeFocus
                            composerY: composerBox.y
                            areaHeight: root.height
                            onChosen: function(index: int): void { root.acceptSuggestion(index); }
                        }
                    }

                        ZIconButton {
                            id: emojiButton
                            objectName: "composerEmojiButton"
                            visible: root.composerCompact
                            Layout.alignment: Qt.AlignVCenter
                            iconName: "sticker"
                            onHoveredChanged: {
                                if (hovered && root.composerCompact && !root.emojiPickerOpen) root.openEmojiPicker(0);
                                else if (!hovered && root.emojiPickerOpen) emojiLeaveTimer.restart();
                            }
                            onClicked: root.openEmojiPicker(0)
                        }

                        ComposerSendButtons {
                            visible: root.composerCompact
                            Layout.alignment: Qt.AlignVCenter
                            Layout.rightMargin: Theme.dp(6)
                            hasDraft: root.hasComposerDraft
                            onSendRequested: root.sendComposer()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        visible: !root.composerCompact
                        Layout.preferredHeight: 1
                        color: ThemeManager.dividerColor
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        visible: !root.composerCompact
                        Layout.preferredHeight: Theme.dp(32)
                        color: "transparent"

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(12)
                            anchors.rightMargin: Theme.dp(12)
                            spacing: Theme.dp(8)

                            ZText {
                                Layout.fillWidth: true
                                text: I18n.t("Nhấn Enter để gửi, Shift + Enter để xuống dòng", "Press Enter to send, Shift + Enter for new line")
                                elide: Text.ElideRight
                                font.pixelSize: Theme.fontCaption
                                color: ThemeManager.secondaryTextColor
                                visible: root.width >= Theme.dp(420) && (msgInput.activeFocus || msgInput.text !== "" || msgInput.preeditText !== "")
                            }

                            Item { Layout.fillWidth: true }

                            ComposerSendButtons {
                                hasDraft: root.hasComposerDraft
                                onSendRequested: root.sendComposer()
                            }
                        }
                    }
            }
        }
    }

    Item {
        id: infoSlot
        objectName: "conversationInfoSlot"
        visible: ZaloClient.ui.showConversationInfo && !root.infoOverlay
        Layout.fillHeight: true
        Layout.preferredWidth: visible ? root.infoPanelWidth : 0
    }
    }

    Loader {
        id: docsLoader
        active: root.docsMode
        visible: active
        z: 4
        anchors.top: root.top
        anchors.topMargin: Theme.dp(56)
        anchors.bottom: root.bottom
        anchors.left: root.left
        anchors.right: root.right
        anchors.rightMargin: infoSlot.visible ? infoSlot.width : 0
        source: active ? Qt.resolvedUrl("../sidebar/CloudView.qml") : ""
    }

    Connections {
        target: docsLoader.item
        ignoreUnknownSignals: true
        function onMessageRequested(): void { root.docsView = false; }
    }

    Connections {
        target: ZaloClient
        function onCurrentConversationChanged(): void { root.docsView = false; }
    }

    Rectangle {
        anchors.fill: parent
        visible: root.infoOverlay
        color: "#40000000"
        z: 40
        MouseArea {
            anchors.fill: parent
            onClicked: ZaloClient.ui.showConversationInfo = false
        }
    }

    Loader {
        id: conversationInfoLoader
        objectName: "conversationInfoLoader"
        active: ZaloClient.ui.showConversationInfo
        visible: active
        anchors.top: root.top
        anchors.bottom: root.bottom
        anchors.right: root.right
        width: root.infoPanelWidth
        z: 41
        source: active ? Qt.resolvedUrl("ConversationInfoPanel.qml") : ""
        onLoaded: if (item) item.objectName = "conversationInfoPanel"
    }

    property bool emojiPickerOpen: false
    property int emojiPickerTab: 0
    function openEmojiPicker(tab: int): void {
        root.emojiPickerTab = tab;
        if (root.emojiPickerOpen && emojiPickerLoader.item) {
            (emojiPickerLoader.item as EmojiPickerPopup).tab = tab;
            root.preparePickerTab(tab);
            return;
        }
        root.emojiPickerOpen = true;
    }
    function preparePickerTab(tab: int): void {
        if (tab === 1) ZaloClient.stickers.load();
        else if (tab === 2 && ZaloClient.gifResults.length === 0) ZaloClient.loadGifs("");
    }
    onEmojiPickerOpenChanged: {
        if (emojiPickerOpen) emojiPopup.open();
        else emojiPopup.close();
    }
    function emojiSearchFocused(): bool {
        return emojiPickerLoader.item ? (emojiPickerLoader.item as EmojiPickerPopup).searchFocused : false;
    }
    function closeEmojiPicker(): void {
        root.emojiPickerOpen = false;
    }
    Timer {
        id: emojiLeaveTimer
        interval: 220
        onTriggered: if (!emojiButton.hovered && !emojiPickerHover.hovered && !root.emojiSearchFocused()) root.closeEmojiPicker()
    }
    Connections {
        target: ZaloClient
        function onUserInputReceived(): void {
            if (root.emojiPickerOpen && root.composerCompact && !root.emojiSearchFocused()
                    && !(emojiPickerLoader.item && emojiPickerHover.hovered)) root.closeEmojiPicker();
        }
    }
    ZPopup {
        id: emojiPopup
        parent: root
        x: root.composerCompact ? root.chatColumnWidth - width - Theme.menuGap : Theme.menuGap
        y: root.composerCompact ? Math.max(16, root.itemTopInRoot(composerBox) - height - Theme.menuGap) : Math.max(16, root.height - composerBox.height - Theme.menuGap - height)
        width: Math.min(Theme.dp(380), root.chatColumnWidth - 32)
        height: Math.min(root.height - 32, Theme.dp(420))
        padding: 0
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        onClosed: root.emojiPickerOpen = false
        background: Item {}
        contentItem: Loader {
            id: emojiPickerLoader
            active: root.emojiPickerOpen
            anchors.fill: parent
            source: active ? Qt.resolvedUrl("EmojiPickerPopup.qml") : ""
            HoverHandler {
                id: emojiPickerHover
                onHoveredChanged: if (!hovered) emojiLeaveTimer.restart()
            }
            onLoaded: {
                (item as EmojiPickerPopup).tab = root.emojiPickerTab;
                root.preparePickerTab(root.emojiPickerTab);
            }
        }
    }
    Connections {
        target: emojiPickerLoader.item
        ignoreUnknownSignals: true
        function onEmojiSelected(emoji: string): void {
            const pos = msgInput.cursorPosition;
            let text = emoji;
            if (root.suggestSource.isPrintableToken(emoji)) {
                const before = pos > 0 ? msgInput.getText(pos - 1, pos) : "";
                const after = msgInput.getText(pos, pos + 1);
                if (before.length > 0 && !root.suggestSource.hasWhitespace(before)) text = " " + text;
                if (after.length === 0 || !root.suggestSource.hasWhitespace(after)) text = text + " ";
            }
            msgInput.insert(pos, text);
            msgInput.forceActiveFocus();
        }
        function onStickerSelected(sticker: var): void {
            ZaloClient.stickers.send(sticker);
            root.emojiPickerOpen = false;
            msgInput.forceActiveFocus();
        }
        function onGifSelected(url: string): void {
            ZaloClient.sendGifFromUrl(url);
            root.emojiPickerOpen = false;
            msgInput.forceActiveFocus();
        }
    }

    PinDetailHost {
            id: pinDetailHost
            popup: pinDetailPopup
            PinDetailPopup {
                id: pinDetailPopup
                topicId: pinDetailHost.topicId
            hostWidth: root.width
            hostHeight: root.height
            onJumpRequested: function(msgId: string, cliMsgId: string): void {
                root.jumpToMessage(msgId, cliMsgId, "closePin");
            }
            onCopyRequested: function(text: string): void {
                root.copyPinText(text);
            }
        }
        }

    function openPinDetail(topicId: string): void {
        if (topicId === "") return;
        pinDetailHost.topicId = "";
        pinDetailHost.topicId = topicId;
        pinDetailPopup.open();
    }

    function copyPinText(text: string): void {
        ZaloClient.copyText(text);
        ZaloClient.showNotice(I18n.t("Đã sao chép", "Copied"));
    }

    Component {
        id: headerMoreMenuComponent
        ChatHeaderMoreMenu {
            searchOverflow: root.headerSearchOverflow
            canAddMembers: chatHeaderBar.canAddMembers
            onSearchRequested: root.openSearch()
            onAddToGroupsRequested: chatHeaderBar.openAddToGroups()
        }
    }

    Component {
        id: composerMoreMenuComponent
        ComposerMoreMenu {
            composerCompact: root.composerCompact
            composerTop: root.itemTopInRoot(composerBox)
            composerBox: composerBox
            attachHovered: attachButton.hovered
            isEditorExpanded: root.isEditorExpanded
            isFormattingActive: root.isFormattingActive
            onRepositionRequested: root.repositionComposerMore()
            onImageRequested: imageFileDialog.open()
            onFileRequested: documentFileDialog.open()
            onDrawingRequested: root.openDrawing()
            onMentionRequested: {
                msgInput.forceActiveFocus();
                msgInput.insert(msgInput.cursorPosition, "@");
            }
            onReminderRequested: root.openReminder()
            onNoteRequested: root.openCreateNote()
            onQuickMessageRequested: root.openQuickMessage()
            onFormattingToggleRequested: root.isFormattingActive = !root.isFormattingActive
            onEditorToggleRequested: root.isEditorExpanded = !root.isEditorExpanded
        }
    }

    Connections {
        target: root
        ignoreUnknownSignals: true
        function onChatColumnWidthChanged(): void { root.repositionComposerMore(); }
        function onWidthChanged(): void { root.repositionComposerMore(); }
        function onHeightChanged(): void { root.repositionComposerMore(); }
    }

    PinMenuHost {
            id: pinMenuHost
            popup: pinItemMenu
            ZPopupMenu {
                id: pinItemMenu
                PinTopicView {
                    id: pinMenuTopic
                    source: pinItemMenu.topic
                }
                readonly property var topic: pinMenuHost.topic
                readonly property int topicIndex: pinMenuHost.topicIndex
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
                            root.jumpToMessage(pinItemMenu.topicMsgId, pinItemMenu.topicCliMsgId, "collapsePin");
                        }
                    }
                    ZMenuRow {
                        visible: pinItemMenu.topicTitle !== ""
                        icon: "copy"
                        label: I18n.t("Sao chép", "Copy")
                        onTriggered: {
                            pinItemMenu.close();
                            root.copyPinText(ZaloClient.pins.detailText(pinItemMenu.topicId) || pinItemMenu.topicTitle);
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

    function openPinMenu(topic: var, index: int, anchorItem: Item): void {
        pinMenuHost.topic = topic;
        pinMenuHost.topicIndex = index;
        const p = root.mapFromItem(anchorItem, anchorItem.width, anchorItem.height);
        root.placePopup(pinItemMenu, p.x - pinItemMenu.width, p.y + 4);
        pinItemMenu.open();
    }

    Component {
        id: reactionPopupComponent
        ReactionDetailsPopup {
            messageId: root.reactionMsgId
            view: root.reactionView
            tab: root.reactionTab
            areaWidth: root.width
            areaHeight: root.height
            onTabSelected: function(emoji: string): void { root.reactionTab = emoji; }
        }
    }

    Component {
        id: seenPopupComponent
        SeenByPopup {
            uids: root.seenDetailsUids
            areaWidth: root.width
            areaHeight: root.height
        }
    }

    Component {
        id: mapPickerMenuComponent
        ChatMapPickerMenu {
            onProviderChosen: function(provider: string): void {
                ZaloClient.openLocationInMap(provider, root.mapPickerLat, root.mapPickerLng,
                                             root.mapPickerLabel, root.mapPickerFallbackHref);
            }
        }
    }

    Component {
        id: messageMenuComponent
        ChatMessageMenu {
            id: messageMenu
            input: msgInput
            messageId: root.menuMessageId
            messageText: root.menuMessageText
            messageIsMine: root.menuMessageIsMine
            messageType: root.menuMessageType
            messageUrl: root.menuMessageUrl
            onViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
            onSelectionRequested: function(msgId: string): void { selection.enter(msgId); }
            onQuickMessageRequested: function(text: string): void { root.openQuickMessageWithText(text); }
            onSaveImageRequested: saveImageDialog.open()
            onSaveFileRequested: saveFileDialog.open()
            onDeleteForEveryoneRequested: function(msgId: string): void {
                root.deleteEveryoneMsgId = msgId;
                root.deleteEveryonePopup().open();
            }
        }
    }
    Component {
        id: fontSizePopupComponent
        ComposerFontSizePopup {
            onStyleChosen: function(st: string): void { root.applyStyle(st); }
        }
    }

    Component {
        id: textColorPopupComponent
        ComposerTextColorPopup {
            onStyleChosen: function(st: string): void { root.applyStyle(st); }
        }
    }

    Component {
        id: quickMsgPopupComponent
        ChatQuickMessagePopup {
            host: root
            input: msgInput
        }
    }

    Component {
        id: reminderPopupComponent
        ChatReminderPopup {
            host: root
            input: msgInput
        }
    }

    ZFilePicker {
        id: saveImageDialog
        title: I18n.t("Lưu ảnh", "Save picture")
        fileMode: ZFilePicker.SaveFile
        currentFile: ZaloClient.suggestedMediaSaveUrl(root.menuMessageUrl || "")
        onAccepted: ZaloClient.saveMediaTo(root.menuMessageUrl, root.fileUrlText(selectedFile))
    }

    Component {
        id: deleteEveryoneDialogComponent
        ZConfirmDialog {
            objectName: "deleteEveryoneDialog"
            danger: true
            title: I18n.t("Xóa tin nhắn với mọi người?", "Delete for everyone?")
            okText: I18n.t("Xóa", "Delete")
            ZText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Tin nhắn sẽ bị xóa khỏi nhóm với tất cả thành viên.", "The message is removed from the group for every member.")
            }
            onAccepted: ZaloClient.deleteMessageForEveryone(root.deleteEveryoneMsgId)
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
            onAccepted: ZaloClient.createNote(TextUtils.trimmed(createNoteInput.text))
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
            title: I18n.t("Xóa %1 tin nhắn ở phía bạn?", "Delete %1 messages for you?").arg(selection.selectedIds.length)
            okText: I18n.t("Xóa", "Delete")
            ZText {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Người khác vẫn thấy các tin nhắn này.", "Other people still see these messages.")
            }
            onAccepted: {
                ZaloClient.deleteMessagesForMe(selection.selectedIds);
                selection.exit();
            }
        }
    }

    ZFilePicker {
        id: saveFileDialog
        title: I18n.t("Lưu tệp", "Save file")
        fileMode: ZFilePicker.SaveFile
        currentFile: root.menuMessageType === "file" && root.menuMessageText !== ""
                     ? ZaloClient.downloadFileUrl(root.menuMessageText)
                     : ZaloClient.suggestedMediaSaveUrl(root.menuMessageUrl || "")
        onAccepted: ZaloClient.saveMediaTo(root.menuMessageUrl, root.fileUrlText(selectedFile))
    }

    ZFilePicker {
        id: imageFileDialog
        title: I18n.t("Chọn hình ảnh để gửi", "Select photo to send")
        fileMode: ZFilePicker.OpenFiles
        nameFilters: [I18n.t("Hình ảnh (*.png *.jpg *.jpeg *.gif *.webp *.bmp)", "Images (*.png *.jpg *.jpeg *.gif *.webp *.bmp)"), I18n.t("Tất cả các tệp (*.*)", "All files (*.*)")]
        onAccepted: draftAttachments.addFiles(selectedFiles)
    }

    ZFilePicker {
        id: documentFileDialog
        title: I18n.t("Chọn tệp tin đính kèm", "Select document to attach")
        fileMode: ZFilePicker.OpenFiles
        nameFilters: [I18n.t("Tất cả các tệp (*.*)", "All files (*.*)")]
        onAccepted: draftAttachments.addFiles(selectedFiles)
    }

    Item {
        objectName: "compactBackArea"
        anchors.fill: parent
        z: 100

        TapHandler {
            acceptedButtons: Qt.BackButton
            gesturePolicy: TapHandler.DragThreshold
            onTapped: root.compactBack()
        }
    }
}
