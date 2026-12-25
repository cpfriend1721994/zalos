pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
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
    readonly property int buttonSize: compact ? Theme.dp(40) : Theme.dp(48)
    readonly property int iconSize: compact ? 22 : 24
    readonly property bool foldersShown: ZaloClient.settings.showLabelFolders && ZaloClient.labelRows.count > 0
    readonly property string folderStyle: ZaloClient.settings.labelFolderStyle
    readonly property string folderBadge: ZaloClient.settings.labelFolderBadge
    readonly property bool folderShowCount: ZaloClient.settings.labelFolderShowCount

    property ZPopupMenu labelMenuItem: null
    property ZPopupMenu accountMenuItem: null
    property ZPopupMenu snipMenuItem: null
    property ZPopupMenu bizMenuItem: null
    property ZConfirmDialog labelRemoveConfirmItem: null
    readonly property bool accountMenuOpened: root.accountMenuItem !== null && root.accountMenuItem.opened
    readonly property bool snipMenuOpened: root.snipMenuItem !== null && root.snipMenuItem.opened
    readonly property bool bizMenuOpened: root.bizMenuItem !== null && root.bizMenuItem.opened
    property bool accountMenuHovered: false
    property bool snipMenuHovered: false
    property bool bizMenuHovered: false

    function labelMenuPopup(): ZPopupMenu {
        if (!root.labelMenuItem) root.labelMenuItem = labelMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.labelMenuItem;
    }
    function accountMenuPopup(): ZPopupMenu {
        if (!root.accountMenuItem) root.accountMenuItem = accountMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.accountMenuItem;
    }
    function snipMenuPopup(): ZPopupMenu {
        if (!root.snipMenuItem) root.snipMenuItem = snipMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.snipMenuItem;
    }
    function bizMenuPopup(): ZPopupMenu {
        if (!root.bizMenuItem) root.bizMenuItem = bizMenuComponent.createObject(root, { parent: root }) as ZPopupMenu;
        return root.bizMenuItem;
    }
    function labelRemoveDialog(): ZConfirmDialog {
        if (!root.labelRemoveConfirmItem) root.labelRemoveConfirmItem = labelRemoveConfirmComponent.createObject(root) as ZConfirmDialog;
        return root.labelRemoveConfirmItem;
    }

    ZHoverCloseTimer {
        id: accountLeaveTimer
        triggerHovered: avatarMouse.containsMouse
        menuHovered: root.accountMenuHovered
        onCloseRequested: if (root.accountMenuItem) root.accountMenuItem.close()
    }
    ZHoverCloseTimer {
        id: snipLeaveTimer
        triggerHovered: snipButton.hovered
        menuHovered: root.snipMenuHovered
        onCloseRequested: if (root.snipMenuItem) root.snipMenuItem.close()
    }
    ZHoverCloseTimer {
        id: bizLeaveTimer
        triggerHovered: bizButton.hovered
        menuHovered: root.bizMenuHovered
        onCloseRequested: if (root.bizMenuItem) root.bizMenuItem.close()
    }

    component RailButton: Rectangle {
        id: btn
        property string icon: ""
        property string tip: ""
        property bool active: false
        property int badge: 0
        readonly property bool hovered: btnMouse.containsMouse
        signal clicked()

        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.compact ? Theme.dp(40) : Theme.dp(44)
        Layout.preferredHeight: root.compact ? Theme.dp(40) : Theme.dp(44)
        radius: width / 2
        color: "transparent"
        Accessible.role: Accessible.PageTab
        Accessible.name: btn.tip
        Accessible.checkable: true
        Accessible.checked: btn.active
        Accessible.focusable: true
        Accessible.onPressAction: btn.clicked()
        scale: btnMouse.pressed ? 0.93 : (btnMouse.containsMouse ? 1.05 : 1.0)
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }

        Rectangle {
            anchors.fill: parent
            radius: btn.radius
            color: btnMouse.pressed ? ThemeManager.railButtonPressedColor : ThemeManager.railButtonHoverColor
            opacity: btnMouse.containsMouse && !btn.active ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
        Rectangle {
            anchors.fill: parent
            radius: btn.radius
            color: btnMouse.containsMouse ? ThemeManager.railActiveHoverColor : ThemeManager.railActiveButtonColor
            opacity: btn.active ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        ZIcon {
            anchors.centerIn: parent
            name: btn.icon
            size: root.iconSize
            color: btn.active ? (ThemeManager.isDarkMode ? ThemeManager.railForegroundColor : ThemeManager.accentColor) : ThemeManager.railForegroundColor
            opacity: ThemeManager.isDarkMode && !btn.active && !btnMouse.containsMouse ? 0.75 : 1.0
        }

        ZBadge {
            count: btn.badge
            size: 20
            fontPixelSize: Theme.fontSmall
            scale: btn.badge > 0 ? 1.0 : 0.0
            Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
            anchors.top: btn.top
            anchors.right: btn.right
            anchors.topMargin: 2
            anchors.rightMargin: 2
            border.color: root.color
            border.width: 1.5
        }

        MouseArea {
            id: btnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.clicked()
        }

        ZLazyTip {
            host: btn
            shown: btnMouse.containsMouse && btn.tip !== ""
            openDelay: 400
            text: btn.tip
        }
    }

    component LabelFolder: Item {
        id: folder
        objectName: "labelFolderItem"
        required property LabelView row
        property bool active: false
        signal clicked()
        signal contextRequested(Item source)

        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.compact ? Theme.dp(40) : Theme.dp(44)
        Layout.preferredHeight: root.compact ? Theme.dp(40) : Theme.dp(44)

        Rectangle {
            visible: root.folderStyle === "squircle" && (folder.active || folderMouse.containsMouse)
            anchors.left: folder.left
            anchors.leftMargin: root.compact ? -Theme.dp(4) : -Theme.dp(8)
            anchors.verticalCenter: folder.verticalCenter
            width: Theme.dp(3)
            height: folder.active ? Theme.dp(20) : Theme.dp(10)
            radius: width / 2
            color: ThemeManager.railForegroundColor
            Behavior on height { NumberAnimation { duration: 120; easing.type: Easing.OutQuad } }
        }

        Rectangle {
            id: folderDisc
            anchors.centerIn: parent
            width: root.compact ? Theme.dp(40) : Theme.dp(44)
            height: width
            radius: root.folderStyle === "squircle" ? Theme.dp(12) : width / 2
            color: {
                if (root.folderStyle === "outline")
                    return folder.active ? ThemeManager.railSurfaceActiveTint : (folderMouse.containsMouse ? ThemeManager.railSurfaceTint : ThemeManager.railHoverClearColor);
                if (root.folderStyle === "glass")
                    return folder.active ? ThemeManager.railSurfaceActiveTint : (folderMouse.containsMouse ? ThemeManager.railSurfaceTint : ThemeManager.railHoverClearColor);
                if (root.folderStyle === "squircle") {
                    if (folder.active) return ThemeManager.isDarkMode ? folder.row.dotOnDark : folder.row.dotColor;
                    return folderMouse.containsMouse ? ThemeManager.railSurfaceActiveTint : ThemeManager.railSurfaceTint;
                }
                return ThemeManager.isDarkMode
                       ? (folder.active ? folder.row.dotFillStrong
                          : (folderMouse.containsMouse ? folder.row.dotFillSoft : folder.row.dotFillClear))
                       : (folderMouse.containsMouse ? folder.row.dotLighter : folder.row.dotColor);
            }
            border.color: {
                if (root.folderStyle === "outline")
                    return ThemeManager.railIsLight ? folder.row.dotColor : (ThemeManager.isDarkMode ? folder.row.dotOnDark : folder.row.dotOnRail);
                if (root.folderStyle === "glass")
                    return folder.active ? ThemeManager.railForegroundColor : ThemeManager.railSurfaceTint;
                return folder.active ? ThemeManager.railForegroundColor : (!ThemeManager.railIsLight ? "#59FFFFFF" : "#33000000");
            }
            border.width: {
                if (root.folderStyle === "outline") return folder.active ? Theme.dp(3) : Theme.dp(2);
                if (root.folderStyle === "glass") return folder.active ? 2 : 1;
                return folder.active ? 2 : (root.folderStyle === "classic" && !ThemeManager.isDarkMode ? 1 : 0);
            }
            Behavior on color { ColorAnimation { duration: 140 } }

            readonly property color fgColor: {
                if (root.folderStyle === "classic")
                    return ThemeManager.isDarkMode ? folder.row.dotOnDark : (folder.row.lightDot ? "#1F2937" : "#FFFFFF");
                if (root.folderStyle === "squircle")
                    return folder.active ? (folder.row.lightDot ? "#1F2937" : "#FFFFFF") : ThemeManager.railForegroundColor;
                if (root.folderStyle === "outline")
                    return ThemeManager.railIsLight ? folder.row.dotColor : (ThemeManager.isDarkMode ? folder.row.dotOnDark : ThemeManager.railForegroundColor);
                return ThemeManager.railForegroundColor;
            }

            ZText {
                visible: root.folderBadge === "initials"
                anchors.centerIn: parent
                width: folderDisc.width - 6
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: folder.row.initials
                color: folderDisc.fgColor
                font.pixelSize: Math.max(11, Math.floor(folderDisc.width * 0.34))
                font.weight: Font.Medium
            }

            ZIcon {
                visible: root.folderBadge !== "initials"
                anchors.centerIn: parent
                name: root.folderBadge === "folder" ? "folder" : "label"
                size: root.compact ? 18 : 20
                color: folderDisc.fgColor
            }
        }

        Rectangle {
            visible: root.folderStyle === "glass"
            anchors.right: folderDisc.right
            anchors.bottom: folderDisc.bottom
            width: Theme.dp(11)
            height: Theme.dp(11)
            radius: width / 2
            color: ThemeManager.isDarkMode ? folder.row.dotOnDark : folder.row.dotColor
            border.width: 1.5
            border.color: ThemeManager.railBackgroundColor
        }

        Rectangle {
            visible: root.folderShowCount && folder.row.count > 0
            anchors.top: folderDisc.top
            anchors.right: folderDisc.right
            anchors.topMargin: -Theme.dp(2)
            anchors.rightMargin: -Theme.dp(2)
            height: Theme.dp(16)
            width: Math.max(Theme.dp(16), folderCountText.implicitWidth + Theme.dp(8))
            radius: Theme.dp(8)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.railBackgroundColor
            border.width: 1

            ZText {
                id: folderCountText
                anchors.centerIn: parent
                text: folder.row.count > 99 ? "99+" : "" + folder.row.count
                font.pixelSize: Theme.fontMicro
                font.weight: Font.DemiBold
            }
        }

        MouseArea {
            id: folderMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onClicked: function(mouse: MouseEvent) {
                if (mouse.button === Qt.RightButton) folder.contextRequested(folder);
                else folder.clicked();
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.dp(20)
        anchors.bottomMargin: Theme.dp(12)
        spacing: Theme.dp(4)

        Item {
            id: accountAvatarBox
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.buttonSize
            Layout.preferredHeight: root.buttonSize
            Layout.bottomMargin: Theme.dp(16)

            ZAvatar {
                anchors.centerIn: parent
                size: root.compact ? 36 : 44
                avatarUrl: ZaloClient.currentUserAvatar
                name: ZaloClient.currentUserName
                isOnline: ZaloClient.isConnected && ZaloClient.showOnlineStatus
                showStatusDot: true
            }

            MouseArea {
                id: avatarMouse
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onClicked: {
                    if (root.clickOnlyMenus) root.accountMenuPopup().toggle();
                    else if (!root.accountMenuOpened) root.accountMenuPopup().open();
                }
                onContainsMouseChanged: {
                    if (root.clickOnlyMenus) return;
                    if (containsMouse) {
                        if (!root.accountMenuOpened) root.accountMenuPopup().open();
                    } else {
                        accountLeaveTimer.restart();
                    }
                }
            }
            ZLazyTip {
                host: accountAvatarBox
                shown: avatarMouse.containsMouse && !root.accountMenuOpened && ZaloClient.currentUserName !== ""
                openDelay: 400
                text: ZaloClient.currentUserName
            }
        }

        RailButton {
            icon: "chat"
            tip: I18n.t("Tin nhắn", "Messages")
            active: root.currentTab === "messages" && (!root.foldersShown || ZaloClient.conversationModel.labelFilter === 0)
                    && !(ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === ZaloClient.myCloudId)
            badge: ZaloClient.conversationModel.totalUnreadCount
            onClicked: {
                ZaloClient.openMessagesTab();
                if (root.foldersShown) ZaloClient.conversationModel.setLabelFilter(0);
            }
        }

        RailButton {
            icon: "my_docs"
            tip: I18n.t("Tài liệu của tôi", "My Documents")
            active: root.currentTab === "cloud" || (root.currentTab === "messages" && ZaloClient.currentConversationId !== "" && ZaloClient.currentConversationId === ZaloClient.myCloudId)
            onClicked: {
                ZaloClient.openMyCloud();
            }
        }

        RailButton {
            objectName: "contactsRailButton"
            icon: "contacts"
            tip: I18n.t("Danh bạ", "Contacts")
            active: root.currentTab === "contacts"
            badge: ZaloClient.friendRequests.unreadCount
            onClicked: {
                ZaloClient.setCurrentNavigationTab("contacts");
                if (ZaloClient.contactModel.activeCategory === "") {
                    ZaloClient.contactModel.setCategoryFilter("friends");
                }
            }
        }

        RailButton {
            id: snipButton
            icon: "screenshot"
            tip: I18n.t("Chụp màn hình", "Capture screenshot") + (ZaloClient.screenshotShortcut.count > 0 ? " (" + ZaloClient.screenshotShortcut.primary + ")" : "")
            active: root.snipMenuOpened
            onHoveredChanged: {
                if (root.clickOnlyMenus) return;
                if (hovered) {
                    if (!root.snipMenuOpened) root.snipMenuPopup().open();
                } else {
                    snipLeaveTimer.restart();
                }
            }
            onClicked: {
                if (root.clickOnlyMenus) root.snipMenuPopup().toggle();
                else if (!root.snipMenuOpened) root.snipMenuPopup().open();
            }
        }

        ZMenuDivider { color: ThemeManager.railDividerColor; visible: root.foldersShown; Layout.leftMargin: Theme.dp(10); Layout.rightMargin: Theme.dp(10); Layout.topMargin: Theme.dp(4); Layout.bottomMargin: Theme.dp(4) }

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
            T.ScrollBar.vertical: ZScrollBar {
                id: folderScroll
                policy: T.ScrollBar.AsNeeded
            }

            ColumnLayout {
                id: folderColumn
                y: 4
                width: folderFlick.contentWidth
                spacing: 4
                Repeater {
                    model: ZaloClient.labelRows.rows
                    LabelFolder {
                        id: labelFolderItem
                        required property LabelView modelData
                        row: modelData
                        active: ZaloClient.currentNavigationTab === "messages" && ZaloClient.conversationModel.labelFilter === modelData.id
                        onContextRequested: function(source: Item) { root.openLabelMenu(source, labelFolderItem.row); }
                        onClicked: {
                            const exit = ZaloClient.currentNavigationTab === "messages" && ZaloClient.conversationModel.labelFilter === modelData.id;
                            ZaloClient.setCurrentNavigationTab("messages");
                            ZaloClient.conversationModel.setLabelFilter(exit ? 0 : modelData.id);
                        }
                    }
                }
            }
        }

        Item { visible: !root.foldersShown; Layout.fillHeight: true }

        RailButton {
            visible: ZaloClient.settings.showKikiButton
            icon: "kiki"
            tip: I18n.t("Trợ lý Kiki", "Kiki Assistant")
            active: root.currentTab === "kiki"
            badge: 0
            onClicked: {
                ZaloClient.setCurrentNavigationTab("kiki");
            }
        }

        RailButton {
            id: bizButton
            visible: ZaloClient.settings.showBusinessButton
            icon: "biz_tools"
            tip: I18n.t("Công cụ zBusiness", "zBusiness Tools")
            active: root.bizMenuOpened
            onHoveredChanged: {
                if (root.clickOnlyMenus) return;
                if (hovered) {
                    if (!root.bizMenuOpened) root.bizMenuPopup().open();
                } else {
                    bizLeaveTimer.restart();
                }
            }
            onClicked: {
                if (root.clickOnlyMenus) root.bizMenuPopup().toggle();
                else if (!root.bizMenuOpened) root.bizMenuPopup().open();
            }
        }
    }

    property int labelMenuLabelId: 0
    property string labelMenuLabelName: ""
    property color labelMenuDotColor: "transparent"
    property real labelMenuTop: 0

    function openLabelMenu(source: Item, row: LabelView): void {
        root.labelMenuLabelId = row.id;
        root.labelMenuLabelName = row.text;
        root.labelMenuDotColor = row.dotColor;
        root.labelMenuTop = PopupPlacement.mapY(source, root, 0, 0);
        const menu = root.labelMenuPopup();
        if (!menu.opened) menu.open();
    }

    Component {
        id: labelMenuComponent
        ZPopupMenu {
            id: labelMenu
            objectName: "labelFolderMenu"
            x: root.width + Theme.dp(6)
            sideOffset: root.width + Theme.dp(6)
            y: Math.max(Theme.dp(12), Math.min(root.height - height - Theme.dp(12), root.labelMenuTop - Theme.dp(6)))

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp(10)
                    Layout.rightMargin: Theme.dp(10)
                    Layout.topMargin: Theme.dp(4)
                    Layout.bottomMargin: Theme.dp(4)
                    spacing: Theme.dp(8)

                    Rectangle {
                        Layout.preferredWidth: Theme.dp(12)
                        Layout.preferredHeight: Theme.dp(12)
                        radius: width / 2
                        color: root.labelMenuDotColor
                    }

                    ZText {
                        Layout.fillWidth: true
                        text: root.labelMenuLabelName
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                }

                ZMenuDivider {}

                ZMenuRow {
                    objectName: "labelMenuEdit"
                    icon: "edit"
                    label: I18n.t("Sửa", "Edit")
                    onTriggered: {
                        labelMenu.close();
                        ZaloClient.ui.setLabelMembers(root.labelMenuLabelId);
                    }
                }

                ZMenuRow {
                    objectName: "labelMenuMarkRead"
                    icon: "check"
                    label: I18n.t("Đánh dấu đã đọc", "Mark as read")
                    onTriggered: {
                        labelMenu.close();
                        ZaloClient.markLabelConversationsRead(root.labelMenuLabelId);
                    }
                }

                ZMenuRow {
                    objectName: "labelMenuRemove"
                    icon: "trash"
                    danger: true
                    label: I18n.t("Xóa thẻ", "Remove label")
                    onTriggered: {
                        labelMenu.close();
                        root.labelRemoveDialog().open();
                    }
                }
            }
        }
    }

    Component {
        id: labelRemoveConfirmComponent
        ZConfirmDialog {
            id: labelRemoveConfirm
            objectName: "labelRemoveConfirm"
            maxWidth: 340
            danger: true
            title: I18n.t("Xóa thẻ phân loại?", "Remove label?")
            message: I18n.t("Thẻ “%1” sẽ bị gỡ khỏi mọi hội thoại trên tất cả thiết bị.",
                            "“%1” is removed from every conversation on all devices.").arg(root.labelMenuLabelName)
            okText: I18n.t("Xóa", "Remove")
            onAccepted: ZaloClient.labels.remove(root.labelMenuLabelId)
        }
    }

    Component {
        id: accountMenuComponent
        ZPopupMenu {
            id: accountMenu
            objectName: "accountMenu"
            x: root.width + Theme.dp(6)
            sideOffset: root.width + Theme.dp(6)
            y: Theme.dp(12)

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    id: accountMenuHover
                    onHoveredChanged: {
                        root.accountMenuHovered = accountMenuHover.hovered;
                        if (!accountMenuHover.hovered && !root.clickOnlyMenus) accountLeaveTimer.restart();
                    }
                }

                    Rectangle {
                        id: accountHeader
                        objectName: "accountMenuHeader"
                        Layout.fillWidth: true
                        Layout.preferredHeight: Theme.dp(60)
                        implicitWidth: Math.ceil(accountHeaderRow.implicitWidth) + Theme.dp(20)
                        radius: Theme.radiusSmall
                        color: accountHeaderMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                        Accessible.role: Accessible.Button
                        Accessible.name: I18n.t("Hồ sơ của bạn", "Profile")
                        Accessible.onPressAction: { accountMenu.close(); ZaloClient.openUserProfile(); }

                        RowLayout {
                            id: accountHeaderRow
                            anchors.fill: parent
                            anchors.leftMargin: Theme.dp(10)
                            anchors.rightMargin: Theme.dp(10)
                            spacing: Theme.dp(10)

                            ZAvatar {
                                size: 40
                                avatarUrl: ZaloClient.currentUserAvatar
                                name: ZaloClient.currentUserName
                                isOnline: ZaloClient.isConnected
                                showStatusDot: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                ZText {
                                    Layout.fillWidth: true
                                    text: ZaloClient.currentUserName !== "" ? ZaloClient.currentUserName
                                                                                : I18n.t("Tài khoản Zalo", "Zalo account")
                                    elide: Text.ElideRight
                                    font.pixelSize: Theme.fontSubtitle
                                    font.weight: Font.DemiBold
                                }
                                ZText {
                                    Layout.fillWidth: true
                                    text: ZaloClient.currentUserPhone !== "" ? ZaloClient.currentUserPhone
                                                                                 : I18n.t("Xem hồ sơ", "View profile")
                                    elide: Text.ElideRight
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                            }
                        }

                        MouseArea {
                            id: accountHeaderMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: { accountMenu.close(); ZaloClient.openUserProfile(); }
                        }
                    }

                    ZMenuDivider {}

                    ZMenuRow {
                        icon: "user"
                        label: I18n.t("Hồ sơ của bạn", "Profile")
                        onTriggered: { accountMenu.close(); ZaloClient.openUserProfile(); }
                    }
                    ZMenuRow {
                        icon: "settings"
                        label: I18n.t("Cài đặt", "Settings")
                        onTriggered: { accountMenu.close(); ZaloClient.openSettings("general"); }
                    }
                    ZMenuRow {
                        icon: "help"
                        label: I18n.t("Hỗ trợ", "Help")
                        onTriggered: { accountMenu.close(); ZaloClient.openExternalUrl("https://help.zalo.me/"); }
                    }
                    ZMenuRow {
                        objectName: "accountMenuShortcuts"
                        icon: "keyboard"
                        label: I18n.t("Phím tắt", "Keyboard shortcuts")
                        onTriggered: { accountMenu.close(); root.shortcutsRequested(); }
                    }


                    ZMenuRow {
                        objectName: "accountMenuLogout"
                        icon: "logout"
                        label: I18n.t("Đăng xuất", "Log out")
                        danger: true
                        onTriggered: { accountMenu.close(); root.logoutRequested(); }
                    }
            }
        }
    }

    Component {
        id: snipMenuComponent
        ZPopupMenu {
            id: snipMenu
            objectName: "snipMenu"
            x: root.width + Theme.dp(6)
            sideOffset: root.width + Theme.dp(6)
            y: Math.min(root.height - height - Theme.dp(12), Math.max(Theme.dp(12), snipButton.y))

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    id: snipMenuHover
                    onHoveredChanged: {
                        root.snipMenuHovered = snipMenuHover.hovered;
                        if (!snipMenuHover.hovered && !root.clickOnlyMenus) snipLeaveTimer.restart();
                    }
                }

                    ZMenuRow {
                        icon: "screenshot"
                        label: I18n.t("Chụp cửa sổ Zalos", "Capture Zalos window")
                        shortcut: ZaloClient.shortcuts.primaryText("app.screenshotWindow")
                        onTriggered: {
                            snipMenu.close();
                            ZaloClient.screenshot.captureZalosWindow();
                        }
                    }

                    ZMenuRow {
                        icon: "chat"
                        enabled: ZaloClient.currentNavigationTab === "messages" && ZaloClient.currentConversationId !== ""
                        label: I18n.t("Chụp khung trò chuyện", "Capture chat area")
                        onTriggered: {
                            snipMenu.close();
                            ZaloClient.screenshot.captureChatArea();
                        }
                    }

                    ZMenuRow {
                        icon: "crop"
                        label: I18n.t("Chụp màn hình kèm Zalos", "Capture screen with Zalos")
                        onTriggered: {
                            snipMenu.close();
                            ZaloClient.screenshot.captureRegion(false);
                        }
                    }

                    ZMenuRow {
                        icon: "crop"
                        label: I18n.t("Chụp màn hình ẩn Zalos", "Capture screen hiding Zalos")
                        onTriggered: {
                            snipMenu.close();
                            ZaloClient.screenshot.captureRegion(true);
                        }
                    }

                    ZMenuDivider {}

                    ZMenuRow {
                        objectName: "snipDelayRow"
                        icon: "timer"
                        label: ZaloClient.screenshot.captureDelaySeconds === 3
                               ? I18n.t("Độ trễ: 3 giây", "Delay: 3 seconds")
                               : (ZaloClient.screenshot.captureDelaySeconds === 5
                                  ? I18n.t("Độ trễ: 5 giây", "Delay: 5 seconds")
                                  : I18n.t("Độ trễ: chụp ngay", "Delay: immediately"))
                        onTriggered: ZaloClient.screenshot.captureDelaySeconds = ZaloClient.screenshot.captureDelaySeconds === 0
                                     ? 3
                                     : (ZaloClient.screenshot.captureDelaySeconds === 3 ? 5 : 0)
                    }
            }
        }
    }

    Component {
        id: bizMenuComponent
        ZPopupMenu {
            id: bizMenu
            objectName: "bizMenu"
            x: root.width + Theme.dp(6)
            sideOffset: root.width + Theme.dp(6)
            y: Math.min(root.height - height - Theme.dp(12), Math.max(Theme.dp(12), bizButton.y - height / 2))

            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                HoverHandler {
                    id: bizMenuHover
                    onHoveredChanged: {
                        root.bizMenuHovered = bizMenuHover.hovered;
                        if (!bizMenuHover.hovered && !root.clickOnlyMenus) bizLeaveTimer.restart();
                    }
                }

                    ZMenuHeader {
                        text: I18n.t("Công cụ zBusiness", "zBusiness Tools")
                    }

                    ZMenuDivider {}

                    ZMenuRow {
                        icon: "biz_tools"
                        label: I18n.t("Hồ sơ & Công cụ kinh doanh", "Business Profile & Tools")
                        onTriggered: {
                            bizMenu.close();
                            ZaloClient.business.open();
                        }
                    }

                    ZMenuRow {
                        icon: "catalog"
                        label: I18n.t("Danh mục sản phẩm", "Product Catalog")
                        onTriggered: {
                            bizMenu.close();
                            ZaloClient.business.openCatalog();
                        }
                    }

                    ZMenuRow {
                        icon: "autoreply"
                        label: I18n.t("Trả lời tự động", "Auto reply")
                        onTriggered: {
                            bizMenu.close();
                            ZaloClient.business.openAutoReply();
                        }
                    }

                    ZMenuRow {
                        icon: "briefcase"
                        label: I18n.t("Quản lý gói zBusiness", "Manage zBusiness Package")
                        onTriggered: {
                            bizMenu.close();
                            ZaloClient.business.openPackage();
                        }
                    }
            }
        }
    }
}
