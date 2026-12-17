pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    readonly property bool compactWindow: (Window.window ? Window.window.width : 1000) < Theme.dp(720)
    readonly property bool shortWindow: (Window.window ? Window.window.height : 800) < Theme.dp(600)
    readonly property real menuMaxWidth: (Window.window ? Window.window.width : 1000) - Theme.dp(16)
    readonly property int rowHeight: root.shortWindow ? Theme.dp(60) : Theme.dp(72)
    readonly property real unboundedHeight: 1e9
    objectName: "sidebar"
    width: Theme.sidebarWidth
    color: ThemeManager.surfaceColor
    signal focusChatRequested()
    function focusConversationList(): void {
        if (convList.visible) convList.forceActiveFocus();
    }

    property string filterMode: "type"

    function placeFilterMenu(menu: ZPopupMenu, anchor: Item): void {
        const originX = PopupPlacement.mapX(anchor, root, 0, 0);
        const originY = PopupPlacement.mapY(anchor, root, 0, 0);
        const h = Math.max(menu.height, menu.implicitHeight);
        const left = PopupPlacement.dropdownLeft(originX, anchor.width, menu.width, root.width, Theme.menuGap);
        const top = PopupPlacement.dropdownTop(originY, anchor.height, h, root.height, Theme.menuGap);
        menu.x = left - originX;
        menu.y = top - originY;
    }
    function refreshFilterMenu(): void {
        if (typeFilterMenu.opened) root.placeFilterMenu(typeFilterMenu, typeFilterButton);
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
        if (!typeFilterMenu.opened) {
            root.placeFilterMenu(typeFilterMenu, typeFilterButton);
            typeFilterMenu.open();
        }
    }
    function openConvMenuFor(id: string, revealed: bool, source: Item, x: real, y: real): void {
        const state = ZaloClient.menuStateOf(id) as ConversationMenuState;
        const px = PopupPlacement.mapX(source, root, x, y);
        const py = PopupPlacement.mapY(source, root, x, y);
        convMenus.openConvMenu(id, state.pinned, state.muted, state.unread, state.labelId, revealed, px, py);
    }
    readonly property string trimmedSearchQuery: TextUtils.trimmed(ZaloClient.conversationModel.searchQuery)
    readonly property bool searching: root.trimmedSearchQuery !== ""
    readonly property bool lookupEligible: root.searching && (ZaloClient.social.looksLikePhone(root.trimmedSearchQuery)
                                                              || TextUtils.startsWith(root.trimmedSearchQuery, "@"))
    property string searchTab: "chats"
    property bool searchTabPicked: false
    readonly property int searchChatCount: convList.count + ZaloClient.hiddenSearch.count
    property bool pendingFirstHit: false

    function openFirstPersonHit(): void {
        if (root.lookupEligible && root.searchTabCount(root.searchTab) === 0
            && !ZaloClient.sidebarLookupHasResult && !ZaloClient.sidebarLookupBusy) {
            ZaloClient.lookupSidebarUser(root.trimmedSearchQuery);
            return;
        }
        if (!root.searching || root.searchTab !== "people") {
            root.pendingFirstHit = false;
            return;
        }
        if (ZaloClient.openFirstPeopleHit()) {
            root.pendingFirstHit = false;
            searchInput.text = "";
        } else {
            root.pendingFirstHit = true;
        }
    }

    Connections {
        target: ZaloClient.peopleSearch
        function onCountChanged(): void {
            if (root.pendingFirstHit) root.openFirstPersonHit();
        }
    }

    function searchTabCount(tab: string): int {
        if (tab === "people") return ZaloClient.peopleSearch.count;
        if (tab === "messages") return ZaloClient.messageSearch.count;
        return root.searchChatCount;
    }
    function pickSearchTab(): void {
        if (!root.searching) {
            root.searchTab = "chats";
            root.searchTabPicked = false;
            return;
        }
        if (root.searchTabPicked || root.searchTabCount(root.searchTab) > 0) return;
        if (root.searchTabCount("chats") > 0) root.searchTab = "chats";
        else if (root.searchTabCount("people") > 0) root.searchTab = "people";
        else if (root.searchTabCount("messages") > 0) root.searchTab = "messages";
    }
    onSearchingChanged: root.pickSearchTab()
    Timer {
        id: pickSearchTabTimer
        interval: 0
        onTriggered: root.pickSearchTab()
    }
    onSearchChatCountChanged: pickSearchTabTimer.restart()
    Connections {
        target: ZaloClient.peopleSearch
        function onCountChanged(): void { pickSearchTabTimer.restart(); }
    }
    Connections {
        target: ZaloClient.messageSearch
        function onCountChanged(): void { pickSearchTabTimer.restart(); }
    }

    component ViewCategoryTab: Item {
        id: ctab
        property string categoryKey: ""
        property string title: ""
        property int fontPx: Theme.fontBody
        readonly property bool selected: ZaloClient.conversationModel.viewMode === "normal"
                                         && ZaloClient.conversationModel.activeCategory === ctab.categoryKey
        height: tabRow.height
        width: ctabLabel.implicitWidth

        ZText {
            id: ctabLabel
            anchors.centerIn: parent
            text: ctab.title
            font.weight: ctab.selected ? Font.DemiBold : Font.Normal
            font.pixelSize: ctab.fontPx
            color: ctab.selected ? Theme.zaloBlue : ThemeManager.secondaryTextColor
        }

        Rectangle {
            anchors.bottom: ctab.bottom
            width: ctab.width
            height: 2
            color: ctab.selected ? Theme.zaloBlue : "transparent"
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                ZaloClient.conversationModel.setViewMode("normal");
                ZaloClient.conversationModel.setCategoryFilter(ctab.categoryKey);
            }
        }
    }

    component SearchTab: Rectangle {
        id: stab
        property string tabKey: ""
        property string title: ""
        readonly property bool selected: root.searchTab === stab.tabKey
        readonly property int hits: root.searchTabCount(stab.tabKey)
        objectName: "searchTab_" + stab.tabKey
        anchors.verticalCenter: searchTabRow.verticalCenter
        height: Theme.dp(28)
        width: stabRow.implicitWidth + Theme.dp(18)
        radius: Theme.radiusRound
        color: stab.selected ? Theme.zaloBlueLight : (stabMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor)
        border.width: stab.selected ? 1 : 0
        border.color: stab.selected ? Theme.zaloBlue : ThemeManager.borderColor

        Row {
            id: stabRow
            anchors.centerIn: parent
            spacing: Theme.dp(5)

            ZText {
                anchors.verticalCenter: stabRow.verticalCenter
                text: stab.title
                font.weight: stab.selected ? Font.DemiBold : Font.Normal
                font.pixelSize: Theme.fontSmall
                color: stab.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
            }

            Rectangle {
                visible: stab.hits > 0
                anchors.verticalCenter: stabRow.verticalCenter
                width: Math.max(Theme.dp(18), stabHitText.implicitWidth + Theme.dp(8))
                height: Theme.dp(16)
                radius: Theme.radiusRound
                color: stab.selected ? Theme.zaloBlue : ThemeManager.controlFillColor

                ZText {
                    id: stabHitText
                    anchors.centerIn: parent
                    text: TextUtils.numberText(stab.hits)
                    font.pixelSize: Theme.fontMicro
                    font.weight: Font.DemiBold
                    color: stab.selected ? Theme.textOnColor : ThemeManager.secondaryTextColor
                }
            }
        }

        MouseArea {
            id: stabMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                root.searchTab = stab.tabKey;
                root.searchTabPicked = true;
            }
        }
    }
    component TabDivider: Rectangle {
        anchors.verticalCenter: tabRow.verticalCenter
        width: 1
        height: 12
        color: ThemeManager.borderColor
        opacity: 0.85
    }

    component ViewTab: Item {
        id: vtab
        property string viewKey: ""
        property string title: ""
        property int badgeCount: 0
        property int fontPx: Theme.fontBody
        readonly property bool selected: ZaloClient.conversationModel.viewMode === vtab.viewKey
        signal clicked()
        height: tabRow.height
        width: vtabRow.implicitWidth
        Row {
            id: vtabRow
            anchors.centerIn: parent
            spacing: Theme.dp(4)
            ZText {
                anchors.verticalCenter: vtabRow.verticalCenter
                text: vtab.title
                font.weight: vtab.selected ? Font.DemiBold : Font.Normal
                font.pixelSize: vtab.fontPx
                color: vtab.selected ? Theme.zaloBlue : ThemeManager.secondaryTextColor
            }
            Rectangle {
                visible: vtab.badgeCount > 0
                anchors.verticalCenter: vtabRow.verticalCenter
                width: Math.max(Theme.dp(16), vtabBadgeText.implicitWidth + Theme.dp(8))
                height: Theme.dp(15)
                radius: height / 2
                color: Theme.badgeRed
                ZText {
                    id: vtabBadgeText
                    anchors.centerIn: parent
                    text: TextUtils.numberText(vtab.badgeCount)
                    font.weight: Font.DemiBold
                    font.pixelSize: Theme.fontMicro
                    color: Theme.textOnColor
                }
            }
        }
        Rectangle {
            anchors.bottom: vtab.bottom
            width: vtab.width
            height: 2
            color: vtab.selected ? Theme.zaloBlue : "transparent"
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: vtab.clicked()
        }
    }

    Shortcut {
        sequences: ZaloClient.chatSearchShortcut.sequences
        enabled: root.visible && (ZaloClient.isLoggedIn || ZaloClient.isOfflineMode)
        onActivated: { searchInput.forceActiveFocus(); searchInput.selectAll(); }
    }

    Rectangle {
        anchors.right: root.right
        width: 1
        height: root.height
        color: ThemeManager.borderColor
        z: 5
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(64)
            color: "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(16)
                anchors.rightMargin: Theme.dp(12)
                spacing: Theme.dp(4)

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp(32)
                    radius: Theme.dp(8)
                    color: searchInput.activeFocus ? ThemeManager.surfaceColor : ThemeManager.inputFillColor
                    border.color: searchInput.activeFocus ? Theme.zaloBlue : "transparent"
                    border.width: 1

                    MouseArea {
                        objectName: "sidebarSearchBox"
                        anchors.fill: parent
                        cursorShape: Qt.IBeamCursor
                        acceptedButtons: Qt.LeftButton
                        onPressed: searchInput.forceActiveFocus()
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 6

                        ZIcon {
                            id: searchGlyphIcon
                            name: "search"
                            size: 14
                            color: ThemeManager.secondaryTextColor

                            ZIcon {
                                objectName: "hiddenUnreadDot"
                                visible: ZaloClient.hiddenChats.hiddenUnread
                                anchors.top: searchGlyphIcon.top
                                anchors.right: searchGlyphIcon.right
                                anchors.topMargin: -2
                                anchors.rightMargin: -3
                                name: "dot"
                                size: 7
                                color: Theme.badgeRed
                            }
                        }

                        TextInput {
                            id: searchInput
                            selectionColor: ThemeManager.accentColor
                            selectedTextColor: ThemeManager.selectionTextColor
                            onTextEdited: root.pendingFirstHit = false
                            ZEditMenu {
                                id: searchInputEditMenu
                                target: searchInput
                            }
                            TapHandler {
                                acceptedButtons: Qt.RightButton
                                onTapped: function(point) { searchInputEditMenu.openAt(point.position); }
                            }
                            objectName: "sidebarSearchInput"
                            Layout.fillWidth: true
                            color: ThemeManager.textColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSmall
                            clip: true
                            function effectiveQuery(): string {
                                if (!searchInput.preeditText || searchInput.preeditText === "") return searchInput.text;
                                const pos = Math.max(0, Math.min(searchInput.cursorPosition, searchInput.length));
                                return TextUtils.substring(searchInput.text, 0, pos) + searchInput.preeditText + TextUtils.substring(searchInput.text, pos, searchInput.length);
                            }
                            function syncQuery(): void {
                                const q = searchInput.effectiveQuery();
                                ZaloClient.clearSidebarLookup();
                                if (q === "") {
                                    searchDebounce.stop();
                                    ZaloClient.conversationModel.setSearchFilter("");
                                    ZaloClient.messageSearch.setQuery("");
                                    ZaloClient.peopleSearch.setQuery("");
                                    ZaloClient.hiddenSearch.setQuery("");
                                } else {
                                    searchDebounce.restart();
                                }
                            }
                            onTextChanged: syncQuery()
                            onPreeditTextChanged: syncQuery()
                            Keys.onReturnPressed: function(event: KeyEvent) { event.accepted = true; InputMethodControl.commit(); syncQuery(); root.openFirstPersonHit(); }
                            Keys.onEnterPressed: function(event: KeyEvent) { event.accepted = true; InputMethodControl.commit(); syncQuery(); root.openFirstPersonHit(); }
                            Keys.onDownPressed: function(event: KeyEvent) {
                                if (!convList.visible || convList.count <= 0) { event.accepted = false; return; }
                                convList.forceActiveFocus();
                                if (ZaloClient.currentConversationId === "") convList.selectRow(0);
                                event.accepted = true;
                            }
                            Timer {
                                id: searchDebounce
                                interval: 150
                                onTriggered: {
                                    const q = searchInput.effectiveQuery();
                                    ZaloClient.conversationModel.setSearchFilter(q);
                                    ZaloClient.messageSearch.setQuery(q);
                                    ZaloClient.peopleSearch.setQuery(q);
                                    ZaloClient.hiddenSearch.setQuery(q);
                                }
                            }
                            onActiveFocusChanged: if (activeFocus && ZaloClient.hiddenChats.hiddenUnread) ZaloClient.hiddenChats.dismissUnread()
                            Keys.onEscapePressed: { InputMethodControl.reset(); text = ""; focus = false; }

                            ZText {
                                anchors.verticalCenter: searchInput.verticalCenter
                                width: searchInput.width
                                elide: Text.ElideRight
                                text: I18n.t("Tìm kiếm", "Search")
                                color: ThemeManager.secondaryTextColor
                                font.pixelSize: Theme.fontSmall
                                visible: !searchInput.text && !searchInput.preeditText && !searchInput.activeFocus
                            }
                        }

                        ZIconButton {
                            objectName: "sidebarSearchClear"
                            Layout.preferredWidth: Theme.dp(20)
                            Layout.preferredHeight: Theme.dp(20)
                            width: Theme.dp(20)
                            height: Theme.dp(20)
                            radius: width / 2
                            visible: searchInput.text !== "" || searchInput.preeditText !== ""
                            iconName: "close"
                            iconSize: 12
                            iconColor: ThemeManager.secondaryTextColor
                            tooltip: I18n.t("Xóa tìm kiếm", "Clear search")
                            onClicked: {
                                InputMethodControl.reset();
                                searchInput.text = "";
                                searchInput.focus = false;
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.preferredWidth: Theme.dp(32)
                    Layout.preferredHeight: Theme.dp(32)
                    radius: width / 2
                    color: addFriendMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor
                    Behavior on color { ColorAnimation { duration: 140 } }
                    scale: addFriendMouse.pressed ? 0.92 : (addFriendMouse.containsMouse ? 1.08 : 1.0)
                    Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }

                    ZIcon {
                        anchors.centerIn: parent
                        name: "user_add"
                        size: 18
                        color: ThemeManager.textColor
                    }

                    MouseArea {
                        id: addFriendMouse
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onClicked: ZaloClient.ui.openAddFriend()
                        ZTip {
                            shown: addFriendMouse.containsMouse
                            text: I18n.t("Thêm bạn", "Add friend")
                        }
                    }
                }

                Rectangle {
                    id: addGroupButton
                    Layout.preferredWidth: Theme.dp(32)
                    Layout.preferredHeight: Theme.dp(32)
                    radius: width / 2
                    color: addGroupMouse.containsMouse ? (ThemeManager.hoverColor) : ThemeManager.hoverClearColor
                    Behavior on color { ColorAnimation { duration: 140 } }
                    scale: addGroupMouse.pressed ? 0.92 : (addGroupMouse.containsMouse ? 1.08 : 1.0)
                    Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }

                    ZIcon {
                        anchors.centerIn: parent
                        name: "group_add"
                        size: 18
                        color: ThemeManager.textColor
                    }

                    MouseArea {
                        id: addGroupMouse
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        hoverEnabled: true
                        onClicked: groupMenu.open()
                        ZTip {
                            shown: addGroupMouse.containsMouse && !groupMenu.opened
                            text: I18n.t("Nhóm", "Groups")
                        }
                    }

                    ZPopupMenu {
                        id: groupMenu
                        y: addGroupButton.height + Theme.dp(4)
                        x: addGroupButton.width - width
                        contentItem: ColumnLayout {
                            spacing: Theme.dp(2)
                            ZMenuRow {
                                icon: "group_add"
                                label: I18n.t("Tạo nhóm", "Create group")
                                onTriggered: { groupMenu.close(); ZaloClient.ui.openCreateGroup(); }
                            }
                            ZMenuRow {
                                icon: "link"
                                label: I18n.t("Tham gia nhóm bằng link", "Join a group by link")
                                onTriggered: { groupMenu.close(); ZaloClient.groupAdmin.openJoin(""); }
                            }
                        }
                    }
                }
            }
        }

        Flickable {
            id: searchTabFlick
            objectName: "searchTabBar"
            visible: root.searching
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            clip: true
            contentWidth: searchTabRow.implicitWidth
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentWidth > width

            Row {
                id: searchTabRow
                height: searchTabFlick.contentItem.height
                spacing: Theme.dp(6)

                SearchTab {
                    tabKey: "chats"
                    title: I18n.t("Trò chuyện", "Chats")
                }

                SearchTab {
                    tabKey: "people"
                    title: I18n.t("Liên hệ & nhóm", "Contacts & groups")
                }

                SearchTab {
                    tabKey: "messages"
                    title: I18n.t("Tin nhắn", "Messages")
                }
            }
        }

        Rectangle {
            id: sidebarQuickLookupCard
            objectName: "sidebarQuickLookupCard"
            visible: root.lookupEligible
            Layout.fillWidth: true
            Layout.leftMargin: Theme.dp(12)
            Layout.rightMargin: Theme.dp(12)
            Layout.topMargin: Theme.dp(6)
            Layout.bottomMargin: Theme.dp(4)
            implicitHeight: lookupCardCol.implicitHeight + Theme.dp(20)
            radius: Theme.radiusMedium
            color: ThemeManager.cardBackgroundColor
            border.color: ZaloClient.sidebarLookupHasResult ? Theme.zaloBlue : ThemeManager.borderColor
            border.width: 1

            readonly property bool phoneQuery: ZaloClient.social.looksLikePhone(root.trimmedSearchQuery)

            ColumnLayout {
                id: lookupCardCol
                anchors.left: sidebarQuickLookupCard.left
                anchors.right: sidebarQuickLookupCard.right
                anchors.verticalCenter: sidebarQuickLookupCard.verticalCenter
                anchors.margins: Theme.dp(10)
                spacing: Theme.dp(8)

                RowLayout {
                    visible: !ZaloClient.sidebarLookupHasResult && !ZaloClient.sidebarLookupBusy
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    Rectangle {
                        Layout.preferredWidth: Theme.dp(32)
                        Layout.preferredHeight: Theme.dp(32)
                        radius: width / 2
                        color: Theme.zaloBlueLight

                        ZIcon {
                            anchors.centerIn: parent
                            name: sidebarQuickLookupCard.phoneQuery ? "phone" : "user"
                            size: 17
                            color: Theme.zaloBlueTonalText
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(1)

                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: sidebarQuickLookupCard.phoneQuery
                                  ? I18n.t("Tìm số điện thoại trên Zalo", "Find phone on Zalo")
                                  : I18n.t("Tìm tên người dùng trên Zalo", "Find username on Zalo")
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                        }

                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: root.trimmedSearchQuery
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ZButton {
                        objectName: "sidebarLookupTriggerButton"
                        variant: "tonal"
                        implicitHeight: Theme.dp(28)
                        text: I18n.t("Tìm", "Find")
                        onClicked: ZaloClient.lookupSidebarUser(root.trimmedSearchQuery)
                    }
                }

                RowLayout {
                    visible: ZaloClient.sidebarLookupBusy
                    Layout.fillWidth: true
                    spacing: Theme.dp(8)

                    ZBusyIndicator {
                        Layout.preferredWidth: Theme.dp(20)
                        Layout.preferredHeight: Theme.dp(20)
                        running: ZaloClient.sidebarLookupBusy && UiWindow.showing
                    }

                    ZText {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: I18n.t("Đang tìm trên Zalo…", "Searching on Zalo…")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }

                ZText {
                    visible: ZaloClient.sidebarLookupError !== "" && !ZaloClient.sidebarLookupBusy
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: ZaloClient.sidebarLookupError
                    font.pixelSize: Theme.fontCaption
                    color: Theme.badgeRed
                }

                RowLayout {
                    visible: ZaloClient.sidebarLookupHasResult
                    Layout.fillWidth: true
                    spacing: Theme.dp(10)

                    ZAvatar {
                        size: 38
                        avatarUrl: ZaloClient.sidebarLookupUser.avatar
                        name: ZaloClient.sidebarLookupUser.name
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(2)

                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: ZaloClient.sidebarLookupUser.name
                            font.weight: Font.DemiBold
                        }

                        ZText {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: ZaloClient.sidebarLookupUser.isFriend
                                  ? I18n.t("Bạn bè", "Friend")
                                  : (ZaloClient.sidebarLookupUser.subtitle !== ""
                                     ? ZaloClient.sidebarLookupUser.subtitle
                                     : I18n.t("Người dùng Zalo", "Zalo user"))
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    ZButton {
                        variant: "primary"
                        implicitHeight: Theme.dp(28)
                        text: I18n.t("Nhắn tin", "Chat")
                        onClicked: {
                            ZaloClient.openConversationWithContact(
                                ZaloClient.sidebarLookupUser.uid,
                                ZaloClient.sidebarLookupUser.name,
                                ZaloClient.sidebarLookupUser.avatar
                            );
                            searchInput.text = "";
                        }
                    }

                    ZIconButton {
                        iconName: "user"
                        iconSize: 16
                        tooltip: I18n.t("Xem hồ sơ", "View profile")
                        onClicked: ZaloClient.viewProfile(ZaloClient.sidebarLookupUser.uid)
                    }
                }
            }
        }

        Item {
            id: tabBar
            visible: !root.searching
            Layout.fillWidth: true
            readonly property list<string> tabTitles: [
                ZaloClient.splitPriorityInbox ? I18n.t("Ưu tiên", "Priority") : I18n.t("Tất cả", "All"),
                I18n.t("Chưa đọc", "Unread"),
                I18n.t("Khác", "Other"),
                I18n.t("Nhắn tôi", "Direct")
            ]
            Layout.preferredHeight: Theme.dp(36)

            Flickable {
                id: tabScroll
                anchors.left: tabBar.left
                anchors.leftMargin: Theme.dp(14)
                anchors.right: labelFilterButton.left
                anchors.rightMargin: Theme.dp(6)
                anchors.top: tabBar.top
                height: Theme.dp(36)
                clip: true
                contentWidth: tabRow.implicitWidth
                contentHeight: height
                flickableDirection: Flickable.HorizontalFlick
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentWidth > width

                Row {
                    id: tabRow
                    height: tabScroll.contentItem.height
                    spacing: Theme.dp(8)

                    ViewCategoryTab {
                        categoryKey: ""
                        title: tabBar.tabTitles[0]
                    }

                    TabDivider {}

                    ViewCategoryTab {
                        categoryKey: "unread"
                        title: tabBar.tabTitles[1]
                    }

                    TabDivider { visible: ZaloClient.splitPriorityInbox }

                    ViewTab {
                        visible: ZaloClient.splitPriorityInbox
                        viewKey: "archived"
                        title: tabBar.tabTitles[2]
                        badgeCount: ZaloClient.conversationModel.archivedUnreadCount
                        onClicked: ZaloClient.conversationModel.setViewMode("archived")
                    }

                    TabDivider {}

                    ViewTab {
                        viewKey: "direct"
                        title: tabBar.tabTitles[3]
                        onClicked: ZaloClient.conversationModel.setViewMode("direct")
                    }
                }
            }

            Rectangle {
                id: labelFilterButton
                objectName: "labelFilterButton"
                anchors.right: typeFilterButton.left
                anchors.rightMargin: Theme.dp(4)
                y: Math.round((tabBar.height - height) / 2)
                readonly property LabelView currentLabel: {
                    ZaloClient.labelRows.revision;
                    return ZaloClient.labelRows.labelById(ZaloClient.conversationModel.labelFilter);
                }
                readonly property bool hasCurrent: currentText !== ""
                readonly property string currentText: labelFilterButton.currentLabel ? labelFilterButton.currentLabel.text : ""
                readonly property color currentColor: labelFilterButton.currentLabel ? labelFilterButton.currentLabel.dotColor : "transparent"
                readonly property bool currentHasColor: labelFilterButton.currentLabel ? labelFilterButton.currentLabel.hasColor : false
                height: Theme.dp(26)
                width: labelFilterRow.implicitWidth + Theme.dp(14)
                radius: height / 2
                color: labelFilterMouse.containsMouse || (typeFilterMenu.opened && root.filterMode === "label") ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

                Row {
                    id: labelFilterRow
                    anchors.centerIn: parent
                    spacing: 4

                    ZIcon {
                        visible: labelFilterButton.hasCurrent
                        anchors.verticalCenter: labelFilterRow.verticalCenter
                        name: "dot"
                        size: 7
                        color: labelFilterButton.hasCurrent ? labelFilterButton.currentColor : "transparent"
                    }

                    ZIcon {
                        anchors.verticalCenter: labelFilterRow.verticalCenter
                        name: "tag"
                        size: 15
                        color: labelFilterButton.hasCurrent
                               ? (labelFilterButton.currentHasColor ? labelFilterButton.currentColor : Theme.zaloBlue)
                               : (labelFilterMouse.containsMouse ? Theme.zaloBlue : ThemeManager.secondaryTextColor)
                    }

                }

                MouseArea {
                    id: labelFilterMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.openFilterMenu("label")
                    Timer {
                        id: labelOpenTimer
                        interval: 180
                        onTriggered: if (labelFilterMouse.containsMouse) root.openFilterMenu("label")
                    }
                    onContainsMouseChanged: {
                        if (containsMouse) labelOpenTimer.restart();
                        else {
                            labelOpenTimer.stop();
                            typeFilterMenu.scheduleClose();
                        }
                    }
                    ZTip {
                        shown: labelFilterMouse.containsMouse
                        openDelay: 350
                        text: labelFilterButton.hasCurrent
                                  ? (I18n.t("Thẻ: ", "Label: ") + labelFilterButton.currentText)
                                  : I18n.t("Phân loại thẻ", "Filter by label")
                    }
                }
            }

            Rectangle {
                id: typeFilterButton
                objectName: "typeFilterButton"
                anchors.right: tabBar.right
                anchors.rightMargin: Theme.dp(10)
                y: Math.round((tabBar.height - height) / 2)
                width: typeFilterRow.implicitWidth + Theme.dp(14)
                height: Theme.dp(26)
                radius: height / 2
                readonly property string currentType: ZaloClient.conversationModel.typeFilter
                readonly property bool hasCurrent: currentType !== "all"
                color: (typeFilterMenu.opened && root.filterMode === "type") ? ThemeManager.selectedColor
                     : (hasCurrent ? Theme.zaloBlueLight
                     : (typeFilterMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor))

                Row {
                    id: typeFilterRow
                    anchors.centerIn: parent
                    spacing: 4

                    ZIcon {
                        anchors.verticalCenter: typeFilterRow.verticalCenter
                        name: "filter"
                        size: 17
                        color: typeFilterButton.hasCurrent || typeFilterMouse.containsMouse
                               ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                    }

                }

                MouseArea {
                    id: typeFilterMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.openFilterMenu("type")
                    onContainsMouseChanged: {
                        if (containsMouse) root.openFilterMenu("type");
                        else typeFilterMenu.scheduleClose();
                    }
                    ZTip {
                        shown: typeFilterMouse.containsMouse
                        openDelay: 350
                        text: typeFilterButton.currentType === "group"
                                  ? I18n.t("Phân loại hội thoại: Chỉ hội thoại nhóm", "Conversation filter: Groups only")
                                  : (typeFilterButton.currentType === "direct"
                                     ? I18n.t("Phân loại hội thoại: Chỉ hội thoại cá nhân", "Conversation filter: Direct chats only")
                                     : (typeFilterButton.currentType === "friend"
                                        ? I18n.t("Phân loại hội thoại: Chỉ hội thoại bạn bè", "Conversation filter: Friends only")
                                        : (typeFilterButton.currentType === "stranger"
                                           ? I18n.t("Phân loại hội thoại: Chỉ hội thoại người lạ", "Conversation filter: Strangers only")
                                           : I18n.t("Phân loại hội thoại", "Filter conversations"))))
                    }
                }

                SidebarFilterMenus {
                    id: typeFilterMenu
                    filterMode: root.filterMode
                    currentType: typeFilterButton.currentType
                    triggerHovered: typeFilterMouse.containsMouse || labelFilterMouse.containsMouse
                    maxWidth: root.menuMaxWidth
                    maxHeight: Math.max(Theme.dp(120), root.height - Theme.dp(32))
                    onMarkAllReadRequested: markAllReadDialog.open()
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
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ThemeManager.borderColor
        }

        Rectangle {
            id: connBanner
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? Theme.dp(28) : 0
            visible: ZaloClient.isOfflineMode || (ZaloClient.isLoggedIn && (!ZaloClient.isConnected || ZaloClient.isSyncing))
            color: ZaloClient.isConnected ? ThemeManager.infoBackgroundColor
                                          : ThemeManager.warningBackgroundColor

            ZText {
                anchors.centerIn: parent
                width: connBanner.width - Theme.dp(24)
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: ZaloClient.isOfflineMode
                      ? I18n.t("Ngoại tuyến · đang xem tin đã lưu trên máy", "Offline · showing messages saved on this computer")
                      : ZaloClient.isConnected ? I18n.t("Đang đồng bộ tin nhắn…", "Syncing messages…")
                                               : I18n.t("Đang kết nối máy chủ…", "Connecting to server…")
                font.pixelSize: Theme.fontCaption
                color: ZaloClient.isConnected && !ZaloClient.isOfflineMode
                       ? Theme.zaloBlueTonalText
                       : (ThemeManager.isDarkMode ? Theme.goldStar : Theme.textOnWarning)
            }
        }

        UpdateBanner {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            visible: !root.searching && (ZaloClient.updates.updateBannerVisible || ZaloClient.updates.whatsNewVersion !== "")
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
        ListView {
            id: hiddenHitList
            objectName: "hiddenHitList"
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            visible: root.searching && root.searchTab === "chats" && ZaloClient.hiddenSearch.count > 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.maximumHeight: convList.count > 0 ? Math.min(hiddenHitList.contentHeight, Theme.dp(64) * 4) : root.unboundedHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: ZaloClient.hiddenSearch
            reuseItems: true
            delegate: SidebarSearchHitDelegate {
                id: hiddenRow
                required property string convId
                required property string convName
                required property string avatar
                required property bool isGroup
                required property string text
                width: hiddenHitList.width
                height: Theme.dp(64)
                hitAvatarSize: 40
                hitAvatar: hiddenRow.avatar
                hitTitle: hiddenRow.convName
                hitSubtitle: hiddenRow.text
                hitIsGroup: hiddenRow.isGroup
                onActivated: ZaloClient.openHiddenConversation(hiddenRow.convId, "")
                onContextRequested: function(x: real, y: real): void {
                    root.openConvMenuFor(hiddenRow.convId, true, hiddenRow, x, y);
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
            onRowRequested: function(row: int) { convList.selectRow(row); }
            onActivated: function(index: int) { if (ZaloClient.currentConversationId !== "") root.focusChatRequested(); }
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            visible: convList.count > 0 && (!root.searching || root.searchTab === "chats")
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: ZaloClient.conversationModel
            spacing: 0
            reuseItems: true
            cacheBuffer: 300

            function ensureSelectedVisible(): void {
                const row = ZaloClient.conversationModel.rowOfConversation(ZaloClient.currentConversationId);
                if (row >= 0 && row < convList.count) convList.positionViewAtIndex(row, ListView.Contain);
            }
            function syncAnchor(): void {
                convList.anchorRow = ZaloClient.conversationModel.rowOfConversation(ZaloClient.currentConversationId);
            }
            Component.onCompleted: convList.syncAnchor()
            Connections {
                target: ZaloClient.conversationModel
                function onRowsInserted(parent: var, first: int, last: int): void {
                    convList.syncAnchor();
                    if (first === 0 && convList.pinnedToTop) beginningTimer.restart();
                }
                function onRowsRemoved(): void { convList.syncAnchor(); }
                function onRowsMoved(parent: var, start: int, end: int, destination: var, row: int): void {
                    convList.syncAnchor();
                    if (row === 0 && convList.pinnedToTop) beginningTimer.restart();
                }
                function onLayoutChanged(): void { convList.syncAnchor(); }
                function onModelReset(): void { convList.syncAnchor(); }
            }
            function selectRow(row: int): void {
                if (convList.count <= 0) return;
                const clamped = Math.max(0, Math.min(convList.count - 1, row));
                const targetId = ZaloClient.conversationModel.idAtRow(clamped);
                if (targetId !== "") {
                    if (ZaloClient.needsHiddenPin(targetId)) ZaloClient.requestHiddenFlow("open", targetId, false);
                    else ZaloClient.selectConversation(targetId, "", "");
                }
                convList.positionViewAtIndex(clamped, ListView.Contain);
            }
            Connections {
                target: ZaloClient
                function onCurrentConversationChanged(): void { convList.ensureSelectedVisible(); convList.syncAnchor(); }
            }
            Keys.onRightPressed: function(event: KeyEvent) {
                if (ZaloClient.currentConversationId !== "") { root.focusChatRequested(); event.accepted = true; }
            }
            onVisibleChanged: if (convList.visible) convList.claimIdleFocus()
            function claimIdleFocus(): void {
                const current = convList.Window.activeFocusItem;
                if (current === null || current === convList.Window.contentItem) convList.forceActiveFocus();
            }

            property bool pinnedToTop: true
            onMovementEnded: convList.pinnedToTop = convList.atYBeginning
            Timer {
                id: beginningTimer
                interval: 0
                onTriggered: convList.positionViewAtBeginning()
            }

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
                now: convList.initialNow
                initialNow: convList.initialNow
                Binding {
                    target: convRow
                    property: "now"
                    value: convList.now
                    when: convRow.needsRelativeTick
                }
                onOpenRequested: function(convId: string, convName: string, convAvatar: string): void {
                    convList.forceActiveFocus();
                    if (ZaloClient.needsHiddenPin(convId)) ZaloClient.requestHiddenFlow("open", convId, false);
                    else ZaloClient.selectConversation(convId, convName, convAvatar);
                }
                onContextMenuRequested: function(x: real, y: real): void {
                    const convId = convRow.id;
                    const pinned = convRow.isPinned;
                    const muted = convRow.isMuted;
                    const unread = convRow.unreadCount > 0;
                    const labelId = convRow.labelId;
                    const px = PopupPlacement.mapX(convRow, root, x, y);
                    const py = PopupPlacement.mapY(convRow, root, x, y);
                    convMenus.openConvMenu(convId, pinned, muted, unread, labelId, false, px, py);
                }
            }
        }

        SidebarSearchResults {
            Layout.fillWidth: true
            Layout.fillHeight: true
            searching: root.searching
            searchTab: root.searchTab
            onSearchClearRequested: searchInput.text = ""
            onConversationMenuRequested: function(convId: string, source: Item, x: real, y: real): void {
                root.openConvMenuFor(convId, false, source, x, y);
            }
            onMessageMenuRequested: function(msgId: string, convId: string, text: string, source: Item, x: real, y: real): void {
                root.openHitMenu(msgId, convId, text, source, x, y);
            }
        }

        Item {
            id: conversationEmptyArea
            visible: root.searching ? root.searchTabCount(root.searchTab) === 0 : convList.count === 0
            Layout.fillWidth: true
            Layout.fillHeight: true

            ZSkeletonRows {
                objectName: "conversationsSkeleton"
                anchors.fill: parent
                visible: ZaloClient.isSyncing
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(conversationEmptyArea.width - Theme.dp(32), Theme.dp(270))
                spacing: Theme.dp(10)
                visible: !ZaloClient.isSyncing

                ZEmptyState {
                    objectName: "conversationsEmptyState"
                    Layout.fillWidth: true
                    busy: ZaloClient.isSyncing
                    iconName: ZaloClient.conversationModel.searchQuery !== "" ? "search" : "chat"
                    title: ZaloClient.isSyncing ? I18n.t("Đang tải danh sách trò chuyện…", "Loading conversations…")
                           : ZaloClient.conversationModel.searchQuery !== "" ? I18n.t("Không tìm thấy kết quả phù hợp", "No matching results")
                           : ZaloClient.conversationModel.viewMode === "archived" ? I18n.t("Không có hội thoại trong mục khác", "No conversations in other")
                           : ZaloClient.conversationModel.viewMode === "direct" ? I18n.t("Không có tin nhắn trực tiếp", "No direct messages")
                           : ZaloClient.conversationModel.activeCategory === "unread" ? I18n.t("Không có tin nhắn chưa đọc", "No unread messages")
                           : I18n.t("Chưa có cuộc trò chuyện nào", "No conversations yet")
                    subtitle: ZaloClient.isSyncing ? ""
                              : (ZaloClient.conversationModel.searchQuery !== ""
                                 ? (root.lookupEligible
                                    ? ""
                                    : I18n.t("Nhập số điện thoại hoặc @username để tìm người mới trên Zalo.",
                                             "Enter a phone number or @username to find new people on Zalo."))
                                 : I18n.t("Bấm biểu tượng thêm bạn ở trên để bắt đầu trò chuyện", "Use the add-friend button above to start chatting"))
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

    function openHitMenu(msgId: string, convId: string, text: string, source: Item, x: real, y: real): void {
        const px = PopupPlacement.mapX(source, root, x, y);
        const py = PopupPlacement.mapY(source, root, x, y);
        convMenus.openHitMenu(msgId, convId, text, px, py);
    }

    ConversationContextMenus {
        id: convMenus
        anchors.fill: root
    }

    ZConfirmDialog {
        id: markAllReadDialog
        objectName: "markAllReadDialog"
        title: I18n.t("Đánh dấu đã đọc?", "Mark as read?")
        okText: I18n.t("Đánh dấu", "Mark")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Mọi tin nhắn trong danh sách đang hiển thị sẽ được đánh dấu là đã đọc.",
                         "All messages in the conversations shown will be marked as read.")
        }
        onAccepted: ZaloClient.markAllConversationsRead()
    }
}
