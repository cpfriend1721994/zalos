pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

MessageRowItem {
    id: msgRow
    objectName: "messageRow"

    enum RowKind { RowBubble = 0, RowSystem = 1, RowEcard = 2, RowPoll = 3 }
    enum CardKind { CardNone = 0, CardFile = 1, CardLink = 2, CardVoice = 3, CardCall = 4, CardContact = 5, CardLocation = 6, CardBank = 7 }

    required rowData
    readonly property FileStateView uploadState: msgRow.awaitsUpload ? ZaloClient.files.uploadOf(msgRow.msgId) : null

    signal focusComposerRequested()
    signal openMessageMenuRequested(Item item, var msg, real mx, real my)
    signal touchActionRequested(string msgId)
    signal openMapPickerRequested(Item anchor, real lat, real lng, string label, string fallbackHref)
    signal openReactionDetailsRequested(string msgId, Item anchor)
    signal openSeenDetailsRequested(var uids)
    signal openViewerRequested(string msgId)
    signal jumpToMessageRequested(string msgId, string cliMsgId)

    translationState: msgRow.translatable && ZaloClient.translator.revision >= 0 ? ZaloClient.translator.stateOf(msgRow.msgId) : ""
    transcriptState: msgRow.cardKind === ChatMessageRow.CardVoice && !msgRow.isRecalled && ZaloClient.voiceTranscriber.revision >= 0
                     ? ZaloClient.voiceTranscriber.stateOf(msgRow.msgId) : ""
    uploadProgress: msgRow.uploadState !== null && msgRow.uploadState.downloading ? msgRow.uploadState.progress : -1
    onReactionSeen: ZaloClient.reactionBoard.markSeenLater(msgRow.msgId)
    onAuthorClicked: { if (msgRow.senderId !== "") ZaloClient.viewProfile(msgRow.senderId); }
    onQuoteClicked: msgRow.jumpToMessageRequested(msgRow.quoteMsgId, ZaloClient.quoteFallbackId(msgRow.msgId, msgRow.quoteMsgId))
    onLinkClicked: function(link: string): void { msgRow.openLink(link); }
    onMenuClicked: function(x: real, y: real): void { msgRow.openMessageMenuRequested(msgRow, msgRow.menuInfo(), x, y); }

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
        const edit = msgRow.selectedBody as TextEdit;
        if (edit === null) return;
        edit.cursorPosition = edit.positionAt(localX, localY);
        edit.selectWord();
    }
    onTextDragged: function(fromX: real, fromY: real, toX: real, toY: real): void {
        if (msgRow.selectionMode) return;
        const left = msgRow.textBox.x;
        const top = msgRow.textBox.y;
        msgRow.selectingText = true;
        const edit = msgRow.selectedBody as TextEdit;
        if (edit === null) return;
        edit.cursorPosition = edit.positionAt(fromX - left, fromY - top);
        edit.moveCursorSelection(edit.positionAt(toX - left, toY - top), TextEdit.SelectCharacters);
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
                    msgRow.touchActionRequested("");
                    msgRow.openMessageMenuRequested(msgRow, msgRow.menuInfo(), point.position.x, point.position.y);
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
                        msgRow.swipeOffset = Math.max(0, Math.min(Theme.dp(88), swipeReplyHandler.translation.x));
                }
                onActiveChanged: {
                    msgRow.swipeReturning = !swipeReplyHandler.active;
                    if (swipeReplyHandler.active) return;
                    const triggered = msgRow.swipeOffset >= Theme.dp(64);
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
        anchors.bottomMargin: Theme.dp(14)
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
        active: msgRow.hostsParts
        anchors.fill: parent
        sourceComponent: Item {
            Component.onCompleted: {
                msgRow.plainPart = plainLoader;
                msgRow.mediaPart = mediaLoader;
                msgRow.bodyPart = bodyLoader;
            }

            Loader {
                id: plainLoader
                active: !msgRow.framed && !(msgRow.rowKind === ChatMessageRow.RowPoll && msgRow.isRecalled)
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

                    ZCaption {
                        opacity: msgRow.hovered ? 1 : 0
                        Layout.fillWidth: true
                        Layout.leftMargin: 40
                        Layout.rightMargin: 40
                        horizontalAlignment: Text.AlignHCenter
                        text: TextUtils.fullTimestamp(msgRow.ts, msgRow.time)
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
                        listWidth: msgRow.width
                        linkifiedDesc: msgRow.linkifiedDesc
                    }
                }
            }

            Component {
                id: pollRowComponent
                Item {
                    implicitWidth: msgRow.width
                    implicitHeight: pollBlock.implicitHeight + 12
                    ChatPollBlock {
                        id: pollBlock
                        width: msgRow.width
                        y: 6
                        isMine: msgRow.isMine
                        senderName: msgRow.senderName
                        pollData: msgRow.pollData
                        extra: rowExtra
                        showCard: msgRow.pollCard
                        question: msgRow.text
                        availableWidth: msgRow.width
                    }
                }
            }

            Loader {
                id: mediaLoader
                active: msgRow.framed && msgRow.hasMedia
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
                    listWidth: msgRow.width
                    inViewport: msgRow.inViewport
                    bubbleless: msgRow.bubbleHidden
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
                            ZCaption {
                                anchors.horizontalCenter: stickerFallbackCol.horizontalCenter
                                text: stickerImage.status === Image.Loading ? I18n.t("Đang tải…", "Loading…")
                                      : stickerImage.status === Image.Error ? I18n.t("Không tải được", "Couldn't load")
                                      : I18n.t("Sticker", "Sticker")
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
                        listWidth: msgRow.width
                        bubbleRight: msgRow.authorRight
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
                active: msgRow.framed && (msgRow.cardShown || (msgRow.longBody && msgRow.textShown))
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
                    fileUrl: msgRow.href !== "" ? msgRow.href : msgRow.mediaUrl
                    fileName: msgRow.text
                    fileSize: msgRow.fileSize
                    innerMax: msgRow.innerMax
                    onViewerRequested: msgRow.openViewerRequested(msgRow.msgId)
                }
            }

            Component {
                id: contactCardComponent
                ChatContactCard {
                    extra: rowExtra
                    avatarUrl: msgRow.mediaUrl
                    name: msgRow.text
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
                    mine: msgRow.isMine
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
                    msgId: msgRow.msgId
                    transcribed: msgRow.transcriptState !== ""
                    maxWidth: msgRow.innerMax
                }
            }

            Component {
                id: callCardComponent
                ChatCallCard {
                    extra: rowExtra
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
                        active: msgRow.headed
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
                                        x: msgRow.authorRight ? Math.max(0, shareHeader.width - shareRow.width) : 0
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
                                        ZCaption {
                                            width: Math.min(implicitWidth, shareHeader.width - Theme.dp(40))
                                            text: I18n.t("Đã chia sẻ từ ", "Shared from ") + rowExtra.sharedConvName
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }

                            Loader {
                                active: rowExtra.urgency > 0
                                visible: active
                                Layout.alignment: msgRow.authorRight ? Qt.AlignRight : Qt.AlignLeft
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
                        active: msgRow.noted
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
        active: msgRow.drawn && msgRow.framed && (msgRow.footerHosted || msgRow.timeHovered || msgRow.reaction !== "" || msgRow.quickReactShown
                                 || msgRow.actionBarShown || msgRow.selectingText)
        anchors.fill: parent
        sourceComponent: Item {
            Loader {
                active: msgRow.footerHosted
                x: msgRow.footerBox.x + msgRow.swipeOffset
                y: msgRow.footerBox.y + msgRow.sendRise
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
                        text: TextUtils.fullTimestamp(msgRow.ts, msgRow.time)
                    }
                }
            }
            Loader {
                active: msgRow.reaction !== "" || msgRow.quickReactShown
                x: msgRow.authorRight ? 0 : msgRow.contentBox.x
                y: msgRow.contentBox.y + msgRow.contentBox.height
                opacity: msgRow.partOpacity
                z: 2
                sourceComponent: ChatMessageReactions {
                    contentEdge: msgRow.authorRight ? msgRow.contentBox.x + msgRow.contentBox.width : msgRow.contentBox.width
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
                                        msgRow.authorRight ? msgRow.contentBox.x - width - 8 : msgRow.contentBox.x + msgRow.contentBox.width + 8))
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
            statusLabel: msgRow.statusLabel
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
            font.pixelSize: msgRow.jumboEmojiSize > 0 ? msgRow.jumboEmojiSize : Theme.fontBodyLarge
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
