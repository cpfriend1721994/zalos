pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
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
    property bool messageHasCoords: false
    property real messageLat: 0
    property real messageLng: 0
    property int messageBankBin: 0
    property string messageBankName: ""
    property string messageBankAccount: ""
    property string messageBankHolder: ""
    signal viewerRequested(string msgId)
    signal selectionRequested(string msgId)
    signal quickMessageRequested(string text)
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
    readonly property bool inMyDocs: ZaloClient.currentConversationId === ZaloClient.myCloudId
    readonly property bool isBankCardSavable: messageMenu.messageType === "bankcard"
                                              && (messageMenu.messageBankAccount !== "" || messageMenu.messageBankBin > 0)
    readonly property bool hasMapSubmenu: messageMenu.messageType === "location" && messageMenu.messageHasCoords

    function buildBankPrefill(): string {
        if (!messageMenu.isBankCardSavable) return messageMenu.messageText;
        const bankLabel = messageMenu.messageBankBin > 0
                          ? ZaloClient.bankDirectory.shortName(messageMenu.messageBankBin)
                          : "";
        const bank = bankLabel !== "" ? bankLabel : messageMenu.messageBankName;
        let out = bank;
        if (messageMenu.messageBankAccount !== "") {
            out = out !== "" ? (out + " " + messageMenu.messageBankAccount) : messageMenu.messageBankAccount;
        }
        if (messageMenu.messageBankHolder !== "") {
            out = out !== "" ? (out + " " + messageMenu.messageBankHolder) : messageMenu.messageBankHolder;
        }
        return out !== "" ? out : messageMenu.messageText;
    }

    function positionMapSubMenu(): void {
        if (!messageMenu.hasMapSubmenu) return;
        const sub = mapSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const gap = Theme.dp(4);
        const dp6 = Theme.dp(6);
        const overlayW = overlay.width;
        const overlayH = overlay.height;
        const menuOrigin = messageMenu.contentItem.mapToItem(overlay, -messageMenu.leftPadding, 0);
        const parentX = menuOrigin.x;
        const parentW = messageMenu.width;
        const subW = Math.max(sub.width, sub.implicitWidth);
        const subH = Math.max(sub.height, sub.implicitHeight);
        const p = mapMenuRow.mapToItem(overlay, 0, 0);
        const rightX = parentX + parentW + gap;
        const leftX = parentX - subW - gap;
        if (rightX + subW <= overlayW - 8) {
            sub.x = rightX;
        } else if (leftX >= 8) {
            sub.x = leftX;
        } else if (parentW + gap + subW <= overlayW - 16) {
            const shiftedX = Math.max(8, overlayW - 8 - subW - gap - parentW);
            messageMenu.x -= (parentX - shiftedX);
            sub.x = shiftedX + parentW + gap;
        } else {
            sub.x = Math.max(8, Math.min(rightX, overlayW - subW - 8));
        }
        sub.y = Math.max(8, Math.min(p.y - dp6, overlayH - subH - 8));
    }

    function openMapSubMenu(): void {
        if (!messageMenu.hasMapSubmenu) return;
        mapSubMenuLoader.active = true;
        const sub = mapSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        const subOpened = sub.opened;
        messageMenu.positionMapSubMenu();
        if (!subOpened) {
            sub.open();
            messageMenu.positionMapSubMenu();
        }
    }

    function closeMapSubMenu(): void {
        const sub = mapSubMenuLoader.item as ZPopupMenu;
        if (sub !== null) sub.close();
    }

    onClosed: messageMenu.closeMapSubMenu()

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
                    ReactionOptionView {
                        id: reactView
                        source: reactItem.modelData
                    }
                    required property var modelData
                    width: Theme.dp(32)
                    height: Theme.dp(32)
                    radius: width / 2
                    color: reactMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    Text { anchors.centerIn: parent; text: reactView.emoji; font.family: Theme.fontFamily; font.pixelSize: Theme.fontTitle }
                    MouseArea {
                        id: reactMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { ZaloClient.reactToMessage(messageMenu.msgId, reactView.key); messageMenu.close(); }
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
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl !== ""
            icon: "zoom_in"
            label: I18n.t("Xem ảnh", "View picture")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: (messageMenu.messageType === "video"
                      || (messageMenu.messageType === "file"
                          && ZaloClient.isVideoFileName(messageMenu.messageText || messageMenu.messageUrl)))
                     && messageMenu.messageUrl !== ""
            icon: "play"
            label: I18n.t("Xem video", "Watch video")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl !== ""
            icon: "copy"
            label: I18n.t("Sao chép ảnh", "Copy picture")
            onTriggered: { ZaloClient.copyImage(messageMenu.messageUrl); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl !== ""
            icon: "download"
            label: I18n.t("Lưu ảnh về máy", "Save picture")
            onTriggered: { messageMenu.saveImageRequested(); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuQuickMessageRow"
            visible: messageMenu.messageType === "text" && messageMenu.messageText !== ""
            icon: "quick_message"
            label: I18n.t("Tạo tin nhắn nhanh", "Create quick message")
            onTriggered: { messageMenu.quickMessageRequested(messageMenu.messageText); messageMenu.close(); }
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
                     && messageMenu.messageUrl !== ""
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
            visible: messageMenu.canCopy && messageMenu.messageText !== ""
            icon: "copy"
            label: I18n.t("Sao chép", "Copy")
            onTriggered: { ZaloClient.copyText(messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuSaveBankRow"
            visible: messageMenu.isBankCardSavable || messageMenu.bankHintCount > 0
            icon: "bank"
            label: messageMenu.isBankCardSavable
                   ? I18n.t("Lưu tài khoản ngân hàng", "Save bank account")
                   : I18n.t("Lưu tài khoản ngân hàng trong tin nhắn", "Save bank account from message")
            onTriggered: { ZaloClient.ui.openBankAccounts(messageMenu.buildBankPrefill()); messageMenu.close(); }
        }
        ZMenuRow {
            id: mapMenuRow
            objectName: "menuChooseMapRow"
            visible: messageMenu.hasMapSubmenu
            icon: "location"
            label: I18n.t("Chọn bản đồ", "Choose map")
            hasSubmenu: true
            onTriggered: messageMenu.openMapSubMenu()
            HoverHandler {
                onHoveredChanged: {
                    if (hovered && messageMenu.opened) messageMenu.openMapSubMenu();
                }
            }
        }
        ZMenuRow {
            objectName: "menuForwardRow"
            visible: messageMenu.canForward
            icon: "forward"
            label: I18n.t("Chuyển tiếp", "Forward")
            onTriggered: { ZaloClient.openForwardModal(messageMenu.msgId, messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuSaveToDocsRow"
            visible: messageMenu.canForward && ZaloClient.myCloudId !== ""
                     && ZaloClient.currentConversationId !== ZaloClient.myCloudId
            icon: "my_docs"
            label: I18n.t("Lưu vào Tài liệu của tôi", "Save to My Documents")
            onTriggered: { ZaloClient.forwardMessage(ZaloClient.myCloudId, messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuShareRow"
            visible: messageMenu.canForward && messageMenu.isServerMessage
            icon: "forward"
            label: I18n.t("Chia sẻ", "Share")
            onTriggered: { ZaloClient.openShareModal(messageMenu.msgId, messageMenu.messageText); messageMenu.close(); }
        }
        ZMenuRow {
            id: pinMenuRow
            readonly property bool pinned: ZaloClient.pins.pins.length >= 0 && ZaloClient.pins.isPinned(messageMenu.msgId)
            visible: !ZaloClient.currentConversationIsCloud && (messageMenu.canReply || pinMenuRow.pinned)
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
            visible: messageMenu.isServerMessage && messageMenu.messageIsMine === true && !messageMenu.inMyDocs
                     && messageMenu.messageType !== "call" && ZaloClient.canRecall(messageMenu.msgId)
            icon: "undo"
            danger: true
            label: I18n.t("Thu hồi", "Recall")
            onTriggered: { ZaloClient.recallMessage(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.messageIsMine !== true
                     && messageMenu.messageType !== "call"
            icon: "flag"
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
            objectName: "deleteForMeRow"
            label: !messageMenu.inMyDocs ? I18n.t("Xóa chỉ ở phía tôi", "Delete for me")
                   : (messageMenu.messageType === "file" ? I18n.t("Xóa tệp", "Delete file")
                                                         : I18n.t("Xóa tin nhắn", "Delete message"))
            onTriggered: { ZaloClient.deleteMessageForMe(messageMenu.msgId); messageMenu.close(); }
        }
    }
    ListModel {
        id: mapProvidersModel
        ListElement { provider: "google"; title: "Google Maps"; iconName: "map_google" }
        ListElement { provider: "apple"; title: "Apple Maps"; iconName: "map_apple" }
        ListElement { provider: "osm"; title: "OpenStreetMap"; iconName: "map_osm" }
        ListElement { provider: "here"; title: "HERE WeGo"; iconName: "map_here" }
        ListElement { provider: "waze"; title: "Waze"; iconName: "map_waze" }
        ListElement { provider: "vietmap"; title: "Vietmap"; iconName: "map_vietmap" }
    }

    Loader {
        id: mapSubMenuLoader
        active: false
        sourceComponent: mapSubMenuComponent
    }

    Component {
        id: mapSubMenuComponent
        ZPopupMenu {
            id: mapSubMenu
            objectName: "messageMapSubMenu"
            parent: T.Overlay.overlay
            modal: false
            focus: false
            minMenuWidth: Theme.dp(180)
            closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
            onWidthChanged: if (mapSubMenu.opened) messageMenu.positionMapSubMenu()
            onHeightChanged: if (mapSubMenu.opened) messageMenu.positionMapSubMenu()
            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                Repeater {
                    model: mapProvidersModel
                    delegate: ZMenuRow {
                        id: mapRow
                        required property string provider
                        required property string title
                        required property string iconName
                        objectName: "mapSubItem_" + mapRow.provider
                        icon: mapRow.iconName
                        label: mapRow.title
                        onTriggered: {
                            ZaloClient.openLocationInMap(mapRow.provider, messageMenu.messageLat,
                                                         messageMenu.messageLng, messageMenu.messageText,
                                                         messageMenu.messageUrl);
                            mapSubMenu.close();
                            messageMenu.close();
                        }
                    }
                }
            }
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
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review.")
        }
    }
}
