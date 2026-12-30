pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

MessageRowItem {

    enum RowKind { RowBubble = 0, RowSystem = 1, RowEcard = 2, RowPoll = 3 }
    enum CardKind { CardNone = 0, CardFile = 1, CardLink = 2, CardVoice = 3, CardCall = 4, CardContact = 5, CardLocation = 6, CardBank = 7 }
    enum LayoutFlag { FlagPhoto = 1, FlagSticker = 2, FlagBubbleless = 4, FlagJumbo = 8, FlagHasCard = 16, FlagUrgency = 32, FlagSharedHeader = 64, FlagAnimatedMedia = 128, FlagRecallDelete = 256, FlagRecallUndo = 512, FlagBankNote = 1024 }

    required property real listWidth
    required property string searchFocusId
    required property string flashMsgId

    signal focusComposerRequested()
    signal openMessageMenuRequested(Item item, var msg, real mx, real my)
    signal touchActionRequested(string msgId)
    signal openMapPickerRequested(Item anchor, real lat, real lng, string label, string fallbackHref)
    signal openReactionDetailsRequested(string msgId, Item anchor)
    signal openSeenDetailsRequested(var uids)
    signal openViewerRequested(string msgId)
    signal jumpToMessageRequested(string msgId, string cliMsgId)
    signal selectionToggled(string msgId)
    property bool selectionMode: false
    property bool selected: false
    property var pendingMenuInfo: null

    function fullTimestamp(ts: real, fallback: string): string {
        return TextUtils.fullTimestamp(ts, fallback);
    }

    id: msgRow
    objectName: "messageRow"
    property bool sendEntering: false
    Component.onCompleted: msgRow.sendEntering = msgRow.status === "sending"
    width: msgRow.listWidth
    visible: !msgRow.inMediaRun
    readonly property real rowGap: Theme.dp(14)
    height: msgRow.inMediaRun ? 0 : msgRow.contentHeight + (msgRow.lastInGroup ? Theme.dp(10) : Theme.dp(2)) + msgRow.rowGap
    property real viewportY: 0
    property real viewportHeight: 0
    readonly property bool hasAnimatedMedia: (msgRow.layoutFlags & ChatMessageRow.FlagAnimatedMedia) !== 0
    readonly property bool inViewport: {
        if (!msgRow.isSticker && !msgRow.runHead && !msgRow.hasAnimatedMedia
                && !(msgRow.isMine && ZaloClient.reactionBoard.unreadCount > 0)) return true;
        if (msgRow.viewportHeight > 0) {
            return msgRow.y + msgRow.height >= msgRow.viewportY - 120
                && msgRow.y <= msgRow.viewportY + msgRow.viewportHeight + 120;
        }
        const lv = msgRow.ListView.view;
        return !lv || (msgRow.y + msgRow.height >= lv.contentY && msgRow.y <= lv.contentY + lv.height);
    }
    readonly property bool unseenReactionShown: msgRow.isMine && ZaloClient.reactionBoard.unreadCount > 0
                                               && msgRow.hasUnreadReaction
                                               && msgRow.visible && msgRow.inViewport && msgRow.Window.active
    onUnseenReactionShownChanged: if (msgRow.unseenReactionShown) ZaloClient.reactionBoard.markSeenLater(msgRow.msgId)

    required property string messageType
    required property int rowKind
    required property int cardKind
    required property int layoutFlags
    required property string linkifiedText
    required property string linkifiedDesc
    required property bool hasUnreadReaction
    required isMine
    required text
    required property string quoteText
    required property string msgId
    required property string href
    required property string mediaUrl
    required property var mediaRun
    required property bool dateSeparator
    required firstInGroup
    required property bool inMediaRun
    required property bool runHead
    required isRecalled
    required lastInGroup
    required showStatus
    required property bool unreadMarker
    required property string quoteMsgId
    required quoteSender
    required reaction
    required richText
    required hasRichMarkup
    required jumboEmojiSize
    required property string senderAvatar
    required senderId
    required property string senderName
    required property string status
    required property string time
    required property real fileSize
    required property real ts
    required property list<string> seenUids
    required property var extra
    required property var pollData
    required property bool pollCard
    required property bool canReact
    required property bool canReply
    required property bool canForward
    required property bool hasMenu
    required property bool isLocal
    required property string displayText
    required quoteDisplayText
    required property bool mediaTooLarge
    required property list<string> seenAvatars

    property bool scrolling: false
    property bool selectingText: false
    property TextEdit selectedBody: null
    onSelectingTextChanged: if (!msgRow.selectingText) msgRow.bodyHidden = false
    property bool quickReactBarOpen: false
    onScrollingChanged: {
        if (msgRow.scrolling) msgRow.selectingText = false;
    }
    property string touchActionMsgId: ""
    readonly property bool actionsAllowed: msgRow.hasMenu && !msgRow.isSystem && (!msgRow.isLocal || msgRow.isCall)
    readonly property bool touchActionsShown: msgRow.actionsAllowed && msgRow.touchActionMsgId !== ""
                                              && msgRow.touchActionMsgId === msgRow.msgId
    readonly property real swipeReplyDistance: Theme.dp(64)
    readonly property real swipeMaxDistance: Theme.dp(88)
    property real swipeOffset: 0
    property bool swipeReturning: false
    property real sendRise: 0
    property real sendOpacity: 1
    readonly property bool mine: isMine
    readonly property bool bubbleRight: ZaloClient.settings.ownMessageSide === "right" && msgRow.mine
    readonly property bool isPhoto: (msgRow.layoutFlags & ChatMessageRow.FlagPhoto) !== 0
    readonly property bool isSticker: (msgRow.layoutFlags & ChatMessageRow.FlagSticker) !== 0
    readonly property bool isSystem: msgRow.rowKind === ChatMessageRow.RowSystem
    readonly property bool isPoll: msgRow.rowKind === ChatMessageRow.RowPoll
    readonly property bool isBubble: msgRow.rowKind === ChatMessageRow.RowBubble
    readonly property bool hasMedia: msgRow.runHead || msgRow.isSticker
                                     || (msgRow.isPhoto && (msgRow.mediaUrl !== "" || (msgRow.messageType === "video" && msgRow.href !== "")))
    readonly property bool flashing: msgRow.flashMsgId !== "" && msgRow.msgId === msgRow.flashMsgId
    readonly property bool isCall: msgRow.cardKind === ChatMessageRow.CardCall
    readonly property bool hasCard: (msgRow.layoutFlags & ChatMessageRow.FlagHasCard) !== 0
    readonly property bool cardShown: msgRow.cardKind !== ChatMessageRow.CardNone
                                      && (!msgRow.isRecalled || msgRow.cardKind === ChatMessageRow.CardFile || msgRow.isCall)
    readonly property bool bubbleless: (msgRow.layoutFlags & ChatMessageRow.FlagBubbleless) !== 0
    readonly property bool contactBubbleless: msgRow.cardKind === ChatMessageRow.CardContact && !msgRow.isRecalled
    readonly property bool isJumboEmoji: (msgRow.layoutFlags & ChatMessageRow.FlagJumbo) !== 0
    readonly property real innerMax: msgRow.maxBubble - Theme.dp(24)
    readonly property bool isSearchHit: msgRow.searchFocusId !== "" && msgId === msgRow.searchFocusId
    readonly property bool translatableBody: !msgRow.isRecalled && TextUtils.trimmed(msgRow.text) !== ""
                                             && (msgRow.messageType === "text" || msgRow.messageType === "image"
                                                 || msgRow.messageType === "video" || msgRow.messageType === "link")
    readonly property string translationState: ZaloClient.translator.revision >= 0 && msgRow.translatableBody
                                              ? ZaloClient.translator.stateOf(msgRow.msgId) : ""
    readonly property string transcriptState: ZaloClient.voiceTranscriber.revision >= 0 && !msgRow.isRecalled
                                              && msgRow.cardKind === ChatMessageRow.CardVoice
                                              ? ZaloClient.voiceTranscriber.stateOf(msgRow.msgId) : ""
    readonly property FileStateView uploadState: msgRow.status === "sending" && msgRow.isMine && !msgRow.runHead
                                                 && (msgRow.messageType === "file" || msgRow.messageType === "image")
                                                 ? ZaloClient.files.uploadOf(msgRow.msgId) : null
    readonly property bool uploading: msgRow.uploadState !== null && msgRow.uploadState.downloading
    readonly property bool cancelShown: msgRow.uploading && msgRow.showStatus && msgRow.cardKind !== ChatMessageRow.CardFile
    readonly property bool resendShown: msgRow.showStatus && msgRow.status === "failed" && msgRow.isMine
                                        && msgRow.messageType === "text" && msgRow.text !== "" && !msgRow.groupSeen
    readonly property bool groupSeen: ZaloClient.currentConversationIsGroup && msgRow.seenUids.length > 0
    readonly property bool quickReactShown: !msgRow.scrolling && msgRow.canReact && ZaloClient.isLoggedIn
                                            && (msgRow.hovered || msgRow.quickReactBarOpen)
    readonly property bool actionBarShown: !msgRow.scrolling && (msgRow.hovered || msgRow.touchActionsShown) && msgRow.actionsAllowed

    function statusLabel(): string {
        if (msgRow.uploading) return I18n.t("Đang gửi %1%", "Sending %1%").arg(Math.round(msgRow.uploadState.progress * 100));
        if (msgRow.status === "sending") return I18n.t("Đang gửi", "Sending");
        if (msgRow.status === "seen") return I18n.t("Đã xem", "Seen");
        if (msgRow.status === "failed") return I18n.t("Gửi lỗi", "Failed");
        return I18n.t("Đã gửi", "Sent");
    }

    drawn: !msgRow.inMediaRun
    framed: msgRow.isBubble
    bubbleHidden: msgRow.bubbleless
    bareBody: msgRow.contactBubbleless
    underMedia: msgRow.isPhoto
    textShown: msgRow.isBubble && ((!msgRow.hasCard && msgRow.text !== "") || msgRow.isRecalled)
    dimmed: ZaloClient.settings.antiPeeking && !msgRow.hovered
    readonly property bool bankNoted: (msgRow.layoutFlags & ChatMessageRow.FlagBankNote) !== 0
    readonly property bool hostsRareParts: msgRow.unreadMarker
                                           || (msgRow.isBubble && (((msgRow.layoutFlags & (ChatMessageRow.FlagUrgency | ChatMessageRow.FlagSharedHeader)) !== 0) || msgRow.translationState !== ""
                                                                    || msgRow.transcriptState !== "" || msgRow.bankNoted))
    readonly property bool hostsParts: !msgRow.isBubble || msgRow.hasMedia || msgRow.cardShown || msgRow.hostsRareParts
                                       || (msgRow.longBody && msgRow.textShown)
    authorRight: msgRow.bubbleRight
    recallText: (msgRow.layoutFlags & ChatMessageRow.FlagRecallDelete) !== 0 ? I18n.t("Tin nhắn đã bị xóa", "Message deleted")
                : (msgRow.layoutFlags & ChatMessageRow.FlagRecallUndo) !== 0 ? I18n.t("Tin nhắn đã thu hồi", "Message recalled") : msgRow.displayText
    authorAvatar: msgRow.isMine ? ZaloClient.currentUserAvatar
                  : (msgRow.senderAvatar !== "" ? msgRow.senderAvatar
                     : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationAvatar))
    authorName: msgRow.isMine ? ZaloClient.currentUserName
                : (msgRow.senderName !== "" ? msgRow.senderName
                   : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationName))
    senderLabel: !msgRow.isMine && ZaloClient.currentConversationIsGroup && msgRow.firstInGroup
                 ? (msgRow.senderName !== "" ? msgRow.senderName
                    : (msgRow.senderId !== "" && msgRow.senderId !== "system" ? I18n.t("Người dùng Zalo", "Zalo user") : "")) : ""
    dateText: msgRow.dateSeparator ? TextUtils.dateLabel(msgRow.ts, I18n.currentLanguage === "en") : ""
    quoteShown: msgRow.quoteMsgId !== "" || msgRow.quoteText !== ""
    quoteOpens: msgRow.quoteMsgId !== ""
    timeText: msgRow.lastInGroup ? msgRow.time : ""
    seenSlot: msgRow.isMine && ZaloClient.currentConversationIsGroup
    seenCount: msgRow.seenSlot ? msgRow.seenUids.length : 0
    statusText: !msgRow.showStatus || msgRow.groupSeen ? ""
                : (msgRow.resendShown ? msgRow.statusLabel() + " " + I18n.t("Gửi lại", "Resend")
                   : msgRow.cancelShown ? msgRow.statusLabel() + " " + I18n.t("Hủy", "Cancel") : msgRow.statusLabel())
    statusColor: msgRow.status === "failed" ? Theme.badgeRed
                 : (msgRow.status === "seen" ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
    footerHosted: (msgRow.lastInGroup || msgRow.showStatus) && (msgRow.seenCount > 0 || msgRow.resendShown || msgRow.cancelShown)
    searchHit: msgRow.isSearchHit
    rowSelectionMode: msgRow.selectionMode
    rowSelected: msgRow.selected
    selectionSelectable: msgRow.hasMenu && (!msgRow.isLocal || msgRow.isCall)
    onRowSelectionToggled: msgRow.selectionToggled(msgRow.msgId)
    shiftX: msgRow.swipeOffset
    shiftY: msgRow.sendRise
    contentOpacity: msgRow.sendOpacity
    onAuthorClicked: { if (msgRow.senderId !== "") ZaloClient.viewProfile(msgRow.senderId); }
    onQuoteClicked: msgRow.jumpToMessageRequested(msgRow.quoteMsgId, ZaloClient.quoteFallbackId(msgRow.msgId, msgRow.quoteMsgId))
    onLinkClicked: function(link: string): void { msgRow.openLink(link); }
    onMenuClicked: function(x: real, y: real): void { msgRow.openMessageMenuRequested(msgRow, msgRow.menuInfo(), x, y); }
    Accessible.role: Accessible.StaticText
    Accessible.ignored: !msgRow.drawn || !msgRow.textShown
    Accessible.name: msgRow.isRecalled ? msgRow.recallText : msgRow.text

    function openLink(link: string): void {
        if (TextUtils.startsWith(link, "zalos-mention:")) {
            const uid = TextUtils.substring(link, 14, link.length);
            if (uid !== "-1") ZaloClient.viewProfile(uid);
        } else {
            ZaloClient.links.scanAndOpenUrl(link);
        }
    }
    function selectWordAt(x: real, y: real): void {
        const localX = x - msgRow.textBox.x;
        const localY = y - msgRow.textBox.y;
        msgRow.selectingText = true;
        const edit = msgRow.selectedBody;
        if (edit === null) return;
        edit.cursorPosition = edit.positionAt(localX, localY);
        edit.selectWord();
    }
    onTextDragged: function(fromX: real, fromY: real, toX: real, toY: real): void {
        if (msgRow.selectionMode) return;
        const left = msgRow.textBox.x;
        const top = msgRow.textBox.y;
        msgRow.selectingText = true;
        const edit = msgRow.selectedBody;
        if (edit === null) return;
        edit.cursorPosition = edit.positionAt(fromX - left, fromY - top);
        edit.moveCursorSelection(edit.positionAt(toX - left, toY - top), TextEdit.SelectCharacters);
    }
    function menuInfo(): var {
        return { id: msgRow.msgId, text: msgRow.text, isMine: msgRow.isMine,
                                       selection: msgRow.selectedBody !== null ? TextUtils.selectionText(msgRow.selectedBody.selectedText) : "",
                                       messageType: msgRow.messageType,
                                       url: msgRow.href !== "" ? msgRow.href : msgRow.mediaUrl };
    }

    onTextDoubleClicked: function(x: real, y: real): void {
        if (msgRow.drawn && !msgRow.isRecalled && msgRow.isSelectableAt(x, y)) msgRow.selectWordAt(x, y);
    }

    Loader {
        active: InputActivity.touchActive && msgRow.drawn && !msgRow.selectionMode
        anchors.fill: parent
        sourceComponent: Item {
            TapHandler {
                acceptedDevices: PointerDevice.TouchScreen
                enabled: msgRow.actionsAllowed
                longPressThreshold: 0.5
                onTapped: msgRow.touchActionRequested(msgRow.touchActionsShown ? "" : msgRow.msgId)
                onLongPressed: {
                    if (msgRow.isRecalled) return;
                    msgRow.pendingMenuInfo = msgRow.menuInfo();
                    msgRow.touchActionRequested("");
                    msgRow.openMessageMenuRequested(msgRow, msgRow.pendingMenuInfo, point.position.x, point.position.y);
                }
            }

            TapHandler {
                id: touchTextTap
                acceptedDevices: PointerDevice.TouchScreen
                enabled: !msgRow.isRecalled
                acceptedButtons: Qt.LeftButton
                grabPermissions: PointerHandler.TakeOverForbidden
                onLongPressed: {
                    if (msgRow.isSelectableAt(touchTextTap.point.position.x, touchTextTap.point.position.y))
                        msgRow.selectWordAt(touchTextTap.point.position.x, touchTextTap.point.position.y);
                }
            }

            DragHandler {
                id: swipeReplyHandler
                acceptedDevices: PointerDevice.TouchScreen
                enabled: msgRow.actionsAllowed && !msgRow.isRecalled && msgRow.canReply
                xAxis.enabled: true
                yAxis.enabled: false
                onTranslationChanged: {
                    if (swipeReplyHandler.active)
                        msgRow.swipeOffset = Math.max(0, Math.min(msgRow.swipeMaxDistance, swipeReplyHandler.translation.x));
                }
                onActiveChanged: {
                    msgRow.swipeReturning = !swipeReplyHandler.active;
                    if (swipeReplyHandler.active) return;
                    const triggered = msgRow.swipeOffset >= msgRow.swipeReplyDistance;
                    if (triggered) {
                        ZaloClient.setReplyTarget(msgRow.msgId);
                        msgRow.focusComposerRequested();
                    }
                }
            }
        }
    }

    Loader {
        active: msgRow.flashing
        anchors.fill: parent
        anchors.bottomMargin: msgRow.rowGap
        z: -1
        sourceComponent: Rectangle {
            id: flashRect
            objectName: "messageFlash"
            radius: 6
            color: Theme.zaloBlueLight
            opacity: 0
            SequentialAnimation {
                running: msgRow.flashing
                NumberAnimation { target: flashRect; property: "opacity"; to: 0.75; duration: 180; easing.type: Easing.OutQuad }
                PauseAnimation { duration: 180 }
                NumberAnimation { target: flashRect; property: "opacity"; to: 0; duration: 420; easing.type: Easing.InQuad }
            }
        }
    }

    Loader {
        active: msgRow.swipeOffset > 0 || msgRow.sendEntering
        anchors.fill: parent
        z: 50
        sourceComponent: Item {
            ZIcon {
                x: Theme.dp(12)
                y: (msgRow.height - msgRow.rowGap - height) / 2
                visible: msgRow.swipeOffset > 0
                opacity: Math.min(1, msgRow.swipeOffset / msgRow.swipeReplyDistance)
                name: "reply"
                size: 18
                color: Theme.zaloBlue
            }
            NumberAnimation {
                target: msgRow
                property: "swipeOffset"
                to: 0
                duration: 160
                easing.type: Easing.OutCubic
                running: msgRow.swipeReturning
            }
            NumberAnimation {
                target: msgRow
                property: "sendRise"
                from: Theme.dp(12)
                to: 0
                duration: 220
                easing.type: Easing.OutCubic
                running: msgRow.sendEntering
            }
            NumberAnimation {
                target: msgRow
                property: "sendOpacity"
                from: 0
                to: 1
                duration: 200
                easing.type: Easing.OutQuad
                running: msgRow.sendEntering
            }
        }
    }

    Loader {
        id: partsLoader
        active: msgRow.drawn && msgRow.hostsParts
        anchors.fill: parent
        sourceComponent: Item {
            Component.onCompleted: {
                msgRow.plainPart = plainLoader;
                msgRow.mediaPart = mediaLoader;
                msgRow.bodyPart = bodyLoader;
            }

            Loader {
                id: plainLoader
                active: !msgRow.isBubble && !(msgRow.isPoll && msgRow.isRecalled)
                sourceComponent: {
                    switch (msgRow.rowKind) {
                    case ChatMessageRow.RowSystem: return systemRowComponent;
                    case ChatMessageRow.RowEcard: return ecardRowComponent;
                    case ChatMessageRow.RowPoll: return pollRowComponent;
                    default: return null;
                    }
                }
            }

            Component {
                id: systemRowComponent
                ColumnLayout {
                    spacing: 4

                    ZRichText {
                        Layout.fillWidth: true
                        Layout.leftMargin: 40
                        Layout.rightMargin: 40
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        elide: Text.ElideNone
                        text: systemLinkMouse.enabled ? msgRow.text : msgRow.linkifiedText
                        textFormat: systemLinkMouse.enabled ? Text.PlainText : Text.StyledText
                        font.pixelSize: Theme.fontSmall
                        font.underline: systemLinkMouse.enabled && systemLinkMouse.containsMouse
                        color: systemLinkMouse.enabled ? Theme.linkColor : ThemeManager.secondaryTextColor

                        MouseArea {
                            id: systemLinkMouse
                            anchors.fill: parent
                            enabled: msgRow.isSystem && rowExtra.hasReminderEvent
                            hoverEnabled: true
                            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: {
                                ZaloClient.ui.showConversationInfo = true;
                                if (rowExtra.reminderEventId !== "") ZaloClient.reminderBoard.openDetail(rowExtra.reminderEventId);
                            }
                        }
                    }

                    ZText {
                        opacity: msgRow.hovered ? 1 : 0
                        Layout.fillWidth: true
                        Layout.leftMargin: 40
                        Layout.rightMargin: 40
                        horizontalAlignment: Text.AlignHCenter
                        text: msgRow.fullTimestamp(msgRow.ts, msgRow.time)
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                    }

                    Rectangle {
                        id: waveButton
                        objectName: "groupWaveButton"
                        property bool waved: false
                        readonly property int waveCount: rowExtra.waveCount
                        readonly property int waveNameCount: rowExtra.waveNameCount
                        visible: waveButton.waveCount > 0 && waveButton.waveCount === waveButton.waveNameCount
                                 && !waveButton.waved && ZaloClient.composerLockReason === ""
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 4
                        Layout.bottomMargin: 4
                        implicitWidth: waveLabel.implicitWidth + Theme.dp(24)
                        implicitHeight: Theme.dp(28)
                        radius: height / 2
                        color: waveMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.surfaceColor
                        border.color: ThemeManager.borderColor
                        border.width: 1

                        function sendWave(): void {
                            ZaloClient.sendMessageWithMentions(rowExtra.waveText(), rowExtra.waveMentions());
                            waveButton.waved = true;
                        }

                        ZText {
                            id: waveLabel
                            anchors.centerIn: parent
                            text: "👋 " + I18n.t("Vẫy tay chào", "Wave hello")
                            font.pixelSize: Theme.fontSmall
                        }

                        MouseArea {
                            id: waveMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: waveButton.sendWave()
                        }
                    }
                }
            }

            Component {
                id: ecardRowComponent
                Item {
                    id: ecardParent
                    implicitWidth: ecardCard.implicitWidth
                    implicitHeight: ecardCard.implicitHeight + 8
                    Binding {
                        target: rowExtra
                        property: "fallbackStickers"
                        value: ZaloClient.stickers.birthdayStickers
                    }
                    ChatEcardCard {
                        id: ecardCard
                        anchors.horizontalCenter: ecardParent.horizontalCenter
                        y: 4
                        extra: rowExtra
                        msgId: msgRow.msgId
                        senderAvatar: msgRow.senderAvatar
                        senderName: msgRow.senderName
                        text: msgRow.text
                        listWidth: msgRow.listWidth
                        linkifiedDesc: msgRow.linkifiedDesc
                    }
                }
            }

            Component {
                id: pollRowComponent
                Item {
                    implicitWidth: msgRow.listWidth
                    implicitHeight: pollBlock.implicitHeight + 12
                    ChatPollBlock {
                        id: pollBlock
                        width: msgRow.listWidth
                        y: 6
                        isMine: msgRow.isMine
                        senderName: msgRow.senderName
                        pollData: msgRow.pollData
                        extra: rowExtra
                        showCard: msgRow.pollCard
                        question: msgRow.text
                        availableWidth: msgRow.listWidth
                    }
                }
            }

            Loader {
                id: mediaLoader
                active: msgRow.isBubble && msgRow.hasMedia
                sourceComponent: msgRow.runHead ? runComponent : (msgRow.isSticker ? stickerComponent : photoComponent)
            }

            Component {
                id: photoComponent
                ChatPhotoBubble {
                    extra: rowExtra
                    messageType: msgRow.messageType
                    href: msgRow.href
                    mediaUrl: msgRow.mediaUrl
                    mediaTooLarge: msgRow.mediaTooLarge
                    ts: msgRow.ts
                    maxBubble: msgRow.maxBubble
                    listWidth: msgRow.listWidth
                    inViewport: msgRow.inViewport
                    bubbleless: msgRow.bubbleless
                    onMenuRequested: function(item: Item, mx: real, my: real): void {
                        msgRow.openMessageMenuRequested(item, msgRow.menuInfo(), mx, my);
                    }
                    onViewerRequested: msgRow.openViewerRequested(msgRow.msgId)
                }
            }

            Component {
                id: stickerComponent
                Item {
                    id: stickerBox
                    implicitWidth: Theme.dp(130)
                    implicitHeight: Theme.dp(130)
                    ZSticker {
                        id: stickerImage
                        anchors.fill: stickerBox
                        info: rowExtra.stickerInfo
                        fallbackUrl: msgRow.mediaUrl
                        playing: msgRow.visible && msgRow.inViewport
                    }
                    Rectangle {
                        id: stickerPlaceholder
                        anchors.fill: stickerBox
                        visible: stickerImage.status !== Image.Ready
                        radius: 12
                        color: Theme.mediaPlaceholder
                        Column {
                            id: stickerFallbackCol
                            anchors.centerIn: stickerPlaceholder
                            spacing: 6
                            ZIcon { anchors.horizontalCenter: stickerFallbackCol.horizontalCenter; name: "sticker"; size: 32; color: ThemeManager.secondaryTextColor }
                            ZText {
                                anchors.horizontalCenter: stickerFallbackCol.horizontalCenter
                                text: stickerImage.status === Image.Loading ? I18n.t("Đang tải…", "Loading…")
                                      : stickerImage.status === Image.Error ? I18n.t("Không tải được", "Couldn't load")
                                      : I18n.t("Sticker", "Sticker")
                                color: ThemeManager.secondaryTextColor
                                font.pixelSize: Theme.fontCaption
                            }
                        }
                    }
                    MouseArea {
                        id: stickerMouse
                        property list<var> viewerItems: []
                        anchors.fill: stickerBox
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        cursorShape: stickerImage.status === Image.Ready ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: function(mouse: MouseEvent): void {
                            if (mouse.button === Qt.RightButton) {
                                msgRow.openMessageMenuRequested(stickerBox, msgRow.menuInfo(), mouse.x, mouse.y);
                            } else if (stickerImage.status === Image.Ready) {
                                stickerMouse.viewerItems = [{ msgId: msgRow.msgId, url: msgRow.mediaUrl, thumb: msgRow.mediaUrl,
                                                              senderName: msgRow.senderName, isMine: msgRow.isMine, ts: msgRow.ts }];
                                ImageViewerState.show(stickerMouse.viewerItems, 0);
                            }
                        }
                    }
                }
            }

            Component {
                id: runComponent
                Item {
                    implicitWidth: runGrid.implicitWidth
                    implicitHeight: runGrid.implicitHeight
                    ChatMediaRunGrid {
                        id: runGrid
                        run: runView
                        maxBubble: msgRow.maxBubble
                        listWidth: msgRow.listWidth
                        bubbleRight: msgRow.bubbleRight
                        inViewport: msgRow.inViewport
                        onMenuRequested: function(item: Item, info: var, mx: real, my: real): void {
                            msgRow.openMessageMenuRequested(item, info, mx, my);
                        }
                        onViewerRequested: function(msgId: string): void { msgRow.openViewerRequested(msgId); }
                    }
                    MediaRunView {
                        id: runView
                        source: msgRow.mediaRun
                    }
                }
            }

            Loader {
                id: bodyLoader
                active: msgRow.isBubble && (msgRow.cardShown || (msgRow.longBody && msgRow.textShown))
                width: {
                    if (!msgRow.cardShown) return Math.min(bodyLoader.implicitWidth, msgRow.innerMax);
                    switch (msgRow.cardKind) {
                    case ChatMessageRow.CardContact: return Math.min(Theme.dp(280), msgRow.innerMax);
                    case ChatMessageRow.CardLink: return Math.min(Theme.dp(320), msgRow.innerMax);
                    case ChatMessageRow.CardBank: return Math.min(msgRow.innerMax, Math.max(Theme.dp(300), bodyLoader.implicitWidth));
                    case ChatMessageRow.CardLocation: return Math.min(Theme.dp(300), msgRow.innerMax);
                    case ChatMessageRow.CardCall: return Math.min(bodyLoader.implicitWidth, msgRow.innerMax);
                    default: return bodyLoader.implicitWidth;
                    }
                }
                sourceComponent: {
                    if (msgRow.longBody && msgRow.textShown) return longTextComponent;
                    switch (msgRow.cardKind) {
                    case ChatMessageRow.CardFile: return fileCardComponent;
                    case ChatMessageRow.CardContact: return contactCardComponent;
                    case ChatMessageRow.CardLink: return linkCardComponent;
                    case ChatMessageRow.CardBank: return bankCardComponent;
                    case ChatMessageRow.CardLocation: return locationCardComponent;
                    case ChatMessageRow.CardVoice: return voiceCardComponent;
                    case ChatMessageRow.CardCall: return callCardComponent;
                    default: return null;
                    }
                }
            }

            Component {
                id: longTextComponent
                Text {
                    id: longText
                    opacity: msgRow.bodyHidden ? 0 : 1
                    textFormat: msgRow.hasRichMarkup ? Text.RichText : Text.PlainText
                    linkColor: Theme.linkColor
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    text: msgRow.hasRichMarkup ? (Theme.linkStyle + msgRow.richText) : msgRow.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBodyLarge
                    color: ThemeManager.textColor
                    onLinkActivated: function(link: string): void { msgRow.openLink(link); }
                    HoverHandler { cursorShape: longText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
                    TapHandler {
                        acceptedButtons: Qt.LeftButton
                        grabPermissions: PointerHandler.TakeOverForbidden
                        onDoubleTapped: { if (longText.hoveredLink === "") msgRow.selectingText = true; }
                        onLongPressed: { if (longText.hoveredLink === "") msgRow.selectingText = true; }
                    }
                }
            }

            Component {
                id: fileCardComponent
                ChatFileCard {
                    msgId: msgRow.msgId
                    uploadState: msgRow.uploadState
                    href: msgRow.href
                    mediaUrl: msgRow.mediaUrl
                    text: msgRow.text
                    fileSize: msgRow.fileSize
                    innerMax: msgRow.innerMax
                    onViewerRequested: msgRow.openViewerRequested(msgRow.msgId)
                }
            }

            Component {
                id: contactCardComponent
                ChatContactCard {
                    extra: rowExtra
                    mediaUrl: msgRow.mediaUrl
                    text: msgRow.text
                }
            }

            Component {
                id: linkCardComponent
                ChatLinkCard {
                    extra: rowExtra
                    href: msgRow.href
                    mediaUrl: msgRow.mediaUrl
                    text: msgRow.text
                    linkifiedText: msgRow.linkifiedText
                    linkifiedDesc: msgRow.linkifiedDesc
                }
            }

            Component {
                id: bankCardComponent
                ChatBankCard {
                    extra: rowExtra
                    isBankCard: msgRow.cardKind === ChatMessageRow.CardBank
                    text: msgRow.text
                }
            }

            Component {
                id: locationCardComponent
                ChatLocationCard {
                    extra: rowExtra
                    href: msgRow.href
                    isLocation: msgRow.cardKind === ChatMessageRow.CardLocation
                    mediaUrl: msgRow.mediaUrl
                    mine: msgRow.mine
                    senderAvatar: msgRow.senderAvatar
                    senderName: msgRow.senderName
                    text: msgRow.text
                    onMapPickerRequested: function(anchor: Item, lat: real, lng: real, label: string, fallbackHref: string): void {
                        msgRow.openMapPickerRequested(anchor, lat, lng, label, fallbackHref);
                    }
                }
            }

            Component {
                id: voiceCardComponent
                ChatVoiceCard {
                    extra: rowExtra
                    href: msgRow.href
                    isVoice: msgRow.cardKind === ChatMessageRow.CardVoice
                    msgId: msgRow.msgId
                    transcriptState: msgRow.transcriptState
                    maxWidth: msgRow.innerMax
                }
            }

            Component {
                id: callCardComponent
                ChatCallCard {
                    extra: rowExtra
                    isCall: msgRow.isCall
                    text: msgRow.text
                    time: msgRow.time
                }
            }

            Loader {
                active: msgRow.hostsRareParts
                sourceComponent: Item {
                    Component.onCompleted: {
                        msgRow.unreadPart = unreadLoader;
                        msgRow.headPart = headLoader;
                        msgRow.notePart = noteLoader;
                    }

                    Loader {
                        id: unreadLoader
                        active: msgRow.unreadMarker
                        sourceComponent: ChatUnreadBar {}
                    }

                    Loader {
                        id: headLoader
                        active: msgRow.isBubble && (msgRow.layoutFlags & (ChatMessageRow.FlagUrgency | ChatMessageRow.FlagSharedHeader)) !== 0
                        sourceComponent: ColumnLayout {
                            spacing: 0

                            Loader {
                                active: rowExtra.sharedMsgId !== "" && !msgRow.isRecalled
                                visible: active
                                Layout.fillWidth: true
                                sourceComponent: Item {
                                    id: shareHeader
                                    objectName: "sharedFromHeader"
                                    height: Theme.dp(28)
                                    Row {
                                        id: shareRow
                                        y: (shareHeader.height - shareRow.height) / 2
                                        x: msgRow.bubbleRight ? Math.max(0, shareHeader.width - shareRow.width) : 0
                                        spacing: Theme.dp(6)
                                        Item {
                                            id: shareAvatarBox
                                            width: Theme.dp(22)
                                            height: Theme.dp(22)
                                            ZAvatar {
                                                anchors.fill: shareAvatarBox
                                                size: 22
                                                avatarUrl: rowExtra.sharedAvatar
                                                name: rowExtra.sharedName
                                                showStatusDot: false
                                            }
                                            MouseArea {
                                                anchors.fill: shareAvatarBox
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: ZaloClient.openMessageFromSearch(rowExtra.sharedConvId, rowExtra.sharedMsgId)
                                            }
                                        }
                                        ZText {
                                            width: Math.min(implicitWidth, shareHeader.width - Theme.dp(40))
                                            text: I18n.t("Đã chia sẻ từ ", "Shared from ") + rowExtra.sharedConvName
                                            font.pixelSize: Theme.fontCaption
                                            color: ThemeManager.secondaryTextColor
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }

                            Loader {
                                active: rowExtra.urgency > 0
                                visible: active
                                Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                                Layout.bottomMargin: 4
                                sourceComponent: Rectangle {
                                    id: urgencyBadge
                                    objectName: "urgencyLabel"
                                    readonly property int urgency: rowExtra.urgency
                                    implicitWidth: urgencyText.implicitWidth + 12
                                    implicitHeight: 18
                                    radius: 9
                                    color: urgencyBadge.urgency === 2 ? Theme.badgeRed : Theme.warningColor
                                    ZText {
                                        id: urgencyText
                                        anchors.centerIn: urgencyBadge
                                        text: urgencyBadge.urgency === 2 ? I18n.t("Khẩn cấp", "Urgent") : I18n.t("Quan trọng", "Important")
                                        font.pixelSize: Theme.fontCaption
                                        font.weight: Font.DemiBold
                                        color: urgencyBadge.urgency === 2 ? Theme.textOnColor : Theme.textOnWarning
                                    }
                                }
                            }
                        }
                    }

                    Loader {
                        id: noteLoader
                        active: msgRow.isBubble && (msgRow.translationState !== "" || msgRow.transcriptState !== "" || msgRow.bankNoted)
                                && (msgRow.textShown || msgRow.hasCard)
                        sourceComponent: msgRow.cardKind === ChatMessageRow.CardVoice ? transcriptComponent
                                         : !msgRow.bankNoted ? translationComponent
                                         : msgRow.translationState !== "" ? bankAndTranslationComponent : bankNoteComponent
                    }

                    Component {
                        id: bankNoteComponent
                        ChatBankNote {
                            sourceText: msgRow.text
                            maxWidth: msgRow.innerMax
                        }
                    }

                    Component {
                        id: bankAndTranslationComponent
                        ColumnLayout {
                            spacing: Theme.dp(4)
                            Loader {
                                Layout.fillWidth: true
                                sourceComponent: bankNoteComponent
                            }
                            Loader {
                                Layout.fillWidth: true
                                sourceComponent: translationComponent
                            }
                        }
                    }

                    Component {
                        id: translationComponent
                        ChatTranslationBlock {
                            msgId: msgRow.msgId
                            sourceText: msgRow.text
                            translationState: msgRow.translationState
                            maxWidth: msgRow.innerMax
                        }
                    }

                    Component {
                        id: transcriptComponent
                        ChatTranscriptBlock {
                            msgId: msgRow.msgId
                            voiceUrl: msgRow.href
                            transcriptState: msgRow.transcriptState
                            maxWidth: msgRow.innerMax
                        }
                    }
                }
            }

            MessageExtraView {
                id: rowExtra
                source: msgRow.extra
            }
        }
    }

    Loader {
        active: msgRow.drawn && msgRow.isBubble && (msgRow.footerHosted || msgRow.timeHovered || msgRow.reaction !== "" || msgRow.quickReactShown
                                 || msgRow.actionBarShown || msgRow.selectingText)
        anchors.fill: parent
        sourceComponent: Item {
            Loader {
                active: msgRow.footerHosted
                x: msgRow.footerBox.x + msgRow.shiftX
                y: msgRow.footerBox.y + msgRow.shiftY
                opacity: msgRow.partOpacity
                sourceComponent: statusRowComponent
            }
            Loader {
                active: msgRow.timeHovered
                x: msgRow.footerBox.x
                y: msgRow.footerBox.y
                width: msgRow.timeWidth
                height: msgRow.footerBox.height
                sourceComponent: Item {
                    id: timeTipArea

                    ZLazyTip {
                        host: timeTipArea
                        shown: true
                        openDelay: 300
                        text: msgRow.fullTimestamp(msgRow.ts, msgRow.time)
                    }
                }
            }
            Loader {
                active: msgRow.reaction !== "" || msgRow.quickReactShown
                x: msgRow.bubbleRight ? 0 : msgRow.contentBox.x
                y: msgRow.contentBox.y + msgRow.contentBox.height
                opacity: msgRow.partOpacity
                z: 2
                sourceComponent: ChatMessageReactions {
                    contentEdge: msgRow.bubbleRight ? msgRow.contentBox.x + msgRow.contentBox.width : msgRow.contentBox.width
                    reaction: msgRow.reaction
                    msgId: msgRow.msgId
                    quickShown: msgRow.quickReactShown
                    onDetailsRequested: function(anchor: Item): void { msgRow.openReactionDetailsRequested(msgRow.msgId, anchor); }
                    onBarOpenChanged: function(open: bool): void { msgRow.quickReactBarOpen = open; }
                }
            }
            Loader {
                active: msgRow.actionBarShown
                y: msgRow.actionsTop
                x: Math.max(8, Math.min(msgRow.width - width - 8,
                                        msgRow.bubbleRight ? msgRow.contentBox.x - width - 8 : msgRow.contentBox.x + msgRow.contentBox.width + 8))
                sourceComponent: actionBarComponent
            }
            Loader {
                active: msgRow.selectingText && msgRow.textShown && !msgRow.isRecalled
                x: msgRow.textBox.x
                y: msgRow.textBox.y
                width: msgRow.textBox.width
                height: msgRow.textBox.height
                onLoaded: msgRow.bodyHidden = true
                sourceComponent: selectEditComponent
            }
        }
    }

    Component {
        id: statusRowComponent
        ChatMessageStatusRow {
            timeText: msgRow.timeText
            statusText: msgRow.statusText
            statusColor: msgRow.statusColor
            seenSlot: msgRow.seenSlot
            seenCount: msgRow.seenCount
            resendShown: msgRow.resendShown
            cancelShown: msgRow.cancelShown
            time: msgRow.time
            ts: msgRow.ts
            seenUids: msgRow.seenUids
            seenAvatars: msgRow.seenAvatars
            statusLabel: msgRow.statusLabel()
            onSeenDetailsRequested: function(uids: var): void { msgRow.openSeenDetailsRequested(uids); }
            onCancelRequested: ZaloClient.files.cancelUpload(msgRow.msgId)
            onResendRequested: ZaloClient.resendFailedText(msgRow.msgId, msgRow.text)
        }
    }

    Component {
        id: actionBarComponent
        ChatMessageActions {
            canReply: msgRow.canReply
            canForward: msgRow.canForward
            onReplyRequested: {
                msgRow.touchActionRequested("");
                ZaloClient.setReplyTarget(msgRow.msgId);
                msgRow.focusComposerRequested();
            }
            onForwardRequested: {
                msgRow.touchActionRequested("");
                ZaloClient.openForwardAlbum(msgRow.msgId, msgRow.text);
            }
            onMenuRequested: function(anchor: Item, x: real, y: real): void {
                msgRow.touchActionRequested("");
                msgRow.openMessageMenuRequested(anchor, msgRow.menuInfo(), x, y);
            }
        }
    }

    Component {
        id: selectEditComponent
        TextEdit {
            id: selectEdit
            readOnly: true
            selectByMouse: true
            persistentSelection: false
            focus: true
            textFormat: msgRow.hasRichMarkup ? TextEdit.RichText : TextEdit.PlainText
            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
            text: msgRow.hasRichMarkup ? (Theme.linkStyle + msgRow.richText) : msgRow.text
            font.family: Theme.fontFamily
            font.pixelSize: msgRow.isJumboEmoji ? msgRow.jumboEmojiSize : Theme.fontBodyLarge
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            Component.onCompleted: {
                msgRow.selectedBody = selectEdit;
                selectEdit.forceActiveFocus();
            }
            Component.onDestruction: if (msgRow.selectedBody === selectEdit) msgRow.selectedBody = null
            onActiveFocusChanged: {
                if (!selectEdit.activeFocus) msgRow.selectingText = false;
            }
            onLinkActivated: function(link: string): void { msgRow.openLink(link); }
            HoverHandler { cursorShape: selectEdit.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
        }
    }
}
