pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: chatTab
    spacing: Theme.dp8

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
        Layout.topMargin: Theme.dp4

        SettingsRow {
            objectName: "chatBackgroundRow"
            title: I18n.t("Hình nền", "Background")
            subtitle: chatTab.backgroundMode === "avatar" ? I18n.t("Mỗi cuộc trò chuyện một ảnh", "One picture per chat")
                    : chatTab.backgroundMode === "custom" ? I18n.t("Một ảnh cho tất cả", "One picture for all chats")
                    : I18n.t("Nền trơn theo giao diện", "Plain, follows the theme")

            SettingsSegmentedBar {
                objectName: "backgroundOptions"
                value: chatTab.backgroundMode
                onPicked: function(choice: string): void {
                    if (choice === "custom" && !chatTab.hasBackgroundImage) chatBackgroundDialog.open();
                    else ZaloClient.settings.chatBackgroundMode = choice;
                }

                SettingsSegmentedOption {
                    objectName: "backgroundNoneOption"
                    value: "none"
                    label: I18n.t("Mặc định", "Default")
                }

                SettingsSegmentedOption {
                    objectName: "backgroundAvatarOption"
                    value: "avatar"
                    label: I18n.t("Ảnh đại diện", "Avatar")
                }

                SettingsSegmentedOption {
                    objectName: "backgroundCustomOption"
                    value: "custom"
                    label: chatTab.hasBackgroundImage ? I18n.t("Ảnh của bạn", "Your image") : I18n.t("Chọn ảnh…", "Choose…")
                }
            }
        }

        SettingsRow {
            objectName: "backgroundImageRow"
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
                Layout.preferredWidth: Theme.dp36
                horizontalAlignment: Text.AlignRight
                text: Math.round(ZaloClient.settings.chatBackgroundOpacity * 100) + "%"
                color: ThemeManager.secondaryTextColor
            }
        }

        SettingChoice { setting: "messageLayoutRow" }
        SettingChoice { setting: "composerToolsRow" }

        SettingChoice { setting: "composerPickerRow" }

        SettingsRow {
            id: defaultReactionRow
            objectName: "defaultReactionRow"
            title: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")

            Row {
                id: defaultEmojiRow
                objectName: "defaultEmojiRow"
                readonly property real slotSize: Math.min(Theme.dp34,
                                                          Math.floor((defaultReactionRow.width - Theme.dp28 - spacing * reactionRepeater.count)
                                                                     / (reactionRepeater.count + 1)))
                spacing: Theme.dp4

                Repeater {
                    id: reactionRepeater
                    model: VariantRowModel { rows: ZaloClient.settings.defaultReactionPickerRows }
                    delegate: ZTile {
                        id: reactionOption
                        objectName: "defaultReactionOption"
                        required property string reactionKey
                        required property string reactionEmoji
                        width: defaultEmojiRow.slotSize
                        height: defaultEmojiRow.slotSize
                        radius: width / 2
                        selected: ZaloClient.settings.defaultReaction === reactionOption.reactionKey
                        color: ThemeManager.cardBackgroundColor
                        hoverColor: ThemeManager.inputFillHoverColor
                        selectedColor: Theme.zaloBlueLight
                        borderWidth: 1
                        selectedBorderWidth: 2
                        selectedBorderColor: Theme.zaloBlue
                        text: reactionOption.reactionEmoji
                        fontPx: Math.round(defaultEmojiRow.slotSize * 0.6)
                        onClicked: ZaloClient.settings.defaultReaction = reactionOption.reactionKey
                    }
                }

                ZTile {
                    id: moreReactionTile
                    objectName: "defaultReactionMoreTile"
                    width: defaultEmojiRow.slotSize
                    height: defaultEmojiRow.slotSize
                    radius: width / 2
                    selected: ZaloClient.settings.defaultReactionIsCustom
                    color: ThemeManager.cardBackgroundColor
                    hoverColor: ThemeManager.inputFillHoverColor
                    selectedColor: Theme.zaloBlueLight
                    borderWidth: 1
                    selectedBorderWidth: 2
                    selectedBorderColor: Theme.zaloBlue
                    iconName: moreReactionTile.selected ? "" : "sticker"
                    iconSize: 17
                    iconColor: ThemeManager.iconColor
                    text: moreReactionTile.selected ? ZaloClient.settings.defaultReactionEmoji : ""
                    fontPx: Math.round(defaultEmojiRow.slotSize * 0.6)
                    onClicked: moreReactionPopupLazy.open()

                    LazyPopup {
                        id: moreReactionPopupLazy
                        destroyOnClose: true
                        ZPopup {
                            id: moreReactionPopup
                            parent: moreReactionTile
                            x: moreReactionTile.width - moreReactionPopup.width
                            y: moreReactionTile.height + Theme.dp6
                            margins: Theme.dp8
                            closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

                            Flow {
                                objectName: "allReactionsFlow"
                                width: Math.min(9 * Theme.dp34 + 8 * Theme.dp4, chatTab.width - Theme.dp48)
                                spacing: Theme.dp4

                                Repeater {
                                    model: VariantRowModel { rows: ZaloClient.reactionBoard.options() }
                                    delegate: ZTile {
                                        id: allReactionOption
                                        objectName: "allReactionOption"
                                        required property string key
                                        required property string emoji
                                        width: Theme.dp34
                                        height: Theme.dp34
                                        radius: width / 2
                                        color: ThemeManager.cardBackgroundColor
                                        hoverColor: ThemeManager.inputFillHoverColor
                                        text: allReactionOption.emoji
                                        fontPx: Theme.fontTitleLarge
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

    SettingsGroupCard {
        objectName: "chatOptionsGroup"
        Layout.topMargin: Theme.dp4

        SettingChoice { setting: "sendKeyRow" }

        SettingsRow {
            objectName: "mapProviderRow"
            title: I18n.t("Bản đồ mặc định", "Default map")
            subtitle: I18n.t("Dịch vụ mở khi nhấn vào tin nhắn vị trí",
                         "Service opened when clicking a shared location")

            ZComboBox {
                id: mapProviderCombo
                objectName: "mapProviderCombo"
                chromeMinimumWidth: translationCombo.implicitWidth
                readonly property list<string> providers: ["google", "apple", "osm", "here", "waze", "vietmap"]
                readonly property list<var> options: [
                    { title: "Google Maps", iconName: "map_google" },
                    { title: "Apple Maps", iconName: "map_apple" },
                    { title: "OpenStreetMap", iconName: "map_osm" },
                    { title: "HERE WeGo", iconName: "map_here" },
                    { title: "Waze", iconName: "map_waze" },
                    { title: "Vietmap", iconName: "map_vietmap" }
                ]
                model: mapProviderCombo.options
                textRole: "title"
                iconRole: "iconName"
                currentIndex: Math.max(0, mapProviderCombo.providers.indexOf(ZaloClient.settings.mapProvider))
                onActivated: function(idx: int): void { ZaloClient.settings.mapProvider = mapProviderCombo.providers[idx]; }
            }
        }

        SettingsRow {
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
