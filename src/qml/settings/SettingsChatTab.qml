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

    SettingsToggleRow {
        objectName: "splitPriorityInboxToggle"
        visible: ZaloClient.isLoggedIn
        title: I18n.t("Phân loại hộp thư Ưu tiên / Khác", "Split Priority & Other inbox")
        subtitle: I18n.t("Đồng bộ với điện thoại để tách các hội thoại ít quan trọng sang mục Khác",
                         "Syncs with your phone to separate lower-priority chats into Other")
        checked: ZaloClient.splitPriorityInbox
        onToggled: (v) => ZaloClient.splitPriorityInbox = v
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(4)
        SettingsSectionTitle { text: I18n.t("Bản đồ mặc định", "Default map") }
        SettingsSectionHint {
            text: I18n.t("Chọn dịch vụ bản đồ mở khi nhấn vào tin nhắn chia sẻ vị trí",
                         "Choose which map service opens when clicking a shared location message")
        }
    }

    ListModel {
        id: mapProvidersModel
        ListElement { provider: "google"; label: "Google Maps"; iconName: "map_google" }
        ListElement { provider: "apple"; label: "Apple Maps"; iconName: "map_apple" }
        ListElement { provider: "osm"; label: "OpenStreetMap"; iconName: "map_osm" }
        ListElement { provider: "here"; label: "HERE WeGo"; iconName: "map_here" }
        ListElement { provider: "waze"; label: "Waze"; iconName: "map_waze" }
        ListElement { provider: "vietmap"; label: "Vietmap"; iconName: "map_vietmap" }
    }

    Flow {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        Repeater {
            model: mapProvidersModel
            delegate: Rectangle {
                id: mapOpt
                required property string provider
                required property string label
                required property string iconName
                readonly property bool selected: ZaloClient.mapProvider === mapOpt.provider
                objectName: "mapProviderOption_" + mapOpt.provider
                width: Math.ceil(mapOptRow.implicitWidth) + Theme.dp(22)
                height: Theme.dp(36)
                radius: Theme.radiusMedium
                color: mapOpt.selected ? ThemeManager.accentTonalColor
                       : (mapOptMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.surfaceColor)
                border.color: mapOpt.selected ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: mapOpt.selected ? 1.5 : 1

                RowLayout {
                    id: mapOptRow
                    anchors.centerIn: parent
                    spacing: Theme.dp(7)
                    ZIcon {
                        name: mapOpt.iconName
                        size: 16
                        color: mapOpt.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                    }
                    Text {
                        text: mapOpt.label
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: mapOpt.selected ? Font.DemiBold : Font.Normal
                        color: mapOpt.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
                    }
                }

                MouseArea {
                    id: mapOptMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ZaloClient.mapProvider = mapOpt.provider
                }
            }
        }
    }
}
