pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: voiceRow
    property var extra
    property string href
    property bool isVoice
    property string msgId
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
            ZTip {
                shown: mouseAreaTip1.containsMouse
                openDelay: 500
                text: I18n.t("Phát / dừng tin nhắn thoại", "Play / stop voice message")
            }
        }
    }
    Item {
        id: voiceSeek
        objectName: "voiceSeekBar"
        Layout.preferredWidth: Theme.dp(140)
        Layout.preferredHeight: Theme.dp(24)
        readonly property real progress: voiceRow.playing && ZaloClient.voicePlayback.voiceDuration > 0
            ? Math.min(1, ZaloClient.voicePlayback.voicePosition / ZaloClient.voicePlayback.voiceDuration) : 0
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: 4
            radius: 2
            color: ThemeManager.dividerColor
            Rectangle {
                width: parent.width * voiceSeek.progress
                height: parent.height
                radius: 2
                color: Theme.zaloBlue
            }
        }
        MouseArea {
            anchors.fill: parent
            enabled: voiceRow.playing && ZaloClient.voicePlayback.voiceDuration > 0
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: (mouse) => ZaloClient.voicePlayback.seekVoice(Math.round(mouse.x / width * ZaloClient.voicePlayback.voiceDuration))
        }
    }
    Text {
        textFormat: Text.PlainText
        readonly property int secs: voiceRow.playing && ZaloClient.voicePlayback.voiceDuration > 0
            ? Math.round(ZaloClient.voicePlayback.voicePosition / 1000)
            : (voiceRow.isVoice ? Math.round(JsonField.num(voiceRow.extra, "durationMs") / 1000) : 0)
        visible: secs > 0 || voiceRow.playing
        text: Math.floor(secs / 60) + ":" + TextUtils.padTwo(secs % 60)
        font.family: Theme.fontFamily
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
        Text {
            textFormat: Text.PlainText
            id: speedLabel
            anchors.centerIn: parent
            text: ZaloClient.voicePlayback.voicePlaybackRate + "×"
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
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
            ZTip {
                shown: speedMouse.containsMouse
                openDelay: 500
                text: I18n.t("Đổi tốc độ phát", "Change playback speed")
            }
        }
    }
}
