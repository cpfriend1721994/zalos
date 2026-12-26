pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

MessageRowItem {

    enum RowKind { RowBubble = 0, RowSystem = 1, RowEcard = 2, RowPoll = 3 }
    enum CardKind { CardNone = 0, CardFile = 1, CardLink = 2, CardVoice = 3, CardCall = 4, CardContact = 5, CardLocation = 6, CardBank = 7 }
    enum LayoutFlag { FlagPhoto = 1, FlagSticker = 2, FlagBubbleless = 4, FlagJumbo = 8, FlagHasCard = 16 }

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
    height: msgRow.inMediaRun ? 0 : (msgRow.drawn ? msgRow.contentHeight : partsLoader.implicitHeight)
                                    + (msgRow.lastInGroup ? Theme.dp(10) : Theme.dp(2)) + msgRow.rowGap
    property real viewportY: 0
    property real viewportHeight: 0
    readonly property bool hasAnimatedMedia: extraView.hasAnimatedUrl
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
    MessageExtraView {
        id: extraView
        source: msgRow.extra
        fallbackStickers: ZaloClient.stickers.birthdayStickers
    }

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
    readonly property bool runHead: runView.count > 1
    readonly property bool isSystem: msgRow.rowKind === ChatMessageRow.RowSystem
    readonly property bool isEcard: msgRow.rowKind === ChatMessageRow.RowEcard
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
    maxBubble: Math.min(Theme.dp(560), Math.max(Theme.dp(120), msgRow.listWidth - Theme.dp(72)), Math.max(msgRow.listWidth * 0.7, Math.min(msgRow.listWidth - Theme.dp(112), Theme.dp(420))))
    readonly property real innerMax: msgRow.maxBubble - Theme.dp(24)
    readonly property bool isSearchHit: msgRow.searchFocusId !== "" && msgId === msgRow.searchFocusId
    readonly property bool translatableBody: !msgRow.isRecalled && TextUtils.trimmed(msgRow.text) !== ""
                                             && (msgRow.messageType === "text" || msgRow.messageType === "image"
                                                 || msgRow.messageType === "video" || msgRow.messageType === "link")
    readonly property string translationState: ZaloClient.translator.revision >= 0 && msgRow.translatableBody
                                              ? ZaloClient.translator.stateOf(msgRow.msgId) : ""
    readonly property bool resendShown: msgRow.showStatus && msgRow.status === "failed" && msgRow.isMine
                                        && msgRow.messageType === "text" && msgRow.text !== "" && !msgRow.groupSeen
    readonly property bool groupSeen: ZaloClient.currentConversationIsGroup && msgRow.seenUids.length > 0
    readonly property bool quickReactShown: !msgRow.scrolling && msgRow.canReact && ZaloClient.isLoggedIn
                                            && (rowHover.hovered || msgRow.quickReactBarOpen)
    readonly property bool actionBarShown: !msgRow.scrolling && (rowHover.hovered || msgRow.touchActionsShown) && msgRow.actionsAllowed
    property bool drawingAllowed: true

    function statusLabel(): string {
        if (msgRow.status === "sending") return I18n.t("Đang gửi", "Sending");
        if (msgRow.status === "seen") return I18n.t("Đã xem", "Seen");
        if (msgRow.status === "failed") return I18n.t("Gửi lỗi", "Failed");
        return I18n.t("Đã gửi", "Sent");
    }

    drawn: msgRow.drawingAllowed && msgRow.isBubble && !msgRow.inMediaRun && !msgRow.hasMedia && !msgRow.isPhoto && !msgRow.hasCard
           && msgRow.cardKind === ChatMessageRow.CardNone && !msgRow.bubbleless && !msgRow.unreadMarker && !msgRow.longBody
           && (msgRow.text !== "" || msgRow.isRecalled) && extraView.urgency <= 0 && extraView.sharedMsgId === ""
           && msgRow.translationState === "" && !ZaloClient.settings.antiPeeking
    authorRight: msgRow.bubbleRight
    recallText: extraView.recall === "delete" ? I18n.t("Tin nhắn đã bị xóa", "Message deleted")
                : extraView.recall === "undo" ? I18n.t("Tin nhắn đã thu hồi", "Message recalled") : msgRow.displayText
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
                : (msgRow.resendShown ? msgRow.statusLabel() + " " + I18n.t("Gửi lại", "Resend") : msgRow.statusLabel())
    statusColor: msgRow.status === "failed" ? Theme.badgeRed
                 : (msgRow.status === "seen" ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
    footerHosted: (msgRow.lastInGroup || msgRow.showStatus) && (msgRow.seenCount > 0 || msgRow.resendShown)
    searchHit: msgRow.isSearchHit
    shiftX: msgRow.swipeOffset
    shiftY: msgRow.sendRise
    contentOpacity: msgRow.sendOpacity
    onAuthorClicked: { if (msgRow.senderId !== "") ZaloClient.viewProfile(msgRow.senderId); }
    onQuoteClicked: msgRow.jumpToMessageRequested(msgRow.quoteMsgId, ZaloClient.quoteFallbackId(msgRow.msgId, msgRow.quoteMsgId))
    onLinkClicked: function(link: string): void { msgRow.openLink(link); }
    onMenuClicked: function(x: real, y: real): void { msgRow.openMessageMenuRequested(msgRow, msgRow.menuInfo(), x, y); }
    Accessible.role: Accessible.StaticText
    Accessible.ignored: !msgRow.drawn
    Accessible.name: msgRow.isRecalled ? msgRow.recallText : msgRow.text

    function openLink(link: string): void {
        if (TextUtils.startsWith(link, "zalos-mention:")) {
            const uid = TextUtils.substring(link, 14, link.length);
            if (uid !== "-1") ZaloClient.viewProfile(uid);
        } else {
            ZaloClient.scanAndOpenUrl(link);
        }
    }
    function menuInfo(): var {
        return { id: msgRow.msgId, text: msgRow.text, isMine: msgRow.isMine,
                                       messageType: msgRow.messageType,
                                       url: msgRow.href !== "" ? msgRow.href : msgRow.mediaUrl };
    }

    HoverHandler { id: rowHover }

    TapHandler {
        acceptedDevices: PointerDevice.TouchScreen
        enabled: msgRow.actionsAllowed && !msgRow.selectionMode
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
        id: textTap
        enabled: msgRow.drawn && !msgRow.isRecalled
        acceptedButtons: Qt.LeftButton
        grabPermissions: PointerHandler.TakeOverForbidden
        onDoubleTapped: function(point: eventPoint): void {
            if (msgRow.isSelectableAt(point.position.x, point.position.y)) msgRow.selectingText = true;
        }
        onLongPressed: {
            if (msgRow.isSelectableAt(textTap.point.position.x, textTap.point.position.y)) msgRow.selectingText = true;
        }
    }

    DragHandler {
        id: swipeReplyHandler
        acceptedDevices: PointerDevice.TouchScreen
        enabled: msgRow.actionsAllowed && !msgRow.selectionMode && !msgRow.isRecalled && msgRow.canReply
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

    Loader {
        active: msgRow.flashing || (msgRow.selectionMode && msgRow.selected)
        anchors.fill: parent
        anchors.bottomMargin: msgRow.rowGap
        z: -1
        sourceComponent: Item {
            Rectangle {
                anchors.fill: parent
                visible: msgRow.selectionMode && msgRow.selected
                color: ThemeManager.selectedColor
            }
            Rectangle {
                id: flashRect
                objectName: "messageFlash"
                anchors.fill: parent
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
    }

    Loader {
        active: msgRow.swipeOffset > 0 || msgRow.sendEntering || msgRow.selectionMode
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
            MouseArea {
                id: selectionArea
                objectName: "selectionOverlay"
                anchors.fill: parent
                visible: msgRow.selectionMode && msgRow.hasMenu && (!msgRow.isLocal || msgRow.isCall)
                cursorShape: Qt.PointingHandCursor
                onClicked: msgRow.selectionToggled(msgRow.msgId)
                Rectangle {
                    anchors.right: selectionArea.right
                    anchors.rightMargin: Theme.dp(4)
                    anchors.verticalCenter: selectionArea.verticalCenter
                    width: Theme.dp(18)
                    height: Theme.dp(18)
                    radius: Theme.dp(9)
                    color: msgRow.selected ? Theme.zaloBlue : ThemeManager.surfaceColor
                    border.color: msgRow.selected ? Theme.zaloBlue : ThemeManager.borderColor
                    border.width: 1
                    ZIcon { anchors.centerIn: parent; visible: msgRow.selected; name: "check"; size: 12; color: "#FFFFFF" }
                }
            }
        }
    }

    Loader {
        id: partsLoader
        active: !msgRow.drawn && !msgRow.inMediaRun
        width: msgRow.width
        sourceComponent: ColumnLayout {
            id: rowCol
            spacing: 4

            Loader {
                active: msgRow.dateSeparator || msgRow.unreadMarker
                visible: active
                Layout.fillWidth: true
                sourceComponent: ColumnLayout {
                    spacing: 4

                    Loader {
                        active: msgRow.dateSeparator
                        visible: active
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        sourceComponent: Item {
                            id: datePill
                            implicitHeight: Theme.dp(30)
                            Rectangle {
                                anchors.centerIn: parent
                                width: dateText.implicitWidth + 20
                                height: Theme.dp(22)
                                radius: Theme.dp(10)
                                color: Theme.timestampPill
                                ZText {
                                    id: dateText
                                    anchors.centerIn: parent
                                    text: TextUtils.dateLabel(msgRow.ts, I18n.currentLanguage === "en")
                                    color: "#FFFFFF"
                                    font.pixelSize: Theme.fontSmall
                                }
                            }
                        }
                    }

                    Loader {
                        active: msgRow.unreadMarker
                        visible: active
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        sourceComponent: ChatUnreadBar {
                        }
                    }
                }
            }

            Loader {
                active: !msgRow.isBubble && !(msgRow.isPoll && msgRow.isRecalled)
                visible: active
                Layout.fillWidth: true
                sourceComponent: ColumnLayout {
                    spacing: 0

                    Loader {
                        active: msgRow.isSystem
                        visible: active
                        Layout.fillWidth: true
                        sourceComponent: ColumnLayout {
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
                                    enabled: msgRow.isSystem && extraView.hasReminderEvent
                                    hoverEnabled: true
                                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                    onClicked: {
                                        ZaloClient.ui.showConversationInfo = true;
                                        if (extraView.reminderEventId !== "") ZaloClient.reminderBoard.openDetail(extraView.reminderEventId);
                                    }
                                }
                            }

                            ZText {
                                opacity: rowHover.hovered ? 1 : 0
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
                                readonly property int waveCount: extraView.waveCount
                                readonly property int waveNameCount: extraView.waveNameCount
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
                                    ZaloClient.sendMessageWithMentions(extraView.waveText(), extraView.waveMentions());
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

                    Loader {
                        active: msgRow.isEcard
                        visible: active
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 4
                        Layout.bottomMargin: 4
                        sourceComponent: ChatEcardCard {
                            extra: extraView
                            msgId: msgRow.msgId
                            senderAvatar: msgRow.senderAvatar
                            senderName: msgRow.senderName
                            text: msgRow.text
                            listWidth: msgRow.listWidth
                            linkifiedDesc: msgRow.linkifiedDesc
                        }
                    }

                    Loader {
                        active: msgRow.isPoll
                        visible: active
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        Layout.bottomMargin: 6
                        sourceComponent: ChatPollBlock {
                            isMine: msgRow.isMine
                            senderName: msgRow.senderName
                            pollData: msgRow.pollData
                            extra: extraView
                            showCard: msgRow.pollCard
                            question: msgRow.text
                            availableWidth: msgRow.listWidth
                        }
                    }
                }
            }

            Loader {
                id: bubbleLoader
                active: msgRow.isBubble && !msgRow.inMediaRun
                visible: active
                Layout.fillWidth: true
                sourceComponent: Item {
                    id: bubbleBox
                    readonly property real contentEdge: Math.max(
                        bubbleRect.visible ? bubbleRect.x + bubbleRect.width : 0,
                        mediaLoader.visible ? mediaLoader.x + mediaLoader.width : 0)
                    readonly property real contentLeft: Math.min(
                        bubbleRect.visible ? bubbleRect.x : 1e6,
                        mediaLoader.visible ? mediaLoader.x : 1e6)
                    implicitHeight: bubbleRow.implicitHeight

                    RowLayout {
                        id: bubbleRow
                        width: bubbleBox.width
                        opacity: msgRow.sendOpacity
                        spacing: 8
                        transform: Translate { x: msgRow.swipeOffset; y: msgRow.sendRise }

                        Item { visible: msgRow.bubbleRight; Layout.fillWidth: true }

                        Loader {
                            visible: !msgRow.bubbleRight
                            Layout.leftMargin: Theme.dp(16)
                            Layout.alignment: Qt.AlignTop
                            Layout.preferredWidth: Theme.dp(32)
                            Layout.preferredHeight: Theme.dp(32)
                            active: msgRow.firstInGroup && !msgRow.bubbleRight
                            sourceComponent: Item {
                                ZAvatar {
                                    anchors.fill: parent
                                    size: 32
                                    avatarUrl: msgRow.mine ? ZaloClient.currentUserAvatar
                                               : ((msgRow.senderAvatar !== "")
                                                  ? msgRow.senderAvatar
                                                  : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationAvatar))
                                    name: msgRow.mine ? ZaloClient.currentUserName
                                          : ((msgRow.senderName !== "") ? msgRow.senderName
                                             : (ZaloClient.currentConversationIsGroup ? "" : ZaloClient.currentConversationName))
                                    showStatusDot: false
                                }
                                MouseArea {
                                    visible: msgRow.senderId !== ""
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ZaloClient.viewProfile(msgRow.senderId)
                                }
                            }
                        }

                        ColumnLayout {
                            id: contentCol
                            Layout.maximumWidth: msgRow.maxBubble
                            Layout.rightMargin: msgRow.mine ? 24 : 0
                            opacity: (ZaloClient.settings.antiPeeking && !rowHover.hovered) ? 0.08 : 1.0
                            Behavior on opacity { NumberAnimation { duration: 150 } }
                            spacing: 0

                            Loader {
                                active: extraView.urgency > 0 || extraView.sharedMsgId !== ""
                                visible: active
                                Layout.fillWidth: true
                                sourceComponent: ColumnLayout {
                                    spacing: 0

                                    Loader {
                                        active: extraView.sharedMsgId !== "" && !msgRow.isRecalled
                                        visible: active
                                        sourceComponent: Item {
                                            id: shareHeader
                                            objectName: "sharedFromHeader"
                                            width: contentCol.width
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
                                                        avatarUrl: extraView.sharedAvatar
                                                        name: extraView.sharedName
                                                        showStatusDot: false
                                                    }
                                                    MouseArea {
                                                        anchors.fill: shareAvatarBox
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: ZaloClient.openMessageFromSearch(extraView.sharedConvId, extraView.sharedMsgId)
                                                    }
                                                }
                                                ZText {
                                                    width: Math.min(implicitWidth, shareHeader.width - Theme.dp(40))
                                                    text: I18n.t("Đã chia sẻ từ ", "Shared from ") + extraView.sharedConvName
                                                    font.pixelSize: Theme.fontCaption
                                                    color: ThemeManager.secondaryTextColor
                                                    elide: Text.ElideRight
                                                }
                                            }
                                        }
                                    }

                                    Loader {
                                        active: extraView.urgency > 0
                                        visible: active
                                        Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                                        Layout.bottomMargin: 4
                                        sourceComponent: Rectangle {
                                            id: urgencyBadge
                                            objectName: "urgencyLabel"
                                            readonly property int urgency: extraView.urgency
                                            implicitWidth: urgencyText.implicitWidth + 12
                                            implicitHeight: 18
                                            radius: 9
                                            color: urgencyBadge.urgency === 2 ? Theme.badgeRed : Theme.warningColor
                                            ZText {
                                                id: urgencyText
                                                anchors.centerIn: parent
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
                                id: senderNameLoader
                                active: !msgRow.mine && ZaloClient.currentConversationIsGroup && msgRow.firstInGroup
                                        && (msgRow.senderName !== "" || (msgRow.senderId !== "" && msgRow.senderId !== "system"))
                                visible: active
                                Layout.bottomMargin: 4
                                Layout.maximumWidth: Math.max(Theme.dp(120), msgRow.width * 0.7)
                                sourceComponent: ZText {
                                    text: msgRow.senderName !== "" ? msgRow.senderName : I18n.t("Người dùng Zalo", "Zalo user")
                                    elide: Text.ElideRight
                                    font.pixelSize: Theme.fontSmall
                                    color: senderNameMouse.containsMouse ? Theme.zaloBlue : ThemeManager.secondaryTextColor

                                    MouseArea {
                                        id: senderNameMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: { if (msgRow.senderId !== "") ZaloClient.viewProfile(msgRow.senderId); }
                                    }
                                }
                            }

                            Loader {
                                id: mediaLoader
                                active: msgRow.hasMedia
                                visible: active
                                Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                                sourceComponent: Loader {
                                    sourceComponent: msgRow.runHead ? runComponent : (msgRow.isSticker ? stickerComponent : photoComponent)

                                    Component {
                                        id: photoComponent
                                        ChatPhotoBubble {
                                            extra: extraView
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
                                                anchors.fill: parent
                                                info: extraView.stickerInfo
                                                fallbackUrl: msgRow.mediaUrl
                                                playing: msgRow.visible && msgRow.inViewport
                                            }
                                            Rectangle {
                                                anchors.fill: parent
                                                visible: stickerImage.status !== Image.Ready
                                                radius: 12
                                                color: Theme.mediaPlaceholder
                                                Column {
                                                    id: stickerFallbackCol
                                                    anchors.centerIn: parent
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
                                                anchors.fill: parent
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
                                        ChatMediaRunGrid {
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
                                    }
                                }
                            }

                            Rectangle {
                                id: bubbleRect
                                visible: !msgRow.bubbleless
                                implicitWidth: msgRow.isPhoto ? mediaLoader.implicitWidth
                                                              : Math.min(bubbleInner.implicitWidth + (msgRow.contactBubbleless ? 0 : (msgRow.isJumboEmoji ? Theme.dp(8) : Theme.dp(24))), msgRow.maxBubble)
                                implicitHeight: bubbleInner.implicitHeight + (msgRow.contactBubbleless ? 0 : (msgRow.isPhoto ? Theme.dp(17) : (msgRow.isJumboEmoji ? Theme.dp(4) : Theme.dp(16))))
                                Layout.preferredWidth: implicitWidth
                                Layout.preferredHeight: implicitHeight
                                Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                                radius: Theme.dp(8)
                                topLeftRadius: msgRow.isPhoto ? 0 : Theme.dp(8)
                                topRightRadius: msgRow.isPhoto ? 0 : Theme.dp(8)
                                color: (msgRow.isJumboEmoji || msgRow.contactBubbleless) ? "transparent" : (msgRow.mine ? ThemeManager.chatBubbleMine : ThemeManager.chatBubbleTheir)
                                border.color: msgRow.isSearchHit ? Theme.zaloBlue : "transparent"
                                border.width: msgRow.isSearchHit ? 2 : 0

                                MouseArea {
                                    anchors.fill: parent
                                    acceptedButtons: Qt.RightButton
                                    onClicked: function(mouse: MouseEvent): void {
                                        if (!msgRow.isRecalled) msgRow.openMessageMenuRequested(bubbleRect, msgRow.menuInfo(), mouse.x, mouse.y);
                                    }
                                }

                                ColumnLayout {
                                    id: bubbleInner
                                    x: msgRow.contactBubbleless ? 0 : (msgRow.isJumboEmoji ? Theme.dp(4) : Theme.dp(12))
                                    y: msgRow.contactBubbleless ? 0 : (msgRow.isPhoto ? Theme.dp(7) : (msgRow.isJumboEmoji ? Theme.dp(2) : Theme.dp(8)))
                                    width: bubbleRect.width - (msgRow.contactBubbleless ? 0 : (msgRow.isJumboEmoji ? Theme.dp(8) : Theme.dp(24)))
                                    spacing: Theme.dp(4)

                                    Loader {
                                        active: msgRow.quoteMsgId !== "" || msgRow.quoteText !== ""
                                        visible: active
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: Math.min(160, msgRow.isPhoto ? Math.max(0, bubbleRect.width - Theme.dp(24)) : msgRow.innerMax)
                                        Layout.maximumWidth: msgRow.innerMax
                                        sourceComponent: Rectangle {
                                            id: quoteCard
                                            implicitHeight: quoteCol.implicitHeight + 10
                                            implicitWidth: Math.min(quoteCol.implicitWidth + 18, msgRow.innerMax)
                                            radius: 4
                                            color: quoteMouse.containsMouse ? ThemeManager.selectedColor : ThemeManager.hoverColor
                                            Rectangle { width: 3; height: quoteCard.height; radius: 1.5; color: Theme.zaloBlue }
                                            ColumnLayout {
                                                id: quoteCol
                                                anchors.fill: parent
                                                anchors.leftMargin: 10
                                                anchors.rightMargin: 8
                                                anchors.topMargin: 5
                                                anchors.bottomMargin: 5
                                                spacing: 1
                                                ZText {
                                                    Layout.fillWidth: true
                                                    text: msgRow.quoteSender
                                                    elide: Text.ElideRight
                                                    font.pixelSize: Theme.fontSmall
                                                    font.weight: Font.DemiBold
                                                }
                                                ZText {
                                                    Layout.fillWidth: true
                                                    text: msgRow.quoteDisplayText
                                                    elide: Text.ElideRight
                                                    maximumLineCount: 2
                                                    wrapMode: Text.Wrap
                                                    font.pixelSize: Theme.fontSmall
                                                    color: ThemeManager.secondaryTextColor
                                                }
                                            }
                                            MouseArea {
                                                id: quoteMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: { if (msgRow.quoteMsgId !== "") msgRow.jumpToMessageRequested(msgRow.quoteMsgId, ZaloClient.quoteFallbackId(msgRow.msgId, msgRow.quoteMsgId)); }
                                            }
                                        }
                                    }

                                    Loader {
                                        id: cardLoader
                                        active: msgRow.cardShown
                                        visible: active
                                        Layout.preferredWidth: {
                                            switch (msgRow.cardKind) {
                                            case ChatMessageRow.CardContact: return Math.min(Theme.dp(280), msgRow.innerMax);
                                            case ChatMessageRow.CardLink: return Math.min(Theme.dp(320), msgRow.innerMax);
                                            case ChatMessageRow.CardBank: return Math.min(msgRow.innerMax, Math.max(Theme.dp(300), cardLoader.implicitWidth));
                                            case ChatMessageRow.CardLocation: return Math.min(Theme.dp(300), msgRow.innerMax);
                                            default: return -1;
                                            }
                                        }
                                        Layout.maximumWidth: msgRow.isCall ? msgRow.innerMax : -1
                                        sourceComponent: Loader {
                                            sourceComponent: {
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

                                            Component {
                                                id: fileCardComponent
                                                ChatFileCard {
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
                                                    extra: extraView
                                                    mediaUrl: msgRow.mediaUrl
                                                    text: msgRow.text
                                                }
                                            }

                                            Component {
                                                id: linkCardComponent
                                                ChatLinkCard {
                                                    extra: extraView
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
                                                    extra: extraView
                                                    isBankCard: msgRow.cardKind === ChatMessageRow.CardBank
                                                    text: msgRow.text
                                                }
                                            }

                                            Component {
                                                id: locationCardComponent
                                                ChatLocationCard {
                                                    extra: extraView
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
                                                    extra: extraView
                                                    href: msgRow.href
                                                    isVoice: msgRow.cardKind === ChatMessageRow.CardVoice
                                                    msgId: msgRow.msgId
                                                }
                                            }

                                            Component {
                                                id: callCardComponent
                                                ChatCallCard {
                                                    extra: extraView
                                                    isCall: msgRow.isCall
                                                    text: msgRow.text
                                                    time: msgRow.time
                                                }
                                            }
                                        }
                                    }

                                    Text {
                                        id: msgText
                                        visible: (!msgRow.hasCard && msgRow.text !== "") || msgRow.isRecalled
                                        opacity: (selectLoader.active && selectLoader.status === Loader.Ready) ? 0 : 1
                                        Layout.maximumWidth: msgRow.isPhoto ? Math.max(0, bubbleRect.width - Theme.dp(24)) : msgRow.innerMax
                                        Layout.fillWidth: msgRow.isPhoto
                                        textFormat: (!msgRow.isRecalled && msgRow.hasRichMarkup) ? Text.RichText : Text.PlainText
                                        linkColor: Theme.linkColor
                                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                        text: !msgText.visible ? ""
                                              : (msgRow.isRecalled ? msgRow.recallText
                                                 : (msgRow.hasRichMarkup ? (Theme.linkStyle + msgRow.richText) : msgRow.text))
                                        font.family: Theme.fontFamily
                                        font.pixelSize: (!msgRow.isRecalled && msgRow.isJumboEmoji) ? msgRow.jumboEmojiSize : Theme.fontBodyLarge
                                        font.italic: msgRow.isRecalled
                                        color: msgRow.isRecalled ? ThemeManager.secondaryTextColor : ThemeManager.textColor
                                        onLinkActivated: function(link: string): void { msgRow.openLink(link); }
                                        HoverHandler { cursorShape: msgText.hoveredLink !== "" ? Qt.PointingHandCursor : (msgRow.isRecalled ? Qt.ArrowCursor : Qt.IBeamCursor) }
                                        TapHandler {
                                            acceptedButtons: Qt.LeftButton
                                            grabPermissions: PointerHandler.TakeOverForbidden
                                            onDoubleTapped: {
                                                if (!msgRow.isRecalled && msgText.hoveredLink === "") msgRow.selectingText = true;
                                            }
                                            onLongPressed: {
                                                if (!msgRow.isRecalled && msgText.hoveredLink === "") msgRow.selectingText = true;
                                            }
                                        }
                                    }

                                    Loader {
                                        active: msgRow.translationState !== "" && (msgText.visible || msgRow.hasCard)
                                        visible: active
                                        Layout.fillWidth: true
                                        Layout.maximumWidth: msgRow.innerMax
                                        sourceComponent: ChatTranslationBlock {
                                            msgId: msgRow.msgId
                                            sourceText: msgRow.text
                                            translationState: msgRow.translationState
                                            maxWidth: msgRow.innerMax
                                        }
                                    }
                                }

                                Loader {
                                    id: selectLoader
                                    active: msgRow.selectingText && msgText.visible && !msgRow.isRecalled
                                    visible: selectLoader.active
                                    x: bubbleInner.x + msgText.x
                                    y: bubbleInner.y + msgText.y
                                    width: msgText.width
                                    height: msgText.height
                                    sourceComponent: selectEditComponent
                                }
                            }

                            Loader {
                                active: msgRow.reaction !== "" || msgRow.quickReactShown
                                visible: active
                                Layout.fillWidth: true
                                z: 2
                                sourceComponent: ChatMessageReactions {
                                    contentEdge: bubbleBox.contentEdge
                                    reaction: msgRow.reaction
                                    msgId: msgRow.msgId
                                    quickShown: msgRow.quickReactShown
                                    onDetailsRequested: function(anchor: Item): void { msgRow.openReactionDetailsRequested(msgRow.msgId, anchor); }
                                    onBarOpenChanged: function(open: bool): void { msgRow.quickReactBarOpen = open; }
                                }
                            }

                            Loader {
                                active: msgRow.lastInGroup || msgRow.showStatus
                                visible: active
                                Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                                Layout.topMargin: 4
                                sourceComponent: statusRowComponent
                            }
                        }

                        Item { visible: !msgRow.bubbleRight; Layout.fillWidth: true }
                    }

                    Loader {
                        active: msgRow.actionBarShown
                        visible: active
                        y: (senderNameLoader.active ? senderNameLoader.height + 4 : 0) + 2
                        x: Math.max(8, Math.min(msgRow.width - width - 8,
                                                msgRow.bubbleRight ? contentCol.x + Math.min(bubbleBox.contentLeft, contentCol.width) - width - 8
                                                            : contentCol.x + Math.max(bubbleBox.contentEdge, 0) + 8))
                        sourceComponent: actionBarComponent
                    }
                }
            }
        }
    }

    Loader {
        active: msgRow.drawn && (msgRow.footerHosted || msgRow.timeHovered || msgRow.reaction !== "" || msgRow.quickReactShown
                                 || msgRow.actionBarShown || msgRow.selectingText)
        anchors.fill: parent
        sourceComponent: Item {
            Loader {
                active: msgRow.footerHosted
                x: msgRow.footerBox.x + msgRow.shiftX
                y: msgRow.footerBox.y + msgRow.shiftY
                sourceComponent: statusRowComponent
            }
            Loader {
                active: msgRow.timeHovered
                x: msgRow.footerBox.x
                y: msgRow.footerBox.y
                width: msgRow.timeWidth
                height: msgRow.footerBox.height
                sourceComponent: ZTip {
                    shown: true
                    openDelay: 300
                    text: msgRow.fullTimestamp(msgRow.ts, msgRow.time)
                }
            }
            Loader {
                active: msgRow.reaction !== "" || msgRow.quickReactShown
                x: msgRow.bubbleRight ? 0 : msgRow.bubbleBox.x
                y: msgRow.bubbleBox.y + msgRow.bubbleBox.height
                z: 2
                sourceComponent: ChatMessageReactions {
                    contentEdge: msgRow.bubbleRight ? msgRow.bubbleBox.x + msgRow.bubbleBox.width : msgRow.bubbleBox.width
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
                                        msgRow.bubbleRight ? msgRow.bubbleBox.x - width - 8 : msgRow.bubbleBox.x + msgRow.bubbleBox.width + 8))
                sourceComponent: actionBarComponent
            }
            Loader {
                active: msgRow.selectingText && !msgRow.isRecalled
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
            time: msgRow.time
            ts: msgRow.ts
            seenUids: msgRow.seenUids
            seenAvatars: msgRow.seenAvatars
            statusLabel: msgRow.statusLabel()
            onSeenDetailsRequested: function(uids: var): void { msgRow.openSeenDetailsRequested(uids); }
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
            Component.onCompleted: selectEdit.forceActiveFocus()
            onActiveFocusChanged: {
                if (!selectEdit.activeFocus) msgRow.selectingText = false;
            }
            onLinkActivated: function(link: string): void { msgRow.openLink(link); }
            HoverHandler { cursorShape: selectEdit.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
        }
    }

    MediaRunView {
        id: runView
        source: msgRow.mediaRun
    }
}
