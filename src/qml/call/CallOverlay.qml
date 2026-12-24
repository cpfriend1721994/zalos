pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import QtMultimedia
import Zalos

Item {
    id: root
    objectName: "callOverlayRoot"
    property bool minimized: false
    property bool splitView: false
    property bool deviceMenuOpen: false
    property string selectedScreenId: ""
    onDeviceMenuOpenChanged: if (deviceMenuOpen) ZaloClient.calls.devices.refresh()
    property real pipX: -1
    property real pipY: 56
    readonly property string phase: ZaloClient.calls.phase
    readonly property bool screenShareOn: !!(ZaloClient.calls.capture.screenShareOn)
    readonly property bool screenSharePending: !!(ZaloClient.calls.capture.screenSharePending)
    readonly property bool screenPickerOpen: !!(ZaloClient.calls.capture.screenPickerOpen)
    readonly property bool weakNetwork: !!(ZaloClient.calls.weakNetwork)
    readonly property ZVideoView peerVideoView: peerVideo.item as ZVideoView
    readonly property ZVideoView localVideoView: selfVideo.item as ZVideoView

    function firstScreenSourceId(): string {
        const list = ZaloClient.calls.capture.screenSources;
        if (list.length > 0 && list[0].sourceId !== "") return list[0].sourceId;
        return "";
    }

    onScreenPickerOpenChanged: {
        if (screenPickerOpen) {
            root.minimized = false;
            root.deviceMenuOpen = false;
            root.selectedScreenId = root.firstScreenSourceId();
        }
    }
    readonly property bool groupVideoShown: !!(ZaloClient.calls.isGroup && root.phase !== "ended"
                                               && ((ZaloClient.calls.groupMembers.length > 0)
                                                   || (ZaloClient.calls.groupVideoSources.length > 0)))
    readonly property bool peerVideoShown: root.groupVideoShown
                                           || !!(ZaloClient.calls.peerVideoActive
                                                 && (ZaloClient.calls.peerSharing || !ZaloClient.calls.peerCamOff))
    readonly property bool lightStage: !ThemeManager.isDarkMode && !root.peerVideoShown && !root.minimized
    readonly property bool hasLocalVideo: !!(ZaloClient.calls.capture.cameraOn || ZaloClient.calls.capture.screenShareOn)
    readonly property bool hasAnyVideo: root.peerVideoShown || root.hasLocalVideo
    readonly property bool miniHasVideo: root.groupVideoShown ? (groupVideoGrid.featuredHasVideo && groupVideoGrid.featuredSid !== 0) : root.hasAnyVideo
    readonly property bool isSplitActive: !root.minimized && root.splitView && root.peerVideoShown && root.hasLocalVideo
                                          && !root.groupVideoShown
    readonly property bool splitStacked: root.height > root.width
    readonly property int selfViewWidth: Math.min(200, Math.round(root.width * 0.4))
    readonly property real controlBarHeight: bar.height
    visible: phase !== ""
    z: 2000

    onPhaseChanged: {
        if (phase === "incoming" || phase === "ended" || phase === "") {
            root.minimized = false;
            root.splitView = false;
            root.deviceMenuOpen = false;
        }
    }
    onScreenShareOnChanged: {
        if (!screenShareOn && !!(ZaloClient.calls.capture.cameraError !== "")) root.minimized = false;
    }
    onMinimizedChanged: if (minimized) root.deviceMenuOpen = false

    property double now: TextUtils.nowMs()
    Timer {
        interval: 1000
        repeat: true
        running: root.phase === "connected" && UiWindow.showing
        triggeredOnStart: true
        onTriggered: root.now = TextUtils.nowMs()
    }

    function twoDigits(n: real): string {
        const v = Math.floor(n);
        return v < 10 ? "0" + v : "" + v;
    }

    function durationText(): string {
        if (ZaloClient.calls.since <= 0) return "";
        const s = Math.max(0, Math.floor((root.now - ZaloClient.calls.since) / 1000));
        const m = Math.floor(s / 60);
        return root.twoDigits(m) + ":" + root.twoDigits(s % 60);
    }

    function clockText(seconds: int): string {
        const s = Math.max(0, seconds);
        const m = Math.floor(s / 60);
        return root.twoDigits(m) + ":" + root.twoDigits(s % 60);
    }

    function statusLabel(code: string, notice: bool): string {
        const inviterName = notice ? ZaloClient.calls.noticeInviter : ZaloClient.calls.statusInviter;
        const count = notice ? ZaloClient.calls.noticeCount : ZaloClient.calls.statusCount;
        const duration = notice ? ZaloClient.calls.noticeDuration : ZaloClient.calls.statusDuration;
        const nameCount = notice ? ZaloClient.calls.noticeNameCount : ZaloClient.calls.statusNameCount;
        const inviter = inviterName !== "" ? inviterName : I18n.t("Ai đó", "Someone");
        switch (code) {
        case "ringing":
        case "groupRinging": return I18n.t("Đang đổ chuông...", "Ringing...");
        case "endedWithDuration": return I18n.t("Cuộc gọi đã kết thúc", "Call ended") + " · " + clockText(duration);
        case "disconnected": return I18n.t("Mất kết nối với bộ gọi điện", "Lost connection to the call engine");
        case "recipientUnreachable": return I18n.t("Người nhận không liên lạc được", "The recipient can't be reached");
        case "recipientNoAnswer": return I18n.t("Người nhận không trả lời", "No answer");
        case "memberNoAnswer": return (inviterName !== "" ? inviterName : I18n.t("Một thành viên", "A member")) + I18n.t(" không trả lời", " did not answer");
        case "recipientDeclined": return I18n.t("Người nhận đã từ chối cuộc gọi", "The recipient declined the call");
        case "callFailed": return I18n.t("Không gọi được", "Couldn't place the call");
        case "serverUnreachable": return I18n.t("Không kết nối được máy chủ cuộc gọi", "Couldn't reach the call server");
        case "groupUnsupported": return I18n.t("Gọi nhóm chưa được hỗ trợ trên Linux", "Group calls aren't supported on Linux yet");
        case "groupCallIgnored": return I18n.t("Đã bỏ qua cuộc gọi nhóm", "Group call ignored");
        case "groupCallFailed": return I18n.t("Không gọi được nhóm", "Couldn't start the group call");
        case "groupCallFailedReason": return I18n.t("Không gọi được nhóm. Kiểm tra kết nối mạng rồi thử lại.", "Couldn't start the group call. Check your connection and try again.");
        case "groupJoinRejected": return I18n.t("Không vào được cuộc gọi nhóm (máy chủ từ chối)", "Couldn't join the group call (refused by the server)");
        case "groupJoinFailed": return I18n.t("Không vào được cuộc gọi nhóm. Kiểm tra kết nối mạng rồi thử lại.", "Couldn't join the group call. Check your connection and try again.");
        case "groupJoinBusy": return I18n.t("Bạn đang trong một cuộc gọi khác", "You're already in another call");
        case "holdFailed": return I18n.t("Không giữ máy được. Thử lại sau.", "Couldn't put the call on hold. Try again later.");
        case "resumeFailed": return I18n.t("Không tiếp tục được cuộc gọi. Thử lại sau.", "Couldn't resume the call. Try again later.");
        case "videoUpgradeFailed": return I18n.t("Không chuyển được sang video", "Couldn't switch the call to video");
        case "groupDeclined": return I18n.t("Đã từ chối cuộc gọi nhóm", "Group call declined");
        case "groupKicked": return I18n.t("Bạn đã bị mời ra khỏi cuộc gọi", "You were removed from the call");
        case "groupNoAnswer": return I18n.t("Không ai trả lời", "Nobody answered");
        case "groupCancelled": return I18n.t("Đã hủy cuộc gọi nhóm", "Group call cancelled");
        case "groupWaitingOthers": return I18n.t("Đang chờ người khác...", "Waiting for others...");
        case "groupParticipants":
            return I18n.t("%1 người: Bạn, %2", "%1 people: You, %2").arg(count).arg(ZaloClient.calls.joinNames(nameCount, notice, I18n.currentLanguage === "en"));
        case "incomingGroupInvite": return I18n.t("%1 mời bạn vào cuộc gọi nhóm", "%1 invited you to a group call").arg(inviter);
        case "incomingGroupUnsupported":
            return I18n.t("%1 đang gọi nhóm. Gọi nhóm chưa được hỗ trợ trên Linux.",
                          "%1 is calling the group. Group calls aren't supported on Linux yet.").arg(inviter);
        case "audioMicSpeakerFailed":
            return I18n.t("Không mở được micro và loa. Hãy kiểm tra thiết bị âm thanh trong cài đặt hệ thống.",
                          "Couldn't open the microphone and speaker. Check the sound devices in your system settings.");
        case "audioMicFailed":
            return I18n.t("Không mở được micro, người kia không nghe thấy bạn. Hãy kiểm tra micro trong cài đặt hệ thống.",
                          "Couldn't open the microphone, so the other person can't hear you. Check the microphone in your system settings.");
        case "audioSpeakerFailed":
            return I18n.t("Không phát được âm thanh ra loa. Hãy kiểm tra loa trong cài đặt hệ thống.",
                          "Couldn't play sound on the speaker. Check the speaker in your system settings.");
        case "screen_capture_unavailable":
            return I18n.t("Máy này chưa chia sẻ được màn hình, nên không có gì được chia sẻ.",
                          "Screen sharing isn't available on this computer, so nothing is shared.");
        }
        return "";
    }

    function phaseText(): string {
        const isVid = ZaloClient.calls.isVideo;
        const isGrp = ZaloClient.calls.isGroup;
        if (root.phase === "connected" && !isGrp) return "";
        const label = ZaloClient.calls.statusCode !== "" ? root.statusLabel(ZaloClient.calls.statusCode, false) : "";
        if (label !== "") return label;
        switch (root.phase) {
        case "outgoing":
            if (isGrp) return isVid ? I18n.t("Đang gọi video nhóm...", "Calling group video...") : I18n.t("Đang gọi nhóm...", "Calling group...");
            return isVid ? I18n.t("Đang gọi video...", "Calling video...") : I18n.t("Đang gọi...", "Calling...");
        case "incoming":
            if (isGrp) return isVid ? I18n.t("Cuộc gọi video nhóm đến", "Incoming group video call") : I18n.t("Cuộc gọi nhóm đến", "Incoming group call");
            return isVid ? I18n.t("Cuộc gọi video đến", "Incoming video call") : I18n.t("Cuộc gọi thoại đến", "Incoming audio call");
        case "connecting": return isVid ? I18n.t("Đang kết nối video...", "Connecting video...") : I18n.t("Đang kết nối...", "Connecting...");
        case "ended":
            if (isGrp) return I18n.t("Cuộc gọi nhóm đã kết thúc", "Group call ended");
            return isVid ? I18n.t("Cuộc gọi video đã kết thúc", "Video call ended") : I18n.t("Cuộc gọi đã kết thúc", "Call ended");
        }
        return "";
    }

    MouseArea {
        anchors.fill: parent
        enabled: !root.minimized
        visible: !root.minimized
    }

    Timer {
        interval: 2500
        running: root.phase === "ended"
        onTriggered: {
            ZaloClient.calls.hangup();
        }
    }

    component MiniButton: Rectangle {
        id: mb
        property string icon: ""
        property string tip: ""
        property bool on: false
        property bool destructive: false
        signal clicked()
        width: Theme.dp(32)
        height: Theme.dp(32)
        radius: width / 2
        opacity: enabled ? 1.0 : 0.4
        color: mb.destructive
               ? (mbMouse.containsMouse ? "#F25558" : "#E5383B")
               : (mbMouse.containsMouse ? "#42FFFFFF" : "#24FFFFFF")
        ZIcon {
            anchors.centerIn: parent
            name: mb.icon
            size: 16
            color: (!mb.destructive && mb.on) ? "#E5383B" : "#FFFFFF"
        }
        MouseArea {
            id: mbMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: mb.clicked()
        }
        ZLazyTip {
            host: mb
            shown: mbMouse.containsMouse && mb.tip !== ""
            openDelay: 400
            text: mb.tip
        }
    }

    component CallStatusPill: Rectangle {
        id: pill
        property string text: ""
        property color textColor: Theme.textOnColor
        property int fontSize: Theme.fontBody
        property int fontWeight: Font.Normal
        property int padX: Theme.dp(20)
        property int pillHeight: Theme.dp(26)
        implicitHeight: pill.pillHeight
        implicitWidth: pillText.implicitWidth + pill.padX
        radius: height / 2
        color: "#B2000000"
        ZText {
            id: pillText
            anchors.centerIn: pill
            text: pill.text
            color: pill.textColor
            font.pixelSize: pill.fontSize
            font.weight: pill.fontWeight
        }
    }

    component OverlayActionButton: T.Button {
        id: oab
        property string iconName: ""
        property bool onLight: false
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        implicitHeight: Theme.dp(34)
        implicitWidth: oabRow.implicitWidth + leftPadding + rightPadding
        topPadding: 0
        bottomPadding: 0
        leftPadding: Theme.dp(10)
        rightPadding: Theme.dp(10)
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Medium
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Accessible.role: Accessible.Button
        Accessible.name: oab.text
        background: Rectangle {
            radius: height / 2
            color: oab.onLight ? (oab.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor)
                               : (oab.hovered ? "#45FFFFFF" : "#29FFFFFF")
            border.color: oab.activeFocus ? Theme.zaloBlue : (oab.onLight ? ThemeManager.controlBorderColor : "#35FFFFFF")
            border.width: oab.activeFocus ? 2 : 1
        }
        contentItem: Item {
            id: oabContent
            implicitWidth: oabRow.implicitWidth
            implicitHeight: oabRow.implicitHeight
            Row {
                id: oabRow
                anchors.centerIn: oabContent
                spacing: Theme.dp(6)
                ZIcon {
                    name: oab.iconName
                    size: 16
                    color: oab.onLight ? ThemeManager.textColor : "#FFFFFF"
                }
                Text {
                    textFormat: Text.PlainText
                    text: oab.text
                    color: oab.onLight ? ThemeManager.textColor : "#FFFFFF"
                    font: oab.font
                }
            }
        }
    }

    Rectangle {
        id: callCard
        objectName: "callCard"
        x: root.minimized ? (root.pipX < 0 ? Math.max(12, root.width - width - 20)
                                           : Math.max(8, Math.min(root.pipX, root.width - width - 8)))
                          : 0
        y: root.minimized ? Math.max(8, Math.min(root.pipY, root.height - height - 8)) : 0
        width: root.minimized ? Theme.dp(300) : root.width
        height: root.minimized ? (root.miniHasVideo ? Theme.dp(200) : Theme.dp(96)) : root.height
        radius: root.minimized ? 14 : 0
        color: root.minimized ? "#F2181C24" : "#202124"
        border.width: root.minimized ? 1 : 0
        border.color: "#45FFFFFF"
        clip: true

        MouseArea {
            anchors.fill: parent
            z: 1
            enabled: root.minimized
            cursorShape: root.minimized ? (pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : Qt.ArrowCursor
            property real pressMouseX: 0
            property real pressMouseY: 0
            property real startPipX: 0
            property real startPipY: 0
            onPressed: function(mouse: MouseEvent) {
                startPipX = callCard.x;
                startPipY = callCard.y;
                pressMouseX = callCard.x + mouse.x;
                pressMouseY = callCard.y + mouse.y;
            }
            onPositionChanged: function(mouse: MouseEvent) {
                if (!pressed || !root.minimized) return;
                const ptX = callCard.x + mouse.x;
                const ptY = callCard.y + mouse.y;
                root.pipX = Math.max(8, Math.min(startPipX + (ptX - pressMouseX), root.width - callCard.width - 8));
                root.pipY = Math.max(8, Math.min(startPipY + (ptY - pressMouseY), root.height - callCard.height - 8));
            }
            onDoubleClicked: if (root.minimized) root.minimized = false
        }

        Item {
            id: stage
            anchors.left: callCard.left
            anchors.right: callCard.right
            anchors.top: callCard.top
            anchors.bottom: callCard.bottom
            anchors.bottomMargin: root.minimized ? 44 : 0
            clip: true

            readonly property string callBackgroundSource: ZaloClient.settings.chatBackgroundMode === "custom"
                ? ZaloClient.currentConversationBackground : ""
            readonly property string callAvatarSource: ZaloClient.settings.chatBackgroundMode === "avatar"
                ? ZaloClient.callBackgroundAvatar : ""

            Rectangle {
                id: callBgBase
                anchors.fill: parent
                color: ThemeManager.chatBackgroundColor
                visible: !root.minimized && !root.peerVideoShown
            }

            Image {
                id: callBgImage
                anchors.fill: parent
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                smooth: true
                source: stage.callBackgroundSource
                sourceSize.width: 1280
                opacity: ZaloClient.settings.chatBackgroundOpacity
                visible: !root.minimized && !root.peerVideoShown && status === Image.Ready
            }

            ZRoundedImage {
                id: callAvatarBgImage
                anchors.fill: parent
                radius: 0
                blur: Theme.glassBlur
                tint: Theme.glassTint
                tintContrast: 45
                errorGlyph: false
                fillMode: Image.PreserveAspectCrop
                source: stage.callAvatarSource
                opacity: ZaloClient.settings.chatBackgroundOpacity
                visible: !root.minimized && !root.peerVideoShown && status === Image.Ready
            }

            Rectangle {
                anchors.fill: parent
                color: ThemeManager.isDarkMode ? "#99000000" : "#59FFFFFF"
                visible: callBgImage.visible || callAvatarBgImage.visible
            }

            Loader {
                id: peerVideo
                x: 0
                y: 0
                width: root.isSplitActive && !root.splitStacked ? stage.width / 2 : stage.width
                height: root.isSplitActive && root.splitStacked ? stage.height / 2 : stage.height
                visible: root.peerVideoShown
                active: ZaloClient.multimediaAvailable && root.peerVideoShown
                source: active ? "../common/ZVideoView.qml" : ""
                onLoaded: ZaloClient.calls.setPeerVideoSink(root.peerVideoView.videoSink)
                onActiveChanged: if (!active) ZaloClient.calls.setPeerVideoSink(null)
            }
            Connections {
                target: peerVideo.item
                function onVideoSinkChanged(): void {
                    if (root.peerVideoView) ZaloClient.calls.setPeerVideoSink(root.peerVideoView.videoSink);
                }
            }

            CallGroupGrid {
                id: groupVideoGrid
                anchors.fill: stage
                minimized: root.minimized
                phase: root.phase
            }

            Rectangle {
                visible: !root.minimized && groupVideoGrid.presenterSid !== 0 && groupVideoGrid.viewMode === "auto"
                anchors.top: stage.top
                anchors.horizontalCenter: stage.horizontalCenter
                anchors.topMargin: Theme.dp(10)
                height: Theme.dp(30)
                width: presentText.implicitWidth + Theme.dp(28)
                radius: height / 2
                color: "#CC202124"

                ZText {
                    id: presentText
                    anchors.centerIn: parent
                    text: I18n.t("Đang chia sẻ màn hình", "Screen is being shared")
                    font.pixelSize: Theme.fontSmall
                    color: "#FFFFFF"
                }
            }

            Item {
                id: miniFeatured
                objectName: "callMiniFeatured"
                anchors.fill: parent
                visible: root.minimized && root.groupVideoShown && groupVideoGrid.featuredHasVideo && groupVideoGrid.featuredSid !== 0
                readonly property int sid: groupVideoGrid.featuredSid
                readonly property ZVideoView featuredView: miniFeaturedVideo.item as ZVideoView
                property int boundSid: 0

                function unbindSink(): void {
                    if (boundSid === -1) ZaloClient.calls.capture.setLocalVideoSink(null);
                    else if (boundSid !== 0) ZaloClient.calls.setMemberVideoSink(boundSid, null);
                    boundSid = 0;
                }

                function bindSink(): void {
                    if (boundSid !== sid) unbindSink();
                    if (sid === 0 || !featuredView) return;
                    boundSid = sid;
                    if (sid === -1) ZaloClient.calls.capture.setLocalVideoSink(featuredView.videoSink);
                    else ZaloClient.calls.setMemberVideoSink(sid, featuredView.videoSink);
                }

                function reportTileWidth(): void {
                    if (!miniFeatured.visible || miniFeatured.sid <= 0) return;
                    ZaloClient.calls.reportTileWidth(miniFeatured.sid, Math.round(miniFeatured.width * Screen.devicePixelRatio));
                }

                onSidChanged: {
                    miniFeatured.bindSink();
                    miniTileWidthTimer.restart();
                }
                onVisibleChanged: {
                    if (miniFeatured.visible) bindMiniSinkTimer.restart();
                    miniTileWidthTimer.restart();
                }
                onWidthChanged: miniTileWidthTimer.restart()

                Timer {
                    id: miniTileWidthTimer
                    interval: 300
                    onTriggered: miniFeatured.reportTileWidth()
                }

                Timer {
                    id: bindMiniSinkTimer
                    interval: 0
                    onTriggered: miniFeatured.bindSink()
                }
                Loader {
                    id: miniFeaturedVideo
                    anchors.fill: parent
                    active: miniFeatured.visible
                    source: "../common/ZVideoView.qml"
                    transform: Scale { origin.x: miniFeaturedVideo.width / 2; xScale: (miniFeatured.sid === -1 && !ZaloClient.calls.capture.screenShareOn) ? -1 : 1 }
                    onLoaded: bindMiniSinkTimer.restart()
                    onActiveChanged: if (!active) miniFeatured.unbindSink()
                }
                Connections {
                    target: miniFeaturedVideo.item
                    function onVideoSinkChanged(): void { miniFeatured.bindSink(); }
                }
                Connections {
                    target: ZaloClient.calls
                    function onStateChanged(): void { bindMiniSinkTimer.restart(); }
                    function onGroupVideoChanged(): void { bindMiniSinkTimer.restart(); }
                }
                Connections {
                    target: root
                    function onMinimizedChanged(): void { bindMiniSinkTimer.restart(); }
                }
            }

            ZText {
                visible: !ZaloClient.multimediaAvailable && ZaloClient.calls.peerVideoActive && !root.minimized
                anchors.horizontalCenter: stage.horizontalCenter
                anchors.bottom: stage.bottom
                anchors.bottomMargin: 120
                width: Math.min(stage.width - 48, 420)
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: I18n.t("Máy này chưa hiển thị được video nên cuộc gọi chỉ có âm thanh.",
                             "Video can't be shown on this computer, so the call is audio-only.")
                color: "#FFFFFF"
            }

            Column {
                id: callTopLeftBadges
                anchors.left: stage.left
                anchors.top: stage.top
                anchors.margins: Theme.dp(14)
                spacing: Theme.dp(6)
                visible: !root.minimized && root.phase === "connected"

                Rectangle {
                    id: callTimerPill
                    objectName: "callTimerPill"
                    height: Theme.dp(34)
                    width: callTimerText.implicitWidth + Theme.dp(24)
                    radius: height / 2
                    color: "#99000000"

                    ZText {
                        id: callTimerText
                        anchors.centerIn: callTimerPill
                        text: root.durationText()
                        color: Theme.onlineGreen
                        font.weight: Font.DemiBold
                    }
                }

                CallStatusPill {
                    id: weakNetworkPill
                    objectName: "weakNetworkPill"
                    visible: root.weakNetwork
                    text: I18n.t("Mạng yếu", "Weak connection")
                    textColor: Theme.warningColor
                    fontSize: Theme.fontCaption
                    fontWeight: Font.Medium
                    padX: Theme.dp(18)
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 10
                visible: root.minimized && !root.miniHasVideo
                ZAvatar {
                    size: 36
                    isGroup: !!(ZaloClient.calls.isGroup)
                    avatarUrl: ZaloClient.calls.peerAvatar
                    name: ZaloClient.calls.peerName
                    memberAvatars: ZaloClient.calls.peerMemberAvatars
                    memberCount: ZaloClient.calls.peerMemberCount
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    ZText {
                        Layout.fillWidth: true
                        text: ZaloClient.calls.peerName
                        elide: Text.ElideRight
                        color: "#FFFFFF"
                        font.weight: Font.DemiBold
                    }
                    ZText {
                        Layout.fillWidth: true
                        text: root.phase === "connected" ? root.durationText() : root.phaseText()
                        elide: Text.ElideRight
                        color: root.phase === "connected" ? "#42D58C" : "#CFD3D8"
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.Medium
                    }
                }
            }

            ColumnLayout {
                id: peerInfoColumn
                anchors.centerIn: parent
                visible: !root.minimized && !root.peerVideoShown
            width: Math.min(stage.width - 32, 420)
            spacing: 10

            Item {
                id: avatarBox
                visible: !(ZaloClient.calls.isGroup) || root.phase === "ended" || root.phase === "incoming"
                readonly property int d: root.phase === "connected" ? 160 : 125
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: callAvatar.scaledSize
                Layout.preferredHeight: callAvatar.scaledSize
                ZAvatar {
                    id: callAvatar
                    anchors.centerIn: parent
                    size: avatarBox.d
                    isGroup: !!(ZaloClient.calls.isGroup)
                    avatarUrl: ZaloClient.calls.peerAvatar
                    name: ZaloClient.calls.peerName
                    memberAvatars: ZaloClient.calls.peerMemberAvatars
                    memberCount: ZaloClient.calls.peerMemberCount
                }
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: "transparent"
                    border.width: 6
                    border.color: "#8C969696"
                    visible: root.phase !== "connected" && !(ZaloClient.calls.isGroup)
                }
            }

            ZText {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: ZaloClient.calls.peerName
                elide: Text.ElideRight
                color: root.lightStage ? ThemeManager.textColor : "#FFFFFF"
                font.pixelSize: Theme.fontHeadline
                font.weight: Font.DemiBold
            }
            ZText {
                Layout.fillWidth: true
                visible: text !== ""
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: root.phaseText()
                color: root.lightStage ? ThemeManager.secondaryTextColor : "#CFD3D8"
                font.pixelSize: Theme.fontTitle
            }
            Rectangle {
                id: plainMediaStrip
                readonly property bool show: ZaloClient.calls.plainMedia && root.phase === "connected"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.min(420, root.width - 32)
                Layout.preferredWidth: plainMediaText.implicitWidth + 24
                Layout.preferredHeight: plainMediaText.implicitHeight + 12
                visible: show
                radius: 10
                color: "#D9B37400"
                ZText {
                    id: plainMediaText
                    anchors.fill: parent
                    anchors.margins: 6
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    text: I18n.t("Cuộc gọi nhóm này không được mã hóa", "This group call is not encrypted")
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: "#FFFFFF"
                }
            }
            Rectangle {
                id: noticeStrip
                readonly property string label: ZaloClient.calls.noticeCode !== "" && root.phase !== "ended"
                                                ? root.statusLabel(ZaloClient.calls.noticeCode, true) : ""
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.min(420, root.width - 32)
                Layout.preferredWidth: noticeText.implicitWidth + 24
                Layout.preferredHeight: noticeText.implicitHeight + 12
                visible: label !== ""
                radius: 10
                color: "#D9D93333"
                ZText {
                    id: noticeText
                    anchors.fill: parent
                    anchors.margins: 6
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    text: noticeStrip.label
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: "#FFFFFF"
                }
            }
            CallStatusPill {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls.peerMuted && root.phase === "connected")
                text: I18n.t("Người kia đang tắt micro", "The other person is muted")
            }

            CallStatusPill {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls.isVideo && ZaloClient.calls.peerCamOff && root.phase === "connected")
                text: I18n.t("Người kia đã tắt camera", "The other person turned off camera")
            }

            CallStatusPill {
                Layout.alignment: Qt.AlignHCenter
                visible: !!((ZaloClient.calls.held || ZaloClient.calls.peerHeld) && root.phase === "connected")
                text: ZaloClient.calls.held ? I18n.t("Bạn đang giữ máy", "You put the call on hold") : I18n.t("Người kia đang giữ máy", "The other person put the call on hold")
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls.upgradeRequest && !ZaloClient.calls.isVideo && root.phase === "connected")
                Layout.preferredHeight: 44
                Layout.preferredWidth: upgradeRow.implicitWidth + 24
                radius: 22
                color: "#D9000000"
                Row {
                    id: upgradeRow
                    anchors.centerIn: parent
                    spacing: 10
                    ZText {
                        anchors.verticalCenter: upgradeRow.verticalCenter
                        text: I18n.t("Người kia muốn chuyển sang video", "The other person wants to switch to video")
                        color: "#FFFFFF"
                    }
                    ZButton {
                        variant: "secondary"
                        text: I18n.t("Từ chối", "Decline")
                        onClicked: ZaloClient.calls.respondVideoUpgrade(false)
                    }
                    ZButton {
                        variant: "primary"
                        text: I18n.t("Đồng ý", "Accept")
                        onClicked: ZaloClient.calls.respondVideoUpgrade(true)
                    }
                }
            }

            CallParticipantStrip {
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: peerInfoColumn.width
            }
        }

        Rectangle {
            id: selfView
            x: root.isSplitActive
               ? (root.splitStacked ? 0 : stage.width / 2)
               : (stage.width - width - (root.minimized ? (root.peerVideoShown ? 6 : 0) : 16))
            y: root.isSplitActive
               ? (root.splitStacked ? stage.height / 2 : 0)
               : (stage.height - height - (root.minimized ? (root.peerVideoShown ? 6 : 0) : 96))
            width: root.isSplitActive
                   ? (root.splitStacked ? stage.width : stage.width / 2)
                   : (root.minimized ? (root.peerVideoShown ? 84 : stage.width) : root.selfViewWidth)
            height: root.isSplitActive
                    ? (root.splitStacked ? stage.height / 2 : stage.height)
                    : (root.minimized ? (root.peerVideoShown ? 48 : stage.height) : Math.round(root.selfViewWidth * 0.56))
            radius: (root.isSplitActive || (root.minimized && !root.peerVideoShown)) ? 0 : 8
            color: "#000000"
            border.width: (root.isSplitActive || (root.minimized && !root.peerVideoShown)) ? 0 : 1
            border.color: "#40FFFFFF"
            visible: !!(!ZaloClient.calls.isGroup && (ZaloClient.calls.capture.cameraOn || ZaloClient.calls.capture.screenShareOn) && root.phase !== "ended")
            clip: true
            Loader {
                id: selfVideo
                anchors.fill: parent
                active: ZaloClient.multimediaAvailable && root.hasLocalVideo && !(ZaloClient.calls.isGroup)
                onActiveChanged: if (!active && !ZaloClient.calls.isGroup) ZaloClient.calls.capture.setLocalVideoSink(null)
                source: active ? "../common/ZVideoView.qml" : ""
                transform: Scale { origin.x: selfVideo.width / 2; xScale: ZaloClient.calls.capture.screenShareOn ? 1 : -1 }
                Binding {
                    target: selfVideo.item
                    property: "fillMode"
                    value: ZaloClient.calls.capture.screenShareOn ? VideoOutput.PreserveAspectFit : VideoOutput.PreserveAspectCrop
                }
                onLoaded: ZaloClient.calls.capture.setLocalVideoSink(root.localVideoView.videoSink);
            }
            Connections {
                target: selfVideo.item
                function onVideoSinkChanged(): void {
                    if (root.localVideoView) ZaloClient.calls.capture.setLocalVideoSink(root.localVideoView.videoSink);
                }
            }
        }

        CallStatusPill {
            anchors.horizontalCenter: stage.horizontalCenter
            anchors.top: stage.top
            anchors.topMargin: Theme.dp(12)
            padX: Theme.dp(24)
            visible: !root.minimized && !!(ZaloClient.calls.peerSharing && root.phase === "connected")
            text: I18n.t("Người kia đang chia sẻ màn hình", "The other person is sharing their screen")
            fontSize: Theme.fontSmall
            fontWeight: Font.Medium
        }

        Row {
            id: topActions
            z: 5
            anchors.right: stage.right
            anchors.top: stage.top
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(8)
            visible: !root.minimized && root.phase !== "incoming" && root.phase !== "ended"

            OverlayActionButton {
                id: callLayoutBtn
                objectName: "callLayoutBtn"
                onLight: root.lightStage
                visible: root.peerVideoShown && root.hasLocalVideo && !root.groupVideoShown
                iconName: "sidebar_panel"
                text: root.splitView ? I18n.t("Khung chuẩn", "Standard") : I18n.t("Chia đôi", "Split")
                onClicked: root.splitView = !root.splitView
            }

            OverlayActionButton {
                id: callGroupLayoutBtn
                objectName: "callGroupLayoutBtn"
                onLight: root.lightStage
                visible: root.groupVideoShown
                iconName: "sidebar_panel"
                text: I18n.t("Bố cục", "Layout")
                onClicked: groupVideoGrid.openLayoutMenu(callGroupLayoutBtn)
            }

            OverlayActionButton {
                id: callHideTrayBtn
                objectName: "callHideTrayBtn"
                onLight: root.lightStage
                iconName: "window_minimize"
                text: ZaloClient.trayAvailable ? I18n.t("Ẩn xuống khay", "To tray")
                                               : I18n.t("Ẩn cửa sổ", "Hide window")
                onClicked: ZaloClient.hideWindowToTray()
            }

            OverlayActionButton {
                id: callMinimizeBtn
                objectName: "callMinimizeBtn"
                onLight: root.lightStage
                iconName: "pip"
                text: I18n.t("Cửa sổ nhỏ", "Mini window")
                onClicked: root.minimized = true
            }

            OverlayActionButton {
                objectName: "callGridViewBtn"
                onLight: root.lightStage
                visible: root.groupVideoShown && groupVideoGrid.spotlight
                iconName: "grid_view"
                text: I18n.t("Dạng lưới", "Grid view")
                onClicked: groupVideoGrid.showAll()
            }
        }

        Rectangle {
            id: videoNoteBox
            anchors.right: stage.right
            anchors.top: stage.top
            anchors.margins: 16
            anchors.topMargin: topActions.visible ? 56 : 16
            width: 240
            height: videoNote.implicitHeight + 20
            radius: 8
            color: "#B2000000"
            visible: !root.minimized && !!((ZaloClient.calls.isVideo || ZaloClient.calls.capture.screenShareOn || ZaloClient.calls.capture.cameraError !== "")
                        && root.phase !== "ended" && videoNote.text !== "")

            ZText {
                id: videoNote
                anchors.centerIn: parent
                width: videoNoteBox.width - 20
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                text: {
                    const c = ZaloClient.calls;
                    if (!c.videoSupported)
                        return I18n.t("Máy chưa có OpenH264 nên không gửi và xem được hình. Cài gói openh264 (Fedora) hoặc libopenh264 (Ubuntu/Debian) rồi mở lại Zalos. Cuộc gọi này chỉ có âm thanh.",
                                      "OpenH264 is not installed, so no pictures are sent or shown. Install openh264 (Fedora) or libopenh264 (Ubuntu/Debian) and restart Zalos. This call is audio only.");
                    if (c.capture.cameraError === "no_screen")
                        return I18n.t("Không tìm thấy màn hình để chia sẻ.", "No screen found to share.");
                    if (c.isVideo && (c.capture.cameraError === "no_camera" || (!c.capture.cameraAvailable && !c.capture.cameraOn && !c.capture.screenShareOn)))
                        return I18n.t("Không tìm thấy camera: người kia chỉ nghe thấy tiếng.", "No camera found: the other person only hears you.");
                    if (c.capture.cameraError === "screen_capture_unavailable")
                        return I18n.t("Máy này chưa chia sẻ được màn hình, nên không có gì được chia sẻ.",
                                      "Screen sharing isn't available on this computer, so nothing is shared.");
                    if (c.capture.cameraError !== "" && c.capture.cameraError !== "no_encoder" && c.capture.cameraError !== "no_camera")
                        return I18n.t("Không mở được camera. Camera có thể đang được ứng dụng khác dùng.",
                                      "Couldn't open the camera. Another app may be using it.");
                    return "";
                }
            color: "#CFD3D8"
            font.pixelSize: Theme.fontCaption
        }
    }
    }

    CallControlBar {
        id: bar
        z: 7
        visible: !root.minimized
        anchors.left: callCard.left
        anchors.right: callCard.right
        anchors.bottom: callCard.bottom
        phase: root.phase
        deviceMenuOpen: root.deviceMenuOpen
        screenShareOn: root.screenShareOn
        screenSharePending: root.screenSharePending
        onDeviceMenuToggleRequested: root.deviceMenuOpen = !root.deviceMenuOpen
    }

    MouseArea {
        anchors.fill: parent
        z: 6
        enabled: !root.minimized && root.deviceMenuOpen
        visible: enabled
        onClicked: root.deviceMenuOpen = false
    }

    CallDeviceMenu {
        id: deviceMenuCard
        z: 7
        visible: !root.minimized && root.deviceMenuOpen && root.phase !== "ended" && root.phase !== "incoming"
        anchors.horizontalCenter: callCard.horizontalCenter
        anchors.bottom: bar.top
        anchors.bottomMargin: 8
        width: Math.min(340, callCard.width - 32)
        height: Math.min(440, Math.max(120, root.height - bar.height - 28), deviceMenuCard.implicitHeight)
    }

    Rectangle {
        id: miniBar
        z: 5
        visible: root.minimized
        anchors.left: callCard.left
        anchors.right: callCard.right
        anchors.bottom: callCard.bottom
        height: Theme.dp(44)
        color: "transparent"

        Row {
            anchors.centerIn: parent
            spacing: Theme.dp(10)
            baselineOffset: 0

            MiniButton {
                visible: root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing"
                icon: ZaloClient.calls.muted ? "mic_off" : "mic"
                on: !!(ZaloClient.calls.muted)
                tip: ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
                onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
            }
            MiniButton {
                visible: (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing")
                icon: "record"
                on: !!(ZaloClient.calls.recording)
                tip: ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
                onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
            }
            MiniButton {
                visible: !!(ZaloClient.calls.isVideo) && (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing")
                enabled: !!(ZaloClient.calls.capture.cameraAvailable || ZaloClient.calls.capture.cameraOn)
                icon: ZaloClient.calls.capture.cameraOn ? "camera" : "camera_off"
                on: !(ZaloClient.calls.capture.cameraOn)
                tip: ZaloClient.calls.capture.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
                onClicked: ZaloClient.calls.capture.setCamera(!ZaloClient.calls.capture.cameraOn)
            }
            MiniButton {
                visible: !!(ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && root.phase === "connected"
                enabled: !!(ZaloClient.calls.capture.screenShareAvailable || ZaloClient.calls.capture.screenShareOn || ZaloClient.calls.capture.screenSharePending)
                icon: (root.screenShareOn || root.screenSharePending) ? "stop_screen_share" : "screen_share"
                on: root.screenShareOn || root.screenSharePending
                tip: (root.screenShareOn || root.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
                onClicked: ZaloClient.calls.capture.requestScreenShare()
            }
            MiniButton {
                objectName: "callExpandBtn"
                icon: "open_in_full"
                tip: I18n.t("Phóng to", "Expand")
                onClicked: root.minimized = false
            }
            MiniButton {
                icon: root.phase === "ended" ? "close" : "call_end"
                destructive: true
                tip: root.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
                onClicked: ZaloClient.calls.hangup()
            }
        }
    }
    }

    Shortcut {
        sequence: "Esc"
        enabled: root.screenPickerOpen && root.phase === "connected"
        onActivated: ZaloClient.calls.capture.closeScreenPicker()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.answer")
        enabled: root.phase === "incoming"
        onActivated: ZaloClient.calls.accept(false)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.decline")
        enabled: root.phase === "incoming"
        onActivated: ZaloClient.calls.reject()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.toggleMic")
        enabled: root.phase === "connected"
        onActivated: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.toggleCamera")
        enabled: root.phase === "connected" && !!(ZaloClient.calls.capture.cameraAvailable)
        onActivated: ZaloClient.calls.capture.setCamera(!ZaloClient.calls.capture.cameraOn)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.hangup")
        enabled: root.phase !== "" && root.phase !== "ended" && root.phase !== "incoming"
        onActivated: ZaloClient.calls.hangup()
    }

    MouseArea {
        z: 8
        anchors.fill: parent
        enabled: root.screenPickerOpen && root.phase === "connected"
        visible: enabled
        onClicked: ZaloClient.calls.capture.closeScreenPicker()

        Rectangle {
            anchors.fill: parent
            color: "#99000000"
        }
    }

    CallScreenPicker {
        id: screenPickerCard
        z: 9
        visible: root.screenPickerOpen && root.phase === "connected"
        anchors.centerIn: root
        width: Math.min(640, root.width - 32)
        height: Math.min(root.height - 40, Math.max(240, screenPickerCard.implicitHeight))
        open: root.screenPickerOpen
        selectedScreenId: root.selectedScreenId
        onScreenSelected: function(sourceId: string): void { root.selectedScreenId = sourceId; }
    }
}
