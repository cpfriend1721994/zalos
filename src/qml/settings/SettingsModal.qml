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
    readonly property list<string> tabKeys: ["general", "appearance", "navigation", "conversations", "chat", "notifications", "privacy", "security", "storage", "sync", "about"]
    property string currentTab: normalizeTab(ZaloClient.ui.settingsInitialTab)

    readonly property bool compact: dialogCard.width < Math.max(Theme.dp(500), navRail.naturalWidth + Theme.dp(260))

    property string pendingSection: ""

    ListModel {
        id: navTabsModel
        ListElement { key: "general"; iconName: "settings"; vi: "Cài đặt chung"; en: "General" }
        ListElement { key: "appearance"; iconName: "palette"; vi: "Giao diện"; en: "Appearance" }
        ListElement { key: "navigation"; iconName: "sidebar_panel"; vi: "Thanh điều hướng"; en: "Navigation bar" }
        ListElement { key: "conversations"; iconName: "filter"; vi: "Thanh hội thoại"; en: "Conversation bar" }
        ListElement { key: "chat"; iconName: "chat"; vi: "Trò chuyện"; en: "Chat Settings" }
        ListElement { key: "notifications"; iconName: "bell"; vi: "Thông báo"; en: "Notifications" }
        ListElement { key: "privacy"; iconName: "lock"; vi: "Quyền riêng tư"; en: "Privacy" }
        ListElement { key: "security"; iconName: "shield"; vi: "Bảo mật"; en: "Security" }
        ListElement { key: "storage"; iconName: "download"; vi: "Dữ liệu & bộ nhớ"; en: "Data & storage" }
        ListElement { key: "sync"; iconName: "refresh"; vi: "Đồng bộ & sao lưu"; en: "Sync & backup" }
        ListElement { key: "about"; iconName: "info"; vi: "Về ứng dụng"; en: "About" }
    }

    function stepTab(delta: int): void {
        let index = -1;
        for (let i = 0; i < root.tabKeys.length; ++i) {
            if (root.tabKeys[i] === root.currentTab) {
                index = i;
                break;
            }
        }
        const next = Math.max(0, Math.min(root.tabKeys.length - 1, index + delta));
        root.currentTab = root.tabKeys[next];
    }

    function normalizeTab(key: string): string {
        for (let i = 0; i < tabKeys.length; ++i) {
            const tab = tabKeys[i];
            if (key === tab || TextUtils.startsWith(key, tab + ":"))
                return tab;
        }
        return "general";
    }

    function sectionOf(key: string): string {
        let first = -1;
        for (let i = 0; i < key.length; ++i) {
            if (TextUtils.substring(key, i, i + 1) !== ":")
                continue;
            if (first < 0) {
                if (i === 0)
                    return "";
                first = i + 1;
            } else {
                return TextUtils.substring(key, first, i);
            }
        }
        return first < 0 ? "" : TextUtils.substring(key, first, key.length);
    }

    function applyInitialTab(): void {
        const key = ZaloClient.ui.settingsInitialTab;
        currentTab = normalizeTab(key);
        pendingSection = sectionOf(key);
        scrollToPendingSection(0);
    }

    property int pendingScrollAttempt: 0
    Timer {
        id: pendingScrollTimer
        interval: 0
        onTriggered: root.scrollToPendingSection(root.pendingScrollAttempt)
    }

    function scrollToPendingSection(attempt: int): void {
        if (pendingSection.length === 0) return;
        const page = currentTab === "sync" ? (syncTabLoader.item as SettingsSyncTab) : null;
        const target = page && pendingSection === "backup" ? page.backupSectionItem : null;
        if (!target || target.height <= 0) {
            if (attempt < 8) {
                root.pendingScrollAttempt = attempt + 1;
                pendingScrollTimer.restart();
            }
            return;
        }
        const flick = (settingsScroll.contentItem as Flickable);
        const y = target.mapToItem(contentContainer, 0, 0).y - contentContainer.contentPadding;
        const maxY = flick.contentHeight - flick.height;
        flick.contentY = Math.max(0, Math.min(y, maxY));
        if (y > maxY && attempt < 8) {
            root.pendingScrollAttempt = attempt + 1;
            pendingScrollTimer.restart();
            return;
        }
        pendingSection = "";
    }

    function onShown(): void {
        applyInitialTab();
        tabFlick.forceActiveFocus();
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
        function onSettingsModalChanged(): void {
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
        width: fullWindow ? root.width : Math.max(0, Math.min(root.width - Theme.dp(32), Theme.dp(820)))
        height: fullWindow ? root.height : Math.max(0, Math.min(root.height - Theme.dp(32),
                                     Math.max(Theme.dp(520), Theme.dp(53) + contentContainer.implicitHeight + Theme.dp(8),
                                              Theme.dp(78) + tabColumn.implicitHeight)))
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
            onWheel: function(wheel: WheelEvent): void { wheel.accepted = true; }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: dialogCard.fullWindow ? 0 : 1
            spacing: 0

            Item {
                id: settingsHeaderBar
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(52)

                ZText {
                    anchors.left: settingsHeaderBar.left
                    anchors.leftMargin: Theme.dp(20)
                    anchors.right: closeButton.left
                    anchors.rightMargin: Theme.dp(12)
                    anchors.verticalCenter: settingsHeaderBar.verticalCenter
                    text: I18n.t("Cài đặt", "Settings")
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontTitle
                    elide: Text.ElideRight
                }

                ZIconButton {
                    id: closeButton
                    anchors.right: settingsHeaderBar.right
                    anchors.rightMargin: Theme.dp(12)
                    anchors.verticalCenter: settingsHeaderBar.verticalCenter
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    iconName: "close"
                    iconSize: 14
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: ZaloClient.ui.closeSettings()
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
                        anchors.left: navRail.left
                        anchors.right: navRail.right
                        anchors.top: navRail.top
                        height: Math.max(0, dialogCard.radius - 1)
                        color: ThemeManager.cardBackgroundColor
                        z: -1
                    }

                    Rectangle {
                        visible: !dialogCard.fullWindow
                        anchors.right: navRail.right
                        anchors.top: navRail.top
                        anchors.bottom: navRail.bottom
                        width: Math.max(0, dialogCard.radius - 1)
                        color: ThemeManager.cardBackgroundColor
                        z: -1
                    }

                    Rectangle {
                        anchors.right: navRail.right
                        anchors.top: navRail.top
                        anchors.bottom: navRail.bottom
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
                        activeFocusOnTab: true
                        TapHandler {
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            onTapped: tabFlick.forceActiveFocus()
                        }
                        Keys.onUpPressed: function(event: KeyEvent): void { root.stepTab(-1); event.accepted = true; }
                        Keys.onDownPressed: function(event: KeyEvent): void { root.stepTab(1); event.accepted = true; }

                        ColumnLayout {
                            id: tabColumn
                            width: tabFlick.width
                            spacing: Theme.dp(2)

                            Repeater {
                                model: navTabsModel

                                Rectangle {
                                    id: tabItem
                                    objectName: "settingsNavTab"
                                    required property string key
                                    required property string iconName
                                    required property string vi
                                    required property string en
                                    readonly property string tabLabel: I18n.t(tabItem.vi, tabItem.en)
                                    readonly property bool active: root.currentTab === tabItem.key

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
                                        x: root.compact ? Math.round((tabItem.width - width) / 2) : Theme.dp(12)
                                        anchors.verticalCenter: tabItem.verticalCenter
                                        name: tabItem.iconName
                                        size: 18
                                        color: tabItem.active ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
                                    }

                                    ZText {
                                        objectName: "settingsNavLabel"
                                        visible: !root.compact
                                        anchors.left: tabIcon.right
                                        anchors.leftMargin: Theme.dp(10)
                                        anchors.right: tabItem.right
                                        anchors.rightMargin: Theme.dp(10)
                                        anchors.verticalCenter: tabItem.verticalCenter
                                        text: tabItem.tabLabel
                                        font.weight: tabItem.active ? Font.DemiBold : Font.Normal
                                        color: tabItem.active ? Theme.zaloBlueTonalText : ThemeManager.textColor
                                        elide: Text.ElideRight
                                    }

                                    MouseArea {
                                        id: tabMouse
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        hoverEnabled: true
                                        onClicked: root.currentTab = tabItem.key
                                    }

                                    ZTip {
                                        shown: root.compact && tabMouse.containsMouse
                                        openDelay: 400
                                        text: tabItem.tabLabel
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
                            case "appearance": return appearanceTabLoader.implicitHeight;
                            case "navigation": return navigationTabLoader.implicitHeight;
                            case "conversations": return conversationsTabLoader.implicitHeight;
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
                            id: appearanceTabLoader
                            active: root.currentTab === "appearance"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsAppearanceTab { compact: root.compact }
                        }

                        Loader {
                            id: navigationTabLoader
                            active: root.currentTab === "navigation"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsNavigationTab { compact: root.compact }
                        }

                        Loader {
                            id: conversationsTabLoader
                            active: root.currentTab === "conversations"
                            x: contentContainer.contentPadding
                            y: contentContainer.contentPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            sourceComponent: SettingsConversationTab {}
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
