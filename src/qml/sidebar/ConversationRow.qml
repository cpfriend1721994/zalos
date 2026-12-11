pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: conversationRow

    required property string id
    required property string name
    required property string avatarUrl
    required property bool isOnline
    required property bool isGroup
    required property int memberCount
    required property var memberAvatars
    required property int unreadCount
    required property bool hasUnreadMention
    required property bool isPinned
    required property bool isMuted
    required property bool isHidden
    required property bool isOfficial
    required property bool isTyping
    required property string draft
    required property string lastMessage
    required property string senderPrefix
    required property string tag
    required property string tagColor
    required property double lastTs
    required property string timestamp
    required property int labelId
    required property real listWidth
    required property int rowHeight
    required property bool shortWindow
    required property double now
    required property double initialNow

    signal openRequested(string convId, string convName, string convAvatar)
    signal contextMenuRequested(real x, real y)

    property bool reusing: false

    ListView.onPooled: conversationRow.reusing = true
    ListView.onReused: conversationRow.reusing = false

    function relativeTime(ts: real, fallback: string, nowMs: double): string {
        if (!ts || ts < 946684800000) return fallback || "";
        var diffMin = Math.floor((nowMs - ts) / 60000);
        if (diffMin < 1) return I18n.t("Vừa xong", "Now");
        if (diffMin < 60) return diffMin + I18n.t(" phút", " min");
        var diffHour = Math.floor(diffMin / 60);
        if (diffHour < 24) return diffHour + I18n.t(" giờ", " h");
        var diffDay = Math.floor(diffHour / 24);
        if (diffDay < 7) return diffDay + I18n.t(" ngày", " d");
        return TextUtils.formatLocalTime(ts, "dd/MM");
    }

    width: listWidth
    height: rowHeight
    color: "transparent"

    Item {
        id: rowBackground
        readonly property bool selected: ZaloClient.currentConversationId === conversationRow.id
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        anchors.topMargin: 2
        anchors.bottomMargin: 2

        Rectangle {
            anchors.fill: parent
            radius: 8
            color: ThemeManager.pinnedColor
            opacity: conversationRow.isPinned && !rowBackground.selected && !mouseArea.containsMouse ? 1 : 0
            visible: opacity > 0
            Behavior on opacity {
                enabled: !conversationRow.reusing
                NumberAnimation { duration: 130 }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 8
            color: ThemeManager.hoverColor
            opacity: mouseArea.containsMouse && !rowBackground.selected ? 1 : 0
            visible: opacity > 0
            Behavior on opacity {
                enabled: !conversationRow.reusing
                NumberAnimation { duration: 130 }
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 8
            color: ThemeManager.selectedColor
            opacity: rowBackground.selected ? 1 : 0
            visible: opacity > 0
            Behavior on opacity {
                enabled: !conversationRow.reusing
                NumberAnimation { duration: 130 }
            }
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                conversationRow.contextMenuRequested(mouse.x, mouse.y);
                return;
            }
            conversationRow.openRequested(conversationRow.id, conversationRow.name, conversationRow.avatarUrl);
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 12

        ZAvatar {
            Layout.alignment: Qt.AlignVCenter
            size: conversationRow.shortWindow ? 40 : 48
            avatarUrl: conversationRow.avatarUrl
            name: conversationRow.name
            isOnline: conversationRow.isOnline
            isGroup: conversationRow.isGroup
            isVerified: conversationRow.isOfficial
            memberCount: conversationRow.memberCount
            memberAvatars: conversationRow.memberAvatars
            showStatusDot: !conversationRow.isGroup && !conversationRow.isOfficial
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(20)

                Text {
                    text: conversationRow.name !== ""
                          ? conversationRow.name
                          : (conversationRow.isGroup ? I18n.t("Nhóm chưa đặt tên", "Unnamed group") : I18n.t("Người dùng Zalo", "Zalo user"))
                    textFormat: Text.PlainText
                    font.family: Theme.fontFamily
                    font.weight: (conversationRow.unreadCount > 0) ? Font.DemiBold : Font.Normal
                    font.pixelSize: Theme.fontBodyLarge
                    color: ThemeManager.textColor
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }

                Text {
                    textFormat: Text.PlainText
                    visible: text !== ""
                    text: conversationRow.relativeTime(conversationRow.lastTs, conversationRow.timestamp,
                                                       (conversationRow.initialNow - conversationRow.lastTs) < 604800000 ? conversationRow.now : conversationRow.initialNow)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: conversationRow.unreadCount > 0 ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(18)
                spacing: Theme.dp(6)

                Text {
                    text: {
                        if (conversationRow.isHidden) return I18n.t("Trò chuyện ẩn", "Hidden conversation");
                        if (conversationRow.isTyping) return I18n.t("Đang soạn tin...", "Typing...");
                        if (ZaloClient.antiPeeking && !mouseArea.containsMouse) return I18n.t("Nội dung đang được ẩn", "Content hidden");
                        if (conversationRow.draft !== "" && conversationRow.id !== ZaloClient.currentConversationId) {
                            return I18n.t("[Bản nháp] ", "[Draft] ") + TextUtils.flattenLines(conversationRow.draft);
                        }
                        if (conversationRow.lastMessage !== "") {
                            return TextUtils.flattenLines(TextUtils.localizeNotice((conversationRow.senderPrefix ? conversationRow.senderPrefix : "") + conversationRow.lastMessage,
                                                                                   I18n.currentLanguage === "en"));
                        }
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
                    textFormat: Text.PlainText
                    font.italic: conversationRow.isTyping
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: conversationRow.isTyping ? Theme.zaloBlue
                         : (conversationRow.draft !== "" && conversationRow.id !== ZaloClient.currentConversationId) ? Theme.badgeRed
                         : (conversationRow.lastMessage === "" && conversationRow.isOnline) ? Theme.onlineGreen
                         : (conversationRow.unreadCount > 0 ? ThemeManager.textColor : ThemeManager.secondaryTextColor)
                    font.weight: Font.Normal
                    elide: Text.ElideRight
                    wrapMode: Text.NoWrap
                    maximumLineCount: 1
                    Layout.fillWidth: true
                }

                Rectangle {
                    id: tagPill
                    objectName: "convTagPill"
                    visible: conversationRow.tag !== ""
                    readonly property real pillWidth: Math.min(tagText.implicitWidth + Theme.dp(8), Theme.dp(96))
                    Layout.preferredWidth: pillWidth
                    Layout.minimumWidth: pillWidth
                    Layout.maximumWidth: pillWidth
                    Layout.preferredHeight: Theme.dp(16)
                    Layout.alignment: Qt.AlignVCenter
                    radius: Theme.dp(3)
                    color: conversationRow.tagColor !== "" ? conversationRow.tagColor : Theme.zaloBlue

                    Text {
                        id: tagText
                        objectName: "convTagText"
                        anchors.verticalCenter: tagPill.verticalCenter
                        anchors.left: tagPill.left
                        anchors.right: tagPill.right
                        anchors.leftMargin: Theme.dp(4)
                        anchors.rightMargin: Theme.dp(4)
                        horizontalAlignment: Text.AlignHCenter
                        text: conversationRow.tag ? conversationRow.tag : ""
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontMicro
                        font.weight: Font.DemiBold
                        color: "#FFFFFF"
                    }
                }

                ZIcon {
                    name: "bell_off"
                    size: 12
                    visible: conversationRow.isMuted
                    color: ThemeManager.secondaryTextColor
                }

                ZIcon {
                    name: "pin"
                    size: 12
                    visible: conversationRow.isPinned
                    color: ThemeManager.secondaryTextColor
                }

                Rectangle {
                    objectName: "mentionBadge"
                    Layout.preferredWidth: Theme.dp(20)
                    Layout.minimumWidth: Theme.dp(20)
                    Layout.preferredHeight: Theme.dp(20)
                    Layout.alignment: Qt.AlignVCenter
                    radius: Theme.dp(10)
                    color: Theme.zaloBlue
                    visible: conversationRow.hasUnreadMention && conversationRow.unreadCount > 0
                    Text {
                        anchors.centerIn: parent
                        text: "@"
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        font.weight: Font.DemiBold
                        color: "#FFFFFF"
                    }
                }

                Rectangle {
                    objectName: "convUnreadBadge"
                    readonly property real badgeWidth: Math.max(unreadBadgeText.implicitWidth + Theme.dp(10), Theme.dp(20))
                    Layout.preferredWidth: badgeWidth
                    Layout.minimumWidth: badgeWidth
                    Layout.preferredHeight: Theme.dp(20)
                    Layout.alignment: Qt.AlignVCenter
                    radius: Theme.dp(10)
                    color: Theme.badgeRed
                    visible: conversationRow.unreadCount > 0
                    scale: conversationRow.unreadCount > 0 ? 1.0 : 0.0
                    Behavior on scale {
                        enabled: !conversationRow.reusing
                        NumberAnimation { duration: 180; easing.type: Easing.OutBack }
                    }

                    Text {
                        textFormat: Text.PlainText
                        id: unreadBadgeText
                        anchors.centerIn: parent
                        text: conversationRow.unreadCount > 99 ? "99+" : conversationRow.unreadCount
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: "#FFFFFF"
                    }
                }
            }
        }
    }
}
