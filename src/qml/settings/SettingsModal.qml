pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    anchors.fill: parent

    readonly property string currentTab: pages.currentKey

    PageList {
        id: pages
        name: "settings"
    }

    readonly property bool compact: dialogCard.width < Math.max(Theme.dp(500), navRail.naturalWidth + Theme.dp(260))

    function applyInitialTab(): void {
        pages.openKey(ZaloClient.ui.settingsInitialTab);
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

    Component.onCompleted: {
        root.applyInitialTab();
        tabFlick.forceActiveFocus();
        ZaloClient.soundPreview.loadSystemSounds();
    }

    Connections {
        target: ZaloClient.ui
        function onSettingsModalChanged(): void {
            if (ZaloClient.ui.showSettingsModal)
                root.applyInitialTab();
        }
    }

    component NavTab: ZTile {
        id: tabItem
        objectName: "settingsNavTab"
        required property int index
        required property string label
        required property string glyph
        required property bool startsGroup

        selected: pages.currentIndex === tabItem.index
        Layout.fillWidth: true
        Layout.preferredWidth: root.compact ? Theme.dp38 : tabItem.implicitWidth
        Layout.preferredHeight: Theme.dp38
        Layout.topMargin: tabItem.startsGroup ? Theme.dp12 : 0
        radius: Theme.dp8
        iconName: tabItem.glyph
        iconSize: 16
        fontPx: Theme.fontCompact
        fontWeight: Font.Medium
        iconColor: tabItem.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
        text: root.compact ? "" : tabItem.label
        selectedTextColor: Theme.zaloBlueTonalText
        boldWhenSelected: true
        leftAligned: !root.compact
        leftInset: root.compact ? 0 : Theme.dp12
        rightInset: root.compact ? 0 : Theme.dp14
        itemSpacing: Theme.dp10
        tooltip: root.compact ? tabItem.label : ""
        tooltipDelay: 400
        onClicked: pages.open(tabItem.index)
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
        width: fullWindow ? root.width : Math.max(0, Math.min(root.width - Theme.dp32, Theme.dp(880)))
        height: fullWindow ? root.height : Math.max(0, Math.min(root.height - Theme.dp32, dialogCard.fittingHeight))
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
            readonly property int headerHeight: Theme.dp56
            anchors.fill: parent
            anchors.margins: dialogCard.fullWindow ? 0 : 1

            Rectangle {
                id: navRail
                objectName: "settingsNavRail"
                readonly property int naturalWidth: Math.max(
                    Theme.dp(208),
                    Math.ceil(tabColumn.implicitWidth) + Theme.dp20 + (tabFlick.contentHeight > tabFlick.height ? Theme.dp8 : 0)
                )
                anchors.left: contentFrame.left
                anchors.top: contentFrame.top
                anchors.bottom: contentFrame.bottom
                width: root.compact ? Theme.dp56 : navRail.naturalWidth
                topLeftRadius: Math.max(0, dialogCard.radius - 1)
                bottomLeftRadius: Math.max(0, dialogCard.radius - 1)
                color: ThemeManager.surfaceColor

                ZText {
                    objectName: "settingsRailTitle"
                    visible: !root.compact
                    anchors.left: navRail.left
                    anchors.right: navRail.right
                    anchors.top: navRail.top
                    anchors.leftMargin: Theme.dp22
                    anchors.rightMargin: Theme.dp10
                    height: contentFrame.headerHeight
                    verticalAlignment: Text.AlignVCenter
                    text: I18n.t("Cài đặt", "Settings")
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Flickable {
                    id: tabFlick
                    ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                    anchors.fill: navRail
                    anchors.topMargin: root.compact ? Theme.dp8 : contentFrame.headerHeight
                    anchors.bottomMargin: Theme.dp10
                    anchors.leftMargin: root.compact ? Theme.dp6 : Theme.dp10
                    anchors.rightMargin: root.compact ? Theme.dp6 : Theme.dp10
                    contentHeight: tabColumn.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true
                    activeFocusOnTab: true
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: tabFlick.forceActiveFocus()
                    }
                    Keys.onUpPressed: function(event: KeyEvent): void { pages.step(-1); event.accepted = true; }
                    Keys.onDownPressed: function(event: KeyEvent): void { pages.step(1); event.accepted = true; }

                    ColumnLayout {
                        id: tabColumn
                        width: tabFlick.width
                        spacing: Theme.dp2

                        Repeater {
                            model: pages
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
                        anchors.leftMargin: contentContainer.contentPadding + Theme.dp4
                        anchors.rightMargin: Theme.dp8
                        anchors.verticalCenter: settingsCloseBar.verticalCenter
                        text: pages.currentTitle
                        font.pixelSize: Theme.fontBody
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
                        anchors.rightMargin: Theme.dp12
                        anchors.verticalCenter: settingsCloseBar.verticalCenter
                        width: Theme.dp32
                        height: Theme.dp32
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

                        readonly property int contentPadding: root.compact ? Theme.dp14 : Theme.dp24
                        readonly property int topPadding: Theme.dp4
                        readonly property bool showsChat: root.currentTab === "chat"
                        readonly property real longestHeight: Math.ceil(chatLoader.implicitHeight) + contentContainer.topPadding + contentContainer.contentPadding

                        function syncTabProps(): void {
                            const appearance = tabLoader.item as SettingsAppearanceTab;
                            const navigation = tabLoader.item as SettingsNavigationTab;
                            if (appearance) appearance.compact = root.compact;
                            if (navigation) navigation.compact = root.compact;
                        }

                        Connections {
                            target: root
                            function onCompactChanged(): void { contentContainer.syncTabProps(); }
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
                            source: pages.currentPage !== "" && root.currentTab !== "chat" ? Qt.resolvedUrl(pages.currentPage) : ""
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
