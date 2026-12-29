pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: voiceRow
    property MessageExtraView extra
    property string href
    property bool isVoice
    property string msgId
    property string transcriptState
    property real maxWidth: 0
    readonly property bool canTranscribe: voiceRow.isVoice && ZaloClient.voiceTranscriber.available
                                          && ZaloClient.voiceTranscriber.acceptsUrl(voiceRow.href)
    spacing: 10
    readonly property bool playing: ZaloClient.voicePlayback.playingVoiceId === voiceRow.msgId
    Rectangle {
        Layout.preferredWidth: Theme.dp(32)
        Layout.preferredHeight: Theme.dp(32)
        radius: width / 2
        color: Theme.zaloBlue
        ZIcon { anchors.centerIn: parent; name: voiceRow.playing && !ZaloClient.voicePlayback.voicePaused ? "pause" : "play"; size: 18; color: "#FFFFFF" }
        MouseArea {
            id: mouseAreaTip1
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: ZaloClient.voicePlayback.toggleVoice(voiceRow.msgId, voiceRow.href)
            ZLazyTip {
                host: mouseAreaTip1
                shown: mouseAreaTip1.containsMouse
                openDelay: 500
                text: I18n.t("Phát / tạm dừng tin nhắn thoại", "Play / pause voice message")
            }
        }
    }
    SeekBarItem {
        id: voiceSeek
        objectName: "voiceSeekBar"
        enabled: voiceRow.playing && ZaloClient.voicePlayback.voiceDuration > 0
        position: voiceRow.playing ? ZaloClient.voicePlayback.voiceProgress : 0
        onSeekRequested: function(target: real): void { ZaloClient.voicePlayback.seekVoiceTo(target); }
    }
    ZText {
        readonly property int secs: voiceSeek.enabled
            ? Math.round(voiceSeek.shownPosition * ZaloClient.voicePlayback.voiceDuration / 1000)
            : (voiceRow.isVoice ? Math.round(voiceRow.extra.voiceDurationMs / 1000) : 0)
        visible: secs > 0 || voiceRow.playing
        text: Math.floor(secs / 60) + ":" + TextUtils.padTwo(secs % 60)
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }
    Rectangle {
        objectName: "voiceSpeedChip"
        visible: voiceRow.playing
        Layout.preferredHeight: 20
        Layout.preferredWidth: speedLabel.implicitWidth + 14
        radius: 10
        color: speedMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.inputFillColor
        ZText {
            id: speedLabel
            anchors.centerIn: parent
            text: ZaloClient.voicePlayback.voicePlaybackRate + "×"
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
        }
        MouseArea {
            id: speedMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                const r = ZaloClient.voicePlayback.voicePlaybackRate;
                ZaloClient.voicePlayback.setVoicePlaybackRate(r < 1.25 ? 1.5 : (r < 1.75 ? 2 : 1));
            }
            ZLazyTip {
                host: speedMouse
                shown: speedMouse.containsMouse
                openDelay: 500
                text: I18n.t("Đổi tốc độ phát", "Change playback speed")
            }
        }
    }
    ZIconButton {
        objectName: "voiceTranscribeButton"
        visible: voiceRow.canTranscribe && voiceRow.maxWidth >= Theme.dp(320)
        Layout.preferredWidth: Theme.dp(28)
        Layout.preferredHeight: Theme.dp(28)
        iconName: "format_text"
        iconSize: 18
        iconColor: voiceRow.transcriptState !== "" ? Theme.zaloBlue : ThemeManager.secondaryTextColor
        tooltip: voiceRow.transcriptState !== "" ? I18n.t("Ẩn văn bản", "Hide text") : I18n.t("Chuyển thành văn bản", "Convert to text")
        onClicked: {
            if (voiceRow.transcriptState !== "") ZaloClient.voiceTranscriber.hide(voiceRow.msgId);
            else ZaloClient.voiceTranscriber.transcribe(voiceRow.msgId, voiceRow.href);
        }
    }
}
