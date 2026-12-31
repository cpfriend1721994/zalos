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
    readonly property bool callActive: miniStage.phase === "connected" || miniStage.phase === "connecting" || miniStage.phase === "outgoing"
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

            CallCameraButton { callActive: miniStage.callActive }
            CallScreenShareButton { phase: miniStage.phase }
            CallMuteButton { visible: miniStage.callActive }
            CallHangupButton { phase: miniStage.phase }
            CallHoldButton { phase: miniStage.phase }
            CallActionButton {
                objectName: "callExpandBtn"
                iconName: "open_in_full"
                tooltip: I18n.t("Phóng to", "Expand")
                onClicked: miniStage.expandRequested()
            }
        }
    }
}
