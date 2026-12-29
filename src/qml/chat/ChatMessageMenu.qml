pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: messageMenu
    required property ZTextArea input
    property bool canModerate: false
    readonly property MessageMenuMessageView message: MessageMenuMessageView {}
    readonly property MessageMenuInfoView info: MessageMenuInfoView {}
    readonly property int bankHintCount: TextUtils.hasSixDigits(messageMenu.message.text) ? ZaloClient.bankAccounts.hintCount(messageMenu.message.text) : 0
    signal viewerRequested(string msgId)
    signal selectionRequested(string msgId)
    signal quickMessageRequested(string text)
    signal translateRequested(string msgId, string text)
    signal saveImageRequested(string url)
    signal saveFileRequested(string url, string name)
    signal deleteForEveryoneRequested(string msgId)

    readonly property string msgId: messageMenu.message.messageId
    readonly property bool isServerMessage: ZaloClient.isServerMessageId(msgId)
    readonly property bool inMyDocs: ZaloClient.currentConversationId === ZaloClient.myCloudId
    readonly property bool isBankCardSavable: messageMenu.message.messageType === "bankcard"
                                              && (messageMenu.info.bankAccount !== "" || messageMenu.info.bankBin > 0)
    readonly property bool canTranslate: ZaloClient.translator.enabled && messageMenu.info.canCopy
                                         && (messageMenu.message.messageType === "text" || messageMenu.message.messageType === "image"
                                             || messageMenu.message.messageType === "video" || messageMenu.message.messageType === "link")
                                         && messageMenu.message.text !== ""
    readonly property bool isTranslated: ZaloClient.translator.revision >= 0
                                         && ZaloClient.translator.stateOf(messageMenu.msgId) === "done"
    readonly property bool canTranscribe: messageMenu.message.messageType === "voice" && ZaloClient.voiceTranscriber.available
                                          && ZaloClient.voiceTranscriber.acceptsUrl(messageMenu.message.url)
    readonly property bool isTranscribed: ZaloClient.voiceTranscriber.revision >= 0
                                          && ZaloClient.voiceTranscriber.stateOf(messageMenu.msgId) !== ""
    readonly property bool hasMapSubmenu: messageMenu.message.messageType === "location" && messageMenu.info.hasCoords

    function load(msg: var): bool {
        messageMenu.message.source = msg;
        messageMenu.info.source = ZaloClient.chatController.menuInfoFor(messageMenu.message.messageId);
        messageMenu.canModerate = ZaloClient.canModerateCurrent();
        return messageMenu.info.hasMenu;
    }

    function openBankAccounts(): void {
        const prefill = messageMenu.isBankCardSavable
                        ? ZaloClient.chatController.bankPrefill(messageMenu.message.text, Math.round(messageMenu.info.bankBin), messageMenu.info.bankName,
                                                                messageMenu.info.bankAccount, messageMenu.info.bankHolder)
                        : messageMenu.message.text;
        ZaloClient.ui.openBankAccounts(prefill);
    }

    function openReport(): void {
        reportDialogLazy.open();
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
            visible: messageMenu.message.messageType === "image" && messageMenu.message.url !== ""
            icon: "zoom_in"
            label: I18n.t("Xem ảnh", "View picture")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: (messageMenu.message.messageType === "video"
                      || (messageMenu.message.messageType === "file"
                          && ZaloClient.files.isVideoName(messageMenu.message.text || messageMenu.message.url)))
                     && messageMenu.message.url !== ""
            icon: "play"
            label: I18n.t("Xem video", "Watch video")
            onTriggered: { messageMenu.viewerRequested(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.message.messageType === "image" && messageMenu.message.url !== ""
            icon: "copy"
            label: I18n.t("Sao chép ảnh", "Copy picture")
            onTriggered: { ZaloClient.mediaSaver.copyImage(messageMenu.message.url); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.message.messageType === "image" && messageMenu.message.url !== ""
            icon: "download"
            label: I18n.t("Lưu ảnh về máy", "Save picture")
            onTriggered: { messageMenu.saveImageRequested(messageMenu.message.url); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "saveAlbumRow"
            visible: messageMenu.message.messageType === "image" && messageMenu.info.albumCount > 1
            icon: "download"
            label: I18n.t("Lưu tất cả " + messageMenu.info.albumCount + " ảnh", "Save all " + messageMenu.info.albumCount + " pictures")
            onTriggered: { ZaloClient.mediaSaver.saveAlbum(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuQuickMessageRow"
            visible: messageMenu.message.messageType === "text" && messageMenu.message.text !== ""
            icon: "quick_message"
            label: I18n.t("Tạo tin nhắn nhanh", "Create quick message")
            onTriggered: { messageMenu.quickMessageRequested(messageMenu.message.text); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "saveFileAsRow"
            visible: (messageMenu.message.messageType === "file" || messageMenu.message.messageType === "video")
                     && messageMenu.message.url !== ""
            icon: "download"
            label: I18n.t("Lưu thành…", "Save as…")
            onTriggered: { messageMenu.saveFileRequested(messageMenu.message.url, messageMenu.message.messageType === "file" ? messageMenu.message.text : ""); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuReplyRow"
            visible: messageMenu.info.canReply
            icon: "reply"
            label: I18n.t("Trả lời", "Reply")
            onTriggered: { ZaloClient.setReplyTarget(messageMenu.msgId); messageMenu.close(); messageMenu.input.forceActiveFocus(); }
        }
        ZMenuRow {
            objectName: "menuCopyRow"
            visible: messageMenu.info.canCopy && messageMenu.message.text !== ""
            icon: "copy"
            label: messageMenu.message.selection !== "" ? I18n.t("Sao chép đoạn chọn", "Copy selection") : I18n.t("Sao chép", "Copy")
            onTriggered: {
                ZaloClient.copyText(messageMenu.message.selection !== "" ? messageMenu.message.selection : messageMenu.message.text);
                messageMenu.close();
            }
        }
        ZMenuRow {
            objectName: "menuTranslateRow"
            visible: messageMenu.canTranslate
            icon: "translate"
            label: messageMenu.isTranslated ? I18n.t("Ẩn bản dịch", "Hide translation") : I18n.t("Dịch", "Translate")
            onTriggered: {
                if (messageMenu.isTranslated) ZaloClient.translator.hide(messageMenu.msgId);
                else messageMenu.translateRequested(messageMenu.msgId, messageMenu.message.text);
                messageMenu.close();
            }
        }
        ZMenuRow {
            objectName: "menuTranscribeRow"
            visible: messageMenu.canTranscribe
            icon: "format_text"
            label: messageMenu.isTranscribed ? I18n.t("Ẩn văn bản", "Hide text") : I18n.t("Chuyển thành văn bản", "Convert to text")
            onTriggered: {
                if (messageMenu.isTranscribed) ZaloClient.voiceTranscriber.hide(messageMenu.msgId);
                else ZaloClient.voiceTranscriber.transcribe(messageMenu.msgId, messageMenu.message.url);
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
            onTriggered: { messageMenu.openBankAccounts(); messageMenu.close(); }
        }
        ZSubMenuRow {
            objectName: "menuChooseMapRow"
            owner: messageMenu
            hoverOpens: messageMenu.opened
            visible: messageMenu.hasMapSubmenu
            icon: "location"
            label: I18n.t("Chọn bản đồ", "Choose map")
            submenu: ZSubMenu {
                objectName: "messageMapSubMenu"
                closeOnLeave: false
                minMenuWidth: Theme.dp(180)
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
                            ZaloClient.links.openLocationInMap(mapRow.provider, messageMenu.info.lat,
                                                         messageMenu.info.lng, messageMenu.message.text,
                                                         messageMenu.message.url);
                            messageMenu.close();
                        }
                    }
                }
            }
        }
        ZMenuRow {
            objectName: "menuForwardRow"
            visible: messageMenu.info.canForward
            icon: "forward"
            label: I18n.t("Chuyển tiếp", "Forward")
            onTriggered: { ZaloClient.openForwardModal(messageMenu.msgId, messageMenu.message.text); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuForwardAlbumRow"
            visible: messageMenu.info.canForward && messageMenu.message.messageType === "image" && messageMenu.info.albumCount > 1
            icon: "forward"
            label: I18n.t("Chuyển tiếp tất cả " + messageMenu.info.albumCount + " ảnh", "Forward all " + messageMenu.info.albumCount + " pictures")
            onTriggered: { ZaloClient.openForwardAlbum(messageMenu.msgId, messageMenu.message.text); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuSaveToDocsRow"
            visible: messageMenu.info.canForward && ZaloClient.myCloudId !== ""
                     && ZaloClient.currentConversationId !== ZaloClient.myCloudId
            icon: "my_docs"
            label: I18n.t("Lưu vào Tài liệu của tôi", "Save to My Documents")
            onTriggered: { ZaloClient.forwardMessage(ZaloClient.myCloudId, messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            objectName: "menuShareRow"
            visible: messageMenu.info.canForward && messageMenu.isServerMessage
            icon: "share"
            label: I18n.t("Chia sẻ", "Share")
            onTriggered: { ZaloClient.openShareModal(messageMenu.msgId, messageMenu.message.text); messageMenu.close(); }
        }
        ZMenuRow {
            id: pinMenuRow
            readonly property bool pinned: ZaloClient.pins.pins.length >= 0 && ZaloClient.pins.isPinned(messageMenu.msgId)
            visible: !ZaloClient.currentConversationIsCloud && (messageMenu.info.canReply || pinMenuRow.pinned)
            icon: "pin"
            label: pinMenuRow.pinned ? I18n.t("Bỏ ghim tin nhắn", "Unpin message") : I18n.t("Ghim tin nhắn", "Pin message")
            onTriggered: {
                if (pinMenuRow.pinned) ZaloClient.pins.unpinMessage(messageMenu.msgId);
                else ZaloClient.pins.pinMessage(messageMenu.msgId);
                messageMenu.close();
            }
        }
        ZSubMenuRow {
            objectName: "menuRemindRow"
            owner: messageMenu
            hoverOpens: messageMenu.opened
            visible: messageMenu.message.messageType === "text" && messageMenu.message.text !== ""
            icon: "reminder"
            label: I18n.t("Nhắc tôi", "Remind me")
            submenu: ZSubMenu {
                id: reminderSubMenu
                objectName: "messageReminderSubMenu"
                property bool tonightOk: false
                closeOnLeave: false
                minMenuWidth: Theme.dp(180)
                onAboutToShow: reminderSubMenu.tonightOk = ZaloClient.reminderBoard.presetAvailable("tonight")
                ZMenuRow {
                    objectName: "reminderPresetTenMinutesRow"
                    label: I18n.t("+10 phút", "In 10 minutes")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tenMinutes"); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetOneHourRow"
                    label: I18n.t("+1 giờ", "In 1 hour")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "oneHour"); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetTonightRow"
                    visible: reminderSubMenu.tonightOk
                    label: I18n.t("Tối nay 21:00", "Tonight at 21:00")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tonight"); messageMenu.close(); }
                }
                ZMenuRow {
                    objectName: "reminderPresetTomorrowRow"
                    label: I18n.t("Ngày mai 08:00", "Tomorrow at 08:00")
                    onTriggered: { ZaloClient.reminderBoard.remindMessage(messageMenu.msgId, "tomorrow"); messageMenu.close(); }
                }
            }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.message.isMine === true && !messageMenu.inMyDocs
                     && messageMenu.message.messageType !== "call" && ZaloClient.removal.canRecall(messageMenu.msgId)
            icon: "undo"
            danger: true
            label: I18n.t("Thu hồi", "Recall")
            onTriggered: { ZaloClient.removal.recallMessage(messageMenu.msgId); messageMenu.close(); }
        }
        ZMenuRow {
            visible: messageMenu.isServerMessage && messageMenu.message.isMine !== true
                     && messageMenu.message.messageType !== "call"
            icon: "flag"
            danger: true
            label: I18n.t("Báo cáo vi phạm", "Report abuse")
            onTriggered: {
                messageMenu.close();
                messageMenu.openReport();
            }
        }
        ZMenuRow {
            objectName: "deleteForEveryoneRow"
            visible: messageMenu.isServerMessage && messageMenu.canModerate && messageMenu.message.isMine !== true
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
                   : (messageMenu.message.messageType === "file" ? I18n.t("Xóa tệp", "Delete file")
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

    LazyPopup {
        id: reportDialogLazy
        ZConfirmDialog {
            objectName: "reportMessageConfirmDialog"
            parent: messageMenu.parent
            maxWidth: 340
            danger: true
            title: I18n.t("Báo cáo tin nhắn này?", "Report this message?")
            message: I18n.t("Tin nhắn sẽ được gửi tới Zalo để xem xét.", "The message will be sent to Zalo for review.")
            okText: I18n.t("Báo cáo", "Report")
            onAccepted: ZaloClient.reportAbuse(ZaloClient.currentConversationId, ZaloClient.currentConversationIsGroup, 0, messageMenu.message.text)
        }
    }
}
