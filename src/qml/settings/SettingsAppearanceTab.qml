pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: appearanceTab
    property bool compact: false
    spacing: Theme.dp8

    OptionListModel { id: fontOptions }

    readonly property list<string> accentPresets: ["blue", "sky", "indigo", "teal", "emerald", "amber", "orange", "rose", "pink", "violet", "brown", "gray"]

    component AccentSwatch: ZTile {
        id: ring
        width: Theme.dp34
        height: Theme.dp34
        radius: width / 2
        color: ThemeManager.hoverClearColor
        borderWidth: ring.hovered ? 1 : 0
        selectedBorderWidth: 2
        selectedBorderColor: ThemeManager.focusRingColor
        Accessible.role: Accessible.RadioButton
        Accessible.name: ring.tooltip
        Accessible.checkable: true
        Accessible.checked: ring.selected
    }

    function refreshFontOptions(): void {
        fontOptions.clear();
        const desktop = ThemeManager.desktopFontFamily;
        fontOptions.append("", I18n.t("Mặc định (%1)", "Default (%1)").arg(ThemeManager.defaultFontFamily), ThemeManager.defaultFontFamily);
        fontOptions.append(":desktop", desktop !== "" ? I18n.t("Theo hệ thống (%1)", "Follow system (%1)").arg(desktop)
                                                          : I18n.t("Theo hệ thống", "Follow system"), desktop);
        fontOptions.appendFontFamilies(ThemeManager.availableFontFamilies(), ThemeManager.fontChoice);
    }

    Component.onCompleted: appearanceTab.refreshFontOptions()

    Connections {
        target: ThemeManager
        function onDesktopFontFamilyChanged(): void { appearanceTab.refreshFontOptions() }
        function onFontChoiceChanged(): void { appearanceTab.refreshFontOptions() }
    }

    Connections {
        target: I18n
        function onLanguageChanged(): void { appearanceTab.refreshFontOptions() }
    }

    SettingsSectionTitle { text: I18n.t("Chủ đề", "Theme") }

    ColumnLayout {
        objectName: "themeSection"
        Layout.fillWidth: true
        spacing: Theme.dp12

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp12

            SettingsPreviewOption {
                label: I18n.t("Zalo Sáng", "Zalo Light")
                selected: ThemeManager.themeMode === 0
                objectName: "lightThemeOption"
                previewColor: ThemeManager.lightPreviewSurfaceColor
                onChosen: ThemeManager.setThemeMode(0)

                SettingsThemeThumbnail {
                    railColor: ThemeManager.lightPreviewRailColor
                    dotColor: ThemeManager.lightPreviewSurfaceColor
                    chatColor: ThemeManager.lightPreviewChatColor
                    bubbleColor: ThemeManager.lightPreviewBubbleMineColor
                }
            }

            SettingsPreviewOption {
                label: I18n.t("Zalo Tối", "Zalo Dark")
                selected: ThemeManager.themeMode === 1
                objectName: "darkThemeOption"
                previewColor: ThemeManager.darkPreviewSurfaceColor
                onChosen: ThemeManager.setThemeMode(1)

                SettingsThemeThumbnail {
                    railColor: ThemeManager.darkPreviewRailColor
                    dotColor: ThemeManager.darkPreviewSurfaceColor
                    chatColor: ThemeManager.darkPreviewChatColor
                    bubbleColor: ThemeManager.darkPreviewBubbleMineColor
                }
            }

            SettingsPreviewOption {
                label: I18n.t("Theo hệ thống", "System Theme")
                selected: ThemeManager.themeMode === 2
                objectName: "systemThemeOption"
                previewColor: ThemeManager.systemPreviewSurfaceColor
                onChosen: ThemeManager.setThemeMode(2)

                SettingsThemeThumbnail {
                    railColor: ThemeManager.systemPreviewRailColor
                    dotColor: ThemeManager.systemPreviewDark() ? "#64748B" : "#FFFFFF"
                    chatColor: ThemeManager.systemPreviewChatColor
                    bubbleColor: ThemeManager.systemPreviewBubbleMineColor
                }
            }
        }

        ZNote {
            visible: ThemeManager.themeMode === 2
            text: I18n.t("Tự đồng bộ màu sắc và chế độ sáng/tối theo hệ thống",
                         "Follows your system colors and light/dark mode")
        }

        SettingsGroupCard {
            objectName: "themeVariantSection"
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            leftPadding: Theme.dp16
            rightPadding: Theme.dp12
            verticalPadding: Theme.dp12
            spacing: Theme.dp8

            SettingEntry {
                id: variantEntry
                name: ThemeManager.themeMode === 1 ? "themeDarkRow" : "themeLightRow"
            }

            ZTextPair {
                Layout.fillWidth: true
                title: variantEntry.title
                titleWeight: Font.Normal
                detail: variantEntry.subtitle
                detailLines: 0
            }

            SettingOptions {
                Layout.fillWidth: true
                entry: variantEntry
                columns: appearanceTab.compact ? 1 : 4
            }
        }

        SettingsGroupCard {
            objectName: "accentPresetSection"
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            leftPadding: Theme.dp16
            rightPadding: Theme.dp12
            verticalPadding: Theme.dp12
            spacing: Theme.dp8

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp8

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Màu nhấn", "Accent color")
                }

                ZButton {
                    objectName: "accentFromSystemButton"
                    visible: ThemeManager.systemAccentHex !== ""
                    variant: "secondary"
                    text: I18n.t("Lấy màu hệ thống", "Use system color")
                    onClicked: ThemeManager.setCustomAccent(ThemeManager.systemAccentHex)
                }
            }

            Grid {
                id: accentGrid
                objectName: "accentSwatchGrid"
                readonly property real swatchSize: Theme.dp34
                readonly property int fitting: Math.max(2, Math.floor((accentGrid.width + Theme.dp8) / (accentGrid.swatchSize + Theme.dp8)))
                Layout.fillWidth: true
                Layout.leftMargin: -Theme.dp4
                Layout.rightMargin: -Theme.dp4
                columns: Math.min(appearanceTab.accentPresets.length + 1, accentGrid.fitting)
                columnSpacing: Math.max(0, (accentGrid.width - accentGrid.columns * accentGrid.swatchSize) / (accentGrid.columns - 1))
                rowSpacing: Theme.dp8

                Repeater {
                    model: appearanceTab.accentPresets

                    AccentSwatch {
                        id: accentSwatch
                        required property string modelData
                        readonly property string swatchColor: ThemeManager.accentPresetSwatch(accentSwatch.modelData)
                        selected: ThemeManager.accentPreset === accentSwatch.modelData
                        tooltip: ThemeManager.accentPresetLabel(accentSwatch.modelData, I18n.currentLanguage === "en")
                        onClicked: ThemeManager.setAccentPreset(accentSwatch.modelData)

                        ZTile {
                            anchors.centerIn: accentSwatch
                            width: Theme.dp26
                            height: Theme.dp26
                            radius: width / 2
                            enabled: false
                            color: accentSwatch.swatchColor
                            iconName: accentSwatch.selected ? "check" : ""
                            iconSize: 15
                            iconColor: Theme.textOnColor
                        }
                    }
                }

                AccentSwatch {
                    id: customSwatch
                    objectName: "accentCustomSwatch"
                    selected: ThemeManager.accentPreset === "custom"
                    tooltip: ThemeManager.accentPresetLabel("custom", I18n.currentLanguage === "en")
                    onClicked: customAccentLazy.open()

                    Image {
                        objectName: "accentCustomSwatchImage"
                        anchors.centerIn: customSwatch
                        width: Theme.dp26
                        height: Theme.dp26
                        source: "image://icon/hue"
                        sourceSize: Qt.size(Theme.dp26, Theme.dp26)
                    }

                    LazyPopup {
                        id: customAccentLazy
                        destroyOnClose: true
                        SettingsColorPickerPopup { anchorItem: customSwatch }
                    }
                }
            }
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp12
        text: I18n.t("Kích thước & phông chữ", "Size & font")
    }

    SettingsScaleCard {}

    SettingsGroupCard {
        objectName: "fontGroup"
        Layout.topMargin: Theme.dp4

        SettingsRow {
            id: fontChoiceRow
            objectName: "fontChoiceRow"
            title: I18n.t("Phông chữ", "Font")
            subtitle: I18n.t("Chỉ hiển thị các phông trên máy hỗ trợ tiếng Việt có dấu",
                             "Only lists installed fonts that support Vietnamese")

            ZComboBox {
                id: fontChoiceBox
                objectName: "fontChoiceBox"
                chromeMinimumWidth: Math.min(Theme.dp(240), Math.max(Theme.dp(140), fontChoiceRow.width - Theme.dp28))
                Layout.fillWidth: true
                Layout.maximumWidth: Theme.dp(420)
                measureLabels: false
                textRole: "label"
                fontFamilyRole: "family"
                model: fontOptions
                currentIndex: fontOptions.count > 0 ? fontOptions.indexOfValue(ThemeManager.fontChoice) : 0
                onActivated: function(index: int): void { ThemeManager.fontChoice = fontOptions.valueAt(index); }
            }
        }
    }
}
