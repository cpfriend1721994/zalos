pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: bar
    objectName: "chatHeaderBar"
    property bool compactWindow: false
    property bool headerOverflow: false
    property bool headerSearchOverflow: false
    property bool searchOpen: false
    property bool docsOpen: false
    readonly property bool canAddMembers: {
        ZaloClient.groupAdmin.settingsRevision;
        return ZaloClient.currentConversationIsGroup && ZaloClient.groupAdmin.canAddMembers(ZaloClient.currentConversationId);
    }
    signal docsToggleRequested()
    function openAddToGroups(): void {
        addToGroupsLoader.wanted = true;
        if (addToGroupsLoader.item) (addToGroupsLoader.item as AddToGroupsPopup).openFor(ZaloClient.currentConversationId, ZaloClient.currentConversationName);
    }
    readonly property list<var> noMemberAvatars: []
    signal headerTargetRequested()
    signal searchToggled()
    signal moreRequested(Item anchor)
    color: ThemeManager.surfaceColor

    Rectangle {
        anchors.left: bar.left
        anchors.right: bar.right
        anchors.bottom: bar.bottom
        height: 1
        color: ThemeManager.borderColor
        z: 2
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.dp(12)
        anchors.rightMargin: Theme.dp(16)
        spacing: Theme.dp(10)

        ZIconButton {
            id: btnBack
            visible: bar.compactWindow
            iconName: "arrow_left"
            iconSize: 16
            tooltip: I18n.t("Quay lại danh sách hội thoại", "Back to conversations")
            tooltipDelay: 0
            onClicked: ZaloClient.openWelcomeScreen()
        }

        ZAvatar {
            id: headerAvatar
            objectName: "chatHeaderAvatar"
            size: 40
            avatarUrl: ZaloClient.currentConversationAvatar
            name: ZaloClient.currentConversationName
            isOnline: ZaloClient.currentConversationIsOnline
            isGroup: ZaloClient.currentConversationIsGroup
            isVerified: ZaloClient.currentConversationIsOfficial || ZaloClient.currentConversationIsCloud
            memberCount: ZaloClient.currentConversationMemberCount
            memberAvatars: ZaloClient.currentConversationIsGroup ? ZaloClient.groupComposite(ZaloClient.currentConversationId, ZaloClient.currentConversationMemberCount) : bar.noMemberAvatars
            showStatusDot: !ZaloClient.currentConversationIsGroup && !ZaloClient.currentConversationIsOfficial && !ZaloClient.currentConversationIsCloud

            MouseArea {
                id: mouseAreaTip1
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                hoverEnabled: true
                onClicked: bar.headerTargetRequested()
                ZTip {
                    shown: mouseAreaTip1.containsMouse
                    openDelay: 350
                    text: I18n.t("Xem thông tin hội thoại", "View conversation info")
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 1 / 0
            spacing: 2

            ZText {
                text: ZaloClient.currentConversationName !== ""
                      ? ZaloClient.currentConversationName
                      : I18n.t("Người dùng Zalo", "Zalo user")
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSubtitle
                font.underline: headerNameMouse.containsMouse
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.maximumWidth: implicitWidth

                MouseArea {
                    id: headerNameMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: bar.headerTargetRequested()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 5
                visible: !ZaloClient.currentConversationIsCloud && (ZaloClient.currentConversationIsGroup || ZaloClient.currentConversationIsOnline
                         || ZaloClient.currentConversationStatus !== "" || ZaloClient.currentConversationHasPresence)

                ZIcon {
                    visible: !ZaloClient.currentConversationIsGroup && ZaloClient.currentConversationIsOnline
                    name: "dot"
                    size: 7
                    color: Theme.onlineGreen
                }

                ZText {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: {
                        if (ZaloClient.currentConversationIsCloud) return "";
                        if (ZaloClient.currentConversationIsGroup) {
                            return ZaloClient.currentConversationMemberCount > 0
                                   ? (ZaloClient.currentConversationMemberCount + I18n.t(" thành viên", " members"))
                                   : I18n.t("Nhóm", "Group");
                        }
                        if (ZaloClient.currentConversationIsOnline) {
                            return I18n.t("Đang hoạt động", "Active now");
                        }
                        if (ZaloClient.currentConversationStatus !== "") return ZaloClient.currentConversationStatus;
                        return ZaloClient.currentConversationHasPresence ? I18n.t("Truy cập gần đây", "Recently active") : "";
                    }
                    font.pixelSize: Theme.fontCaption
                    color: (!ZaloClient.currentConversationIsGroup && ZaloClient.currentConversationIsOnline)
                           ? Theme.onlineGreen
                           : ThemeManager.secondaryTextColor
                    font.underline: ZaloClient.currentConversationIsGroup && memberCountMouse.containsMouse
                    MouseArea {
                        id: memberCountMouse
                        anchors.fill: parent
                        enabled: ZaloClient.currentConversationIsGroup
                        hoverEnabled: true
                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                        onClicked: ZaloClient.ui.openConversationInfoSection("members")
                    }
                }
            }
        }

        RowLayout {
            spacing: 4

            ZIconButton {
                id: btnAddToGroups
                objectName: "headerAddToGroupsButton"
                visible: ZaloClient.currentConversationCanCreateGroup && !ZaloClient.currentConversationIsGroup && !bar.headerOverflow
                iconName: "add_to_group"
                iconSize: 20
                tooltip: I18n.t("Thêm vào nhóm", "Add to groups")
                onClicked: bar.openAddToGroups()
            }

            ZIconButton {
                id: btnShareCard
                objectName: "headerShareCardButton"
                visible: ZaloClient.currentConversationCanShareContact && !bar.headerOverflow
                iconName: "contact_card"
                iconSize: 20
                tooltip: I18n.t("Chia sẻ danh thiếp", "Share contact card")
                onClicked: ZaloClient.openShareCard(ZaloClient.currentConversationId, ZaloClient.currentConversationName)
            }

            ZIconButton {
                id: btnCopyGroupLink
                objectName: "headerCopyGroupLinkButton"
                visible: ZaloClient.currentConversationIsGroup && !bar.headerOverflow
                iconName: "link"
                iconSize: 20
                tooltip: I18n.t("Sao chép link nhóm", "Copy group link")
                onClicked: ZaloClient.groupAdmin.copyLinkFor(ZaloClient.currentConversationId)
            }

            ZIconButton {
                id: btnSearch
                visible: !bar.headerSearchOverflow
                iconName: "search"
                iconColor: bar.searchOpen ? Theme.zaloBlue : ThemeManager.textColor
                highlighted: bar.searchOpen
                pressTint: false
                tooltip: I18n.t("Tìm kiếm trong tin nhắn", "Search messages")
                onClicked: bar.searchToggled()
            }

            ZIconButton {
                id: btnVoiceCall
                visible: ZaloClient.currentConversationCanCall && !ZaloClient.currentConversationIsGroup
                iconName: "phone"
                tooltip: I18n.t("Cuộc gọi thoại", "Voice call")
                onClicked: ZaloClient.startVoiceCall()
            }

            ZIconButton {
                id: btnVideoCall
                visible: ZaloClient.currentConversationCanCall
                iconName: "video"
                tooltip: ZaloClient.currentConversationIsGroup
                    ? I18n.t("Cuộc gọi video nhóm", "Group video call")
                    : I18n.t("Cuộc gọi video", "Video call")
                onClicked: {
                    if (ZaloClient.currentConversationIsGroup) ZaloClient.ui.openGroupCallPicker(ZaloClient.currentConversationId);
                    else ZaloClient.startVideoCall();
                }
            }

            ZIconButton {
                id: btnOpenDocs
                objectName: "headerOpenDocsButton"
                visible: ZaloClient.currentConversationId !== ""
                         && ZaloClient.currentConversationId === ZaloClient.myCloudId
                         && !bar.headerOverflow
                iconName: "my_docs"
                iconColor: bar.docsOpen ? Theme.zaloBlue : ThemeManager.textColor
                highlighted: bar.docsOpen
                pressTint: false
                tooltip: bar.docsOpen ? I18n.t("Mở hội thoại", "Open chat") : I18n.t("Mở Tài liệu của tôi", "Open My Documents")
                onClicked: bar.docsToggleRequested()
            }

            ZIconButton {
                id: btnInfo
                visible: !bar.headerOverflow
                iconName: "sidebar_panel"
                iconColor: ZaloClient.ui.showConversationInfo ? Theme.zaloBlue : ThemeManager.textColor
                highlighted: ZaloClient.ui.showConversationInfo
                pressTint: false
                tooltip: I18n.t("Thông tin hội thoại", "Conversation info")
                onClicked: ZaloClient.ui.toggleConversationInfo()
            }

            ZIconButton {
                id: btnHeaderMore
                objectName: "headerMoreButton"
                visible: bar.headerOverflow
                iconName: "more_horiz"
                tooltip: I18n.t("Thêm", "More")
                onClicked: bar.moreRequested(btnHeaderMore)
            }
        }
    }

    Loader {
        id: addToGroupsLoader
        property bool wanted: false
        active: wanted
        source: active ? Qt.resolvedUrl("../modals/AddToGroupsPopup.qml") : ""
        onLoaded: (item as AddToGroupsPopup).openFor(ZaloClient.currentConversationId, ZaloClient.currentConversationName)
    }
}
