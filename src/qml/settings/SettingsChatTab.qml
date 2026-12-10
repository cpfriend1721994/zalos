pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: 14

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(4)
        SettingsSectionTitle { text: I18n.t("Ô soạn tin", "Message box") }
        SettingsSectionHint {
            text: I18n.t("Chọn kiểu hiển thị ô nhập tin nhắn ở cuối khung trò chuyện",
                         "Choose how the message box appears at the bottom of a chat")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        SettingsPreviewOption {
            objectName: "composerCompactOption"
            label: I18n.t("Gọn (1 hàng)", "Compact (1 row)")
            selected: ZaloClient.composerCompact
            previewColor: ThemeManager.chatBackgroundColor
            onChosen: ZaloClient.composerCompact = true

            Item {
                anchors.fill: parent

                Rectangle {
                    x: Theme.dp(10)
                    y: Theme.dp(10)
                    width: Theme.dp(62)
                    height: Theme.dp(16)
                    radius: Theme.dp(6)
                    color: ThemeManager.chatBubbleTheir
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(38)
                        height: Theme.dp(4)
                        radius: Theme.dp(2)
                        color: ThemeManager.secondaryTextColor
                        opacity: 0.45
                    }
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.dp(10)
                    y: Theme.dp(30)
                    width: Theme.dp(56)
                    height: Theme.dp(16)
                    radius: Theme.dp(6)
                    color: ThemeManager.chatBubbleMine
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(34)
                        height: Theme.dp(4)
                        radius: Theme.dp(2)
                        color: Theme.zaloBlue
                        opacity: 0.45
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: Theme.dp(26)
                    color: ThemeManager.surfaceColor

                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: ThemeManager.borderColor
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(6)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(4)

                        ZIcon { name: "more_horiz"; size: 11; color: ThemeManager.secondaryTextColor }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(14)
                            radius: Theme.dp(7)
                            color: ThemeManager.inputFillColor
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.dp(6)
                                width: Theme.dp(32)
                                height: Theme.dp(3)
                                radius: 1
                                color: ThemeManager.placeholderColor
                                opacity: 0.55
                            }
                        }

                        ZIcon { name: "sticker"; size: 11; color: ThemeManager.secondaryTextColor }
                        ZIcon { name: "send"; size: 11; color: Theme.zaloBlue }
                    }
                }
            }
        }

        SettingsPreviewOption {
            objectName: "composerClassicOption"
            label: I18n.t("Cổ điển (thanh công cụ)", "Classic (toolbar)")
            selected: !ZaloClient.composerCompact
            previewColor: ThemeManager.chatBackgroundColor
            onChosen: ZaloClient.composerCompact = false

            Item {
                anchors.fill: parent

                Rectangle {
                    x: Theme.dp(10)
                    y: Theme.dp(8)
                    width: Theme.dp(58)
                    height: Theme.dp(13)
                    radius: Theme.dp(5)
                    color: ThemeManager.chatBubbleTheir
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(34)
                        height: Theme.dp(3)
                        radius: 1
                        color: ThemeManager.secondaryTextColor
                        opacity: 0.45
                    }
                }

                Rectangle {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.dp(10)
                    y: Theme.dp(24)
                    width: Theme.dp(50)
                    height: Theme.dp(13)
                    radius: Theme.dp(5)
                    color: ThemeManager.chatBubbleMine
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(28)
                        height: Theme.dp(3)
                        radius: 1
                        color: Theme.zaloBlue
                        opacity: 0.45
                    }
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: Theme.dp(44)
                    color: ThemeManager.surfaceColor

                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: ThemeManager.borderColor
                    }

                    Row {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.dp(6)
                        height: Theme.dp(17)
                        spacing: Theme.dp(5)

                        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "sticker"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "image"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "clip"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "poll"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: parent.verticalCenter; name: "format_text"; size: 10; color: ThemeManager.secondaryTextColor }
                    }

                    Rectangle {
                        anchors.top: parent.top
                        anchors.topMargin: Theme.dp(17)
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 1
                        color: ThemeManager.dividerColor
                    }

                    RowLayout {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.top: parent.top
                        anchors.topMargin: Theme.dp(18)
                        anchors.leftMargin: Theme.dp(6)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(4)

                        Rectangle {
                            Layout.preferredWidth: Theme.dp(46)
                            Layout.preferredHeight: Theme.dp(3)
                            radius: 1
                            color: ThemeManager.placeholderColor
                            opacity: 0.55
                        }

                        Item { Layout.fillWidth: true }

                        ZIcon { name: "send"; size: 11; color: Theme.zaloBlue }
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle {
        text: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")
    }

    SettingsSectionHint {
        text: I18n.t("Dùng cho nút gửi nhanh cạnh ô nhập và nút thả nhanh trên mỗi tin nhắn",
                     "Used for the composer quick-send button and quick-react button on each message")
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

    SettingsSectionTitle {
        text: I18n.t("Vị trí tin nhắn của tôi", "My messages position")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        SettingsSegmentedOption {
            objectName: "ownSideLeftOption"
            label: I18n.t("Bên trái", "Left")
            selected: ZaloClient.ownMessageSide === "left"
            onChosen: ZaloClient.ownMessageSide = "left"
        }

        SettingsSegmentedOption {
            objectName: "ownSideRightOption"
            label: I18n.t("Bên phải", "Right")
            selected: ZaloClient.ownMessageSide === "right"
            onChosen: ZaloClient.ownMessageSide = "right"
        }
    }

    SettingsSectionHint {
        text: ZaloClient.ownMessageSide === "right"
            ? I18n.t("Tin nhắn của bạn bên phải, của người khác bên trái.",
                     "Your messages on the right, others' messages on the left.")
            : I18n.t("Tất cả tin nhắn hiển thị bên trái.",
                     "All messages appear on the left.")
    }

    SettingsSectionTitle {
        text: I18n.t("Tin nhắn thoại thành văn bản", "Voice message to text")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        ZTextField {
            id: voiceCommandField
            objectName: "voiceCommandField"
            Layout.fillWidth: true
            placeholderText: I18n.t("Lệnh ({file})", "Command ({file})")
            Component.onCompleted: voiceCommandField.text = ZaloClient.voiceTranscribeCommand
        }
        ZButton {
            objectName: "voiceCommandSave"
            text: I18n.t("Lưu", "Save")
            enabled: voiceCommandField.text !== ZaloClient.voiceTranscribeCommand
            onClicked: ZaloClient.voiceTranscribeCommand = voiceCommandField.text
        }
    }

    SettingsSectionHint {
        text: I18n.t("Lệnh in ra văn bản nhận được. Ví dụ với công cụ whisper.cpp đã cài sẵn: sh -c \"ffmpeg -loglevel error -i {file} -ar 16000 -ac 1 -f wav - | whisper-cli -nt -f -\". Để trống thì nút Thành văn bản bị tắt.",
                     "The command prints the recognised text. Example with whisper.cpp installed: sh -c \"ffmpeg -loglevel error -i {file} -ar 16000 -ac 1 -f wav - | whisper-cli -nt -f -\". Leave empty to turn off To text.")
    }

    SettingsSectionTitle {
        text: I18n.t("Hình nền trò chuyện", "Chat background")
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
        visible: ZaloClient.isLoggedIn
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    RowLayout {
        objectName: "splitPriorityInboxToggle"
        visible: ZaloClient.isLoggedIn
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(4)
            SettingsSectionTitle {
                text: I18n.t("Phân loại hộp thư Ưu tiên / Khác", "Split Priority & Other inbox")
            }
            SettingsSectionHint {
                text: I18n.t("Đồng bộ với điện thoại để tách các hội thoại ít quan trọng sang mục Khác",
                             "Syncs with your phone to separate lower-priority chats into Other")
            }
        }

        ZSwitch {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            checked: ZaloClient.splitPriorityInbox
            onToggled: (v) => ZaloClient.splitPriorityInbox = v
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(4)
            SettingsSectionTitle { text: I18n.t("Bản đồ mặc định", "Default map") }
            SettingsSectionHint {
                text: I18n.t("Chọn dịch vụ bản đồ mở khi nhấn vào tin nhắn chia sẻ vị trí",
                             "Choose which map service opens when clicking a shared location message")
            }
        }

        ZComboBox {
            id: mapProviderCombo
            objectName: "mapProviderCombo"
            Layout.alignment: Qt.AlignVCenter
            chromeMinimumWidth: Theme.dp(180)
            readonly property list<var> options: [
                { provider: "google", title: "Google Maps", iconName: "map_google" },
                { provider: "apple", title: "Apple Maps", iconName: "map_apple" },
                { provider: "osm", title: "OpenStreetMap", iconName: "map_osm" },
                { provider: "here", title: "HERE WeGo", iconName: "map_here" },
                { provider: "waze", title: "Waze", iconName: "map_waze" },
                { provider: "vietmap", title: "Vietmap", iconName: "map_vietmap" }
            ]
            model: mapProviderCombo.options
            textRole: "title"
            iconRole: "iconName"
            currentIndex: {
                const cur = ZaloClient.mapProvider;
                if (cur === "apple") return 1;
                if (cur === "osm") return 2;
                if (cur === "here") return 3;
                if (cur === "waze") return 4;
                if (cur === "vietmap") return 5;
                return 0;
            }
            onActivated: (idx) => {
                if (idx === 1) ZaloClient.mapProvider = "apple";
                else if (idx === 2) ZaloClient.mapProvider = "osm";
                else if (idx === 3) ZaloClient.mapProvider = "here";
                else if (idx === 4) ZaloClient.mapProvider = "waze";
                else if (idx === 5) ZaloClient.mapProvider = "vietmap";
                else ZaloClient.mapProvider = "google";
            }
        }
    }
}
