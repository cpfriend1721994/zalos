pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: appearanceTab
    property bool compact: false
    spacing: 18

    OptionListModel { id: fontOptions }

    function refreshFontOptions(): void {
        fontOptions.clear();
        const desktop = ThemeManager.desktopFontFamily;
        fontOptions.append("", I18n.t("Mặc định (%1)", "Default (%1)").arg(ThemeManager.defaultFontFamily), ThemeManager.defaultFontFamily);
        fontOptions.append(":desktop", desktop.length > 0 ? I18n.t("Theo hệ thống (%1)", "Follow system (%1)").arg(desktop)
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

    SettingsSectionTitle { text: I18n.t("Giao diện", "Appearance") }

    ColumnLayout {
        id: themeCol
        objectName: "themeSection"
        Layout.fillWidth: true
        spacing: 12

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            SettingsPreviewOption {
                label: I18n.t("Zalo Sáng", "Zalo Light")
                selected: ThemeManager.themeMode === 0
                objectName: "lightThemeOption"
                readonly property color lightFrameColor: ThemeManager.previewColor(0, ThemeManager.lightVariant, "surface")
                previewColor: lightFrameColor
                onChosen: ThemeManager.setThemeMode(0)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    readonly property color lightRailColor: ThemeManager.previewColor(0, ThemeManager.lightVariant, "rail")
                    color: lightRailColor

                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: "#FFFFFF"
                        anchors.top: parent.top
                        anchors.topMargin: 4
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }

                Rectangle {
                    x: 30; y: 4
                    width: parent.width - 34
                    height: parent.height - 8
                    radius: 4
                    readonly property color lightChatColor: ThemeManager.previewColor(0, ThemeManager.lightVariant, "chat")
                    color: lightChatColor

                    Rectangle {
                        width: Math.min(44, parent.width - 16); height: 18; radius: 4
                        readonly property color lightBubbleColor: ThemeManager.previewColor(0, ThemeManager.lightVariant, "bubbleMine")
                        color: lightBubbleColor
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                    }
                }
            }

            SettingsPreviewOption {
                label: I18n.t("Zalo Tối", "Zalo Dark")
                selected: ThemeManager.themeMode === 1
                objectName: "darkThemeOption"
                readonly property color darkFrameColor: ThemeManager.previewColor(1, ThemeManager.darkVariant, "surface")
                previewColor: darkFrameColor
                onChosen: ThemeManager.setThemeMode(1)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    readonly property color darkRailColor: ThemeManager.previewColor(1, ThemeManager.darkVariant, "rail")
                    color: darkRailColor

                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: "#64748B"
                        anchors.top: parent.top
                        anchors.topMargin: 4
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }

                Rectangle {
                    x: 30; y: 4
                    width: parent.width - 34
                    height: parent.height - 8
                    radius: 4
                    readonly property color darkChatColor: ThemeManager.previewColor(1, ThemeManager.darkVariant, "chat")
                    color: darkChatColor

                    Rectangle {
                        width: Math.min(44, parent.width - 16); height: 18; radius: 4
                        readonly property color darkBubbleColor: ThemeManager.previewColor(1, ThemeManager.darkVariant, "bubbleMine")
                        color: darkBubbleColor
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                    }
                }
            }

            SettingsPreviewOption {
                id: systemOption
                label: I18n.t("Theo hệ thống", "System Theme")
                selected: ThemeManager.themeMode === 2
                objectName: "systemThemeOption"
                readonly property color systemFrameColor: ThemeManager.systemPreviewColor("surface")
                previewColor: systemFrameColor
                onChosen: ThemeManager.setThemeMode(2)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    readonly property color systemRailColor: ThemeManager.systemPreviewColor("rail")
                    color: systemRailColor

                    Rectangle {
                        width: 10; height: 10; radius: 5
                        color: ThemeManager.systemPreviewDark() ? "#64748B" : "#FFFFFF"
                        anchors.top: parent.top
                        anchors.topMargin: 4
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }

                Rectangle {
                    x: 30; y: 4
                    width: parent.width - 34
                    height: parent.height - 8
                    radius: 4
                    readonly property color systemChatColor: ThemeManager.systemPreviewColor("chat")
                    color: systemChatColor

                    Rectangle {
                        width: Math.min(44, parent.width - 16); height: 18; radius: 4
                        readonly property color systemBubbleColor: ThemeManager.systemPreviewColor("bubbleMine")
                        color: systemBubbleColor
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            visible: ThemeManager.themeMode === 2
            text: I18n.t("Đang áp dụng giao diện hệ thống (kế thừa màu sắc cửa sổ, accent color và chế độ sáng/tối từ Linux Desktop).",
                         "Applying system theme (inheriting window colors, accent color, and dark/light preference from Linux Desktop).")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
            wrapMode: Text.WordWrap
        }

        ColumnLayout {
            id: variantSection
            objectName: "themeVariantSection"
            readonly property bool dark: ThemeManager.themeMode === 1
            readonly property int current: dark ? ThemeManager.darkVariant : ThemeManager.lightVariant
            function choose(variant: int) {
                if (variantSection.dark) ThemeManager.setDarkVariant(variant)
                else ThemeManager.setLightVariant(variant)
            }
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            Layout.fillWidth: true
            Layout.topMargin: Theme.dp(4)
            spacing: Theme.dp(8)

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: variantSection.dark ? I18n.t("Kiểu Zalo Tối", "Zalo Dark style")
                                          : I18n.t("Kiểu Zalo Sáng", "Zalo Light style")
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
            }

            GridLayout {
                Layout.fillWidth: true
                columns: appearanceTab.compact ? 1 : 3
                columnSpacing: Theme.dp(6)
                rowSpacing: Theme.dp(6)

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
                    objectName: "themeVariantHighContrast"
                    label: I18n.t("Tương phản cao", "High contrast")
                    selected: variantSection.current === 2
                    onChosen: variantSection.choose(2)
                }
            }

            SettingsSectionHint {
                textFormat: Text.PlainText
                text: variantSection.current === 2
                      ? I18n.t("Chữ và đường viền đậm hơn để dễ đọc hơn.",
                               "Bolder text and outlines for easier reading.")
                      : (variantSection.current === 1
                         ? (variantSection.dark
                            ? I18n.t("Nền đen tuyệt đối, dịu mắt ban đêm và tiết kiệm pin trên một số màn hình.",
                                     "True black background, easy on the eyes at night and saves battery on some screens.")
                            : I18n.t("Nền trắng ngà, tông màu ấm, đỡ chói khi dùng lâu.",
                                     "Warm ivory background that is gentler on the eyes over long sessions."))
                         : (variantSection.dark
                            ? I18n.t("Màu Zalo Tối nguyên bản.", "The original Zalo Dark colors.")
                            : I18n.t("Màu Zalo Sáng nguyên bản.", "The original Zalo Light colors.")))
            }
        }
    }

    ColumnLayout {
        objectName: "windowFrameSection"
        Layout.fillWidth: true
        spacing: 10

        SettingsToggleRow {
            objectName: "customWindowFrameRow"
            title: I18n.t("Dùng khung cửa sổ của Zalos", "Use Zalos window frame")
            subtitle: I18n.t("Zalos tự vẽ thanh tiêu đề và các nút thu nhỏ, phóng to, đóng. Bật nếu cửa sổ không có thanh tiêu đề.",
                             "Zalos draws its own title bar with minimize, maximize and close buttons. Turn on if the window has no title bar.")
            checked: ZaloClient.customWindowFrame
            onToggled: (value) => ZaloClient.customWindowFrame = value
        }

        Rectangle {
            visible: ZaloClient.windowFrameRestartRequired
            Layout.fillWidth: true
            implicitHeight: frameRestartRow.implicitHeight + 16
            radius: Theme.radiusMedium
            color: Theme.zaloBlueLight
            border.color: Theme.zaloBlue
            border.width: 1

            RowLayout {
                id: frameRestartRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: 12
                spacing: 10

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Cần khởi động lại Zalos để đổi khung cửa sổ.",
                                 "Restart Zalos to change the window frame.")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.textColor
                }

                ZButton {
                    variant: "primary"
                    text: I18n.t("Khởi động lại ngay", "Restart now")
                    onClicked: ZaloClient.restartApp()
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        objectName: "interfaceScaleRow"
        title: I18n.t("Tỉ lệ giao diện", "Interface scale")
        subtitle: I18n.t("Áp dụng ngay không cần khởi động lại (hiện tại %1%).",
                         "Applied immediately without restarting (currently %1%).").arg(ThemeManager.effectiveInterfaceScale)

        ZComboBox {
            id: interfaceScaleBox
            objectName: "interfaceScaleBox"
            Layout.preferredWidth: Theme.dp(160)
            readonly property list<int> scales: [80, 90, 100, 110, 125, 150]
            ListModel {
                id: scaleLabelModel
                ListElement { label: "80%" }
                ListElement { label: "90%" }
                ListElement { label: "100%" }
                ListElement { label: "110%" }
                ListElement { label: "125%" }
                ListElement { label: "150%" }
            }
            model: scaleLabelModel
            textRole: "label"
            currentIndex: Math.max(0, interfaceScaleBox.scaleIndexOf(ZaloClient.interfaceScale))
            function scaleIndexOf(value: int): int {
                for (let i = 0; i < scales.length; ++i) {
                    if (scales[i] === value) return i;
                }
                return -1;
            }
            onActivated: (index) => ZaloClient.interfaceScale = scales[index]
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsRow {
        objectName: "fontChoiceRow"
        title: I18n.t("Phông chữ", "Font")
        subtitle: I18n.t("Mặc định dùng phông có sẵn trong Zalos. Danh sách chỉ gồm các phông trên máy hiển thị được tiếng Việt có dấu.",
                         "Zalos uses its built-in font by default. The list only shows fonts on this computer that can display Vietnamese.")

        ZComboBox {
            id: fontChoiceBox
            objectName: "fontChoiceBox"
            Layout.fillWidth: true
            Layout.maximumWidth: Theme.dp(420)
            measureLabels: false
            textRole: "label"
            fontFamilyRole: "family"
            model: fontOptions
            currentIndex: fontOptions.count > 0 ? fontOptions.indexOfValue(ThemeManager.fontChoice) : 0
            onActivated: (index) => ThemeManager.fontChoice = fontOptions.valueAt(index)
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Text {
        Layout.fillWidth: true
        text: I18n.t("Thanh điều hướng", "Navigation bar")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        SettingsToggleRow {
            Layout.fillWidth: true
            singleLine: true
            title: I18n.t("Phân loại thành thư mục", "Labels as folders")
            checked: ZaloClient.showLabelFolders
            onToggled: (value) => ZaloClient.showLabelFolders = value
        }

        Flow {
            id: navPairRow
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            SettingsToggleRow {
                width: Math.min(navPairRow.width, Math.max(Theme.dp(220), (navPairRow.width - navPairRow.spacing) / 2))
                singleLine: true
                title: I18n.t("Công cụ zBusiness", "zBusiness tools")
                checked: ZaloClient.showBusinessButton
                onToggled: (value) => ZaloClient.showBusinessButton = value
            }

            SettingsToggleRow {
                width: Math.min(navPairRow.width, Math.max(Theme.dp(220), (navPairRow.width - navPairRow.spacing) / 2))
                singleLine: true
                title: I18n.t("Trợ lý Kiki", "Kiki assistant")
                checked: ZaloClient.showKikiButton
                onToggled: (value) => ZaloClient.showKikiButton = value
            }
        }
    }
}
