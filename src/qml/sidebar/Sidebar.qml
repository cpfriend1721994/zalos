pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    readonly property real menuMaxWidth: (Window.window ? Window.window.width : 1000) - Theme.dp16
    readonly property int rowHeight: root.shortWindow ? Theme.dp60 : Theme.dp(72)
    readonly property real unboundedHeight: 1e9
    objectName: "sidebar"
    width: Theme.sidebarWidth
    color: ThemeManager.surfaceColor
    signal focusChatRequested()
    function focusConversationList(): void {
        if (convList.visible) convList.forceActiveFocus();
    }

    property string filterMode: "type"
    property bool notificationCenterOpen: false
    readonly property bool filterMenuOpen: filterMenuLazy.opened

    function placeFilterMenu(menu: ZPopupMenu, anchor: Item): void {
        PopupPlacement.placeDropdownMenu(menu, anchor, root, true, Theme.menuGap);
    }
    function refreshFilterMenu(): void {
        if (root.filterMenuOpen) root.placeFilterMenu(root.filterMenu(), typeFilterButton);
    }
    Timer {
        id: filterMenuRefreshTimer
        interval: 0
        onTriggered: root.refreshFilterMenu()
    }
    Connections {
        target: ThemeManager
        function onUiScaleChanged(): void { filterMenuRefreshTimer.restart(); }
    }
    Connections {
        target: typeFilterButton
        function onXChanged(): void { root.refreshFilterMenu(); }
        function onYChanged(): void { root.refreshFilterMenu(); }
        function onWidthChanged(): void { root.refreshFilterMenu(); }
        function onHeightChanged(): void { root.refreshFilterMenu(); }
    }
    function openFilterMenu(mode: string): void {
        root.filterMode = mode;
        if (root.filterMenuOpen) return;
        root.placeFilterMenu(root.filterMenu(), typeFilterButton);
        filterMenuLazy.open();
    }
    function filterMenu(): SidebarFilterMenus { return filterMenuLazy.ensure() as SidebarFilterMenus; }
    function closeFilterMenuSoon(): void {
        if (filterMenuLazy.item) root.filterMenu().scheduleClose();
    }
    function openConvMenuFor(id: string, revealed: bool, source: Item, x: real, y: real): void {
        PopupPlacement.mapItemToOverlay(source, root, x, y);
        convMenus.openConvMenuForId(id, revealed, PopupPlacement.mappedX, PopupPlacement.mappedY);
    }
    function openLookupChat(uid: string, name: string, avatar: string): void {
        ZaloClient.openConversationWithContact(uid, name, avatar);
        sidebarSearch.noteOpened(uid);
        root.closeSearch();
    }
    function closeSearch(): void {
        sidebarHeader.closeSearch();
        recentLoader.focus = false;
    }
    ConversationSelection {
        id: convSelection
    }
    SidebarState {
        id: view
        lookupEligible: sidebarSearch.lookupEligible
    }
    ConversationListDriver {
        id: listDriver
        list: convList
    }

    SidebarSearchController {
        id: sidebarSearch
        client: ZaloClient
        listCount: convList.count
        engaged: sidebarHeader.searchFocused || recentLoader.activeFocus
        onClearRequested: root.closeSearch()
        onInputRequested: function(text: string): void {
            if (!root.visible) ZaloClient.openWelcomeScreen();
            sidebarHeader.search(text);
        }
    }
    readonly property string trimmedSearchQuery: sidebarSearch.query
    readonly property bool searching: sidebarSearch.searching
    readonly property bool lookupEligible: sidebarSearch.lookupEligible
    readonly property string searchTab: sidebarSearch.tab

    component ViewCategoryTab: LayerTab {
        id: ctab
        property string categoryKey: ""
        selected: ZaloClient.conversationModel.viewMode === "normal"
                  && ZaloClient.conversationModel.activeCategory === ctab.categoryKey
        onClicked: {
            ZaloClient.conversationModel.setViewMode("normal");
            ZaloClient.conversationModel.setCategoryFilter(ctab.categoryKey);
        }
    }

    component FilterButton: ZIconButton {
        id: filterButton
        required property string mode
        property int hoverOpenDelay: 0
        property real leading: 0
        readonly property bool menuShown: root.filterMenuOpen && root.filterMode === filterButton.mode
        y: Math.round((tabBar.height - height) / 2)
        width: Theme.dp(filterButton.iconSize) + filterButton.leading + Theme.dp14
        height: Theme.dp26
        radius: height / 2
        iconShift: filterButton.leading / 2
        pressTint: false
        pressedScale: 1.0
        activeFocusOnTab: false

        onClicked: root.openFilterMenu(filterButton.mode)
        onHoveredChanged: {
            if (!filterButton.hovered) {
                hoverOpenTimer.stop();
                root.closeFilterMenuSoon();
            } else if (filterButton.hoverOpenDelay > 0) hoverOpenTimer.restart();
            else root.openFilterMenu(filterButton.mode);
        }
        Timer {
            id: hoverOpenTimer
            interval: filterButton.hoverOpenDelay
            onTriggered: if (filterButton.hovered) root.openFilterMenu(filterButton.mode)
        }
    }

    component ViewTab: LayerTab {
        id: vtab
        property string viewKey: ""
        selected: ZaloClient.conversationModel.viewMode === vtab.viewKey
        onClicked: ZaloClient.conversationModel.setViewMode(vtab.viewKey)
    }

    Shortcut {
        sequences: ZaloClient.chatSearchShortcut.sequences
        enabled: root.visible && (ZaloClient.isLoggedIn || ZaloClient.isOfflineMode)
        onActivated: sidebarHeader.focusSearch()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        SidebarHeader {
            id: sidebarHeader
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp56
            recentShown: sidebarSearch.recentShown
            canFocusConversationList: sidebarSearch.recentShown || (convList.visible && convList.count > 0)
            onQueryChanged: function(text: string, preedit: string, cursorPos: int): void {
                sidebarSearch.setInput(text, preedit, cursorPos);
            }
            onCancelPendingHitRequested: sidebarSearch.cancelPendingHit()
            onOpenFirstPersonHitRequested: sidebarSearch.openFirstPersonHit()
            onCloseRequested: root.closeSearch()
            onFocusConversationListRequested: {
                if (sidebarSearch.recentShown) { recentLoader.forceActiveFocus(); return; }
                convList.forceActiveFocus();
                if (ZaloClient.currentConversationId === "") convList.selectRow(0);
            }
            onNotificationsRequested: root.notificationCenterOpen = true
        }

        Loader {
            active: root.searching
            visible: active
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            sourceComponent: SidebarSearchTabs {
                objectName: "searchTabBar"
                currentTab: root.searchTab
                chatCount: sidebarSearch.chatCount
                peopleCount: sidebarSearch.peopleCount
                messageCount: sidebarSearch.messageCount
                onTabSelected: function(tab: string): void { sidebarSearch.selectTab(tab); }
            }
        }

        Loader {
            active: root.lookupEligible
            visible: active
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp12
            Layout.rightMargin: Theme.dp12
            Layout.topMargin: Theme.dp6
            Layout.bottomMargin: Theme.dp4
            sourceComponent: SidebarLookupCard {
                objectName: "sidebarQuickLookupCard"
                query: root.trimmedSearchQuery
                onChatRequested: function(uid: string, name: string, avatar: string): void { root.openLookupChat(uid, name, avatar); }
            }
        }

        Loader {
            id: selectionBarLoader
            active: convSelection.selectionMode
            visible: active
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp44
            Layout.leftMargin: Theme.dp10
            Layout.rightMargin: Theme.dp10
            Layout.bottomMargin: Theme.dp4
            sourceComponent: SidebarSelectionBar {
                selectionMode: convSelection.selectionMode
                count: convSelection.count
                limit: convSelection.limit
                onActionsRequested: function(anchor: Item): void { convMenus.openBulkMenuAt(convSelection.selectedIds, anchor); }
                onCancelRequested: convSelection.exit()
            }
        }

        Item {
            id: tabBar
            visible: !root.searching && !sidebarSearch.recentShown
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp36

            TabStrip {
                anchors.left: tabBar.left
                anchors.leftMargin: Theme.dp14
                anchors.right: labelFilterButton.left
                anchors.rightMargin: Theme.dp6
                anchors.top: tabBar.top
                height: Theme.dp36
                spacing: Theme.dp8 * 2 + 1

                ViewCategoryTab {
                    title: ZaloClient.serverSettings.splitPriorityInbox ? I18n.t("Ưu tiên", "Priority") : I18n.t("Tất cả", "All")
                }
                ViewTab {
                    visible: ZaloClient.serverSettings.splitPriorityInbox
                    divided: true
                    viewKey: "archived"
                    title: I18n.t("Khác", "Other")
                    badgeCount: ZaloClient.conversationModel.archivedUnreadCount
                }
                ViewCategoryTab {
                    divided: true
                    categoryKey: "unread"
                    title: I18n.t("Chưa đọc", "Unread")
                }
                ViewTab {
                    divided: true
                    viewKey: "direct"
                    title: I18n.t("Nhắn tôi", "Direct")
                }
            }

            FilterButton {
                id: labelFilterButton
                objectName: "labelFilterButton"
                mode: "label"
                hoverOpenDelay: 180
                iconName: "label"
                iconSize: 15
                leading: view.labelFiltered ? labelFilterDot.width + 4 : 0
                anchors.right: typeFilterButton.left
                anchors.rightMargin: Theme.dp4
                color: labelFilterButton.hovered || labelFilterButton.menuShown ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                iconColor: view.labelFiltered ? (view.labelHasColor ? view.labelColor : Theme.zaloBlue)
                                              : (labelFilterButton.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
                tooltip: view.labelTip

                ZIcon {
                    id: labelFilterDot
                    visible: view.labelFiltered
                    anchors.left: labelFilterButton.left
                    anchors.leftMargin: Theme.dp14 / 2
                    anchors.verticalCenter: labelFilterButton.verticalCenter
                    name: "dot"
                    size: 7
                    color: view.labelColor
                }
            }

            FilterButton {
                id: typeFilterButton
                objectName: "typeFilterButton"
                mode: "type"
                iconName: "filter"
                iconSize: 17
                anchors.right: tabBar.right
                anchors.rightMargin: Theme.dp10
                color: typeFilterButton.menuShown ? ThemeManager.selectedColor
                     : (view.typeFiltered ? Theme.zaloBlueLight
                     : (typeFilterButton.hovered ? ThemeManager.hoverColor : ThemeManager.hoverClearColor))
                iconColor: view.typeFiltered || typeFilterButton.hovered ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                tooltip: view.typeTip
            }
        }

        ZDivider { color: "transparent" }

        Rectangle {
            id: connBanner
            objectName: "connectionBanner"
            Layout.fillWidth: true
            Layout.preferredHeight: connBanner.visible ? (view.paused ? Theme.dp40 : Theme.dp28) : 0
            visible: view.bannerShown
            color: view.live ? ThemeManager.infoBackgroundColor
                                   : ThemeManager.warningBackgroundColor

            ZText {
                objectName: "connectionBannerText"
                anchors.left: connBanner.left
                anchors.right: connBanner.right
                anchors.verticalCenter: connBanner.verticalCenter
                anchors.leftMargin: Theme.dp12
                anchors.rightMargin: view.paused ? resumeButton.width + Theme.dp16 : Theme.dp12
                horizontalAlignment: view.paused ? Text.AlignLeft : Text.AlignHCenter
                wrapMode: view.paused ? Text.WordWrap : Text.NoWrap
                maximumLineCount: view.paused ? 2 : 1
                elide: Text.ElideRight
                text: view.bannerText
                font.pixelSize: Theme.fontCaption
                color: view.live && !ZaloClient.isOfflineMode
                       ? Theme.zaloBlueTonalText
                       : (ThemeManager.isDarkMode ? Theme.goldStar : Theme.textOnWarning)
            }

            ZButton {
                id: resumeButton
                objectName: "resumeConnectionButton"
                visible: view.paused
                anchors.right: connBanner.right
                anchors.rightMargin: Theme.dp8
                anchors.verticalCenter: connBanner.verticalCenter
                height: Theme.dp28
                variant: "secondary"
                text: I18n.t("Kết nối lại", "Reconnect")
                onClicked: ZaloClient.resumeConnection()
            }
        }

        Loader {
            id: backgroundTaskLoader
            Layout.fillWidth: true
            Layout.preferredHeight: backgroundTaskLoader.item ? (backgroundTaskLoader.item as Item).implicitHeight : 0
            Layout.leftMargin: Theme.dp10
            Layout.rightMargin: Theme.dp10
            Layout.topMargin: active ? Theme.dp4 : 0
            Layout.bottomMargin: active ? Theme.dp4 : 0
            active: (ZaloClient.mobileSyncState >= 1 && ZaloClient.mobileSyncState <= 3) || ZaloClient.dataTransfer.busy
            visible: active
            sourceComponent: Component {
                BackgroundTaskBanner {}
            }
        }

        Loader {
            id: updateBannerLoader
            readonly property bool due: ZaloClient.updates.updateBannerVisible || ZaloClient.updates.whatsNewVersion !== ""
            property bool notesOpen: false
            active: updateBannerLoader.due || updateBannerLoader.notesOpen
            visible: updateBannerLoader.due && !root.searching
            Layout.fillWidth: true
            Layout.preferredHeight: updateBannerLoader.implicitHeight
            sourceComponent: UpdateBanner {
                id: updateBanner
                onNotesOpenChanged: updateBannerLoader.notesOpen = updateBanner.notesOpen
            }
        }

        Loader {
            id: recentLoader
            active: sidebarSearch.recentShown
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: ZKeyList {
                id: recentList
                objectName: "recentSearchList"
                focus: true
                clip: true
                pageRowHeight: Theme.dp(52)
                boundsBehavior: Flickable.StopAtBounds
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                model: ZaloClient.recentSearches
                onActivated: function(index: int): void { sidebarSearch.openRecent(index); }
                Keys.onDeletePressed: sidebarSearch.removeRecent(recentList.currentIndex)
                Keys.onEscapePressed: sidebarHeader.focusSearch()

                header: Item {
                    id: recentHeader
                    width: recentList.width
                    height: Theme.dp(34)

                    ZText {
                        anchors.left: recentHeader.left
                        anchors.leftMargin: Theme.dp16
                        anchors.verticalCenter: recentHeader.verticalCenter
                        text: I18n.t("Tìm gần đây", "Recent searches")
                        font.weight: Font.DemiBold
                    }
                    ZLinkText {
                        objectName: "recentSearchClearAll"
                        anchors.right: recentHeader.right
                        anchors.rightMargin: Theme.dp16
                        anchors.verticalCenter: recentHeader.verticalCenter
                        hitMargin: Theme.dp6
                        text: I18n.t("Xóa tất cả", "Clear all")
                        onClicked: sidebarSearch.clearRecent()
                    }
                }

                delegate: SidebarSearchHitDelegate {
                    id: recentRow
                    required property int index
                    required avatarIcon
                    objectName: "recentSearchRow"
                    width: recentList.width
                    height: Theme.dp(52)
                    hasContextMenu: false
                    highlighted: recentHover.hovered || (recentRow.ListView.isCurrentItem && recentList.activeFocus)
                    trailingWidth: recentRemove.width
                    onClicked: sidebarSearch.openRecent(recentRow.index)

                    HoverHandler { id: recentHover }

                    ZIconButton {
                        id: recentRemove
                        objectName: "recentSearchRemove"
                        anchors.right: recentRow.right
                        anchors.rightMargin: Theme.dp12
                        anchors.verticalCenter: recentRow.verticalCenter
                        iconName: "close"
                        iconSize: 12
                        tooltip: I18n.t("Xóa khỏi tìm gần đây", "Remove from recent searches")
                        onClicked: sidebarSearch.removeRecent(recentRow.index)
                    }
                }
            }
        }

        ZText {
            visible: root.searching && root.searchTab === "chats" && ZaloClient.hiddenSearch.count > 0
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.topMargin: 8
            Layout.bottomMargin: 4
            text: I18n.t("Trò chuyện ẩn", "Hidden conversations")
            font.weight: Font.DemiBold
        }
        Loader {
            id: hiddenHitListLoader
            active: root.searching && root.searchTab === "chats" && ZaloClient.hiddenSearch.count > 0
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.maximumHeight: convList.count > 0 ? Math.min(hiddenHitListLoader.item ? (hiddenHitListLoader.item as ListView).contentHeight : 0, Theme.dp64 * 4) : root.unboundedHeight
            sourceComponent: ListView {
                id: hiddenHitList
                objectName: "hiddenHitList"
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.hiddenSearch
                reuseItems: true
                delegate: SidebarSearchHitDelegate {
                    id: hiddenRow
                    width: hiddenHitList.width
                    height: Theme.dp64
                    avatarSize: 40
                    onClicked: ZaloClient.openHiddenConversation(hiddenRow.convId, "")
                    onContextRequested: function(x: real, y: real): void {
                        root.openConvMenuFor(hiddenRow.convId, true, hiddenRow, x, y);
                    }
                }
            }
        }

        ZText {
            visible: root.searching && root.searchTab === "chats" && convList.count > 0 && ZaloClient.hiddenSearch.count > 0
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.topMargin: 8
            Layout.bottomMargin: 4
            text: I18n.t("Trò chuyện (%1)", "Chats (%1)").arg(convList.count)
            font.weight: Font.DemiBold
        }

        ZKeyList {
            id: convList
            objectName: "convList"
            focus: true
            pageRowHeight: root.rowHeight
            pageOverlap: 1
            onRowRequested: function(row: int) { if (!convSelection.selectionMode) convList.selectRow(row); }
            onExtendRequested: function(delta: int): void { convSelection.extendBy(delta, convList.count); }
            onActivated: function(index: int) {
                if (convSelection.selectionMode || ZaloClient.currentConversationId === "") return;
                sidebarSearch.noteOpened(ZaloClient.currentConversationId);
                root.focusChatRequested();
            }
            Keys.onEscapePressed: function(event: KeyEvent) {
                event.accepted = convSelection.selectionMode;
                if (convSelection.selectionMode) convSelection.exit();
            }
            ZScroll.smooth: true
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            visible: convList.count > 0 && !sidebarSearch.recentShown && (!root.searching || root.searchTab === "chats")
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: ZaloClient.conversationModel
            spacing: 0
            reuseItems: true
            cacheBuffer: 300

            function selectRow(row: int): void { listDriver.selectRow(row); }
            Keys.onRightPressed: function(event: KeyEvent) {
                if (ZaloClient.currentConversationId !== "") { root.focusChatRequested(); event.accepted = true; }
            }
            onVisibleChanged: listDriver.claimIdleFocus()
            ZScroll.onScrollEnded: listDriver.scrollEnded()

            property double now: TextUtils.nowMs()
            readonly property double initialNow: TextUtils.nowMs()
            Timer {
                interval: 60000
                running: convList.visible && UiWindow.showing
                repeat: true
                onTriggered: convList.now = TextUtils.nowMs()
            }

            delegate: ConversationRow {
                id: convRow
                listWidth: convList.width
                rowHeight: root.rowHeight
                shortWindow: root.shortWindow
                now: convList.now
                initialNow: convList.initialNow
                selectionMode: convSelection.selectionMode
                picked: convSelection.selectionMode && convSelection.contains(convRow.convId)
                onOpenRequested: function(convId: string, convName: string, convAvatar: string): void {
                    convList.forceActiveFocus();
                    if (ZaloClient.needsHiddenPin(convId)) ZaloClient.requestHiddenFlow("open", convId, false);
                    else {
                        sidebarSearch.noteOpened(convId);
                        ZaloClient.selectConversation(convId, convName, convAvatar);
                    }
                }
                onPickToggled: function(convId: string): void {
                    convList.forceActiveFocus();
                    if (convSelection.selectionMode) convSelection.toggle(convId);
                    else convSelection.enter(convId);
                }
                onRangePickRequested: function(convId: string): void {
                    convList.forceActiveFocus();
                    convSelection.selectRangeTo(convId);
                }
                onContextMenuRequested: function(x: real, y: real): void {
                    PopupPlacement.mapItemToOverlay(convRow, root, x, y);
                    if (convSelection.selectionMode) {
                        if (convSelection.count === 0) convSelection.toggle(convRow.convId);
                        convMenus.openBulkMenu(convSelection.selectedIds, PopupPlacement.mappedX, PopupPlacement.mappedY);
                        return;
                    }
                    convMenus.openConvMenu(convRow.convId, convRow.isPinned, convRow.isMuted,
                                           convRow.unreadCount > 0, convRow.labelId, false,
                                           PopupPlacement.mappedX, PopupPlacement.mappedY);
                }
            }
        }

        Loader {
            id: searchResultsLoader
            active: root.searching
            visible: root.searching && root.searchTab !== "chats"
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: SidebarSearchResults {
                searching: root.searching
                searchTab: root.searchTab
                onPersonRequested: function(convId: string, name: string, avatar: string, isGroup: bool): void {
                    sidebarSearch.openPerson(convId, name, avatar, isGroup);
                }
                onMessageRequested: function(convId: string, msgId: string): void { sidebarSearch.openMessage(convId, msgId); }
                onConversationMenuRequested: function(convId: string, source: Item, x: real, y: real): void {
                    root.openConvMenuFor(convId, false, source, x, y);
                }
                onMessageMenuRequested: function(msgId: string, convId: string, text: string, source: Item, x: real, y: real): void {
                    root.openHitMenu(msgId, convId, text, source, x, y);
                }
            }
        }

        Loader {
            id: conversationEmptyLoader
            active: root.searching ? sidebarSearch.tabHits === 0 : convList.count === 0 && !sidebarSearch.recentShown
            visible: active
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: Item {
                id: conversationEmptyArea

                Loader {
                    anchors.fill: parent
                    active: ZaloClient.isSyncing
                    sourceComponent: ZSkeletonRows { objectName: "conversationsSkeleton" }
                }

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(conversationEmptyArea.width - Theme.dp32, Theme.dp(270))
                    spacing: Theme.dp10
                    visible: !ZaloClient.isSyncing

                    ZEmptyState {
                        objectName: "conversationsEmptyState"
                        Layout.fillWidth: true
                        busy: ZaloClient.isSyncing
                        iconName: view.emptyIcon
                        title: view.emptyTitle
                        subtitle: view.emptyHint
                    }

                    ZButton {
                        visible: root.searching && !root.lookupEligible && ZaloClient.isLoggedIn
                        Layout.alignment: Qt.AlignHCenter
                        variant: "tonal"
                        iconName: "user_add"
                        text: I18n.t("Tìm & thêm bạn", "Find & add people")
                        onClicked: ZaloClient.ui.openAddFriend()
                    }
                }
            }
        }
    }

    function openHitMenu(msgId: string, convId: string, text: string, source: Item, x: real, y: real): void {
        PopupPlacement.mapItemToOverlay(source, root, x, y);
        convMenus.openHitMenu(msgId, convId, text, PopupPlacement.mappedX, PopupPlacement.mappedY);
    }

    ConversationContextMenus {
        id: convMenus
        objectName: "conversationContextMenus"
        anchors.fill: root
        selection: convSelection
    }

    LazyPopup {
        id: filterMenuLazy
        SidebarFilterMenus {
            id: typeFilterMenu
            parent: typeFilterButton
            filterMode: root.filterMode
            triggerHovered: typeFilterButton.hovered || labelFilterButton.hovered
            maxWidth: root.menuMaxWidth
            heightLimit: Math.max(Theme.dp(120), root.height - Theme.dp32)
            Connections {
                target: root
                function onWidthChanged(): void { if (typeFilterMenu.opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton); }
                function onHeightChanged(): void { if (typeFilterMenu.opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton); }
            }
            onOpenedChanged: if (opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton)
            onWidthChanged: if (opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton)
            onHeightChanged: if (opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton)
        }
    }

    Loader {
        anchors.fill: root
        z: 4
        active: root.notificationCenterOpen
        visible: active
        sourceComponent: NotificationCenterPane {
            onCloseRequested: root.notificationCenterOpen = false
        }
    }
}
