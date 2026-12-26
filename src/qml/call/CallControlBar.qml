pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Item {
    id: bar
    required property string phase
    required property bool deviceMenuOpen
    required property bool screenShareOn
    required property bool screenSharePending
    property list<var> quickReplies: []
    property Item quickReplyAnchor: null
    signal deviceMenuToggleRequested()

    readonly property bool active: bar.phase === "connected" || bar.phase === "connecting" || bar.phase === "outgoing"
    height: 120

    Rectangle {
        anchors.fill: parent
        visible: bar.phase !== "ended"
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#00000000" }
            GradientStop { position: 1.0; color: "#73000000" }
        }
    }

    onPhaseChanged: quickReplyMenu.close()

    function openQuickReplyMenu(anchor: Item): void {
        bar.quickReplyAnchor = anchor;
        bar.quickReplies = ZaloClient.calls.quickReplyChoices();
        bar.placeQuickReplyMenu();
        quickReplyMenu.open();
    }

    function placeQuickReplyMenu(): void {
        if (bar.quickReplyAnchor === null) return;
        PopupPlacement.placeMenuAtItem(quickReplyMenu, bar.quickReplyAnchor, T.Overlay.overlay, 0, -Theme.dp(6));
    }

    component PillButton: Item {
        id: pbRoot
        property real pillWidth: Math.min(76, Math.max(44, Math.floor((bar.width - 72) / 7)))
        width: pillWidth
        height: Theme.dp(56)
        property alias tooltip: pb.tooltip
        property alias iconName: pb.iconName
        property bool on: false
        signal clicked()

        ZIconButton {
            id: pb
            anchors.centerIn: pbRoot
            opacity: pb.enabled ? 1.0 : 0.4
            width: pbRoot.pillWidth
            height: Theme.dp(40)
            radius: pb.height / 2
            color: "#29FFFFFF"
            hoverColor: "#42FFFFFF"
            borderColor: "#2EFFFFFF"
            borderWidth: 1
            iconSize: 22
            iconColor: pbRoot.on ? "#E5383B" : "#FFFFFF"
            pressedScale: 1.0
            activeFocusOnTab: false
            tooltipDelay: 400
            onClicked: pbRoot.clicked()
        }
    }

    component CircleButton: ZIconButton {
        width: Theme.dp(56)
        height: Theme.dp(56)
        color: "#E5383B"
        hoverColor: "#FF474A"
        iconSize: 28
        iconColor: "#FFFFFF"
        pressedScale: 1.0
        activeFocusOnTab: false
        tooltipDelay: 400
    }

    Rectangle {
        visible: controlRow.visible && bar.phase !== "ended"
        anchors.horizontalCenter: bar.horizontalCenter
        anchors.bottom: bar.bottom
        anchors.bottomMargin: 18
        width: controlRow.width + Theme.dp(28)
        height: Theme.dp(72)
        radius: height / 2
        color: "#E6202124"
    }

    Row {
        id: controlRow
        anchors.horizontalCenter: bar.horizontalCenter
        anchors.bottom: bar.bottom
        anchors.bottomMargin: 28
        spacing: bar.width < 560 ? 8 : 16
        baselineOffset: 0

        CircleButton {
            visible: bar.phase === "incoming"
            iconName: "call_end"
            tooltip: I18n.t("Từ chối", "Decline")
            onClicked: ZaloClient.calls.reject()
        }
        PillButton {
            id: quickReplyBtn
            objectName: "callQuickReplyBtn"
            visible: bar.phase === "incoming" && !ZaloClient.calls.isGroup
            iconName: "arrow_up"
            tooltip: I18n.t("Từ chối và gửi tin nhắn nhanh", "Decline and send a quick message")
            onClicked: bar.openQuickReplyMenu(quickReplyBtn)
        }
        CircleButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer && ZaloClient.calls.isVideo
            iconName: "phone"
            color: Theme.zaloBlue
            hoverColor: ThemeManager.accentLighterColor
            tooltip: I18n.t("Trả lời không camera", "Answer without camera")
            onClicked: ZaloClient.calls.accept(true)
        }
        CircleButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer
            iconName: ZaloClient.calls.isVideo ? "camera" : "phone"
            color: Theme.onlineGreen
            hoverColor: ThemeManager.successLighterColor
            tooltip: ZaloClient.calls.isVideo ? I18n.t("Trả lời bằng video", "Answer with video") : I18n.t("Trả lời", "Answer")
            onClicked: ZaloClient.calls.accept(false)
        }
        PillButton {
            visible: bar.active
            iconName: ZaloClient.calls.muted ? "mic_off" : "mic"
            on: !!(ZaloClient.calls.muted)
            tooltip: ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
            onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
        }
        PillButton {
            visible: bar.active
            iconName: "record"
            on: !!(ZaloClient.calls.recording)
            tooltip: ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
            onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
        }
        PillButton {
            visible: bar.active
            iconName: ZaloClient.calls.speakerOff ? "volume_off" : "volume"
            on: !!(ZaloClient.calls.speakerOff)
            tooltip: ZaloClient.calls.speakerOff ? I18n.t("Bật loa", "Speaker on") : I18n.t("Tắt loa", "Speaker off")
            onClicked: ZaloClient.calls.setSpeakerOff(!ZaloClient.calls.speakerOff)
        }
        PillButton {
            visible: bar.phase === "connected" && !ZaloClient.calls.isGroup
            iconName: "pause"
            on: !!(ZaloClient.calls.held)
            tooltip: ZaloClient.calls.held ? I18n.t("Tiếp tục cuộc gọi", "Resume call") : I18n.t("Giữ máy", "Hold call")
            onClicked: ZaloClient.calls.setHold(!ZaloClient.calls.held)
        }
        PillButton {
            visible: bar.phase === "connected" && !ZaloClient.calls.isVideo && !ZaloClient.calls.isGroup
            iconName: "camera"
            tooltip: I18n.t("Chuyển sang video", "Switch to video")
            onClicked: ZaloClient.calls.requestVideoUpgrade()
        }
        PillButton {
            visible: !!(ZaloClient.calls.isVideo) && bar.active
            enabled: !!(ZaloClient.calls.capture.cameraAvailable || ZaloClient.calls.capture.cameraOn)
            iconName: ZaloClient.calls.capture.cameraOn ? "camera" : "camera_off"
            on: !(ZaloClient.calls.capture.cameraOn)
            tooltip: ZaloClient.calls.capture.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
            onClicked: ZaloClient.calls.capture.setCamera(!ZaloClient.calls.capture.cameraOn)
        }
        PillButton {
            visible: !!(ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && bar.phase === "connected"
            enabled: !!(ZaloClient.calls.capture.screenShareAvailable || ZaloClient.calls.capture.screenShareOn || ZaloClient.calls.capture.screenSharePending)
            iconName: (bar.screenShareOn || bar.screenSharePending) ? "stop_screen_share" : "screen_share"
            on: bar.screenShareOn || bar.screenSharePending
            tooltip: (bar.screenShareOn || bar.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
            onClicked: ZaloClient.calls.capture.requestScreenShare()
        }
        PillButton {
            objectName: "callSettingsBtn"
            visible: bar.active
            iconName: "settings"
            on: bar.deviceMenuOpen
            tooltip: I18n.t("Thiết bị & âm lượng", "Devices & volume")
            onClicked: bar.deviceMenuToggleRequested()
        }
        Item {
            visible: bar.phase !== "incoming" && bar.phase !== "ended"
            width: Theme.dp(16)
            height: 1
        }
        CircleButton {
            visible: bar.phase !== "incoming"
            color: "#EA4335"
            hoverColor: "#FF5648"
            iconName: bar.phase === "ended" ? "close" : "call_end"
            tooltip: bar.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
            onClicked: ZaloClient.calls.hangup()
        }
    }

    ZPopupMenu {
        id: quickReplyMenu
        objectName: "callQuickReplyMenu"
        parent: T.Overlay.overlay
        onWidthChanged: bar.placeQuickReplyMenu()
        onHeightChanged: bar.placeQuickReplyMenu()
        contentItem: ColumnLayout {
            spacing: 0

            ZText {
                Layout.fillWidth: true
                Layout.margins: Theme.dp(8)
                visible: bar.quickReplies.length === 0
                wrapMode: Text.Wrap
                color: ThemeManager.secondaryTextColor
                text: I18n.t("Chưa có tin nhắn nhanh", "No quick messages yet")
            }

            Repeater {
                model: bar.quickReplies
                delegate: ZMenuRow {
                    id: replyRow
                    required property var modelData
                    QuickMessageView {
                        id: replyView
                        source: replyRow.modelData
                    }
                    Layout.fillWidth: true
                    label: replyView.text
                    onTriggered: {
                        ZaloClient.calls.rejectWithQuickReply(replyView.quickId);
                        quickReplyMenu.close();
                    }
                }
            }
        }
    }
}
