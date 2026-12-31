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

        SettingChoice {
            setting: "chatBackgroundRow"
            held: chatTab.hasBackgroundImage ? "" : "custom"
            onPicked: function(choice: string): void { if (choice === held) chatBackgroundDialog.open(); }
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

        SettingMenu {
            setting: "mapProviderRow"
            iconRole: "icon"
            minimumWidth: translationRow.menuWidth
        }

        SettingMenu {
            id: translationRow
            setting: "translationRow"
            iconRole: "icon"
        }
    }
}
