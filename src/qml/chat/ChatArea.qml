pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    property alias docsView: area.docsWanted
    property alias showInChatSearch: area.searchOpen
    property alias searchHits: area.hits
    property alias searchCursor: area.cursor
    readonly property string searchFocusId: area.hitId
    readonly property string flashMsgId: driver.flashMsgId
    readonly property string foundMsgId: driver.foundMsgId
    property alias emojiPickerOpen: picker.open
    readonly property int emojiPickerTab: picker.tab
    property alias emojiPopupHovered: picker.popupHovered
    property EmojiPickerPopup activeEmojiPicker: null
    objectName: "chatArea"
    color: ThemeManager.chatBackgroundColor
    signal focusSidebarRequested()
    function focusComposer(): void {
        composerBox.focusInput();
    }

    property alias isFormattingActive: composerBox.formattingActive
    MessageListDriver {
        id: driver
        list: messageList
        moving: messageList.ZScroll.scrolling
        draftConvId: composerBox.draftConvId
        lineStep: Theme.dp64
        revealTop: (pinBar.visible ? pinBar.height : 0) + (area.searchOpen ? 54 : 0) + 12
        dateTop: floatingDatePill.anchors.topMargin
        dateHeight: floatingDatePill.height
        onRevealed: function(after: int): void {
            if (after === ChatRevealFlow.ClosePin) popups.closePinDetail();
            pinBar.expanded = false;
        }
    }
    ChatAreaState {
        id: area
        selection: selection
        resultsOpen: root.chatSearchBar !== null && root.chatSearchBar.resultsOpen
        infoCovers: root.infoOverlay
        onSearchOpening: driver.clearFound()
        onSearchFocusRequested: root.focusSearchBar()
        onSearchClosing: if (root.chatSearchBar !== null) root.chatSearchBar.reset()
        onResultsCloseRequested: root.chatSearchBar.closeResults()
    }
    EmojiPickerState {
        id: picker
        split: composerBox.pickerSplit
        buttonTab: composerBox.hoveredPickerTab
        searching: root.activeEmojiPicker !== null && root.activeEmojiPicker.searchFocused
        onTabShown: function(tab: int): void { if (root.activeEmojiPicker !== null) root.activeEmojiPicker.tab = tab; }
    }
    readonly property int infoPanelWidth: root.compactWindow ? width : Math.min(Theme.dp(336), width)
    readonly property bool infoOverlay: ZaloClient.ui.showConversationInfo && (root.compactWindow || width < Theme.dp(660))
    readonly property real chatColumnWidth: width - (ZaloClient.ui.showConversationInfo && !root.infoOverlay ? root.infoPanelWidth : 0)
    readonly property bool headerSearchOverflow: root.chatColumnWidth < Theme.dp(420)
    readonly property bool headerOverflow: root.compactWindow || root.headerSearchOverflow
    readonly property bool composerOverflow: root.chatColumnWidth < Theme.dp(ZaloClient.currentConversationIsGroup ? 470 : 400)
    readonly property ChatSearchBar chatSearchBar: searchBarLoader.item as ChatSearchBar

    property string savingUrl: ""

    function showSearchHit(): void { driver.showHit(area.hitId); }
    function openSearch(): void { area.openSearch(); }
    function closeSearch(): void { area.closeSearch(); }
    function focusSearchBar(): void {
        if (root.chatSearchBar !== null && area.takeSearchFocus()) root.chatSearchBar.focusInput();
    }
    function goBack(): bool {
        return UiWindow.isChatFocused && !UiWindow.anyModalOpen && !ImageViewerState.open && area.goBack();
    }

    Keys.onEscapePressed: function(event: KeyEvent): void { event.accepted = root.goBack(); }

    Connections {
        target: messageList
        enabled: popups.reactionDetailsOpened
        function onContentYChanged(): void { popups.closeReactionDetails(); }
    }

    function openReactionDetails(msgId: string, anchor: Item): void {
        popups.openReactionDetails(msgId, anchor);
    }
    function openComposerMore(anchor: Item): void {
        popups.openComposerMore(anchor);
    }
    function openQuickMessage(): void {
        popups.openQuickMessage();
    }
    function openDrawing(): void {
        const blank = ZaloClient.mediaSaver.blankDrawing();
        if (blank === "") {
            ZaloClient.showNotice(I18n.t("Không tạo được khung vẽ.", "Couldn't create a drawing canvas."));
            return;
        }
        ImageViewerState.openDrawing(blank);
    }
    function openTool(toolId: string): void {
        switch (toolId) {
        case "Image": imageFileDialog.open(); break;
        case "File": documentFileDialog.open(); break;
        case "Folder": folderDialog.open(); break;
        case "Doodle": root.openDrawing(); break;
        case "Format": composerBox.formattingActive = !composerBox.formattingActive; break;
        default: popups.openTool(toolId);
        }
    }
    function openReminder(): void {
        popups.openReminder();
    }
    function openMessageMenu(item: Item, msg: var, mx: real, my: real): void {
        popups.openMessageMenu(item, msg, mx, my);
    }
    function openPinDetail(topicId: string): void {
        popups.openPinDetail(topicId);
    }

    property alias draftConvId: composerBox.draftConvId
    property string touchActionMsgId: ""
    MessageSelection {
        id: selection
    }
    function jumpToMessage(msgId: string, cliMsgId: string, after: int): void { driver.jumpToMessage(msgId, cliMsgId, after); }
    function goToNextUnreadReaction(): void { driver.showNextReaction(); }
    function revealAndFlash(row: int, msgId: string): void { driver.showRow(row, msgId); }
    function jumpToBottom(): void { driver.jumpToBottom(); }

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
        draftAttachments.park(root.draftConvId);
    }

    ChatDraftAttachments {
        id: draftAttachments
    }

    function sendPhoneCard(): void {
        if (ZaloClient.suggestions.sendPhoneCard()) composerBox.input.clear();
        composerBox.focusInput();
    }

    Connections {
        target: ImageViewerState
        function onDrawingReady(filePath: string): void {
            draftAttachments.putFile(filePath, ImageViewerState.draftUrl);
        }
    }

    function openViewer(msgId: string): void {
        const start = Math.max(0, ZaloClient.messageModel.mediaIndexOf(msgId));
        ImageViewerState.show(ZaloClient.messageModel.mediaItems(), start);
    }

    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("chat.find")
        enabled: root.visible
        onActivated: root.openSearch()
    }
    function stepReply(direction: int): void {
        driver.showReply(direction);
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
    readonly property bool callShortcutsLive: root.visible && ZaloClient.currentConversationCanCall && ZaloClient.calls.phase === ""
                                              && !UiWindow.anyModalOpen && !ImageViewerState.open && !ZaloClient.appLock.locked
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.startVoice")
        enabled: root.callShortcutsLive && !ZaloClient.currentConversationIsGroup
        onActivated: ZaloClient.startVoiceCall()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.startVideo")
        enabled: root.callShortcutsLive
        onActivated: {
            if (ZaloClient.currentConversationIsGroup) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
            else ZaloClient.startVideoCall();
        }
    }
    Shortcut {
        sequence: "Esc"
        enabled: root.visible && !UiWindow.anyModalOpen && !ImageViewerState.open
                 && !(ZaloClient.calls.capture.screenPickerOpen)
                 && (selection.selectionMode || area.searchOpen || ZaloClient.replyTarget.id !== undefined)
        onActivated: area.escape()
    }
    Connections {
        target: ZaloClient
        function onSwipeBackRequested(): void { root.goBack(); }
        function onCurrentConversationChanged(): void {
            if (ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === root.draftConvId) return;
            area.closeSearch();
            driver.leaveConversation(composerBox.input.text, selection, composerBox.suggestions, draftAttachments.rows);
            composerBox.loadDraft();
            pinBar.expanded = false;
            driver.showConversation();
        }
        function onClipboardAttachmentsReady(items: var): void {
            draftAttachments.addRows(items);
        }
    }

    component BarSlot: Loader {
        id: slot
        Layout.fillWidth: true
        visible: slot.active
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
                Layout.preferredHeight: Theme.dp56
                docsOpen: area.docsShown
                onDocsToggleRequested: area.toggleDocs()
                compactWindow: root.compactWindow
                headerOverflow: root.headerOverflow
                headerSearchOverflow: root.headerSearchOverflow
                searchOpen: area.searchOpen
                onHeaderTargetRequested: area.openHeaderTarget()
                onSearchToggled: area.toggleSearch()
                onMoreRequested: function(anchor: Item): void { popups.openHeaderMore(anchor); }
            }

            Loader {
                id: searchBarLoader
                Layout.fillWidth: true
                Layout.preferredHeight: searchBarLoader.active ? Theme.dp(42) : 0
                active: area.searchOpen
                visible: searchBarLoader.active
                onLoaded: root.focusSearchBar()
                sourceComponent: ChatSearchBar {
                    id: loadedSearchBar
                    availableHeight: root.height
                    onHitsChanged: area.hits = loadedSearchBar.hits
                    onCursorChanged: area.cursor = loadedSearchBar.cursor
                    onHitRequested: root.showSearchHit()
                    onCloseRequested: root.closeSearch()
                }
            }

        BarSlot {
            active: ZaloClient.settings.antiPeeking
            sourceComponent: ChatNoticeBar {
                id: antiPeekingBar
                readonly property string shortcutKey: ZaloClient.primaryShortcutKey("privacy.antiPeeking") || "Ctrl+Shift+H"
                objectName: "antiPeekingBar"
                implicitHeight: Theme.dp32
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

        BarSlot {
            active: ZaloClient.currentConversationIsGroup && ZaloClient.currentGroupPendingCount > 0
            sourceComponent: ChatNoticeBar {
                objectName: "pendingJoinBanner"
                implicitHeight: Theme.dp36
                bottomInset: 1
                iconName: "user_add"
                iconColor: Theme.linkColor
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
                spacing: Theme.dp10
                ZBusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    width: Theme.dp26
                    height: Theme.dp26
                    running: chatLoadingCenter.visible
                }
                ZHint {
                    Layout.alignment: Qt.AlignHCenter
                    text: I18n.t("Đang tải tin nhắn…", "Loading messages…")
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
                    nameMaxWidth: root.width - Theme.dp48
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

            Loader {
                anchors.fill: parent
                active: ZaloClient.settings.chatBackgroundMode !== "none" && ZaloClient.currentConversationBackground !== ""
                visible: active
                sourceComponent: Component {
                    ChatBackgroundLayers {}
                }
            }

            ChatJumpButtons {
                messageCount: messageList.count
                listHeight: messageList.height
                distanceToEnd: driver.distance
                newBelow: driver.newBelow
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
                onMenuRequested: function(topic: var, anchor: Item): void { popups.openPinMenu(topic, 0, anchor); }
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
                    onPinMenuRequested: function(topic: var, index: int, anchor: Item): void { popups.openPinMenu(topic, index, anchor); }
                }
            }

            Rectangle {
                id: floatingDatePill
                objectName: "floatingDatePill"
                readonly property string label: driver.dateLabel
                readonly property bool shown: driver.dateShown
                z: 5
                anchors.top: messageList.top
                anchors.topMargin: pinBar.visible ? Theme.dp56 + Theme.dp8 : Theme.dp8
                anchors.horizontalCenter: messageList.horizontalCenter
                width: floatingDateText.implicitWidth + 20
                height: Theme.dp22
                radius: Theme.dp10
                color: Theme.timestampPill
                opacity: shown ? 1 : 0
                visible: opacity > 0 && label !== ""
                Behavior on opacity { NumberAnimation { duration: 180 * Theme.motion } }

                ZText {
                    id: floatingDateText
                    anchors.centerIn: parent
                    text: floatingDatePill.label
                    color: "#FFFFFF"
                    font.pixelSize: Theme.fontCaption
                }
            }

            MessageRowScope {
                id: rowScope
                group: ZaloClient.currentConversationIsGroup
                loggedIn: ZaloClient.isLoggedIn
                ownRight: ZaloClient.settings.ownMessageSide === "right"
                antiPeeking: ZaloClient.settings.antiPeeking
                windowActive: messageList.Window.active
                selectionMode: selection.selectionMode
                unreadReactions: ZaloClient.reactionBoard.unreadCount
                peerName: ZaloClient.currentConversationName
                peerAvatar: ZaloClient.currentConversationAvatar
                ownName: ZaloClient.currentUserName
                ownAvatar: ZaloClient.currentUserAvatar
                searchFocusId: area.hitId !== "" ? area.hitId : driver.foundMsgId
                flashMsgId: driver.flashMsgId
                viewportY: driver.viewportY
                viewportHeight: messageList.height
                scrolling: messageList.ZScroll.scrolling
                touchActionMsgId: root.touchActionMsgId
            }

            ListView {
                id: messageList
                visible: !area.docsShown
                objectName: "messageList"
                activeFocusOnTab: true
                anchors.fill: parent
                clip: true
                TapHandler {
                    id: listTap
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: {
                        if (listTap.tapCount === 1) messageList.dropTextSelection();
                        else messageList.forceActiveFocus();
                    }
                }
                function dropTextSelection(): void {
                    messageList.forceActiveFocus();
                    messageList.contentItem.forceActiveFocus();
                }
                model: ZaloClient.messageModel
                reuseItems: false
                highlightFollowsCurrentItem: false
                cacheBuffer: Math.round(Math.max(Theme.dp(600), height * 0.75))
                spacing: 0
                topMargin: pinBar.visible ? Theme.dp16 + Theme.dp56 : Theme.dp16
                bottomMargin: 5

                function pressKey(event: KeyEvent): void {
                    const action = driver.pressKey(event.key, event.modifiers, event.text, composerBox.visible, UiWindow.isChatFocused);
                    event.accepted = action !== MessageListDriver.Ignored;
                    if (action === MessageListDriver.ToSidebar || (action === MessageListDriver.Escape && !area.escape()))
                        root.focusSidebarRequested();
                    if (action !== MessageListDriver.ToComposer && action !== MessageListDriver.TypeInComposer) return;
                    composerBox.focusInput();
                    if (action === MessageListDriver.TypeInComposer) composerBox.insertText(event.text);
                }
                Keys.onPressed: function(event: KeyEvent): void { messageList.pressKey(event); }

                ZScroll.smooth: true
                ZScroll.vertical: ZScrollBar {
                    objectName: "messageScrollBar"
                    policy: ZScroll.AsNeeded
                }

                add: Transition {
                    NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 150 * Theme.motion; easing.type: Easing.OutQuad }
                }

                function scrollMessagesBy(deltaY: real): void { driver.scrollBy(deltaY); }
                function scrollToEnd(): void { driver.scrollToEnd(); }
                readonly property bool stickToBottom: driver.stickToBottom
                readonly property real distanceToEnd: driver.distance
                ZScroll.onScrollEnded: driver.scrollEnded()

                header: Item {
                    width: messageList.width
                    height: ZaloClient.isLoadingHistory ? Theme.dp36 : 0
                    ZBusyIndicator {
                        anchors.centerIn: parent
                        width: Theme.dp24
                        height: Theme.dp24
                        visible: ZaloClient.isLoadingHistory
                        running: visible && root.visible && UiWindow.showing
                    }
                }

                delegate: ChatMessageRow {
                    width: messageList.width
                    scope: rowScope
                    selected: selection.selectionMode && selection.contains(msgId)
                    onSelectionToggled: function(id: string): void { selection.toggle(id); }
                    onTouchActionRequested: function(touchMsgId: string): void { root.touchActionMsgId = touchMsgId; }
                    onFocusComposerRequested: composerBox.focusInput()
                    onTextClicked: messageList.dropTextSelection()
                    onOpenMessageMenuRequested: function(item: Item, msg: var, mx: real, my: real): void { root.openMessageMenu(item, msg, mx, my); }
                    onOpenMapPickerRequested: function(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void { popups.openMapPicker(anchor, lat, lng, label, fallbackHref); }
                    onOpenReactionDetailsRequested: function(msgId: string, anchor: Item): void { root.openReactionDetails(msgId, anchor); }
                    onOpenSeenDetailsRequested: function(uids: var): void { popups.openSeenDetails(uids); }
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
                anchors.rightMargin: Theme.dp14
                acceptedButtons: Qt.LeftButton
                onPressed: function(mouse: MouseEvent): void {
                    messagePickArea.pressedId = driver.pickedAt(mouse.x, mouse.y, mouse.modifiers);
                    mouse.accepted = messagePickArea.pressedId !== "" && selection.canPick(messagePickArea.pressedId);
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
                typing: ZaloClient.currentConversationIsTyping
                animated: UiWindow.showing
                status: ZaloClient.currentConversationStatus
            }

        }

        BarSlot {
            active: ZaloClient.scheduledMessages.length > 0
            sourceComponent: ChatScheduledStrip {}
        }

        BarSlot {
            active: ZaloClient.replyTarget.id !== undefined
            sourceComponent: ChatReplyBar {
                senderName: ZaloClient.replyTarget.senderName || ""
                text: ZaloClient.replyTarget.text || ""
                onJumpRequested: {
                    if (ZaloClient.replyTarget.id)
                        root.jumpToMessage(ZaloClient.replyTarget.id, "", ChatRevealFlow.Stay);
                }
                onCancelRequested: ZaloClient.clearReplyTarget()
            }
        }

        BarSlot {
            active: draftAttachments.count > 0 && ZaloClient.composerLockReason === ""
            sourceComponent: ChatDraftAttachmentsBar {
                rows: draftAttachments.rows
                count: draftAttachments.count
                onRemoveRequested: function(index: int): void { draftAttachments.removeAt(index); }
                onViewRequested: function(url: string): void { ImageViewerState.showDraft(url); }
                onClearRequested: draftAttachments.clear()
            }
        }

        BarSlot {
            active: ZaloClient.currentConversationBlocked && ZaloClient.composerLockReason === ""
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

        BarSlot {
            active: ZaloClient.composerLockReason !== ""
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

        BarSlot {
            active: selection.selectionMode
            Layout.preferredHeight: Theme.dp44
            Layout.leftMargin: Theme.dp10
            Layout.rightMargin: Theme.dp10
            Layout.topMargin: Theme.dp6
            Layout.bottomMargin: Theme.dp8
            sourceComponent: ChatSelectionBar {
                selectedCount: selection.count
                limit: selection.limit
                offersRecall: selection.offersRecall
                canRecall: selection.canRecall
                onExitRequested: selection.exit()
                onCopyRequested: {
                    if (ZaloClient.copyMessages(selection.selectedIds) !== "") ZaloClient.showNotice(I18n.t("Đã sao chép", "Copied"));
                    selection.exit();
                }
                onForwardRequested: {
                    ZaloClient.openForwardModalMulti(selection.selectedIds);
                    selection.exit();
                }
                onSaveRequested: { if (ZaloClient.mediaSaver.saveMessages(selection.selectedIds)) selection.exit(); }
                onRecallRequested: Confirm.recallSelectedMessages(selection)
                onDeleteRequested: Confirm.deleteSelectedMessages(selection)
            }
        }

        BarSlot {
            active: ZaloClient.suggestions.stickers.length > 0 && ZaloClient.composerLockReason === "" && !selection.selectionMode
            sourceComponent: ChatStickerSuggestStrip {
                suggestions: ZaloClient.suggestions.stickers
                active: true
                onStickerPicked: function(sticker: var): void {
                    ZaloClient.stickers.send(sticker);
                    composerBox.focusInput();
                }
            }
        }

        BarSlot {
            active: ZaloClient.suggestions.phoneCardUid !== "" && ZaloClient.composerLockReason === "" && !selection.selectionMode
            Layout.preferredHeight: Theme.dp48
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
            moreMenuOpen: popups.composerMoreOpened
            toolsRow: Component {
                ChatComposerToolbar {
                    overflow: root.composerOverflow
                    formattingActive: composerBox.formattingActive
                    moreMenuOpen: composerBox.moreMenuOpen
                    onToolRequested: function(toolId: string): void { root.openTool(toolId); }
                    onMoreRequested: function(anchor: Item): void { root.openComposerMore(anchor); }
                }
            }
            onFormattingActiveChanged: driver.keepEnd()
            onMoreRequested: function(anchor: Item): void { root.openComposerMore(anchor); }
            onAttachHoveredChanged: {
                if (!composerBox.attachHovered) popups.closeComposerMoreSoon();
            }
            onPickerRequested: function(tab: int): void { root.openEmojiPicker(tab); }
            onFormatMenuRequested: function(kind: string, anchor: Item): void { popups.openFormatMenu(kind, anchor); }
            onListPageRequested: function(direction: int): void { driver.scrollPage(direction); }
            onListFocusRequested: function(event: KeyEvent): void {
                event.accepted = messageList.visible;
                if (!messageList.visible) return;
                messageList.forceActiveFocus();
                driver.scrollBy(-Theme.dp64);
            }
            onEscapePressed: function(event: KeyEvent): void {
                event.accepted = true;
                if (area.escape()) return;
                if (UiWindow.isChatFocused) event.accepted = false;
                else root.focusSidebarRequested();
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
        active: area.docsShown
        visible: active
        z: 4
        anchors.top: root.top
        anchors.topMargin: Theme.dp56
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

    function openEmojiPicker(tab: int): void { picker.show(tab); }
    Loader {
        active: picker.open
        sourceComponent: ZPopup {
            id: emojiPopup
            parent: root
            x: root.chatColumnWidth - width - Theme.menuGap
            y: Math.max(16, composerBox.y - height - Theme.menuGap)
            width: Math.min(Theme.dp(380), root.chatColumnWidth - 32)
            height: Math.min(root.height - 32, Theme.dp(420))
            padding: 0
            Component.onCompleted: emojiPopup.open()
            onClosed: {
                picker.popupHovered = false;
                root.activeEmojiPicker = null;
                picker.open = false;
            }
            background: Item {}
            contentItem: EmojiPickerPopup {
                id: emojiPicker
                tab: picker.tab
                focusSearch: emojiPopup.opened && !picker.byHover
                HoverHandler {
                    id: emojiPickerHover
                    onHoveredChanged: picker.popupHovered = emojiPickerHover.hovered
                }
                Component.onCompleted: root.activeEmojiPicker = emojiPicker
                Component.onDestruction: if (root.activeEmojiPicker === emojiPicker) root.activeEmojiPicker = null
                onEmojiSelected: function(emoji: string): void {
                    composerBox.insertEmoji(emoji);
                }
                onStickerSelected: function(sticker: var): void {
                    ZaloClient.stickers.send(sticker);
                    picker.open = false;
                    composerBox.focusInput();
                }
                onGifSelected: function(url: string): void {
                    ZaloClient.sendGifFromUrl(url);
                    picker.open = false;
                    composerBox.focusInput();
                }
            }
        }
    }

    ChatPopups {
        id: popups
        anchors.fill: root
        chatColumnWidth: root.chatColumnWidth
        headerSearchOverflow: root.headerSearchOverflow
        canAddMembers: chatHeaderBar.canAddMembers
        toolsOnTop: composerBox.toolsOnTop
        attachHovered: composerBox.attachHovered
        isFormattingActive: composerBox.formattingActive
        composerBox: composerBox
        input: composerBox.input
        onSearchRequested: root.openSearch()
        onAddToGroupsRequested: chatHeaderBar.openAddToGroups()
        onToolRequested: function(toolId: string): void { root.openTool(toolId); }
        onStyleChosen: function(st: string): void { composerBox.runAction(st); }
        onJumpRequested: function(msgId: string, cliMsgId: string, after: int): void { root.jumpToMessage(msgId, cliMsgId, after); }
        onViewerRequested: function(msgId: string): void { root.openViewer(msgId); }
        onSelectionRequested: function(msgId: string): void { selection.enter(msgId); }
        onSaveImageRequested: function(url: string): void {
            root.savingUrl = url;
            saveImageDialog.currentFile = ZaloClient.mediaSaver.photoSaveUrl(url);
            saveImageDialog.open();
        }
        onSaveFileRequested: function(url: string, name: string): void {
            ZaloClient.mediaSaver.prepareSave(url, name);
        }
    }

    Connections {
        target: ZaloClient.mediaSaver
        function onSaveReady(url: string, name: string): void {
            root.savingUrl = url;
            saveFileDialog.currentFile = name !== "" ? ZaloClient.mediaSaver.fileSaveUrl(name)
                                                     : ZaloClient.mediaSaver.mediaSaveUrl(url);
            saveFileDialog.open();
        }
    }

    ZFilePicker {
        id: saveImageDialog
        title: I18n.t("Lưu ảnh", "Save picture")
        fileMode: ZFilePicker.SaveFile
        onAccepted: ZaloClient.mediaSaver.savePhoto(root.savingUrl, TextUtils.urlText(selectedFile))
    }

    ZFilePicker {
        id: saveFileDialog
        title: I18n.t("Lưu tệp", "Save file")
        fileMode: ZFilePicker.SaveFile
        onAccepted: ZaloClient.mediaSaver.saveMedia(root.savingUrl, TextUtils.urlText(selectedFile))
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

    ZFilePicker {
        id: folderDialog
        title: I18n.t("Chọn thư mục để gửi", "Select folder to send")
        fileMode: ZFilePicker.SelectFolder
        onAccepted: draftAttachments.addFiles(selectedFiles)
    }

    Item {
        objectName: "compactBackArea"
        anchors.fill: parent
        z: 100

        TapHandler {
            acceptedButtons: Qt.BackButton
            gesturePolicy: TapHandler.DragThreshold
            onTapped: root.goBack()
        }
    }
}
