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
    readonly property int bankHintCount: TextUtils.hasSixDigits(messageText) ? ZaloClient.bankAccounts.hintCount(messageText) : 0
    property string messageType: ""
    property string messageUrl: ""
    property int albumCount: 0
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
    signal translateRequested(string msgId, string text)
    signal saveImageRequested()
    signal saveFileRequested()
    signal deleteForEveryoneRequested(string msgId)
    property bool canModerate: false
    property bool canReact: false
    property bool canReply: false
    property bool canForward: false
    property bool canCopy: false
    property bool tonightReminderOk: false

    readonly property string msgId: messageMenu.messageId
    readonly property bool isServerMessage: ZaloClient.isServerMessageId(msgId)
    readonly property bool inMyDocs: ZaloClient.currentConversationId === ZaloClient.myCloudId
    readonly property bool isBankCardSavable: messageMenu.messageType === "bankcard"
                                              && (messageMenu.messageBankAccount !== "" || messageMenu.messageBankBin > 0)
    readonly property bool canTranslate: ZaloClient.translator.enabled && messageMenu.canCopy
                                         && (messageMenu.messageType === "text" || messageMenu.messageType === "image"
                                             || messageMenu.messageType === "video" || messageMenu.messageType === "link")
                                         && messageMenu.messageText !== ""
    readonly property bool isTranslated: ZaloClient.translator.revision >= 0
                                         && ZaloClient.translator.stateOf(messageMenu.msgId) === "done"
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

    function placeSubMenu(sub: ZPopupMenu, row: Item): void {
        const overlay = T.Overlay.overlay;
        if (overlay === null) return;
        const overlap = -Theme.dp(4);
        PopupPlacement.placeSubMenuAt(sub, messageMenu.background, row, overlay, overlap);
    }

    function positionMapSubMenu(): void {
        if (!messageMenu.hasMapSubmenu) return;
        const sub = mapSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        messageMenu.placeSubMenu(sub, mapMenuRow);
    }

    function openReminderSubMenu(): void {
        messageMenu.tonightReminderOk = ZaloClient.reminderBoard.presetAvailable("tonight");
        reminderSubMenuLoader.active = true;
        const sub = reminderSubMenuLoader.item as ZPopupMenu;
        if (sub === null) return;
        const subOpened = sub.opened;
        messageMenu.placeSubMenu(sub, reminderMenuRow);
        if (!subOpened) {
            sub.open();
            messageMenu.placeSubMenu(sub, reminderMenuRow);
        }
    }

    function closeReminderSubMenu(): void {
        const sub = reminderSubMenuLoader.item as ZPopupMenu;
        if (sub !== null) sub.close();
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

    onClosed: {
        messageMenu.closeMapSubMenu();
        messageMenu.closeReminderSubMenu();
    }

    contentItem: ColumnLayout {
        spacing: Theme.dp(2)

        ZMenuRow {
            objectName: "selectMessagesRow"
            visible: messageMenu.isServerMessage
            icon: "check"
            label: I18n.t("Chọn nhiều tin nhắn", "Select messages")
            onTriggered: { messageMenu.selectionRequested(messageMenu.msgId); messageMenu.close(); }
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
                          && ZaloClient.files.isVideoName(messageMenu.messageText || messageMenu.messageUrl)))
                     && messageMenu.messageUrl !== ""
            icon: "play"
            label: I18n.t("Xem video", "Watch video")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl !== ""
            icon: "copy"
            label: I18n.t("Sao chép ảnh", "Copy picture")
            onTriggered: { ZaloClient.mediaSaver.copyImage(messageMenu.messageUrl); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.messageType === "image" && messageMenu.messageUrl !== ""
            icon: "download"
            label: I18n.t("Lưu ảnh về máy", "Save picture")
            onTriggered: { messageMenu.saveImageRequested(); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "saveAlbumRow"
            visible: messageMenu.messageType === "image" && messageMenu.albumCount > 1
            icon: "download"
            label: I18n.t("Lưu tất cả " + messageMenu.albumCount + " ảnh", "Save all " + messageMenu.albumCount + " pictures")
            onTriggered: { ZaloClient.mediaSaver.saveAlbum(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuQuickMessageRow"
            visible: messageMenu.messageType === "text" && messageMenu.messageText !== ""
            icon: "quick_message"
            label: I18n.t("Tạo tin nhắn nhanh", "Create quick message")
            onTriggered: { messageMenu.quickMessageRequested(messageMenu.messageText); messageMenu.close(); }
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
            objectName: "menuTranslateRow"
            visible: messageMenu.canTranslate
            icon: "translate"
            label: messageMenu.isTranslated ? I18n.t("Ẩn bản dịch", "Hide translation") : I18n.t("Dịch", "Translate")
            onTriggered: {
                if (messageMenu.isTranslated) ZaloClient.translator.hide(messageMenu.msgId);
                else messageMenu.translateRequested(messageMenu.msgId, messageMenu.messageText);
                messageMenu.close();
            }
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
            objectName: "menuForwardAlbumRow"
            visible: messageMenu.canForward && messageMenu.messageType === "image" && messageMenu.albumCount > 1
            icon: "forward"
            label: I18n.t("Chuyển tiếp tất cả " + messageMenu.albumCount + " ảnh", "Forward all " + messageMenu.albumCount + " pictures")
            onTriggered: { ZaloClient.openForwardAlbum(messageMenu.msgId, messageMenu.messageText); messageMenu.close(); }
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
            icon: "share"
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
        ZMenuRow {
            id: reminderMenuRow
            objectName: "menuRemindRow"
            visible: messageMenu.messageType === "text" && messageMenu.messageText !== ""
            icon: "reminder"
            label: I18n.t("Nhắc tôi", "Remind me")
            hasSubmenu: true
            onTriggered: messageMenu.openReminderSubMenu()
            HoverHandler {
                onHoveredChanged: {
                    if (hovered && messageMenu.opened) messageMenu.openReminderSubMenu();
                }
            }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.messageIsMine === true && !messageMenu.inMyDocs
                     && messageMenu.messageType !== "call" && ZaloClient.removal.canRecall(messageMenu.msgId)
            icon: "undo"
            danger: true
            label: I18n.t("Thu hồi", "Recall")
            onTriggered: { ZaloClient.removal.recallMessage(messageMenu.msgId); messageMenu.close(); }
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
            onTriggered: { ZaloClient.removal.deleteMessageForMe(messageMenu.msgId); messageMenu.close(); }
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

    Loader {
        id: reminderSubMenuLoader
        active: false
        sourceComponent: reminderSubMenuComponent
    }

    Component {
        id: reminderSubMenuComponent
        ZPopupMenu {
            id: reminderSubMenu
            objectName: "messageReminderSubMenu"
            parent: T.Overlay.overlay
            modal: false
            focus: false
            minMenuWidth: Theme.dp(180)
            closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
            onWidthChanged: if (reminderSubMenu.opened) messageMenu.placeSubMenu(reminderSubMenu, reminderMenuRow)
            onHeightChanged: if (reminderSubMenu.opened) messageMenu.placeSubMenu(reminderSubMenu, reminderMenuRow)
            contentItem: ColumnLayout {
                spacing: Theme.dp(2)
                ZMenuRow {
                    objectName: "reminderPresetTenMinutesRow"
                    label: I18n.t("+10 phút", "In 10 minutes")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tenMinutes"); reminderSubMenu.close(); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetOneHourRow"
                    label: I18n.t("+1 giờ", "In 1 hour")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "oneHour"); reminderSubMenu.close(); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetTonightRow"
                    visible: messageMenu.tonightReminderOk
                    label: I18n.t("Tối nay 21:00", "Tonight at 21:00")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tonight"); reminderSubMenu.close(); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetTomorrowRow"
                    label: I18n.t("Ngày mai 08:00", "Tomorrow at 08:00")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tomorrow"); reminderSubMenu.close(); messageMenu.close(); }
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
        message: I18n.t("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review.")
        okText: I18n.t("Báo cáo", "Report")
        onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, ZaloClient.currentConversationIsGroup, 0, messageMenu.messageText)
    }
}
