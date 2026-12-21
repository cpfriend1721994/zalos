pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: appearanceTab
    property bool compact: false
    spacing: 18

    OptionListModel { id: fontOptions }

    readonly property list<int> scaleMilestones: [80, 100, 125, 150]
    property bool customAccentError: false
    function applyCustomInput(): void {
        const ok = ThemeManager.setCustomAccent(hexField.text);
        appearanceTab.customAccentError = !ok;
        if (ok) customAccentPopup.close();
    }
    readonly property list<string> accentPresets: ["blue", "sky", "indigo", "teal", "emerald", "amber", "orange", "rose", "pink", "violet", "brown", "gray"]

    function accentLabel(preset: string): string {
        switch (preset) {
        case "custom": return I18n.t("Tùy chọn", "Custom");
        case "sky": return I18n.t("Xanh da trời", "Sky");
        case "indigo": return I18n.t("Chàm", "Indigo");
        case "teal": return I18n.t("Xanh ngọc", "Teal");
        case "emerald": return I18n.t("Lục bảo", "Emerald");
        case "amber": return I18n.t("Hổ phách", "Amber");
        case "orange": return I18n.t("Cam", "Orange");
        case "rose": return I18n.t("Đỏ hoa hồng", "Rose");
        case "pink": return I18n.t("Hồng", "Pink");
        case "violet": return I18n.t("Tím", "Violet");
        case "brown": return I18n.t("Nâu", "Brown");
        case "gray": return I18n.t("Xám", "Gray");
        default: return I18n.t("Xanh Zalo", "Zalo Blue");
        }
    }

    function refreshFontOptions(): void {
        fontOptions.clear();
        const desktop = ThemeManager.desktopFontFamily;
        fontOptions.append("", I18n.t("Mặc định (%1)", "Default (%1)").arg(ThemeManager.defaultFontFamily), ThemeManager.defaultFontFamily);
        fontOptions.append(":desktop", desktop !== "" ? I18n.t("Theo hệ thống (%1)", "Follow system (%1)").arg(desktop)
                                                          : I18n.t("Theo hệ thống", "Follow system"), desktop);
        fontOptions.appendFontFamilies(ThemeManager.availableFontFamilies(), ThemeManager.fontChoice);
    }

    function accentSwatch(preset: string): color {
        switch (preset) {
        case "custom": return ThemeManager.customAccentHex;
        case "sky": return "#0284C7";
        case "indigo": return "#4F46E5";
        case "teal": return "#0D9488";
        case "emerald": return "#059669";
        case "amber": return "#D97706";
        case "orange": return "#EA580C";
        case "rose": return "#E11D48";
        case "pink": return "#DB2777";
        case "violet": return "#7C3AED";
        case "brown": return "#8B5E3C";
        case "gray": return "#6B7280";
        default: return "#0068FF";
        }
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
                readonly property color lightFrameColor: ThemeManager.lightPreviewSurfaceColor
                previewColor: lightFrameColor
                onChosen: ThemeManager.setThemeMode(0)

                Item {
                    id: lightPreview
                    anchors.fill: parent

                    Rectangle {
                        id: lightRail
                        x: 4; y: 4
                        width: 22
                        height: lightPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color lightRailColor: ThemeManager.lightPreviewRailColor
                        color: lightRailColor

                        Rectangle {
                            width: 10; height: 10; radius: width / 2
                            color: ThemeManager.lightPreviewSurfaceColor
                            anchors.top: lightRail.top
                            anchors.topMargin: 4
                            anchors.horizontalCenter: lightRail.horizontalCenter
                        }
                    }

                    Rectangle {
                        id: lightChat
                        x: 30; y: 4
                        width: lightPreview.width - 34
                        height: lightPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color lightChatColor: ThemeManager.lightPreviewChatColor
                        color: lightChatColor

                        Rectangle {
                            width: Math.min(44, lightChat.width - 16); height: 18; radius: Theme.radiusSmall
                            readonly property color lightBubbleColor: ThemeManager.lightPreviewBubbleMineColor
                            color: lightBubbleColor
                            anchors.bottom: lightChat.bottom
                            anchors.bottomMargin: 8
                            anchors.right: lightChat.right
                            anchors.rightMargin: 8
                        }
                    }
                }
            }

            SettingsPreviewOption {
                label: I18n.t("Zalo Tối", "Zalo Dark")
                selected: ThemeManager.themeMode === 1
                objectName: "darkThemeOption"
                readonly property color darkFrameColor: ThemeManager.darkPreviewSurfaceColor
                previewColor: darkFrameColor
                onChosen: ThemeManager.setThemeMode(1)

                Item {
                    id: darkPreview
                    anchors.fill: parent

                    Rectangle {
                        id: darkRail
                        x: 4; y: 4
                        width: 22
                        height: darkPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color darkRailColor: ThemeManager.darkPreviewRailColor
                        color: darkRailColor

                        Rectangle {
                            width: 10; height: 10; radius: width / 2
                            color: ThemeManager.darkPreviewSurfaceColor
                            anchors.top: darkRail.top
                            anchors.topMargin: 4
                            anchors.horizontalCenter: darkRail.horizontalCenter
                        }
                    }

                    Rectangle {
                        id: darkChat
                        x: 30; y: 4
                        width: darkPreview.width - 34
                        height: darkPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color darkChatColor: ThemeManager.darkPreviewChatColor
                        color: darkChatColor

                        Rectangle {
                            width: Math.min(44, darkChat.width - 16); height: 18; radius: Theme.radiusSmall
                            readonly property color darkBubbleColor: ThemeManager.darkPreviewBubbleMineColor
                            color: darkBubbleColor
                            anchors.bottom: darkChat.bottom
                            anchors.bottomMargin: 8
                            anchors.right: darkChat.right
                            anchors.rightMargin: 8
                        }
                    }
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

                Item {
                    id: systemPreview
                    anchors.fill: parent

                    Rectangle {
                        id: systemRail
                        x: 4; y: 4
                        width: 22
                        height: systemPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color systemRailColor: ThemeManager.systemPreviewRailColor
                        color: systemRailColor

                        Rectangle {
                            width: 10; height: 10; radius: width / 2
                            color: ThemeManager.systemPreviewDark() ? "#64748B" : "#FFFFFF"
                            anchors.top: systemRail.top
                            anchors.topMargin: 4
                            anchors.horizontalCenter: systemRail.horizontalCenter
                        }
                    }

                    Rectangle {
                        id: systemChat
                        x: 30; y: 4
                        width: systemPreview.width - 34
                        height: systemPreview.height - 8
                        radius: Theme.radiusSmall
                        readonly property color systemChatColor: ThemeManager.systemPreviewChatColor
                        color: systemChatColor

                        Rectangle {
                            width: Math.min(44, systemChat.width - 16); height: 18; radius: Theme.radiusSmall
                            readonly property color systemBubbleColor: ThemeManager.systemPreviewBubbleMineColor
                            color: systemBubbleColor
                            anchors.bottom: systemChat.bottom
                            anchors.bottomMargin: 8
                            anchors.right: systemChat.right
                            anchors.rightMargin: 8
                        }
                    }
                }
            }

            Item { Layout.fillWidth: true }
        }

        ZText {
            Layout.fillWidth: true
            visible: ThemeManager.themeMode === 2
            text: I18n.t("Tự đồng bộ màu sắc và chế độ sáng/tối theo hệ thống.",
                         "Follows your system colors and light/dark mode.")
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
            Layout.topMargin: Theme.dp(4)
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
                    font.weight: Font.DemiBold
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
                             ? I18n.t("Nền xanh đêm dịu mắt khi dùng ban đêm.",
                                      "Deep midnight blue, easy on the eyes at night.")
                             : I18n.t("Pha nhẹ màu nhấn vào nền giao diện.",
                                      "Lightly tints surfaces with your accent colour."))
                          : (variantSection.current === 2
                             ? I18n.t("Chữ và đường viền đậm hơn, dễ đọc hơn.",
                                      "Bolder text and borders for readability.")
                             : (variantSection.current === 1
                                ? (variantSection.dark
                                   ? I18n.t("Nền đen tuyệt đối, dịu mắt ban đêm.",
                                            "True black background for night use.")
                                   : I18n.t("Nền trắng ngà ấm áp, đỡ chói mắt.",
                                            "Warm ivory background, gentler on the eyes."))
                                : (variantSection.dark
                                   ? I18n.t("Màu Zalo Tối nguyên bản.", "The original Zalo Dark colors.")
                                   : I18n.t("Màu Zalo Sáng nguyên bản.", "The original Zalo Light colors."))))
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: appearanceTab.compact ? 1 : 4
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

        Rectangle {
            id: accentSection
            objectName: "accentPresetSection"
            visible: ThemeManager.themeMode === 0 || ThemeManager.themeMode === 1
            Layout.fillWidth: true
            Layout.topMargin: Theme.dp(4)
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

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Màu nhấn", "Accent color")
                    font.weight: Font.DemiBold
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    Repeater {
                        model: appearanceTab.accentPresets

                        Item {
                            id: accentSwatchItem
                            required property string modelData
                            readonly property bool isSelected: ThemeManager.accentPreset === accentSwatchItem.modelData
                            readonly property color swatchColor: appearanceTab.accentSwatch(accentSwatchItem.modelData)

                            width: Theme.dp(34)
                            height: Theme.dp(34)
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: appearanceTab.accentLabel(accentSwatchItem.modelData)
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
                        Accessible.name: appearanceTab.accentLabel("custom")
                        Accessible.checkable: true
                        Accessible.checked: customSwatchItem.isSelected
                        Accessible.onPressAction: customAccentPopup.open()

                        Rectangle {
                            anchors.fill: parent
                            radius: width / 2
                            color: ThemeManager.hoverClearColor
                            border.width: customSwatchItem.isSelected ? 2 : 0
                            border.color: ThemeManager.focusRingColor
                        }

                        Rectangle {
                            id: multiSwatch
                            anchors.centerIn: parent
                            width: Theme.dp(26)
                            height: Theme.dp(26)
                            radius: width / 2
                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: "#FF0000" }
                                GradientStop { position: 0.167; color: "#FFFF00" }
                                GradientStop { position: 0.333; color: "#00FF00" }
                                GradientStop { position: 0.5; color: "#00FFFF" }
                                GradientStop { position: 0.667; color: "#0000FF" }
                                GradientStop { position: 0.833; color: "#FF00FF" }
                                GradientStop { position: 1.0; color: "#FF0000" }
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: customAccentPopup.open()
                        }

                        ZPopup {
                            id: customAccentPopup
                            parent: customSwatchItem
                            x: customSwatchItem.width - customAccentPopup.width
                            y: customSwatchItem.height + Theme.dp(6)
                            margins: Theme.dp(8)
                            width: Theme.dp(220) + customAccentPopup.leftPadding + customAccentPopup.rightPadding
                            height: customAccentBody.implicitHeight + customAccentPopup.topPadding + customAccentPopup.bottomPadding
                            closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
                            property real pickHue: 0.0
                            property real pickSat: 1.0
                            property real pickVal: 1.0
                            readonly property string pickedHex: ThemeManager.hexFromHsv(pickHue, pickSat, pickVal)
                            readonly property color pickedColor: pickedHex
                            readonly property string hueHex: ThemeManager.hexFromHsv(pickHue, 1, 1)
                            onOpened: {
                                customAccentPopup.pickHue = ThemeManager.hueOfHex(ThemeManager.customAccentHex);
                                customAccentPopup.pickSat = ThemeManager.saturationOfHex(ThemeManager.customAccentHex);
                                customAccentPopup.pickVal = ThemeManager.valueOfHex(ThemeManager.customAccentHex);
                                hexField.text = customAccentPopup.pickedHex;
                                hexField.forceActiveFocus();
                            }

                            ColumnLayout {
                                id: customAccentBody
                                width: Theme.dp(220)
                                spacing: Theme.dp(10)

                                Rectangle {
                                    id: svField
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Theme.dp(140)
                                    radius: Theme.dp(6)
                                    clip: true
                                    color: customAccentPopup.hueHex

                                    function pick(mx: real, my: real): void {
                                        customAccentPopup.pickSat = Math.max(0, Math.min(1, mx / svField.width));
                                        customAccentPopup.pickVal = Math.max(0, Math.min(1, 1 - my / svField.height));
                                        hexField.text = customAccentPopup.pickedHex;
                                    }

                                    Rectangle {
                                        anchors.fill: parent
                                        gradient: Gradient {
                                            orientation: Gradient.Horizontal
                                            GradientStop { position: 0.0; color: "#FFFFFFFF" }
                                            GradientStop { position: 1.0; color: "#00FFFFFF" }
                                        }
                                    }

                                    Rectangle {
                                        anchors.fill: parent
                                        gradient: Gradient {
                                            GradientStop { position: 0.0; color: "#00000000" }
                                            GradientStop { position: 1.0; color: "#FF000000" }
                                        }
                                    }

                                    Rectangle {
                                        width: Theme.dp(14)
                                        height: width
                                        radius: width / 2
                                        x: customAccentPopup.pickSat * svField.width - width / 2
                                        y: (1 - customAccentPopup.pickVal) * svField.height - height / 2
                                        color: customAccentPopup.pickedColor
                                        border.width: 2
                                        border.color: "#FFFFFF"
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.CrossCursor
                                        onPressed: function(mouse: MouseEvent): void { svField.pick(mouse.x, mouse.y); }
                                        onPositionChanged: function(mouse: MouseEvent): void { if (pressed) svField.pick(mouse.x, mouse.y); }
                                    }
                                }

                                Rectangle {
                                    id: hueBar
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: Theme.dp(14)
                                    radius: height / 2

                                    function pickHueAt(mx: real): void {
                                        customAccentPopup.pickHue = Math.max(0, Math.min(1, mx / hueBar.width));
                                        hexField.text = customAccentPopup.pickedHex;
                                    }

                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0.0; color: "#FF0000" }
                                        GradientStop { position: 0.167; color: "#FFFF00" }
                                        GradientStop { position: 0.333; color: "#00FF00" }
                                        GradientStop { position: 0.5; color: "#00FFFF" }
                                        GradientStop { position: 0.667; color: "#0000FF" }
                                        GradientStop { position: 0.833; color: "#FF00FF" }
                                        GradientStop { position: 1.0; color: "#FF0000" }
                                    }

                                    Rectangle {
                                        width: Theme.dp(16)
                                        height: width
                                        radius: width / 2
                                        x: customAccentPopup.pickHue * hueBar.width - width / 2
                                        y: (hueBar.height - height) / 2
                                        color: customAccentPopup.hueHex
                                        border.width: 2
                                        border.color: "#FFFFFF"
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onPressed: function(mouse: MouseEvent): void { hueBar.pickHueAt(mouse.x); }
                                        onPositionChanged: function(mouse: MouseEvent): void { if (pressed) hueBar.pickHueAt(mouse.x); }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.dp(8)

                                    Rectangle {
                                        Layout.preferredWidth: Theme.dp(28)
                                        Layout.preferredHeight: Theme.dp(28)
                                        radius: width / 2
                                        color: customAccentPopup.pickedColor
                                        border.width: 1
                                        border.color: ThemeManager.borderColor
                                    }

                                    ZTextField {
                                        id: hexField
                                        objectName: "accentCustomInput"
                                        Layout.fillWidth: true
                                        placeholderText: "#RRGGBB"
                                        onAccepted: appearanceTab.applyCustomInput()
                                    }
                                }

                                ZButton {
                                    objectName: "accentCustomApply"
                                    Layout.alignment: Qt.AlignRight
                                    text: I18n.t("Áp dụng", "Apply")
                                    onClicked: appearanceTab.applyCustomInput()
                                }

                                ZText {
                                    objectName: "accentCustomStatus"
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                    visible: text !== ""
                                    color: appearanceTab.customAccentError ? ThemeManager.dangerHoverColor : ThemeManager.secondaryTextColor
                                    text: appearanceTab.customAccentError
                                          ? I18n.t("Mã màu không hợp lệ. Nhập dạng #RRGGBB.", "Invalid color. Enter the form #RRGGBB.")
                                          : (ThemeManager.customAccentAdjusted
                                             ? I18n.t("Màu đã được tăng độ sáng để dễ đọc trên nền này.", "Color was lightened to stay readable on this background.")
                                             : "")
                                }
                            }
                        }
                    }
                }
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
            subtitle: I18n.t("Tự vẽ thanh tiêu đề và nút điều khiển cửa sổ. Bật nếu thiếu thanh tiêu đề.",
                             "Draw Zalos's own title bar and window controls. Enable if the window lacks one.")
            checked: ZaloClient.customWindowFrame
            onToggled: function(value: bool): void { ZaloClient.customWindowFrame = value; }
        }

        Rectangle {
            id: frameRestartCard
            visible: ZaloClient.windowFrameRestartRequired
            Layout.fillWidth: true
            implicitHeight: frameRestartRow.implicitHeight + 16
            radius: Theme.radiusMedium
            color: Theme.zaloBlueLight
            border.color: Theme.zaloBlue
            border.width: 1

            RowLayout {
                id: frameRestartRow
                anchors.left: frameRestartCard.left
                anchors.right: frameRestartCard.right
                anchors.verticalCenter: frameRestartCard.verticalCenter
                anchors.margins: 12
                spacing: 10

                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Cần khởi động lại Zalos để đổi khung cửa sổ.",
                                 "Restart Zalos to change the window frame.")
                    font.pixelSize: Theme.fontSmall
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
        id: scaleCard
        objectName: "interfaceScaleRow"
        Layout.fillWidth: true
        implicitHeight: scaleCol.implicitHeight + Theme.dp(24)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        activeFocusOnTab: true
        readonly property bool cardFocused: scaleCard.activeFocus || scaleSlider.activeFocus
        border.color: Theme.activeness
        border.width: scaleCard.cardFocused ? 2 : 0
        property real wheelDeltaAccum: 0

        MouseArea {
            anchors.fill: parent
            z: -1
            onClicked: scaleSlider.forceActiveFocus()
        }

        HoverHandler { id: scaleHover }

        WheelHandler {
            enabled: scaleCard.cardFocused || scaleHover.hovered
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: function(event: WheelEvent): void {
                scaleCard.wheelDeltaAccum += event.angleDelta.y;
                if (Math.abs(scaleCard.wheelDeltaAccum) >= 120) {
                    const steps = scaleCard.wheelDeltaAccum > 0 ? 1 : -1;
                    scaleCard.wheelDeltaAccum = 0;
                    ZaloClient.stepInterfaceScale(steps);
                }
                event.accepted = true;
            }
        }

        Keys.onUpPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(1); event.accepted = true; }
        Keys.onRightPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(1); event.accepted = true; }
        Keys.onDownPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(-1); event.accepted = true; }
        Keys.onLeftPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(-1); event.accepted = true; }

        ColumnLayout {
            id: scaleCol
            anchors.left: scaleCard.left
            anchors.right: scaleCard.right
            anchors.verticalCenter: scaleCard.verticalCenter
            anchors.margins: Theme.dp(14)
            spacing: Theme.dp(10)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Tỉ lệ giao diện", "Interface scale")
                    font.weight: Font.DemiBold
                }

                TextMetrics {
                    id: scalePillMetrics
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontSmall
                    text: "150%"
                }

                Rectangle {
                    Layout.preferredWidth: Math.ceil(scalePillMetrics.advanceWidth) + Theme.dp(16)
                    Layout.preferredHeight: Theme.dp(24)
                    radius: Theme.radiusRound
                    color: Theme.zaloBlueLight

                    ZText {
                        anchors.centerIn: parent
                        text: Math.round(scaleSlider.value) + "%"
                        font.weight: Font.DemiBold
                        font.pixelSize: Theme.fontSmall
                        color: Theme.zaloBlueTonalText
                    }
                }

                ZButton {
                    objectName: "interfaceScaleResetButton"
                    variant: "tonal"
                    implicitHeight: Theme.dp(26)
                    visible: ZaloClient.interfaceScale !== 100
                    enabled: ZaloClient.interfaceScale !== 100
                    text: I18n.t("Đặt lại", "Reset")
                    onClicked: ZaloClient.interfaceScale = 100
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                ZIconButton {
                    objectName: "interfaceScaleZoomOut"
                    iconName: "zoom_out"
                    iconSize: 18
                    enabled: ZaloClient.interfaceScale > 80
                    opacity: enabled ? 1.0 : 0.4
                    tooltip: I18n.t("Thu nhỏ", "Zoom out")
                    onClicked: {
                        scaleSlider.forceActiveFocus();
                        ZaloClient.stepInterfaceScale(-1);
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(4)

                    T.Slider {
                        id: scaleSlider
                        objectName: "interfaceScaleSlider"
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(24)
                        from: 80
                        to: 150
                        stepSize: 5
                        snapMode: T.Slider.SnapAlways
                        live: true
                        value: ZaloClient.interfaceScale

                        onPressedChanged: {
                            if (pressed) {
                                scaleSlider.forceActiveFocus();
                            } else {
                                const next = Math.round(scaleSlider.value);
                                if (ZaloClient.interfaceScale !== next)
                                    ZaloClient.interfaceScale = next;
                            }
                        }

                        onMoved: {
                            if (!pressed) {
                                const next = Math.round(scaleSlider.value);
                                if (ZaloClient.interfaceScale !== next)
                                    ZaloClient.interfaceScale = next;
                            }
                        }

                        Keys.onUpPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(1); event.accepted = true; }
                        Keys.onRightPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(1); event.accepted = true; }
                        Keys.onDownPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(-1); event.accepted = true; }
                        Keys.onLeftPressed: function(event: KeyEvent): void { ZaloClient.stepInterfaceScale(-1); event.accepted = true; }

                        background: Item {
                            id: scaleBackground
                            x: scaleSlider.leftPadding
                            y: scaleSlider.topPadding + scaleSlider.availableHeight / 2 - height / 2
                            width: scaleSlider.availableWidth
                            height: Theme.dp(12)

                            Rectangle {
                                id: scaleTrack
                                anchors.verticalCenter: scaleBackground.verticalCenter
                                width: scaleBackground.width
                                height: Theme.dp(4)
                                radius: height / 2
                                color: ThemeManager.controlBorderColor

                                Rectangle {
                                    width: scaleSlider.visualPosition * scaleTrack.width
                                    height: scaleTrack.height
                                    radius: scaleTrack.radius
                                    color: Theme.zaloBlue
                                }
                            }

                            Repeater {
                                model: 15
                                Rectangle {
                                    required property int index
                                    readonly property real ratio: index / 14.0
                                    x: Math.round(ratio * (scaleBackground.width - width))
                                    anchors.verticalCenter: scaleBackground.verticalCenter
                                    width: index % 5 === 0 ? Theme.dp(3) : Theme.dp(2)
                                    height: index % 5 === 0 ? Theme.dp(10) : Theme.dp(6)
                                    radius: width / 2
                                    color: ratio <= scaleSlider.visualPosition ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                    opacity: ratio <= scaleSlider.visualPosition ? 0.9 : 0.45
                                }
                            }
                        }

                        handle: Rectangle {
                            x: scaleSlider.leftPadding + scaleSlider.visualPosition * (scaleSlider.availableWidth - width)
                            y: scaleSlider.topPadding + scaleSlider.availableHeight / 2 - height / 2
                            width: Theme.dp(16)
                            height: Theme.dp(16)
                            radius: width / 2
                            color: scaleSlider.pressed ? Theme.zaloBlueHover : Theme.zaloBlue
                            border.color: ThemeManager.surfaceColor
                            border.width: 2
                        }
                    }

                    Item {
                        id: milestoneRow
                        Layout.fillWidth: true
                        implicitHeight: Theme.dp(18)

                        Repeater {
                            model: appearanceTab.scaleMilestones
                            Item {
                                id: milestoneItem
                                required property int modelData
                                readonly property real posRatio: (modelData - 80) / 70.0
                                readonly property bool isCurrent: Math.round(scaleSlider.value) === modelData
                                x: Math.max(0, Math.min(milestoneRow.width - width, posRatio * milestoneRow.width - width / 2))
                                width: milestoneLabel.implicitWidth + Theme.dp(8)
                                height: milestoneRow.height

                                ZText {
                                    id: milestoneLabel
                                    anchors.centerIn: parent
                                    text: milestoneItem.modelData + "%"
                                    font.pixelSize: Theme.fontCaption
                                    font.weight: milestoneItem.isCurrent ? Font.DemiBold : Font.Normal
                                    color: milestoneItem.isCurrent ? Theme.linkColor : ThemeManager.secondaryTextColor
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        scaleSlider.forceActiveFocus();
                                        ZaloClient.interfaceScale = milestoneItem.modelData;
                                    }
                                }
                            }
                        }
                    }
                }

                ZIconButton {
                    objectName: "interfaceScaleZoomIn"
                    iconName: "zoom_in"
                    iconSize: 18
                    enabled: ZaloClient.interfaceScale < 150
                    opacity: enabled ? 1.0 : 0.4
                    tooltip: I18n.t("Phóng to", "Zoom in")
                    onClicked: {
                        scaleSlider.forceActiveFocus();
                        ZaloClient.stepInterfaceScale(1);
                    }
                }
            }

            ZText {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: I18n.t(
                    "Phóng to hoặc thu nhỏ chữ, biểu tượng và giao diện.",
                    "Scale text, icons, and layout."
                )
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
        }
    }

    SettingsRow {
        id: fontChoiceRow
        objectName: "fontChoiceRow"
        title: I18n.t("Phông chữ", "Font")
        subtitle: I18n.t("Chỉ hiển thị các phông trên máy hỗ trợ tiếng Việt có dấu.",
                         "Only lists installed fonts that support Vietnamese.")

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
