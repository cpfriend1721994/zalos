pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Zalos

Item {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    anchors.fill: parent
    visible: ZaloClient.showSettingsModal
    z: 998

    readonly property var systemSounds: ZaloClient.cachedSystemSounds
    readonly property list<string> tabKeys: ["general", "language", "appearance", "chat", "notifications", "privacy", "security", "storage", "sync", "about"]
    property string currentTab: normalizeTab(ZaloClient.settingsInitialTab)

    readonly property bool compact: dialogCard.width < Math.max(Theme.dp(500), navRail.naturalWidth + Theme.dp(260))

    property string pendingSection: ""

    function normalizeTab(key: string): string {
        const tab = key.split(":")[0];
        return tabKeys.indexOf(tab) >= 0 ? tab : "general";
    }

    function applyInitialTab(): void {
        const key = ZaloClient.settingsInitialTab;
        currentTab = normalizeTab(key);
        pendingSection = key.indexOf(":") > 0 ? key.split(":")[1] : "";
        scrollToPendingSection(0);
    }

    function scrollToPendingSection(attempt: int): void {
        if (pendingSection.length === 0) return;
        const page = currentTab === "sync" ? syncTabLoader.item : null;
        const target = page && pendingSection === "backup" ? page.backupSectionItem : null;
        if (!target || target.height <= 0) {
            if (attempt < 8) Qt.callLater(() => root.scrollToPendingSection(attempt + 1));
            return;
        }
        const flick = settingsScroll.contentItem;
        const y = target.mapToItem(contentContainer, 0, 0).y - contentContainer.contentPadding;
        const maxY = flick.contentHeight - flick.height;
        flick.contentY = Math.max(0, Math.min(y, maxY));
        if (y > maxY && attempt < 8) {
            Qt.callLater(() => root.scrollToPendingSection(attempt + 1));
            return;
        }
        pendingSection = "";
    }

    function onShown(): void {
        applyInitialTab();
        ZaloClient.loadSystemSoundsAsync();
    }

    Component.onCompleted: {
        if (visible) root.onShown();
    }
    onVisibleChanged: {
        if (visible) root.onShown();
    }

    Connections {
        target: ZaloClient
        function onSettingsModalChanged() {
            if (ZaloClient.showSettingsModal)
                root.applyInitialTab();
        }
    }

    component SectionTitle: Text {
        Layout.fillWidth: true
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontSubtitle
        color: ThemeManager.textColor
        wrapMode: Text.WordWrap
    }

    component SectionHint: Text {
        Layout.fillWidth: true
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
        wrapMode: Text.WordWrap
    }

    component SettingRow: Rectangle {
        id: settingRow
        property string title: ""
        property string subtitle: ""
        property bool outlined: false
        default property alias trailing: trailingSlot.data

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: outlined ? ThemeManager.borderColor : "transparent"
        border.width: outlined ? 1 : 0

        Flow {
            id: settingLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            ColumnLayout {
                width: Math.max(Theme.dp(150), settingLayout.width - trailingSlot.width - settingLayout.spacing)
                spacing: Theme.dp(2)
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: settingRow.title
                    font.family: Theme.fontFamily
                    font.weight: (settingRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    wrapMode: Text.WordWrap
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: settingRow.subtitle.length > 0
                    text: settingRow.subtitle
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                    elide: Text.ElideMiddle
                }
            }

            RowLayout {
                id: trailingSlot
                spacing: 8
            }
        }
    }

    component ToggleRow: Rectangle {
        id: toggleRow
        property string title: ""
        property string subtitle: ""
        property bool checked: false
        signal toggled(bool value)

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), toggleLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        RowLayout {
            id: toggleLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    text: toggleRow.title
                    font.family: Theme.fontFamily
                    font.weight: (toggleRow.subtitle.length > 0) ? Font.DemiBold : Font.Normal
                    font.pixelSize: Theme.fontBody
                    color: ThemeManager.textColor
                    wrapMode: Text.WordWrap
                }

                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    visible: toggleRow.subtitle.length > 0
                    text: toggleRow.subtitle
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                    wrapMode: Text.WordWrap
                }
            }

            ZSwitch {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                Layout.leftMargin: 12
                checked: toggleRow.checked
                onToggled: function(value) { toggleRow.toggled(value); }
            }
        }
    }

    component SegmentedOption: Rectangle {
        id: segmentedOption
        property string label: ""
        property bool selected: false
        signal chosen()

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(34), segmentLabel.implicitHeight + Theme.dp(10))
        radius: Theme.radiusRound
        color: selected ? Theme.zaloBlueLight
                        : (segmentMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)

        Text {
            id: segmentLabel
            anchors.centerIn: parent
            width: Math.max(0, parent.width - Theme.dp(8))
            horizontalAlignment: Text.AlignHCenter
            text: segmentedOption.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: segmentedOption.selected ? Font.DemiBold : Font.Normal
            color: segmentedOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
            wrapMode: Text.WordWrap
        }

        MouseArea {
            id: segmentMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: segmentedOption.chosen()
        }
    }

    component PreviewOption: ColumnLayout {
        id: previewOption
        property bool selected: false
        property string label: ""
        property color previewColor: "transparent"
        property color splitLeftColor: "transparent"
        default property alias preview: previewHost.data
        signal chosen()

        Layout.fillWidth: true
        Layout.preferredWidth: Theme.dp(140)
        Layout.maximumWidth: Theme.dp(180)
        spacing: Theme.dp(8)

        Rectangle {
            objectName: "themePreviewFrame"
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(90)
            radius: Theme.radiusMedium
            color: previewOption.previewColor
            border.width: 0
            clip: true

            Rectangle {
                visible: previewOption.splitLeftColor.a > 0
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.leftMargin: 1
                anchors.topMargin: 1
                anchors.bottomMargin: 1
                width: Math.max(0, Math.floor(parent.width / 2) - 1)
                radius: Math.max(0, parent.radius - 1)
                color: previewOption.splitLeftColor

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: Math.min(parent.radius, parent.width)
                    color: parent.color
                }
            }

            Item {
                id: previewHost
                anchors.fill: parent
                anchors.margins: 2
            }

            Rectangle {
                anchors.fill: parent
                z: 10
                radius: parent.radius
                color: "transparent"
                border.color: previewOption.selected ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: previewOption.selected ? 2 : 1
            }

            MouseArea {
                anchors.fill: parent
                z: 20
                cursorShape: Qt.PointingHandCursor
                onClicked: previewOption.chosen()
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: previewOption.width
            spacing: 4

            ZRadio {
                checked: previewOption.selected
                onClicked: previewOption.chosen()
            }

            Text {
                Layout.fillWidth: true
                text: previewOption.label
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.textColor
                wrapMode: Text.WordWrap
            }
        }
    }

    component LanguageOption: Rectangle {
        id: langOption
        property string code: "vi"
        property string label: ""
        readonly property bool selected: I18n.currentLanguage === code

        Layout.fillWidth: true
        implicitHeight: 48
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: selected ? Theme.zaloBlue : "transparent"
        border.width: selected ? 2 : 0

        function choose(): void {
            ZaloClient.setAppLanguage(code);
            I18n.setLanguage(code);
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 16
            spacing: 6

            ZRadio {
                checked: langOption.selected
                onClicked: langOption.choose()
            }

            Text {
                Layout.fillWidth: true
                text: langOption.label
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: langOption.selected ? Font.DemiBold : Font.Normal
                color: ThemeManager.textColor
                elide: Text.ElideRight
            }

            ZIcon {
                visible: langOption.selected
                name: "check"
                size: 16
                color: Theme.zaloBlue
            }
        }

        MouseArea {
            anchors.fill: parent
            z: -1
            cursorShape: Qt.PointingHandCursor
            onClicked: langOption.choose()
        }
    }

    component SoundPicker: Rectangle {
        id: soundPicker
        property string title: ""
        property string subtitle: ""
        property string soundType: ""
        property var options: []
        property string selectedKey: ""
        signal picked(string key)

        readonly property bool previewing: ZaloClient.isPreviewPlaying
                                           && ZaloClient.currentPreviewSound === selectedKey

        function indexOfKey(key: string): int {
            for (var i = 0; i < options.length; ++i)
                if (options[i].key === key)
                    return i;
            return 0;
        }

        Layout.fillWidth: true
        implicitHeight: soundLayout.implicitHeight + 24
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        ColumnLayout {
            id: soundLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 12
            anchors.leftMargin: 16
            spacing: 8

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: soundPicker.title
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
                wrapMode: Text.WordWrap
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                visible: soundPicker.subtitle.length > 0
                text: soundPicker.subtitle
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
                wrapMode: Text.WordWrap
            }

            Flow {
                id: soundRow
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: Theme.dp(8)

                ComboBox {
                    id: soundCombo
                    width: Math.min(soundRow.width, Theme.dp(320), implicitWidth)
                    height: Math.max(Theme.dp(34), implicitHeight)
                    model: soundPicker.options
                    textRole: "label"
                    currentIndex: soundPicker.indexOfKey(soundPicker.selectedKey)
                    onActivated: (index) => soundPicker.picked(soundPicker.options[index].key)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: soundCombo.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor
                        border.color: soundCombo.activeFocus ? Theme.zaloBlue : ThemeManager.controlBorderColor
                        border.width: 1
                    }
                    contentItem: Text {
                        leftPadding: Theme.dp(10)
                        rightPadding: Theme.dp(24)
                        width: soundCombo.availableWidth
                        text: soundCombo.displayText
                        font: soundCombo.font
                        color: ThemeManager.textColor
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap
                    }
                    indicator: ZIcon {
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.dp(8)
                        anchors.verticalCenter: parent.verticalCenter
                        name: "arrow_down"
                        size: 14
                        color: ThemeManager.secondaryTextColor
                    }
                    popup: Popup {
                        y: soundCombo.height + Theme.dp(4)
                        width: soundCombo.width
                        padding: Theme.dp(4)
                        contentItem: ListView {
                            clip: true
                            implicitHeight: Math.min(Theme.dp(200), contentHeight)
                            model: soundCombo.popup.visible ? soundCombo.delegateModel : null
                            currentIndex: soundCombo.highlightedIndex
                            ScrollIndicator.vertical: ScrollIndicator { }
                        }
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: ThemeManager.surfaceColor
                            border.color: ThemeManager.borderColor
                            border.width: 1
                        }
                    }
                    delegate: ItemDelegate {
                        id: soundDel
                        required property var modelData
                        width: soundCombo.width - Theme.dp(8)
                        height: Theme.dp(32)
                        contentItem: Text {
                            text: soundDel.modelData.label
                            color: ThemeManager.textColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: Theme.dp(4)
                            color: soundDel.highlighted ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        }
                    }
                }

                Button {
                    id: previewBtn
                    height: Theme.dp(34)
                    width: Theme.dp(90)
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: soundPicker.previewing ? Theme.badgeRed
                               : previewBtn.pressed ? Theme.zaloBlueHover
                               : previewBtn.hovered ? Theme.zaloBlueHover : Theme.zaloBlue
                        Behavior on color { ColorAnimation { duration: 120 } }
                    }
                    contentItem: Text {
                        text: soundPicker.previewing ? I18n.t("Dừng", "Stop") : I18n.t("Nghe thử", "Preview")
                        color: "#FFFFFF"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: {
                        if (ZaloClient.isPreviewPlaying)
                            ZaloClient.stopSoundPreview();
                        else
                            ZaloClient.playSoundPreview(soundPicker.soundType, soundPicker.selectedKey);
                    }
                }
            }
        }
    }

    ZModalScrim {
        shown: root.visible
        shade: 0.55
        fadeDuration: 160
        onDismissed: ZaloClient.closeSettings()
    }

    Rectangle {
        id: dialogCard
        anchors.centerIn: parent
        readonly property bool fullWindow: root.compactWindow || root.shortWindow
        width: fullWindow ? parent.width : Math.max(0, Math.min(parent.width - Theme.dp(32), Theme.dp(820)))
        height: fullWindow ? parent.height : Math.max(0, Math.min(parent.height - Theme.dp(32),
                                     Math.max(Theme.dp(520), Theme.dp(53) + contentContainer.implicitHeight + Theme.dp(8))))
        Behavior on height { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        scale: root.visible ? 1.0 : 0.94
        opacity: root.visible ? 1.0 : 0.0
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
        Behavior on opacity { NumberAnimation { duration: 150 } }
        radius: fullWindow ? 0 : Theme.radiusLarge
        color: ThemeManager.surfaceColor
        border.width: 0
        clip: true

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: (wheel) => wheel.accepted = true
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: dialogCard.fullWindow ? 0 : 1
            spacing: 0

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(52)

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.dp(20)
                    anchors.right: closeButton.left
                    anchors.rightMargin: Theme.dp(12)
                    anchors.verticalCenter: parent.verticalCenter
                    text: I18n.t("Cài đặt", "Settings")
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontTitle
                    color: ThemeManager.textColor
                    elide: Text.ElideRight
                }

                Rectangle {
                    id: closeButton
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.dp(12)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: closeMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor

                    ZIcon {
                        anchors.centerIn: parent
                        name: "close"
                        size: 14
                        color: ThemeManager.secondaryTextColor
                    }

                    MouseArea {
                        id: closeMouse
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onClicked: ZaloClient.closeSettings()
                    }

                    ToolTip.visible: closeMouse.containsMouse
                    ToolTip.delay: 600
                    ToolTip.text: I18n.t("Đóng", "Close")
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: ThemeManager.borderColor
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                Rectangle {
                    id: navRail
                    objectName: "settingsNavRail"
                    readonly property int naturalWidth: Math.max(
                        Theme.dp(196),
                        Math.ceil(tabColumn.implicitWidth) + Theme.dp(17) + (tabFlick.contentHeight > tabFlick.height ? Theme.dp(8) : 0)
                    )
                    Layout.fillHeight: true
                    Layout.preferredWidth: root.compact ? Theme.dp(56) : navRail.naturalWidth
                    Layout.minimumWidth: root.compact ? Theme.dp(56) : navRail.naturalWidth
                    color: "transparent"

                    Rectangle {
                        anchors.fill: parent
                        radius: dialogCard.fullWindow ? 0 : Math.max(0, dialogCard.radius - 1)
                        color: ThemeManager.cardBackgroundColor
                        z: -2
                    }

                    Rectangle {
                        visible: !dialogCard.fullWindow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        height: Math.max(0, dialogCard.radius - 1)
                        color: ThemeManager.cardBackgroundColor
                        z: -1
                    }

                    Rectangle {
                        visible: !dialogCard.fullWindow
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: Math.max(0, dialogCard.radius - 1)
                        color: ThemeManager.cardBackgroundColor
                        z: -1
                    }

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 1
                        color: ThemeManager.borderColor
                    }

                    Flickable {
                        id: tabFlick
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                        anchors.fill: parent
                        anchors.topMargin: Theme.dp(12)
                        anchors.bottomMargin: Theme.dp(12)
                        anchors.leftMargin: Theme.dp(8)
                        anchors.rightMargin: Theme.dp(9)
                        contentHeight: tabColumn.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true

                        ColumnLayout {
                            id: tabColumn
                            width: parent.width
                            spacing: Theme.dp(2)

                            Repeater {
                                model: [
                                    { key: "general", label: I18n.t("Cài đặt chung", "General"), icon: "settings" },
                                    { key: "language", label: I18n.t("Ngôn ngữ", "Language"), icon: "globe" },
                                    { key: "appearance", label: I18n.t("Giao diện", "Appearance"), icon: "palette" },
                                    { key: "chat", label: I18n.t("Trò chuyện", "Chat Settings"), icon: "chat" },
                                    { key: "notifications", label: I18n.t("Thông báo", "Notifications"), icon: "bell" },
                                    { key: "privacy", label: I18n.t("Quyền riêng tư", "Privacy"), icon: "lock" },
                                    { key: "security", label: I18n.t("Bảo mật", "Security"), icon: "shield" },
                                    { key: "storage", label: I18n.t("Dữ liệu & bộ nhớ", "Data & storage"), icon: "download" },
                                    { key: "sync", label: I18n.t("Đồng bộ & sao lưu", "Sync & backup"), icon: "refresh" },
                                    { key: "about", label: I18n.t("Về ứng dụng", "About"), icon: "info" }
                                ]

                                Rectangle {
                                    id: tabItem
                                    objectName: "settingsNavTab"
                                    required property var modelData
                                    readonly property string tabKey: tabItem.modelData.key || ""
                                    readonly property string tabIconName: tabItem.modelData.icon || ""
                                    readonly property string tabLabel: tabItem.modelData.label || ""
                                    readonly property bool active: root.currentTab === tabItem.tabKey

                                    TextMetrics {
                                        id: tabMetrics
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        font.weight: Font.DemiBold
                                        text: tabItem.tabLabel
                                    }

                                    Layout.fillWidth: true
                                    implicitWidth: Theme.dp(12) + tabIcon.scaledSize + Theme.dp(10)
                                                   + Math.max(Math.ceil(tabMetrics.advanceWidth), Math.ceil(tabMetrics.boundingRect.width))
                                                   + Theme.dp(14)
                                    Layout.preferredHeight: Theme.dp(40)
                                    radius: Theme.dp(8)
                                    color: active ? (ThemeManager.selectedColor)
                                                  : (tabMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor)

                                    ZIcon {
                                        id: tabIcon
                                        objectName: "settingsNavIcon"
                                        x: root.compact ? Math.round((parent.width - width) / 2) : Theme.dp(12)
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: tabItem.tabIconName
                                        size: 18
                                        color: tabItem.active ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                    }

                                    Text {
                                        objectName: "settingsNavLabel"
                                        visible: !root.compact
                                        anchors.left: tabIcon.right
                                        anchors.leftMargin: Theme.dp(10)
                                        anchors.right: parent.right
                                        anchors.rightMargin: Theme.dp(10)
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: tabItem.tabLabel
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        font.weight: tabItem.active ? Font.DemiBold : Font.Normal
                                        color: tabItem.active ? Theme.zaloBlue : ThemeManager.textColor
                                        elide: Text.ElideRight
                                    }

                                    MouseArea {
                                        id: tabMouse
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        hoverEnabled: true
                                        onClicked: root.currentTab = tabItem.modelData.key
                                    }

                                    ToolTip.visible: root.compact && tabMouse.containsMouse
                                    ToolTip.delay: 400
                                    ToolTip.text: tabItem.modelData.label
                                }
                            }
                        }
                    }
                }

                ScrollView {
                    id: settingsScroll
                    objectName: "settingsScroll"
                    ScrollBar.vertical.objectName: "settingsScrollBar"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

                    Item {
                        id: contentContainer
                        width: settingsScroll.availableWidth
                        implicitHeight: activeTabHeight() + 2 * contentPadding

                        readonly property int contentPadding: root.compact ? Theme.dp(14) : Theme.dp(20)

                        function activeTabHeight(): real {
                            switch (root.currentTab) {
                            case "language": return languageTabLoader.implicitHeight;
                            case "appearance": return appearanceTabLoader.implicitHeight;
                            case "chat": return chatTabLoader.implicitHeight;
                            case "notifications": return notificationsTabLoader.implicitHeight;
                            case "privacy": return privacyTabLoader.implicitHeight;
                            case "security": return securityTabLoader.implicitHeight;
                            case "storage": return storageTabLoader.implicitHeight;
                            case "sync": return syncTabLoader.implicitHeight;
                            case "about": return aboutTabLoader.implicitHeight;
                            default: return generalTabLoader.implicitHeight;
                            }
                        }

                        ZBoundLoader {
                            id: generalTabLoader
                            active: root.currentTab === "general"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: generalTab
                                width: parent.width
                                spacing: 14

                                SectionTitle { text: I18n.t("Cài đặt chung", "General settings") }

                                ToggleRow {
                                    title: I18n.t("Khởi động cùng hệ thống", "Start with the system")
                                    subtitle: I18n.t("Tự mở Zalos khi bạn đăng nhập vào máy tính",
                                                     "Open Zalos automatically when you sign in to the computer")
                                    checked: ZaloClient.startWithSystem
                                    onToggled: (value) => ZaloClient.startWithSystem = value
                                }

                                ToggleRow {
                                    visible: ZaloClient.trayAvailable
                                    title: I18n.t("Khởi động thu nhỏ vào khay hệ thống", "Start minimized to the system tray")
                                    subtitle: I18n.t("Khi khởi động cùng hệ thống, Zalos chạy nền ở khay hệ thống, không hiện cửa sổ",
                                                     "When started with the system, Zalos runs in the tray without showing its window")
                                    checked: ZaloClient.startHiddenInTray
                                    onToggled: (value) => ZaloClient.startHiddenInTray = value
                                }

                                ToggleRow {
                                    visible: ZaloClient.trayAvailable
                                    title: I18n.t("Đóng cửa sổ thì thu nhỏ vào khay", "Closing the window keeps it in the tray")
                                    subtitle: I18n.t("Nút đóng chỉ ẩn cửa sổ, Zalos vẫn nhận tin nhắn; thoát hẳn bằng Ctrl+Q hoặc menu khay hệ thống",
                                                     "The close button only hides the window and Zalos keeps receiving messages; quit with Ctrl+Q or the tray menu")
                                    checked: ZaloClient.closeToTray
                                    onToggled: (value) => ZaloClient.closeToTray = value
                                }

                                SettingRow {
                                    objectName: "downloadFolderRow"
                                    title: I18n.t("Thư mục lưu tệp tải về", "Folder for downloaded files")
                                    subtitle: ZaloClient.downloadDirectory
                                    ZButton {
                                        variant: "secondary"
                                        text: I18n.t("Đổi…", "Change…")
                                        onClicked: downloadFolderPicker.open()
                                    }
                                    ZFilePicker {
                                        id: downloadFolderPicker
                                        title: I18n.t("Chọn thư mục lưu tệp", "Choose a folder for downloads")
                                        fileMode: ZFilePicker.SelectFolder
                                        currentFile: "file://" + ZaloClient.downloadDirectory
                                        onAccepted: ZaloClient.setDownloadDirectory(selectedFile.toString())
                                    }
                                }

                                ToggleRow {
                                    title: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
                                    subtitle: I18n.t("Mặc định tắt để chạy ổn định trên mọi máy. Nếu bật mà card đồ họa gặp lỗi, Zalos sẽ tự chuyển về chế độ thường (cần khởi động lại Zalos)",
                                                     "Off by default so Zalos runs reliably on every machine. If the graphics card fails after you turn it on, Zalos switches back automatically (requires restarting Zalos)")
                                    checked: ZaloClient.hardwareAcceleration
                                    onToggled: (value) => ZaloClient.hardwareAcceleration = value
                                }

                                SettingRow {
                                    objectName: "renderBackendRow"
                                    readonly property bool wantProbe: ZaloClient.hardwareAcceleration
                                    onWantProbeChanged: if (wantProbe) ZaloClient.probeVulkanSupport()
                                    Component.onCompleted: if (wantProbe) ZaloClient.probeVulkanSupport()
                                    visible: ZaloClient.hardwareAcceleration && ZaloClient.vulkanSupport === 1
                                    title: I18n.t("Cách vẽ giao diện", "Rendering method")
                                    subtitle: I18n.t("Tự động là lựa chọn ổn định nhất. Vulkan có thể mượt hơn trên một số card đồ họa; nếu Zalos gặp sự cố khi vẽ bằng Vulkan, lần mở sau sẽ tự quay về OpenGL (cần khởi động lại Zalos)",
                                                     "Automatic is the most stable choice. Vulkan can be smoother on some graphics cards; if Zalos runs into a problem drawing with Vulkan, it switches back to OpenGL next time (requires restarting Zalos)")
                                    ZComboBox {
                                        id: renderBackendBox
                                        objectName: "renderBackendBox"
                                        readonly property list<string> keys: ["auto", "opengl", "vulkan"]
                                        model: [I18n.t("Tự động", "Automatic"), "OpenGL", "Vulkan"]
                                        currentIndex: Math.max(0, keys.indexOf(ZaloClient.renderBackendChoice))
                                        onActivated: (index) => ZaloClient.renderBackendChoice = renderBackendBox.keys[index]
                                    }
                                }

                                Rectangle {
                                    visible: ZaloClient.hardwareAccelerationFailed
                                    Layout.fillWidth: true
                                    implicitHeight: gpuFailedText.implicitHeight + 16
                                    radius: Theme.radiusMedium
                                    color: ThemeManager.cardBackgroundColor
                                    border.color: ThemeManager.borderColor
                                    border.width: 1

                                    Text {
                                        id: gpuFailedText
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.margins: 12
                                        wrapMode: Text.WordWrap
                                        text: I18n.t("Tăng tốc phần cứng không chạy được trên máy này ở lần mở trước nên Zalos đã tự tắt và chuyển về chế độ thường. Bạn có thể bật lại để thử.",
                                                     "Hardware acceleration did not work on this machine last time, so Zalos turned it off and switched back to normal mode. You can turn it on again to retry.")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.textColor
                                    }
                                }

                                Rectangle {
                                    visible: ZaloClient.hardwareAccelerationRestartRequired
                                    Layout.fillWidth: true
                                    implicitHeight: gpuRestartRow.implicitHeight + 16
                                    radius: Theme.radiusMedium
                                    color: Theme.zaloBlueLight
                                    border.color: Theme.zaloBlue
                                    border.width: 1

                                    RowLayout {
                                        id: gpuRestartRow
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.margins: 12
                                        spacing: 10

                                        Text {
                                            Layout.fillWidth: true
                                            wrapMode: Text.WordWrap
                                            text: I18n.t("Cần khởi động lại Zalos để áp dụng thay đổi về đồ họa.",
                                                         "Restart Zalos to apply the graphics change.")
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

                                Text {
                                    visible: !ZaloClient.trayAvailable
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: I18n.t("Môi trường desktop này không có khay hệ thống nên không thể thu nhỏ Zalos vào khay.",
                                                 "This desktop has no system tray, so Zalos can't be minimized to it.")
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                            }
                        }

                        ZBoundLoader {
                            id: languageTabLoader
                            active: root.currentTab === "language"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: languageTab
                                width: parent.width
                                spacing: 14

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    SectionTitle { text: I18n.t("Ngôn ngữ", "Language") }
                                    SectionHint {
                                        text: I18n.t("Chọn ngôn ngữ hiển thị cho ứng dụng",
                                                     "Choose the display language for the app")
                                    }
                                }

                                LanguageOption { code: "vi"; label: "Tiếng Việt" }
                                LanguageOption { code: "en"; label: "English" }
                            }
                        }

                        ZBoundLoader {
                            id: appearanceTabLoader
                            active: root.currentTab === "appearance"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: appearanceTab
                                width: parent.width
                                spacing: 18

                                SectionTitle { text: I18n.t("Giao diện", "Appearance") }

                                ColumnLayout {
                                    id: themeCol
                                    objectName: "themeSection"
                                    Layout.fillWidth: true
                                    spacing: 12

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 12

                                        PreviewOption {
                                            label: I18n.t("Zalo Sáng", "Zalo Light")
                                            selected: ThemeManager.themeMode === 0
                                            previewColor: "#FFFFFF"
                                            onChosen: ThemeManager.setThemeMode(0)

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
                                                width: parent.width - 34
                                                height: parent.height - 8
                                                radius: 4
                                                color: "#EBECF0"

                                                Rectangle {
                                                    width: Math.min(44, parent.width - 16); height: 18; radius: 4
                                                    color: "#E5F1FF"
                                                    anchors.bottom: parent.bottom
                                                    anchors.bottomMargin: 8
                                                    anchors.right: parent.right
                                                    anchors.rightMargin: 8
                                                }
                                            }
                                        }

                                        PreviewOption {
                                            label: I18n.t("Zalo Tối", "Zalo Dark")
                                            selected: ThemeManager.themeMode === 1
                                            previewColor: "#22262B"
                                            onChosen: ThemeManager.setThemeMode(1)

                                            Rectangle {
                                                x: 4; y: 4
                                                width: 22
                                                height: parent.height - 8
                                                radius: 4
                                                color: "#121416"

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
                                                color: "#16191D"

                                                Rectangle {
                                                    width: Math.min(44, parent.width - 16); height: 18; radius: 4
                                                    color: "#1F344D"
                                                    anchors.bottom: parent.bottom
                                                    anchors.bottomMargin: 8
                                                    anchors.right: parent.right
                                                    anchors.rightMargin: 8
                                                }
                                            }
                                        }

                                        PreviewOption {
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
                                        Layout.fillWidth: true
                                        text: ThemeManager.themeMode === 2
                                            ? I18n.t("Đang áp dụng giao diện hệ thống (kế thừa màu sắc cửa sổ, accent color và chế độ sáng/tối từ Linux Desktop).",
                                                     "Applying system theme (inheriting window colors, accent color, and dark/light preference from Linux Desktop).")
                                            : (ThemeManager.themeMode === 1
                                               ? I18n.t("Đang áp dụng giao diện Zalo Tối chuẩn mực (độc lập với theme hệ thống).",
                                                        "Applying standard Zalo Dark theme (independent of system theme).")
                                               : I18n.t("Đang áp dụng giao diện Zalo Sáng chuẩn mực (độc lập với theme hệ thống).",
                                                        "Applying standard Zalo Light theme (independent of system theme)."))
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                ColumnLayout {
                                    objectName: "windowFrameSection"
                                    Layout.fillWidth: true
                                    spacing: 10

                                    ToggleRow {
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
                                    columns: root.compact ? 3 : 6
                                    columnSpacing: Theme.dp(6)
                                    rowSpacing: Theme.dp(6)

                                    SegmentedOption {
                                        label: "80%"
                                        selected: ZaloClient.interfaceScale === 80
                                        onChosen: ZaloClient.interfaceScale = 80
                                    }

                                    SegmentedOption {
                                        label: "90%"
                                        selected: ZaloClient.interfaceScale === 90
                                        onChosen: ZaloClient.interfaceScale = 90
                                    }

                                    SegmentedOption {
                                        label: "100%"
                                        selected: ZaloClient.interfaceScale === 100
                                        onChosen: ZaloClient.interfaceScale = 100
                                    }

                                    SegmentedOption {
                                        label: "110%"
                                        selected: ZaloClient.interfaceScale === 110
                                        onChosen: ZaloClient.interfaceScale = 110
                                    }

                                    SegmentedOption {
                                        label: "125%"
                                        selected: ZaloClient.interfaceScale === 125
                                        onChosen: ZaloClient.interfaceScale = 125
                                    }

                                    SegmentedOption {
                                        label: "150%"
                                        selected: ZaloClient.interfaceScale === 150
                                        onChosen: ZaloClient.interfaceScale = 150
                                    }
                                }

                                SectionHint {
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
                                    text: I18n.t("Thanh điều hướng", "Navigation bar")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontBodyLarge
                                    color: ThemeManager.textColor
                                }

                                ToggleRow {
                                    title: I18n.t("Hiển thị phân loại như thư mục", "Show labels as folders")
                                    checked: ZaloClient.showLabelFolders
                                    onToggled: (value) => ZaloClient.showLabelFolders = value
                                }

                                ToggleRow {
                                    title: I18n.t("Hiển thị công cụ zBusiness", "Show zBusiness tools")
                                    checked: ZaloClient.showBusinessButton
                                    onToggled: (value) => ZaloClient.showBusinessButton = value
                                }

                                ToggleRow {
                                    title: I18n.t("Hiển thị trợ lý Kiki", "Show Kiki assistant")
                                    checked: ZaloClient.showKikiButton
                                    onToggled: (value) => ZaloClient.showKikiButton = value
                                }
                            }
                        }

                        ZBoundLoader {
                            id: chatTabLoader
                            active: root.currentTab === "chat"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                width: parent.width
                                spacing: 14

                                Text {
                                    Layout.fillWidth: true
                                    text: I18n.t("Hình nền trò chuyện", "Chat background")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontBodyLarge
                                    color: ThemeManager.textColor
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    SegmentedOption {
                                        label: I18n.t("Không", "None")
                                        selected: ZaloClient.chatBackgroundMode === "none"
                                        onChosen: ZaloClient.chatBackgroundMode = "none"
                                    }

                                    SegmentedOption {
                                        label: I18n.t("Ảnh đại diện", "Avatar")
                                        selected: ZaloClient.chatBackgroundMode === "avatar"
                                        onChosen: ZaloClient.chatBackgroundMode = "avatar"
                                    }

                                    SegmentedOption {
                                        label: I18n.t("Ảnh tùy chọn", "Custom image")
                                        selected: ZaloClient.chatBackgroundMode === "custom"
                                        onChosen: ZaloClient.chatBackgroundMode = "custom"
                                    }
                                }

                                SectionHint {
                                    text: ZaloClient.chatBackgroundMode === "custom"
                                        ? I18n.t("Ảnh bạn chọn được làm mờ phía sau tin nhắn ở mọi cuộc trò chuyện.",
                                                 "Your chosen image is dimmed behind the messages in every conversation.")
                                        : (ZaloClient.chatBackgroundMode === "avatar"
                                           ? I18n.t("Ảnh đại diện được làm mờ phía sau tin nhắn.",
                                                    "The avatar is dimmed behind the messages.")
                                           : I18n.t("Khung chat dùng màu nền mặc định của giao diện.",
                                                    "The chat area uses the theme's default colour."))
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    visible: ZaloClient.chatBackgroundMode !== "none"

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text {
                                            text: I18n.t("Độ mờ đục hình nền", "Background opacity")
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontBody
                                            color: ThemeManager.textColor
                                        }
                                        Item { Layout.fillWidth: true }
                                        Text {
                                            text: Math.round(ZaloClient.chatBackgroundOpacity * 100) + "%"
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontBody
                                            color: ThemeManager.secondaryTextColor
                                        }
                                    }

                                    Slider {
                                        id: opacitySlider
                                        Layout.fillWidth: true
                                        from: 0.05
                                        to: 0.80
                                        stepSize: 0.05
                                        value: ZaloClient.chatBackgroundOpacity
                                        onMoved: ZaloClient.chatBackgroundOpacity = value
                                        background: Rectangle {
                                            x: opacitySlider.leftPadding
                                            y: opacitySlider.topPadding + opacitySlider.availableHeight / 2 - height / 2
                                            implicitWidth: 200
                                            implicitHeight: 4
                                            width: opacitySlider.availableWidth
                                            height: implicitHeight
                                            radius: 2
                                            color: ThemeManager.borderColor
                                            Rectangle {
                                                width: opacitySlider.visualPosition * parent.width
                                                height: parent.height
                                                color: Theme.zaloBlue
                                                radius: 2
                                            }
                                        }
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    visible: ZaloClient.chatBackgroundMode === "custom"

                                    Rectangle {
                                        Layout.preferredWidth: 60
                                        Layout.preferredHeight: 60
                                        Layout.alignment: Qt.AlignVCenter
                                        visible: ZaloClient.chatBackgroundImage.length > 0
                                        radius: Theme.radiusSmall
                                        color: ThemeManager.hoverColor
                                        clip: true
                                        Image {
                                            anchors.fill: parent
                                            anchors.margins: 2
                                            source: ZaloClient.currentConversationBackground.length > 0
                                                    ? "image://cover/" + encodeURIComponent(ZaloClient.currentConversationBackground) : ""
                                            sourceSize.width: 160
                                            fillMode: Image.PreserveAspectCrop
                                            smooth: true
                                            mipmap: true
                                            asynchronous: true
                                        }
                                        MouseArea {
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: ZaloClient.currentConversationBackground.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor
                                            onClicked: {
                                                if (ZaloClient.currentConversationBackground.length > 0) {
                                                    ImageViewerState.show([{
                                                        url: ZaloClient.currentConversationBackground,
                                                        thumb: ZaloClient.currentConversationBackground,
                                                        senderName: I18n.t("Hình nền trò chuyện", "Chat background"),
                                                        isVideo: false
                                                    }], 0);
                                                }
                                            }
                                            ToolTip.visible: containsMouse && ZaloClient.currentConversationBackground.length > 0
                                            ToolTip.delay: 600
                                            ToolTip.text: I18n.t("Xem hình nền", "View background")
                                        }
                                    }

                                    ZButton {
                                        text: ZaloClient.chatBackgroundImage.length > 0
                                              ? I18n.t("Đổi ảnh…", "Change image…")
                                              : I18n.t("Chọn ảnh…", "Choose image…")
                                        onClicked: chatBackgroundDialog.open()
                                    }

                                    ZButton {
                                        visible: ZaloClient.chatBackgroundImage.length > 0
                                        variant: "danger"
                                        text: I18n.t("Bỏ ảnh", "Remove image")
                                        onClicked: ZaloClient.clearChatBackgroundImage()
                                    }

                                    Item { Layout.fillWidth: true }

                                    ZFilePicker {
                                        id: chatBackgroundDialog
                                        title: I18n.t("Chọn ảnh nền trò chuyện", "Choose chat background image")
                                        nameFilters: [I18n.t("Hình ảnh (*.jpg *.jpeg *.png *.webp)", "Images (*.jpg *.jpeg *.png *.webp)")]
                                        onAccepted: ZaloClient.setChatBackgroundImage(selectedFile.toString())
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 1
                                    color: ThemeManager.borderColor
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: I18n.t("Biểu tượng cảm xúc mặc định", "Default quick emoji")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontBodyLarge
                                    color: ThemeManager.textColor
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: I18n.t("Dùng cho nút gửi nhanh cạnh ô nhập và nút thả nhanh trên mỗi tin nhắn",
                                                 "Used for the composer quick-send button and quick-react button on each message")
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                    wrapMode: Text.WordWrap
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Repeater {
                                        model: ZaloClient.defaultReactionOptions()
                                        delegate: Rectangle {
                                            id: reactionOption
                                            required property var modelData
                                            readonly property string reactionKey: String(reactionOption.modelData.key || "")
                                            readonly property string reactionEmoji: String(reactionOption.modelData.emoji || "")
                                            readonly property bool selected: ZaloClient.defaultReaction === reactionKey
                                            width: Theme.dp(36)
                                            height: Theme.dp(36)
                                            radius: width / 2
                                            color: selected ? Theme.zaloBlueLight
                                                            : (reactionOptMouse.containsMouse ? ThemeManager.inputFillHoverColor
                                                                                              : ThemeManager.cardBackgroundColor)
                                            border.width: selected ? 2 : 1
                                            border.color: selected ? Theme.zaloBlue : ThemeManager.borderColor

                                            Text {
                                                objectName: "defaultReactionEmojiText"
                                                anchors.centerIn: parent
                                                anchors.verticalCenterOffset: -Math.max(1, Math.round(Theme.fontTitleLarge * 0.1))
                                                text: reactionOption.reactionEmoji
                                                textFormat: Text.PlainText
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontTitleLarge
                                                renderType: Text.NativeRendering
                                            }

                                            MouseArea {
                                                id: reactionOptMouse
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: ZaloClient.defaultReaction = reactionOption.reactionKey
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        ZBoundLoader {
                            id: notificationsTabLoader
                            active: root.currentTab === "notifications"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: notificationsTab
                                width: parent.width
                                spacing: 18

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    SectionTitle { text: I18n.t("Thông báo", "Notifications") }
                                    SectionHint {
                                        text: I18n.t("Nhận thông báo mỗi khi có tin nhắn mới",
                                                     "Get notified whenever a new message arrives")
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12

                                    PreviewOption {
                                        label: I18n.t("Bật", "On")
                                        selected: ZaloClient.notifyNewMessage
                                        previewColor: ThemeManager.cardBackgroundColor
                                        onChosen: ZaloClient.notifyNewMessage = true

                                        Item {
                                            anchors.centerIn: parent
                                            width: Math.min(96, parent.width - 8)
                                            height: 60

                                            Rectangle {
                                                anchors.top: parent.top
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                width: parent.width * 0.84
                                                height: 50
                                                radius: 4
                                                color: (ThemeManager.cardBackgroundColor)
                                                border.color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                                                border.width: 1.5

                                                Rectangle {
                                                    anchors.top: parent.top
                                                    anchors.topMargin: 4
                                                    anchors.right: parent.right
                                                    anchors.rightMargin: 4
                                                    width: Math.min(38, parent.width - 8)
                                                    height: 16
                                                    radius: 3
                                                    color: "#FFFFFF"
                                                    border.color: Theme.zaloBlue
                                                    border.width: 1

                                                    RowLayout {
                                                        anchors.fill: parent
                                                        anchors.margins: 2
                                                        spacing: 2
                                                        Rectangle { Layout.preferredWidth: 4; Layout.preferredHeight: 4; radius: 2; color: Theme.zaloBlue }
                                                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 2; color: "#94A3B8" }
                                                    }
                                                }
                                            }

                                            Rectangle {
                                                anchors.bottom: parent.bottom
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                width: parent.width
                                                height: 6
                                                radius: 3
                                                color: ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                                            }
                                        }
                                    }

                                    PreviewOption {
                                        label: I18n.t("Tắt", "Off")
                                        selected: !ZaloClient.notifyNewMessage
                                        previewColor: ThemeManager.cardBackgroundColor
                                        onChosen: ZaloClient.notifyNewMessage = false

                                        Item {
                                            anchors.centerIn: parent
                                            width: Math.min(96, parent.width - 8)
                                            height: 60

                                            Rectangle {
                                                anchors.top: parent.top
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                width: parent.width * 0.84
                                                height: 50
                                                radius: 4
                                                color: (ThemeManager.cardBackgroundColor)
                                                border.color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                                                border.width: 1.5
                                            }

                                            Rectangle {
                                                anchors.bottom: parent.bottom
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                width: parent.width
                                                height: 6
                                                radius: 3
                                                color: !ZaloClient.notifyNewMessage ? Theme.zaloBlue : (ThemeManager.dividerColor)
                                            }
                                        }
                                    }

                                    Item { Layout.fillWidth: true }
                                }

                                ToggleRow {
                                    title: I18n.t("Thông báo khi có người bày tỏ cảm xúc với tin nhắn của bạn",
                                                  "Notify me when someone reacts to my messages")
                                    checked: ZaloClient.notifyReactions
                                    onToggled: function(value) { ZaloClient.setNotifyReactions(value); }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 1
                                    color: ThemeManager.borderColor
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: I18n.t("Âm thanh", "Sounds")
                                    font.family: Theme.fontFamily
                                    font.weight: Font.DemiBold
                                    font.pixelSize: Theme.fontBodyLarge
                                    color: ThemeManager.textColor
                                }

                                ToggleRow {
                                    title: I18n.t("Phát âm thanh khi có tin nhắn và thông báo mới",
                                                  "Play a sound for new messages and notifications")
                                    checked: ZaloClient.notifySound
                                    onToggled: (value) => ZaloClient.notifySound = value
                                }

                                SoundPicker {
                                    title: I18n.t("Âm báo tin nhắn", "Message sound")
                                    subtitle: I18n.t("Âm thanh phát khi có tin nhắn mới",
                                                     "Sound played when a new message arrives")
                                    soundType: "noti"
                                    selectedKey: ZaloClient.selectedNotiSound
                                    onPicked: (key) => ZaloClient.selectedNotiSound = key
                                    options: [
                                        { key: "pop", label: I18n.t("Bong bóng pop", "Pop") },
                                        { key: "bubble", label: I18n.t("Bọt nước", "Bubble") },
                                        { key: "chime", label: I18n.t("Chuông thanh", "Chime") },
                                        { key: "bell", label: I18n.t("Chuông ngân", "Bell") },
                                        { key: "digital", label: I18n.t("Kỹ thuật số", "Digital") },
                                        { key: "positive", label: I18n.t("Tích cực", "Positive") },
                                        { key: "confirm", label: I18n.t("Xác nhận", "Confirm") },
                                        { key: "magic", label: I18n.t("Phép thuật", "Magic") }
                                    ].concat(root.systemSounds)
                                }

                                SoundPicker {
                                    title: I18n.t("Nhạc chuông cuộc gọi đến", "Incoming call ringtone")
                                    subtitle: I18n.t("Giai điệu phát khi có người gọi tới",
                                                     "Tune played when someone calls you")
                                    soundType: "ringtone"
                                    selectedKey: ZaloClient.selectedRingtone
                                    onPicked: (key) => ZaloClient.selectedRingtone = key
                                    options: [
                                        { key: "classic", label: I18n.t("Điện thoại văn phòng (mặc định)", "Classic (default)") },
                                        { key: "marimba", label: I18n.t("Marimba du dương", "Marimba") },
                                        { key: "digital_ring", label: I18n.t("Chuông kỹ thuật số", "Digital Ring") },
                                        { key: "soft", label: I18n.t("Giai điệu nhẹ nhàng", "Soft") }
                                    ].concat(root.systemSounds)
                                }
                            }
                        }

                        ZBoundLoader {
                            id: privacyTabLoader
                            active: root.currentTab === "privacy"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: privacyTab
                                width: parent.width
                                spacing: 12

                                SectionTitle { text: I18n.t("Quyền riêng tư", "Privacy") }

                                ToggleRow {
                                    title: I18n.t("Ẩn trạng thái đang soạn tin", "Hide typing status")
                                    subtitle: I18n.t("Người khác sẽ không thấy “Đang soạn tin...” khi bạn gõ phím",
                                                     "Others won't see “typing...” while you type")
                                    checked: ZaloClient.blockTyping
                                    onToggled: (value) => ZaloClient.blockTyping = value
                                }

                                ToggleRow {
                                    title: I18n.t("Ẩn trạng thái đã nhận", "Hide delivered status")
                                    subtitle: I18n.t("Người gửi sẽ không biết tin nhắn đã đến máy bạn",
                                                     "Senders won't know their message reached you")
                                    checked: ZaloClient.blockDelivered
                                    onToggled: (value) => ZaloClient.blockDelivered = value
                                }

                                ToggleRow {
                                    title: I18n.t("Ẩn trạng thái đã xem", "Hide seen status")
                                    subtitle: I18n.t("Đọc tin nhắn mà không hiện “Đã xem” cho người gửi",
                                                     "Read messages without showing “Seen” to the sender")
                                    checked: ZaloClient.blockSeen
                                    onToggled: (value) => ZaloClient.blockSeen = value
                                }

                                ToggleRow {
                                    title: I18n.t("Chống nhìn lén", "Anti-peeking")
                                    readonly property string hideShortcut: ZaloClient.shortcuts.primaryText("privacy.antiPeeking") || "Ctrl+Shift+H"
                                    subtitle: I18n.t("Làm mờ tin nhắn cho tới khi rê chuột vào, ẩn nội dung trong thông báo. Bật/tắt nhanh: %1 hoặc menu biểu tượng ở khay hệ thống",
                                                     "Dims messages until hovered and hides notification content. Quick switch: %1 or the tray icon menu").arg(hideShortcut)
                                    checked: ZaloClient.antiPeeking
                                    onToggled: (value) => ZaloClient.setAntiPeeking(value)
                                }

                                SectionTitle { text: I18n.t("Quyền riêng tư (đồng bộ máy chủ)", "Privacy (synced with server)") }
                                SectionHint {
                                    text: I18n.t("Các thiết lập này được lưu trên máy chủ Zalo và áp dụng cho mọi thiết bị của bạn.",
                                                 "These are stored on Zalo's servers and apply across all your devices.")
                                }

                                ToggleRow {
                                    title: I18n.t("Hiển thị trạng thái hoạt động", "Show active status")
                                    subtitle: I18n.t("Cho bạn bè thấy khi bạn đang hoạt động", "Let friends see when you're active")
                                    checked: ZaloClient.showOnlineStatus
                                    onToggled: (value) => ZaloClient.setServerSetting("show_online_status", value ? 1 : 0)
                                }
                                ToggleRow {
                                    title: I18n.t("Hiển thị trạng thái đã xem", "Show seen status")
                                    subtitle: I18n.t("Người gửi thấy “Đã xem” khi bạn đọc tin nhắn", "Senders see “Seen” when you read their message")
                                    checked: ZaloClient.displaySeenStatus
                                    onToggled: (value) => ZaloClient.setServerSetting("display_seen_status", value ? 1 : 0)
                                }
                                ToggleRow {
                                    title: I18n.t("Nhận tin nhắn từ người lạ", "Receive messages from strangers")
                                    subtitle: I18n.t("Tắt để chỉ bạn bè mới nhắn được cho bạn", "Off: only friends can message you")
                                    checked: ZaloClient.receiveStrangerMessage
                                    onToggled: (value) => ZaloClient.setServerSetting("receive_message", value ? 1 : 2)
                                }
                                ToggleRow {
                                    title: I18n.t("Nhận cuộc gọi từ người lạ", "Accept calls from strangers")
                                    subtitle: I18n.t("Tắt để chỉ bạn bè mới gọi được cho bạn", "Off: only friends can call you")
                                    checked: ZaloClient.acceptStrangerCall
                                    onToggled: (value) => ZaloClient.setServerSetting("accept_stranger_call", value ? 3 : 2)
                                }
                                ToggleRow {
                                    title: I18n.t("Hiện tôi trong gợi ý kết bạn", "Show me in friend suggestions")
                                    checked: ZaloClient.displayOnRecommendFriend
                                    onToggled: (value) => ZaloClient.setServerSetting("display_on_recommend_friend", value ? 1 : 0)
                                }
                                ToggleRow {
                                    title: I18n.t("Cho phép kết bạn qua số điện thoại", "Allow friend requests via phone number")
                                    checked: ZaloClient.addFriendViaPhone
                                    onToggled: (value) => ZaloClient.setServerSetting("add_friend_via_phone", value ? 1 : 0)
                                }
                                ToggleRow {
                                    title: I18n.t("Cho phép kết bạn qua mã QR", "Allow friend requests via QR code")
                                    checked: ZaloClient.addFriendViaQr
                                    onToggled: (value) => ZaloClient.setServerSetting("add_friend_via_qr", value ? 1 : 0)
                                }
                                ToggleRow {
                                    title: I18n.t("Cho phép kết bạn qua nhóm chung", "Allow friend requests via common groups")
                                    checked: ZaloClient.addFriendViaGroup
                                    onToggled: (value) => ZaloClient.setServerSetting("add_friend_via_group", value ? 1 : 0)
                                }
                            }
                        }

                        ZBoundLoader {
                            id: securityTabLoader
                            active: root.currentTab === "security"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: securityTab
                                width: parent.width
                                spacing: 12

                                SectionTitle { text: I18n.t("Khóa ứng dụng bằng mã", "App passcode lock") }
                                SectionHint {
                                    readonly property string lockShortcut: ZaloClient.shortcuts.primaryText("app.lock") || "Ctrl+L"
                                    text: I18n.t("Khi đã đặt mã, Zalos tự khóa lúc mở, khi bạn nhấn %1 và sau thời gian không dùng; thông báo sẽ ẩn nội dung khi đang khóa. Mã chỉ khóa giao diện: tin nhắn lưu trên máy không được mã hóa thêm.",
                                                 "With a passcode, Zalos locks on start, on %1 and after a period of inactivity; notifications hide their content while locked. It only locks the window: messages stored on this computer are not additionally encrypted.").arg(lockShortcut)
                                }
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: lockCol.implicitHeight + 32
                                    radius: 10
                                    color: ThemeManager.cardBackgroundColor
                                    border.color: ThemeManager.borderColor
                                    border.width: 1
                                    property string feedback: ""
                                    property bool feedbackOk: false
                                    id: lockCard

                                    ColumnLayout {
                                        id: lockCol
                                        anchors.fill: parent
                                        anchors.margins: 16
                                        spacing: 10

                                        ZTextField {
                                            id: currentPasscode
                                            Layout.fillWidth: true
                                            visible: ZaloClient.appLock.hasPasscode
                                            echoMode: TextInput.Password
                                            placeholderText: I18n.t("Mã hiện tại", "Current passcode")
                                        }
                                        ZTextField {
                                            id: newPasscode
                                            Layout.fillWidth: true
                                            echoMode: TextInput.Password
                                            placeholderText: I18n.t("Mã mới", "New passcode")
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            textFormat: Text.PlainText
                                            wrapMode: Text.WordWrap
                                            text: I18n.t("Ít nhất 4 ký tự", "At least 4 characters")
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontCaption
                                            color: ThemeManager.secondaryTextColor
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            ZButton {
                                                text: ZaloClient.appLock.hasPasscode ? I18n.t("Đổi mã", "Change passcode") : I18n.t("Đặt mã", "Set passcode")
                                                enabled: newPasscode.text.length >= 4
                                                onClicked: {
                                                    const ok = ZaloClient.appLock.setPasscode(currentPasscode.text, newPasscode.text);
                                                    lockCard.feedbackOk = ok;
                                                    lockCard.feedback = ok ? I18n.t("Đã lưu mã khóa.", "Passcode saved.")
                                                                           : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                                                    currentPasscode.text = "";
                                                    newPasscode.text = "";
                                                }
                                            }
                                            ZButton {
                                                visible: ZaloClient.appLock.hasPasscode
                                                variant: "danger"
                                                text: I18n.t("Xóa mã", "Remove passcode")
                                                enabled: currentPasscode.text.length > 0
                                                onClicked: {
                                                    const ok = ZaloClient.appLock.removePasscode(currentPasscode.text);
                                                    lockCard.feedbackOk = ok;
                                                    lockCard.feedback = ok ? I18n.t("Đã xóa mã khóa.", "Passcode removed.")
                                                                           : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                                                    currentPasscode.text = "";
                                                }
                                            }
                                            Item { Layout.fillWidth: true }
                                        }
                                        Text {
                                            visible: lockCard.feedback.length > 0
                                            text: lockCard.feedback
                                            color: lockCard.feedbackOk ? Theme.onlineGreen : Theme.badgeRed
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSmall
                                        }
                                        RowLayout {
                                            Layout.fillWidth: true
                                            visible: ZaloClient.appLock.hasPasscode
                                            spacing: 8
                                            Text {
                                                Layout.fillWidth: true
                                                text: I18n.t("Tự khóa khi không dùng", "Auto-lock when idle")
                                                color: ThemeManager.textColor
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                            }
                                            ZComboBox {
                                                id: autoLockBox
                                                readonly property list<int> minutes: [0, 1, 5, 15, 60]
                                                model: [I18n.t("Tắt", "Off"), I18n.t("1 phút", "1 minute"), I18n.t("5 phút", "5 minutes"),
                                                        I18n.t("15 phút", "15 minutes"), I18n.t("1 giờ", "1 hour")]
                                                currentIndex: Math.max(0, minutes.indexOf(ZaloClient.appLock.autoLockMinutes))
                                                onActivated: (index) => ZaloClient.appLock.autoLockMinutes = autoLockBox.minutes[index]
                                            }
                                        }
                                    }
                                }

                                SectionTitle {
                                    Layout.topMargin: 12
                                    text: I18n.t("Thiết lập ẩn trò chuyện", "Hidden conversations")
                                }
                                SectionHint {
                                    text: ZaloClient.hasHiddenPin
                                          ? I18n.t("Mã PIN dùng để ẩn trò chuyện và mở lại chúng bằng cách nhập mã PIN hoặc tên trò chuyện tại khung tìm kiếm. Mã PIN được đồng bộ với Zalo trên điện thoại.",
                                                   "The PIN hides conversations; type it, or a hidden conversation's name, in the search box to open them again. It is shared with Zalo on your phone.")
                                          : I18n.t("Chưa có mã PIN. Đặt mã PIN để ẩn các trò chuyện khỏi danh sách tin nhắn.",
                                                   "No PIN yet. Set one to hide conversations from your message list.")
                                }
                                RowLayout {
                                    objectName: "hiddenPinSettings"
                                    spacing: 8
                                    ZButton {
                                        visible: !ZaloClient.hasHiddenPin
                                        text: I18n.t("Đặt mã PIN", "Set PIN")
                                        onClicked: ZaloClient.requestHiddenFlow("setPin", "", false)
                                    }
                                    ZButton {
                                        visible: ZaloClient.hasHiddenPin
                                        variant: "secondary"
                                        text: I18n.t("Đổi mã PIN", "Change PIN")
                                        onClicked: ZaloClient.requestHiddenFlow("changePin", "", false)
                                    }
                                    ZButton {
                                        visible: ZaloClient.hasHiddenPin
                                        variant: "danger"
                                        text: I18n.t("Xóa mã PIN", "Remove PIN")
                                        onClicked: ZaloClient.requestHiddenFlow("resetPin", "", false)
                                    }
                                }
                            }
                        }

                        Loader {
                            id: storageTabLoader
                            active: root.currentTab === "storage"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            source: active ? Qt.resolvedUrl("SettingsStorageTab.qml") : ""
                        }

                        Loader {
                            id: syncTabLoader
                            active: root.currentTab === "sync"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            source: active ? Qt.resolvedUrl("SettingsSyncTab.qml") : ""
                            onLoaded: root.scrollToPendingSection(0)
                        }

                        ZBoundLoader {
                            id: aboutTabLoader
                            active: root.currentTab === "about"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: ColumnLayout {
                                id: aboutTab
                                width: parent.width
                                spacing: 16

                                SectionTitle { text: I18n.t("Về ứng dụng", "About Zalos") }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: aboutHeaderRow.implicitHeight + 28
                                    radius: 12
                                    color: ThemeManager.cardBackgroundColor
                                    border.color: ThemeManager.borderColor
                                    border.width: 1

                                    RowLayout {
                                        id: aboutHeaderRow
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.margins: 14
                                        spacing: 14

                                        Image {
                                            Layout.preferredWidth: 48
                                            Layout.preferredHeight: 48
                                            source: "qrc:/Zalos/assets/icons/zalos.svg"
                                            sourceSize.width: Math.ceil(48 * Screen.devicePixelRatio)
                                            sourceSize.height: Math.ceil(48 * Screen.devicePixelRatio)
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 3

                                            Text {
                                                text: "Zalos v" + ZaloClient.appVersion
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontTitle
                                                font.weight: Font.DemiBold
                                                color: ThemeManager.textColor
                                            }

                                            Text {
                                                Layout.fillWidth: true
                                                wrapMode: Text.WordWrap
                                                text: I18n.t("Ứng dụng Zalo không chính thức cho Linux, viết bằng C++/Qt6 (mã nguồn mở MIT).",
                                                             "An unofficial Zalo client for Linux, built with C++/Qt6 (MIT open source).")
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontSmall
                                                color: ThemeManager.secondaryTextColor
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: aboutMetaCol.implicitHeight + 24
                                    radius: 10
                                    color: ThemeManager.cardBackgroundColor
                                    border.color: ThemeManager.borderColor
                                    border.width: 1

                                    ColumnLayout {
                                        id: aboutMetaCol
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.margins: 14
                                        spacing: 10

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                wrapMode: Text.WordWrap
                                                text: I18n.t("Tăng tốc phần cứng (GPU)", "Hardware acceleration (GPU)")
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                color: ThemeManager.secondaryTextColor
                                            }
                                            Text {
                                                text: ZaloClient.hardwareAcceleration
                                                      ? I18n.t("Đang bật", "Enabled")
                                                      : I18n.t("Đang tắt", "Disabled")
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.DemiBold
                                                color: ZaloClient.hardwareAcceleration ? Theme.zaloBlue : ThemeManager.textColor
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                Layout.fillWidth: true
                                                text: I18n.t("Bộ kết xuất đồ họa", "Graphics renderer")
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                color: ThemeManager.secondaryTextColor
                                            }
                                            Text {
                                                text: ZaloClient.rendererBackend
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.DemiBold
                                                color: ThemeManager.textColor
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                Layout.fillWidth: true
                                                text: I18n.t("Phiên bản Qt & nền tảng", "Qt version & platform")
                                                wrapMode: Text.WordWrap
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                color: ThemeManager.secondaryTextColor
                                            }
                                            Text {
                                                textFormat: Text.PlainText
                                                text: "Qt " + ZaloClient.qtRuntimeVersion + " (" + ZaloClient.platformName + ")"
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.DemiBold
                                                color: ThemeManager.textColor
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            Text {
                                                Layout.fillWidth: true
                                                text: I18n.t("Chủ đề giao diện", "Theme mode")
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                color: ThemeManager.secondaryTextColor
                                            }
                                            Text {
                                                text: ThemeManager.themeMode === 1
                                                      ? I18n.t("Tối", "Dark")
                                                      : (ThemeManager.themeMode === 2
                                                         ? I18n.t("Theo hệ thống", "System")
                                                         : I18n.t("Sáng", "Light"))
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.fontBody
                                                font.weight: Font.DemiBold
                                                color: ThemeManager.textColor
                                            }
                                        }
                                    }
                                }

                                SettingRow {
                                    objectName: "updateCheckRow"
                                    title: I18n.t("Tự động kiểm tra cập nhật", "Check for updates automatically")
                                    subtitle: ZaloClient.lastUpdateCheckText
                                    ZComboBox {
                                        id: updateFreqBox
                                        readonly property list<int> hours: [0, 1, 24, 168]
                                        model: [I18n.t("Tắt", "Off"), I18n.t("Mỗi lần mở Zalos", "Every launch"),
                                                I18n.t("Hằng ngày", "Daily"), I18n.t("Hằng tuần", "Weekly")]
                                        currentIndex: Math.max(0, hours.indexOf(ZaloClient.updateCheckHours))
                                        onActivated: (index) => ZaloClient.setUpdateCheckHours(updateFreqBox.hours[index])
                                    }
                                }

                                ToggleRow {
                                    objectName: "autoInstallRow"
                                    visible: ZaloClient.inAppUpdateSupported
                                    title: I18n.t("Tự động tải và cài bản mới", "Download and install updates automatically")
                                    subtitle: I18n.t("Khi tìm thấy bản mới, Zalos tự tải, kiểm tra và cài đặt; cần khởi động lại để dùng bản mới",
                                                     "When a new version is found, Zalos downloads, verifies and installs it; restart to use it")
                                    checked: ZaloClient.autoInstallUpdates
                                    onToggled: (value) => ZaloClient.setAutoInstallUpdates(value)
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 10

                                        ZButton {
                                            visible: ZaloClient.canInAppUpdate && !ZaloClient.updateInstalledRestartRequired
                                            enabled: !ZaloClient.updatingApp
                                            variant: "tonal"
                                            iconName: "download"
                                            text: ZaloClient.packageKind === "deb"
                                                  ? I18n.t("Tải & cài đặt (.deb)", "Download & install (.deb)")
                                                  : (ZaloClient.packageKind === "rpm"
                                                     ? I18n.t("Tải & cài đặt (.rpm)", "Download & install (.rpm)")
                                                     : I18n.t("Tải & cập nhật", "Download & update"))
                                            onClicked: ZaloClient.installAvailableUpdate()
                                        }

                                        ZButton {
                                            visible: ZaloClient.updateInstalledRestartRequired
                                            variant: "primary"
                                            iconName: "refresh"
                                            text: I18n.t("Khởi động lại ngay", "Restart now")
                                            onClicked: ZaloClient.restartApp()
                                        }

                                        ZButton {
                                            visible: ZaloClient.updateAvailable && ZaloClient.updateUrl.length > 0 && !ZaloClient.updateInstalledRestartRequired
                                            variant: ZaloClient.canInAppUpdate ? "secondary" : "tonal"
                                            iconName: ZaloClient.canInAppUpdate ? "open_external" : "download"
                                            text: ZaloClient.canInAppUpdate
                                                  ? I18n.t("Trang phát hành", "Release page")
                                                  : I18n.t("Tải bản mới", "Download update")
                                            onClicked: ZaloClient.openExternalUrl(ZaloClient.updateUrl)
                                        }
                                    }

                                    Rectangle {
                                        visible: ZaloClient.updatingApp
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 6
                                        radius: 3
                                        color: ThemeManager.hoverColor

                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            width: parent.width * Math.max(0.0, Math.min(1.0, ZaloClient.updateProgress))
                                            radius: 3
                                            color: Theme.zaloBlue
                                        }
                                    }

                                    Text {
                                        visible: ZaloClient.updateStatus.length > 0
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: ZaloClient.updateStatus
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        font.weight: ZaloClient.updateAvailable ? Font.DemiBold : Font.Normal
                                        color: ZaloClient.updateAvailable ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                    }

                                    Text {
                                        objectName: "updateStoreNote"
                                        visible: ZaloClient.updateManagedByStore
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: I18n.t("Zalos cài từ Snap Store hoặc Flathub được cửa hàng tự cập nhật.",
                                                     "Zalos installed from Snap Store or Flathub is updated by the store.")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }

                                    Text {
                                        visible: ZaloClient.updateAvailable && ZaloClient.packageKind === "nix"
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: I18n.t("Bản Nix chạy từ /nix/store chỉ đọc — hãy cập nhật bằng nix flake update.",
                                                     "Nix runs from read-only /nix/store — update with nix flake update.")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontCaption
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 1
                                    color: ThemeManager.borderColor
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    ZButton {
                                        variant: "secondary"
                                        iconName: "open_external"
                                        text: I18n.t("Nhật ký thay đổi", "Changelog")
                                        onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos/releases")
                                    }

                                    ZButton {
                                        variant: "secondary"
                                        iconName: "globe"
                                        text: "GitHub"
                                        onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos")
                                    }

                                    ZButton {
                                        variant: "secondary"
                                        iconName: "help"
                                        text: I18n.t("Báo lỗi", "Report issue")
                                        onClicked: ZaloClient.openExternalUrl("https://github.com/cpfriend1721994/zalos/issues")
                                    }
                                }

                                ColumnLayout {
                                    visible: ZaloClient.isLoggedIn
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Component.onCompleted: if (visible) ZaloClient.refreshLinkedDevices()
                                    onVisibleChanged: if (visible) ZaloClient.refreshLinkedDevices()

                                    Text {
                                        Layout.fillWidth: true
                                        text: I18n.t("Thiết bị liên kết", "Linked devices")
                                        font.family: Theme.fontFamily
                                        font.weight: Font.DemiBold
                                        font.pixelSize: Theme.fontBody
                                        color: ThemeManager.textColor
                                    }

                                    Text {
                                        visible: ZaloClient.linkedDevices.length === 0
                                        Layout.fillWidth: true
                                        wrapMode: Text.WordWrap
                                        text: ZaloClient.linkedDevicesLoading
                                              ? I18n.t("Đang tải danh sách thiết bị…", "Loading devices…")
                                              : I18n.t("Chưa có dữ liệu thiết bị liên kết.", "No linked device data returned.")
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: ThemeManager.secondaryTextColor
                                    }

                                    Repeater {
                                        model: ZaloClient.linkedDevices
                                        delegate: Rectangle {
                                            id: devRow
                                            required property var modelData
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: Theme.dp(38)
                                            radius: Theme.radiusMedium
                                            color: ThemeManager.cardBackgroundColor
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 12
                                                Text {
                                                    Layout.fillWidth: true
                                                    text: devRow.modelData.id || I18n.t("Thiết bị Zalo", "Zalo device")
                                                    elide: Text.ElideRight
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: Theme.fontSmall
                                                    color: ThemeManager.textColor
                                                }
                                                Text {
                                                    text: devRow.modelData.timeText || ""
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: Theme.fontCaption
                                                    color: ThemeManager.secondaryTextColor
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
        }

        Rectangle {
            objectName: "settingsDialogBorder"
            visible: !dialogCard.fullWindow
            anchors.fill: parent
            z: 100
            radius: dialogCard.radius
            color: "transparent"
            border.color: ThemeManager.borderColor
            border.width: 1
        }
    }
}
