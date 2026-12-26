pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: header

    required property bool canFocusConversationList
    signal queryChanged(string text, string preedit, int cursorPos)
    signal cancelPendingHitRequested()
    signal openFirstPersonHitRequested()
    signal focusConversationListRequested()
    signal notificationsRequested()

    implicitHeight: Theme.dp(56)
    color: ThemeManager.hoverClearColor

    function clearSearch(): void {
        searchInput.text = "";
    }
    function focusSearch(): void {
        searchInput.forceActiveFocus();
        searchInput.selectAll();
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(4)

        ZSearchField {
            id: searchInput
            objectName: "sidebarSearchInput"
            boxObjectName: "sidebarSearchBox"
            focusOnBoxPress: true
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(36)
            cornerRadius: Theme.dp(8)
            fillColor: ThemeManager.pinnedColor
            focusFillColor: ThemeManager.surfaceColor
            idleBorderColor: "transparent"
            iconSize: 16
            iconGap: Theme.dp(6)
            font.pixelSize: Theme.fontBody
            placeholderText: I18n.t("Tìm kiếm", "Search")
            placeholderTextColor: ThemeManager.secondaryTextColor
            placeholderOnFocus: false
            debounceInterval: 0
            clearable: true
            clearObjectName: "sidebarSearchClear"
            clearSize: Theme.dp(20)
            clearInset: Theme.dp(10)
            clearGap: Theme.dp(6)
            clearIconColor: ThemeManager.secondaryTextColor
            refocusOnClear: false
            resetInputMethodOnClear: true
            onCleared: searchInput.focus = false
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
            Keys.onEscapePressed: { InputMethodControl.reset(); searchInput.text = ""; searchInput.focus = false; }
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
                anchors.topMargin: Theme.dp(4)
                anchors.rightMargin: Theme.dp(4)
                width: Theme.dp(8)
                height: Theme.dp(8)
                radius: width / 2
                color: Theme.badgeRed
            }
        }

        Rectangle {
            id: addFriendButton
            Layout.preferredWidth: Theme.dp(32)
            Layout.preferredHeight: Theme.dp(32)
            radius: width / 2
            color: addFriendMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
            Behavior on color { ColorAnimation { duration: 140 } }
            scale: addFriendMouse.pressed ? 0.92 : (addFriendMouse.containsMouse ? 1.08 : 1.0)
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }

            ZIcon {
                anchors.centerIn: parent
                name: "plus"
                size: 20
                color: ThemeManager.textColor
            }

            MouseArea {
                id: addFriendMouse
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onContainsMouseChanged: if (containsMouse) friendMenu.open()
                onClicked: friendMenu.open()
                ZLazyTip {
                    host: addFriendMouse
                    shown: addFriendMouse.containsMouse && !friendMenu.opened
                    text: I18n.t("Thêm bạn hoặc nhóm", "Add friend or group")
                }
            }

            ZHoverMenu {
                id: friendMenu
                triggerHovered: addFriendMouse.containsMouse
                y: addFriendButton.height + Theme.dp(4)
                x: addFriendButton.width - width
                ZMenuRow {
                    icon: "user_add"
                    label: I18n.t("Tìm & thêm bạn", "Find & add friend")
                    onTriggered: { friendMenu.close(); ZaloClient.ui.openAddFriend(); }
                }
                ZMenuRow {
                    icon: "group_add"
                    label: I18n.t("Tạo nhóm", "Create group")
                    onTriggered: { friendMenu.close(); ZaloClient.ui.openCreateGroup(); }
                }
                ZMenuRow {
                    icon: "link"
                    label: I18n.t("Vào nhóm qua link", "Join group via link")
                    onTriggered: { friendMenu.close(); ZaloClient.groupAdmin.openJoin(""); }
                }
            }
        }
    }
}
