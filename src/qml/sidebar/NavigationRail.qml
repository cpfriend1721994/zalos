pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root

    signal shortcutsRequested()
    signal logoutRequested()
    color: ThemeManager.railBackgroundColor

    readonly property string currentTab: ZaloClient.currentNavigationTab
    readonly property bool compact: width < Theme.railWidth
    property bool portraitWindow: false
    readonly property bool clickOnlyMenus: root.compact || root.portraitWindow
    readonly property int buttonSize: compact ? Theme.dp40 : Theme.dp48
    readonly property int iconSize: compact ? 22 : 24
    readonly property bool foldersShown: ZaloClient.settings.showLabelFolders && ZaloClient.labelRows.count > 0
    readonly property string folderStyle: ZaloClient.settings.labelFolderStyle
    readonly property string folderBadge: ZaloClient.settings.labelFolderBadge
    readonly property bool folderShowCount: ZaloClient.settings.labelFolderShowCount

    function accountMenuPopup(): ZPopupMenu { return accountMenuLazy.ensure() as ZPopupMenu; }
    function hoverMenu(menu: LazyPopup, hovered: bool): void {
        if (hovered && !root.clickOnlyMenus) menu.open();
    }
    function pressMenu(menu: LazyPopup): void {
        const popup = menu.ensure() as ZPopupMenu;
        if (root.clickOnlyMenus) popup.toggle();
        else popup.open();
    }

    component RailMenu: ZHoverMenu {
        closeOnLeave: !root.clickOnlyMenus
        x: root.width + Theme.dp6
        sideOffset: root.width + Theme.dp6
    }

    component RailButton: ZIconButton {
        id: btn
        property bool active: false

        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.compact ? Theme.dp40 : Theme.dp44
        Layout.preferredHeight: root.compact ? Theme.dp40 : Theme.dp44
        activeFocusOnTab: false
        iconSize: root.iconSize
        iconColor: btn.active ? (ThemeManager.isDarkMode ? ThemeManager.railForegroundColor : ThemeManager.accentColor)
                              : (btn.hovered ? ThemeManager.railForegroundColor : ThemeManager.railIdleIconColor)
        hoverColor: btn.pressed ? ThemeManager.railButtonPressedColor : ThemeManager.railButtonHoverColor
        hoverMuted: btn.active
        mutedColor: btn.hovered ? ThemeManager.railActiveHoverColor : ThemeManager.railActiveButtonColor
        fadeDuration: 140
        hoverScale: 1.05
        pressedScale: 0.93
        tooltipDelay: 400
        Accessible.role: Accessible.PageTab
        Accessible.checkable: true
        Accessible.checked: btn.active
    }

    component RailBadge: ZBadge {
        id: railBadge
        required property Item button
        visible: railBadge.count > 0
        x: railBadge.button.width - railBadge.width - 2
        y: 2
        size: 20
        fontPixelSize: Theme.fontCaption
        scale: railBadge.count > 0 ? 1.0 : 0.0
        Behavior on scale { NumberAnimation { duration: 180 * Theme.motion; easing.type: Easing.OutBack } }
        borderColor: root.color
        borderWidth: 1.5
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.dp20
        anchors.bottomMargin: Theme.dp12
        spacing: Theme.dp4

        Item {
            id: accountAvatarBox
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.buttonSize
            Layout.preferredHeight: root.buttonSize
            Layout.bottomMargin: Theme.dp16

            ZAvatar {
                objectName: "railAvatar"
                anchors.centerIn: parent
                size: root.compact ? 36 : 44
                avatarUrl: ZaloClient.currentUserAvatar
                name: ZaloClient.currentUserName
                colorKey: ZaloClient.myUid
                isOnline: ZaloClient.isConnected && ZaloClient.serverSettings.showOnlineStatus
                showStatusDot: true
                showOfflineDot: true
            }

            MouseArea {
                id: avatarMouse
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onClicked: root.pressMenu(accountMenuLazy)
                onContainsMouseChanged: root.hoverMenu(accountMenuLazy, avatarMouse.containsMouse)
            }
            ZLazyTip {
                host: accountAvatarBox
                shown: avatarMouse.containsMouse && !accountMenuLazy.opened && ZaloClient.currentUserName !== ""
                openDelay: 400
                text: ZaloClient.currentUserName
            }
        }

        RailButton {
            id: messagesButton
            iconName: "chat"
            tooltip: I18n.t("Tin nhắn", "Messages")
            active: root.currentTab === "messages" && (!root.foldersShown || ZaloClient.conversationModel.labelFilter === 0)
                    && !(ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === ZaloClient.myCloudId)
            onClicked: {
                ZaloClient.openMessagesTab();
                if (root.foldersShown) ZaloClient.conversationModel.setLabelFilter(0);
            }
            RailBadge { button: messagesButton; count: ZaloClient.conversationModel.totalUnreadCount }
        }

        RailButton {
            iconName: "my_docs"
            tooltip: I18n.t("Tài liệu của tôi", "My Documents")
            active: root.currentTab === "cloud" || (root.currentTab === "messages" && ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === ZaloClient.myCloudId)
            onClicked: ZaloClient.openMyCloud()
        }

        RailButton {
            id: contactsButton
            objectName: "contactsRailButton"
            iconName: "contacts"
            tooltip: I18n.t("Danh bạ", "Contacts")
            active: root.currentTab === "contacts"
            onClicked: {
                ZaloClient.setCurrentNavigationTab("contacts");
                if (ZaloClient.contactModel.activeCategory === "") {
                    ZaloClient.contactModel.setCategoryFilter("friends");
                }
            }
            RailBadge { button: contactsButton; count: ZaloClient.friendRequests.unreadCount }
        }

        RailButton {
            id: snipButton
            iconName: "screenshot"
            tooltip: I18n.t("Chụp màn hình", "Capture screenshot") + (ZaloClient.screenshotShortcut.count > 0 ? " (" + ZaloClient.screenshotShortcut.primary + ")" : "")
            active: snipMenuLazy.opened
            onHoveredChanged: root.hoverMenu(snipMenuLazy, snipButton.hovered)
            onClicked: root.pressMenu(snipMenuLazy)
        }

        ZMenuDivider { color: ThemeManager.railDividerColor; visible: root.foldersShown; Layout.leftMargin: Theme.dp10; Layout.rightMargin: Theme.dp10; Layout.topMargin: Theme.dp4; Layout.bottomMargin: Theme.dp4 }

        Flickable {
            id: folderFlick
            visible: root.foldersShown
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: folderColumn.implicitHeight + 8
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickDeceleration: 6000
            maximumFlickVelocity: 2500
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }

            ColumnLayout {
                id: folderColumn
                y: 4
                width: folderFlick.contentWidth
                spacing: 4
                Repeater {
                    model: root.foldersShown ? ZaloClient.labelRows.rows : null
                    LabelFolderItem {
                        id: labelFolderItem
                        objectName: "labelFolderItem"
                        required property LabelView modelData
                        Layout.alignment: Qt.AlignHCenter
                        size: root.compact ? 40 : 44
                        style: root.folderStyle
                        badge: root.folderBadge
                        dotColor: labelFolderItem.modelData.dotColor
                        initials: labelFolderItem.modelData.initials
                        count: root.folderShowCount ? labelFolderItem.modelData.count : 0
                        active: ZaloClient.currentNavigationTab === "messages" && ZaloClient.conversationModel.labelFilter === labelFolderItem.modelData.id
                        onMenuRequested: root.openLabelMenu(labelFolderItem, labelFolderItem.modelData.id)
                        onClicked: {
                            const next = labelFolderItem.active ? 0 : labelFolderItem.modelData.id;
                            ZaloClient.setCurrentNavigationTab("messages");
                            ZaloClient.conversationModel.setLabelFilter(next);
                        }
                    }
                }
            }
        }

        Item { visible: !root.foldersShown; Layout.fillHeight: true }

        RailButton {
            visible: ZaloClient.settings.showKikiButton
            iconName: "kiki"
            tooltip: I18n.t("Trợ lý Kiki", "Kiki Assistant")
            active: root.currentTab === "kiki"
            onClicked: ZaloClient.setCurrentNavigationTab("kiki")
        }

        RailButton {
            id: bizButton
            visible: ZaloClient.settings.showBusinessButton
            iconName: "biz_tools"
            tooltip: I18n.t("Công cụ zBusiness", "zBusiness Tools")
            active: bizMenuLazy.opened
            onHoveredChanged: root.hoverMenu(bizMenuLazy, bizButton.hovered)
            onClicked: root.pressMenu(bizMenuLazy)
        }
    }

    property int labelMenuLabelId: 0
    property real labelMenuTop: 0

    function openLabelMenu(source: Item, labelId: int): void {
        root.labelMenuLabelId = labelId;
        root.labelMenuTop = PopupPlacement.mapY(source, root, 0, 0);
        if (!labelMenuLazy.opened) labelMenuLazy.open();
    }

    LazyPopup {
        id: labelMenuLazy
        destroyOnClose: true
        RailMenu {
            id: labelMenu
            objectName: "labelFolderMenu"
            closeOnLeave: false
            y: Math.max(Theme.dp12, Math.min(root.height - height - Theme.dp12, root.labelMenuTop - Theme.dp6))
            ZActionRows {
                owner: labelMenu
                actions: ShellMenuModel { menu: ShellMenuModel.LabelFolder; labelId: root.labelMenuLabelId }
            }
        }
    }

    LazyPopup {
        id: accountMenuLazy
        destroyOnClose: true
        RailMenu {
            id: accountMenu
            objectName: "accountMenu"
            triggerHovered: avatarMouse.containsMouse
            y: Theme.dp12

            ZMenuRow {
                id: accountProfileRow
                objectName: "accountMenuProfile"
                icon: "user"
                strong: true
                label: ZaloClient.currentUserName !== "" ? ZaloClient.currentUserName : I18n.t("Hồ sơ của bạn", "Profile")
                onTriggered: ZaloClient.viewProfile(ZaloClient.myUid)

                ZAvatar {
                    objectName: "accountMenuAvatar"
                    anchors.verticalCenter: accountProfileRow.verticalCenter
                    x: Theme.dp8
                    size: 20
                    avatarUrl: ZaloClient.currentUserAvatar
                    name: ZaloClient.currentUserName
                    colorKey: ZaloClient.myUid
                }
            }
            ZMenuDivider { objectName: "accountMenuDivider" }
            ZActionRows {
                owner: accountMenu
                actions: ShellMenuModel {
                    menu: ShellMenuModel.Account
                    onShortcutsRequested: root.shortcutsRequested()
                    onLogoutRequested: root.logoutRequested()
                }
            }
        }
    }

    LazyPopup {
        id: snipMenuLazy
        destroyOnClose: true
        RailMenu {
            id: snipMenu
            objectName: "snipMenu"
            triggerHovered: snipButton.hovered
            y: Math.min(root.height - height - Theme.dp12, Math.max(Theme.dp12, snipButton.y))
            ZActionRows { owner: snipMenu; actions: ShellMenuModel { menu: ShellMenuModel.Screenshot } }
        }
    }

    LazyPopup {
        id: bizMenuLazy
        destroyOnClose: true
        RailMenu {
            id: bizMenu
            objectName: "bizMenu"
            triggerHovered: bizButton.hovered
            y: Math.min(root.height - height - Theme.dp12, Math.max(Theme.dp12, bizButton.y - height / 2))
            ZActionRows { owner: bizMenu; actions: ShellMenuModel { menu: ShellMenuModel.Business } }
        }
    }
}
