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
    readonly property int buttonSize: compact ? Theme.dp(40) : Theme.dp(48)
    readonly property int iconSize: compact ? 22 : 24
    readonly property bool foldersShown: ZaloClient.showLabelFolders && ZaloClient.labels.labels.length > 0

    component RailButton: Rectangle {
        id: btn
        property string icon: ""
        property string tip: ""
        property bool active: false
        property int badge: 0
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
            color: Qt.rgba(1, 1, 1, ThemeManager.isDarkMode ? 0.10 : 0.20)
            opacity: btnMouse.containsMouse && !btn.active ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }
        Rectangle {
            anchors.fill: parent
            radius: btn.radius
            color: ThemeManager.isDarkMode ? Qt.rgba(Theme.zaloBlue.r, Theme.zaloBlue.g, Theme.zaloBlue.b, 0.26) : "#F2FFFFFF"
            opacity: btn.active ? 1 : 0
            visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: 140 } }
        }

        ZIcon {
            anchors.centerIn: parent
            name: btn.icon
            size: root.iconSize
            color: btn.active ? (ThemeManager.isDarkMode ? "#FFFFFF" : Theme.zaloBlue) : "#FFFFFF"
            opacity: ThemeManager.isDarkMode && !btn.active && !btnMouse.containsMouse ? 0.75 : 1.0
        }

        Rectangle {
            visible: btn.badge > 0
            scale: btn.badge > 0 ? 1.0 : 0.0
            Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: 2
            anchors.rightMargin: 2
            height: Theme.dp(20)
            width: Math.max(Theme.dp(20), badgeText.implicitWidth + Theme.dp(10))
            radius: Theme.dp(10)
            color: Theme.badgeRed
            border.color: root.color
            border.width: 1.5

            Text {
                textFormat: Text.PlainText
                id: badgeText
                anchors.centerIn: parent
                text: btn.badge > 99 ? "99+" : btn.badge
                color: "#FFFFFF"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                font.weight: Font.DemiBold
            }
        }

        MouseArea {
            id: btnMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.clicked()
        }

        ZTip {
            shown: btnMouse.containsMouse && btn.tip.length > 0
            openDelay: 400
            text: btn.tip
        }
    }

    component LabelFolder: Item {
        id: folder
        property int labelId: 0
        property string labelName: ""
        property color dot: "transparent"
        property bool active: false
        signal clicked()

        readonly property bool lightDot: (0.299 * folder.dot.r + 0.587 * folder.dot.g + 0.114 * folder.dot.b) > 0.62

        function initials(text: string): string {
            var t = (text || "").trim();
            if (typeof t.normalize === "function") t = t.normalize("NFC");
            if (t.length === 0) return "#";
            var words = t.split(/\s+/);
            if (words.length === 1) {
                return Array.from(words[0]).slice(0, 2).join("").toUpperCase();
            }
            var first = Array.from(words[0])[0] || "";
            var last = Array.from(words[words.length - 1])[0] || "";
            return (first + last).toUpperCase();
        }

        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: root.compact ? Theme.dp(40) : Theme.dp(44)
        Layout.preferredHeight: root.compact ? Theme.dp(40) : Theme.dp(44)

        Rectangle {
            id: folderDisc
            anchors.centerIn: parent
            width: root.compact ? Theme.dp(40) : Theme.dp(44)
            height: width
            radius: width / 2
            color: ThemeManager.isDarkMode
                   ? (folder.active ? Qt.rgba(folder.dot.r, folder.dot.g, folder.dot.b, 0.42)
                      : (folderMouse.containsMouse ? Qt.rgba(folder.dot.r, folder.dot.g, folder.dot.b, 0.28)
                                                   : Qt.rgba(folder.dot.r, folder.dot.g, folder.dot.b, 0)))
                   : (folderMouse.containsMouse ? Qt.lighter(folder.dot, 1.12) : folder.dot)
            border.color: folder.active ? "#FFFFFF" : (!ThemeManager.isDarkMode ? Qt.rgba(1, 1, 1, 0.35) : "transparent")
            border.width: folder.active ? 2 : (!ThemeManager.isDarkMode ? 1 : 0)
            Behavior on color { ColorAnimation { duration: 140 } }

            Text {
                anchors.centerIn: parent
                width: folderDisc.width - 6
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: folder.initials(folder.labelName)
                textFormat: Text.PlainText
                color: ThemeManager.isDarkMode ? folder.dot : (folder.lightDot ? "#1F2937" : "#FFFFFF")
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(11, Math.floor(folderDisc.width * 0.34))
                font.weight: Font.Medium
            }
        }

        MouseArea {
            id: folderMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: folder.clicked()
        }

        ZTip {
            shown: folderMouse.containsMouse
            openDelay: 400
            text: folder.labelName
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: Theme.dp(20)
        anchors.bottomMargin: Theme.dp(12)
        spacing: Theme.dp(4)

        Item {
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
                onClicked: accountMenu.toggle()
            }
            ZTip {
                shown: avatarMouse.containsMouse && !accountMenu.opened && ZaloClient.currentUserName.length > 0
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
            icon: "contacts"
            tip: I18n.t("Danh bạ", "Contacts")
            active: root.currentTab === "contacts"
            onClicked: {
                ZaloClient.setCurrentNavigationTab("contacts");
                ZaloClient.contactModel.setCategoryFilter("friends");
            }
        }

        RailButton {
            id: snipButton
            icon: "screenshot"
            tip: I18n.t("Chụp màn hình", "Capture screenshot") + (ZaloClient.shortcuts.keySequences("app.screenshot").length > 0 ? " (" + ZaloClient.shortcuts.keySequences("app.screenshot")[0] + ")" : "")
            active: snipMenu.opened
            onClicked: snipMenu.toggle()
        }

        ZMenuDivider { visible: root.foldersShown; Layout.leftMargin: Theme.dp(10); Layout.rightMargin: Theme.dp(10); Layout.topMargin: Theme.dp(4); Layout.bottomMargin: Theme.dp(4) }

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
                width: parent.width
                spacing: 4
                Repeater {
                    model: ZaloClient.labels.labels
                    LabelFolder {
                        required property var modelData
                        labelId: modelData.id
                        labelName: modelData.text
                        dot: modelData.color
                        active: ZaloClient.currentNavigationTab === "messages" && ZaloClient.conversationModel.labelFilter === labelId
                        onClicked: {
                            ZaloClient.setCurrentNavigationTab("messages");
                            ZaloClient.conversationModel.setLabelFilter(labelId);
                        }
                    }
                }
            }
        }

        Item { visible: !root.foldersShown; Layout.fillHeight: true }

        RailButton {
            visible: ZaloClient.showKikiButton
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
            visible: ZaloClient.showBusinessButton
            icon: "biz_tools"
            tip: I18n.t("Công cụ zBusiness", "zBusiness Tools")
            active: bizMenu.opened
            onClicked: bizMenu.toggle()
        }
    }

    ZPopupMenu {
        id: accountMenu
        objectName: "accountMenu"
        x: root.width + Theme.dp(6)
        y: Theme.dp(12)

        contentItem: ColumnLayout {
            spacing: Theme.dp(2)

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

                            Text {
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                text: ZaloClient.currentUserName.length > 0 ? ZaloClient.currentUserName
                                                                            : I18n.t("Tài khoản Zalo", "Zalo account")
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSubtitle
                                font.weight: Font.DemiBold
                                color: ThemeManager.textColor
                            }
                            Text {
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                text: ZaloClient.currentUserPhone.length > 0 ? ZaloClient.currentUserPhone
                                                                             : I18n.t("Xem hồ sơ", "View profile")
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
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
                    icon: "info"
                    label: I18n.t("Phím tắt", "Keyboard shortcuts")
                    onTriggered: { accountMenu.close(); root.shortcutsRequested(); }
                }

                ZMenuDivider {}

                ZMenuRow {
                    objectName: "accountMenuLogout"
                    icon: "logout"
                    label: I18n.t("Đăng xuất", "Log out")
                    danger: true
                    onTriggered: { accountMenu.close(); root.logoutRequested(); }
                }
        }
    }

    ZPopupMenu {
        id: snipMenu
        objectName: "snipMenu"
        x: root.width + Theme.dp(6)
        y: Math.min(root.height - height - Theme.dp(12), Math.max(Theme.dp(12), snipButton.y))

        contentItem: ColumnLayout {
            spacing: Theme.dp(2)

                ZMenuHeader {
                    text: I18n.t("Chụp màn hình", "Capture Screenshot")
                }

                ZMenuDivider {}

                ZMenuRow {
                    icon: "snip"
                    label: I18n.t("Chụp kèm cửa sổ Zalo", "Capture with Zalo window")
                    onTriggered: {
                        snipMenu.close();
                        ZaloClient.requestScreenshot(false);
                    }
                }

                ZMenuRow {
                    icon: "snip"
                    label: I18n.t("Chụp không kèm Zalo (ẩn app)", "Capture without Zalo (hide app)")
                    onTriggered: {
                        snipMenu.close();
                        ZaloClient.requestScreenshot(true);
                    }
                }
        }
    }

    ZPopupMenu {
        id: bizMenu
        objectName: "bizMenu"
        x: root.width + Theme.dp(6)
        y: Math.min(root.height - height - Theme.dp(12), Math.max(Theme.dp(12), bizButton.y - height / 2))

        contentItem: ColumnLayout {
            spacing: Theme.dp(2)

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
