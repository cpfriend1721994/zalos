pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: appearanceTab
    property bool compact: false
    spacing: 18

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
                previewColor: ThemeManager.previewColor(0, ThemeManager.lightVariant, "surface")
                onChosen: ThemeManager.setThemeMode(0)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    color: ThemeManager.previewColor(0, ThemeManager.lightVariant, "rail")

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
                    color: ThemeManager.previewColor(0, ThemeManager.lightVariant, "chat")

                    Rectangle {
                        width: Math.min(44, parent.width - 16); height: 18; radius: 4
                        color: ThemeManager.previewColor(0, ThemeManager.lightVariant, "bubbleMine")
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
                previewColor: ThemeManager.previewColor(1, ThemeManager.darkVariant, "surface")
                onChosen: ThemeManager.setThemeMode(1)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    color: ThemeManager.previewColor(1, ThemeManager.darkVariant, "rail")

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
                    color: ThemeManager.previewColor(1, ThemeManager.darkVariant, "chat")

                    Rectangle {
                        width: Math.min(44, parent.width - 16); height: 18; radius: 4
                        color: ThemeManager.previewColor(1, ThemeManager.darkVariant, "bubbleMine")
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 8
                    }
                }
            }

            SettingsPreviewOption {
                label: I18n.t("Theo hệ thống", "System Theme")
                selected: ThemeManager.themeMode === 2
                previewColor: "#22262B"
                splitLeftColor: "#FFFFFF"
                onChosen: ThemeManager.setThemeMode(2)

                Rectangle {
                    x: 4; y: 4
                    width: 22
                    height: parent.height - 8
                    radius: 4
                    color: "#005AE0"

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
                    width: Math.max(0, Math.floor(parent.width / 2) - 30)
                    height: parent.height - 8
                    radius: 4
                    color: "#EBECF0"

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: Math.min(4, parent.width)
                        color: parent.color
                    }

                    Rectangle {
                        width: Math.min(22, Math.max(0, parent.width - 8))
                        height: 14
                        radius: 4
                        color: "#E5F1FF"
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 8
                        anchors.right: parent.right
                        anchors.rightMargin: 4
                    }
                }

                Rectangle {
                    x: Math.floor(parent.width / 2); y: 4
                    width: Math.max(0, parent.width - Math.floor(parent.width / 2) - 4)
                    height: parent.height - 8
                    radius: 4
                    color: "#16191D"

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: Math.min(4, parent.width)
                        color: parent.color
                    }

                    Rectangle {
                        width: Math.min(26, Math.max(0, parent.width - 12))
                        height: 18
                        radius: 4
                        color: "#1F344D"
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

    Text {
        Layout.fillWidth: true
        text: I18n.t("Tỉ lệ giao diện", "Interface scale")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    GridLayout {
        Layout.fillWidth: true
        columns: appearanceTab.compact ? 3 : 6
        columnSpacing: Theme.dp(6)
        rowSpacing: Theme.dp(6)

        SettingsSegmentedOption {
            label: "80%"
            selected: ZaloClient.interfaceScale === 80
            onChosen: ZaloClient.interfaceScale = 80
        }

        SettingsSegmentedOption {
            label: "90%"
            selected: ZaloClient.interfaceScale === 90
            onChosen: ZaloClient.interfaceScale = 90
        }

        SettingsSegmentedOption {
            label: "100%"
            selected: ZaloClient.interfaceScale === 100
            onChosen: ZaloClient.interfaceScale = 100
        }

        SettingsSegmentedOption {
            label: "110%"
            selected: ZaloClient.interfaceScale === 110
            onChosen: ZaloClient.interfaceScale = 110
        }

        SettingsSegmentedOption {
            label: "125%"
            selected: ZaloClient.interfaceScale === 125
            onChosen: ZaloClient.interfaceScale = 125
        }

        SettingsSegmentedOption {
            label: "150%"
            selected: ZaloClient.interfaceScale === 150
            onChosen: ZaloClient.interfaceScale = 150
        }
    }

    SettingsSectionHint {
        text: I18n.t("Áp dụng ngay không cần khởi động lại (hiện tại %1%).",
                     "Applied immediately without restarting (currently %1%).").arg(ThemeManager.effectiveInterfaceScale)
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    Text {
        Layout.fillWidth: true
        text: I18n.t("Phông chữ", "Font")
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontBodyLarge
        color: ThemeManager.textColor
    }

    ZComboBox {
        id: fontChoiceBox
        objectName: "fontChoiceBox"
        Layout.fillWidth: true
        Layout.maximumWidth: Theme.dp(360)
        measureLabels: false
        textRole: "label"
        fontFamilyRole: "family"
        model: {
            const desktop = ThemeManager.desktopFontFamily;
            const items = [
                { label: I18n.t("Mặc định (%1)", "Default (%1)").arg(ThemeManager.defaultFontFamily),
                  value: "", family: ThemeManager.defaultFontFamily },
                { label: desktop.length > 0 ? I18n.t("Theo hệ thống (%1)", "Follow system (%1)").arg(desktop)
                                            : I18n.t("Theo hệ thống", "Follow system"),
                  value: ":desktop", family: desktop }
            ];
            const families = ThemeManager.availableFontFamilies();
            const choice = ThemeManager.fontChoice;
            if (choice.length > 0 && choice !== ":desktop" && families.indexOf(choice) < 0)
                items.push({ label: choice, value: choice, family: choice });
            for (let i = 0; i < families.length; ++i)
                items.push({ label: families[i], value: families[i], family: families[i] });
            return items;
        }
        currentIndex: {
            const choice = ThemeManager.fontChoice;
            for (let i = 0; i < model.length; ++i) {
                if (model[i].value === choice)
                    return i;
            }
            return 0;
        }
        onActivated: (index) => ThemeManager.fontChoice = fontChoiceBox.model[index].value
    }

    SettingsSectionHint {
        text: I18n.t("Mặc định dùng phông có sẵn trong Zalos. Danh sách chỉ gồm các phông trên máy hiển thị được tiếng Việt có dấu.",
                     "Zalos uses its built-in font by default. The list only shows fonts on this computer that can display Vietnamese.")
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

    SettingsToggleRow {
        title: I18n.t("Hiển thị phân loại như thư mục", "Show labels as folders")
        checked: ZaloClient.showLabelFolders
        onToggled: (value) => ZaloClient.showLabelFolders = value
    }

    SettingsToggleRow {
        title: I18n.t("Hiển thị công cụ zBusiness", "Show zBusiness tools")
        checked: ZaloClient.showBusinessButton
        onToggled: (value) => ZaloClient.showBusinessButton = value
    }

    SettingsToggleRow {
        title: I18n.t("Hiển thị trợ lý Kiki", "Show Kiki assistant")
        checked: ZaloClient.showKikiButton
        onToggled: (value) => ZaloClient.showKikiButton = value
    }
}
