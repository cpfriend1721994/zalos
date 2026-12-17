pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: bar
    required property string phase
    required property bool deviceMenuOpen
    required property bool screenShareOn
    required property bool screenSharePending
    signal deviceMenuToggleRequested()

    readonly property bool active: bar.phase === "connected" || bar.phase === "connecting" || bar.phase === "outgoing"
    height: 120
    gradient: Gradient {
        GradientStop { position: 0.0; color: "#00000000" }
        GradientStop { position: 1.0; color: "#73000000" }
    }

    component PillButton: Item {
        id: pbRoot
        property real pillWidth: Math.min(76, Math.max(44, Math.floor((bar.width - 72) / 7)))
        width: pillWidth
        height: Theme.dp(56)
        property alias tip: pb.tip
        property alias icon: pb.icon
        property alias on: pb.on
        signal clicked()

        Rectangle {
            id: pb
            anchors.centerIn: pbRoot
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
                anchors.centerIn: pb
                name: pb.icon
                size: 22
                color: pb.on ? "#E5383B" : "#FFFFFF"
            }
            MouseArea {
                id: pbMouse
                anchors.fill: pb
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: pbRoot.clicked()
            }
            ZLazyTip {
                host: pb
                shown: pbMouse.containsMouse && pbRoot.tip !== ""
                openDelay: 400
                text: pbRoot.tip
            }
        }
    }

    component CircleButton: Rectangle {
        id: rb
        property string icon: ""
        property string tip: ""
        property color tint: "#E5383B"
        signal clicked()
        property color hoverTint: "#FF474A"
        width: Theme.dp(56)
        height: Theme.dp(56)
        radius: width / 2
        color: rbMouse.containsMouse ? rb.hoverTint : rb.tint
        ZIcon {
            anchors.centerIn: rb
            name: rb.icon
            size: 28
            color: "#FFFFFF"
        }
        MouseArea {
            id: rbMouse
            anchors.fill: rb
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: rb.clicked()
        }
        ZLazyTip {
            host: rb
            shown: rbMouse.containsMouse && rb.tip !== ""
            openDelay: 400
            text: rb.tip
        }
    }

    Rectangle {
        visible: controlRow.visible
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
            icon: "call_end"
            tip: I18n.t("Từ chối", "Decline")
            onClicked: ZaloClient.calls.reject()
        }
        CircleButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer && ZaloClient.calls.isVideo
            icon: "phone"
            tint: Theme.zaloBlue
            hoverTint: ThemeManager.accentLighterColor
            tip: I18n.t("Trả lời không camera", "Answer without camera")
            onClicked: ZaloClient.calls.accept(true)
        }
        CircleButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer
            icon: ZaloClient.calls.isVideo ? "camera" : "phone"
            tint: Theme.onlineGreen
            hoverTint: ThemeManager.successLighterColor
            tip: ZaloClient.calls.isVideo ? I18n.t("Trả lời bằng video", "Answer with video") : I18n.t("Trả lời", "Answer")
            onClicked: ZaloClient.calls.accept(false)
        }
        PillButton {
            visible: bar.active
            icon: ZaloClient.calls.muted ? "mic_off" : "mic"
            on: !!(ZaloClient.calls.muted)
            tip: ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
            onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
        }
        PillButton {
            visible: bar.active
            icon: "record"
            on: !!(ZaloClient.calls.recording)
            tip: ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
            onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
        }
        PillButton {
            visible: bar.active
            icon: ZaloClient.calls.speakerOff ? "volume_off" : "volume"
            on: !!(ZaloClient.calls.speakerOff)
            tip: ZaloClient.calls.speakerOff ? I18n.t("Bật loa", "Speaker on") : I18n.t("Tắt loa", "Speaker off")
            onClicked: ZaloClient.calls.setSpeakerOff(!ZaloClient.calls.speakerOff)
        }
        PillButton {
            visible: bar.phase === "connected" && !ZaloClient.calls.isGroup
            icon: "pause"
            on: !!(ZaloClient.calls.held)
            tip: ZaloClient.calls.held ? I18n.t("Tiếp tục cuộc gọi", "Resume call") : I18n.t("Giữ máy", "Hold call")
            onClicked: ZaloClient.calls.setHold(!ZaloClient.calls.held)
        }
        PillButton {
            visible: bar.phase === "connected" && !ZaloClient.calls.isVideo && !ZaloClient.calls.isGroup
            icon: "camera"
            tip: I18n.t("Chuyển sang video", "Switch to video")
            onClicked: ZaloClient.calls.requestVideoUpgrade()
        }
        PillButton {
            visible: !!(ZaloClient.calls.isVideo) && bar.active
            enabled: !!(ZaloClient.calls.cameraAvailable || ZaloClient.calls.cameraOn)
            icon: ZaloClient.calls.cameraOn ? "camera" : "camera_off"
            on: !(ZaloClient.calls.cameraOn)
            tip: ZaloClient.calls.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
            onClicked: ZaloClient.calls.setCamera(!ZaloClient.calls.cameraOn)
        }
        PillButton {
            visible: !!(ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && bar.phase === "connected"
            enabled: !!(ZaloClient.calls.screenShareAvailable || ZaloClient.calls.screenShareOn || ZaloClient.calls.screenSharePending)
            icon: (bar.screenShareOn || bar.screenSharePending) ? "stop_screen_share" : "screen_share"
            on: bar.screenShareOn || bar.screenSharePending
            tip: (bar.screenShareOn || bar.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
            onClicked: ZaloClient.calls.requestScreenShare()
        }
        PillButton {
            objectName: "callSettingsBtn"
            visible: bar.active
            icon: "settings"
            on: bar.deviceMenuOpen
            tip: I18n.t("Thiết bị & âm lượng", "Devices & volume")
            onClicked: bar.deviceMenuToggleRequested()
        }
        Item {
            visible: bar.phase !== "incoming" && bar.phase !== "ended"
            width: Theme.dp(16)
            height: 1
        }
        CircleButton {
            visible: bar.phase !== "incoming"
            tint: "#EA4335"
            hoverTint: "#FF5648"
            icon: bar.phase === "ended" ? "close" : "call_end"
            tip: bar.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
            onClicked: ZaloClient.calls.hangup()
        }
    }
}
