pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: soundPicker
    property string title: ""
    property string soundType: ""
    property OptionListModel options: OptionListModel {}
    property string selectedKey: ""
    signal picked(string key)

    readonly property bool isMuted: soundPicker.selectedKey === "none"
    readonly property bool wideRow: soundPicker.width >= Theme.dp(460)

    function selectAndPreview(key: string): void {
        if (key.length === 0) return;
        soundPicker.picked(key);
        if (key === "none") ZaloClient.soundPreview.stop();
        else ZaloClient.soundPreview.play(soundPicker.soundType, key);
    }
    readonly property bool previewing: ZaloClient.soundPreview.playing
                                       && ZaloClient.soundPreview.type === soundPicker.soundType
                                       && ZaloClient.soundPreview.sound === soundPicker.selectedKey

    Layout.fillWidth: true
    implicitHeight: soundLayout.implicitHeight + Theme.dp16
    color: ThemeManager.hoverClearColor

    Rectangle {
        antialiasing: true
        visible: soundPicker.y > 0
        x: Theme.dp16
        width: Math.max(0, soundPicker.width - Theme.dp28)
        height: 1
        color: ThemeManager.dividerColor
    }

    GridLayout {
        id: soundLayout
        anchors.left: soundPicker.left
        anchors.right: soundPicker.right
        anchors.verticalCenter: soundPicker.verticalCenter
        anchors.leftMargin: Theme.dp16
        anchors.rightMargin: Theme.dp12
        columns: soundPicker.wideRow ? 2 : 1
        columnSpacing: Theme.dp12
        rowSpacing: Theme.dp6

        ZText {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            text: soundPicker.title
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: !soundPicker.wideRow
            Layout.alignment: soundPicker.wideRow ? (Qt.AlignRight | Qt.AlignVCenter) : Qt.AlignLeft
            spacing: Theme.dp6

            ZComboBox {
                id: soundBox
                chromeMinimumWidth: Theme.dp(120)
                Layout.minimumWidth: Theme.dp(120)
                Layout.preferredWidth: soundPicker.wideRow
                                       ? Math.min(Math.max(Theme.dp(260), soundBox.implicitWidth), soundPicker.width * 0.55)
                                       : Math.max(Theme.dp(120), Math.min(soundLayout.width - Theme.dp(76), Theme.dp(320)))
                Layout.preferredHeight: Math.max(Theme.dp34, implicitHeight)
                model: soundPicker.options
                textRole: "label"
                currentIndex: soundPicker.options.count > 0 ? soundPicker.options.indexOfValue(soundPicker.selectedKey) : 0
                onActivated: function(index: int): void { soundPicker.selectAndPreview(soundPicker.options.valueAt(index)); }
            }

            ZIconButton {
                iconName: "folder"
                iconSize: 18
                iconColor: ThemeManager.secondaryTextColor
                tooltip: I18n.t("Chọn tệp âm thanh tùy chỉnh", "Choose custom audio file")
                onClicked: customSoundPicker.open()
            }

            ZIconButton {
                enabled: !soundPicker.isMuted
                opacity: enabled ? 1.0 : 0.45
                iconName: soundPicker.previewing ? "stop" : "volume"
                iconSize: 18
                iconColor: soundPicker.previewing ? Theme.dangerText : ThemeManager.secondaryTextColor
                tooltip: soundPicker.previewing ? I18n.t("Dừng", "Stop") : I18n.t("Nghe thử", "Preview")
                onClicked: {
                    if (soundPicker.previewing)
                        ZaloClient.soundPreview.stop();
                    else
                        ZaloClient.soundPreview.play(soundPicker.soundType, soundPicker.selectedKey);
                }
            }
        }
    }

    ZFilePicker {
        id: customSoundPicker
        fileMode: ZFilePicker.OpenFile
        title: I18n.t("Chọn tệp âm thanh", "Choose audio file")
        nameFilters: [I18n.t("Tệp âm thanh (*.wav *.ogg *.oga *.mp3 *.flac *.m4a)",
                             "Audio files (*.wav *.ogg *.oga *.mp3 *.flac *.m4a)")]
        onAccepted: {
            const key = ZaloClient.soundPreview.soundKeyFromFileUrl(TextUtils.urlText(selectedFile));
            soundPicker.selectAndPreview(key);
        }
    }
}
