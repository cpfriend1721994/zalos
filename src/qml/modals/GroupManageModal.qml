pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    ZConfirmDialog {
        id: upgradeConfirm
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Nâng cấp thành Cộng đồng?", "Upgrade to a Community?")
        okText: I18n.t("Nâng cấp", "Upgrade")
        onAccepted: ZaloClient.upgradeGroupToCommunity(ZaloClient.groupAdmin.groupId)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Nhóm sẽ thành Cộng đồng và không thể chuyển lại thành nhóm thường.", "The group becomes a Community and cannot go back to a regular group.")
        }
    }
    id: root
    anchors.fill: parent
    readonly property bool canEdit: ZaloClient.groupAdmin.canAdminister
    readonly property bool settingsKnown: ZaloClient.social.groupSettings.known

    ListModel {
        id: memberRightsModel
        ListElement { sKey: "blockName"; sInverted: true; sVi: "Thay đổi tên và ảnh đại diện nhóm"; sEn: "Change the group name and photo" }
        ListElement { sKey: "setTopicOnly"; sInverted: true; sVi: "Ghim tin nhắn, ghi chú, bình chọn lên đầu hội thoại"; sEn: "Pin messages, notes and polls" }
        ListElement { sKey: "lockCreatePost"; sInverted: true; sVi: "Tạo mới ghi chú, nhắc hẹn"; sEn: "Create notes and reminders" }
        ListElement { sKey: "lockCreatePoll"; sInverted: true; sVi: "Tạo mới bình chọn"; sEn: "Create polls" }
        ListElement { sKey: "lockSendMsg"; sInverted: true; sVi: "Gửi tin nhắn"; sEn: "Send messages" }
        ListElement { sKey: "lockViewMember"; sInverted: true; sVi: "Xem danh sách thành viên"; sEn: "See the member list" }
    }
    ListModel {
        id: groupModesModel
        ListElement { sKey: "joinAppr"; sInverted: false; sVi: "Phê duyệt thành viên mới"; sEn: "Approve new members" }
        ListElement { sKey: "signAdminMsg"; sInverted: false; sVi: "Đánh dấu tin nhắn từ trưởng và phó nhóm"; sEn: "Highlight messages from the owner and deputies" }
        ListElement { sKey: "enableMsgHistory"; sInverted: false; sVi: "Cho phép thành viên mới đọc tin nhắn gần nhất"; sEn: "New members can read recent messages" }
    }

    function close(): void { ZaloClient.groupAdmin.closeManage(); }

    property int pendingFocusAttempts: 0
    readonly property int pendingFocusLimit: 30
    function revealPending(): void {
        root.pendingFocusAttempts += 1;
        const flick = scroll.contentItem as Flickable;
        if (!flick) return;
        if (flick.dragging || flick.flicking) {
            root.pendingFocusAttempts = root.pendingFocusLimit;
            return;
        }
        if (!pendingHeader.visible) return;
        const maxY = Math.max(0, flick.contentHeight - flick.height);
        flick.contentY = Math.min(pendingHeader.y, maxY);
        if (root.settingsKnown && ZaloClient.groupAdmin.pendingLoaded && pendingHeader.y <= maxY)
            root.pendingFocusAttempts = root.pendingFocusLimit;
    }
    Timer {
        interval: 60
        repeat: true
        running: ZaloClient.groupAdmin.manageFocus === "pending" && root.pendingFocusAttempts < root.pendingFocusLimit
        onTriggered: root.revealPending()
    }

    ZModalScrim {
        onDismissed: root.close()
    }

    component SectionTitle: ZText {
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp(2)
        font.pixelSize: Theme.fontBodyLarge
        font.weight: Font.DemiBold
    }

    component SettingRow: RowLayout {
        id: settingRow
        required property string sKey
        required property string sVi
        required property string sEn
        required property bool sInverted
        visible: settingRow.sKey !== "lockViewMember" || ZaloClient.groupAdmin.isCommunity
        Layout.fillWidth: true
        spacing: 12
        readonly property bool serverValue: ZaloClient.social.groupSettings.flag(settingRow.sKey)
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t(settingRow.sVi, settingRow.sEn)
        }
        ZSwitch {
            enabled: root.canEdit && root.settingsKnown
            checked: settingRow.sInverted ? !settingRow.serverValue : settingRow.serverValue
            onToggled: function(on: bool): void { ZaloClient.groupAdmin.setSetting(settingRow.sKey, settingRow.sInverted ? !on : on); }
        }
    }

    component PersonRow: RowLayout {
        id: personRow
        required property SocialMemberView modelData
        readonly property string pAvatar: personRow.modelData.avatar
        readonly property string pName: personRow.modelData.name
        readonly property string pId: personRow.modelData.id
        default property alias actions: actionRow.data
        Layout.fillWidth: true
        spacing: Theme.dp(10)
        ZAvatar {
            size: 32
            avatarUrl: personRow.pAvatar
            name: personRow.pName
            showStatusDot: false
        }
        ZText {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: personRow.pName.length > 0 ? personRow.pName : personRow.pId
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.viewProfile(personRow.pId)
            }
        }
        Row { id: actionRow; spacing: 6 }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(560))
        height: Math.min(root.height - Theme.dp(24), manageHeader.implicitHeight + manageBody.implicitHeight + Theme.dp(44))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dp(16)
            spacing: Theme.dp(8)

            RowLayout {
                id: manageHeader
                Layout.fillWidth: true
                spacing: 8
                ZIcon { name: "settings"; size: 20; color: Theme.zaloBlue }
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Quản lý nhóm", "Manage group")
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                }
                Rectangle {
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    radius: Theme.dp(14)
                    color: refreshMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    ZIcon { anchors.centerIn: parent; name: "refresh"; size: 16; color: ThemeManager.iconColor }
                    MouseArea {
                        id: refreshMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.groupAdmin.reload()
                    }
                    ZTip {
                        shown: refreshMouse.containsMouse
                        text: I18n.t("Tải lại", "Reload")
                    }
                }
                ZIconButton {
                    Layout.preferredWidth: Theme.dp(28)
                    Layout.preferredHeight: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.iconColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: root.close()
                }
            }

            ZScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    id: manageBody
                    width: scroll.availableWidth
                    spacing: Theme.dp(6)

                    SectionTitle { text: I18n.t("Link tham gia nhóm", "Group invite link") }
                    RowLayout {
                        id: linkLoadingRow
                        visible: !ZaloClient.groupAdmin.link.loaded && ZaloClient.groupAdmin.link.error !== true && ZaloClient.isLoggedIn
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZBusyIndicator { width: Theme.dp(16); height: Theme.dp(16); running: linkLoadingRow.visible }
                        SettingsSectionHint { text: I18n.t("Đang tải…", "Loading…") }
                    }
                    SettingsSectionHint {
                        visible: !ZaloClient.groupAdmin.link.loaded && ZaloClient.groupAdmin.link.error !== true && !ZaloClient.isLoggedIn
                        text: I18n.t("Cần kết nối tới Zalo", "Connect to Zalo first")
                    }
                    SettingsSectionHint {
                        visible: ZaloClient.groupAdmin.link.error === true
                        text: I18n.t("Không tải được link tham gia. Kiểm tra kết nối rồi thử lại.",
                                     "The invite link could not be loaded. Check your connection and try again.")
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: ZaloClient.groupAdmin.link.error === true
                        ZButton {
                            variant: "secondary"
                            iconName: "refresh"
                            text: I18n.t("Thử lại", "Retry")
                            onClicked: ZaloClient.groupAdmin.retryLink()
                        }
                    }
                    Rectangle {
                        visible: ZaloClient.groupAdmin.link.enabled === true && ZaloClient.groupAdmin.link.error !== true
                        Layout.fillWidth: true
                        implicitHeight: linkText.implicitHeight + 16
                        radius: 6
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        ZText {
                            id: linkText
                            anchors.fill: parent
                            anchors.margins: 8
                            text: ZaloClient.groupAdmin.link.link || ""
                            elide: Text.ElideMiddle
                            verticalAlignment: Text.AlignVCenter
                            color: Theme.linkColor
                        }
                    }
                    SettingsSectionHint {
                        visible: ZaloClient.groupAdmin.link.loaded === true && ZaloClient.groupAdmin.link.enabled !== true && ZaloClient.groupAdmin.link.error !== true
                        text: root.canEdit ? I18n.t("Link tham gia đang tắt. Bật để mọi người có link đều xin vào được nhóm.",
                                                    "The invite link is off. Turn it on so anyone with the link can ask to join.")
                                           : I18n.t("Nhóm chưa bật link tham gia.", "This group has no invite link.")
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: ZaloClient.groupAdmin.link.loaded === true && ZaloClient.groupAdmin.link.error !== true
                        ZButton {
                            visible: ZaloClient.groupAdmin.link.enabled === true
                            variant: "tonal"
                            iconName: "copy"
                            text: I18n.t("Sao chép link", "Copy link")
                            onClicked: ZaloClient.groupAdmin.copyLink()
                        }
                        ZButton {
                            visible: root.canEdit && ZaloClient.groupAdmin.link.error !== true
                            variant: ZaloClient.groupAdmin.link.enabled === true ? "secondary" : "primary"
                            iconName: ZaloClient.groupAdmin.link.enabled === true ? "refresh" : "link"
                            text: ZaloClient.groupAdmin.link.enabled === true ? I18n.t("Tạo link mới", "New link")
                                                                   : I18n.t("Bật link tham gia", "Turn on invite link")
                            onClicked: ZaloClient.groupAdmin.createLink()
                        }
                        ZButton {
                            visible: root.canEdit && ZaloClient.groupAdmin.link.enabled === true
                            variant: "secondary"
                            text: I18n.t("Tắt link", "Turn off link")
                            onClicked: ZaloClient.groupAdmin.disableLink()
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }

                    SectionTitle { text: I18n.t("Cho phép thành viên", "Members can") }
                    RowLayout {
                        id: settingsLoadingRow
                        visible: !root.settingsKnown
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZBusyIndicator { width: Theme.dp(16); height: Theme.dp(16); running: settingsLoadingRow.visible }
                        SettingsSectionHint { text: I18n.t("Đang tải cài đặt nhóm…", "Loading group settings…") }
                    }
                    SettingsSectionHint {
                        visible: root.settingsKnown && !root.canEdit
                        text: I18n.t("Chỉ trưởng hoặc phó nhóm thay đổi được các cài đặt này.",
                                     "Only the owner or deputies can change these settings.")
                    }
                    Repeater { model: root.settingsKnown ? memberRightsModel : 0; delegate: SettingRow {} }

                    Rectangle { visible: root.settingsKnown; Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }
                    SectionTitle { visible: root.settingsKnown; text: I18n.t("Chế độ nhóm", "Group mode") }
                    Repeater { model: root.settingsKnown ? groupModesModel : 0; delegate: SettingRow {} }

                    Rectangle { visible: root.canEdit; Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }
                    RowLayout {
                        id: pendingHeader
                        visible: root.canEdit
                        Layout.fillWidth: true
                        SectionTitle {
                            text: I18n.t("Yêu cầu tham gia", "Join requests")
                                  + (ZaloClient.social.groupPending.length > 0 ? " (" + ZaloClient.social.groupPending.length + ")" : "")
                        }
                        ZButton {
                            visible: ZaloClient.social.groupPending.length > 1
                            variant: "tonal"
                            text: I18n.t("Duyệt tất cả", "Approve all")
                            onClicked: ZaloClient.groupAdmin.reviewAll(true)
                        }
                    }
                    RowLayout {
                        id: pendingLoadingRow
                        visible: root.canEdit && ZaloClient.social.groupPending.length === 0 && !ZaloClient.groupAdmin.pendingLoaded
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZBusyIndicator { width: Theme.dp(16); height: Theme.dp(16); running: pendingLoadingRow.visible }
                        SettingsSectionHint { text: I18n.t("Đang tải…", "Loading…") }
                    }
                    SettingsSectionHint {
                        visible: root.canEdit && ZaloClient.social.groupPending.length === 0 && ZaloClient.groupAdmin.pendingLoaded
                        text: ZaloClient.social.groupSettings.flag("joinAppr") ? I18n.t("Không có yêu cầu nào đang chờ.", "No pending requests.")
                              : I18n.t("Bật “Phê duyệt thành viên mới” để duyệt từng người trước khi vào nhóm.",
                                       "Turn on “Approve new members” to review people before they join.")
                    }
                    Repeater {
                        model: root.canEdit ? ZaloClient.social.groupPending : 0
                        delegate: PersonRow {
                            id: pendingRow
                            ZButton {
                                text: I18n.t("Duyệt", "Approve")
                                onClicked: ZaloClient.groupAdmin.reviewRequest(pendingRow.modelData.id, true)
                            }
                            ZButton {
                                variant: "secondary"
                                text: I18n.t("Từ chối", "Decline")
                                onClicked: ZaloClient.groupAdmin.reviewRequest(pendingRow.modelData.id, false)
                            }
                        }
                    }

                    Rectangle { visible: root.canEdit; Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }
                    SectionTitle {
                        visible: root.canEdit
                        text: I18n.t("Chặn khỏi nhóm", "Blocked from the group")
                              + (ZaloClient.social.groupBlocked.length > 0 ? " (" + ZaloClient.social.groupBlocked.length + ")" : "")
                    }
                    RowLayout {
                        id: blockedLoadingRow
                        visible: root.canEdit && ZaloClient.social.groupBlocked.length === 0 && !ZaloClient.groupAdmin.blockedLoaded
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)
                        ZBusyIndicator { width: Theme.dp(16); height: Theme.dp(16); running: blockedLoadingRow.visible }
                        SettingsSectionHint { text: I18n.t("Đang tải…", "Loading…") }
                    }
                    SettingsSectionHint {
                        visible: root.canEdit && ZaloClient.social.groupBlocked.length === 0 && ZaloClient.groupAdmin.blockedLoaded
                        text: I18n.t("Chưa chặn ai. Người bị chặn không thể tự tham gia lại nhóm.",
                                     "Nobody is blocked. Blocked people cannot join the group again.")
                    }
                    Repeater {
                        model: root.canEdit ? ZaloClient.social.groupBlocked : 0
                        delegate: PersonRow {
                            id: blockedRow
                            ZButton {
                                variant: "secondary"
                                text: I18n.t("Bỏ chặn", "Unblock")
                                onClicked: ZaloClient.groupAdmin.setBlocked(ZaloClient.groupAdmin.groupId, blockedRow.modelData.id, false)
                            }
                        }
                    }
                    Item { Layout.preferredHeight: 4 }

                    Rectangle {
                        visible: ZaloClient.groupAdmin.isCommunity
                        Layout.fillWidth: true
                        implicitHeight: communityStatusRow.implicitHeight + Theme.dp(16)
                        radius: Theme.radiusSmall
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        border.width: 1

                        RowLayout {
                            id: communityStatusRow
                            anchors.fill: parent
                            anchors.margins: Theme.dp(8)
                            spacing: Theme.dp(8)
                            ZIcon { name: "group"; size: 16; color: Theme.zaloBlue }
                            ZText {
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                font.pixelSize: Theme.fontSmall
                                color: ThemeManager.secondaryTextColor
                                text: ZaloClient.groupAdmin.maxMember > 0
                                      ? I18n.t("Nhóm này đang hoạt động ở chế độ Cộng đồng (tối đa ",
                                               "This group is a Community (up to ")
                                        + ZaloClient.groupAdmin.maxMember
                                        + I18n.t(" thành viên).", " members).")
                                      : I18n.t("Nhóm này đang hoạt động ở chế độ Cộng đồng.",
                                               "This group is a Community.")
                            }
                        }
                    }

                    ZButton {
                        visible: ZaloClient.groupAdmin.isOwner && !ZaloClient.groupAdmin.isCommunity
                        Layout.fillWidth: true
                        variant: "secondary"
                        iconName: "group_add"
                        text: I18n.t("Nâng cấp thành Cộng đồng", "Upgrade to Community")
                        onClicked: upgradeConfirm.open()
                    }
                }
            }
        }
    }
}
