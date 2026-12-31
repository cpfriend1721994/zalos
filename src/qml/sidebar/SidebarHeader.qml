pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: header

    required property bool canFocusConversationList
    required property bool recentShown
    readonly property bool searchFocused: searchInput.activeFocus
    signal queryChanged(string text, string preedit, int cursorPos)
    signal cancelPendingHitRequested()
    signal openFirstPersonHitRequested()
    signal focusConversationListRequested()
    signal notificationsRequested()
    signal closeRequested()

    implicitHeight: Theme.dp56
    color: ThemeManager.hoverClearColor

    function closeSearch(): void {
        searchInput.focus = false;
        searchInput.text = "";
    }
    function search(text: string): void {
        searchInput.text = text;
        searchInput.forceActiveFocus();
    }
    function focusSearch(): void {
        searchInput.forceActiveFocus();
        searchInput.selectAll();
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp16
        anchors.rightMargin: Theme.dp12
        spacing: Theme.dp4

        PanelSearchField {
            id: searchInput
            objectName: "sidebarSearchInput"
            boxObjectName: "sidebarSearchBox"
            focusOnBoxPress: true
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp36
            debounceInterval: 0
            clearable: true
            clearObjectName: "sidebarSearchClear"
            clearSize: Theme.dp20
            clearInset: Theme.dp10
            clearGap: Theme.dp6
            clearIconColor: ThemeManager.secondaryTextColor
            refocusOnClear: false
            resetInputMethodOnClear: true
            clearOffered: searchInput.hasInput || header.recentShown
            clearTooltip: header.recentShown ? I18n.t("Đóng", "Close") : I18n.t("Xóa tìm kiếm", "Clear search")
            onCleared: header.closeRequested()
            iconOverlay: ZIcon {
                objectName: "hiddenUnreadDot"
                visible: ZaloClient.hiddenChats.hiddenUnread
                anchors.top: searchInput.searchIcon.top
                anchors.right: searchInput.searchIcon.right
                anchors.topMargin: -2
                anchors.rightMargin: -3
                name: "dot"
                size: 7
                color: Theme.badgeRed
            }
            onTextEdited: header.cancelPendingHitRequested()
            function syncQuery(): void {
                header.queryChanged(searchInput.text, searchInput.preeditText, searchInput.cursorPosition);
            }
            onTextChanged: searchInput.syncQuery()
            onPreeditTextChanged: searchInput.syncQuery()
            Keys.onReturnPressed: function(event: KeyEvent) {
                event.accepted = true;
                InputMethodControl.commit();
                searchInput.syncQuery();
                header.openFirstPersonHitRequested();
            }
            Keys.onEnterPressed: function(event: KeyEvent) {
                event.accepted = true;
                InputMethodControl.commit();
                searchInput.syncQuery();
                header.openFirstPersonHitRequested();
            }
            Keys.onDownPressed: function(event: KeyEvent) {
                if (!header.canFocusConversationList) { event.accepted = false; return; }
                header.focusConversationListRequested();
                event.accepted = true;
            }
            onActiveFocusChanged: if (searchInput.activeFocus && ZaloClient.hiddenChats.hiddenUnread) ZaloClient.hiddenChats.dismissUnread()
            Keys.onEscapePressed: { InputMethodControl.reset(); header.closeRequested(); }
        }

        ZIconButton {
            id: notificationsButton
            objectName: "sidebarNotificationsButton"
            iconName: "bell"
            iconSize: 20
            tooltip: I18n.t("Thông báo", "Notifications")
            tooltipDelay: 0
            pressTint: false
            hoverScale: 1.08
            fadeDuration: 140
            onClicked: header.notificationsRequested()
            Rectangle {
                id: notificationsUnseenDot
                objectName: "sidebarNotificationsUnseenDot"
                visible: ZaloClient.notificationCenter.unseenCount > 0
                anchors.top: notificationsButton.top
                anchors.right: notificationsButton.right
                anchors.topMargin: Theme.dp4
                anchors.rightMargin: Theme.dp4
                width: Theme.dp8
                height: Theme.dp8
                radius: width / 2
                color: Theme.badgeRed
            }
        }

        ZIconButton {
            id: addFriendButton
            objectName: "sidebarAddFriendButton"
            readonly property bool friendMenuOpened: friendMenuLazy.opened
            function openFriendMenu(): void {
                friendMenuLazy.open();
            }
            iconName: "plus"
            iconSize: 20
            tooltip: addFriendButton.friendMenuOpened ? "" : I18n.t("Thêm bạn hoặc nhóm", "Add friend or group")
            tooltipDelay: 0
            pressTint: false
            hoverScale: 1.08
            fadeDuration: 140
            Accessible.name: I18n.t("Thêm bạn hoặc nhóm", "Add friend or group")
            onHoveredChanged: if (addFriendButton.hovered) addFriendButton.openFriendMenu()
            onClicked: addFriendButton.openFriendMenu()

            LazyPopup {
                id: friendMenuLazy
                destroyOnClose: true
                ZHoverMenu {
                    id: friendMenu
                    triggerHovered: addFriendButton.hovered
                    y: addFriendButton.height + Theme.dp4
                    x: addFriendButton.width - width
                    ZActionRows { owner: friendMenu; actions: ShellMenuModel { menu: ShellMenuModel.AddFriend } }
                }
            }
        }
    }
}
