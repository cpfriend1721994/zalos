pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: soundPicker
    property string title: ""
    property string subtitle: ""
    property string soundType: ""
    property var options: []
    property string selectedKey: ""
    signal picked(string key)

    readonly property bool previewing: ZaloClient.isPreviewPlaying
                                       && ZaloClient.currentPreviewType === soundPicker.soundType
                                       && ZaloClient.currentPreviewSound === soundPicker.selectedKey

    function indexOfKey(key: string): int {
        for (var i = 0; i < options.length; ++i)
            if (options[i].key === key)
                return i;
        return 0;
    }

    Layout.fillWidth: true
    implicitHeight: soundLayout.implicitHeight + 24
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor

    ColumnLayout {
        id: soundLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        anchors.leftMargin: 16
        spacing: 8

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

        Flow {
            id: soundRow
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: Theme.dp(8)

            T.ComboBox {
                id: soundCombo
                implicitWidth: Theme.dp(220)
                width: Math.min(soundRow.width, Theme.dp(320))
                height: Math.max(Theme.dp(34), implicitHeight)
                model: soundPicker.options
                textRole: "label"
                currentIndex: soundPicker.indexOfKey(soundPicker.selectedKey)
                onActivated: (index) => soundPicker.picked(soundPicker.options[index].key)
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
                    wrapMode: Text.WordWrap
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
                    required property var modelData
                    width: soundCombo.width - Theme.dp(8)
                    height: Theme.dp(32)
                    contentItem: Text {
                        textFormat: Text.PlainText
                        text: soundDel.modelData.label
                        color: ThemeManager.textColor
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: Theme.dp(4)
                        color: soundDel.highlighted ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    }
                }
            }

            T.Button {
                id: previewBtn
                height: Theme.dp(34)
                width: Theme.dp(90)
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: soundPicker.previewing ? Theme.badgeRed
                           : previewBtn.pressed ? Theme.zaloBlueHover
                           : previewBtn.hovered ? Theme.zaloBlueHover : Theme.zaloBlue
                    Behavior on color { ColorAnimation { duration: 120 } }
                }
                contentItem: Text {
                    textFormat: Text.PlainText
                    text: soundPicker.previewing ? I18n.t("Dừng", "Stop") : I18n.t("Nghe thử", "Preview")
                    color: "#FFFFFF"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    if (soundPicker.previewing)
                        ZaloClient.stopSoundPreview();
                    else
                        ZaloClient.playSoundPreview(soundPicker.soundType, soundPicker.selectedKey);
                }
            }
        }
    }
}
