pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: 14

    Text {
        Layout.fillWidth: true
        text: I18n.t("Hình nền trò chuyện", "Chat background")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        SettingsSegmentedOption {
            label: I18n.t("Không", "None")
            selected: ZaloClient.chatBackgroundMode === "none"
            onChosen: ZaloClient.chatBackgroundMode = "none"
        }

        SettingsSegmentedOption {
            label: I18n.t("Ảnh đại diện", "Avatar")
            selected: ZaloClient.chatBackgroundMode === "avatar"
            onChosen: ZaloClient.chatBackgroundMode = "avatar"
        }

        SettingsSegmentedOption {
            label: I18n.t("Ảnh tùy chọn", "Custom image")
            selected: ZaloClient.chatBackgroundMode === "custom"
            onChosen: ZaloClient.chatBackgroundMode = "custom"
        }
    }

    SettingsSectionHint {
        text: ZaloClient.chatBackgroundMode === "custom"
            ? I18n.t("Ảnh bạn chọn được làm mờ phía sau tin nhắn ở mọi cuộc trò chuyện.",
                     "Your chosen image is dimmed behind the messages in every conversation.")
            : (ZaloClient.chatBackgroundMode === "avatar"
               ? I18n.t("Ảnh đại diện được làm mờ phía sau tin nhắn.",
                        "The avatar is dimmed behind the messages.")
               : I18n.t("Khung chat dùng màu nền mặc định của giao diện.",
                        "The chat area uses the theme's default colour."))
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        visible: ZaloClient.chatBackgroundMode !== "none"

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: I18n.t("Độ mờ đục hình nền", "Background opacity")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
            }
            Item { Layout.fillWidth: true }
            Text {
                textFormat: Text.PlainText
                text: Math.round(ZaloClient.chatBackgroundOpacity * 100) + "%"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.secondaryTextColor
            }
        }

        ZSlider {
            id: opacitySlider
            Layout.fillWidth: true
            from: 0.05
            to: 0.80
            stepSize: 0.05
            value: ZaloClient.chatBackgroundOpacity
            onMoved: ZaloClient.chatBackgroundOpacity = value
            background: Rectangle {
                x: opacitySlider.leftPadding
                y: opacitySlider.topPadding + opacitySlider.availableHeight / 2 - height / 2
                implicitWidth: 200
                implicitHeight: 4
                width: opacitySlider.availableWidth
                height: implicitHeight
                radius: 2
                color: ThemeManager.borderColor
                Rectangle {
                    width: opacitySlider.visualPosition * parent.width
                    height: parent.height
                    color: Theme.zaloBlue
                    radius: 2
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        visible: ZaloClient.chatBackgroundMode === "custom"

        Rectangle {
            Layout.preferredWidth: 60
            Layout.preferredHeight: 60
            Layout.alignment: Qt.AlignVCenter
            visible: ZaloClient.chatBackgroundImage.length > 0
            radius: Theme.radiusSmall
            color: ThemeManager.hoverColor
            clip: true
            Image {
                anchors.fill: parent
                anchors.margins: 2
                source: ZaloClient.currentConversationBackground.length > 0
                        ? "image://cover/" + TextUtils.urlEncode(ZaloClient.currentConversationBackground) : ""
                sourceSize.width: 160
                fillMode: Image.PreserveAspectCrop
                smooth: true
                mipmap: true
                asynchronous: true
            }
            MouseArea {
                id: mouseAreaTip1
                anchors.fill: parent
                hoverEnabled: true
                readonly property list<var> viewerItems: [{
                    url: ZaloClient.currentConversationBackground,
                    thumb: ZaloClient.currentConversationBackground,
                    senderName: I18n.t("Hình nền trò chuyện", "Chat background"),
                    isVideo: false
                }]
                cursorShape: ZaloClient.currentConversationBackground.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (ZaloClient.currentConversationBackground.length > 0)
                        ImageViewerState.show(mouseAreaTip1.viewerItems, 0);
                }
                ZTip {
                    shown: mouseAreaTip1.containsMouse && ZaloClient.currentConversationBackground.length > 0
                    openDelay: 600
                    text: I18n.t("Xem hình nền", "View background")
                }
            }
        }

        ZButton {
            text: ZaloClient.chatBackgroundImage.length > 0
                  ? I18n.t("Đổi ảnh…", "Change image…")
                  : I18n.t("Chọn ảnh…", "Choose image…")
            onClicked: chatBackgroundDialog.open()
        }

        ZButton {
            visible: ZaloClient.chatBackgroundImage.length > 0
            variant: "danger"
            text: I18n.t("Bỏ ảnh", "Remove image")
            onClicked: ZaloClient.clearChatBackgroundImage()
        }

        Item { Layout.fillWidth: true }

        ZFilePicker {
            id: chatBackgroundDialog
            title: I18n.t("Chọn ảnh nền trò chuyện", "Choose chat background image")
            nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
            onAccepted: ZaloClient.setChatBackgroundImage(TextUtils.urlText(selectedFile))
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Text {
        Layout.fillWidth: true
        text: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    Text {
        textFormat: Text.PlainText
        Layout.fillWidth: true
        text: I18n.t("Dùng cho nút gửi nhanh cạnh ô nhập và nút thả nhanh trên mỗi tin nhắn",
                     "Used for the composer quick-send button and quick-react button on each message")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
        wrapMode: Text.WordWrap
    }

    Flow {
        Layout.fillWidth: true
        spacing: 8

        ListModel {
            id: reactionOptionsModel
            Component.onCompleted: {
                const options = ZaloClient.defaultReactionOptions();
                for (let i = 0; i < options.length; ++i)
                    reactionOptionsModel.append({ reactionKey: String(options[i].key || ""), reactionEmoji: String(options[i].emoji || "") });
            }
        }

        Repeater {
            model: reactionOptionsModel
            delegate: Rectangle {
                id: reactionOption
                required property string reactionKey
                required property string reactionEmoji
                readonly property bool selected: ZaloClient.defaultReaction === reactionKey
                width: Theme.dp(36)
                height: Theme.dp(36)
                radius: width / 2
                color: selected ? Theme.zaloBlueLight
                                : (reactionOptMouse.containsMouse ? ThemeManager.inputFillHoverColor
                                                                  : ThemeManager.cardBackgroundColor)
                border.width: selected ? 2 : 1
                border.color: selected ? Theme.zaloBlue : ThemeManager.borderColor

                Text {
                    objectName: "defaultReactionEmojiText"
                    anchors.fill: parent
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: reactionOption.reactionEmoji
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitleLarge
                    renderType: Text.NativeRendering
                }

                MouseArea {
                    id: reactionOptMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ZaloClient.defaultReaction = reactionOption.reactionKey
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Text {
        Layout.fillWidth: true
        text: I18n.t("Ô soạn tin", "Message box")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    SettingsToggleRow {
        title: I18n.t("Chuyển về thanh chat kiểu cũ", "Use the classic message box")
        subtitle: I18n.t("Tắt để dùng thanh chat kiểu mới: một hàng gồm công cụ, ô nhập, cảm xúc và gửi. Bật để quay về thanh kiểu cũ có thanh công cụ",
                         "Off uses the new one-row message box: tools, input, emoji and send. On returns to the classic message box with its toolbar")
        checked: !ZaloClient.composerCompact
        onToggled: (value) => ZaloClient.composerCompact = !value
    }
}
