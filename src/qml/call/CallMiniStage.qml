pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: miniStage
    property bool groupVideoShown: false
    property bool miniHasVideo: false
    property string phase: ""
    property string durationText: ""
    property string phaseText: ""
    property bool screenShareOn: false
    property bool screenSharePending: false
    signal expandRequested()

    CallVideoSlot {
        id: miniVideo
        objectName: "callMiniFeatured"
        anchors.left: miniStage.left
        anchors.right: miniStage.right
        anchors.top: miniStage.top
        anchors.bottom: miniBar.top
        visible: miniStage.groupVideoShown && miniStage.miniHasVideo
        shown: miniVideo.visible
        feedSource: ZaloClient.calls.groupTiles.featuredSid
        mirrored: miniVideo.feedSource === CallVideoFeed.Local && !ZaloClient.calls.capture.screenShareOn
    }

    RowLayout {
        anchors.left: miniStage.left
        anchors.right: miniStage.right
        anchors.top: miniStage.top
        anchors.bottom: miniBar.top
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 10
        visible: !miniStage.miniHasVideo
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
                color: ThemeManager.textColor
                font.weight: Font.DemiBold
            }
            ZText {
                Layout.fillWidth: true
                text: miniStage.phase === "connected" ? miniStage.durationText : miniStage.phaseText
                elide: Text.ElideRight
                color: miniStage.phase === "connected" ? Theme.onlineGreen : ThemeManager.secondaryTextColor
                font.pixelSize: Theme.fontCaption
                font.weight: Font.Medium
            }
        }
    }

    component MiniButton: ZIconButton {
        id: mb
        property bool activeDanger: false
        property bool activeAccent: false
        width: Theme.dp(32)
        height: Theme.dp(32)
        radius: mb.width / 2
        opacity: mb.enabled ? 1.0 : 0.4
        overlayStyle: false
        color: mb.activeDanger
            ? ThemeManager.badgeColor
            : (mb.activeAccent ? Theme.zaloBlueLight : ThemeManager.surfaceColor)
        hoverColor: mb.activeDanger
            ? "#FF5648"
            : (mb.activeAccent ? Theme.zaloBlueLight : ThemeManager.controlFillHoverColor)
        borderColor: mb.activeDanger
            ? Theme.clearColor
            : (mb.activeAccent ? Theme.zaloBlue : ThemeManager.controlBorderColor)
        borderWidth: 1
        iconSize: 16
        iconColor: mb.activeDanger
            ? Theme.textOnColor
            : (mb.activeAccent ? Theme.zaloBlueTonalText : ThemeManager.textColor)
        tooltipDelay: 400
    }

    Rectangle {
        id: miniBar
        z: 5
        anchors.left: miniStage.left
        anchors.right: miniStage.right
        anchors.bottom: miniStage.bottom
        height: Theme.dp(44)
        color: Theme.clearColor

        Row {
            anchors.centerIn: parent
            spacing: Theme.dp(8)
            baselineOffset: 0

            MiniButton {
                visible: !!(ZaloClient.calls.isVideo) && (miniStage.phase === "connected" || miniStage.phase === "connecting" || miniStage.phase === "outgoing")
                enabled: !!(ZaloClient.calls.capture.cameraAvailable || ZaloClient.calls.capture.cameraOn)
                iconName: ZaloClient.calls.capture.cameraOn ? "video" : "video_off"
                activeDanger: !(ZaloClient.calls.capture.cameraOn)
                tooltip: ZaloClient.calls.capture.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
                onClicked: ZaloClient.calls.capture.setCamera(!ZaloClient.calls.capture.cameraOn)
            }
            MiniButton {
                visible: !!(ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported) && miniStage.phase === "connected"
                enabled: !!(ZaloClient.calls.capture.screenShareAvailable || ZaloClient.calls.capture.screenShareOn || ZaloClient.calls.capture.screenSharePending)
                iconName: (miniStage.screenShareOn || miniStage.screenSharePending) ? "stop_screen_share" : "screen_share"
                activeAccent: miniStage.screenShareOn || miniStage.screenSharePending
                tooltip: (miniStage.screenShareOn || miniStage.screenSharePending) ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
                onClicked: ZaloClient.calls.capture.requestScreenShare()
            }
            MiniButton {
                visible: miniStage.phase === "connected" || miniStage.phase === "connecting" || miniStage.phase === "outgoing"
                iconName: ZaloClient.calls.muted ? "mic_off" : "mic"
                activeDanger: !!(ZaloClient.calls.muted)
                tooltip: ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
                onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
            }
            MiniButton {
                iconName: miniStage.phase === "ended" ? "close" : "call_end"
                activeDanger: true
                tooltip: miniStage.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
                onClicked: ZaloClient.calls.hangup()
            }
            MiniButton {
                visible: miniStage.phase === "connected" && !ZaloClient.calls.isGroup
                iconName: "pause"
                activeAccent: !!(ZaloClient.calls.held)
                tooltip: ZaloClient.calls.held ? I18n.t("Tiếp tục cuộc gọi", "Resume call") : I18n.t("Giữ máy", "Hold call")
                onClicked: ZaloClient.calls.setHold(!ZaloClient.calls.held)
            }
            MiniButton {
                objectName: "callExpandBtn"
                iconName: "open_in_full"
                tooltip: I18n.t("Phóng to", "Expand")
                onClicked: miniStage.expandRequested()
            }
        }
    }
}
