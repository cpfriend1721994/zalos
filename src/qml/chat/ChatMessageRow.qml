pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {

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

    function fullTimestamp(ts: real, fallback: string): string {
        if (ts && ts >= 946684800000) return TextUtils.formatLocalTime(ts, "HH:mm:ss dd/MM/yyyy");
        return fallback || "";
    }

    function statusLabel(status: string): string {
        if (status === "sending") return I18n.t("Đang gửi", "Sending");
        if (status === "seen") return I18n.t("Đã xem", "Seen");
        if (status === "failed") return I18n.t("Gửi lỗi", "Failed");
        return I18n.t("Đã gửi", "Sent");
    }

    id: msgRow
    objectName: "messageRow"
    width: msgRow.listWidth
    visible: !msgRow.inMediaRun
    readonly property real rowGap: Theme.dp(14)
    height: msgRow.inMediaRun ? 0 : rowCol.implicitHeight + (msgRow.lastInGroup ? Theme.dp(10) : Theme.dp(2)) + msgRow.rowGap
    property real viewportY: 0
    property real viewportHeight: 0
    readonly property bool hasAnimatedMedia: extraView.hasAnimatedUrl
    readonly property bool inViewport: {
        if (!msgRow.isSticker && !msgRow.runHead && !msgRow.hasAnimatedMedia
                && !(msgRow.isMine && ZaloClient.currentUnreadReactionCount > 0)) return true;
        if (msgRow.viewportHeight > 0) {
            return msgRow.y + msgRow.height >= msgRow.viewportY - 120
                && msgRow.y <= msgRow.viewportY + msgRow.viewportHeight + 120;
        }
        const lv = msgRow.ListView.view;
        return !lv || (msgRow.y + msgRow.height >= lv.contentY && msgRow.y <= lv.contentY + lv.height);
    }
    readonly property bool unseenReactionShown: msgRow.isMine && ZaloClient.currentUnreadReactionCount > 0
                                               && ZaloClient.hasUnreadReaction(msgRow.msgId)
                                               && msgRow.visible && msgRow.inViewport && msgRow.Window.active
    onUnseenReactionShownChanged: {
        if (msgRow.unseenReactionShown) {
            reactionSeenTimer.pendingMsgId = msgRow.msgId;
            reactionSeenTimer.restart();
        }
    }
    Timer {
        id: reactionSeenTimer
        property string pendingMsgId: ""
        interval: 0
        onTriggered: ZaloClient.markReactionsSeen(reactionSeenTimer.pendingMsgId)
    }
    MessageExtraView {
        id: extraView
        source: msgRow.extra
        fallbackStickers: ZaloClient.stickers.birthdayStickers
    }
    MediaRunView {
        id: runView
        source: msgRow.mediaRun
    }

    required property string messageType
    required property bool isMine
    required property string text
    required property string quoteText
    required property string msgId
    required property string href
    required property string mediaUrl
    required property var mediaRun
    required property bool dateSeparator
    required property bool firstInGroup
    required property bool inMediaRun
    required property bool isRecalled
    required property bool lastInGroup
    required property bool showStatus
    required property bool unreadMarker
    required property string quoteMsgId
    required property string quoteSender
    required property string reaction
    required property string richText
    required property int jumboEmojiSize
    required property string senderAvatar
    required property string senderId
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

    property bool reusing: false
    property bool quickReactBarOpen: false
    property string touchActionMsgId: ""
    readonly property bool isLocal: TextUtils.startsWith(msgRow.msgId, "local-")
    readonly property bool actionsAllowed: msgRow.hasMenu && !msgRow.isSystem && (!msgRow.isLocal || msgRow.isCall)
    readonly property bool touchActionsShown: msgRow.actionsAllowed && msgRow.touchActionMsgId !== ""
                                              && msgRow.touchActionMsgId === msgRow.msgId
    readonly property real swipeReplyDistance: Theme.dp(64)
    readonly property real swipeMaxDistance: Theme.dp(88)
    property real swipeOffset: 0
    ListView.onPooled: {
        msgRow.reusing = true;
        msgRow.quickReactBarOpen = false;
        msgRow.swipeOffset = 0;
    }
    ListView.onReused: {
        msgRow.reusing = false;
        msgText.deselect();
        flashRect.opacity = 0;
        if (flashRect.flashing) flashBlink.restart();
    }

    readonly property bool mine: isMine
    readonly property bool bubbleRight: ZaloClient.ownMessageSide === "right" && msgRow.mine
    readonly property bool isPhoto: messageType === "image" || messageType === "video"
    readonly property bool isSticker: messageType === "sticker"
    readonly property bool runHead: runView.count > 1
    readonly property bool isFile: messageType === "file"
    readonly property bool isSystem: messageType === "system"
    readonly property bool isEcard: messageType === "ecard"
    readonly property bool isLink: messageType === "link"
    readonly property bool isVoice: messageType === "voice"
    readonly property bool isCall: messageType === "call"
    readonly property bool isPoll: messageType === "poll"
    readonly property bool isContactCard: messageType === "card"
    readonly property bool isLocation: messageType === "location"
    readonly property bool isBankCard: messageType === "bankcard"
    readonly property bool hasCard: isFile || isLink || isVoice || isCall || isContactCard || isLocation
                                    || isBankCard
    readonly property bool bubbleless: (isPhoto && text === "" && quoteText === "") || isSticker
    readonly property bool contactBubbleless: isContactCard && !isRecalled
    readonly property bool isJumboEmoji: jumboEmojiSize > 0 && !hasCard && !isRecalled && quoteMsgId === "" && quoteText === ""
    readonly property real maxBubble: Math.min(Theme.dp(560), Math.max(Theme.dp(120), msgRow.listWidth - Theme.dp(72)), Math.max(msgRow.listWidth * 0.7, Math.min(msgRow.listWidth - Theme.dp(112), Theme.dp(420))))
    readonly property bool isSearchHit: msgRow.searchFocusId !== "" && msgId === msgRow.searchFocusId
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
            const p = bubbleRect.mapFromItem(msgRow, point.position);
            msgRow.touchActionRequested("");
            msgRow.openMessageMenuRequested(bubbleRect, msgRow.menuInfo(), p.x, p.y);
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
            if (swipeReplyHandler.active) return;
            const triggered = msgRow.swipeOffset >= msgRow.swipeReplyDistance;
            msgRow.swipeOffset = 0;
            if (triggered) {
                ZaloClient.setReplyTarget(msgRow.msgId);
                msgRow.focusComposerRequested();
            }
        }
    }

    ZIcon {
        id: swipeReplyIcon
        x: Theme.dp(12)
        y: bubbleRow.y + bubbleRow.height / 2 - height / 2
        visible: msgRow.swipeOffset > 0
        opacity: Math.min(1, msgRow.swipeOffset / msgRow.swipeReplyDistance)
        name: "reply"
        size: 18
        color: Theme.zaloBlue
    }

    Rectangle {
        anchors.fill: parent
        anchors.bottomMargin: msgRow.rowGap
        z: -1
        visible: msgRow.selectionMode && msgRow.selected
        color: ThemeManager.selectedColor
    }

    MouseArea {
        id: selectionArea
        objectName: "selectionOverlay"
        anchors.fill: parent
        z: 50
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

    Rectangle {
        id: flashRect
        objectName: "messageFlash"
        readonly property bool flashing: msgRow.flashMsgId !== "" && msgRow.msgId === msgRow.flashMsgId
        anchors.fill: parent
        anchors.bottomMargin: msgRow.rowGap
        z: -1
        radius: 6
        color: Theme.zaloBlueLight
        opacity: 0
        onFlashingChanged: if (flashRect.flashing && !msgRow.reusing) flashBlink.restart()
        Component.onCompleted: if (flashRect.flashing) flashBlink.restart()
        SequentialAnimation {
            id: flashBlink
            NumberAnimation { target: flashRect; property: "opacity"; to: 0.75; duration: 180; easing.type: Easing.OutQuad }
            PauseAnimation { duration: 180 }
            NumberAnimation { target: flashRect; property: "opacity"; to: 0; duration: 420; easing.type: Easing.InQuad }
        }
    }

    ColumnLayout {
        id: rowCol
        width: msgRow.width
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

        Loader {
            active: msgRow.isSystem
            visible: active
            Layout.fillWidth: true
            sourceComponent: ColumnLayout {
                spacing: 4

                Text {
                    id: systemNoticeText
                    Layout.fillWidth: true
                    Layout.leftMargin: 40
                    Layout.rightMargin: 40
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: systemLinkMouse.enabled ? msgRow.text : ZaloClient.linkifyText(msgRow.text)
                    textFormat: systemLinkMouse.enabled ? Text.PlainText : Text.StyledText
                    linkColor: Theme.linkColor
                    onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                    HoverHandler { cursorShape: systemNoticeText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    font.underline: systemLinkMouse.enabled && systemLinkMouse.containsMouse
                    color: systemLinkMouse.enabled ? Theme.linkColor : ThemeManager.secondaryTextColor

                    MouseArea {
                        id: systemLinkMouse
                        anchors.fill: parent
                        enabled: msgRow.isSystem && extraView.hasReminderEvent
                        hoverEnabled: true
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: ZaloClient.ui.showConversationInfo = true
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
            sourceComponent: Rectangle {
                id: ecardCard
                readonly property bool suggest: extraView.suggestStickers
                readonly property var stickers: extraView.stickers
                readonly property int stickerCount: extraView.stickerCount
                readonly property string desc: extraView.desc
                implicitWidth: Math.min(340, msgRow.listWidth - 48)
                implicitHeight: ecardCol.implicitHeight + 24
                radius: 12
                color: ThemeManager.surfaceColor
                border.color: ThemeManager.borderColor
                border.width: 1
                function prefetch(): void {
                    if (ecardCard.suggest) ZaloClient.stickers.loadBirthdayStickers();
                    else if (ecardCard.stickerCount > 0) ZaloClient.prefetchStickers(ecardCard.stickers);
                }
                readonly property string cardMsgId: msgRow.msgId
                Component.onCompleted: ecardCard.prefetch()
                onCardMsgIdChanged: ecardCard.prefetch()
                onSuggestChanged: ecardCard.prefetch()
                onStickersChanged: if (!ecardCard.suggest && ecardCard.stickerCount > 0) ZaloClient.prefetchStickers(ecardCard.stickers)

                ColumnLayout {
                    id: ecardCol
                    anchors.left: ecardCard.left
                    anchors.right: ecardCard.right
                    anchors.top: ecardCard.top
                    anchors.margins: 12
                    spacing: 8

                    ZAvatar {
                        Layout.alignment: Qt.AlignHCenter
                        size: 56
                        avatarUrl: msgRow.senderAvatar
                        name: msgRow.senderName
                        showStatusDot: false
                    }

                    ZText {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: msgRow.text
                        font.pixelSize: Theme.fontBodyLarge
                        font.weight: Font.DemiBold
                    }

                    Text {
                        id: ecardDescText
                        visible: ecardCard.desc !== ""
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        text: ZaloClient.linkifyText(ecardCard.desc)
                        textFormat: Text.StyledText
                        linkColor: Theme.linkColor
                        onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                        HoverHandler { cursorShape: ecardDescText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }

                    ListView {
                        id: ecardStickers
                        visible: ecardCard.stickerCount > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(64)
                        orientation: ListView.Horizontal
                        spacing: Theme.dp(6)
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: extraView.stickerViews
                        delegate: Rectangle {
                            id: ecardSticker
                            required property StickerEntryView modelData
                            width: Theme.dp(64)
                            height: Theme.dp(64)
                            radius: Theme.dp(8)
                            color: ecardStickerMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            Image {
                                anchors.fill: parent
                                anchors.margins: 4
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                sourceSize.width: 128
                                sourceSize.height: 128
                                source: ZaloClient.stickerRevision >= 0 ? ZaloClient.stickerThumb(ecardSticker.modelData.id) : ""
                            }
                            MouseArea {
                                id: ecardStickerMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ZaloClient.sendStickerItem(ecardSticker.modelData.numericId, ecardSticker.modelData.cateId, ecardSticker.modelData.type)
                            }
                        }
                    }
                }
            }
        }

        Loader {
            active: msgRow.isPoll && !msgRow.isRecalled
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

        RowLayout {
            id: bubbleRow
            visible: !msgRow.isSystem && !msgRow.isEcard && !msgRow.isPoll
            Layout.fillWidth: true
            spacing: 8
            transform: Translate {
                x: msgRow.swipeOffset
                Behavior on x {
                    enabled: !swipeReplyHandler.active && !msgRow.reusing
                    NumberAnimation { duration: 160; easing.type: Easing.OutCubic }
                }
            }

            Item { visible: msgRow.bubbleRight; Layout.fillWidth: true }

            Item {
                visible: !msgRow.bubbleRight
                Layout.leftMargin: Theme.dp(16)
                Layout.alignment: Qt.AlignTop
                implicitWidth: Theme.dp(32)
                implicitHeight: Theme.dp(32)
                Loader {
                    anchors.fill: parent
                    active: msgRow.firstInGroup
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
            }

            ColumnLayout {
                id: contentCol
                Layout.maximumWidth: msgRow.maxBubble
                Layout.rightMargin: msgRow.mine ? 24 : 0
                opacity: (ZaloClient.antiPeeking && !rowHover.hovered) ? 0.08 : 1.0
                Behavior on opacity {
                    enabled: !msgRow.reusing
                    NumberAnimation { duration: 150 }
                }
                spacing: 0

                Loader {
                    id: shareHeaderLoader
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

                Rectangle {
                    id: urgencyBadge
                    objectName: "urgencyLabel"
                    readonly property int urgency: extraView.urgency
                    visible: urgency > 0
                    Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                    Layout.bottomMargin: 4
                    implicitWidth: urgencyText.implicitWidth + 12
                    implicitHeight: 18
                    radius: 9
                    color: urgency === 2 ? Theme.badgeRed : Theme.warningColor
                    ZText {
                        id: urgencyText
                        anchors.centerIn: parent
                        text: urgencyBadge.urgency === 2 ? I18n.t("Khẩn cấp", "Urgent") : I18n.t("Quan trọng", "Important")
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: urgencyBadge.urgency === 2 ? Theme.textOnColor : Theme.textOnWarning
                    }
                }

                ZText {
                    id: senderNameText
                    visible: !msgRow.mine && ZaloClient.currentConversationIsGroup && msgRow.firstInGroup
                             && (msgRow.senderName !== "" || (msgRow.senderId !== "" && msgRow.senderId !== "system"))
                    Layout.bottomMargin: 4
                    text: msgRow.senderName !== "" ? msgRow.senderName : I18n.t("Người dùng Zalo", "Zalo user")
                    elide: Text.ElideRight
                    Layout.maximumWidth: Math.max(Theme.dp(120), msgRow.width * 0.7)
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

                Loader {
                    id: mediaLoader
                    active: msgRow.isPhoto && !msgRow.runHead && !msgRow.inMediaRun
                            && (msgRow.mediaUrl !== ""
                                || (msgRow.messageType === "video" && msgRow.href !== ""))
                    visible: active
                    Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                    sourceComponent: Item {
                        id: mediaBox
                        readonly property bool hasVideoSource: msgRow.messageType === "video" && msgRow.href !== ""
                        readonly property real declW: extraView.mediaWidth
                        readonly property real declH: extraView.mediaHeight
                        property real imgW: 0
                        property real imgH: 0
                        readonly property string sizeKey: msgRow.mediaUrl
                        onSizeKeyChanged: {
                            imgW = 0;
                            imgH = 0;
                            captureSize();
                        }
                        function captureSize(): void {
                            if (imgW > 0 || mediaImg.status !== Image.Ready) return;
                            if (mediaImg.implicitImageWidth > 0 && mediaImg.implicitImageHeight > 0) {
                                imgW = mediaImg.implicitImageWidth;
                                imgH = mediaImg.implicitImageHeight;
                            }
                        }
                        readonly property bool useDeclared: declW > 0 && declH > 0
                            && (imgW <= 0 || imgH <= 0 || Math.abs(declW / declH - imgW / imgH) <= 0.03 * (imgW / imgH))
                        readonly property real srcW: useDeclared ? declW : (imgW > 0 ? imgW : 240)
                        readonly property real srcH: useDeclared ? declH : (imgH > 0 ? imgH : 180)
                        readonly property real maxW: Math.max(150, Math.min(msgRow.maxBubble, msgRow.listWidth - 110))
                        readonly property real fit: Math.min(maxW / srcW, 380 / srcH, 1.0)
                        implicitWidth: Math.max(120, Math.round(srcW * fit))
                        implicitHeight: Math.max(48, Math.round(srcH * fit))

                        ZRoundedImage {
                            id: mediaImg
                            anchors.fill: parent
                            cache: false
                            pooled: msgRow.reusing
                            autoRetryRecent: msgRow.ts > 0 && (TextUtils.nowMs() - msgRow.ts) < 300000
                            errorGlyph: false
                            animate: msgRow.inViewport
                            source: msgRow.mediaUrl
                            animatedSource: extraView.animatedUrl
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 640
                            sourceSize.height: 480
                            topOnly: !msgRow.bubbleless
                            onStatusChanged: mediaBox.captureSize()
                            Component.onCompleted: mediaBox.captureSize()
                        }
                        ColumnLayout {
                            objectName: "mediaExpiredHint"
                            visible: mediaImg.status === Image.Error && !mediaBox.hasVideoSource
                            anchors.centerIn: parent
                            spacing: 6
                            ZIcon {
                                Layout.alignment: Qt.AlignHCenter
                                name: msgRow.messageType === "video" ? "video" : "image"
                                size: 24
                                color: ThemeManager.secondaryTextColor
                            }
                            ZText {
                                Layout.alignment: Qt.AlignHCenter
                                text: mediaImg.status === Image.Error && ZaloClient.isMediaTooLarge(msgRow.mediaUrl)
                                      ? I18n.t("Ảnh quá lớn để hiển thị", "Photo too large to display")
                                      : (msgRow.messageType === "video" ? I18n.t("Không mở được video", "Couldn't open this video")
                                                                        : I18n.t("Không mở được ảnh", "Couldn't open this photo"))
                                font.pixelSize: Theme.fontSmall
                            }
                            ZText {
                                Layout.alignment: Qt.AlignHCenter
                                visible: !ZaloClient.isMediaTooLarge(msgRow.mediaUrl)
                                text: I18n.t("Nhấn để thử lại", "Click to retry")
                                font.pixelSize: Theme.fontCaption
                                color: Theme.zaloBlue
                            }
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: 8
                            color: Theme.mediaHover
                            visible: mediaMouse.containsMouse
                        }
                        Rectangle {
                            visible: msgRow.messageType === "video" && (mediaBox.hasVideoSource || mediaImg.status !== Image.Error)
                            anchors.centerIn: parent
                            width: Theme.dp(44)
                            height: Theme.dp(44)
                            radius: width / 2
                            color: "#8C000000"
                            ZIcon { anchors.centerIn: parent; name: "play"; size: 26; color: "#FFFFFF" }
                        }
                        MouseArea {
                            id: mediaMouse
                            objectName: "mediaClickArea"
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: function(mouse: MouseEvent): void {
                                if (mouse.button === Qt.RightButton) {
                                    msgRow.openMessageMenuRequested(mediaMouse, msgRow.menuInfo(), mouse.x, mouse.y);
                                } else if (mediaImg.status === Image.Error && !mediaBox.hasVideoSource
                                           && !ZaloClient.isMediaTooLarge(msgRow.mediaUrl)) {
                                    mediaImg.retry();
                                } else {
                                    msgRow.openViewerRequested(msgRow.msgId);
                                }
                            }
                            ZTip {
                                shown: mediaMouse.containsMouse && msgRow.messageType === "video"
                                openDelay: 600
                                text: I18n.t("Xem video", "Watch video")
                            }
                        }
                    }
                }

                Loader {
                    id: stickerLoader
                    active: msgRow.isSticker && !msgRow.runHead && !msgRow.inMediaRun
                    visible: active
                    Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                    sourceComponent: Item {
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
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            cursorShape: stickerImage.status === Image.Ready ? Qt.PointingHandCursor : Qt.ArrowCursor
                            onClicked: function(mouse: MouseEvent): void {
                                if (mouse.button === Qt.RightButton) {
                                    msgRow.openMessageMenuRequested(stickerBox, msgRow.menuInfo(), mouse.x, mouse.y);
                                } else if (stickerImage.status === Image.Ready) {
                                    ImageViewerState.show([{ msgId: msgRow.msgId, url: msgRow.mediaUrl, thumb: msgRow.mediaUrl,
                                                             senderName: msgRow.senderName, isMine: msgRow.isMine, ts: msgRow.ts }], 0);
                                }
                            }
                        }
                    }
                }

                Loader {
                    id: runLoader
                    active: msgRow.runHead
                    visible: active
                    Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                    sourceComponent: Item {
                        id: runItem
                        readonly property real maxW: Math.max(150, Math.min(msgRow.maxBubble, msgRow.listWidth - 140))
                        readonly property real maxH: Theme.dp(560)
                        readonly property var runLayout: runView.layoutRun(runItem.maxW, runItem.maxH)
                        implicitWidth: VariantRoles.roleNumber(runItem.runLayout, "width")
                        implicitHeight: VariantRoles.roleNumber(runItem.runLayout, "height")
                        Column {
                            id: runColumn
                            spacing: 4
                            Repeater {
                                model: VariantRoles.roleValue(runItem.runLayout, "rows")
                                delegate: Row {
                                    id: runRow
                                    required property var modelData
                                    width: runItem.width
                                    height: VariantRoles.roleNumber(runRow.modelData, "height")
                                    spacing: 4
                                    layoutDirection: msgRow.bubbleRight ? Qt.RightToLeft : Qt.LeftToRight
                                    Repeater {
                                        model: VariantRoles.roleValue(runRow.modelData, "cells")
                                        delegate: Item {
                                            id: tile
                                            objectName: "mediaRunTile"
                                            required property var modelData
                                            readonly property MediaTileView media: VariantRoles.roleValue(tile.modelData, "tile")
                                            readonly property bool sticker: tile.media.isSticker
                                            width: VariantRoles.roleNumber(tile.modelData, "width")
                                            height: VariantRoles.roleNumber(tile.modelData, "height")
                                            ZRoundedImage {
                                                id: tileImage
                                                visible: !tile.sticker
                                                anchors.fill: parent
                                                cache: false
                                                pooled: msgRow.reusing
                                                autoRetryRecent: tile.media.ts > 0 && (TextUtils.nowMs() - tile.media.ts) < 300000
                                                animate: msgRow.inViewport
                                                source: tile.sticker ? "" : tile.media.mediaUrl
                                                animatedSource: tile.sticker ? "" : tile.media.animatedUrl
                                                errorGlyph: false
                                                sourceSize.width: 320
                                            }
                                            ColumnLayout {
                                                objectName: "mediaRunExpiredHint"
                                                visible: !tile.sticker && tileImage.status === Image.Error
                                                anchors.centerIn: parent
                                                spacing: 6
                                                ZIcon {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    name: tile.media.messageType === "video" ? "video" : "image"
                                                    size: 24
                                                    color: ThemeManager.secondaryTextColor
                                                }
                                                ZText {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    text: tile.media.messageType === "video" ? I18n.t("Không mở được video", "Couldn't open this video")
                                                                                             : I18n.t("Không mở được ảnh", "Couldn't open this photo")
                                                    font.pixelSize: Theme.fontSmall
                                                    color: ThemeManager.secondaryTextColor
                                                }
                                                ZText {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    visible: !ZaloClient.isMediaTooLarge(tile.media.mediaUrl)
                                                    text: I18n.t("Nhấn để thử lại", "Click to retry")
                                                    font.pixelSize: Theme.fontCaption
                                                    color: Theme.zaloBlue
                                                }
                                            }
                                            ZSticker {
                                                id: tileSticker
                                                visible: tile.sticker
                                                anchors.fill: parent
                                                info: tile.media.stickerInfo
                                                fallbackUrl: tile.sticker ? tile.media.mediaUrl : ""
                                                playing: visible && msgRow.inViewport
                                            }
                                            Rectangle {
                                                anchors.fill: parent
                                                visible: tile.sticker && tileSticker.status !== Image.Ready
                                                radius: 12
                                                color: Theme.mediaPlaceholder
                                                ZIcon { anchors.centerIn: parent; name: "sticker"; size: 28; color: ThemeManager.secondaryTextColor }
                                            }
                                            Rectangle {
                                                anchors.fill: parent
                                                radius: 8
                                                color: Theme.mediaHover
                                                visible: tileMouse.containsMouse && !tile.sticker
                                            }
                                            MouseArea {
                                                id: tileMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                                onClicked: function(mouse: MouseEvent): void {
                                                    if (mouse.button === Qt.RightButton) {
                                                        msgRow.openMessageMenuRequested(tile, tile.media.menuInfo, mouse.x, mouse.y);
                                                    } else if (tile.sticker) {
                                                        if (tileSticker.status === Image.Ready)
                                                            ImageViewerState.show(tile.media.viewerItems, 0);
                                                    } else if (tileImage.status === Image.Error
                                                               && !ZaloClient.isMediaTooLarge(tile.media.mediaUrl)) {
                                                        tileImage.retry();
                                                    } else {
                                                        msgRow.openViewerRequested(tile.media.msgId);
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    id: bubbleRect
                    visible: !msgRow.bubbleless
                    readonly property real innerMax: msgRow.maxBubble - Theme.dp(24)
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
                    border.color: msgRow.isSearchHit ? Theme.zaloBlue : ((msgRow.mine || msgRow.isJumboEmoji || msgRow.contactBubbleless) ? "transparent" : ThemeManager.borderColor)
                    border.width: msgRow.isSearchHit ? 2 : ((msgRow.isJumboEmoji || msgRow.contactBubbleless) ? 0 : 1)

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
                            Layout.minimumWidth: Math.min(160, msgRow.isPhoto ? Math.max(0, bubbleRect.width - Theme.dp(24)) : bubbleRect.innerMax)
                            Layout.maximumWidth: bubbleRect.innerMax
                            sourceComponent: Rectangle {
                                id: quoteCard
                                implicitHeight: quoteCol.implicitHeight + 10
                                implicitWidth: Math.min(quoteCol.implicitWidth + 18, bubbleRect.innerMax)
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
                                        text: TextUtils.localizeNotice(msgRow.quoteText, I18n.currentLanguage === "en")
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
                            active: msgRow.isFile
                            visible: active
                            sourceComponent: Item {
                                id: fileCardBox
                                readonly property string fileUrl: msgRow.href !== "" ? msgRow.href : msgRow.mediaUrl
                                readonly property bool isVideoFile: fileCard.ext === "mp4" || fileCard.ext === "mov" || fileCard.ext === "webm" || fileCard.ext === "mkv" || fileCard.ext === "m4v"
                                readonly property int actionCount: (fileCard.hasLocalPath ? (fileCardBox.isVideoFile ? 1 : 2) : 0) + (fileCardBox.isVideoFile ? 1 : 0) + 1
                                readonly property real chromeWidth: Theme.dp(40) + Theme.dp(28) + fileCardBox.actionCount * Theme.dp(32) + Math.max(0, fileCardBox.actionCount - 1) * Theme.dp(4)
                                implicitWidth: Math.min(bubbleRect.innerMax, Math.max(Theme.dp(280), Math.ceil(fileNameMetrics.advanceWidth) + fileCardBox.chromeWidth))
                                implicitHeight: fileCard.implicitHeight
                                TextMetrics {
                                    id: fileNameMetrics
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBodyLarge
                                    font.weight: Font.DemiBold
                                    text: msgRow.text
                                }
                                MouseArea {
                                    id: fileOpenMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (fileCardBox.isVideoFile && fileCardBox.fileUrl !== "") {
                                            msgRow.openViewerRequested(msgRow.msgId);
                                        } else {
                                            ZaloClient.openFileMessage(fileCardBox.fileUrl, msgRow.text);
                                        }
                                    }
                                    ZTip {
                                        shown: fileOpenMouse.containsMouse && !fileDownloadMouse.containsMouse && !fileCard.actionHovered
                                        openDelay: 400
                                        text: msgRow.text
                                    }
                                }
                            RowLayout {
                                id: fileCard
                                anchors.fill: parent
                                spacing: Theme.dp(12)
                                property bool actionHovered: false
                                readonly property FileStateView fileState: ZaloClient.fileStateView(fileCardBox.fileUrl)
                                readonly property bool hasLocalPath: fileCard.fileState.hasLocalPath
                                readonly property string ext: TextUtils.fileExtension(msgRow.text || "")
                                Rectangle {
                                    id: fileIconBox
                                    Layout.preferredWidth: Theme.dp(40)
                                    Layout.preferredHeight: Theme.dp(48)
                                    radius: Theme.dp(6)
                                    color: Theme.fileTypeColor(fileCard.ext)
                                    ZText {
                                        anchors.centerIn: parent
                                        width: fileIconBox.width - Theme.dp(4)
                                        horizontalAlignment: Text.AlignHCenter
                                        text: TextUtils.substring(TextUtils.upper(fileCard.ext || "file"), 0, 4)
                                        color: "#FFFFFF"
                                        font.pixelSize: Theme.fontTiny
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.dp(2)
                                    ZText {
                                        Layout.fillWidth: true
                                        text: msgRow.text
                                        maximumLineCount: 2
                                        wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                                        elide: Text.ElideRight
                                        font.pixelSize: Theme.fontBodyLarge
                                        font.weight: Font.DemiBold
                                    }
                                    ZText {
                                        Layout.fillWidth: true
                                        text: fileCard.fileState.downloading
                                              ? I18n.t("Đang tải %1%", "Downloading %1%").arg(Math.round(fileCard.fileState.progress * 100))
                                              : (fileCard.hasLocalPath ? TextUtils.fileSize(msgRow.fileSize, I18n.currentLanguage === "en") + I18n.t(" · Đã tải", " · Downloaded")
                                                                       : TextUtils.fileSize(msgRow.fileSize, I18n.currentLanguage === "en"))
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }
                                    Rectangle {
                                        id: fileProgressTrack
                                        objectName: "fileProgressBar"
                                        visible: fileCard.fileState.downloading
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 3
                                        radius: 1.5
                                        color: ThemeManager.dividerColor
                                        Rectangle {
                                            width: fileProgressTrack.width * fileCard.fileState.progress
                                            height: fileProgressTrack.height
                                            radius: 1.5
                                            color: Theme.zaloBlue
                                        }
                                    }
                                }
                                RowLayout {
                                    spacing: Theme.dp(4)
                                    z: 2
                                    Loader {
                                        active: fileCard.hasLocalPath && !fileCardBox.isVideoFile
                                        visible: active
                                        Layout.preferredWidth: Theme.dp(32)
                                        Layout.preferredHeight: Theme.dp(32)
                                        sourceComponent: Rectangle {
                                            objectName: "fileOpenButton"
                                            radius: Theme.dp(4)
                                            color: fileOpenBtnMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                            ZIcon { anchors.centerIn: parent; name: "open_external"; size: 18; color: ThemeManager.secondaryTextColor }
                                            MouseArea {
                                                id: fileOpenBtnMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onContainsMouseChanged: fileCard.actionHovered = containsMouse
                                                onClicked: ZaloClient.openFileMessage(fileCardBox.fileUrl, msgRow.text)
                                                ZTip {
                                                    shown: fileOpenBtnMouse.containsMouse
                                                    openDelay: 400
                                                    text: I18n.t("Mở tệp", "Open file")
                                                }
                                            }
                                        }
                                    }
                                    Loader {
                                        active: fileCard.hasLocalPath
                                        visible: active
                                        Layout.preferredWidth: Theme.dp(32)
                                        Layout.preferredHeight: Theme.dp(32)
                                        sourceComponent: Rectangle {
                                            objectName: "fileRevealButton"
                                            radius: Theme.dp(4)
                                            color: fileRevealMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                            ZIcon { anchors.centerIn: parent; name: "folder"; size: 18; color: ThemeManager.secondaryTextColor }
                                            MouseArea {
                                                id: fileRevealMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onContainsMouseChanged: fileCard.actionHovered = containsMouse
                                                onClicked: ZaloClient.revealFile(fileCard.fileState.path)
                                                ZTip {
                                                    shown: fileRevealMouse.containsMouse
                                                    openDelay: 400
                                                    text: I18n.t("Mở thư mục chứa tệp", "Show in folder")
                                                }
                                            }
                                        }
                                    }
                                    Loader {
                                        active: fileCardBox.isVideoFile
                                        visible: active
                                        Layout.preferredWidth: Theme.dp(32)
                                        Layout.preferredHeight: Theme.dp(32)
                                        sourceComponent: Rectangle {
                                            radius: Theme.dp(4)
                                            color: filePlayMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                            ZIcon { anchors.centerIn: parent; name: "play"; size: 20; color: ThemeManager.accentColor }
                                            MouseArea {
                                                id: filePlayMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onContainsMouseChanged: fileCard.actionHovered = containsMouse
                                                onClicked: msgRow.openViewerRequested(msgRow.msgId)
                                                ZTip {
                                                    shown: filePlayMouse.containsMouse
                                                    openDelay: 400
                                                    text: I18n.t("Xem video", "Watch video")
                                                }
                                            }
                                        }
                                    }
                                    Rectangle {
                                        objectName: "fileDownloadButton"
                                        Layout.preferredWidth: Theme.dp(32)
                                        Layout.preferredHeight: Theme.dp(32)
                                        radius: Theme.dp(4)
                                        color: fileDownloadMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                        ZIcon { anchors.centerIn: parent; name: "download"; size: 20; color: ThemeManager.secondaryTextColor }
                                        MouseArea {
                                            id: fileDownloadMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: ZaloClient.downloadFileMessage(fileCardBox.fileUrl, msgRow.text)
                                            ZTip {
                                                shown: fileDownloadMouse.containsMouse
                                                openDelay: 400
                                                text: fileCardBox.isVideoFile
                                                    ? I18n.t("Tải video về (lưu trong Tải xuống/Zalos)", "Download video (saved in Downloads/Zalos)")
                                                    : I18n.t("Tải tệp về (lưu trong Tải xuống/Zalos)", "Download file (saved in Downloads/Zalos)")
                                            }
                                        }
                                    }
                                }
                            }
                            }
                        }

                        Loader {
                            active: msgRow.isContactCard && !msgRow.isRecalled
                            visible: active
                            Layout.preferredWidth: Math.min(Theme.dp(280), bubbleRect.innerMax)
                            sourceComponent: ChatContactCard {
                                extra: extraView
                                mediaUrl: msgRow.mediaUrl
                                text: msgRow.text
                            }
                        }

                        Loader {
                            active: msgRow.isLink && !msgRow.isRecalled
                            visible: active
                            Layout.preferredWidth: Math.min(320, bubbleRect.innerMax)
                            sourceComponent: ChatLinkCard {
                                extra: extraView
                                href: msgRow.href
                                isLink: msgRow.isLink
                                mediaUrl: msgRow.mediaUrl
                                text: msgRow.text
                            }
                        }

                        Loader {
                            id: bankCardLoader
                            active: msgRow.isBankCard && !msgRow.isRecalled
                            visible: active
                            Layout.preferredWidth: Math.min(bubbleRect.innerMax, Math.max(Theme.dp(300), bankCardLoader.item ? bankCardLoader.item.implicitWidth : Theme.dp(300)))
                            sourceComponent: ChatBankCard {
                                extra: extraView
                                isBankCard: msgRow.isBankCard
                                text: msgRow.text
                            }
                        }

                        Loader {
                            active: msgRow.isLocation && !msgRow.isRecalled
                            visible: active
                            Layout.preferredWidth: Math.min(300, bubbleRect.innerMax)
                            sourceComponent: ChatLocationCard {
                                extra: extraView
                                href: msgRow.href
                                isLocation: msgRow.isLocation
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

                        Loader {
                            active: msgRow.isVoice && !msgRow.isRecalled
                            visible: active
                            sourceComponent: ChatVoiceCard {
                                extra: extraView
                                href: msgRow.href
                                isVoice: msgRow.isVoice
                                msgId: msgRow.msgId
                            }
                        }

                        Loader {
                            active: msgRow.isCall
                            visible: active
                            Layout.maximumWidth: bubbleRect.innerMax
                            sourceComponent: ChatCallCard {
                                extra: extraView
                                isCall: msgRow.isCall
                                text: msgRow.text
                                time: msgRow.time
                            }
                        }

                        TextEdit {
                            id: msgText
                            visible: !msgRow.hasCard && msgRow.text !== "" && !msgRow.isRecalled
                            Layout.preferredWidth: msgRow.isPhoto ? Math.max(0, bubbleRect.width - Theme.dp(24)) : Math.min(implicitWidth, bubbleRect.innerMax)
                            Layout.maximumWidth: msgRow.isPhoto ? Math.max(0, bubbleRect.width - Theme.dp(24)) : bubbleRect.innerMax
                            Layout.fillWidth: msgRow.isPhoto
                            readOnly: true
                            selectByMouse: true
                            persistentSelection: false
                            textFormat: TextEdit.RichText
                            wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                            clip: true
                            text: msgText.visible ? Theme.linkStyle + msgRow.richText : ""
                            font.family: Theme.fontFamily
                            font.pixelSize: msgRow.isJumboEmoji ? msgRow.jumboEmojiSize : Theme.fontBodyLarge
                            color: ThemeManager.textColor
                            selectionColor: Theme.zaloBlueLight
                            selectedTextColor: ThemeManager.textColor
                            onLinkActivated: function(link: string): void {
                                if (TextUtils.startsWith(link, "zalos-mention:")) {
                                    const uid = TextUtils.substring(link, 14, link.length);
                                    if (uid !== "-1") ZaloClient.viewProfile(uid);
                                } else {
                                    ZaloClient.scanAndOpenUrl(link);
                                }
                            }
                            HoverHandler { cursorShape: msgText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
                        }
                        ZText {
                            visible: msgRow.isRecalled
                            Layout.maximumWidth: bubbleRect.innerMax
                            wrapMode: Text.Wrap
                            text: extraView.recall === "delete"
                                  ? I18n.t("Tin nhắn đã bị xóa", "Message deleted")
                                  : (extraView.recall === "undo"
                                     ? I18n.t("Tin nhắn đã thu hồi", "Message recalled")
                                     : TextUtils.localizeNotice(msgRow.text, I18n.currentLanguage === "en"))
                            font.pixelSize: Theme.fontBodyLarge
                            font.italic: true
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }

                Item {
                    id: reactionRow
                    readonly property bool canReact: msgRow.canReact && ZaloClient.isLoggedIn
                    readonly property real contentEdge: Math.max(
                        bubbleRect.visible ? bubbleRect.x + bubbleRect.width : 0,
                        mediaLoader.visible ? mediaLoader.x + mediaLoader.width : 0,
                        stickerLoader.visible ? stickerLoader.x + stickerLoader.width : 0,
                        runLoader.visible ? runLoader.x + runLoader.width : 0)
                    readonly property real contentLeft: Math.min(
                        bubbleRect.visible ? bubbleRect.x : 1e6,
                        mediaLoader.visible ? mediaLoader.x : 1e6,
                        stickerLoader.visible ? stickerLoader.x : 1e6,
                        runLoader.visible ? runLoader.x : 1e6)
                    Layout.fillWidth: true
                    implicitHeight: msgRow.reaction !== "" ? 12 : 0
                    z: 2
                    Row {
                        id: reactionPills
                        x: Math.max(0, reactionRow.contentEdge - width - 6)
                        y: -10
                        spacing: 4
                        Loader {
                            active: msgRow.reaction !== ""
                            visible: active
                            sourceComponent: Rectangle {
                                implicitHeight: 22
                                implicitWidth: reactionText.implicitWidth + 14
                                radius: 11
                                color: Theme.reactionBackground
                                border.color: ThemeManager.borderColor
                                border.width: 1
                                ZText {
                                    id: reactionText
                                    anchors.centerIn: parent
                                    text: msgRow.reaction
                                    font.pixelSize: Theme.fontSmall
                                }
                                MouseArea {
                                    id: reactionPillMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: msgRow.openReactionDetailsRequested(msgRow.msgId, parent)
                                }
                                ZTip {
                                    shown: reactionPillMouse.containsMouse
                                    openDelay: 400
                                    text: I18n.t("Xem ai đã thả cảm xúc", "See who reacted")
                                }
                            }
                        }
                        Loader {
                            active: reactionRow.canReact && (rowHover.hovered || msgRow.quickReactBarOpen)
                            visible: active
                            sourceComponent: Rectangle {
                                id: quickLikeButton
                                implicitWidth: 22
                                implicitHeight: 22
                                radius: 11
                                color: quickLikeMouse.containsMouse ? ThemeManager.inputFillHoverColor : Theme.reactionBackground
                                border.color: ThemeManager.borderColor
                                border.width: 1
                                Text {
                                    textFormat: Text.PlainText
                                    objectName: "quickReactEmoji"
                                    anchors.centerIn: parent
                                    opacity: quickLikeMouse.containsMouse ? 1.0 : 0.45
                                    text: ZaloClient.defaultReactionEmoji
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    renderType: Text.NativeRendering
                                }
                                MouseArea {
                                    id: quickLikeMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        ZaloClient.reactToMessage(msgRow.msgId, ZaloClient.defaultReaction);
                                        quickReactBar.close();
                                    }
                                }
                                Timer {
                                    interval: 350
                                    running: quickLikeMouse.containsMouse && !quickReactBar.visible
                                    onTriggered: quickReactBar.open()
                                }
                                Timer {
                                    interval: 250
                                    running: quickReactBar.visible && !quickLikeMouse.containsMouse && !quickReactBarHover.hovered
                                    onTriggered: quickReactBar.close()
                                }
                                ZPopupMenu {
                                    id: quickReactBar
                                    objectName: "quickReactBar"
                                    x: Math.round((quickLikeButton.width - width) / 2)
                                    y: -height - Theme.dp(6)
                                    minMenuWidth: 0
                                    margins: Theme.dp(4)
                                    padding: Theme.dp(4)
                                    cornerRadius: height / 2
                                    onOpened: msgRow.quickReactBarOpen = true
                                    onClosed: msgRow.quickReactBarOpen = false
                                    contentItem: Row {
                                        spacing: Theme.dp(2)
                                        HoverHandler { id: quickReactBarHover }
                                        Repeater {
                                            model: ZaloClient.defaultReactionOptions()
                                            delegate: Rectangle {
                                                id: quickReactItem
                                                ReactionOptionView {
                                                    id: quickReactView
                                                    source: quickReactItem.modelData
                                                }
                                                required property int index
                                                required property var modelData
                                                objectName: "quickReactOption"
                                                visible: quickReactItem.index < 6
                                                width: Theme.dp(32)
                                                height: Theme.dp(32)
                                                radius: width / 2
                                                color: quickReactItemMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                                                Text {
                                                    textFormat: Text.PlainText
                                                    anchors.centerIn: parent
                                                    text: quickReactView.emoji
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: Theme.fontTitle
                                                    scale: quickReactItemMouse.containsMouse ? 1.2 : 1.0
                                                    Behavior on scale { enabled: !msgRow.reusing; NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }
                                                }
                                                MouseArea {
                                                    id: quickReactItemMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        ZaloClient.reactToMessage(msgRow.msgId, quickReactView.key);
                                                        quickReactBar.close();
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Loader {
                    active: msgRow.lastInGroup || msgRow.showStatus
                    visible: active
                    Layout.alignment: msgRow.bubbleRight ? Qt.AlignRight : Qt.AlignLeft
                    Layout.topMargin: 4
                    sourceComponent: RowLayout {
                        spacing: 6
                        ZText {
                            id: messageTimeLabel
                            visible: msgRow.lastInGroup
                            text: msgRow.time
                            font.pixelSize: Theme.fontSmall
                            color: ThemeManager.secondaryTextColor

                            MouseArea {
                                id: timeHoverArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.ArrowCursor
                            }

                            ZTip {
                                shown: timeHoverArea.containsMouse && messageTimeLabel.text !== ""
                                openDelay: 300
                                text: timeHoverArea.containsMouse ? msgRow.fullTimestamp(msgRow.ts, msgRow.time) : ""
                            }
                        }
                        Loader {
                            active: msgRow.mine && ZaloClient.currentConversationIsGroup
                            visible: active
                            Layout.alignment: Qt.AlignVCenter
                            Layout.preferredHeight: Theme.dp(16)
                            sourceComponent: Component {
                                Row {
                                    id: groupSeenRow
                                    readonly property bool seenActive: msgRow.mine && ZaloClient.currentConversationIsGroup && msgRow.seenUids.length > 0
                                    readonly property int uidCount: groupSeenRow.seenActive ? msgRow.seenUids.length : 0
                                    visible: groupSeenRow.seenActive
                                    function uidAt(index: int): string {
                                        return msgRow.seenUids[msgRow.seenUids.length - 1 - index];
                                    }
                                    function reversedSeenUids(): var {
                                        return TextUtils.reversedTail(msgRow.seenUids, groupSeenRow.uidCount);
                                    }
                                    function seenTooltipText(): string {
                                        if (groupSeenRow.uidCount === 0) return "";
                                        let text = I18n.t("Đã xem: ", "Seen by: ");
                                        for (let i = 0; i < groupSeenRow.uidCount; ++i) {
                                            const uid = groupSeenRow.uidAt(i);
                                            const name = ZaloClient.displayNameOf(uid);
                                            text += (i > 0 ? ", " : "") + (name ? name : uid);
                                        }
                                        return text;
                                    }
                                    spacing: -Theme.dp(6)
                                    Layout.alignment: Qt.AlignVCenter
                                    height: Theme.dp(16)

                                    Repeater {
                                        model: Math.min(4, groupSeenRow.uidCount)
                                        delegate: Rectangle {
                                            id: seenAvatarItem
                                            readonly property string uid: groupSeenRow.uidAt(seenAvatarItem.index) || ""
                                            required property int index
                                            readonly property string avatarUrl: ZaloClient.avatarOf(seenAvatarItem.uid)
                                            z: 10 - index
                                            width: Theme.dp(16)
                                            height: Theme.dp(16)
                                            radius: width / 2
                                            color: ThemeManager.chatBubbleMine
                                            border.color: ThemeManager.surfaceColor
                                            border.width: 1
                                            clip: true
                                            Image {
                                                anchors.fill: parent
                                                source: seenAvatarItem.avatarUrl !== ""
                                                    ? "image://avatar/" + TextUtils.urlEncode(seenAvatarItem.avatarUrl) : ""
                                                sourceSize.width: 16
                                                sourceSize.height: 16
                                                fillMode: Image.PreserveAspectCrop
                                                asynchronous: true
                                            }
                                            ZIcon {
                                                anchors.centerIn: parent
                                                visible: seenAvatarItem.avatarUrl === ""
                                                name: "user"
                                                size: 10
                                                color: ThemeManager.textColor
                                            }
                                        }
                                    }

                                    Rectangle {
                                        visible: groupSeenRow.uidCount > 4
                                        z: 20
                                        width: Theme.dp(16)
                                        height: Theme.dp(16)
                                        radius: width / 2
                                        color: ThemeManager.hoverColor
                                        border.color: ThemeManager.surfaceColor
                                        border.width: 1
                                        ZText {
                                            anchors.centerIn: parent
                                            text: "+" + Math.max(0, groupSeenRow.uidCount - 4)
                                            font.pixelSize: Theme.fontMicro
                                            font.weight: Font.DemiBold
                                        }
                                    }

                                    HoverHandler {
                                        id: groupSeenHover
                                        cursorShape: Qt.PointingHandCursor
                                    }

                                    TapHandler {
                                        onTapped: msgRow.openSeenDetailsRequested(groupSeenRow.reversedSeenUids())
                                    }

                                    ZTip {
                                        shown: groupSeenHover.hovered
                                        openDelay: 200
                                        text: groupSeenHover.hovered ? groupSeenRow.seenTooltipText() : ""
                                    }
                            }
                            }
                        }
                        Text {
                            textFormat: Text.StyledText
                            visible: msgRow.showStatus && (!ZaloClient.currentConversationIsGroup || !msgRow.seenUids || msgRow.seenUids.length === 0)
                            text: msgRow.status === "failed" && msgRow.mine && msgRow.messageType === "text" && msgRow.text !== ""
                                  ? msgRow.statusLabel(msgRow.status) + "  <a href=\"resend\">" + I18n.t("Gửi lại", "Resend") + "</a>"
                                  : msgRow.statusLabel(msgRow.status)
                            linkColor: Theme.zaloBlue
                            onLinkActivated: ZaloClient.resendFailedText(msgRow.msgId, msgRow.text)
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: msgRow.status === "failed" ? Theme.badgeRed
                                   : msgRow.status === "seen" ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                        }
                    }
                }

            }

            Item { visible: !msgRow.bubbleRight; Layout.fillWidth: true }
        }
    }

    Loader {
        active: (rowHover.hovered || msgRow.touchActionsShown) && msgRow.actionsAllowed
        visible: active
        y: bubbleRow.y + (senderNameText.visible ? (senderNameText.height + 4) : 0) + 2
        x: Math.max(8, Math.min(msgRow.width - width - 8,
                                msgRow.bubbleRight ? contentCol.x + Math.min(reactionRow.contentLeft, contentCol.width) - width - 8
                                            : contentCol.x + Math.max(reactionRow.contentEdge, 0) + 8))
        sourceComponent: Rectangle {
            objectName: "messageActions"
            width: actionRow.implicitWidth + Theme.dp(8)
            height: Theme.dp(28)
            radius: Theme.dp(6)
            color: Theme.reactionBackground
            border.color: ThemeManager.borderColor
            border.width: 1
            Row {
                id: actionRow
                anchors.centerIn: parent
                spacing: Theme.dp(2)
                ListModel {
                    id: actionModel
                    ListElement { icon: "reply"; vi: "Trả lời"; en: "Reply"; act: "reply" }
                    ListElement { icon: "forward"; vi: "Chuyển tiếp"; en: "Forward"; act: "forward" }
                    ListElement { icon: "more_horiz"; vi: "Thêm"; en: "More"; act: "more" }
                }
                Repeater {
                    model: actionModel
                    Rectangle {
                        id: actionBtn
                        required property string icon
                        required property string vi
                        required property string en
                        required property string act
                        visible: actionBtn.act === "more" || (actionBtn.act === "reply" ? msgRow.canReply : msgRow.canForward)
                        width: Theme.dp(26)
                        height: Theme.dp(24)
                        radius: Theme.dp(4)
                        color: actMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        ZIcon { anchors.centerIn: parent; name: actionBtn.icon; size: 16; color: ThemeManager.secondaryTextColor }
                        MouseArea {
                            id: actMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: function(mouse: MouseEvent): void {
                                msgRow.touchActionRequested("");
                                if (actionBtn.act === "reply") {
                                    ZaloClient.setReplyTarget(msgRow.msgId);
                                    msgRow.focusComposerRequested();
                                } else if (actionBtn.act === "forward") {
                                    ZaloClient.openForwardModal(msgRow.msgId, msgRow.text);
                                } else {
                                    msgRow.openMessageMenuRequested(actMouse, msgRow.menuInfo(), mouse.x, mouse.y);
                                }
                            }
                            ZTip {
                                shown: actMouse.containsMouse
                                openDelay: 400
                                text: I18n.t(actionBtn.vi, actionBtn.en)
                            }
                        }
                    }
                }
            }
        }
    }
}

