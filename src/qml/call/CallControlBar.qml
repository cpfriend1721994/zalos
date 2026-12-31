pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: bar
    required property string phase
    required property bool deviceMenuOpen
    property list<var> quickReplies: []
    property Item quickReplyAnchor: null
    readonly property Item settingsButton: callSettingsBtn
    signal deviceMenuToggleRequested()

    readonly property bool active: bar.phase === "connected" || bar.phase === "connecting" || bar.phase === "outgoing"
    readonly property int buttonBottomMargin: Theme.dp24
    readonly property int circleSize: Theme.dp56
    readonly property int pillSize: Math.min(Theme.dp48, Math.max(Theme.dp38, Math.floor((bar.width - Theme.dp(116)) / 8)))
    readonly property int controlsTop: bar.height - bar.buttonBottomMargin - bar.circleSize
    height: bar.buttonBottomMargin + bar.circleSize + Theme.dp12

    onPhaseChanged: quickReplyMenu.close()

    function openQuickReplyMenu(anchor: Item): void {
        bar.quickReplyAnchor = anchor;
        bar.quickReplies = ZaloClient.calls.quickReplyChoices();
        bar.placeQuickReplyMenu();
        quickReplyMenu.open();
    }

    function placeQuickReplyMenu(): void {
        if (bar.quickReplyAnchor === null) return;
        PopupPlacement.placeMenuAtItem(quickReplyMenu, bar.quickReplyAnchor, ZOverlay.overlay, 0, -Theme.dp14);
    }

    component PillButton: CallActionButton {
        anchors.verticalCenter: controlRow.verticalCenter
        diameter: bar.pillSize
        iconSize: 22
    }

    component AnswerButton: ZIconButton {
        width: bar.circleSize
        height: bar.circleSize
        iconSize: 28
        iconColor: Theme.textOnColor
        overlayStyle: false
        tooltipDelay: 400
    }

    Row {
        id: controlRow
        anchors.horizontalCenter: bar.horizontalCenter
        anchors.bottom: bar.bottom
        anchors.bottomMargin: bar.buttonBottomMargin
        spacing: bar.width < 560 ? Theme.dp8 : Theme.dp12
        baselineOffset: 0

        CallActionButton {
            visible: bar.phase === "incoming"
            activeDanger: true
            diameter: bar.circleSize
            iconSize: 28
            iconName: "call_end"
            tooltip: I18n.t("Từ chối", "Decline")
            onClicked: ZaloClient.calls.reject()
        }
        PillButton {
            id: quickReplyBtn
            objectName: "callQuickReplyBtn"
            visible: bar.phase === "incoming" && !ZaloClient.calls.isGroup
            iconName: "chevron_up"
            tooltip: I18n.t("Từ chối và gửi tin nhắn nhanh", "Decline and send a quick message")
            onClicked: bar.openQuickReplyMenu(quickReplyBtn)
        }
        AnswerButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer && ZaloClient.calls.isVideo
            iconName: "phone"
            color: Theme.zaloBlue
            hoverColor: ThemeManager.accentLighterColor
            tooltip: I18n.t("Trả lời không camera", "Answer without camera")
            onClicked: ZaloClient.calls.accept(true)
        }
        AnswerButton {
            visible: bar.phase === "incoming" && ZaloClient.calls.canAnswer
            iconName: ZaloClient.calls.isVideo ? "video" : "phone"
            color: Theme.onlineGreen
            hoverColor: ThemeManager.successLighterColor
            tooltip: ZaloClient.calls.isVideo ? I18n.t("Trả lời bằng video", "Answer with video") : I18n.t("Trả lời", "Answer")
            onClicked: ZaloClient.calls.accept(false)
        }
        PillButton {
            visible: bar.active
            iconName: ZaloClient.calls.speakerOff ? "volume_off" : "volume"
            activeDanger: !!(ZaloClient.calls.speakerOff)
            tooltip: ZaloClient.calls.speakerOff ? I18n.t("Bật loa", "Speaker on") : I18n.t("Tắt loa", "Speaker off")
            onClicked: ZaloClient.calls.setSpeakerOff(!ZaloClient.calls.speakerOff)
        }
        PillButton {
            visible: bar.phase === "connected" && !ZaloClient.calls.isVideo && !ZaloClient.calls.isGroup
            iconName: "video"
            tooltip: I18n.t("Chuyển sang video", "Switch to video")
            onClicked: ZaloClient.calls.requestVideoUpgrade()
        }
        CallCameraButton {
            anchors.verticalCenter: controlRow.verticalCenter
            callActive: bar.active
            diameter: bar.pillSize
            iconSize: 22
        }
        CallScreenShareButton {
            anchors.verticalCenter: controlRow.verticalCenter
            phase: bar.phase
            diameter: bar.pillSize
            iconSize: 22
        }
        CallMuteButton {
            visible: bar.active
            diameter: bar.circleSize
            iconSize: 26
        }
        CallHangupButton {
            visible: bar.phase !== "incoming"
            phase: bar.phase
            diameter: bar.circleSize
            iconSize: 28
        }
        PillButton {
            visible: bar.active
            iconName: "record"
            activeDanger: !!(ZaloClient.calls.recording)
            tooltip: ZaloClient.calls.recording ? I18n.t("Dừng ghi âm", "Stop recording") : I18n.t("Ghi âm cuộc gọi", "Record call")
            onClicked: ZaloClient.calls.setRecording(!ZaloClient.calls.recording)
        }
        CallHoldButton {
            anchors.verticalCenter: controlRow.verticalCenter
            phase: bar.phase
            diameter: bar.pillSize
            iconSize: 22
        }
        PillButton {
            objectName: "callInviteBtn"
            visible: bar.active && ZaloClient.calls.inviteRoom >= 0
            enabled: ZaloClient.calls.inviteRoom > 0
            iconName: "user_add"
            tooltip: I18n.t("Thêm người", "Add people")
            onClicked: ZaloClient.openGroupCallInvite()
        }
        PillButton {
            id: callSettingsBtn
            objectName: "callSettingsBtn"
            visible: bar.active
            iconName: "settings"
            activeAccent: bar.deviceMenuOpen
            tooltip: I18n.t("Thiết bị & âm lượng", "Devices & volume")
            onClicked: bar.deviceMenuToggleRequested()
        }
    }

    ZPopupMenu {
        id: quickReplyMenu
        objectName: "callQuickReplyMenu"
        parent: ZOverlay.overlay
        onWidthChanged: bar.placeQuickReplyMenu()
        onHeightChanged: bar.placeQuickReplyMenu()
        contentItem: ColumnLayout {
            spacing: 0

            ZText {
                Layout.fillWidth: true
                Layout.margins: Theme.dp8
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
                    onTriggered: ZaloClient.calls.rejectWithQuickReply(replyView.quickId)
                }
            }
        }
    }
}
