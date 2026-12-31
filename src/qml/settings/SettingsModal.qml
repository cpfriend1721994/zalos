pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    anchors.fill: parent
    visible: ZaloClient.ui.showSettingsModal
    z: 998

    readonly property var systemSounds: ZaloClient.soundPreview.systemSounds
    property int currentIndex: -1
    property string currentTab: ""
    property string currentPage: ""
    property string titleVi: ""
    property string titleEn: ""

    readonly property bool compact: dialogCard.width < Math.max(Theme.dp(500), navRail.naturalWidth + Theme.dp(260))


    function openTab(index: int): void {
        const tab = tabRepeater.itemAt(index) as NavTab;
        if (!tab) return;
        root.currentIndex = index;
        root.currentTab = tab.key;
        root.currentPage = tab.page;
        root.titleVi = tab.vi;
        root.titleEn = tab.en;
    }

    function stepTab(delta: int): void {
        root.openTab(Math.max(0, Math.min(tabRepeater.count - 1, root.currentIndex + delta)));
    }

    function openInitialTab(): void {
        for (let i = 0; i < tabRepeater.count; ++i) {
            const tab = tabRepeater.itemAt(i) as NavTab;
            if (tab && tab.key === ZaloClient.ui.settingsInitialTab) {
                root.openTab(i);
                return;
            }
        }
        root.openTab(0);
    }

    function applyInitialTab(): void {
        root.openInitialTab();
        sectionReveal.start(ZaloClient.ui.settingsInitialSection);
        root.scrollToPendingSection();
    }

    onCurrentTabChanged: settingsScroll.contentY = 0

    ScrollReveal {
        id: sectionReveal
    }
    Timer {
        id: pendingScrollTimer
        interval: 16
        onTriggered: root.scrollToPendingSection()
    }

    function scrollToPendingSection(): void {
        const page = root.currentTab === "data" ? (tabLoader.item as SettingsDataTab) : null;
        const target = !page ? null
            : (sectionReveal.section === "backup" ? page.backupSectionItem
               : (sectionReveal.section === "autosave" ? page.autoSaveSectionItem : null));
        const maxY = settingsScroll.contentHeight - settingsScroll.height;
        const moved = sectionReveal.revealItem(target, contentContainer, contentContainer.topPadding, maxY);
        if (moved) settingsScroll.contentY = sectionReveal.contentY;
        if (sectionReveal.triesLeft > 0) pendingScrollTimer.restart();
    }

    function onShown(): void {
        applyInitialTab();
        tabFlick.forceActiveFocus();
        ZaloClient.soundPreview.loadSystemSounds();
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

    component NavTab: Rectangle {
        id: tabItem
        objectName: "settingsNavTab"
        required property int index
        required property string key
        required property string iconName
        required property string vi
        required property string en
        required property string page
        required property bool startsGroup
        readonly property string tabLabel: I18n.t(tabItem.vi, tabItem.en)
        readonly property bool active: root.currentIndex === tabItem.index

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
        Layout.preferredHeight: Theme.dp(38)
        Layout.topMargin: tabItem.startsGroup ? Theme.dp(12) : 0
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
            onClicked: root.openTab(tabItem.index)
        }

        ZLazyTip {
            host: tabItem
            shown: root.compact && tabMouse.containsMouse
            openDelay: 400
            text: tabItem.tabLabel
        }
    }

    ZModalScrim {
        shade: 0.55
        onDismissed: ZaloClient.ui.closeSettings()
    }

    Rectangle {
        id: dialogCard
        anchors.centerIn: parent
        readonly property bool fullWindow: root.compactWindow || root.shortWindow
        readonly property real fittingHeight: contentFrame.headerHeight + contentContainer.longestHeight + 2 * contentFrame.anchors.margins
        width: fullWindow ? root.width : Math.max(0, Math.min(root.width - Theme.dp(32), Theme.dp(880)))
        height: fullWindow ? root.height : Math.max(0, Math.min(root.height - Theme.dp(32), dialogCard.fittingHeight))
        radius: fullWindow ? 0 : Theme.radiusLarge
        color: ThemeManager.controlFillColor
        border.width: 0
        clip: true

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onWheel: function(wheel: WheelEvent): void { wheel.accepted = true; }
        }

        Item {
            id: contentFrame
            readonly property int headerHeight: Theme.dp(56)
            anchors.fill: parent
            anchors.margins: dialogCard.fullWindow ? 0 : 1

            Rectangle {
                id: navRail
                objectName: "settingsNavRail"
                readonly property int naturalWidth: Math.max(
                    Theme.dp(208),
                    Math.ceil(tabColumn.implicitWidth) + Theme.dp(20) + (tabFlick.contentHeight > tabFlick.height ? Theme.dp(8) : 0)
                )
                anchors.left: contentFrame.left
                anchors.top: contentFrame.top
                anchors.bottom: contentFrame.bottom
                width: root.compact ? Theme.dp(56) : navRail.naturalWidth
                topLeftRadius: Math.max(0, dialogCard.radius - 1)
                bottomLeftRadius: Math.max(0, dialogCard.radius - 1)
                color: ThemeManager.surfaceColor

                ZText {
                    objectName: "settingsRailTitle"
                    visible: !root.compact
                    anchors.left: navRail.left
                    anchors.right: navRail.right
                    anchors.top: navRail.top
                    anchors.leftMargin: Theme.dp(22)
                    anchors.rightMargin: Theme.dp(10)
                    height: contentFrame.headerHeight
                    verticalAlignment: Text.AlignVCenter
                    text: I18n.t("Cài đặt", "Settings")
                    font.pixelSize: Theme.fontTitleLarge
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Flickable {
                    id: tabFlick
                    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                    anchors.fill: navRail
                    anchors.topMargin: root.compact ? Theme.dp(8) : contentFrame.headerHeight
                    anchors.bottomMargin: Theme.dp(10)
                    anchors.leftMargin: root.compact ? Theme.dp(6) : Theme.dp(10)
                    anchors.rightMargin: root.compact ? Theme.dp(6) : Theme.dp(10)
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
                            id: tabRepeater
                            model: ListModel {
                                ListElement { key: "general"; startsGroup: false; iconName: "settings"; vi: "Cài đặt chung"; en: "General"; page: "SettingsGeneralTab.qml" }
                                ListElement { key: "appearance"; startsGroup: false; iconName: "palette"; vi: "Giao diện chung"; en: "Appearance"; page: "SettingsAppearanceTab.qml" }
                                ListElement { key: "navigation"; startsGroup: false; iconName: "sidebar_panel"; vi: "Thanh điều hướng"; en: "Navigation bar"; page: "SettingsNavigationTab.qml" }
                                ListElement { key: "conversations"; startsGroup: true; iconName: "format_list_bulleted"; vi: "Hội thoại"; en: "Conversations"; page: "SettingsConversationTab.qml" }
                                ListElement { key: "chat"; startsGroup: false; iconName: "chat"; vi: "Trò chuyện"; en: "Chat Settings"; page: "SettingsChatTab.qml" }
                                ListElement { key: "notifications"; startsGroup: false; iconName: "bell"; vi: "Thông báo"; en: "Notifications"; page: "SettingsNotificationsTab.qml" }
                                ListElement { key: "privacy"; startsGroup: true; iconName: "lock"; vi: "Quyền riêng tư"; en: "Privacy"; page: "SettingsPrivacyTab.qml" }
                                ListElement { key: "security"; startsGroup: false; iconName: "shield"; vi: "Bảo mật"; en: "Security"; page: "SettingsSecurityTab.qml" }
                                ListElement { key: "data"; startsGroup: true; iconName: "archive"; vi: "Dữ liệu"; en: "Data"; page: "SettingsDataTab.qml" }
                                ListElement { key: "cache"; startsGroup: false; iconName: "trash"; vi: "Bộ nhớ tạm"; en: "Temporary cache"; page: "SettingsCacheTab.qml" }
                                ListElement { key: "about"; startsGroup: true; iconName: "info"; vi: "Về ứng dụng"; en: "About"; page: "SettingsAboutTab.qml" }
                            }
                            delegate: NavTab {}
                        }
                    }
                }

                Rectangle {
                    anchors.right: navRail.right
                    anchors.top: navRail.top
                    anchors.bottom: navRail.bottom
                    width: 1
                    color: ThemeManager.dividerColor
                }
            }

            ColumnLayout {
                anchors.left: navRail.right
                anchors.right: contentFrame.right
                anchors.top: contentFrame.top
                anchors.bottom: contentFrame.bottom
                spacing: 0

                Item {
                    id: settingsCloseBar
                    Layout.fillWidth: true
                    Layout.preferredHeight: contentFrame.headerHeight

                    ZText {
                        objectName: "settingsPageTitle"
                        anchors.left: settingsCloseBar.left
                        anchors.right: closeButton.left
                        anchors.leftMargin: contentContainer.contentPadding + Theme.dp(4)
                        anchors.rightMargin: Theme.dp(8)
                        anchors.verticalCenter: settingsCloseBar.verticalCenter
                        text: I18n.t(root.titleVi, root.titleEn)
                        font.pixelSize: Theme.fontTitle
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        visible: settingsScroll.contentY > 1
                        anchors.left: settingsCloseBar.left
                        anchors.right: settingsCloseBar.right
                        anchors.bottom: settingsCloseBar.bottom
                        height: 1
                        color: ThemeManager.dividerColor
                    }

                    ZIconButton {
                        id: closeButton
                        anchors.right: settingsCloseBar.right
                        anchors.rightMargin: Theme.dp(12)
                        anchors.verticalCenter: settingsCloseBar.verticalCenter
                        width: Theme.dp(32)
                        height: Theme.dp(32)
                        iconName: "close"
                        iconSize: 14
                        iconColor: ThemeManager.secondaryTextColor
                        tooltip: I18n.t("Đóng", "Close")
                        onClicked: ZaloClient.ui.closeSettings()
                    }
                }

                ZScrollView {
                    id: settingsScroll
                    objectName: "settingsScroll"
                    ZScroll.vertical.objectName: "settingsScrollBar"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    contentWidth: availableWidth
                    ZScroll.horizontal.policy: ZScroll.AlwaysOff

                    Item {
                        id: contentContainer
                        width: settingsScroll.availableWidth
                        implicitHeight: contentContainer.showsChat ? contentContainer.longestHeight
                                                           : tabLoader.implicitHeight + contentContainer.topPadding + contentContainer.contentPadding

                        readonly property int contentPadding: root.compact ? Theme.dp(14) : Theme.dp(24)
                        readonly property int topPadding: Theme.dp(4)
                        readonly property bool showsChat: root.currentTab === "chat"
                        readonly property real longestHeight: Math.ceil(chatLoader.implicitHeight) + contentContainer.topPadding + contentContainer.contentPadding

                        function syncTabProps(): void {
                            if (!tabLoader.item) return;
                            if (root.currentTab === "appearance") {
                                (tabLoader.item as SettingsAppearanceTab).compact = root.compact;
                            } else if (root.currentTab === "navigation") {
                                (tabLoader.item as SettingsNavigationTab).compact = root.compact;
                            } else if (root.currentTab === "notifications") {
                                (tabLoader.item as SettingsNotificationsTab).systemSounds = root.systemSounds;
                            }
                        }

                        Connections {
                            target: root
                            function onCompactChanged(): void { contentContainer.syncTabProps(); }
                            function onSystemSoundsChanged(): void { contentContainer.syncTabProps(); }
                        }

                        Loader {
                            id: chatLoader
                            x: contentContainer.contentPadding
                            y: contentContainer.topPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            enabled: contentContainer.showsChat
                            opacity: contentContainer.showsChat ? 1 : 0
                            sourceComponent: SettingsChatTab {}
                        }

                        Loader {
                            id: tabLoader
                            x: contentContainer.contentPadding
                            y: contentContainer.topPadding
                            width: contentContainer.width - 2 * contentContainer.contentPadding
                            source: root.currentPage !== "" && root.currentPage !== "SettingsChatTab.qml" ? Qt.resolvedUrl(root.currentPage) : ""
                            onLoaded: {
                                contentContainer.syncTabProps();
                                if (root.currentTab !== "data") return;
                                sectionReveal.start(sectionReveal.section);
                                root.scrollToPendingSection();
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
