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
    objectName: "chatArea"
    color: ThemeManager.chatBackgroundColor
    signal focusSidebarRequested()
    function focusComposer(): void {
        composerBox.focusInput();
    }

    property bool showInChatSearch: false
    property alias isFormattingActive: composerBox.formattingActive
    MessageMenuMessageView { id: menuSource }
    MessageMenuInfoView { id: menuInfoSource }
    ConversationSwitchView { id: switchSource }
    ChatScrollPolicy {
        id: scrollPolicy
        contentY: messageList.contentY
        originY: messageList.originY
        contentHeight: messageList.contentHeight
        topMargin: messageList.topMargin
        bottomMargin: messageList.bottomMargin
        viewHeight: messageList.height
        count: messageList.count
        moving: messageList.moving
        flicking: messageList.flicking
        atYBeginning: messageList.atYBeginning
        loadingHistory: ZaloClient.isLoadingHistory
        historyExhausted: ZaloClient.historyExhausted
        onLoadOlderRequested: ZaloClient.loadOlderMessages()
        onFollowEndRequested: function(deferred: bool): void {
            if (deferred) stickyFollowTimer.restart();
            else messageList.scrollToEnd();
        }
        onRevealSettleRequested: function(row: int): void {
            revealSettleTimer.row = row;
            revealSettleTimer.restart();
        }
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

    Timer { id: resettingClearTimer; interval: 0; onTriggered: scrollPolicy.endReset() }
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
    Timer { id: revealSettleTimer; property int row: -1; interval: 0; onTriggered: root.placeRevealedRow(row) }
    readonly property int infoPanelWidth: root.compactWindow ? width : Math.min(Theme.dp(310), width)
    readonly property bool infoOverlay: ZaloClient.ui.showConversationInfo && (root.compactWindow || width < Theme.dp(660))
    readonly property real chatColumnWidth: width - (ZaloClient.ui.showConversationInfo && !root.infoOverlay ? root.infoPanelWidth : 0)
    readonly property bool headerSearchOverflow: root.chatColumnWidth < Theme.dp(420)
    readonly property bool headerOverflow: root.compactWindow || root.headerSearchOverflow
    readonly property bool composerOverflow: root.chatColumnWidth < Theme.dp(ZaloClient.currentConversationIsGroup ? 470 : 400)
    property alias searchHits: chatSearchBar.hits
    property alias searchCursor: chatSearchBar.cursor
    readonly property string searchFocusId: chatSearchBar.focusId

    function showSearchHit(): void {
        const id = root.searchFocusId;
        if (id !== "") reveal.start(ChatRevealFlow.Search, id);
    }
    property string menuMessageId: ""
    property string menuMessageText: ""
    property bool menuMessageIsMine: false
    property string menuMessageType: ""
    property string menuMessageUrl: ""

    function openSearch(): void {
        root.docsView = false;
        root.foundMsgId = "";
        root.showInChatSearch = true;
        chatSearchBar.focusInput();
    }

    function closeSearch(): void {
        chatSearchBar.reset();
        root.showInChatSearch = false;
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
    readonly property ReactionDetailView reactionView: ZaloClient.reactionBoard.detailView(root.reactionMsgId)
    Binding { target: root.reactionView; property: "tab"; value: root.reactionTab }
    property string reactionTab: ""
    property ReactionDetailsPopup reactionPopupItem: null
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
    function reactionPopupWindow(): ReactionDetailsPopup {
        if (!root.reactionPopupItem) root.reactionPopupItem = reactionPopupComponent.createObject(root, { parent: root }) as ReactionDetailsPopup;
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
    Connections {
        target: messageList
        enabled: root.reactionPopupItem !== null && root.reactionPopupItem.opened
        function onContentYChanged(): void { root.reactionPopupItem.close(); }
    }
    function openReactionDetails(msgId: string, anchor: Item): void {
        root.reactionMsgId = msgId;
        root.reactionTab = "";
        ZaloClient.reactionBoard.detailView(msgId);
        const popup = root.reactionPopupWindow();
        const pill = anchor as ChatReactionPill;
        const h = anchor.height;
        const p = root.mappedPoint(anchor, anchor.width / 2, 0);
        popup.openAt(pill, p.x, p.y, p.y + h);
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
    property ZConfirmDialog translateConsentDialogItem: null
    property string translateMsgId: ""
    property string translateText: ""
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
        if (!composerBox.toolsOnTop || !anchor || !anchor.visible) return;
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
        const blank = ZaloClient.mediaSaver.blankDrawing();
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
    function requestTranslation(msgId: string, text: string): void {
        if (ZaloClient.translator.mode !== "ask") {
            ZaloClient.translator.translate(msgId, text);
            return;
        }
        root.translateMsgId = msgId;
        root.translateText = text;
        if (!root.translateConsentDialogItem) root.translateConsentDialogItem = translateConsentDialogComponent.createObject(root, { parent: root }) as ZConfirmDialog;
        root.translateConsentDialogItem.open();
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
        menuInfoSource.source = ZaloClient.chatController.menuInfoFor(menuSource.messageId);
        if (!menuInfoSource.hasMenu) return;
        const menu = root.messageMenuPopup();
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

    property alias draftConvId: composerBox.draftConvId
    property string touchActionMsgId: ""
    property double convSwitchAt: 0
    MessageSelection {
        id: selection
    }
    Timer {
        id: scrollAnchorTimer
        interval: 400
        onTriggered: {
            if (TextUtils.nowMs() - root.convSwitchAt < 1000) return;
            root.saveScrollAnchor(ZaloClient.currentConversationId);
        }
    }
    function saveScrollAnchor(convId: string): void {
        if (convId === "") return;
        if (messageList.stickToBottom || messageList.distanceToEnd < 48) {
            ZaloClient.setScrollAnchor(convId, "");
            return;
        }
        const idx = messageList.indexAt(20, messageList.contentY + messageList.topMargin + 4);
        const item = idx >= 0 ? (messageList.itemAtIndex(idx) as ChatMessageRow) : null;
        if (item && item.msgId) ZaloClient.setScrollAnchor(convId, item.msgId);
    }
    Connections {
        target: messageList
        function onMovementEnded(): void { scrollAnchorTimer.restart(); }
        function onViewportYChanged(): void {
            if (!messageList.moving && !messageList.flicking && scrollPolicy.scrollIdle()) {
                scrollAnchorTimer.restart();
            }
        }
    }
    property string flashMsgId: ""
    property var viewerMediaItems: null
    ChatRevealFlow {
        id: reveal
        model: ZaloClient.messageModel
        onRequested: function(msgId: string): void { ZaloClient.requestReveal(msgId); }
        onNextReactionNeeded: root.revealNextReaction()
        onMissing: ZaloClient.showNotice(I18n.t("Tin nhắn này không có trong lịch sử đã lưu trên máy.",
                                                "This message is not in the history stored on this device."))
        onShown: function(row: int, msgId: string, kind: int, after: int): void {
            if (kind === ChatRevealFlow.Found) root.foundMsgId = msgId;
            root.revealAndFlash(row, msgId);
            if (after === ChatRevealFlow.ClosePin && root.pinDetailItem) root.pinDetailItem.close();
            if (after !== ChatRevealFlow.Stay) pinBar.expanded = false;
        }
    }
    function jumpToMessage(msgId: string, cliMsgId: string, after: int): void {
        reveal.start(ChatRevealFlow.Jump, msgId, cliMsgId, after);
    }
    function flashMessage(msgId: string): void {
        root.flashMsgId = "";
        root.flashMsgId = msgId;
        flashTimer.restart();
    }
    Timer { id: flashTimer; interval: 900; onTriggered: root.flashMsgId = "" }
    property string foundMsgId: ""
    Timer { id: revealSearchTimer; property string msgId: ""; interval: 0; onTriggered: reveal.start(ChatRevealFlow.Found, msgId) }

    function revealOverlayTop(): real {
        return (pinBar.visible ? pinBar.height : 0) + (root.showInChatSearch ? 42 + 12 : 0) + 12;
    }
    function revealMessageAtRow(row: int): void {
        const valid = row >= 0 && row < messageList.count;
        scrollPolicy.beginReveal(valid ? row : -1);
        if (!valid) return;
        if (!messageList.itemAtIndex(row)) messageList.positionViewAtIndex(row, ListView.Center);
        root.placeRevealedRow(row);
    }
    function placeRevealedRow(row: int): void {
        const item = messageList.itemAtIndex(row);
        if (!item) return;
        messageList.contentY = scrollPolicy.revealContentY(item.y, item.height, root.revealOverlayTop());
    }

    function goToNextUnreadReaction(): void {
        reveal.beginReactionWalk();
    }
    function revealNextReaction(): void {
        root.revealReaction(ZaloClient.reactionBoard.nextUnreadId());
    }
    function revealReaction(msgId: string): void {
        if (msgId === "") return;
        reveal.start(ChatRevealFlow.Reaction, msgId);
        ZaloClient.reactionBoard.markSeen(msgId);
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
            reveal.start(ChatRevealFlow.ReactionJump, msgId);
            ZaloClient.reactionBoard.markSeen(msgId);
        }
    }

    function jumpToBottom(): void {
        messageList.scrollToEnd();
        scrollPolicy.clearNewBelow();
    }

    Component.onCompleted: {
        ZaloClient.screenshot.registerChatItem(root);
        if (ZaloClient.currentConversationId !== "") composerBox.loadDraft();
        draftAttachments.drainPending();
    }

    onVisibleChanged: {
        if (visible) draftAttachments.drainPending();
    }

    Component.onDestruction: {
        ZaloClient.screenshot.registerChatItem(null);
        composerBox.flushDraft();
    }

    ChatDraftAttachments {
        id: draftAttachments
    }

    function fileUrlText(u: url): string {
        return "" + u;
    }

    function stepReplyId(direction: int): string {
        return ZaloClient.stepReplyTarget(direction);
    }

    function copiedText(): string {
        return ZaloClient.copyMessages(selection.selectedIds);
    }

    function sendPhoneCard(): void {
        if (ZaloClient.sendPhoneCardSuggestion()) composerBox.input.clear();
        composerBox.focusInput();
    }

    Connections {
        target: ImageViewerState
        function onDrawingReady(filePath: string): void {
            draftAttachments.putFile(filePath, ImageViewerState.draftUrl);
        }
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
        composerBox.focusInput();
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
                 && !(ZaloClient.calls.capture.screenPickerOpen)
                 && (selection.selectionMode || root.showInChatSearch || ZaloClient.replyTarget.id !== undefined)
        onActivated: root.handleEscape()
    }
    Connections {
        target: ZaloClient
        function onRevealRequested(msgId: string): void { revealSearchTimer.msgId = msgId; revealSearchTimer.restart(); }
        function onRevealFinished(msgId: string, outcome: int): void { reveal.finish(msgId); }
        function onSwipeBackRequested(): void { root.compactBack(); }
        function onCurrentConversationChanged(): void {
            root.foundMsgId = "";
            if (ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === root.draftConvId) return;
            root.closeSearch();
            selection.exit();
            composerBox.closeSuggestions();
            draftAttachments.clear();
            switchSource.source = ZaloClient.chatController.switchConversation(root.draftConvId, composerBox.input.text);
            composerBox.loadDraft();
            pinBar.expanded = false;
            root.convSwitchAt = TextUtils.nowMs();
            scrollPolicy.beginConversation(switchSource.stickToBottom);
            if (switchSource.stickToBottom) stickyFollowTimer.restart();
            root.floatingDateTs = -1;
            floatingDatePill.shown = false;
            root.updateFloatingDate(messageList.distanceToEnd);
            const scrollRow = switchSource.scrollRow;
            if (scrollRow >= 0) {
                convScrollTimer.row = scrollRow;
                convScrollTimer.restart();
            }
        }
        function onClipboardAttachmentsReady(items: var): void {
            draftAttachments.addRows(items);
        }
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
                onDocsToggleRequested: {
                    if (!root.docsView && root.showInChatSearch) root.closeSearch();
                    root.docsView = !root.docsView;
                }
                compactWindow: root.compactWindow
                headerOverflow: root.headerOverflow
                headerSearchOverflow: root.headerSearchOverflow
                searchOpen: root.showInChatSearch
                onHeaderTargetRequested: root.openHeaderTarget()
                onSearchToggled: root.showInChatSearch && !root.docsMode ? root.closeSearch() : root.openSearch()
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

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.settings.antiPeeking
            visible: active
            sourceComponent: ChatNoticeBar {
                id: antiPeekingBar
                readonly property string shortcutKey: ZaloClient.primaryShortcutKey("privacy.antiPeeking") || "Ctrl+Shift+H"
                objectName: "antiPeekingBar"
                implicitHeight: Theme.dp(32)
                color: Theme.zaloBlueLight
                iconName: "eye_off"
                iconColor: Theme.zaloBlueTonalText
                text: I18n.t("Đang bật chống nhìn lén · rê chuột vào tin nhắn để xem (%1 để tắt)",
                             "Anti-peeking is on · hover a message to read it (%1 to turn off)").arg(antiPeekingBar.shortcutKey)
                textColor: Theme.zaloBlueTonalText
                actionText: I18n.t("Tắt", "Turn off")
                onTriggered: ZaloClient.settings.antiPeeking = false
            }
        }

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.currentConversationIsGroup && ZaloClient.currentGroupPendingCount > 0
            visible: active
            sourceComponent: ChatNoticeBar {
                objectName: "pendingJoinBanner"
                implicitHeight: Theme.dp(36)
                bottomInset: 1
                iconName: "user_add"
                iconColor: Theme.zaloBlue
                text: I18n.t("%1 người đang chờ phê duyệt", "%1 people waiting for approval").arg(ZaloClient.currentGroupPendingCount)
                actionText: I18n.t("Xem", "View")
                actionName: "pendingJoinReviewLink"
                onTriggered: ZaloClient.groupAdmin.openManage(ZaloClient.currentConversationId, "pending")
            }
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

            Loader {
                id: emptyStateLoader
                readonly property bool wanted: messageList.count === 0 && !ZaloClient.isLoadingHistory && !ZaloClient.isSyncing
                active: false
                anchors.centerIn: chatBodyArea
                width: Math.min(chatBodyArea.width - 40, 360)
                onWantedChanged: if (!emptyStateLoader.wanted) emptyStateLoader.active = false
                sourceComponent: ChatEmptyState {
                    nameMaxWidth: root.width - Theme.dp(48)
                    onHelloRequested: ZaloClient.sendMessage("👋 Xin chào!")
                }
                Timer {
                    interval: 120
                    running: emptyStateLoader.wanted
                    onTriggered: emptyStateLoader.active = true
                }
            }

            ChatDropArea {
                onFilesDropped: function(urls: var): void {
                    draftAttachments.addFiles(urls);
                }
                onTextDropped: function(content: string): void {
                    composerBox.insertText(content);
                }
                onDropFinished: {
                    composerBox.focusInput();
                }
            }

            ChatBackgroundLayers {
            }

            ChatJumpButtons {
                messageCount: messageList.count
                listHeight: messageList.height
                distanceToEnd: messageList.distanceToEnd
                newBelow: scrollPolicy.newBelow
                onJumpToBottomRequested: root.jumpToBottom()
                onMentionJumpRequested: function(msgId: string): void {
                    root.jumpToMessage(msgId, "", ChatRevealFlow.Stay);
                }
                onReactionJumpRequested: root.goToNextUnreadReaction()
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

            Loader {
                id: pinOverlayLoader
                parent: messageList.parent
                z: 12
                anchors.fill: messageList
                active: pinBar.visible && pinBar.expanded
                focus: pinOverlayLoader.active
                sourceComponent: ChatPinOverlay {
                    onCollapseRequested: pinBar.expanded = false
                    onPinActivated: function(pinId: string): void { root.openPinDetail(pinId); }
                    onPinMenuRequested: function(topic: var, index: int, anchor: Item): void { root.openPinMenu(topic, index, anchor); }
                }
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
                highlightFollowsCurrentItem: false
                cacheBuffer: Math.round(Math.max(Theme.dp(600), height * 0.75))
                readonly property real viewportY: Math.floor(contentY / 120) * 120
                spacing: 0
                topMargin: pinBar.visible ? Theme.dp(16) + Theme.dp(56) : Theme.dp(16)
                bottomMargin: 5

                function scrollMessagesBy(deltaY: real): void {
                    if (messageList.count <= 0) return;
                    const nextY = scrollPolicy.scrolledY(deltaY);
                    messageList.contentY = nextY;
                    scrollPolicy.noteUserScroll(nextY);
                    if (deltaY < 0 && nextY <= messageList.originY + Theme.dp(80)) ZaloClient.loadOlderMessages();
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
                    } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && composerBox.visible) {
                        composerBox.focusInput();
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Left && event.modifiers === Qt.NoModifier && !UiWindow.isChatFocused) {
                        root.focusSidebarRequested();
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Escape && !UiWindow.isChatFocused) {
                        if (!root.handleEscape()) root.focusSidebarRequested();
                        event.accepted = true;
                    } else if (composerBox.visible && event.text !== "" && event.text >= " "
                               && (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0) {
                        composerBox.focusInput();
                        composerBox.insertText(event.text);
                        event.accepted = true;
                    }
                }

                T.ScrollBar.vertical: ZScrollBar {
                    objectName: "messageScrollBar"
                    policy: T.ScrollBar.AsNeeded
                }

                add: Transition {
                    NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 150; easing.type: Easing.OutQuad }
                }

                function scrollToEnd(): void {
                    scrollPolicy.beginAutoScroll();
                    messageList.positionViewAtEnd();
                    messageList.contentY = scrollPolicy.endTargetY(messageList.contentY);
                    scrollPolicy.endAutoScroll();
                }

                readonly property bool stickToBottom: scrollPolicy.stickToBottom
                readonly property real distanceToEnd: Math.max(0, originY + contentHeight + bottomMargin - height - contentY)
                function refreshFloatingDate(): void {
                    if (!scrollPolicy.scrollIdle() || messageList.count === 0) return;
                    root.updateFloatingDate(messageList.distanceToEnd);
                }
                onViewportYChanged: messageList.refreshFloatingDate()
                onMovementEnded: messageList.refreshFloatingDate()
                Connections {
                    target: ZaloClient.messageModel
                    function onIncomingAppended(count: int): void {
                        scrollPolicy.noteIncoming(count);
                    }
                    function onOutgoingAppended(): void {
                        root.jumpToBottom();
                        stickyFollowTimer.restart();
                    }
                    function onUnreadMarkerChanged(row: int): void {
                        const scrollRow = scrollPolicy.markerScrollRow(row);
                        if (scrollRow < 0) return;
                        markerScrollTimer.row = scrollRow;
                        markerScrollTimer.restart();
                    }
                    function onModelAboutToBeReset(): void {
                        root.saveScrollAnchor(root.draftConvId);
                        scrollPolicy.beginReset();
                    }
                    function onModelReset(): void {
                        resettingClearTimer.restart();
                        const added = scrollPolicy.rowAfterReset();
                        if (added < 0) return;
                        resetScrollTimer.row = added;
                        resetScrollTimer.restart();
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
                    onFocusComposerRequested: composerBox.focusInput()
                    onOpenMessageMenuRequested: function(item: Item, msg: var, mx: real, my: real): void { root.openMessageMenu(item, msg, mx, my); }
                    onOpenMapPickerRequested: function(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void { root.openMapPicker(anchor, lat, lng, label, fallbackHref); }
                    onOpenReactionDetailsRequested: function(msgId: string, anchor: Item): void { root.openReactionDetails(msgId, anchor); }
                    onOpenSeenDetailsRequested: function(uids: var): void { root.openSeenDetails(uids); }
                    onOpenViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
                    onJumpToMessageRequested: function(msgId: string, cliMsgId: string): void { root.jumpToMessage(msgId, cliMsgId, ChatRevealFlow.Stay); }
                }
            }

            MouseArea {
                id: messagePickArea
                objectName: "messagePickArea"
                property string pressedId: ""
                visible: messageList.visible
                anchors.fill: messageList
                anchors.rightMargin: Theme.dp(14)
                acceptedButtons: Qt.LeftButton
                onPressed: function(mouse: MouseEvent): void {
                    const ranged = (mouse.modifiers & Qt.ShiftModifier) !== 0;
                    const row = ranged || (mouse.modifiers & Qt.ControlModifier) !== 0
                                ? messageList.itemAt(mouse.x, mouse.y + messageList.contentY) as ChatMessageRow : null;
                    mouse.accepted = row !== null && !(ranged && row.selectingText) && selection.canPick(row.msgId);
                    messagePickArea.pressedId = mouse.accepted ? row.msgId : "";
                }
                onClicked: function(mouse: MouseEvent): void {
                    messageList.forceActiveFocus();
                    if ((mouse.modifiers & Qt.ShiftModifier) !== 0) selection.selectRangeTo(messagePickArea.pressedId);
                    else selection.toggle(messagePickArea.pressedId);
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

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.scheduledMessages.length > 0
            visible: active
            sourceComponent: ChatScheduledStrip {}
        }

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.replyTarget.id !== undefined
            visible: active
            sourceComponent: ChatReplyBar {
                onJumpRequested: {
                    if (ZaloClient.replyTarget.id)
                        root.jumpToMessage(ZaloClient.replyTarget.id, "", ChatRevealFlow.Stay);
                }
                onCancelRequested: ZaloClient.clearReplyTarget()
            }
        }

        Loader {
            Layout.fillWidth: true
            active: draftAttachments.count > 0 && ZaloClient.composerLockReason === ""
            visible: active
            sourceComponent: ChatDraftAttachmentsBar {
                rows: draftAttachments.rows
                count: draftAttachments.count
                onRemoveRequested: function(index: int): void { draftAttachments.removeAt(index); }
                onViewRequested: function(url: string): void { ImageViewerState.showDraft(url); }
                onClearRequested: draftAttachments.clear()
            }
        }

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.currentConversationBlocked && ZaloClient.composerLockReason === ""
            visible: active
            sourceComponent: ChatNoticeBar {
                objectName: "blockedBanner"
                color: ThemeManager.hoverColor
                iconName: "block"
                text: I18n.t("Bạn đã chặn người này. Người này sẽ không thể trả lời tin nhắn của bạn",
                             "You blocked this person. They can't reply to your messages")
                actionText: I18n.t("Bỏ chặn", "Unblock")
                actionVariant: "secondary"
                onTriggered: ZaloClient.blockList.unblock(ZaloClient.currentConversationId)
            }
        }

        Loader {
            Layout.fillWidth: true
            active: ZaloClient.composerLockReason !== ""
            visible: active
            sourceComponent: ChatNoticeBar {
                objectName: "composerLockBar"
                implicitHeight: 64
                iconName: "lock"
                text: ZaloClient.composerLockReason
                textColor: ThemeManager.secondaryTextColor
                actionText: ZaloClient.composerLockDeletable ? I18n.t("Xóa trò chuyện", "Delete conversation") : ""
                actionVariant: "danger"
                onTriggered: ZaloClient.removal.deleteConversationWithUndo(ZaloClient.currentConversationId)
            }
        }

        Loader {
            active: selection.selectionMode
            visible: active
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)
            sourceComponent: ChatSelectionBar {
                selectedCount: selection.count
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
        }

        ChatStickerSuggestStrip {
            Layout.fillWidth: true
            suggestions: ZaloClient.stickerSuggestions
            active: ZaloClient.composerLockReason === "" && !selection.selectionMode
            onStickerPicked: function(sticker: var): void {
                ZaloClient.stickers.send(sticker);
                composerBox.focusInput();
            }
        }

        Loader {
            active: ZaloClient.phoneCardUid !== "" && ZaloClient.composerLockReason === "" && !selection.selectionMode
            visible: active
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(48)
            sourceComponent: ChatPhoneCardSuggest {
                onSendRequested: root.sendPhoneCard()
            }
        }

        ChatComposerBox {
            id: composerBox
            visible: ZaloClient.composerLockReason === "" && !selection.selectionMode
            Layout.fillWidth: true
            drafts: draftAttachments
            areaHeight: root.height
            moreMenuOpen: root.composerMoreMenuItem !== null && root.composerMoreMenuItem.opened
            toolsRow: Component {
                ChatComposerToolbar {
                    overflow: root.composerOverflow
                    formattingActive: composerBox.formattingActive
                    moreMenuOpen: composerBox.moreMenuOpen
                    onImageRequested: imageFileDialog.open()
                    onFileRequested: documentFileDialog.open()
                    onReminderRequested: root.openReminder()
                    onNoteRequested: root.openCreateNote()
                    onQuickMessageRequested: root.openQuickMessage()
                    onDoodleRequested: root.openDrawing()
                    onFormattingToggled: composerBox.formattingActive = !composerBox.formattingActive
                    onMoreRequested: function(anchor: Item): void { root.openComposerMore(anchor); }
                }
            }
            onFormattingActiveChanged: {
                if (messageList.stickToBottom || messageList.distanceToEnd < 48) followEndTimer.restart();
            }
            onMoreRequested: function(anchor: Item): void { root.openComposerMore(anchor); }
            onAttachHoveredChanged: {
                if (!composerBox.attachHovered && root.composerMoreMenuItem) root.composerMoreMenuItem.scheduleClose();
            }
            onEmojiRequested: root.openEmojiPicker(0)
            onEmojiHoveredChanged: {
                if (composerBox.emojiHovered && !root.emojiPickerOpen) root.openEmojiPicker(0);
                else if (!composerBox.emojiHovered && root.emojiPickerOpen) emojiLeaveTimer.restart();
            }
            onFormatMenuRequested: function(kind: string, anchor: Item): void {
                if (kind === "size") root.openFormatPopup(root.fontSizeMenu(), anchor);
                else root.openFormatPopup(root.textColorMenu(), anchor);
            }
            onListPageRequested: function(direction: int): void {
                messageList.scrollMessagesBy(direction * Math.max(Theme.dp(120), messageList.height * 0.85));
            }
            onListFocusRequested: function(event: KeyEvent): void {
                event.accepted = messageList.visible;
                if (!messageList.visible) return;
                messageList.forceActiveFocus();
                messageList.scrollMessagesBy(-Theme.dp(64));
            }
            onEscapePressed: function(event: KeyEvent): void {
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
        else if (tab === 2 && ZaloClient.gifs.results.length === 0) ZaloClient.gifs.search("");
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
        onTriggered: if (!composerBox.emojiHovered && !emojiPickerHover.hovered && !root.emojiSearchFocused()) root.closeEmojiPicker()
    }
    Connections {
        target: ZaloClient
        function onUserInputReceived(): void {
            if (root.emojiPickerOpen && !root.emojiSearchFocused()
                    && !(emojiPickerLoader.item && emojiPickerHover.hovered)) root.closeEmojiPicker();
        }
    }
    ZPopup {
        id: emojiPopup
        parent: root
        x: root.chatColumnWidth - width - Theme.menuGap
        y: Math.max(16, root.itemTopInRoot(composerBox) - height - Theme.menuGap)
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
            composerBox.insertEmoji(emoji);
        }
        function onStickerSelected(sticker: var): void {
            ZaloClient.stickers.send(sticker);
            root.emojiPickerOpen = false;
            composerBox.focusInput();
        }
        function onGifSelected(url: string): void {
            ZaloClient.sendGifFromUrl(url);
            root.emojiPickerOpen = false;
            composerBox.focusInput();
        }
    }

    property string pinDetailTopicId: ""
    property PinDetailPopup pinDetailItem: null
    property var pinMenuTopicValue: ({})
    property int pinMenuTopicIndex: 0
    property ZPopupMenu pinMenuItem: null
    function pinDetailWindow(): PinDetailPopup {
        if (!root.pinDetailItem) root.pinDetailItem = pinDetailComponent.createObject(root) as PinDetailPopup;
        return root.pinDetailItem;
    }
    function pinMenuPopup(): ZPopupMenu {
        if (!root.pinMenuItem) root.pinMenuItem = pinItemMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.pinMenuItem;
    }

    function openPinDetail(topicId: string): void {
        if (topicId === "") return;
        root.pinDetailTopicId = "";
        root.pinDetailTopicId = topicId;
        root.pinDetailWindow().open();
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
            toolsOnTop: composerBox.toolsOnTop
            composerTop: root.itemTopInRoot(composerBox)
            composerBox: composerBox
            attachHovered: composerBox.attachHovered
            isFormattingActive: composerBox.formattingActive
            onRepositionRequested: root.repositionComposerMore()
            onImageRequested: imageFileDialog.open()
            onFileRequested: documentFileDialog.open()
            onDrawingRequested: root.openDrawing()
            onReminderRequested: root.openReminder()
            onNoteRequested: root.openCreateNote()
            onQuickMessageRequested: root.openQuickMessage()
            onFormattingToggleRequested: composerBox.formattingActive = !composerBox.formattingActive
        }
    }

    Connections {
        target: root
        ignoreUnknownSignals: true
        function onChatColumnWidthChanged(): void { root.repositionComposerMore(); }
        function onWidthChanged(): void { root.repositionComposerMore(); }
        function onHeightChanged(): void { root.repositionComposerMore(); }
    }

    function openPinMenu(topic: var, index: int, anchorItem: Item): void {
        root.pinMenuTopicValue = topic;
        root.pinMenuTopicIndex = index;
        const menu = root.pinMenuPopup();
        const p = root.mapFromItem(anchorItem, anchorItem.width, anchorItem.height);
        root.placePopup(menu, p.x - menu.width, p.y + 4);
        menu.open();
    }

    Component {
        id: pinDetailComponent
        PinDetailPopup {
            topicId: root.pinDetailTopicId
            hostWidth: root.width
            hostHeight: root.height
            onJumpRequested: function(msgId: string, cliMsgId: string): void {
                root.jumpToMessage(msgId, cliMsgId, ChatRevealFlow.ClosePin);
            }
            onCopyRequested: function(text: string): void {
                root.copyPinText(text);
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
            readonly property var topic: root.pinMenuTopicValue
            readonly property int topicIndex: root.pinMenuTopicIndex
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
                        root.jumpToMessage(pinItemMenu.topicMsgId, pinItemMenu.topicCliMsgId, ChatRevealFlow.CollapsePin);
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
            input: composerBox.input
            messageId: root.menuMessageId
            messageText: root.menuMessageText
            messageIsMine: root.menuMessageIsMine
            messageType: root.menuMessageType
            messageUrl: root.menuMessageUrl
            onViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
            onSelectionRequested: function(msgId: string): void { selection.enter(msgId); }
            onQuickMessageRequested: function(text: string): void { root.openQuickMessageWithText(text); }
            onTranslateRequested: function(msgId: string, text: string): void { root.requestTranslation(msgId, text); }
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
            onStyleChosen: function(st: string): void { composerBox.applyStyle(st); }
        }
    }

    Component {
        id: textColorPopupComponent
        ComposerTextColorPopup {
            onStyleChosen: function(st: string): void { composerBox.applyStyle(st); }
        }
    }

    Component {
        id: quickMsgPopupComponent
        ChatQuickMessagePopup {
            host: root
            input: composerBox.input
        }
    }

    Component {
        id: reminderPopupComponent
        ChatReminderPopup {
            host: root
            input: composerBox.input
        }
    }

    ZFilePicker {
        id: saveImageDialog
        title: I18n.t("Lưu ảnh", "Save picture")
        fileMode: ZFilePicker.SaveFile
        currentFile: ZaloClient.mediaSaver.photoSaveUrl(root.menuMessageUrl || "")
        onAccepted: ZaloClient.mediaSaver.savePhoto(root.menuMessageUrl, root.fileUrlText(selectedFile))
    }

    Component {
        id: deleteEveryoneDialogComponent
        ZConfirmDialog {
            objectName: "deleteEveryoneDialog"
            danger: true
            title: I18n.t("Xóa tin nhắn với mọi người?", "Delete for everyone?")
            message: I18n.t("Tin nhắn sẽ bị xóa khỏi nhóm với tất cả thành viên.", "The message is removed from the group for every member.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: ZaloClient.removal.deleteMessageForEveryone(root.deleteEveryoneMsgId)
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
                ZaloClient.translator.translate(root.translateMsgId, root.translateText);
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
            title: I18n.t("Xóa %1 tin nhắn ở phía bạn?", "Delete %1 messages for you?").arg(selection.count)
            message: I18n.t("Người khác vẫn thấy các tin nhắn này.", "Other people still see these messages.")
            okText: I18n.t("Xóa", "Delete")
            onAccepted: {
                ZaloClient.removal.deleteMessagesForMe(selection.selectedIds);
                selection.exit();
            }
        }
    }

    ZFilePicker {
        id: saveFileDialog
        title: I18n.t("Lưu tệp", "Save file")
        fileMode: ZFilePicker.SaveFile
        currentFile: root.menuMessageType === "file" && root.menuMessageText !== ""
                     ? ZaloClient.files.fileUrl(root.menuMessageText)
                     : ZaloClient.mediaSaver.mediaSaveUrl(root.menuMessageUrl || "")
        onAccepted: ZaloClient.mediaSaver.saveMedia(root.menuMessageUrl, root.fileUrlText(selectedFile))
    }

    ZFilePicker {
        id: imageFileDialog
        title: I18n.t("Chọn hình ảnh để gửi", "Select photo to send")
        fileMode: ZFilePicker.OpenFiles
        nameFilters: [I18n.t("Hình ảnh (*.png *.jpg *.jpeg *.gif *.webp)", "Images (*.png *.jpg *.jpeg *.gif *.webp)"), I18n.t("Tất cả các tệp (*.*)", "All files (*.*)")]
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
