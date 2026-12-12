pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import QtMultimedia
import Zalos

Item {
    id: root
    readonly property bool windowShowing: UiWindow.showing
    objectName: "callOverlayRoot"
    property bool minimized: false
    property bool splitView: false
    property bool deviceMenuOpen: false
    property string selectedScreenId: ""
    onDeviceMenuOpenChanged: if (deviceMenuOpen && ZaloClient.calls) ZaloClient.calls.refreshDevicesAsync()
    property real pipX: -1
    property real pipY: 56
    readonly property string phase: ZaloClient.calls ? ZaloClient.calls.phase : ""
    readonly property bool screenShareOn: !!(ZaloClient.calls && ZaloClient.calls.screenShareOn)
    readonly property bool screenSharePending: !!(ZaloClient.calls && ZaloClient.calls.screenSharePending)
    readonly property bool screenPickerOpen: !!(ZaloClient.calls && ZaloClient.calls.screenPickerOpen)
    readonly property bool weakNetwork: !!(ZaloClient.calls && ZaloClient.calls.weakNetwork)
    readonly property ZVideoView peerVideoView: peerVideo.item as ZVideoView
    readonly property ZVideoView localVideoView: selfVideo.item as ZVideoView
    readonly property list<var> emptyMemberAvatars: []

    function firstScreenSourceId(): string {
        if (!ZaloClient.calls) return "";
        const list = ZaloClient.calls.screenSources;
        if (list.length > 0 && list[0].sourceId.length > 0) return list[0].sourceId;
        return "";
    }

    onScreenPickerOpenChanged: {
        if (screenPickerOpen) {
            root.minimized = false;
            root.deviceMenuOpen = false;
            root.selectedScreenId = root.firstScreenSourceId();
        }
    }
    readonly property bool groupVideoShown: !!(ZaloClient.calls && ZaloClient.calls.isGroup && root.phase !== "ended"
                                               && ((ZaloClient.calls.groupMembers.length > 0)
                                                   || (ZaloClient.calls.groupVideoSources.length > 0)))
    readonly property bool peerVideoShown: root.groupVideoShown
                                           || !!(ZaloClient.calls && ZaloClient.calls.peerVideoActive
                                                 && (ZaloClient.calls.peerSharing || !ZaloClient.calls.peerCamOff))
    readonly property bool hasLocalVideo: !!(ZaloClient.calls && (ZaloClient.calls.cameraOn || ZaloClient.calls.screenShareOn))
    readonly property bool hasAnyVideo: root.peerVideoShown || root.hasLocalVideo
    readonly property bool isSplitActive: !root.minimized && root.splitView && root.peerVideoShown && root.hasLocalVideo
                                          && !root.groupVideoShown
    readonly property bool splitStacked: root.height > root.width
    readonly property int selfViewWidth: Math.min(200, Math.round(root.width * 0.4))
    readonly property real controlBarHeight: bar.height
    visible: phase.length > 0
    z: 2000

    onPhaseChanged: {
        if (phase === "incoming" || phase === "ended" || phase === "") {
            root.minimized = false;
            root.splitView = false;
            root.deviceMenuOpen = false;
        }
    }
    onScreenShareOnChanged: {
        if (screenShareOn && !(ZaloClient.calls && ZaloClient.calls.isGroup)) root.minimized = true;
        else if (!screenShareOn && !!(ZaloClient.calls && ZaloClient.calls.cameraError.length > 0)) root.minimized = false;
    }
    onMinimizedChanged: if (minimized) root.deviceMenuOpen = false

    property double now: TextUtils.nowMs()
    Timer {
        interval: 1000
        repeat: true
        running: root.phase === "connected" && root.windowShowing
        triggeredOnStart: true
        onTriggered: root.now = TextUtils.nowMs()
    }

    function twoDigits(n: real): string {
        const v = n % 100;
        return v < 10 ? "0" + v : "" + v;
    }

    function durationText(): string {
        if (!ZaloClient.calls || ZaloClient.calls.since <= 0) return "";
        const s = Math.max(0, Math.floor((root.now - ZaloClient.calls.since) / 1000));
        const m = Math.floor(s / 60);
        return root.twoDigits(m) + ":" + root.twoDigits(s % 60);
    }

    function clockText(seconds: int): string {
        const s = Math.max(0, seconds);
        const m = Math.floor(s / 60);
        return root.twoDigits(m) + ":" + root.twoDigits(s % 60);
    }

    function joinNames(count: int, notice: bool): string {
        let out = "";
        for (let i = 0; i < count; ++i) {
            const name = notice ? ZaloClient.calls.noticeNameAt(i) : ZaloClient.calls.statusNameAt(i);
            if (i > 0) out += ", ";
            out += name.length > 0 ? name : I18n.t("Thành viên", "Participant");
        }
        return out;
    }

    function statusLabel(code: string, notice: bool): string {
        const inviterName = notice ? ZaloClient.calls.noticeInviter : ZaloClient.calls.statusInviter;
        const count = notice ? ZaloClient.calls.noticeCount : ZaloClient.calls.statusCount;
        const duration = notice ? ZaloClient.calls.noticeDuration : ZaloClient.calls.statusDuration;
        const nameCount = notice ? ZaloClient.calls.noticeNameCount : ZaloClient.calls.statusNameCount;
        const inviter = inviterName.length > 0 ? inviterName : I18n.t("Ai đó", "Someone");
        switch (code) {
        case "ringing":
        case "groupRinging": return I18n.t("Đang đổ chuông...", "Ringing...");
        case "endedWithDuration": return I18n.t("Cuộc gọi đã kết thúc", "Call ended") + " · " + clockText(duration);
        case "disconnected": return I18n.t("Mất kết nối với bộ gọi điện", "Lost connection to the call engine");
        case "recipientUnreachable": return I18n.t("Người nhận không liên lạc được", "The recipient can't be reached");
        case "recipientNoAnswer": return I18n.t("Người nhận không trả lời", "No answer");
        case "memberNoAnswer": return (inviterName.length > 0 ? inviterName : I18n.t("Một thành viên", "A member")) + I18n.t(" không trả lời", " did not answer");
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
            return I18n.t("%1 người: Bạn, %2", "%1 people: You, %2").arg(count).arg(joinNames(nameCount, notice));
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
        var isVid = !!(ZaloClient.calls && ZaloClient.calls.isVideo);
        var isGrp = !!(ZaloClient.calls && ZaloClient.calls.isGroup);
        if (root.phase === "connected" && !isGrp) return "";
        var label = ZaloClient.calls && ZaloClient.calls.statusCode.length > 0 ? statusLabel(ZaloClient.calls.statusCode, false) : "";
        if (label.length > 0) return label;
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
            if (ZaloClient.calls) ZaloClient.calls.hangup();
        }
    }

    Timer {
        interval: 4500
        running: root.phase === "ended"
        onTriggered: {
            if (ZaloClient.calls) ZaloClient.calls.hangup();
        }
    }

    component PillButton: Item {
        id: pbRoot
        property real pillWidth: Math.min(76, Math.max(44, Math.floor((root.width - 72) / 7)))
        width: pillWidth
        height: Theme.dp(56)
        property alias tip: pb.tip
        property alias icon: pb.icon
        property alias on: pb.on
        signal clicked()

        Rectangle {
            id: pb
            anchors.centerIn: parent
            opacity: enabled ? 1.0 : 0.4
            property string icon: ""
            property string tip: ""
            property bool on: false
            width: pbRoot.pillWidth
            height: Theme.dp(40)
            radius: height / 2
            color: pbMouse.containsMouse ? "#42FFFFFF" : "#29FFFFFF"
            border.color: "#2EFFFFFF"
            border.width: 1
            ZIcon {
                anchors.centerIn: parent
                name: pb.icon
                size: 22
                color: pb.on ? "#E5383B" : "#FFFFFF"
            }
            MouseArea {
                id: pbMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: pbRoot.clicked()
            }
            ZTip {
                shown: pbMouse.containsMouse && pbRoot.tip.length > 0
                openDelay: 400
                text: pbRoot.tip
            }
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
        ZTip {
            shown: mbMouse.containsMouse && mb.tip.length > 0
            openDelay: 400
            text: mb.tip
        }
    }

    component OverlayActionButton: T.Button {
        id: oab
        property string iconName: ""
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
            color: oab.hovered ? "#45FFFFFF" : "#29FFFFFF"
            border.color: oab.activeFocus ? Theme.zaloBlue : "#35FFFFFF"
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
                    color: "#FFFFFF"
                }
                Text {
                    textFormat: Text.PlainText
                    text: oab.text
                    color: "#FFFFFF"
                    font: oab.font
                }
            }
        }
    }

    function deviceLabels(devices: var, defaultLabel: string): var {
        const labels = [defaultLabel];
        if (!devices) return labels;
        for (let i = 0; i < devices.length; ++i) labels.push(devices[i].name);
        return labels;
    }

    function deviceIndexOf(devices: var, selectedId: string): int {
        if (selectedId.length === 0 || !devices) return 0;
        for (let i = 0; i < devices.length; ++i) {
            if (devices[i].deviceId === selectedId) return i + 1;
        }
        return 0;
    }

    function deviceIdAt(devices: var, index: int): string {
        if (!devices) return "";
        return index <= 0 || index > devices.length ? "" : devices[index - 1].deviceId;
    }

    component DeviceSection: RowLayout {
        id: devSection
        property string iconName: ""
        property string labelText: ""
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp(6)
        spacing: Theme.dp(6)
        ZIcon { name: devSection.iconName; size: 15; color: ThemeManager.secondaryTextColor }
        Text {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: devSection.labelText
            color: ThemeManager.secondaryTextColor
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }

    component CircleButton: Rectangle {
        id: rb
        property string icon: ""
        property string tip: ""
        property color tint: "#E5383B"
        signal clicked()
        readonly property color hoverTint: Qt.lighter(rb.tint, 1.15)
        width: Theme.dp(56)
        height: Theme.dp(56)
        radius: width / 2
        color: rbMouse.containsMouse ? rb.hoverTint : rb.tint
        ZIcon {
            anchors.centerIn: parent
            name: rb.icon
            size: 28
            color: "#FFFFFF"
        }
        MouseArea {
            id: rbMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: rb.clicked()
        }
        ZTip {
            shown: rbMouse.containsMouse && rb.tip.length > 0
            openDelay: 400
            text: rb.tip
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
        height: root.minimized ? (root.hasAnyVideo ? Theme.dp(200) : Theme.dp(96)) : root.height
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
            onPressed: function(mouse) {
                startPipX = callCard.x;
                startPipY = callCard.y;
                pressMouseX = callCard.x + mouse.x;
                pressMouseY = callCard.y + mouse.y;
            }
            onPositionChanged: function(mouse) {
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
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.bottomMargin: root.minimized ? 44 : 0
            clip: true

            Item {
                id: bgBlurContainer
                width: 256
                height: 256
                anchors.centerIn: parent
                scale: Math.max((stage.width + 120) / 256, (stage.height + 120) / 256, 1)
                visible: !root.minimized && !root.peerVideoShown
                         && !(ZaloClient.calls && ZaloClient.calls.isGroup)
                         && bgAvatar.status === Image.Ready

                Image {
                    id: bgAvatar
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectCrop
                    source: (!root.minimized && !root.peerVideoShown && root.visible && root.phase !== ""
                             && root.phase !== "ended"
                             && !(ZaloClient.calls && ZaloClient.calls.isGroup)
                             && ZaloClient.calls && ZaloClient.calls.peerAvatar.length > 0)
                            ? "image://avatar/" + TextUtils.urlEncode(ZaloClient.calls.peerAvatar) : ""
                    sourceSize.width: 256
                    sourceSize.height: 256
                    visible: !ZaloClient.effectsAvailable || blurLoader.status !== Loader.Ready
                }
                Loader {
                    id: blurLoader
                    anchors.fill: bgAvatar
                    active: ZaloClient.effectsAvailable && !root.minimized && !root.peerVideoShown
                            && bgAvatar.status === Image.Ready && GraphicsInfo.api !== GraphicsInfo.Software
                    visible: active && status === Loader.Ready
                    source: "../common/ZBlurEffect.qml"
                    Binding {
                        target: blurLoader.item
                        property: "source"
                        value: bgAvatar
                    }
                }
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
                onLoaded: if (ZaloClient.calls) ZaloClient.calls.setPeerVideoSink(root.peerVideoView.videoSink)
                onActiveChanged: if (!active && ZaloClient.calls) ZaloClient.calls.setPeerVideoSink(null)
            }
            Connections {
                target: peerVideo.item
                function onVideoSinkChanged(): void {
                    if (ZaloClient.calls && root.peerVideoView) ZaloClient.calls.setPeerVideoSink(root.peerVideoView.videoSink);
                }
            }

            Item {
                id: groupVideoGrid
                objectName: "groupVideoGrid"
                anchors.fill: parent
                visible: !root.minimized && root.phase !== "ended" && groupTiles.count > 0
                readonly property real spacing: Theme.dp(8)
                readonly property int columns: Math.max(1, Math.ceil(Math.sqrt(groupTiles.count)))
                readonly property int rowsCount: Math.max(1, Math.ceil(groupTiles.count / groupVideoGrid.columns))
                readonly property int focusSid: viewMode === "spotlight" ? pinnedSid : (viewMode === "auto" ? presenterSid : 0)
                readonly property bool spotlight: focusSid !== 0
                readonly property real mainWidth: spotlight ? Math.round((width - spacing) * 0.74) : width
                readonly property real stripWidth: spotlight ? width - mainWidth - spacing : 0
                readonly property real cellWidth: (width - spacing * (columns - 1)) / columns
                readonly property real cellHeight: (height - spacing * (rowsCount - 1)) / rowsCount
                readonly property int stripCount: Math.max(1, groupTiles.count - 1)
                readonly property real stripCellHeight: (height - spacing * (stripCount - 1)) / stripCount
                property string viewMode: "auto"
                property int pinnedSid: 0
                property int presenterSid: 0
                property string lastSids: ""
                property int featuredIndex: 0
                property int featuredSid: 0
                property bool featuredHasVideo: false

                function pinTile(sid: int): void {
                    groupVideoGrid.pinnedSid = sid;
                    groupVideoGrid.viewMode = "spotlight";
                    groupVideoGrid.rebuildTiles();
                }

                function showAll(): void {
                    groupVideoGrid.viewMode = "grid";
                    groupVideoGrid.pinnedSid = 0;
                    groupVideoGrid.rebuildTiles();
                }

                function computeFeaturedIndex(): int {
                    if (groupVideoGrid.spotlight) {
                        for (let i = 0; i < groupTiles.count; ++i) {
                            if (groupTiles.get(i).sid === groupVideoGrid.focusSid) return i;
                        }
                    }
                    for (let i = 0; i < groupTiles.count; ++i) {
                        if (groupTiles.get(i).shared) return i;
                    }
                    for (let i = 0; i < groupTiles.count; ++i) {
                        if (groupTiles.get(i).hasVideo) return i;
                    }
                    return 0;
                }

                ListModel {
                    id: groupTiles
                }

                function putTile(index: int, sid: int, name: string, avatar: string, hasVideo: bool, camOff: bool, shared: bool, memberState: string, muted: bool, stripIndex: int, sameLayout: bool): void {
                    const row = { sid: sid, name: name, avatar: avatar, hasVideo: hasVideo, camOff: camOff, shared: shared, memberState: memberState, muted: muted, stripIndex: stripIndex };
                    if (sameLayout) groupTiles.set(index, row);
                    else groupTiles.append(row);
                }

                function rebuildTiles(): void {
                    if (!ZaloClient.calls) return;
                    const rows = ZaloClient.calls.groupTileRows();
                    const sids = ZaloClient.calls.groupTileKey();
                    const sameLayout = groupVideoGrid.lastSids === sids && groupTiles.count === rows.length;
                    groupVideoGrid.lastSids = sids;
                    if (!sameLayout) groupTiles.clear();
                    let presenter = 0;
                    let pinnedFound = false;
                    for (let i = 0; i < rows.length; ++i) {
                        if (rows[i].shared && presenter === 0) presenter = rows[i].sid;
                        if (rows[i].sid === groupVideoGrid.pinnedSid) pinnedFound = true;
                    }
                    if (presenter !== 0 && presenter !== groupVideoGrid.presenterSid) {
                        groupVideoGrid.pinnedSid = 0;
                        groupVideoGrid.viewMode = "auto";
                    }
                    groupVideoGrid.presenterSid = presenter;
                    if (!pinnedFound && groupVideoGrid.pinnedSid !== 0) {
                        groupVideoGrid.pinnedSid = 0;
                        groupVideoGrid.viewMode = "auto";
                    }
                    let stripCounter = 0;
                    for (let i = 0; i < rows.length; ++i) {
                        const row = rows[i];
                        const isStrip = groupVideoGrid.spotlight && row.sid !== groupVideoGrid.focusSid;
                        const stripIndex = isStrip ? stripCounter : 0;
                        if (isStrip) stripCounter += 1;
                        groupVideoGrid.putTile(i, row.sid, row.name, row.avatar, row.hasVideo, row.camOff, row.shared, row.memberState, row.muted, stripIndex, sameLayout);
                    }
                    groupVideoGrid.featuredIndex = groupVideoGrid.computeFeaturedIndex();
                    const fi = groupVideoGrid.featuredIndex;
                    groupVideoGrid.featuredSid = groupTiles.count > 0 ? groupTiles.get(fi).sid : 0;
                    groupVideoGrid.featuredHasVideo = groupTiles.count > 0 && groupTiles.get(fi).hasVideo;
                }

                Connections {
                    target: ZaloClient.calls
                    function onStateChanged(): void { groupVideoGrid.rebuildTiles(); }
                    function onGroupVideoChanged(): void { groupVideoGrid.rebuildTiles(); }
                    function onCameraStateChanged(): void { groupVideoGrid.rebuildTiles(); }
                }
                Component.onCompleted: rebuildTiles()

                Repeater {
                    model: groupTiles
                    delegate: Item {
                        id: memberTile
                        required property int index
                        required property int sid
                        required property string name
                        required property string avatar
                        required property bool hasVideo
                        required property bool camOff
                        required property bool shared
                        required property string memberState
                        required property bool muted
                        required property int stripIndex
                        readonly property bool isPinned: groupVideoGrid.spotlight && memberTile.sid === groupVideoGrid.focusSid
                        readonly property int src: memberTile.sid
                        function bindVideoSink(): void {
                            if (!ZaloClient.calls || !memberTile.memberVideoView) return;
                            if (memberTile.sid === -1) ZaloClient.calls.setLocalVideoSink(memberTile.memberVideoView.videoSink);
                            else ZaloClient.calls.setMemberVideoSink(memberTile.src, memberTile.memberVideoView.videoSink);
                        }
                        function unbindVideoSink(): void {
                            if (!ZaloClient.calls) return;
                            if (memberTile.sid === -1) ZaloClient.calls.setLocalVideoSink(null);
                            else ZaloClient.calls.setMemberVideoSink(memberTile.src, null);
                        }
                        readonly property ZVideoView memberVideoView: memberVideo.item as ZVideoView
                        width: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.mainWidth : groupVideoGrid.stripWidth) : groupVideoGrid.cellWidth
                        height: groupVideoGrid.spotlight ? (memberTile.isPinned ? groupVideoGrid.height : groupVideoGrid.stripCellHeight) : groupVideoGrid.cellHeight
                        x: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : groupVideoGrid.mainWidth + groupVideoGrid.spacing) : (memberTile.index % groupVideoGrid.columns) * (groupVideoGrid.cellWidth + groupVideoGrid.spacing)
                        y: groupVideoGrid.spotlight ? (memberTile.isPinned ? 0 : memberTile.stripIndex * (groupVideoGrid.stripCellHeight + groupVideoGrid.spacing)) : Math.floor(memberTile.index / groupVideoGrid.columns) * (groupVideoGrid.cellHeight + groupVideoGrid.spacing)

                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.dp(8)
                            color: "#3C4043"
                            visible: !memberTile.hasVideo

                            ZAvatar {
                                anchors.centerIn: parent
                                size: Math.min(parent.width, parent.height) * 0.4
                                avatarUrl: memberTile.avatar
                                name: memberTile.name
                            }
                        }

                        Timer {
                            id: bindTileSinkTimer
                            interval: 0
                            onTriggered: memberTile.bindVideoSink()
                        }
                        Loader {
                            id: memberVideo
                            anchors.fill: parent
                            active: memberTile.hasVideo && !root.minimized
                            source: "../common/ZVideoView.qml"
                            onLoaded: bindTileSinkTimer.restart()
                            onActiveChanged: if (!active) memberTile.unbindVideoSink()
                        }
                        Connections {
                            target: memberVideo.item
                            function onVideoSinkChanged(): void {
                                memberTile.bindVideoSink();
                            }
                        }
                        Component.onDestruction: memberTile.unbindVideoSink()

                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.dp(8)
                            color: "#00000000"
                            border.width: memberTile.isPinned ? Theme.dp(2) : 0
                            border.color: Theme.zaloBlue
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: groupVideoGrid.pinTile(memberTile.sid)
                        }

                        Text {
                            visible: memberTile.memberState !== "incall"
                            textFormat: Text.PlainText
                            text: I18n.t("Chưa vào cuộc gọi", "Not joined yet")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: "#FFFFFF"
                            x: (parent.width - width) / 2
                            y: parent.height / 2 + Math.min(parent.width, parent.height) * 0.3
                        }

                        Rectangle {
                            anchors.left: parent.left
                            anchors.bottom: parent.bottom
                            anchors.margins: Theme.dp(8)
                            width: badgeRow.implicitWidth + Theme.dp(14)
                            height: badgeRow.implicitHeight + Theme.dp(6)
                            radius: height / 2
                            color: "#99000000"
                            Row {
                                id: badgeRow
                                anchors.centerIn: parent
                                spacing: Theme.dp(6)
                                ZIcon {
                                    visible: memberTile.shared
                                    name: "screen_share"
                                    size: 14
                                    color: "#FFFFFF"
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                ZIcon {
                                    visible: memberTile.muted
                                    name: "mic_off"
                                    size: 14
                                    color: "#FFFFFF"
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                ZIcon {
                                    visible: memberTile.camOff
                                    name: "camera_off"
                                    size: 14
                                    color: "#FFFFFF"
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    id: memberNameText
                                    text: memberTile.shared ? I18n.t("Màn hình chia sẻ", "Shared screen") : (memberTile.sid === -1 ? I18n.t("Bạn", "You") : memberTile.name)
                                    textFormat: Text.PlainText
                                    elide: Text.ElideRight
                                    width: Math.min(implicitWidth, Theme.dp(160))
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                    color: "#FFFFFF"
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                visible: !root.minimized && groupVideoGrid.presenterSid !== 0 && groupVideoGrid.viewMode === "auto"
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: Theme.dp(10)
                height: Theme.dp(30)
                width: presentText.implicitWidth + Theme.dp(28)
                radius: height / 2
                color: "#CC202124"

                Text {
                    id: presentText
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: I18n.t("Đang chia sẻ màn hình", "Screen is being shared")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: "#FFFFFF"
                }
            }

            Item {
                id: miniFeatured
                objectName: "callMiniFeatured"
                anchors.fill: parent
                visible: root.minimized && groupVideoGrid.featuredHasVideo && groupVideoGrid.featuredSid !== 0
                readonly property int sid: groupVideoGrid.featuredSid
                readonly property ZVideoView featuredView: miniFeaturedVideo.item as ZVideoView
                property int boundSid: 0

                function unbindSink(): void {
                    if (boundSid !== 0 && ZaloClient.calls) ZaloClient.calls.setMemberVideoSink(boundSid, null);
                    boundSid = 0;
                }

                function bindSink(): void {
                    if (!ZaloClient.calls) return;
                    if (boundSid !== sid) unbindSink();
                    if (sid === 0 || !featuredView) return;
                    boundSid = sid;
                    ZaloClient.calls.setMemberVideoSink(sid, featuredView.videoSink);
                }

                onSidChanged: bindSink()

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

            Text {
                textFormat: Text.PlainText
                visible: !ZaloClient.multimediaAvailable && !!ZaloClient.calls && ZaloClient.calls.peerVideoActive && !root.minimized
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 120
                width: Math.min(parent.width - 48, 420)
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: I18n.t("Máy này chưa hiển thị được video nên cuộc gọi chỉ có âm thanh.",
                             "Video can't be shown on this computer, so the call is audio-only.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: "#FFFFFF"
            }

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.margins: Theme.dp(14)
                visible: !root.minimized && root.phase === "connected"
                height: Theme.dp(34)
                width: callTimerText.implicitWidth + Theme.dp(24)
                radius: height / 2
                color: "#99000000"

                Text {
                    id: callTimerText
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: root.durationText()
                    color: "#42D58C"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                }
            }

            Text {
                id: weakNetworkLabel
                textFormat: Text.PlainText
                anchors.left: stage.left
                anchors.top: stage.top
                anchors.leftMargin: 17
                anchors.topMargin: 30
                visible: !root.minimized && root.phase === "connected" && root.weakNetwork
                text: I18n.t("Mạng yếu", "Weak connection")
                color: "#FFB020"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                font.weight: Font.Medium
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 10
                visible: root.minimized && !root.hasAnyVideo
                ZAvatar {
                    size: 36
                    isGroup: !!(ZaloClient.calls && ZaloClient.calls.isGroup)
                    avatarUrl: ZaloClient.calls ? ZaloClient.calls.peerAvatar : ""
                    name: ZaloClient.calls ? ZaloClient.calls.peerName : ""
                    memberAvatars: ZaloClient.calls ? ZaloClient.calls.peerMemberAvatars : root.emptyMemberAvatars
                    memberCount: ZaloClient.calls ? ZaloClient.calls.peerMemberCount : 0
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: ZaloClient.calls ? ZaloClient.calls.peerName : ""
                        elide: Text.ElideRight
                        color: "#FFFFFF"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                    }
                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: root.phase === "connected" ? root.durationText() : root.phaseText()
                        elide: Text.ElideRight
                        color: root.phase === "connected" ? "#42D58C" : "#CFD3D8"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.Medium
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                visible: !root.minimized && !root.peerVideoShown
            width: Math.min(parent.width - 32, 420)
            spacing: 10

            Item {
                id: avatarBox
                visible: !(ZaloClient.calls && ZaloClient.calls.isGroup) || root.phase === "ended" || root.phase === "incoming"
                readonly property int d: root.phase === "connected" ? 160 : 125
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: callAvatar.scaledSize
                Layout.preferredHeight: callAvatar.scaledSize
                ZAvatar {
                    id: callAvatar
                    anchors.centerIn: parent
                    size: avatarBox.d
                    isGroup: !!(ZaloClient.calls && ZaloClient.calls.isGroup)
                    avatarUrl: ZaloClient.calls ? ZaloClient.calls.peerAvatar : ""
                    name: ZaloClient.calls ? ZaloClient.calls.peerName : ""
                    memberAvatars: ZaloClient.calls ? ZaloClient.calls.peerMemberAvatars : root.emptyMemberAvatars
                    memberCount: ZaloClient.calls ? ZaloClient.calls.peerMemberCount : 0
                }
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: "transparent"
                    border.width: 6
                    border.color: "#8C969696"
                    visible: root.phase !== "connected" && !(ZaloClient.calls && ZaloClient.calls.isGroup)
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: ZaloClient.calls ? ZaloClient.calls.peerName : ""
                elide: Text.ElideRight
                color: "#FFFFFF"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontHeadline
                font.weight: Font.DemiBold
            }
            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                visible: text.length > 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: root.phaseText()
                color: "#CFD3D8"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontTitle
            }
            Rectangle {
                id: plainMediaStrip
                readonly property bool show: !!ZaloClient.calls && ZaloClient.calls.plainMedia && root.phase === "connected"
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.min(420, root.width - 32)
                Layout.preferredWidth: plainMediaText.implicitWidth + 24
                Layout.preferredHeight: plainMediaText.implicitHeight + 12
                visible: show
                radius: 10
                color: "#D9B37400"
                Text {
                    id: plainMediaText
                    textFormat: Text.PlainText
                    anchors.fill: parent
                    anchors.margins: 6
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    text: I18n.t("Cuộc gọi nhóm này không được mã hóa", "This group call is not encrypted")
                    wrapMode: Text.Wrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }
            Rectangle {
                id: noticeStrip
                readonly property string label: ZaloClient.calls && ZaloClient.calls.noticeCode.length > 0 && root.phase !== "ended"
                                                ? root.statusLabel(ZaloClient.calls.noticeCode, true) : ""
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: Math.min(420, root.width - 32)
                Layout.preferredWidth: noticeText.implicitWidth + 24
                Layout.preferredHeight: noticeText.implicitHeight + 12
                visible: label.length > 0
                radius: 10
                color: "#D9D93333"
                Text {
                    textFormat: Text.PlainText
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
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls && ZaloClient.calls.peerMuted && root.phase === "connected")
                Layout.preferredHeight: 26
                Layout.preferredWidth: noteText.implicitWidth + 20
                radius: 13
                color: "#B2000000"
                Text {
                    id: noteText
                    anchors.centerIn: parent
                    text: I18n.t("Người kia đang tắt micro", "The other person is muted")
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo && ZaloClient.calls.peerCamOff && root.phase === "connected")
                Layout.preferredHeight: 26
                Layout.preferredWidth: camNoteText.implicitWidth + 20
                radius: 13
                color: "#B2000000"
                Text {
                    id: camNoteText
                    anchors.centerIn: parent
                    text: I18n.t("Người kia đã tắt camera", "The other person turned off camera")
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls && (ZaloClient.calls.held || ZaloClient.calls.peerHeld) && root.phase === "connected")
                Layout.preferredHeight: 26
                Layout.preferredWidth: holdNoteText.implicitWidth + 20
                radius: 13
                color: "#B2000000"
                Text {
                    id: holdNoteText
                    anchors.centerIn: parent
                    textFormat: Text.PlainText
                    text: ZaloClient.calls && ZaloClient.calls.held ? I18n.t("Bạn đang giữ máy", "You put the call on hold") : I18n.t("Người kia đang giữ máy", "The other person put the call on hold")
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                visible: !!(ZaloClient.calls && ZaloClient.calls.upgradeRequest && !ZaloClient.calls.isVideo && root.phase === "connected")
                Layout.preferredHeight: 44
                Layout.preferredWidth: upgradeRow.implicitWidth + 24
                radius: 22
                color: "#D9000000"
                Row {
                    id: upgradeRow
                    anchors.centerIn: parent
                    spacing: 10
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: I18n.t("Người kia muốn chuyển sang video", "The other person wants to switch to video")
                        color: "#FFFFFF"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                    }
                    ZButton {
                        variant: "secondary"
                        text: I18n.t("Từ chối", "Decline")
                        onClicked: if (ZaloClient.calls) ZaloClient.calls.respondVideoUpgrade(false)
                    }
                    ZButton {
                        variant: "primary"
                        text: I18n.t("Đồng ý", "Accept")
                        onClicked: if (ZaloClient.calls) ZaloClient.calls.respondVideoUpgrade(true)
                    }
                }
            }

            Row {
                Layout.alignment: Qt.AlignHCenter
                Layout.maximumWidth: parent.width
                clip: true
                spacing: 12
                visible: !!(ZaloClient.calls && ZaloClient.calls.isGroup && ZaloClient.calls.groupMembers.length > 0)

                Repeater {
                    model: ZaloClient.calls ? ZaloClient.calls.groupMembers : 0
                    delegate: Column {
                        id: partCol
                        required property int index
                        required property CallMemberView modelData
                        visible: partCol.index < 6
                        spacing: Theme.dp(4)
                        Item {
                            width: Theme.dp(48)
                            height: Theme.dp(48)
                            anchors.horizontalCenter: parent.horizontalCenter
                            ZAvatar {
                                anchors.fill: parent
                                size: 48
                                avatarUrl: partCol.modelData.avatar
                                name: partCol.modelData.name
                            }
                            Rectangle {
                                visible: partCol.modelData.muted
                                width: Theme.dp(16)
                                height: Theme.dp(16)
                                radius: Theme.dp(8)
                                anchors.top: parent.top
                                anchors.right: parent.right
                                color: "#99000000"
                                ZIcon {
                                    anchors.centerIn: parent
                                    name: "mic_off"
                                    size: 11
                                    color: "#FFFFFF"
                                }
                            }
                            Rectangle {
                                width: Theme.dp(14)
                                height: Theme.dp(14)
                                radius: Theme.dp(7)
                                anchors.bottom: parent.bottom
                                anchors.right: parent.right
                                color: partCol.modelData.state === "incall" ? "#34C759" : (partCol.modelData.state === "calling" || partCol.modelData.state === "ringing" ? "#FF9500" : "#8E8E93")
                                border.width: 2
                                border.color: "#000000"
                            }
                        }
                        Text {
                            font.family: Theme.fontFamily
                            textFormat: Text.PlainText
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: partCol.modelData.lastWord
                            font.pixelSize: Theme.fontCaption
                            color: "#FFFFFF"
                            elide: Text.ElideRight
                            width: 56
                            horizontalAlignment: Text.AlignHCenter
                        }
                        Text {
                            visible: partCol.modelData.state !== "incall"
                            textFormat: Text.PlainText
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: I18n.t("Chưa vào", "Not joined")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            color: "#FF9500"
                            width: 56
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                }
            }
        }

        Rectangle {
            id: selfView
            x: root.isSplitActive
               ? (root.splitStacked ? 0 : stage.width / 2)
               : (parent.width - width - (root.minimized ? (root.peerVideoShown ? 6 : 0) : 16))
            y: root.isSplitActive
               ? (root.splitStacked ? stage.height / 2 : 0)
               : (parent.height - height - (root.minimized ? (root.peerVideoShown ? 6 : 0) : 96))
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
            visible: !!(ZaloClient.calls && !ZaloClient.calls.isGroup && (ZaloClient.calls.cameraOn || ZaloClient.calls.screenShareOn) && root.phase !== "ended")
            clip: true
            Loader {
                id: selfVideo
                anchors.fill: parent
                active: ZaloClient.multimediaAvailable && root.hasLocalVideo && !(ZaloClient.calls && ZaloClient.calls.isGroup)
                onActiveChanged: if (!active && ZaloClient.calls && !ZaloClient.calls.isGroup) ZaloClient.calls.setLocalVideoSink(null)
                source: active ? "../common/ZVideoView.qml" : ""
                transform: Scale { origin.x: selfVideo.width / 2; xScale: ZaloClient.calls && ZaloClient.calls.screenShareOn ? 1 : -1 }
                Binding {
                    target: selfVideo.item
                    property: "fillMode"
                    value: ZaloClient.calls && ZaloClient.calls.screenShareOn ? VideoOutput.PreserveAspectFit : VideoOutput.PreserveAspectCrop
                }
                onLoaded: if (ZaloClient.calls) ZaloClient.calls.setLocalVideoSink(root.localVideoView.videoSink);
            }
            Connections {
                target: selfVideo.item
                function onVideoSinkChanged(): void {
                    if (ZaloClient.calls && root.localVideoView) ZaloClient.calls.setLocalVideoSink(root.localVideoView.videoSink);
                }
            }
        }

        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 12
            height: 26
            width: peerShareLabel.implicitWidth + 24
            radius: 13
            color: "#B2000000"
            visible: !root.minimized && !!(ZaloClient.calls && ZaloClient.calls.peerSharing && root.phase === "connected")
            Text {
                id: peerShareLabel
                anchors.centerIn: parent
                text: I18n.t("Người kia đang chia sẻ màn hình", "The other person is sharing their screen")
                color: "#FFFFFF"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.weight: Font.Medium
            }
        }

        Row {
            id: topActions
            z: 5
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(8)
            visible: !root.minimized && root.phase !== "incoming" && root.phase !== "ended"

            OverlayActionButton {
                id: callLayoutBtn
                objectName: "callLayoutBtn"
                visible: root.peerVideoShown && root.hasLocalVideo && !root.groupVideoShown
                iconName: "sidebar_panel"
                text: root.splitView ? I18n.t("Khung chuẩn", "Standard") : I18n.t("Chia đôi", "Split")
                onClicked: root.splitView = !root.splitView
            }

            OverlayActionButton {
                id: callHideTrayBtn
                objectName: "callHideTrayBtn"
                iconName: "window_minimize"
                text: ZaloClient.trayAvailable ? I18n.t("Ẩn xuống khay", "To tray")
                                               : I18n.t("Ẩn cửa sổ", "Hide window")
                onClicked: ZaloClient.hideWindowToTray()
            }

            OverlayActionButton {
                id: callMinimizeBtn
                objectName: "callMinimizeBtn"
                iconName: "pip"
                text: I18n.t("Cửa sổ nhỏ", "Mini window")
                onClicked: root.minimized = true
            }

            OverlayActionButton {
                objectName: "callGridViewBtn"
                visible: root.groupVideoShown && groupVideoGrid.spotlight
                iconName: "grid_view"
                text: I18n.t("Dạng lưới", "Grid view")
                onClicked: groupVideoGrid.showAll()
            }
        }

        Rectangle {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 16
            anchors.topMargin: topActions.visible ? 56 : 16
            width: 240
            height: videoNote.implicitHeight + 20
            radius: 8
            color: "#B2000000"
            visible: !root.minimized && !!(ZaloClient.calls && (ZaloClient.calls.isVideo || ZaloClient.calls.screenShareOn || ZaloClient.calls.cameraError.length > 0)
                        && root.phase !== "ended" && videoNote.text.length > 0)

            Text {
                textFormat: Text.PlainText
                id: videoNote
                anchors.centerIn: parent
                width: parent.width - 20
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                text: {
                    const c = ZaloClient.calls;
                    if (!c) return "";
                    if (!c.videoSupported)
                        return I18n.t("Máy chưa có OpenH264 nên không gửi và xem được hình. Cài gói openh264 (Fedora) hoặc libopenh264 (Ubuntu/Debian) rồi mở lại Zalos. Cuộc gọi này chỉ có âm thanh.",
                                      "OpenH264 is not installed, so no pictures are sent or shown. Install openh264 (Fedora) or libopenh264 (Ubuntu/Debian) and restart Zalos. This call is audio only.");
                    if (c.cameraError === "no_screen")
                        return I18n.t("Không tìm thấy màn hình để chia sẻ.", "No screen found to share.");
                    if (c.isVideo && (c.cameraError === "no_camera" || (!c.cameraAvailable && !c.cameraOn && !c.screenShareOn)))
                        return I18n.t("Không tìm thấy camera: người kia chỉ nghe thấy tiếng.", "No camera found: the other person only hears you.");
                    if (c.cameraError === "screen_capture_unavailable")
                        return I18n.t("Máy này chưa chia sẻ được màn hình, nên không có gì được chia sẻ.",
                                      "Screen sharing isn't available on this computer, so nothing is shared.");
                    if (c.cameraError.length > 0 && c.cameraError !== "no_encoder" && c.cameraError !== "no_camera")
                        return I18n.t("Không mở được camera. Camera có thể đang được ứng dụng khác dùng.",
                                      "Couldn't open the camera. Another app may be using it.");
                    return "";
                }
            color: "#CFD3D8"
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
        }
    }
    }

    Rectangle {
        id: bar
        z: 7
        visible: !root.minimized
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 120
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#00000000" }
            GradientStop { position: 1.0; color: "#73000000" }
        }

        Rectangle {
            visible: controlRow.visible
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 18
            width: controlRow.width + Theme.dp(28)
            height: Theme.dp(72)
            radius: height / 2
            color: "#E6202124"
        }

        Row {
            id: controlRow
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 28
            spacing: root.width < 560 ? 8 : 16
            baselineOffset: 0

            CircleButton {
                visible: root.phase === "incoming"
                icon: "call_end"
                tip: I18n.t("Từ chối", "Decline")
                onClicked: ZaloClient.calls.reject()
            }
            CircleButton {
                visible: root.phase === "incoming" && !!ZaloClient.calls && ZaloClient.calls.canAnswer && ZaloClient.calls.isVideo
                icon: "phone"
                tint: "#0068FF"
                tip: I18n.t("Trả lời không camera", "Answer without camera")
                onClicked: ZaloClient.calls.accept(true)
            }
            CircleButton {
                visible: root.phase === "incoming" && !!ZaloClient.calls && ZaloClient.calls.canAnswer
                icon: ZaloClient.calls && ZaloClient.calls.isVideo ? "camera" : "phone"
                tint: "#2BB673"
                tip: ZaloClient.calls && ZaloClient.calls.isVideo ? I18n.t("Trả lời bằng video", "Answer with video") : I18n.t("Trả lời", "Answer")
                onClicked: ZaloClient.calls.accept(false)
            }
            PillButton {
                visible: root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing"
                icon: ZaloClient.calls && ZaloClient.calls.muted ? "mic_off" : "mic"
                on: !!(ZaloClient.calls && ZaloClient.calls.muted)
                tip: ZaloClient.calls && ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
                onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
            }
            PillButton {
                visible: (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing") && !!ZaloClient.calls
                icon: "record"
                on: !!(ZaloClient.calls && ZaloClient.calls.recording)
                tip: ZaloClient.calls && ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
                onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
            }
            PillButton {
                visible: root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing"
                icon: ZaloClient.calls && ZaloClient.calls.speakerOff ? "volume_off" : "volume"
                on: !!(ZaloClient.calls && ZaloClient.calls.speakerOff)
                tip: ZaloClient.calls && ZaloClient.calls.speakerOff ? I18n.t("Bật loa", "Speaker on") : I18n.t("Tắt loa", "Speaker off")
                onClicked: ZaloClient.calls.setSpeakerOff(!ZaloClient.calls.speakerOff)
            }
            PillButton {
                visible: root.phase === "connected" && !!ZaloClient.calls && !ZaloClient.calls.isGroup
                icon: "pause"
                on: !!(ZaloClient.calls && ZaloClient.calls.held)
                tip: ZaloClient.calls && ZaloClient.calls.held ? I18n.t("Tiếp tục cuộc gọi", "Resume call") : I18n.t("Giữ máy", "Hold call")
                onClicked: if (ZaloClient.calls) ZaloClient.calls.setHold(!ZaloClient.calls.held)
            }
            PillButton {
                visible: root.phase === "connected" && !!ZaloClient.calls && !ZaloClient.calls.isVideo && !ZaloClient.calls.isGroup
                icon: "camera"
                tip: I18n.t("Chuyển sang video", "Switch to video")
                onClicked: if (ZaloClient.calls) ZaloClient.calls.requestVideoUpgrade()
            }
            PillButton {
                visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo) && (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing")
                enabled: !!(ZaloClient.calls && (ZaloClient.calls.cameraAvailable || ZaloClient.calls.cameraOn))
                icon: ZaloClient.calls && ZaloClient.calls.cameraOn ? "camera" : "camera_off"
                on: !(ZaloClient.calls && ZaloClient.calls.cameraOn)
                tip: ZaloClient.calls && ZaloClient.calls.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
                onClicked: ZaloClient.calls.setCamera(!ZaloClient.calls.cameraOn)
            }
            PillButton {
                visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && root.phase === "connected"
                enabled: !!(ZaloClient.calls && (ZaloClient.calls.screenShareAvailable || ZaloClient.calls.screenShareOn || ZaloClient.calls.screenSharePending))
                icon: (root.screenShareOn || root.screenSharePending) ? "stop_screen_share" : "screen_share"
                on: root.screenShareOn || root.screenSharePending
                tip: (root.screenShareOn || root.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
                onClicked: ZaloClient.calls.requestScreenShare()
            }
            PillButton {
                objectName: "callSettingsBtn"
                visible: root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing"
                icon: "settings"
                on: root.deviceMenuOpen
                tip: I18n.t("Thiết bị & âm lượng", "Devices & volume")
                onClicked: root.deviceMenuOpen = !root.deviceMenuOpen
            }
            Item {
                visible: root.phase !== "incoming" && root.phase !== "ended"
                width: Theme.dp(16)
                height: 1
            }
            CircleButton {
                visible: root.phase !== "incoming"
                tint: "#EA4335"
                icon: root.phase === "ended" ? "close" : "call_end"
                tip: root.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
                onClicked: ZaloClient.calls.hangup()
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        z: 6
        enabled: !root.minimized && root.deviceMenuOpen
        visible: enabled
        onClicked: root.deviceMenuOpen = false
    }

    Rectangle {
        id: deviceMenuCard
        objectName: "callDeviceMenu"
        z: 7
        visible: !root.minimized && root.deviceMenuOpen && root.phase !== "ended" && root.phase !== "incoming"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: bar.top
        anchors.bottomMargin: 8
        width: Math.min(340, parent.width - 32)
        height: Math.min(440, Math.max(120, root.height - bar.height - 28), devCol.implicitHeight + Theme.dp(24))
        radius: Theme.dp(8)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        Flickable {
            id: devFlick
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            anchors.fill: parent
            anchors.margins: Theme.dp(12)
            contentHeight: devCol.implicitHeight
            clip: true

            ColumnLayout {
                id: devCol
                width: devFlick.width
                spacing: Theme.dp(6)

                DeviceSection {
                    iconName: "mic"
                    labelText: I18n.t("Micro", "Microphone")
                }

                ZComboBox {
                    objectName: "callMicSelect"
                    Layout.fillWidth: true
                    measureLabels: false
                    model: root.deviceLabels(ZaloClient.calls ? ZaloClient.calls.audioInputDeviceList : null, I18n.t("Mặc định hệ thống", "System default"))
                    currentIndex: root.deviceIndexOf(ZaloClient.calls ? ZaloClient.calls.audioInputDeviceList : null, ZaloClient.calls ? ZaloClient.calls.selectedMicId : "")
                    onActivated: (index) => { if (ZaloClient.calls) ZaloClient.calls.selectAudioDevice("mic", root.deviceIdAt(ZaloClient.calls.audioInputDeviceList, index)); }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(4)
                    spacing: Theme.dp(8)
                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: I18n.t("Tự động điều chỉnh", "Automatic gain")
                        color: ThemeManager.textColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                    }
                    ZSwitch {
                        objectName: "callMicModeToggle"
                        checked: ZaloClient.calls ? ZaloClient.calls.micAutoGain : true
                        onToggled: (value) => { if (ZaloClient.calls) ZaloClient.calls.setMicAutoGain(value); }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(4)
                    spacing: Theme.dp(8)
                    Text {
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: I18n.t("Âm lượng micro", "Microphone volume")
                        color: ThemeManager.secondaryTextColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                    }
                    Text {
                        textFormat: Text.PlainText
                        text: TextUtils.numberText(ZaloClient.calls ? ZaloClient.calls.micVolume : 100) + "%"
                        color: ThemeManager.textColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                    }
                }

                ZSlider {
                    id: micVolumeSlider
                    objectName: "callMicVolumeSlider"
                    Layout.fillWidth: true
                    from: 0
                    to: 1
                    stepSize: 0.01
                    value: (ZaloClient.calls ? ZaloClient.calls.micVolume : 100) / 100.0
                    onMoved: { if (ZaloClient.calls) ZaloClient.calls.setMicVolume(Math.round(micVolumeSlider.value * 100)); }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: Theme.dp(4)
                    radius: height / 2
                    color: ThemeManager.controlBorderColor
                    clip: true

                    Rectangle {
                        id: micMeterFill
                        objectName: "callMicMeterFill"
                        height: parent.height
                        readonly property int dbov: ZaloClient.calls ? Math.max(0, Math.min(60, ZaloClient.calls.micLevel)) : 60
                        width: Math.max(0, Math.min(1, (60 - micMeterFill.dbov) / 60.0)) * parent.width
                        radius: height / 2
                        color: micMeterFill.dbov <= 9 ? ThemeManager.badgeColor : ThemeManager.successColor
                    }
                }


                DeviceSection {
                    iconName: "volume"
                    labelText: I18n.t("Loa", "Speaker")
                }

                ZComboBox {
                    objectName: "callSpeakerSelect"
                    Layout.fillWidth: true
                    measureLabels: false
                    model: root.deviceLabels(ZaloClient.calls ? ZaloClient.calls.audioOutputDeviceList : null, I18n.t("Mặc định hệ thống", "System default"))
                    currentIndex: root.deviceIndexOf(ZaloClient.calls ? ZaloClient.calls.audioOutputDeviceList : null, ZaloClient.calls ? ZaloClient.calls.selectedSpeakerId : "")
                    onActivated: (index) => { if (ZaloClient.calls) ZaloClient.calls.selectAudioDevice("speaker", root.deviceIdAt(ZaloClient.calls.audioOutputDeviceList, index)); }
                }

                DeviceSection {
                    visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo && !ZaloClient.calls.screenShareOn)
                    iconName: "camera"
                    labelText: I18n.t("Camera", "Camera")
                }

                ZComboBox {
                    objectName: "callCameraSelect"
                    visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo && !ZaloClient.calls.screenShareOn)
                    Layout.fillWidth: true
                    measureLabels: false
                    model: root.deviceLabels(ZaloClient.calls ? ZaloClient.calls.cameraDeviceList : null, I18n.t("Tự động (bỏ camera hồng ngoại)", "Automatic (skip IR camera)"))
                    currentIndex: root.deviceIndexOf(ZaloClient.calls ? ZaloClient.calls.cameraDeviceList : null, ZaloClient.calls ? ZaloClient.calls.selectedCameraId : "")
                    onActivated: (index) => { if (ZaloClient.calls) ZaloClient.calls.selectCameraDevice(root.deviceIdAt(ZaloClient.calls.cameraDeviceList, index)); }
                }
            }
        }
    }

    Rectangle {
        id: miniBar
        z: 5
        visible: root.minimized
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Theme.dp(44)
        color: "#D912161E"

        Row {
            anchors.centerIn: parent
            spacing: Theme.dp(10)
            baselineOffset: 0

            MiniButton {
                visible: root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing"
                icon: ZaloClient.calls && ZaloClient.calls.muted ? "mic_off" : "mic"
                on: !!(ZaloClient.calls && ZaloClient.calls.muted)
                tip: ZaloClient.calls && ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
                onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
            }
            MiniButton {
                visible: (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing") && !!ZaloClient.calls
                icon: "record"
                on: !!(ZaloClient.calls && ZaloClient.calls.recording)
                tip: ZaloClient.calls && ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
                onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
            }
            MiniButton {
                visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo) && (root.phase === "connected" || root.phase === "connecting" || root.phase === "outgoing")
                enabled: !!(ZaloClient.calls && (ZaloClient.calls.cameraAvailable || ZaloClient.calls.cameraOn))
                icon: ZaloClient.calls && ZaloClient.calls.cameraOn ? "camera" : "camera_off"
                on: !(ZaloClient.calls && ZaloClient.calls.cameraOn)
                tip: ZaloClient.calls && ZaloClient.calls.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
                onClicked: ZaloClient.calls.setCamera(!ZaloClient.calls.cameraOn)
            }
            MiniButton {
                visible: !!(ZaloClient.calls && ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && root.phase === "connected"
                enabled: !!(ZaloClient.calls && (ZaloClient.calls.screenShareAvailable || ZaloClient.calls.screenShareOn || ZaloClient.calls.screenSharePending))
                icon: (root.screenShareOn || root.screenSharePending) ? "stop_screen_share" : "screen_share"
                on: root.screenShareOn || root.screenSharePending
                tip: (root.screenShareOn || root.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
                onClicked: ZaloClient.calls.requestScreenShare()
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
        onActivated: if (ZaloClient.calls) ZaloClient.calls.closeScreenPicker()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.answer")
        enabled: root.phase === "incoming"
        onActivated: if (ZaloClient.calls) ZaloClient.calls.accept(false)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.decline")
        enabled: root.phase === "incoming"
        onActivated: if (ZaloClient.calls) ZaloClient.calls.reject()
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.toggleMic")
        enabled: root.phase === "connected"
        onActivated: if (ZaloClient.calls) ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.toggleCamera")
        enabled: root.phase === "connected" && !!(ZaloClient.calls && ZaloClient.calls.cameraAvailable)
        onActivated: if (ZaloClient.calls) ZaloClient.calls.setCamera(!ZaloClient.calls.cameraOn)
    }
    Shortcut {
        sequences: ZaloClient.shortcuts.keySequences("call.hangup")
        enabled: root.phase !== "" && root.phase !== "ended" && root.phase !== "incoming"
        onActivated: if (ZaloClient.calls) ZaloClient.calls.hangup()
    }

    MouseArea {
        z: 8
        anchors.fill: parent
        enabled: root.screenPickerOpen && root.phase === "connected"
        visible: enabled
        onClicked: if (ZaloClient.calls) ZaloClient.calls.closeScreenPicker()

        Rectangle {
            anchors.fill: parent
            color: "#99000000"
        }
    }

    Rectangle {
        id: screenPickerCard
        objectName: "callScreenPicker"
        z: 9
        visible: root.screenPickerOpen && root.phase === "connected"
        anchors.centerIn: parent
        width: Math.min(640, root.width - 32)
        height: Math.min(root.height - 40, Math.max(240, pickerHeader.implicitHeight + pickerGrid.implicitHeight + pickerFooter.implicitHeight + 68))
        radius: 14
        color: "#F2151A22"
        border.color: "#45FFFFFF"
        border.width: 1
        clip: true

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 14

            RowLayout {
                id: pickerHeader
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Chọn màn hình để chia sẻ", "Choose a screen to share")
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Rectangle {
                    width: Theme.dp(30)
                    height: Theme.dp(30)
                    radius: width / 2
                    color: pickerCloseMouse.containsMouse ? "#28FFFFFF" : "#14FFFFFF"
                    ZIcon {
                        anchors.centerIn: parent
                        name: "close"
                        size: 16
                        color: "#FFFFFF"
                    }
                    MouseArea {
                        id: pickerCloseMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: if (ZaloClient.calls) ZaloClient.calls.closeScreenPicker()
                    }
                }
            }

            Flickable {
                id: pickerFlick
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: pickerGrid.implicitHeight
                clip: true

                Grid {
                    id: pickerGrid
                    width: pickerFlick.width
                    columns: screenPickerCard.width >= 480 ? 2 : 1
                    spacing: 12

                    Repeater {
                        model: root.screenPickerOpen && ZaloClient.calls ? ZaloClient.calls.screenSources : 0
                        delegate: Rectangle {
                            id: srcCard
                            required property CallScreenSourceView modelData
                            readonly property string sourceId: srcCard.modelData.sourceId
                            readonly property bool isSelected: root.selectedScreenId === sourceId
                            readonly property string previewUrl: srcCard.modelData.preview
                            readonly property bool isAll: srcCard.modelData.isAll
                            readonly property int screenIdx: srcCard.modelData.index + 1
                            readonly property int screenCount: srcCard.modelData.screenCount
                            readonly property int w: srcCard.modelData.width
                            readonly property int h: srcCard.modelData.height
                            readonly property string monName: srcCard.modelData.name
                            objectName: "screenSourceCard_" + sourceId
                            width: pickerGrid.columns > 1 ? Math.floor((pickerGrid.width - pickerGrid.spacing) / pickerGrid.columns) : pickerGrid.width
                            height: Math.round(width * 0.56) + 54
                            radius: 10
                            color: srcMouse.containsMouse ? "#24FFFFFF" : "#14FFFFFF"
                            border.width: isSelected ? 2 : 1
                            border.color: isSelected ? "#0068FF" : "#30FFFFFF"

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 6

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    radius: 6
                                    color: "#0C0F14"
                                    clip: true

                                    Image {
                                        anchors.fill: parent
                                        source: srcCard.previewUrl
                                        fillMode: Image.PreserveAspectFit
                                        cache: false
                                        asynchronous: true
                                        sourceSize.width: 480
                                        visible: srcCard.previewUrl.length > 0
                                    }

                                    ZIcon {
                                        anchors.centerIn: parent
                                        name: "screen_share"
                                        size: 32
                                        color: "#8EA4C2"
                                        visible: srcCard.previewUrl.length === 0
                                    }

                                    Rectangle {
                                        visible: srcCard.isSelected
                                        anchors.top: parent.top
                                        anchors.right: parent.right
                                        anchors.margins: Theme.dp(6)
                                        width: Theme.dp(22)
                                        height: Theme.dp(22)
                                        radius: width / 2
                                        color: "#0068FF"
                                        ZIcon {
                                            anchors.centerIn: parent
                                            name: "check"
                                            size: 14
                                            color: "#FFFFFF"
                                        }
                                    }
                                }

                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: srcCard.isAll
                                          ? I18n.t("Tất cả màn hình", "All monitors")
                                          : (srcCard.modelData.isPrimary
                                             ? I18n.t("Màn hình %1 (Chính)", "Monitor %1 (Primary)").arg(srcCard.screenIdx)
                                             : I18n.t("Màn hình %1", "Monitor %1").arg(srcCard.screenIdx))
                                    color: "#FFFFFF"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: srcCard.isAll
                                          ? I18n.t("%1×%2 · %3 màn hình", "%1×%2 · %3 monitors").arg(srcCard.w).arg(srcCard.h).arg(srcCard.screenCount)
                                          : (srcCard.monName.length > 0
                                             ? (srcCard.monName + " · " + srcCard.w + "×" + srcCard.h)
                                             : (srcCard.w + "×" + srcCard.h))
                                    color: "#9DB2CE"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    elide: Text.ElideRight
                                }
                            }

                            MouseArea {
                                id: srcMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.selectedScreenId = srcCard.sourceId
                                onDoubleClicked: if (ZaloClient.calls) ZaloClient.calls.startScreenShareTarget(srcCard.sourceId)
                            }
                        }
                    }
                }
            }

            RowLayout {
                id: pickerFooter
                Layout.fillWidth: true
                spacing: 10

                Item { Layout.fillWidth: true }

                ZButton {
                    variant: "secondary"
                    text: I18n.t("Hủy", "Cancel")
                    onClicked: if (ZaloClient.calls) ZaloClient.calls.closeScreenPicker()
                }

                ZButton {
                    objectName: "callScreenPickerShareBtn"
                    variant: "primary"
                    enabled: root.selectedScreenId.length > 0
                    text: I18n.t("Chia sẻ", "Share")
                    onClicked: if (ZaloClient.calls && root.selectedScreenId.length > 0) ZaloClient.calls.startScreenShareTarget(root.selectedScreenId)
                }
            }
        }
    }
}
