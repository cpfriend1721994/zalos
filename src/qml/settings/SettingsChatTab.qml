pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: chatTab
    spacing: Theme.dp(8)

    readonly property bool hasBackgroundImage: ZaloClient.settings.chatBackgroundImage !== ""
    readonly property string backgroundMode: ZaloClient.settings.chatBackgroundMode

    SettingsSectionTitle {
        objectName: "chatLookTitle"
        text: I18n.t("Giao diện trò chuyện", "Chat appearance")
    }

    SettingsChatPreview { objectName: "chatPreview" }

    ZFilePicker {
        id: chatBackgroundDialog
        objectName: "chatBackgroundDialog"
        title: I18n.t("Chọn ảnh nền trò chuyện", "Choose chat background image")
        nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
        onAccepted: ZaloClient.settings.chatBackgroundImage = TextUtils.urlText(selectedFile)
    }

    SettingsGroupCard {
        objectName: "chatLookGroup"
        Layout.topMargin: Theme.dp(4)

        SettingsRow {
            id: backgroundRow
            objectName: "chatBackgroundRow"
            grouped: true
            title: I18n.t("Hình nền", "Background")
            subtitle: chatTab.backgroundMode === "avatar" ? I18n.t("Mỗi cuộc trò chuyện một ảnh", "One picture per chat")
                    : chatTab.backgroundMode === "custom" ? I18n.t("Một ảnh cho tất cả", "One picture for all chats")
                    : I18n.t("Nền trơn theo giao diện", "Plain, follows the theme")

            readonly property real optionWidth: Math.min(Theme.dp(110), (backgroundRow.width - Theme.dp(44)) / 3)

            SettingsSegmentedBar {
                objectName: "backgroundOptions"

                SettingsSegmentedOption {
                    objectName: "backgroundNoneOption"
                    Layout.preferredWidth: backgroundRow.optionWidth
                    label: I18n.t("Mặc định", "Default")
                    selected: chatTab.backgroundMode === "none"
                    onChosen: ZaloClient.settings.chatBackgroundMode = "none"
                }

                SettingsSegmentedOption {
                    objectName: "backgroundAvatarOption"
                    Layout.preferredWidth: backgroundRow.optionWidth
                    label: I18n.t("Ảnh đại diện", "Avatar")
                    selected: chatTab.backgroundMode === "avatar"
                    onChosen: ZaloClient.settings.chatBackgroundMode = "avatar"
                }

                SettingsSegmentedOption {
                    objectName: "backgroundCustomOption"
                    Layout.preferredWidth: backgroundRow.optionWidth
                    label: chatTab.hasBackgroundImage ? I18n.t("Ảnh của bạn", "Your image") : I18n.t("Chọn ảnh…", "Choose…")
                    selected: chatTab.backgroundMode === "custom"
                    onChosen: {
                        if (chatTab.hasBackgroundImage) ZaloClient.settings.chatBackgroundMode = "custom";
                        else chatBackgroundDialog.open();
                    }
                }
            }
        }

        SettingsRow {
            objectName: "backgroundImageRow"
            grouped: true
            visible: chatTab.backgroundMode === "custom"
            title: I18n.t("Ảnh đang dùng", "Current image")

            ZButton {
                objectName: "backgroundChangeButton"
                variant: "secondary"
                text: I18n.t("Đổi ảnh…", "Change…")
                onClicked: chatBackgroundDialog.open()
            }

            ZButton {
                objectName: "backgroundRemoveButton"
                variant: "secondary"
                text: I18n.t("Xóa ảnh", "Remove")
                onClicked: ZaloClient.settings.clearChatBackgroundImage()
            }
        }

        SettingsRow {
            objectName: "backgroundOpacityRow"
            grouped: true
            visible: chatTab.backgroundMode !== "none"
            title: I18n.t("Độ đậm của hình nền", "Background strength")

            ZSlider {
                objectName: "backgroundOpacitySlider"
                Layout.preferredWidth: Theme.dp(180)
                from: 0.05
                to: 0.90
                stepSize: 0.05
                value: ZaloClient.settings.chatBackgroundOpacity
                onMoved: ZaloClient.settings.chatBackgroundOpacity = value
            }

            ZText {
                Layout.preferredWidth: Theme.dp(36)
                horizontalAlignment: Text.AlignRight
                text: Math.round(ZaloClient.settings.chatBackgroundOpacity * 100) + "%"
                color: ThemeManager.secondaryTextColor
            }
        }

        SettingsRow {
            id: messageLayoutRow
            objectName: "messageLayoutRow"
            grouped: true
            title: I18n.t("Vị trí tin nhắn", "Message layout")

            readonly property real optionWidth: Math.min(Theme.dp(110), (messageLayoutRow.width - Theme.dp(36)) / 2)

            SettingsSegmentedBar {
                objectName: "messageLayoutOptions"

                SettingsSegmentedOption {
                    objectName: "ownSideRightOption"
                    Layout.preferredWidth: messageLayoutRow.optionWidth
                    label: I18n.t("Hai bên", "Two sides")
                    selected: ZaloClient.settings.ownMessageSide === "right"
                    onChosen: ZaloClient.settings.ownMessageSide = "right"
                }

                SettingsSegmentedOption {
                    objectName: "ownSideLeftOption"
                    Layout.preferredWidth: messageLayoutRow.optionWidth
                    label: I18n.t("Một bên", "One side")
                    selected: ZaloClient.settings.ownMessageSide === "left"
                    onChosen: ZaloClient.settings.ownMessageSide = "left"
                }
            }
        }

        SettingsRow {
            id: composerToolsRow
            objectName: "composerToolsRow"
            grouped: true
            title: I18n.t("Công cụ soạn tin", "Message tools")

            readonly property real optionWidth: Math.min(Theme.dp(110), (composerToolsRow.width - Theme.dp(36)) / 2)

            SettingsSegmentedBar {
                objectName: "composerToolsOptions"

                SettingsSegmentedOption {
                    objectName: "composerToolsButtonOption"
                    Layout.preferredWidth: composerToolsRow.optionWidth
                    label: I18n.t("Nút bên trái", "Left button")
                    selected: !ZaloClient.settings.composerToolsOnTop
                    onChosen: ZaloClient.settings.composerToolsOnTop = false
                }

                SettingsSegmentedOption {
                    objectName: "composerToolsTopOption"
                    Layout.preferredWidth: composerToolsRow.optionWidth
                    label: I18n.t("Hàng bên trên", "Top row")
                    selected: ZaloClient.settings.composerToolsOnTop
                    onChosen: ZaloClient.settings.composerToolsOnTop = true
                }
            }
        }

        SettingsRow {
            id: composerPickerRow
            objectName: "composerPickerRow"
            grouped: true
            title: I18n.t("Biểu tượng, sticker, GIF", "Emoji, stickers, GIFs")

            readonly property real optionWidth: Math.min(Theme.dp(110), (composerPickerRow.width - Theme.dp(36)) / 2)

            SettingsSegmentedBar {
                objectName: "composerPickerOptions"

                SettingsSegmentedOption {
                    objectName: "composerPickerMergedOption"
                    Layout.preferredWidth: composerPickerRow.optionWidth
                    label: I18n.t("Gộp một nút", "One button")
                    selected: !ZaloClient.settings.composerPickerSplit
                    onChosen: ZaloClient.settings.composerPickerSplit = false
                }

                SettingsSegmentedOption {
                    objectName: "composerPickerSplitOption"
                    Layout.preferredWidth: composerPickerRow.optionWidth
                    label: I18n.t("Hiện cả ba", "All three")
                    selected: ZaloClient.settings.composerPickerSplit
                    onChosen: ZaloClient.settings.composerPickerSplit = true
                }
            }
        }

        SettingsRow {
            id: defaultReactionRow
            objectName: "defaultReactionRow"
            grouped: true
            title: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")

            Row {
                id: defaultEmojiRow
                objectName: "defaultEmojiRow"
                readonly property real slotSize: Math.min(Theme.dp(34),
                                                          Math.floor((defaultReactionRow.width - Theme.dp(28) - spacing * reactionRepeater.count)
                                                                     / (reactionRepeater.count + 1)))
                spacing: Theme.dp(4)

                Repeater {
                    id: reactionRepeater
                    model: VariantRowModel { rows: ZaloClient.settings.defaultReactionPickerRows }
                    delegate: Rectangle {
                        id: reactionOption
                        required property string reactionKey
                        required property string reactionEmoji
                        readonly property bool selected: ZaloClient.settings.defaultReaction === reactionKey
                        width: defaultEmojiRow.slotSize
                        height: defaultEmojiRow.slotSize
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
                            font.pixelSize: Math.round(defaultEmojiRow.slotSize * 0.6)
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
                    width: defaultEmojiRow.slotSize
                    height: defaultEmojiRow.slotSize
                    radius: width / 2
                    color: ZaloClient.settings.defaultReactionIsCustom ? Theme.zaloBlueLight
                                    : (moreReactionMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.cardBackgroundColor)
                    border.width: ZaloClient.settings.defaultReactionIsCustom ? 2 : 1
                    border.color: ZaloClient.settings.defaultReactionIsCustom ? Theme.zaloBlue : ThemeManager.borderColor

                    ZIcon {
                        anchors.centerIn: parent
                        visible: !ZaloClient.settings.defaultReactionIsCustom
                        name: "sticker"
                        size: Math.round(defaultEmojiRow.slotSize * 0.5)
                        color: ThemeManager.iconColor
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: ZaloClient.settings.defaultReactionIsCustom
                        text: ZaloClient.settings.defaultReactionEmoji
                        textFormat: Text.PlainText
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(defaultEmojiRow.slotSize * 0.6)
                        renderType: Text.NativeRendering
                    }

                    MouseArea {
                        id: moreReactionMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: moreReactionPopupLazy.open()
                    }

                    LazyPopup {
                        id: moreReactionPopupLazy
                        destroyOnClose: true
                        ZPopup {
                            id: moreReactionPopup
                            parent: moreReactionTile
                            x: moreReactionTile.width - moreReactionPopup.width
                            y: moreReactionTile.height + Theme.dp(6)
                            margins: Theme.dp(8)
                            closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

                            Flow {
                                objectName: "allReactionsFlow"
                                width: Math.min(9 * Theme.dp(34) + 8 * Theme.dp(4), chatTab.width - Theme.dp(48))
                                spacing: Theme.dp(4)

                                Repeater {
                                    model: VariantRowModel { rows: ZaloClient.reactionBoard.options() }
                                    delegate: Rectangle {
                                        id: allReactionOption
                                        objectName: "allReactionOption"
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
        }
    }

    SettingsGroupCard {
        objectName: "chatOptionsGroup"
        Layout.topMargin: Theme.dp(4)

        SettingsRow {
            grouped: true
            id: sendKeyRow
            objectName: "sendKeyRow"
            title: I18n.t("Phím gửi", "Send key")
            subtitle: ZaloClient.settings.sendKey === "ctrlEnter"
                ? I18n.t("Ctrl+Enter gửi tin nhắn, Enter xuống dòng", "Ctrl+Enter sends the message, Enter starts a new line")
                : I18n.t("Enter gửi tin nhắn, Shift+Enter xuống dòng", "Enter sends the message, Shift+Enter starts a new line")

            readonly property real optionWidth: Math.min(Theme.dp(110), (sendKeyRow.width - Theme.dp(36)) / 2)

            SettingsSegmentedBar {
                objectName: "sendKeyOptions"

                SettingsSegmentedOption {
                    objectName: "sendKeyEnterOption"
                    Layout.preferredWidth: sendKeyRow.optionWidth
                    label: "Enter"
                    selected: ZaloClient.settings.sendKey === "enter"
                    onChosen: ZaloClient.settings.sendKey = "enter"
                }

                SettingsSegmentedOption {
                    objectName: "sendKeyCtrlEnterOption"
                    Layout.preferredWidth: sendKeyRow.optionWidth
                    label: "Ctrl+Enter"
                    selected: ZaloClient.settings.sendKey === "ctrlEnter"
                    onChosen: ZaloClient.settings.sendKey = "ctrlEnter"
                }
            }
        }

        SettingsRow {
            grouped: true
            objectName: "mapProviderRow"
            title: I18n.t("Bản đồ mặc định", "Default map")
            subtitle: I18n.t("Dịch vụ mở khi nhấn vào tin nhắn vị trí",
                         "Service opened when clicking a shared location")

            ZComboBox {
                id: mapProviderCombo
                objectName: "mapProviderCombo"
                chromeMinimumWidth: translationCombo.implicitWidth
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

        SettingsRow {
            grouped: true
            id: translationRow
            objectName: "translationRow"
            readonly property string targetName: ZaloClient.translator.languageName(ZaloClient.translator.targetLanguage, I18n.currentLanguage === "en")
            title: I18n.t("Dịch tin nhắn", "Translate messages")
            subtitle: ZaloClient.translator.enabled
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
}
