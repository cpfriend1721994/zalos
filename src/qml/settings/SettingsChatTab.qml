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
                Layout.preferredWidth: Theme.dp(36)
                horizontalAlignment: Text.AlignRight
                text: Math.round(ZaloClient.settings.chatBackgroundOpacity * 100) + "%"
                color: ThemeManager.secondaryTextColor
            }
        }

        SettingsRow {
            objectName: "messageLayoutRow"
            title: I18n.t("Vị trí tin nhắn", "Message layout")

            SettingsSegmentedBar {
                objectName: "messageLayoutOptions"
                value: ZaloClient.settings.ownMessageSide
                onPicked: function(choice: string): void { ZaloClient.settings.ownMessageSide = choice; }

                SettingsSegmentedOption {
                    objectName: "ownSideRightOption"
                    value: "right"
                    label: I18n.t("Hai bên", "Two sides")
                }

                SettingsSegmentedOption {
                    objectName: "ownSideLeftOption"
                    value: "left"
                    label: I18n.t("Một bên", "One side")
                }
            }
        }

        SettingsRow {
            objectName: "composerToolsRow"
            title: I18n.t("Công cụ soạn tin", "Message tools")

            SettingsSegmentedBar {
                objectName: "composerToolsOptions"
                value: ZaloClient.settings.composerToolsOnTop ? "top" : "button"
                onPicked: function(choice: string): void { ZaloClient.settings.composerToolsOnTop = choice === "top"; }

                SettingsSegmentedOption {
                    objectName: "composerToolsButtonOption"
                    value: "button"
                    label: I18n.t("Nút bên trái", "Left button")
                }

                SettingsSegmentedOption {
                    objectName: "composerToolsTopOption"
                    value: "top"
                    label: I18n.t("Hàng bên trên", "Top row")
                }
            }
        }

        SettingsRow {
            objectName: "composerPickerRow"
            title: I18n.t("Biểu tượng, sticker, GIF", "Emoji, stickers, GIFs")

            SettingsSegmentedBar {
                objectName: "composerPickerOptions"
                value: ZaloClient.settings.composerPickerSplit ? "split" : "merged"
                onPicked: function(choice: string): void { ZaloClient.settings.composerPickerSplit = choice === "split"; }

                SettingsSegmentedOption {
                    objectName: "composerPickerMergedOption"
                    value: "merged"
                    label: I18n.t("Gộp một nút", "One button")
                }

                SettingsSegmentedOption {
                    objectName: "composerPickerSplitOption"
                    value: "split"
                    label: I18n.t("Hiện cả ba", "All three")
                }
            }
        }

        SettingsRow {
            id: defaultReactionRow
            objectName: "defaultReactionRow"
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
            objectName: "sendKeyRow"
            title: I18n.t("Phím gửi", "Send key")
            subtitle: ZaloClient.settings.sendKey === "ctrlEnter"
                ? I18n.t("Ctrl+Enter gửi tin nhắn, Enter xuống dòng", "Ctrl+Enter sends the message, Enter starts a new line")
                : I18n.t("Enter gửi tin nhắn, Shift+Enter xuống dòng", "Enter sends the message, Shift+Enter starts a new line")

            SettingsSegmentedBar {
                objectName: "sendKeyOptions"
                value: ZaloClient.settings.sendKey
                onPicked: function(choice: string): void { ZaloClient.settings.sendKey = choice; }

                SettingsSegmentedOption {
                    objectName: "sendKeyEnterOption"
                    value: "enter"
                    label: "Enter"
                }

                SettingsSegmentedOption {
                    objectName: "sendKeyCtrlEnterOption"
                    value: "ctrlEnter"
                    label: "Ctrl+Enter"
                }
            }
        }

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
