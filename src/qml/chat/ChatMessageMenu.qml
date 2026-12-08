pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: messageMenu
    required property ZTextArea input
    property string messageId: ""
    property string messageText: ""
    property bool messageIsMine: false
    readonly property int bankHintCount: TextUtils.hasSixDigits(messageText) ? ZaloClient.bankHintCount(messageText) : 0
    property string messageType: ""
    property string messageUrl: ""
    signal viewerRequested(string msgId)
    signal selectionRequested(string msgId)
    signal saveImageRequested()
    signal saveFileRequested()
    signal deleteForEveryoneRequested(string msgId)
    property bool canModerate: false
    property bool canReact: false
    property bool canReply: false
    property bool canForward: false
    property bool canCopy: false

    readonly property string msgId: messageMenu.messageId
    readonly property bool isServerMessage: ZaloClient.isServerMessageId(msgId)

    contentItem: ColumnLayout {
        spacing: Theme.dp(2)

        RowLayout {
            objectName: "menuReactionStrip"
            visible: messageMenu.canReact
            Layout.fillWidth: true
            Layout.bottomMargin: 4
            spacing: 0

            Rectangle {
                id: reactPrev
                readonly property bool usable: !reactList.atXBeginning
                Layout.preferredWidth: Theme.dp(20)
                Layout.preferredHeight: Theme.dp(32)
                radius: Theme.dp(10)
                color: reactPrevMouse.containsMouse && usable ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                opacity: usable ? 1.0 : 0.3
                ZIcon { anchors.centerIn: parent; name: "chevron_left"; size: 16; color: ThemeManager.secondaryTextColor }
                MouseArea {
                    id: reactPrevMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: reactPrev.usable
                    cursorShape: Qt.PointingHandCursor
                    onClicked: reactList.scrollBy(-3)
                }
            }

            ListView {
                id: reactList
                Layout.preferredWidth: 6 * Theme.dp(34)
                Layout.preferredHeight: Theme.dp(32)
                orientation: ListView.Horizontal
                clip: true
                spacing: Theme.dp(2)
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.reactionList()
                function scrollBy(items: int): void {
                    const target = Math.max(0, Math.min(reactList.contentWidth - reactList.width,
                                                        reactList.contentX + items * Theme.dp(34)));
                    reactScroll.to = target;
                    reactScroll.restart();
                }
                NumberAnimation { id: reactScroll; target: reactList; property: "contentX"; duration: 180; easing.type: Easing.OutCubic }
                delegate: Rectangle {
                    id: reactItem
                    required property var modelData
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: reactMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    Text { anchors.centerIn: parent; text: JsonField.str(reactItem.modelData, "emoji"); font.family: Theme.fontFamily; font.pixelSize: Theme.fontTitle }
                    MouseArea {
                        id: reactMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { ZaloClient.reactToMessage(messageMenu.msgId, JsonField.str(reactItem.modelData, "key")); messageMenu.close(); }
                    }
                }
            }

            Rectangle {
                id: reactNext
                readonly property bool usable: !reactList.atXEnd
                Layout.preferredWidth: Theme.dp(20)
                Layout.preferredHeight: Theme.dp(32)
                radius: Theme.dp(10)
                color: reactNextMouse.containsMouse && usable ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                opacity: usable ? 1.0 : 0.3
                ZIcon { anchors.centerIn: parent; name: "chevron_right"; size: 16; color: ThemeManager.secondaryTextColor }
                MouseArea {
                    id: reactNextMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: reactNext.usable
                    cursorShape: Qt.PointingHandCursor
                    onClicked: reactList.scrollBy(3)
                }
            }
        }

        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl.length > 0
            icon: "zoom_in"
            label: I18n.t("Xem ảnh", "View picture")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: (messageMenu.messageType === "video"
                      || (messageMenu.messageType === "file"
                          && ZaloClient.isVideoFileName(messageMenu.messageText || messageMenu.messageUrl)))
                     && messageMenu.messageUrl.length > 0
            icon: "play"
            label: I18n.t("Xem video", "Watch video")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl.length > 0
            icon: "copy"
            label: I18n.t("Sao chép ảnh", "Copy picture")
            onTriggered: { ZaloClient.copyImage(messageMenu.messageUrl); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl.length > 0
            icon: "download"
            label: I18n.t("Lưu ảnh về máy", "Save picture")
            onTriggered: { messageMenu.saveImageRequested(); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "selectMessagesRow"
            visible: messageMenu.isServerMessage
            icon: "check"
            label: I18n.t("Chọn nhiều tin nhắn", "Select messages")
            onTriggered: { messageMenu.selectionRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "saveFileAsRow"
            visible: (messageMenu.messageType === "file" || messageMenu.messageType === "video")
                     && messageMenu.messageUrl.length > 0
            icon: "download"
            label: I18n.t("Lưu thành…", "Save as…")
            onTriggered: { messageMenu.saveFileRequested(); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuReplyRow"
            visible: messageMenu.canReply
            icon: "reply"
            label: I18n.t("Trả lời", "Reply")
            onTriggered: { ZaloClient.setReplyTarget(messageMenu.msgId); messageMenu.close(); messageMenu.input.forceActiveFocus(); }
        }
        ZMenuRow {
            visible: messageMenu.canCopy && messageMenu.messageText.length > 0
            icon: "copy"
            label: I18n.t("Sao chép", "Copy")
            onTriggered: { ZaloClient.copyText(messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuSaveBankRow"
            visible: messageMenu.bankHintCount > 0
            icon: "bank"
            label: I18n.t("Lưu tài khoản ngân hàng trong tin nhắn", "Save bank account from message")
            onTriggered: { ZaloClient.ui.openBankAccounts(messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuForwardRow"
            visible: messageMenu.canForward
            icon: "forward"
            label: I18n.t("Chuyển tiếp", "Forward")
            onTriggered: { ZaloClient.openForwardModal(messageMenu.msgId, messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            id: pinMenuRow
            readonly property bool pinned: ZaloClient.pins.pins.length >= 0 && ZaloClient.pins.isPinned(messageMenu.msgId)
            visible: messageMenu.canReply || pinMenuRow.pinned
            icon: "pin"
            label: pinMenuRow.pinned ? I18n.t("Bỏ ghim tin nhắn", "Unpin message") : I18n.t("Ghim tin nhắn", "Pin message")
            onTriggered: {
                if (pinMenuRow.pinned) ZaloClient.pins.unpinMessage(messageMenu.msgId);
                else ZaloClient.pins.pinMessage(messageMenu.msgId);
                messageMenu.close();
            }
        }
        ZMenuDivider {
            visible: messageMenu.isServerMessage
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.messageIsMine === true
                     && ZaloClient.canRecall(messageMenu.msgId)
            icon: "undo"
            danger: true
            label: I18n.t("Thu hồi", "Recall")
            onTriggered: { ZaloClient.recallMessage(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.messageIsMine !== true
            icon: "shield"
            danger: true
            label: I18n.t("Báo cáo vi phạm", "Report abuse")
            onTriggered: {
                messageMenu.close();
                reportMessageConfirm.open();
            }
        }
        ZMenuRow {
            objectName: "deleteForEveryoneRow"
            visible: messageMenu.isServerMessage && messageMenu.canModerate && messageMenu.messageIsMine !== true
            icon: "trash"
            danger: true
            label: I18n.t("Xóa với mọi người", "Delete for everyone")
            onTriggered: { messageMenu.close(); messageMenu.deleteForEveryoneRequested(messageMenu.msgId); }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage
            icon: "trash"
            danger: true
            label: I18n.t("Xóa chỉ ở phía tôi", "Delete for me")
            onTriggered: { ZaloClient.deleteMessageForMe(messageMenu.msgId); messageMenu.close(); }
        }
    }
    ZConfirmDialog {
        id: reportMessageConfirm
        objectName: "reportMessageConfirmDialog"
        maxWidth: 340
        danger: true
        title: I18n.t("Báo cáo tin nhắn này?", "Report this message?")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, ZaloClient.currentConversationIsGroup, 0, messageMenu.messageText)
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
    }
}
