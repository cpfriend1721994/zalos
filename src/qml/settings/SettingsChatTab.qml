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

        SettingsSectionTitle {
            text: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")
        }

        SettingsSectionHint {
            text: I18n.t("Dùng cho nút gửi nhanh và thả cảm xúc nhanh",
                         "Used for quick-send and quick-react")
        }
    }

    Flickable {
        id: emojiStrip
        Layout.fillWidth: true
        implicitWidth: 0
        implicitHeight: Theme.dp(36)
        readonly property real slotSize: Math.max(Theme.dp(16), Math.min(Theme.dp(36), (width - Theme.dp(6) * emojiRepeater.count) / (emojiRepeater.count + 1)))
        readonly property real slotStep: Math.max(emojiStrip.slotSize + Theme.dp(6), (width - emojiStrip.slotSize) / Math.max(1, emojiRepeater.count))
        contentWidth: defaultEmojiRow.width
        contentHeight: defaultEmojiRow.height
        clip: true
        interactive: contentWidth > width
        boundsBehavior: Flickable.StopAtBounds

        Item {
            id: defaultEmojiRow
            objectName: "defaultEmojiRow"
            width: Math.floor(emojiRepeater.count * emojiStrip.slotStep) + emojiStrip.slotSize
            height: emojiStrip.slotSize

            Repeater {
                id: emojiRepeater
                model: VariantRowModel { rows: ZaloClient.settings.defaultReactionPickerRows }
                delegate: Rectangle {
                    id: reactionOption
                    required property int index
                    required property string reactionKey
                    required property string reactionEmoji
                    readonly property bool selected: ZaloClient.settings.defaultReaction === reactionKey
                    x: Math.floor(reactionOption.index * emojiStrip.slotStep)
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
                        onClicked: ZaloClient.settings.defaultReaction = reactionOption.reactionKey
                    }
                }

            }

            Rectangle {
                id: moreReactionTile
                objectName: "defaultReactionMoreTile"
                x: Math.floor(emojiRepeater.count * emojiStrip.slotStep)
                width: emojiStrip.slotSize
                height: emojiStrip.slotSize
                radius: width / 2
                color: ZaloClient.settings.defaultReactionIsCustom ? Theme.zaloBlueLight
                                : (moreReactionMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.cardBackgroundColor)
                border.width: ZaloClient.settings.defaultReactionIsCustom ? 2 : 1
                border.color: ZaloClient.settings.defaultReactionIsCustom ? Theme.zaloBlue : ThemeManager.borderColor

                ZIcon {
                    anchors.centerIn: parent
                    visible: !ZaloClient.settings.defaultReactionIsCustom
                    name: "sticker"
                    size: Math.round(emojiStrip.slotSize * 0.5)
                    color: ThemeManager.iconColor
                }
                Text {
                    anchors.centerIn: parent
                    visible: ZaloClient.settings.defaultReactionIsCustom
                    text: ZaloClient.settings.defaultReactionEmoji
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
                                    onClicked: { ZaloClient.settings.defaultReaction = allReactionOption.key; moreReactionPopup.close(); }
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

    SettingsPlainRow {
        objectName: "composerStyleRow"
        title: I18n.t("Ô soạn tin", "Message box")
        hint: ZaloClient.settings.composerCompact
            ? I18n.t("Gọn: ô nhập và các nút nằm chung một hàng",
                     "Compact: the input and buttons share one row")
            : I18n.t("Cổ điển: thanh công cụ nằm phía trên ô nhập",
                     "Classic: the toolbar sits above the input")

        SettingsBackgroundTile {
            id: compactTile
            objectName: "composerCompactOption"
            label: I18n.t("Gọn", "Compact")
            selected: ZaloClient.settings.composerCompact
            showBubbles: false
            onChosen: ZaloClient.settings.composerCompact = true

            Rectangle {
                x: Theme.dp(8)
                y: Theme.dp(8)
                width: Theme.dp(30)
                height: Theme.dp(8)
                radius: Theme.dp(4)
                color: ThemeManager.chatBubbleTheir
            }

            Rectangle {
                objectName: "compactOwnBubble"
                x: ZaloClient.settings.ownMessageSide === "left" ? Theme.dp(8) : compactTile.width - width - Theme.dp(8)
                y: Theme.dp(20)
                width: Theme.dp(26)
                height: Theme.dp(8)
                radius: Theme.dp(4)
                color: ThemeManager.chatBubbleMine
            }

            Rectangle {
                id: compactBar
                y: compactTile.height - height
                width: compactTile.width
                height: Theme.dp(18)
                bottomLeftRadius: compactTile.radius
                bottomRightRadius: compactTile.radius
                color: ThemeManager.chatChromeColor

                ZIcon {
                    x: Theme.dp(6)
                    anchors.verticalCenter: compactBar.verticalCenter
                    name: "more_horiz"
                    size: 9
                    color: ThemeManager.secondaryTextColor
                }

                Rectangle {
                    x: Theme.dp(18)
                    anchors.verticalCenter: compactBar.verticalCenter
                    width: compactBar.width - Theme.dp(36)
                    height: Theme.dp(8)
                    radius: Theme.dp(4)
                    color: ThemeManager.inputFillColor
                }

                ZIcon {
                    x: compactBar.width - width - Theme.dp(6)
                    anchors.verticalCenter: compactBar.verticalCenter
                    name: "send"
                    size: 9
                    color: Theme.zaloBlue
                }
            }
        }

        SettingsBackgroundTile {
            id: classicTile
            objectName: "composerClassicOption"
            label: I18n.t("Cổ điển", "Classic")
            selected: !ZaloClient.settings.composerCompact
            showBubbles: false
            onChosen: ZaloClient.settings.composerCompact = false

            Rectangle {
                x: Theme.dp(8)
                y: Theme.dp(5)
                width: Theme.dp(30)
                height: Theme.dp(6)
                radius: Theme.dp(3)
                color: ThemeManager.chatBubbleTheir
            }

            Rectangle {
                objectName: "classicOwnBubble"
                x: ZaloClient.settings.ownMessageSide === "left" ? Theme.dp(8) : classicTile.width - width - Theme.dp(8)
                y: Theme.dp(13)
                width: Theme.dp(26)
                height: Theme.dp(6)
                radius: Theme.dp(3)
                color: ThemeManager.chatBubbleMine
            }

            Rectangle {
                id: classicBar
                y: classicTile.height - height
                width: classicTile.width
                height: Theme.dp(30)
                bottomLeftRadius: classicTile.radius
                bottomRightRadius: classicTile.radius
                color: ThemeManager.chatChromeColor

                Row {
                    x: Theme.dp(6)
                    y: Theme.dp(4)
                    spacing: Theme.dp(4)

                    ZIcon { name: "sticker"; size: 9; color: ThemeManager.secondaryTextColor }
                    ZIcon { name: "image"; size: 9; color: ThemeManager.secondaryTextColor }
                    ZIcon { name: "clip"; size: 9; color: ThemeManager.secondaryTextColor }
                    ZIcon { name: "poll"; size: 9; color: ThemeManager.secondaryTextColor }
                }

                Rectangle {
                    x: Theme.dp(6)
                    y: Theme.dp(21)
                    width: Theme.dp(34)
                    height: Theme.dp(3)
                    radius: height / 2
                    color: ThemeManager.placeholderColor
                    opacity: 0.55
                }

                ZIcon {
                    x: classicBar.width - width - Theme.dp(6)
                    y: Theme.dp(18)
                    name: "send"
                    size: 9
                    color: Theme.zaloBlue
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

    SettingsPlainRow {
        objectName: "chatBackgroundRow"
        title: I18n.t("Hình nền trò chuyện", "Chat background")
        hint: ZaloClient.settings.chatBackgroundMode === "custom"
            ? I18n.t("Dùng ảnh của bạn, nhấn lại vào ảnh để đổi ảnh khác",
                     "Uses your image, click it again to change it")
            : (ZaloClient.settings.chatBackgroundMode === "avatar"
               ? I18n.t("Dùng ảnh đại diện của từng cuộc trò chuyện",
                        "Uses the avatar of each conversation")
               : I18n.t("Dùng màu nền mặc định của giao diện",
                        "Uses the theme's default background"))

        SettingsBackgroundTile {
            objectName: "backgroundNoneTile"
            label: I18n.t("Không dùng ảnh nền", "No background image")
            selected: ZaloClient.settings.chatBackgroundMode === "none"
            onChosen: ZaloClient.settings.chatBackgroundMode = "none"
        }

        SettingsBackgroundTile {
            id: avatarTile
            objectName: "backgroundAvatarTile"
            label: I18n.t("Ảnh đại diện", "Avatar")
            selected: ZaloClient.settings.chatBackgroundMode === "avatar"
            showBubbles: avatarTileImage.status === Image.Ready
            onChosen: ZaloClient.settings.chatBackgroundMode = "avatar"

            ZRoundedImage {
                id: avatarTileImage
                anchors.fill: parent
                visible: avatarTileImage.status === Image.Ready
                source: ZaloClient.currentConversationAvatar
                radius: avatarTile.radius
                opacity: ZaloClient.settings.chatBackgroundOpacity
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
            readonly property bool hasImage: ZaloClient.settings.chatBackgroundImage !== ""
            label: !customTile.hasImage ? I18n.t("Chọn ảnh từ máy", "Choose an image")
                   : (customTile.selected ? I18n.t("Đổi ảnh khác", "Change image") : I18n.t("Ảnh của bạn", "Your image"))
            selected: ZaloClient.settings.chatBackgroundMode === "custom"
            removable: customTile.hasImage
            showBubbles: customTile.hasImage
            onChosen: {
                if (customTile.hasImage && !customTile.selected) ZaloClient.settings.chatBackgroundMode = "custom";
                else chatBackgroundDialog.open();
            }
            onRemoveRequested: ZaloClient.settings.clearChatBackgroundImage()

            ZRoundedImage {
                anchors.fill: parent
                visible: customTile.hasImage
                source: customTile.hasImage ? "file://" + ZaloClient.settings.chatBackgroundImage : ""
                radius: customTile.radius
                opacity: ZaloClient.settings.chatBackgroundOpacity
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

    ZFilePicker {
        id: chatBackgroundDialog
        objectName: "chatBackgroundDialog"
        title: I18n.t("Chọn ảnh nền trò chuyện", "Choose chat background image")
        nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
        onAccepted: ZaloClient.settings.chatBackgroundImage = TextUtils.urlText(selectedFile)
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        visible: ZaloClient.settings.chatBackgroundMode !== "none"

        RowLayout {
            Layout.fillWidth: true
            ZText {
                text: I18n.t("Độ mờ đục hình nền", "Background opacity")
            }
            Item { Layout.fillWidth: true }
            ZText {
                text: Math.round(ZaloClient.settings.chatBackgroundOpacity * 100) + "%"
                color: ThemeManager.secondaryTextColor
            }
        }

        ZSlider {
            id: opacitySlider
            Layout.fillWidth: true
            from: 0.05
            to: 0.90
            stepSize: 0.05
            value: ZaloClient.settings.chatBackgroundOpacity
            onMoved: ZaloClient.settings.chatBackgroundOpacity = value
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

    SettingsPlainRow {
        id: messageLayoutRow
        objectName: "messageLayoutRow"
        title: I18n.t("Giao diện nhắn tin", "Message layout")
        hint: ZaloClient.settings.ownMessageSide === "right"
            ? I18n.t("Tin của bạn bên phải, tin của người khác bên trái", "Your messages on the right, others' messages on the left")
            : I18n.t("Tất cả tin nhắn nằm một hàng bên trái", "All messages sit in one column on the left")

        readonly property real optionWidth: Math.min(Theme.dp(110), (messageLayoutRow.width - Theme.dp(16)) / 2)

        SettingsSegmentedOption {
            objectName: "ownSideRightOption"
            width: messageLayoutRow.optionWidth
            label: I18n.t("2 hàng", "2 rows")
            selected: ZaloClient.settings.ownMessageSide === "right"
            onChosen: ZaloClient.settings.ownMessageSide = "right"
        }

        SettingsSegmentedOption {
            objectName: "ownSideLeftOption"
            width: messageLayoutRow.optionWidth
            label: I18n.t("1 hàng", "1 row")
            selected: ZaloClient.settings.ownMessageSide === "left"
            onChosen: ZaloClient.settings.ownMessageSide = "left"
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsPlainRow {
        id: sendKeyRow
        objectName: "sendKeyRow"
        title: I18n.t("Phím gửi", "Send key")
        hint: ZaloClient.settings.sendKey === "ctrlEnter"
            ? I18n.t("Ctrl+Enter gửi tin nhắn, Enter xuống dòng", "Ctrl+Enter sends the message, Enter starts a new line")
            : I18n.t("Enter gửi tin nhắn, Shift+Enter xuống dòng", "Enter sends the message, Shift+Enter starts a new line")

        readonly property real optionWidth: Math.min(Theme.dp(110), (sendKeyRow.width - Theme.dp(16)) / 2)

        SettingsSegmentedOption {
            objectName: "sendKeyEnterOption"
            width: sendKeyRow.optionWidth
            label: "Enter"
            selected: ZaloClient.settings.sendKey === "enter"
            onChosen: ZaloClient.settings.sendKey = "enter"
        }

        SettingsSegmentedOption {
            objectName: "sendKeyCtrlEnterOption"
            width: sendKeyRow.optionWidth
            label: "Ctrl+Enter"
            selected: ZaloClient.settings.sendKey === "ctrlEnter"
            onChosen: ZaloClient.settings.sendKey = "ctrlEnter"
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsPlainRow {
        objectName: "mapProviderRow"
        title: I18n.t("Bản đồ mặc định", "Default map")
        hint: I18n.t("Dịch vụ mở khi nhấn vào tin nhắn vị trí",
                     "Service opened when clicking a shared location")

        ZComboBox {
            id: mapProviderCombo
            objectName: "mapProviderCombo"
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
                const cur = ZaloClient.settings.mapProvider;
                if (cur === "apple") return 1;
                if (cur === "osm") return 2;
                if (cur === "here") return 3;
                if (cur === "waze") return 4;
                if (cur === "vietmap") return 5;
                return 0;
            }
            onActivated: function(idx: int): void {
                if (idx === 1) ZaloClient.settings.mapProvider = "apple";
                else if (idx === 2) ZaloClient.settings.mapProvider = "osm";
                else if (idx === 3) ZaloClient.settings.mapProvider = "here";
                else if (idx === 4) ZaloClient.settings.mapProvider = "waze";
                else if (idx === 5) ZaloClient.settings.mapProvider = "vietmap";
                else ZaloClient.settings.mapProvider = "google";
            }
        }
    }

    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsPlainRow {
        id: translationRow
        objectName: "translationRow"
        readonly property string targetName: ZaloClient.translator.languageName(ZaloClient.translator.targetLanguage, I18n.currentLanguage === "en")
        title: I18n.t("Dịch tin nhắn", "Translate messages")
        hint: ZaloClient.translator.enabled
            ? I18n.t("Nhấn chuột phải để dịch mọi ngôn ngữ sang " + translationRow.targetName,
                     "Right-click a message to translate any language to " + translationRow.targetName)
            : I18n.t("Mục Dịch đang ẩn trong menu chuột phải",
                     "Translate is hidden from the right-click menu")

        ZComboBox {
            id: translationCombo
            objectName: "translationCombo"
            chromeMinimumWidth: Theme.dp(180)
            readonly property list<var> options: [
                { title: I18n.t("Không dịch", "Off"), iconName: "block" },
                { title: I18n.t("Tiếng Việt", "Vietnamese"), iconName: "lang_vi" },
                { title: I18n.t("Tiếng Anh", "English"), iconName: "lang_en" },
                { title: I18n.t("Tiếng Trung (giản thể)", "Chinese (Simplified)"), iconName: "lang_zh_cn" },
                { title: I18n.t("Tiếng Trung (phồn thể)", "Chinese (Traditional)"), iconName: "lang_zh_tw" },
                { title: I18n.t("Tiếng Nhật", "Japanese"), iconName: "lang_ja" },
                { title: I18n.t("Tiếng Hàn", "Korean"), iconName: "lang_ko" },
                { title: I18n.t("Tiếng Thái", "Thai"), iconName: "lang_th" },
                { title: I18n.t("Tiếng Lào", "Lao"), iconName: "lang_lo" },
                { title: I18n.t("Tiếng Khmer", "Khmer"), iconName: "lang_km" },
                { title: I18n.t("Tiếng Pháp", "French"), iconName: "lang_fr" },
                { title: I18n.t("Tiếng Đức", "German"), iconName: "lang_de" },
                { title: I18n.t("Tiếng Nga", "Russian"), iconName: "lang_ru" }
            ]
            model: translationCombo.options
            textRole: "title"
            iconRole: "iconName"
            currentIndex: !ZaloClient.translator.enabled ? 0 : ZaloClient.translator.targetLanguages.indexOf(ZaloClient.translator.targetLanguage) + 1
            onActivated: function(idx: int): void {
                if (idx === 0) {
                    ZaloClient.translator.enabled = false;
                    return;
                }
                ZaloClient.translator.targetLanguage = ZaloClient.translator.targetLanguages[idx - 1];
                ZaloClient.translator.enabled = true;
            }
        }
    }
}
