pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ColumnLayout {
    spacing: 14

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(4)
        SettingsSectionTitle { text: I18n.t("Ô soạn tin", "Message box") }
        SettingsSectionHint {
            text: I18n.t("Kiểu hiển thị ô nhập tin nhắn",
                         "Message input bar layout")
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
                id: compactPreviewBody
                anchors.fill: parent

                Rectangle {
                    id: compactBubbleTheir
                    x: Theme.dp(10)
                    y: Theme.dp(10)
                    width: Theme.dp(62)
                    height: Theme.dp(16)
                    radius: Theme.dp(6)
                    color: ThemeManager.chatBubbleTheir
                    Rectangle {
                        anchors.verticalCenter: compactBubbleTheir.verticalCenter
                        anchors.left: compactBubbleTheir.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(38)
                        height: Theme.dp(4)
                        radius: Theme.dp(2)
                        color: ThemeManager.secondaryTextColor
                        opacity: 0.45
                    }
                }

                Rectangle {
                    id: compactBubbleMine
                    anchors.right: compactPreviewBody.right
                    anchors.rightMargin: Theme.dp(10)
                    y: Theme.dp(30)
                    width: Theme.dp(56)
                    height: Theme.dp(16)
                    radius: Theme.dp(6)
                    color: ThemeManager.chatBubbleMine
                    Rectangle {
                        anchors.verticalCenter: compactBubbleMine.verticalCenter
                        anchors.left: compactBubbleMine.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(34)
                        height: Theme.dp(4)
                        radius: Theme.dp(2)
                        color: Theme.zaloBlue
                        opacity: 0.45
                    }
                }

                Rectangle {
                    id: compactComposerBar
                    anchors.left: compactPreviewBody.left
                    anchors.right: compactPreviewBody.right
                    anchors.bottom: compactPreviewBody.bottom
                    height: Theme.dp(26)
                    color: ThemeManager.chatChromeColor

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(6)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(4)

                        ZIcon { name: "more_horiz"; size: 11; color: ThemeManager.secondaryTextColor }

                        Rectangle {
                            id: compactComposerInput
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(14)
                            radius: Theme.dp(7)
                            color: ThemeManager.inputFillColor
                            Rectangle {
                                anchors.verticalCenter: compactComposerInput.verticalCenter
                                anchors.left: compactComposerInput.left
                                anchors.leftMargin: Theme.dp(6)
                                width: Theme.dp(32)
                                height: Theme.dp(3)
                                radius: height / 2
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
                id: classicPreviewBody
                anchors.fill: parent

                Rectangle {
                    id: classicBubbleTheir
                    x: Theme.dp(10)
                    y: Theme.dp(8)
                    width: Theme.dp(58)
                    height: Theme.dp(13)
                    radius: Theme.dp(5)
                    color: ThemeManager.chatBubbleTheir
                    Rectangle {
                        anchors.verticalCenter: classicBubbleTheir.verticalCenter
                        anchors.left: classicBubbleTheir.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(34)
                        height: Theme.dp(3)
                        radius: height / 2
                        color: ThemeManager.secondaryTextColor
                        opacity: 0.45
                    }
                }

                Rectangle {
                    id: classicBubbleMine
                    anchors.right: classicPreviewBody.right
                    anchors.rightMargin: Theme.dp(10)
                    y: Theme.dp(24)
                    width: Theme.dp(50)
                    height: Theme.dp(13)
                    radius: Theme.dp(5)
                    color: ThemeManager.chatBubbleMine
                    Rectangle {
                        anchors.verticalCenter: classicBubbleMine.verticalCenter
                        anchors.left: classicBubbleMine.left
                        anchors.leftMargin: Theme.dp(6)
                        width: Theme.dp(28)
                        height: Theme.dp(3)
                        radius: height / 2
                        color: Theme.zaloBlue
                        opacity: 0.45
                    }
                }

                Rectangle {
                    id: classicComposerBar
                    anchors.left: classicPreviewBody.left
                    anchors.right: classicPreviewBody.right
                    anchors.bottom: classicPreviewBody.bottom
                    height: Theme.dp(44)
                    color: ThemeManager.chatChromeColor

                    Row {
                        id: classicIconRow
                        anchors.top: classicComposerBar.top
                        anchors.left: classicComposerBar.left
                        anchors.leftMargin: Theme.dp(6)
                        height: Theme.dp(17)
                        spacing: Theme.dp(5)

                        ZIcon { anchors.verticalCenter: classicIconRow.verticalCenter; name: "sticker"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: classicIconRow.verticalCenter; name: "image"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: classicIconRow.verticalCenter; name: "clip"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: classicIconRow.verticalCenter; name: "poll"; size: 10; color: ThemeManager.secondaryTextColor }
                        ZIcon { anchors.verticalCenter: classicIconRow.verticalCenter; name: "format_text"; size: 10; color: ThemeManager.secondaryTextColor }
                    }

                    RowLayout {
                        anchors.left: classicComposerBar.left
                        anchors.right: classicComposerBar.right
                        anchors.bottom: classicComposerBar.bottom
                        anchors.top: classicComposerBar.top
                        anchors.topMargin: Theme.dp(18)
                        anchors.leftMargin: Theme.dp(6)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(4)

                        Rectangle {
                            Layout.preferredWidth: Theme.dp(46)
                            Layout.preferredHeight: Theme.dp(3)
                            radius: height / 2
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
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle {
        text: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")
    }

    SettingsSectionHint {
        text: I18n.t("Dùng cho nút gửi nhanh và thả cảm xúc nhanh",
                     "Used for quick-send and quick-react")
    }

    Flickable {
        id: emojiStrip
        Layout.fillWidth: true
        implicitWidth: 0
        implicitHeight: Theme.dp(36)
        readonly property real slotSize: Math.max(Theme.dp(16), Math.min(Theme.dp(36), (width - Theme.dp(6) * emojiRepeater.count) / (emojiRepeater.count + 1)))
        contentWidth: defaultEmojiRow.width
        contentHeight: defaultEmojiRow.height
        clip: true
        interactive: contentWidth > width
        boundsBehavior: Flickable.StopAtBounds

        Row {
            id: defaultEmojiRow
            spacing: Theme.dp(6)

            Repeater {
                id: emojiRepeater
                model: VariantRowModel { rows: ZaloClient.defaultReactionPickerRows }
                delegate: Rectangle {
                    id: reactionOption
                    required property string reactionKey
                    required property string reactionEmoji
                    readonly property bool selected: ZaloClient.defaultReaction === reactionKey
                    width: emojiStrip.slotSize
                    height: emojiStrip.slotSize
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
                        font.pixelSize: Math.round(emojiStrip.slotSize * 0.6)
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

            Rectangle {
                id: moreReactionTile
                objectName: "defaultReactionMoreTile"
                width: emojiStrip.slotSize
                height: emojiStrip.slotSize
                radius: width / 2
                color: ZaloClient.defaultReactionIsCustom ? Theme.zaloBlueLight
                                : (moreReactionMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.cardBackgroundColor)
                border.width: ZaloClient.defaultReactionIsCustom ? 2 : 1
                border.color: ZaloClient.defaultReactionIsCustom ? Theme.zaloBlue : ThemeManager.borderColor

                ZIcon {
                    anchors.centerIn: parent
                    visible: !ZaloClient.defaultReactionIsCustom
                    name: "sticker"
                    size: Math.round(emojiStrip.slotSize * 0.5)
                    color: ThemeManager.iconColor
                }
                Text {
                    anchors.centerIn: parent
                    visible: ZaloClient.defaultReactionIsCustom
                    text: ZaloClient.defaultReactionEmoji
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(emojiStrip.slotSize * 0.6)
                    renderType: Text.NativeRendering
                }

                MouseArea {
                    id: moreReactionMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: moreReactionPopup.open()
                }

                ZPopup {
                    id: moreReactionPopup
                    parent: moreReactionTile
                    x: 0
                    y: moreReactionTile.height + Theme.dp(6)
                    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

                    Flow {
                        width: Theme.dp(6 * 38)
                        spacing: Theme.dp(4)

                        Repeater {
                            model: VariantRowModel { rows: ZaloClient.reactionList() }
                            delegate: Rectangle {
                                id: allReactionOption
                                required property string key
                                required property string emoji
                                width: Theme.dp(34)
                                height: Theme.dp(34)
                                radius: width / 2
                                color: allReactionMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.cardBackgroundColor

                                Text {
                                    anchors.centerIn: parent
                                    text: allReactionOption.emoji
                                    textFormat: Text.PlainText
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontTitleLarge
                                    renderType: Text.NativeRendering
                                }

                                MouseArea {
                                    id: allReactionMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: { ZaloClient.defaultReaction = allReactionOption.key; moreReactionPopup.close(); }
                                }
                            }
                        }
                    }
                }
            }
        }
    }


    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Flow {
        id: backgroundRow
        objectName: "chatBackgroundRow"
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        ColumnLayout {
            width: Math.max(Theme.dp(150), backgroundRow.width - backgroundTiles.width - backgroundRow.spacing)
            spacing: Theme.dp(4)

            SettingsSectionTitle {
                text: I18n.t("Hình nền trò chuyện", "Chat background")
            }

            SettingsSectionHint {
                text: ZaloClient.chatBackgroundMode === "custom"
                    ? I18n.t("Dùng ảnh của bạn. Nhấn lại vào ảnh để đổi ảnh khác.",
                             "Uses your image. Click it again to change it.")
                    : (ZaloClient.chatBackgroundMode === "avatar"
                       ? I18n.t("Dùng ảnh đại diện của từng cuộc trò chuyện.",
                                "Uses the avatar of each conversation.")
                       : I18n.t("Dùng màu nền mặc định của giao diện.",
                                "Uses the theme's default background."))
            }
        }

        Row {
            id: backgroundTiles
            topPadding: Theme.dp(6)
            rightPadding: Theme.dp(6)
            spacing: Theme.dp(10)

            SettingsBackgroundTile {
                objectName: "backgroundNoneTile"
                label: I18n.t("Không dùng ảnh nền", "No background image")
                selected: ZaloClient.chatBackgroundMode === "none"
                onChosen: ZaloClient.chatBackgroundMode = "none"
            }

            SettingsBackgroundTile {
                id: avatarTile
                objectName: "backgroundAvatarTile"
                label: I18n.t("Ảnh đại diện", "Avatar")
                selected: ZaloClient.chatBackgroundMode === "avatar"
                showBubbles: avatarTileImage.status === Image.Ready
                onChosen: ZaloClient.chatBackgroundMode = "avatar"

                ZRoundedImage {
                    id: avatarTileImage
                    anchors.fill: parent
                    visible: avatarTileImage.status === Image.Ready
                    source: ZaloClient.currentConversationAvatar
                    radius: avatarTile.radius
                    opacity: ZaloClient.chatBackgroundOpacity
                    blur: Theme.glassBlur
                    tint: Theme.glassTint
                    tintContrast: 45
                    errorGlyph: false
                }
                ZIcon {
                    anchors.centerIn: parent
                    visible: avatarTileImage.status !== Image.Ready
                    name: "contacts"
                    size: 22
                    color: ThemeManager.secondaryTextColor
                }
            }

            SettingsBackgroundTile {
                id: customTile
                objectName: "backgroundCustomTile"
                readonly property bool hasImage: ZaloClient.chatBackgroundImage !== ""
                label: !customTile.hasImage ? I18n.t("Chọn ảnh từ máy", "Choose an image")
                       : (customTile.selected ? I18n.t("Đổi ảnh khác", "Change image") : I18n.t("Ảnh của bạn", "Your image"))
                selected: ZaloClient.chatBackgroundMode === "custom"
                removable: customTile.hasImage
                showBubbles: customTile.hasImage
                onChosen: {
                    if (customTile.hasImage && !customTile.selected) ZaloClient.chatBackgroundMode = "custom";
                    else chatBackgroundDialog.open();
                }
                onRemoveRequested: ZaloClient.clearChatBackgroundImage()

                ZRoundedImage {
                    anchors.fill: parent
                    visible: customTile.hasImage
                    source: customTile.hasImage ? "file://" + ZaloClient.chatBackgroundImage : ""
                    radius: customTile.radius
                    opacity: ZaloClient.chatBackgroundOpacity
                }
                ZIcon {
                    anchors.centerIn: parent
                    visible: !customTile.hasImage
                    name: "plus"
                    size: 22
                    color: ThemeManager.secondaryTextColor
                }
            }
        }
    }

    ZFilePicker {
        id: chatBackgroundDialog
        objectName: "chatBackgroundDialog"
        title: I18n.t("Chọn ảnh nền trò chuyện", "Choose chat background image")
        nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
        onAccepted: ZaloClient.setChatBackgroundImage(TextUtils.urlText(selectedFile))
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        visible: ZaloClient.chatBackgroundMode !== "none"

        RowLayout {
            Layout.fillWidth: true
            ZText {
                text: I18n.t("Độ mờ đục hình nền", "Background opacity")
            }
            Item { Layout.fillWidth: true }
            ZText {
                text: Math.round(ZaloClient.chatBackgroundOpacity * 100) + "%"
                color: ThemeManager.secondaryTextColor
            }
        }

        ZSlider {
            id: opacitySlider
            Layout.fillWidth: true
            from: 0.05
            to: 0.90
            stepSize: 0.05
            value: ZaloClient.chatBackgroundOpacity
            onMoved: ZaloClient.chatBackgroundOpacity = value
            background: Rectangle {
                id: opacityTrack
                x: opacitySlider.leftPadding
                y: opacitySlider.topPadding + opacitySlider.availableHeight / 2 - height / 2
                implicitWidth: 200
                implicitHeight: 4
                width: opacitySlider.availableWidth
                height: implicitHeight
                radius: height / 2
                color: ThemeManager.borderColor
                Rectangle {
                    width: opacitySlider.visualPosition * opacityTrack.width
                    height: opacityTrack.height
                    color: Theme.zaloBlue
                    radius: height / 2
                }
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        objectName: "messageLayoutRow"
        title: I18n.t("Giao diện nhắn tin", "Message layout")
        subtitle: ZaloClient.ownMessageSide === "right"
            ? I18n.t("Tin của bạn bên phải, tin của người khác bên trái.", "Your messages on the right, others' messages on the left.")
            : I18n.t("Tất cả tin nhắn nằm một hàng bên trái.", "All messages sit in one column on the left.")

        Row {
            objectName: "messageLayoutOptions"
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "ownSideRightOption"
                width: Theme.dp(120)
                label: I18n.t("2 hàng", "2 rows")
                selected: ZaloClient.ownMessageSide === "right"
                onChosen: ZaloClient.ownMessageSide = "right"
            }

            SettingsSegmentedOption {
                objectName: "ownSideLeftOption"
                width: Theme.dp(120)
                label: I18n.t("1 hàng", "1 row")
                selected: ZaloClient.ownMessageSide === "left"
                onChosen: ZaloClient.ownMessageSide = "left"
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        objectName: "sendKeyRow"
        title: I18n.t("Phím gửi", "Send key")
        subtitle: ZaloClient.sendKey === "ctrlEnter"
            ? I18n.t("Ctrl+Enter gửi tin nhắn, Enter xuống dòng.", "Ctrl+Enter sends the message, Enter starts a new line.")
            : I18n.t("Enter gửi tin nhắn, Shift + Enter xuống dòng.", "Enter sends the message, Shift + Enter starts a new line.")

        Row {
            objectName: "sendKeyOptions"
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "sendKeyEnterOption"
                width: Theme.dp(120)
                label: I18n.t("Enter", "Enter")
                selected: ZaloClient.sendKey === "enter"
                onChosen: ZaloClient.sendKey = "enter"
            }

            SettingsSegmentedOption {
                objectName: "sendKeyCtrlEnterOption"
                width: Theme.dp(120)
                label: I18n.t("Ctrl+Enter", "Ctrl+Enter")
                selected: ZaloClient.sendKey === "ctrlEnter"
                onChosen: ZaloClient.sendKey = "ctrlEnter"
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        title: I18n.t("Bản đồ mặc định", "Default map")
        subtitle: I18n.t("Dịch vụ mở khi nhấn vào tin nhắn vị trí",
                         "Service opened when clicking a shared location")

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
            onActivated: function(idx: int): void {
                if (idx === 1) ZaloClient.mapProvider = "apple";
                else if (idx === 2) ZaloClient.mapProvider = "osm";
                else if (idx === 3) ZaloClient.mapProvider = "here";
                else if (idx === 4) ZaloClient.mapProvider = "waze";
                else if (idx === 5) ZaloClient.mapProvider = "vietmap";
                else ZaloClient.mapProvider = "google";
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        id: translationRow
        objectName: "translationRow"
        title: I18n.t("Dịch tin nhắn", "Translate messages")
        subtitle: ZaloClient.translator.enabled
            ? I18n.t("Nhấn chuột phải vào tin nhắn để dịch. Tin bạn chọn dịch được gửi tới Google.",
                     "Right-click a message to translate it. Messages you choose to translate are sent to Google.")
            : I18n.t("Mục Dịch không hiện khi nhấn chuột phải vào tin nhắn.",
                     "Translate is hidden from the message right-click menu.")

        Flow {
            objectName: "translationOptions"
            Layout.preferredWidth: Math.min(Theme.dp(110) * 3 + Theme.dp(6) * 2, translationRow.width - Theme.dp(28))
            spacing: Theme.dp(6)

            SettingsSegmentedOption {
                objectName: "translationOffOption"
                width: Theme.dp(110)
                label: I18n.t("Không dịch", "Off")
                selected: !ZaloClient.translator.enabled
                onChosen: ZaloClient.translator.enabled = false
            }

            SettingsSegmentedOption {
                objectName: "translationEnOption"
                width: Theme.dp(110)
                label: I18n.t("Tiếng Anh", "English")
                selected: ZaloClient.translator.enabled && ZaloClient.translator.targetLanguage === "en"
                onChosen: {
                    ZaloClient.translator.targetLanguage = "en";
                    ZaloClient.translator.enabled = true;
                }
            }

            SettingsSegmentedOption {
                objectName: "translationViOption"
                width: Theme.dp(110)
                label: I18n.t("Tiếng Việt", "Vietnamese")
                selected: ZaloClient.translator.enabled && ZaloClient.translator.targetLanguage === "vi"
                onChosen: {
                    ZaloClient.translator.targetLanguage = "vi";
                    ZaloClient.translator.enabled = true;
                }
            }
        }
    }

}
