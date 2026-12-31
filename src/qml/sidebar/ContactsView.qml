pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    color: ThemeManager.backgroundColor

    readonly property string activeCategory: ZaloClient.contactModel.activeCategory
    readonly property bool compact: width < 620
    readonly property real listWidth: Math.max(Theme.dp(260), Math.min(Theme.sidebarWidth, Math.round((Window.window ? Window.window.width : 1000) * 0.34)))
    readonly property bool showSections: root.activeCategory !== "invites" && root.activeCategory !== "deleted"
    property string invitesTab: "received"
    ContactPages { id: pages }
    function openAddToGroups(uid: string, name: string): void {
        (addToGroupsLazy.ensure() as AddToGroupsPopup).openFor(uid, name);
    }
    readonly property bool showingSentRequests: root.activeCategory === "invites" && root.invitesTab === "sent"
    readonly property bool showingContacts: root.activeCategory !== "invites" || root.invitesTab === "received"
    function subTabCount(k: string): int {
        if (k === "received") return ZaloClient.contactModel.inviteCount;
        if (k === "sent") return ZaloClient.friendRequests.sent.length;
        if (k === "group_invites") return ZaloClient.friendRequests.groupInvites.length;
        if (k === "recommended") return ZaloClient.friendRequests.recommendations.length;
        return 0;
    }

    Connections {
        target: ZaloClient
        function onFriendRequestsOpened(): void {
            root.invitesTab = "received";
            ZaloClient.friendRequests.markSeen();
        }
    }

    function markInvitesSeen(): void {
        if (root.visible && root.activeCategory === "invites" && root.invitesTab === "received") ZaloClient.friendRequests.markSeen();
    }
    Component.onCompleted: root.markInvitesSeen()
    onVisibleChanged: root.markInvitesSeen()

    component SocialRow: PersonRowItem {
        id: socialRow
        property string uid
        height: Theme.dp60
        avatarSize: 40
        leftInset: Theme.dp22
        rightInset: Theme.dp22
        itemSpacing: Theme.dp10
        title: socialRow.personName
        titleBold: true
        onClicked: if (socialRow.uid !== "") ZaloClient.viewProfile(socialRow.uid)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Loader {
            active: !root.compact
            visible: active
            Layout.preferredWidth: root.listWidth
            Layout.minimumWidth: Theme.dp(260)
            Layout.maximumWidth: Theme.dp(390)
            Layout.fillHeight: true
            sourceComponent: ContactsCategoryPane {
                compact: false
                pages: pages
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: ThemeManager.chatBackgroundColor

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    id: detailHeader
                    Layout.fillWidth: true
                    implicitHeight: Math.max(Theme.dp56, headerRow.implicitHeight + Theme.dp12)
                    color: ThemeManager.chatChromeColor

                    RowLayout {
                        id: headerRow
                        anchors.left: detailHeader.left
                        anchors.right: detailHeader.right
                        anchors.verticalCenter: detailHeader.verticalCenter
                        anchors.leftMargin: 20
                        anchors.rightMargin: 12
                        spacing: 10

                        ZIcon {
                            visible: !root.compact
                            name: pages.glyph
                            size: 22
                            color: ThemeManager.textColor
                        }
                        ZTitle {
                            visible: !root.compact
                            Layout.fillWidth: true
                            text: pages.title
                            wrapMode: Text.WordWrap
                            Layout.minimumWidth: Theme.dp(72)
                        }

                        Loader {
                            active: root.compact
                            visible: active
                            Layout.fillWidth: true
                            sourceComponent: ContactsCategoryPane {
                                compact: true
                                pages: pages
                            }
                        }
                    }
                }

                RowLayout {
                    visible: root.activeCategory === "invites" || compactSearch.active
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(Theme.dp44, subTabs.row.implicitHeight + Theme.dp12)
                    Layout.leftMargin: Theme.dp20
                    Layout.rightMargin: Theme.dp20
                    spacing: Theme.dp12

                    TabStrip {
                        id: subTabs
                        objectName: "inviteSubTabsBar"
                        visible: root.activeCategory === "invites"
                        Layout.fillWidth: true
                        spacing: Theme.dp6

                        Repeater {
                            model: ListModel {
                                ListElement { k: "received"; vi: "Đã nhận"; en: "Received" }
                                ListElement { k: "sent"; vi: "Đã gửi"; en: "Sent" }
                                ListElement { k: "group_invites"; vi: "Lời mời nhóm"; en: "Group invites" }
                                ListElement { k: "recommended"; vi: "Gợi ý kết bạn"; en: "Recommended" }
                            }
                            ZButton {
                                id: subTabChip
                                objectName: "inviteSubTab_" + subTabChip.k
                                required property string k
                                required property string vi
                                required property string en
                                variant: "chipFlat"
                                active: root.invitesTab === subTabChip.k
                                text: I18n.t(subTabChip.vi, subTabChip.en) + " (" + root.subTabCount(subTabChip.k) + ")"
                                onClicked: {
                                    root.invitesTab = subTabChip.k;
                                    if (subTabChip.k === "received") {
                                        ZaloClient.friendRequests.markSeen();
                                        ZaloClient.friendRequests.refresh();
                                    } else if (subTabChip.k === "sent") ZaloClient.friendRequests.refreshSent();
                                    else if (subTabChip.k === "group_invites") ZaloClient.friendRequests.refreshGroupInvites();
                                    else if (subTabChip.k === "recommended") ZaloClient.friendRequests.refreshRecommendations();
                                }
                            }
                        }
                    }

                    Loader {
                        id: compactSearch
                        active: root.compact && root.showingContacts
                        visible: active
                        Layout.fillWidth: root.activeCategory !== "invites"
                        Layout.preferredWidth: Math.min(Theme.dp(200), root.width * 0.45)
                        Layout.preferredHeight: Theme.dp32
                        sourceComponent: ZSearchField {
                            id: compactSearchField
                            objectName: "contactsCompactSearch"
                            showIcon: false
                            startInset: Theme.dp8
                            endInset: Theme.dp8
                            placeholderText: I18n.t("Tìm kiếm", "Search")
                            font.pixelSize: Theme.fontSmall
                            onSearchRequested: function(query: string): void { ZaloClient.contactModel.setSearchFilter(query); }
                            Component.onCompleted: compactSearchField.text = ZaloClient.contactModel.searchQuery
                        }
                    }
                }

                Rectangle {
                    id: pendingInvitesBanner
                    objectName: "pendingInvitesBanner"
                    visible: (pages.showsToday || root.activeCategory === "friends") && ZaloClient.friendRequests.unreadCount > 0
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.dp20
                    Layout.rightMargin: Theme.dp20
                    Layout.bottomMargin: Theme.dp8
                    implicitHeight: Math.max(Theme.dp44, pendingBannerRow.implicitHeight + Theme.dp14)
                    radius: Theme.radiusMedium
                    color: Theme.zaloBlueLight

                    RowLayout {
                        id: pendingBannerRow
                        anchors.left: pendingInvitesBanner.left
                        anchors.right: pendingInvitesBanner.right
                        anchors.verticalCenter: pendingInvitesBanner.verticalCenter
                        anchors.leftMargin: Theme.dp14
                        anchors.rightMargin: Theme.dp10
                        spacing: Theme.dp10

                        ZIcon {
                            name: "user_check"
                            size: 18
                            color: Theme.zaloBlueTonalText
                        }
                        ZText {
                            Layout.fillWidth: true
                            text: I18n.t("Bạn có %1 lời mời kết bạn đang chờ", "You have %1 pending friend request(s)").arg(ZaloClient.contactModel.inviteCount)
                            wrapMode: Text.WordWrap
                            font.weight: Font.Medium
                            color: Theme.zaloBlueTonalText
                        }
                        ZButton {
                            variant: "tonal"
                            text: I18n.t("Xem lời mời", "View requests")
                            onClicked: ZaloClient.openFriendRequests()
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        z: -1
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.openFriendRequests()
                    }
                }

                Item {
                    id: contactsArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Loader {
                        anchors.fill: parent
                        active: ZaloClient.isSyncing && ZaloClient.contactModel.count === 0 && !root.showingSentRequests
                        sourceComponent: ZSkeletonRows { objectName: "contactsSkeleton" }
                    }

                    Loader {
                        anchors.fill: parent
                        active: pages.showsToday
                        visible: active
                        source: active ? Qt.resolvedUrl("FriendsTodayPane.qml") : ""
                    }

                    ListView {
                        id: sentList
                        visible: root.showingSentRequests
                        anchors.fill: parent
                        clip: true
                        reuseItems: true
                        spacing: 4
                        model: root.showingSentRequests ? ZaloClient.social.sentRequests : null
                        boundsBehavior: Flickable.StopAtBounds
                        ZScroll.vertical: ZScrollBar {}
                        delegate: SocialRow {
                            id: sentRow
                            required property SocialUserView modelData
                            width: sentList.width
                            uid: sentRow.modelData.uid
                            avatarUrl: sentRow.modelData.avatar
                            personName: sentRow.modelData.name
                            detail: sentRow.modelData.message
                            trailingWidth: cancelReqBtn.width
                            ZButton {
                                id: cancelReqBtn
                                anchors.right: sentRow.right
                                anchors.rightMargin: Theme.dp22
                                anchors.verticalCenter: sentRow.verticalCenter
                                variant: "danger"
                                text: I18n.t("Thu hồi", "Cancel")
                                onClicked: ZaloClient.friendRequests.cancelSent(sentRow.modelData.uid)
                            }
                        }
                    }

                    ZEmptyState {
                        id: sentRequestsEmpty
                        objectName: "sentRequestsEmptyState"
                        anchors.centerIn: parent
                        width: Math.min(sentList.width - 48, 360)
                        visible: root.showingSentRequests && sentList.count === 0
                        busy: ZaloClient.friendRequests.sentLoading
                        iconName: "user_add"
                        title: ZaloClient.friendRequests.sentLoading
                               ? I18n.t("Đang tải lời mời đã gửi…", "Loading sent requests…")
                               : I18n.t("Bạn chưa gửi lời mời kết bạn nào", "You haven't sent any friend requests")
                    }

                    ZKeyList {
                        id: contactsList
                        objectName: "contactsList"
                        visible: root.showingContacts && !pages.showsToday
                        anchors.fill: parent
                        clip: true
                        model: contactsList.visible ? ZaloClient.contactModel : null
                        boundsBehavior: Flickable.StopAtBounds
                        ZScroll.vertical: ZScrollBar {}
                        reuseItems: true
                        cacheBuffer: 160
                        onActivated: function(index: int): void {
                            ZaloClient.openContactAtRow(index);
                        }

                        Connections {
                            target: ZaloClient.contactModel
                            function onFilterChanged(): void { contactsList.positionViewAtBeginning(); }
                        }

                        section.property: "name"
                        section.criteria: ViewSection.FirstCharacter
                        section.delegate: Item {
                            id: sectionHost
                            required property string section
                            width: contactsList.width
                            height: root.showSections ? Theme.dp32 : 0
                            clip: true

                            ZText {
                                objectName: "contactSectionHeader"
                                visible: root.showSections
                                width: sectionHost.width
                                height: visible ? Theme.dp32 : 0
                                leftPadding: Theme.dp20
                                verticalAlignment: Text.AlignVCenter
                                text: visible ? TextUtils.upper(sectionHost.section) : ""
                                font.weight: Font.DemiBold
                            }
                        }

                        delegate: PersonRowItem {
                            id: contactRow
                            objectName: "contactListRow"
                            required property int index
                            required property string id
                            required property string name
                            required avatarUrl
                            required isGroup
                            required memberCount
                            required isOnline
                            required property string category
                            required property string subtitle
                            readonly property bool isInvite: contactRow.category === "invites"
                            readonly property bool canShareCard: !contactRow.isGroup && !contactRow.isInvite
                                                                 && contactRow.category !== "deleted" && contactRow.id !== ZaloClient.myCloudId
                            readonly property bool isPerson: contactRow.canShareCard && contactRow.category !== "oa"
                            ListView.onPooled: contactRow.reusing = true
                            ListView.onReused: contactRow.reusing = false

                            width: contactsList.width
                            height: contactRow.isInvite ? Math.max(Theme.dp(76), contactRow.contentHeight + Theme.dp16) : Theme.dp64
                            avatarSize: 44
                            leftInset: Theme.dp20
                            rightInset: Theme.dp20
                            itemSpacing: Theme.dp12
                            personName: contactRow.category === "deleted" ? "" : contactRow.name
                            memberAvatars: contactRow.isGroup ? ZaloClient.groupComposite(contactRow.id, contactRow.memberCount) : ZaloClient.social.noMembers
                            showStatusDot: true
                            title: contactRow.name
                            titlePixelSize: Theme.fontBodyLarge
                            detail: contactRow.isInvite ? contactRow.subtitle
                                    : (contactRow.isGroup && contactRow.memberCount > 0 ? contactRow.memberCount + I18n.t(" thành viên", " members") : "")
                            detailLines: contactRow.isInvite ? 2 : 1
                            trailingWidth: contactButtons.width
                            fadeDuration: 140
                            highlighted: contactRowHover.hovered || (contactRow.ListView.isCurrentItem && contactsList.activeFocus)
                            avatarOpens: !contactRow.isGroup
                            onClicked: ZaloClient.openContactAtRow(contactRow.index)
                            onAvatarClicked: ZaloClient.viewProfile(contactRow.id)

                            Accessible.role: Accessible.ListItem
                            Accessible.name: contactRow.name

                            HoverHandler { id: contactRowHover }

                            Loader {
                                active: contactRow.avatarHovered
                                x: Theme.dp20
                                y: (contactRow.height - height) / 2
                                width: Theme.dp44
                                height: Theme.dp44
                                sourceComponent: Item {
                                    id: avatarTipArea
                                    objectName: "contactAvatarTipArea"

                                    ZLazyTip {
                                        host: avatarTipArea
                                        shown: true
                                        openDelay: 350
                                        text: I18n.t("Xem hồ sơ", "View profile")
                                    }
                                }
                            }

                            Loader {
                                id: contactButtons
                                active: contactRow.isInvite || (!contactRow.reusing && contactRowHover.hovered)
                                anchors.right: contactRow.right
                                anchors.rightMargin: Theme.dp20
                                anchors.verticalCenter: contactRow.verticalCenter
                                sourceComponent: contactRow.isInvite ? inviteButtons : personButtons
                            }

                            Component {
                                id: inviteButtons
                                Row {
                                    spacing: Theme.dp6
                                    ZButton {
                                        variant: "secondary"
                                        text: I18n.t("Từ chối", "Decline")
                                        onClicked: ZaloClient.friendRequests.reject(contactRow.id)
                                    }
                                    ZButton {
                                        variant: "primary"
                                        text: I18n.t("Chấp nhận", "Accept")
                                        onClicked: ZaloClient.friendRequests.accept(contactRow.id)
                                    }
                                }
                            }

                            Component {
                                id: personButtons
                                Row {
                                    spacing: Theme.dp4

                                    ZIconButton {
                                        objectName: "contactViewProfile"
                                        visible: contactRow.isPerson
                                        iconName: "user"
                                        tooltip: I18n.t("Xem hồ sơ", "View profile")
                                        iconSize: 16
                                        onClicked: ZaloClient.viewProfile(contactRow.id)
                                    }

                                    ZIconButton {
                                        objectName: "contactAddToGroups"
                                        visible: contactRow.isPerson
                                        iconName: "add_to_group"
                                        tooltip: I18n.t("Thêm vào nhóm", "Add to groups")
                                        iconSize: 16
                                        onClicked: root.openAddToGroups(contactRow.id, contactRow.name)
                                    }

                                    ZIconButton {
                                        objectName: "contactShareCard"
                                        visible: contactRow.canShareCard
                                        iconName: "contact_card"
                                        tooltip: I18n.t("Chia sẻ danh thiếp", "Share contact card")
                                        iconSize: 16
                                        onClicked: ZaloClient.openShareCard(contactRow.id, contactRow.name)
                                    }

                                    ZIconButton {
                                        visible: contactRow.id !== ZaloClient.myCloudId && !contactRow.isGroup
                                        iconName: "phone"
                                        tooltip: I18n.t("Cuộc gọi thoại", "Voice call")
                                        iconSize: 16
                                        onClicked: {
                                            ZaloClient.openConversationWithContact(contactRow.id, contactRow.name, contactRow.avatarUrl);
                                            ZaloClient.startVoiceCall();
                                        }
                                    }

                                    ZIconButton {
                                        visible: contactRow.id !== ZaloClient.myCloudId
                                        iconName: "video"
                                        tooltip: contactRow.isGroup
                                                     ? I18n.t("Cuộc gọi video nhóm", "Group video call")
                                                     : I18n.t("Cuộc gọi video", "Video call")
                                        iconSize: 16
                                        onClicked: {
                                            ZaloClient.openConversationWithContact(contactRow.id, contactRow.name, contactRow.avatarUrl);
                                            if (contactRow.isGroup) ZaloClient.ui.openGroupCallPicker(contactRow.id);
                                            else ZaloClient.startVideoCall();
                                        }
                                    }

                                    ZIconButton {
                                        iconName: "chat"
                                        tooltip: I18n.t("Nhắn tin", "Chat")
                                        iconSize: 16
                                        onClicked: ZaloClient.openConversationWithContact(contactRow.id, contactRow.name, contactRow.avatarUrl)
                                    }
                                }
                            }
                        }
                    }

                    ListView {
                        id: groupInviteList
                        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                        anchors.fill: parent
                        clip: true
                        reuseItems: true
                        visible: root.activeCategory === "invites" && root.invitesTab === "group_invites"
                        model: groupInviteList.visible ? ZaloClient.social.groupInvites : null
                        delegate: PersonRowItem {
                            id: grpInvRow
                            required property GroupInviteView modelData
                            readonly property string grpId: grpInvRow.modelData.groupId
                            readonly property string inviterName: grpInvRow.modelData.inviterName
                            width: groupInviteList.width
                            height: Theme.dp(68)
                            passive: true
                            avatarSize: 40
                            leftInset: Theme.dp16
                            rightInset: Theme.dp16
                            itemSpacing: Theme.dp12
                            avatarUrl: grpInvRow.modelData.avatar
                            personName: grpInvRow.modelData.name !== "" ? grpInvRow.modelData.name : grpInvRow.grpId
                            isGroup: true
                            title: grpInvRow.personName
                            titleBold: true
                            detail: (grpInvRow.inviterName !== "" ? I18n.t("Người mời: ", "Invited by: ") + grpInvRow.inviterName + " · " : "")
                                    + grpInvRow.modelData.memberCount + " " + I18n.t("thành viên", "members")
                            detailPixelSize: Theme.fontCaption
                            trailingWidth: grpInvButtons.width

                            Accessible.role: Accessible.ListItem
                            Accessible.name: grpInvRow.title

                            Row {
                                id: grpInvButtons
                                anchors.right: grpInvRow.right
                                anchors.rightMargin: Theme.dp16
                                anchors.verticalCenter: grpInvRow.verticalCenter
                                spacing: Theme.dp12
                                ZButton {
                                    variant: "primary"
                                    text: I18n.t("Tham gia", "Join")
                                    onClicked: ZaloClient.friendRequests.joinGroup(grpInvRow.grpId)
                                }
                                ZButton {
                                    variant: "danger"
                                    text: I18n.t("Xóa", "Delete")
                                    onClicked: ZaloClient.friendRequests.deleteGroupInvite(grpInvRow.grpId, false)
                                }
                            }
                        }
                    }

                    ListView {
                        id: recommList
                        objectName: "friendRecommendationList"
                        highlightFollowsCurrentItem: false
                        ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                        anchors.fill: parent
                        clip: true
                        reuseItems: true
                        spacing: 4
                        boundsBehavior: Flickable.StopAtBounds
                        visible: root.activeCategory === "invites" && root.invitesTab === "recommended"
                        model: recommList.visible ? ZaloClient.social.friendRecommendations : null
                        delegate: SocialRow {
                            id: recRow
                            objectName: "friendRecommendationRow"
                            required uid
                            required property string name
                            required property string avatar
                            required property string subtitle
                            required property bool isSent
                            width: recommList.width
                            avatarUrl: recRow.avatar
                            personName: recRow.name
                            detail: recRow.subtitle
                            trailingWidth: recButtons.width
                            Row {
                                id: recButtons
                                anchors.right: recRow.right
                                anchors.rightMargin: Theme.dp22
                                anchors.verticalCenter: recRow.verticalCenter
                                spacing: Theme.dp6
                                ZButton {
                                    objectName: "friendRecommendationAdd"
                                    anchors.verticalCenter: recButtons.verticalCenter
                                    variant: "primary"
                                    enabled: !recRow.isSent
                                    text: recRow.isSent ? I18n.t("Đã gửi", "Sent") : I18n.t("Kết bạn", "Add friend")
                                    onClicked: ZaloClient.people.sendFriendRequest(recRow.uid, I18n.t("Xin chào, kết bạn với mình nhé!", "Hi, let's connect on Zalo!"))
                                }
                                ZIconButton {
                                    objectName: "friendRecommendationRemove"
                                    anchors.verticalCenter: recButtons.verticalCenter
                                    iconName: "close"
                                    iconSize: 16
                                    tooltip: I18n.t("Xóa gợi ý kết bạn", "Remove suggestion")
                                    onClicked: ZaloClient.friendRequests.removeRecommendation(recRow.uid)
                                }
                            }
                        }
                    }

                    ZEmptyState {
                        objectName: "contactsEmptyState"
                        anchors.centerIn: parent
                        width: Math.min(contactsArea.width - 48, 360)
                        visible: root.showingContacts && !pages.showsToday && contactsList.count === 0 && !ZaloClient.isSyncing
                        iconName: pages.emptyGlyph
                        title: pages.emptyTitle
                        actionText: !ZaloClient.isSyncing && ZaloClient.isLoggedIn && root.activeCategory !== "invites" ? I18n.t("Tải lại", "Reload") : ""
                        onActionTriggered: {
                            ZaloClient.refreshContacts();
                            ZaloClient.friendRequests.refresh();
                        }
                    }

                    ZEmptyState {
                        id: inviteEmpty
                        objectName: "inviteListsEmptyState"
                        readonly property bool groupTab: root.invitesTab === "group_invites"
                        readonly property bool loadingNow: inviteEmpty.groupTab ? ZaloClient.friendRequests.groupInvitesLoading : ZaloClient.friendRequests.recommendationsLoading
                        anchors.centerIn: parent
                        width: Math.min(contactsList.width - 48, 360)
                        visible: root.activeCategory === "invites"
                                 && ((inviteEmpty.groupTab && ZaloClient.friendRequests.groupInvites.length === 0)
                                     || (root.invitesTab === "recommended" && ZaloClient.friendRequests.recommendations.length === 0))
                        busy: inviteEmpty.loadingNow
                        iconName: inviteEmpty.groupTab ? "group_add" : "user_add"
                        title: inviteEmpty.loadingNow
                               ? (inviteEmpty.groupTab ? I18n.t("Đang tải lời mời vào nhóm…", "Loading group invitations…")
                                                       : I18n.t("Đang tải gợi ý kết bạn…", "Loading friend suggestions…"))
                               : (inviteEmpty.groupTab ? I18n.t("Không có lời mời vào nhóm nào", "No group invitations")
                                                       : I18n.t("Chưa có gợi ý kết bạn", "No friend suggestions yet"))
                        actionText: !inviteEmpty.loadingNow && ZaloClient.isLoggedIn ? I18n.t("Tải lại", "Reload") : ""
                        onActionTriggered: {
                            if (inviteEmpty.groupTab) ZaloClient.friendRequests.refreshGroupInvites();
                            else ZaloClient.friendRequests.refreshRecommendations();
                        }
                    }
                }
            }
        }
    }

    LazyPopup {
        id: addToGroupsLazy
        source: Qt.resolvedUrl("../modals/AddToGroupsPopup.qml")
        destroyOnClose: true
    }
}
