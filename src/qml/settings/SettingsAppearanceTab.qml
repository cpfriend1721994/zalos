pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: appearanceTab
    property bool compact: false
    spacing: Theme.dp(8)

    OptionListModel { id: fontOptions }

    property bool colorPickerOpen: false
    readonly property list<string> accentPresets: ["blue", "sky", "indigo", "teal", "emerald", "amber", "orange", "rose", "pink", "violet", "brown", "gray"]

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
        id: themeCol
        objectName: "themeSection"
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(12)

            SettingsPreviewOption {
                label: I18n.t("Zalo Sáng", "Zalo Light")
                selected: ThemeManager.themeMode === 0
                objectName: "lightThemeOption"
                readonly property color lightFrameColor: ThemeManager.lightPreviewSurfaceColor
                previewColor: lightFrameColor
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
                readonly property color darkFrameColor: ThemeManager.darkPreviewSurfaceColor
                previewColor: darkFrameColor
                onChosen: ThemeManager.setThemeMode(1)

                SettingsThemeThumbnail {
                    railColor: ThemeManager.darkPreviewRailColor
                    dotColor: ThemeManager.darkPreviewSurfaceColor
                    chatColor: ThemeManager.darkPreviewChatColor
                    bubbleColor: ThemeManager.darkPreviewBubbleMineColor
                }
            }

            SettingsPreviewOption {
                id: systemOption
                label: I18n.t("Theo hệ thống", "System Theme")
                selected: ThemeManager.themeMode === 2
                objectName: "systemThemeOption"
                readonly property color systemFrameColor: ThemeManager.systemPreviewSurfaceColor
                previewColor: systemFrameColor
                onChosen: ThemeManager.setThemeMode(2)

                SettingsThemeThumbnail {
                    railColor: ThemeManager.systemPreviewRailColor
                    dotColor: ThemeManager.systemPreviewDark() ? "#64748B" : "#FFFFFF"
                    chatColor: ThemeManager.systemPreviewChatColor
                    bubbleColor: ThemeManager.systemPreviewBubbleMineColor
                }
            }
        }

        ZText {
            Layout.fillWidth: true
            visible: ThemeManager.themeMode === 2
            text: I18n.t("Tự đồng bộ màu sắc và chế độ sáng/tối theo hệ thống",
                         "Follows your system colors and light/dark mode")
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
            wrapMode: Text.WordWrap
        }

        Rectangle {
            id: variantSection
            objectName: "themeVariantSection"
            readonly property bool dark: ThemeManager.themeMode === 1
            readonly property int current: dark ? ThemeManager.darkVariant : ThemeManager.lightVariant
            function choose(variant: int): void {
                if (variantSection.dark) ThemeManager.setDarkVariant(variant)
                else ThemeManager.setLightVariant(variant)
            }
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            Layout.fillWidth: true
            implicitHeight: variantColumn.implicitHeight + Theme.dp(24)
            radius: Theme.radiusMedium
            color: ThemeManager.cardBackgroundColor

            ColumnLayout {
                id: variantColumn
                anchors.left: variantSection.left
                anchors.right: variantSection.right
                anchors.verticalCenter: variantSection.verticalCenter
                anchors.leftMargin: Theme.dp(16)
                anchors.rightMargin: Theme.dp(12)
                spacing: Theme.dp(8)

                ZText {
                    Layout.fillWidth: true
                    text: variantSection.dark ? I18n.t("Kiểu Zalo Tối", "Zalo Dark style")
                                              : I18n.t("Kiểu Zalo Sáng", "Zalo Light style")
                }

                ZText {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.dp(-6)
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                    text: variantSection.current === 3
                          ? (variantSection.dark
                             ? I18n.t("Nền xanh đêm dịu mắt khi dùng ban đêm",
                                      "Deep midnight blue, easy on the eyes at night")
                             : I18n.t("Pha nhẹ màu nhấn vào nền giao diện",
                                      "Lightly tints surfaces with your accent colour"))
                          : (variantSection.current === 2
                             ? I18n.t("Chữ và đường viền đậm hơn, dễ đọc hơn",
                                      "Bolder text and borders for readability")
                             : (variantSection.current === 1
                                ? (variantSection.dark
                                   ? I18n.t("Nền đen tuyệt đối, dịu mắt ban đêm",
                                            "True black background for night use")
                                   : I18n.t("Nền trắng ngà ấm áp, đỡ chói mắt",
                                            "Warm ivory background, gentler on the eyes"))
                                : (variantSection.dark
                                   ? I18n.t("Màu Zalo Tối nguyên bản", "The original Zalo Dark colors")
                                   : I18n.t("Màu Zalo Sáng nguyên bản", "The original Zalo Light colors"))))
                }

                Rectangle {
                    id: variantTrack
                    Layout.fillWidth: true
                    Layout.preferredHeight: variantGrid.implicitHeight + Theme.dp(6)
                    radius: Theme.radiusMedium
                    color: ThemeManager.controlFillColor

                    GridLayout {
                        id: variantGrid
                        anchors.left: variantTrack.left
                        anchors.right: variantTrack.right
                        anchors.top: variantTrack.top
                        anchors.margins: Theme.dp(3)
                        columns: appearanceTab.compact ? 1 : 4
                        columnSpacing: Theme.dp(2)
                        rowSpacing: Theme.dp(2)

                        SettingsSegmentedOption {
                            objectName: "themeVariantStandard"
                            label: I18n.t("Chuẩn", "Standard")
                            selected: variantSection.current === 0
                            onChosen: variantSection.choose(0)
                        }

                        SettingsSegmentedOption {
                            objectName: "themeVariantAlternate"
                            label: variantSection.dark ? I18n.t("Siêu tối", "Pitch black")
                                                       : I18n.t("Dịu mắt", "Soft")
                            selected: variantSection.current === 1
                            onChosen: variantSection.choose(1)
                        }

                        SettingsSegmentedOption {
                            objectName: "themeVariantMidnight"
                            visible: variantSection.dark
                            label: I18n.t("Xanh đêm", "Midnight Blue")
                            selected: variantSection.current === 3
                            onChosen: variantSection.choose(3)
                        }

                        SettingsSegmentedOption {
                            objectName: "themeVariantAtmosphere"
                            visible: !variantSection.dark
                            label: I18n.t("Ánh màu", "Tinted")
                            selected: variantSection.current === 3
                            onChosen: variantSection.choose(3)
                        }

                        SettingsSegmentedOption {
                            objectName: "themeVariantHighContrast"
                            label: I18n.t("Tương phản cao", "High contrast")
                            selected: variantSection.current === 2
                            onChosen: variantSection.choose(2)
                        }
                    }
                }
            }
        }

        Rectangle {
            id: accentSection
            objectName: "accentPresetSection"
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            Layout.fillWidth: true
            implicitHeight: accentColumn.implicitHeight + Theme.dp(24)
            radius: Theme.radiusMedium
            color: ThemeManager.cardBackgroundColor

            ColumnLayout {
                id: accentColumn
                anchors.left: accentSection.left
                anchors.right: accentSection.right
                anchors.verticalCenter: accentSection.verticalCenter
                anchors.leftMargin: Theme.dp(16)
                anchors.rightMargin: Theme.dp(12)
                spacing: Theme.dp(8)

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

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
                    readonly property real swatchSize: Theme.dp(34)
                    readonly property int fitting: Math.max(2, Math.floor((accentGrid.width + Theme.dp(8)) / (accentGrid.swatchSize + Theme.dp(8))))
                    Layout.fillWidth: true
                    Layout.leftMargin: -Theme.dp(4)
                    Layout.rightMargin: -Theme.dp(4)
                    columns: Math.min(appearanceTab.accentPresets.length + 1, accentGrid.fitting)
                    columnSpacing: Math.max(0, (accentGrid.width - accentGrid.columns * accentGrid.swatchSize) / (accentGrid.columns - 1))
                    rowSpacing: Theme.dp(8)

                    Repeater {
                        model: appearanceTab.accentPresets

                        Item {
                            id: accentSwatchItem
                            required property string modelData
                            readonly property bool isSelected: ThemeManager.accentPreset === accentSwatchItem.modelData
                            readonly property string swatchColor: ThemeManager.accentPresetSwatch(accentSwatchItem.modelData)

                            width: Theme.dp(34)
                            height: Theme.dp(34)
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: ThemeManager.accentPresetLabel(accentSwatchItem.modelData, I18n.currentLanguage === "en")
                            Accessible.checkable: true
                            Accessible.checked: accentSwatchItem.isSelected
                            Accessible.onPressAction: ThemeManager.setAccentPreset(accentSwatchItem.modelData)

                            Rectangle {
                                anchors.fill: parent
                                radius: width / 2
                                color: ThemeManager.hoverClearColor
                                border.width: accentSwatchItem.isSelected ? 2 : (swatchMouse.containsMouse ? 1 : 0)
                                border.color: accentSwatchItem.isSelected ? ThemeManager.focusRingColor : ThemeManager.borderColor
                            }

                            Rectangle {
                                anchors.centerIn: parent
                                width: Theme.dp(26)
                                height: Theme.dp(26)
                                radius: width / 2
                                color: accentSwatchItem.swatchColor

                                ZIcon {
                                    anchors.centerIn: parent
                                    visible: accentSwatchItem.isSelected
                                    name: "check"
                                    size: 15
                                    color: Theme.textOnColor
                                }
                            }

                            MouseArea {
                                id: swatchMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: ThemeManager.setAccentPreset(accentSwatchItem.modelData)
                            }
                        }
                    }
                    Item {
                        id: customSwatchItem
                        objectName: "accentCustomSwatch"
                        readonly property bool isSelected: ThemeManager.accentPreset === "custom"
                        width: Theme.dp(34)
                        height: Theme.dp(34)
                        Accessible.role: Accessible.Button
                        Accessible.name: ThemeManager.accentPresetLabel("custom", I18n.currentLanguage === "en")
                        Accessible.checkable: true
                        Accessible.checked: customSwatchItem.isSelected
                        Accessible.onPressAction: appearanceTab.colorPickerOpen = true

                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: ThemeManager.hoverClearColor
                            border.width: customSwatchItem.isSelected ? 2 : 0
                            border.color: ThemeManager.focusRingColor
                        }

                        Image {
                            objectName: "accentCustomSwatchImage"
                            anchors.centerIn: parent
                            width: Theme.dp(26)
                            height: Theme.dp(26)
                            source: "image://icon/hue"
                            sourceSize: Qt.size(Theme.dp(26), Theme.dp(26))
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appearanceTab.colorPickerOpen = true
                        }

                        Loader {
                            id: customAccentLoader
                            active: appearanceTab.colorPickerOpen
                            source: active ? Qt.resolvedUrl("SettingsColorPickerPopup.qml") : ""
                            onLoaded: {
                                const popup = customAccentLoader.item as SettingsColorPickerPopup;
                                popup.anchorItem = customSwatchItem;
                                popup.open();
                            }
                        }
                        Connections {
                            target: customAccentLoader.item
                            ignoreUnknownSignals: true
                            function onClosed(): void { appearanceTab.colorPickerOpen = false; }
                        }
                    }
                }
            }
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: Theme.dp(12)
        text: I18n.t("Kích thước & phông chữ", "Size & font")
    }

    SettingsScaleCard {}

    SettingsGroupCard {
        objectName: "fontGroup"
        Layout.topMargin: Theme.dp(4)

        SettingsRow {
            id: fontChoiceRow
            objectName: "fontChoiceRow"
            grouped: true
            title: I18n.t("Phông chữ", "Font")
            subtitle: I18n.t("Chỉ hiển thị các phông trên máy hỗ trợ tiếng Việt có dấu",
                             "Only lists installed fonts that support Vietnamese")

            ZComboBox {
                id: fontChoiceBox
                objectName: "fontChoiceBox"
                chromeMinimumWidth: Math.min(Theme.dp(240), Math.max(Theme.dp(140), fontChoiceRow.width - Theme.dp(28)))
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
