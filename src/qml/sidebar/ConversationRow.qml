pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ConversationRowItem {
    id: conversationRow

    required property string id
    required name
    required avatarUrl
    required isOnline
    required isGroup
    required memberCount
    required memberAvatars
    required unreadCount
    required hasUnreadMention
    required isPinned
    required isMuted
    required isOfficial
    required isTyping
    required tag
    required tagColor
    required property bool isHidden
    required property bool isArchived
    required property string previewText
    required property string typingName
    required property string draft
    required property string lastMessage
    required property double lastTs
    required property string timestamp
    required property int labelId
    required property real listWidth
    required property int rowHeight
    required property double now
    required property double initialNow
    required shortWindow
    required selectionMode
    required picked
    readonly property bool needsRelativeTick: (conversationRow.initialNow - conversationRow.lastTs) < 604800000

    signal openRequested(string convId, string convName, string convAvatar)
    signal pickToggled(string convId)
    signal rangePickRequested(string convId)

    readonly property real swipeActionWidth: Theme.dp(72)
    swipeRevealWidth: swipeActionWidth * (ZaloClient.serverSettings.splitPriorityInbox ? 3 : 2)

    width: listWidth
    height: rowHeight
    labelStyle: ZaloClient.settings.conversationLabelStyle
    selected: conversationRow.selectionMode ? conversationRow.picked
                                            : ZaloClient.currentConversationId === conversationRow.id
    title: conversationRow.name !== ""
           ? conversationRow.name
           : (conversationRow.isGroup ? I18n.t("Nhóm chưa đặt tên", "Unnamed group") : I18n.t("Người dùng Zalo", "Zalo user"))
    timeText: TextUtils.relativeTime(conversationRow.lastTs, conversationRow.timestamp,
                                     conversationRow.needsRelativeTick ? conversationRow.now : conversationRow.initialNow,
                                     I18n.currentLanguage === "en")
    subtitle: {
        if (conversationRow.isHidden) return I18n.t("Trò chuyện ẩn", "Hidden conversation");
        if (conversationRow.isTyping) {
            return conversationRow.typingName !== ""
                   ? I18n.t("%1 đang soạn tin...", "%1 is typing...").arg(conversationRow.typingName)
                   : I18n.t("Đang soạn tin...", "Typing...");
        }
        if (ZaloClient.settings.antiPeeking && !conversationRow.hovered) return I18n.t("Nội dung đang được ẩn", "Content hidden");
        if (conversationRow.previewText !== "") return conversationRow.previewText;
        if (conversationRow.isGroup) {
            return conversationRow.memberCount > 0
                   ? (conversationRow.memberCount + I18n.t(" thành viên", " members"))
                   : I18n.t("Chưa có tin nhắn", "No messages yet");
        }
        if (conversationRow.isOnline) {
            return I18n.t("Đang hoạt động", "Active now");
        }
        return I18n.t("Chưa có tin nhắn", "No messages yet");
    }
    subtitleColor: conversationRow.isTyping ? Theme.zaloBlue
                  : (conversationRow.draft !== "" && conversationRow.id !== ZaloClient.currentConversationId) ? Theme.badgeRed
                  : (conversationRow.lastMessage === "" && conversationRow.isOnline) ? Theme.onlineGreen
                  : (conversationRow.unreadCount > 0 ? ThemeManager.textColor : ThemeManager.secondaryTextColor)

    ListView.onPooled: {
        conversationRow.reusing = true;
        conversationRow.swipeX = 0;
    }
    ListView.onReused: conversationRow.reusing = false

    onPrimaryClicked: function(modifiers: int): void {
        if (conversationRow.selectionMode && (modifiers & Qt.ShiftModifier)) {
            conversationRow.rangePickRequested(conversationRow.id);
            return;
        }
        if (conversationRow.selectionMode || (modifiers & Qt.ControlModifier)) {
            conversationRow.pickToggled(conversationRow.id);
            return;
        }
        conversationRow.openRequested(conversationRow.id, conversationRow.name, conversationRow.avatarUrl);
    }

    component SwipeAction: Rectangle {
        id: swipeAction
        property string iconName: ""
        property string label: ""
        signal activated()

        ZIcon {
            anchors.horizontalCenter: swipeAction.horizontalCenter
            anchors.top: swipeAction.top
            anchors.topMargin: Theme.dp(10)
            name: swipeAction.iconName
            size: 20
            color: "#FFFFFF"
        }
        ZText {
            anchors.left: swipeAction.left
            anchors.right: swipeAction.right
            anchors.bottom: swipeAction.bottom
            anchors.bottomMargin: Theme.dp(8)
            anchors.leftMargin: Theme.dp(4)
            anchors.rightMargin: Theme.dp(4)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: swipeAction.label
            color: "#FFFFFF"
            font.pixelSize: Theme.fontSmall
        }
        MouseArea {
            anchors.fill: parent
            onClicked: swipeAction.activated()
        }
    }

    Loader {
        anchors.right: conversationRow.right
        anchors.top: conversationRow.top
        anchors.bottom: conversationRow.bottom
        anchors.topMargin: Theme.dp(4)
        anchors.bottomMargin: Theme.dp(4)
        active: conversationRow.swipeX < 0
        visible: active
        sourceComponent: Row {
            objectName: "conversationSwipeActions"

            SwipeAction {
                objectName: "swipePinAction"
                width: conversationRow.swipeActionWidth
                height: conversationRow.height - Theme.dp(8)
                color: Theme.zaloBlue
                iconName: "pin"
                label: conversationRow.isPinned ? I18n.t("Bỏ ghim", "Unpin") : I18n.t("Ghim", "Pin")
                onActivated: {
                    conversationRow.swipeX = 0;
                    ZaloClient.conversationActions.pinConversation(conversationRow.id);
                }
            }

            SwipeAction {
                id: swipeMuteAction
                objectName: "swipeMuteAction"
                width: conversationRow.swipeActionWidth
                height: conversationRow.height - Theme.dp(8)
                color: Theme.badgeRed
                iconName: conversationRow.isMuted ? "bell" : "bell_off"
                label: conversationRow.isMuted ? I18n.t("Bật thông báo", "Unmute") : I18n.t("Tắt thông báo", "Mute")
                onActivated: {
                    conversationRow.swipeX = 0;
                    if (conversationRow.isMuted) {
                        ZaloClient.conversationActions.muteConversationFor(conversationRow.id, 0);
                        return;
                    }
                    const p = swipeMuteAction.mapToItem(conversationRow, swipeMuteAction.width / 2, swipeMuteAction.height / 2);
                    conversationRow.contextMenuRequested(p.x, p.y);
                }
            }

            SwipeAction {
                objectName: "swipeArchiveAction"
                visible: ZaloClient.serverSettings.splitPriorityInbox
                width: conversationRow.swipeActionWidth
                height: conversationRow.height - Theme.dp(8)
                color: ThemeManager.secondaryTextColor
                iconName: "archive"
                label: conversationRow.isArchived
                       ? I18n.t("Hội thoại chính", "Main chats")
                       : I18n.t("Hội thoại khác", "Other chats")
                onActivated: {
                    conversationRow.swipeX = 0;
                    ZaloClient.conversationActions.archiveConversation(conversationRow.id, !conversationRow.isArchived);
                }
            }
        }
    }
}
