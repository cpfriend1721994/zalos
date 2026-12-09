pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: soundPicker
    property string title: ""
    property string subtitle: ""
    property string iconName: ""
    property string soundType: ""
    property bool allowCustomFile: true
    property OptionListModel options: OptionListModel {}
    property string selectedKey: ""
    signal picked(string key)

    readonly property bool isMuted: soundPicker.selectedKey === "none"
    readonly property bool wideRow: soundPicker.width >= Theme.dp(460)

    function selectAndPreview(key: string): void {
        if (key.length === 0) return;
        soundPicker.picked(key);
        if (key === "none") ZaloClient.stopSoundPreview();
        else ZaloClient.playSoundPreview(soundPicker.soundType, key);
    }
    readonly property bool previewing: ZaloClient.isPreviewPlaying
                                       && ZaloClient.currentPreviewType === soundPicker.soundType
                                       && ZaloClient.currentPreviewSound === soundPicker.selectedKey

    Layout.fillWidth: true
    implicitHeight: soundLayout.implicitHeight + Theme.dp(24)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    GridLayout {
        id: soundLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Theme.dp(14)
        anchors.rightMargin: Theme.dp(14)
        columns: soundPicker.wideRow ? 2 : 1
        columnSpacing: Theme.dp(12)
        rowSpacing: Theme.dp(10)

        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            spacing: Theme.dp(10)

            Rectangle {
                visible: soundPicker.iconName.length > 0
                Layout.preferredWidth: Theme.dp(32)
                Layout.preferredHeight: Theme.dp(32)
                Layout.alignment: Qt.AlignVCenter
                radius: Theme.dp(16)
                color: Theme.zaloBlueLight
                ZIcon {
                    anchors.centerIn: parent
                    name: soundPicker.iconName
                    size: 16
                    color: Theme.zaloBlueTonalText
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: soundPicker.title
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    wrapMode: Text.WordWrap
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: soundPicker.subtitle.length > 0
                    text: soundPicker.subtitle
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                }
            }
        }

        RowLayout {
            id: soundRow
            Layout.fillWidth: !soundPicker.wideRow
            Layout.alignment: soundPicker.wideRow ? (Qt.AlignRight | Qt.AlignVCenter) : Qt.AlignLeft
            spacing: Theme.dp(6)

            T.ComboBox {
                id: soundCombo
                Layout.preferredWidth: soundPicker.wideRow
                                       ? Math.min(Theme.dp(230), Math.max(Theme.dp(150), soundPicker.width * 0.42))
                                       : Math.max(Theme.dp(120), Math.min(soundLayout.width - Theme.dp(soundPicker.allowCustomFile ? 76 : 40), Theme.dp(320)))
                Layout.preferredHeight: Math.max(Theme.dp(34), implicitHeight)
                model: soundPicker.options
                textRole: "label"
                currentIndex: soundPicker.options.count > 0 ? soundPicker.options.indexOfValue(soundPicker.selectedKey) : 0
                onActivated: (index) => soundPicker.selectAndPreview(soundPicker.options.valueAt(index))
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: soundCombo.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor
                    border.color: soundCombo.activeFocus ? Theme.zaloBlue : ThemeManager.controlBorderColor
                    border.width: 1
                }
                contentItem: Text {
                    textFormat: Text.PlainText
                    leftPadding: Theme.dp(10)
                    rightPadding: Theme.dp(24)
                    width: soundCombo.availableWidth
                    text: soundCombo.displayText
                    font: soundCombo.font
                    color: ThemeManager.textColor
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
                indicator: ZIcon {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.dp(8)
                    anchors.verticalCenter: parent.verticalCenter
                    name: "arrow_down"
                    size: 14
                    color: ThemeManager.secondaryTextColor
                }
                popup: T.Popup {
                    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset, implicitContentWidth + leftPadding + rightPadding)
                    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset, implicitContentHeight + topPadding + bottomPadding)
                    y: soundCombo.height + Theme.dp(4)
                    width: soundCombo.width
                    padding: Theme.dp(4)
                    contentItem: ListView {
                        clip: true
                        implicitHeight: Math.min(Theme.dp(200), contentHeight)
                        model: soundCombo.popup.visible ? soundCombo.delegateModel : null
                        currentIndex: soundCombo.highlightedIndex
                        T.ScrollBar.vertical: ZScrollBar {}
                    }
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: ThemeManager.surfaceColor
                        border.color: ThemeManager.borderColor
                        border.width: 1
                    }
                }
                delegate: T.ItemDelegate {
                    id: soundDel
                    required property string label
                    required property int index
                    width: soundCombo.width - Theme.dp(8)
                    height: Theme.dp(32)
                    highlighted: soundCombo.highlightedIndex === soundDel.index
                    contentItem: Text {
                        textFormat: Text.PlainText
                        text: soundDel.label
                        color: soundCombo.currentIndex === soundDel.index ? Theme.zaloBlueTonalText : ThemeManager.textColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                    background: Rectangle {
                        radius: Theme.dp(4)
                        color: soundDel.highlighted ? ThemeManager.hoverColor
                             : (soundCombo.currentIndex === soundDel.index ? ThemeManager.selectedColor : ThemeManager.hoverClearColor)
                    }
                }
            }

            ZIconButton {
                id: browseBtn
                visible: soundPicker.allowCustomFile
                iconName: "folder"
                iconSize: 18
                iconColor: ThemeManager.secondaryTextColor
                tooltip: I18n.t("Chọn tệp âm thanh tùy chỉnh", "Choose custom audio file")
                onClicked: customSoundPicker.open()
            }

            ZIconButton {
                id: previewBtn
                enabled: !soundPicker.isMuted
                opacity: enabled ? 1.0 : 0.45
                iconName: soundPicker.previewing ? "volume_off" : "volume"
                iconSize: 18
                iconColor: soundPicker.previewing ? Theme.badgeRed : ThemeManager.secondaryTextColor
                tooltip: soundPicker.previewing ? I18n.t("Dừng", "Stop") : I18n.t("Nghe thử", "Preview")
                onClicked: {
                    if (soundPicker.previewing)
                        ZaloClient.stopSoundPreview();
                    else
                        ZaloClient.playSoundPreview(soundPicker.soundType, soundPicker.selectedKey);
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
            const key = ZaloClient.soundKeyFromFileUrl(TextUtils.urlText(selectedFile));
            soundPicker.selectAndPreview(key);
        }
    }
}
