pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    anchors.fill: parent
    visible: ZaloClient.ui.showSettingsModal
    z: 998

    readonly property var systemSounds: ZaloClient.cachedSystemSounds
    readonly property list<string> tabKeys: ["general", "language", "appearance", "chat", "notifications", "privacy", "security", "storage", "sync", "about"]
    property string currentTab: normalizeTab(ZaloClient.ui.settingsInitialTab)

    readonly property bool compact: dialogCard.width < Math.max(Theme.dp(500), navRail.naturalWidth + Theme.dp(260))

    property string pendingSection: ""

    function normalizeTab(key: string): string {
        const tab = key.split(":")[0];
        return tabKeys.indexOf(tab) >= 0 ? tab : "general";
    }

    function applyInitialTab(): void {
        const key = ZaloClient.ui.settingsInitialTab;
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
        target: ZaloClient.ui
        function onSettingsModalChanged() {
            if (ZaloClient.ui.showSettingsModal)
                root.applyInitialTab();
        }
    }

    ZModalScrim {
        shown: root.visible
        shade: 0.55
        fadeDuration: 160
        onDismissed: ZaloClient.ui.closeSettings()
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
                        onClicked: ZaloClient.ui.closeSettings()
                    }

                    ZTip {
                        shown: closeMouse.containsMouse
                        openDelay: 600
                        text: I18n.t("Đóng", "Close")
                    }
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
                        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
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
                                        textFormat: Text.PlainText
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

                                    ZTip {
                                        shown: root.compact && tabMouse.containsMouse
                                        openDelay: 400
                                        text: tabItem.modelData.label
                                    }
                                }
                            }
                        }
                    }
                }

                ZScrollView {
                    id: settingsScroll
                    objectName: "settingsScroll"
                    T.ScrollBar.vertical.objectName: "settingsScrollBar"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    T.ScrollBar.horizontal.policy: T.ScrollBar.AlwaysOff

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

                        Loader {
                            id: generalTabLoader
                            active: root.currentTab === "general"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsGeneralTab {}
                        }

                        Loader {
                            id: languageTabLoader
                            active: root.currentTab === "language"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsLanguageTab {}
                        }

                        Loader {
                            id: appearanceTabLoader
                            active: root.currentTab === "appearance"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsAppearanceTab { compact: root.compact }
                        }

                        Loader {
                            id: chatTabLoader
                            active: root.currentTab === "chat"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsChatTab {}
                        }

                        Loader {
                            id: notificationsTabLoader
                            active: root.currentTab === "notifications"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsNotificationsTab { systemSounds: root.systemSounds }
                        }

                        Loader {
                            id: privacyTabLoader
                            active: root.currentTab === "privacy"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsPrivacyTab {}
                        }

                        Loader {
                            id: securityTabLoader
                            active: root.currentTab === "security"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsSecurityTab {}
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

                        Loader {
                            id: aboutTabLoader
                            active: root.currentTab === "about"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            source: active ? Qt.resolvedUrl("SettingsAboutTab.qml") : ""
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
