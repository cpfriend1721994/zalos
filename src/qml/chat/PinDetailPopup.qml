pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    required property string topicId
    required property real hostWidth
    required property real hostHeight
    signal jumpRequested(string msgId, string cliMsgId)
    signal copyRequested(string text)
    function urlText(u: url): string {
        return "" + u;
    }
    id: pinDetailPopup
    objectName: "pinDetailPopup"
    parent: T.Overlay.overlay
    onAboutToShow: {
        pinDetailText.deselect();
        pinDetailFlick.contentY = 0;
    }
    readonly property PinDetailView pinView: ZaloClient.pinDetailView(pinDetailPopup.topicId)
    readonly property string fullText: pinView.text
    readonly property string senderName: pinView.senderName
    readonly property int detailType: pinView.detailType
    readonly property int imageCount: pinView.images.length
    readonly property string image: ZaloClient.brokenMediaRevision >= 0 ? pinDetailPopup.firstUsable() : ""
    readonly property bool imageShown: pinDetailImage.status === Image.Ready && pinDetailPopup.urlText(pinDetailImage.source) !== ""
    function firstUsable(): string {
        const list = pinView.images;
        for (let i = 0; i < list.length; ++i) {
            const url = list[i].url;
            if (!ZaloClient.isMediaBroken(url)) return url;
        }
        return "";
    }
    function retryImages(): void {
        const list = pinView.images;
        for (let i = 0; i < list.length; ++i) ZaloClient.retryMedia(list[i].url);
    }
    readonly property string href: pinView.href
    focus: true
    anchors.centerIn: parent
    width: Math.min(pinDetailPopup.hostWidth - 32, 520)
    height: Math.min(pinDetailPopup.hostHeight - 60, pinDetailColumn.implicitHeight + 2 * padding)
    modal: true
    padding: 16
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    background: Rectangle { color: ThemeManager.surfaceColor; radius: 12; border.color: ThemeManager.popupBorderColor }
    contentItem: ColumnLayout {
        id: pinDetailColumn
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ZIcon {
                name: pinDetailPopup.detailType === 3 ? "poll" : (pinDetailPopup.detailType === 1 ? "file" : "chat")
                size: 20
                color: pinDetailPopup.detailType === 3 ? Theme.onlineGreen
                       : (pinDetailPopup.detailType === 1 ? Theme.goldStar : Theme.zaloBlue)
            }
            ZText {
                Layout.fillWidth: true
                text: pinDetailPopup.detailType === 3 ? I18n.t("Bình chọn đã ghim", "Pinned poll")
                      : (pinDetailPopup.detailType === 1 ? I18n.t("Ghi chú đã ghim", "Pinned note")
                                                          : I18n.t("Tin nhắn đã ghim", "Pinned message"))
                font.pixelSize: Theme.fontSubtitle
                font.weight: Font.DemiBold
            }
            ZIconButton {
                Layout.preferredWidth: Theme.dp(28)
                Layout.preferredHeight: Theme.dp(28)
                iconName: "close"
                iconSize: 16
                iconColor: ThemeManager.iconColor
                tooltip: I18n.t("Đóng", "Close")
                onClicked: pinDetailPopup.close()
            }
        }
        ZButton {
            visible: pinDetailPopup.detailType === 3 && pinDetailPopup.pinView.pollId > 0
            Layout.fillWidth: true
            variant: "tonal"
            text: I18n.t("Xem bình chọn", "View poll")
            onClicked: {
                ZaloClient.openPollDialog(pinDetailPopup.pinView.pollId, ZaloClient.currentConversationId, false);
                pinDetailPopup.close();
            }
        }
        ZText {
            Layout.fillWidth: true
            visible: pinDetailPopup.senderName !== ""
            text: I18n.t("Người gửi: ", "From: ") + pinDetailPopup.senderName
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }
        Item {
            visible: pinDetailPopup.imageCount > 0
            Layout.preferredWidth: Math.min(pinDetailColumn.width, 360)
            Layout.preferredHeight: pinDetailPopup.imageShown
                                    ? Math.min(240, pinDetailImage.implicitHeight * width / Math.max(1, pinDetailImage.implicitWidth))
                                    : 96
            Rectangle {
                anchors.fill: parent
                visible: !pinDetailPopup.imageShown
                radius: 8
                color: Theme.mediaPlaceholder
                Column {
                    id: pinImagePlaceholderCol
                    anchors.centerIn: parent
                    spacing: 6
                    ZBusyIndicator {
                        anchors.horizontalCenter: pinImagePlaceholderCol.horizontalCenter
                        visible: pinDetailImage.status !== Image.Error && pinDetailPopup.image !== ""
                        running: visible && pinDetailPopup.opened
                    }
                    ZIcon {
                        anchors.horizontalCenter: pinImagePlaceholderCol.horizontalCenter
                        visible: pinDetailImage.status === Image.Error
                        name: "image"
                        size: 28
                        color: ThemeManager.secondaryTextColor
                    }
                    ZText {
                        anchors.horizontalCenter: pinImagePlaceholderCol.horizontalCenter
                        text: pinDetailImage.status === Image.Error
                              ? I18n.t("Ảnh không còn khả dụng · Bấm để thử lại", "Picture no longer available · Click to retry")
                              : I18n.t("Đang tải ảnh…", "Loading picture…")
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }
            Image {
                id: pinDetailImage
                anchors.fill: parent
                visible: pinDetailPopup.imageShown
                source: pinDetailPopup.image !== "" ? MediaSource.toSource(pinDetailPopup.image) : ""
                sourceSize.width: 720
                fillMode: Image.PreserveAspectFit
                horizontalAlignment: Image.AlignLeft
                asynchronous: true
                onStatusChanged: if (status === Image.Error) ZaloClient.markMediaBrokenLater(pinDetailPopup.image)
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: pinDetailImage.status === Image.Loading ? Qt.BusyCursor : Qt.PointingHandCursor
                onClicked: {
                    if (pinDetailPopup.imageShown)
                        ZaloClient.openLink(pinDetailPopup.href !== "" ? pinDetailPopup.href : pinDetailPopup.image);
                    else if (pinDetailImage.status !== Image.Loading)
                        pinDetailPopup.retryImages();
                }
            }
        }
        Flickable {
            id: pinDetailFlick
            visible: pinDetailPopup.fullText !== ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(pinDetailText.implicitHeight, 360)
            contentWidth: width
            contentHeight: pinDetailText.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: ZScrollBar { policy: pinDetailFlick.contentHeight > pinDetailFlick.height ? T.ScrollBar.AsNeeded : T.ScrollBar.AlwaysOff }
            TextEdit {
                id: pinDetailText
                width: pinDetailFlick.width - 8
                text: Theme.linkStyle + ZaloClient.linkifyText(pinDetailPopup.fullText)
                textFormat: TextEdit.RichText
                onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }
                HoverHandler { cursorShape: pinDetailText.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.IBeamCursor }
                readOnly: true
                selectByMouse: true
                persistentSelection: true
                wrapMode: TextEdit.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBodyLarge
                color: ThemeManager.textColor
                selectionColor: ThemeManager.accentColor
                selectedTextColor: ThemeManager.selectionTextColor
            }
        }
        ZText {
            Layout.fillWidth: true
            visible: pinDetailPopup.href !== "" && pinDetailPopup.href !== pinDetailPopup.fullText
            text: pinDetailPopup.href
            elide: Text.ElideMiddle
            font.pixelSize: Theme.fontSmall
            font.underline: pinDetailLinkMouse.containsMouse
            color: Theme.linkColor
            MouseArea {
                id: pinDetailLinkMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: ZaloClient.openLink(pinDetailPopup.href)
            }
        }
        ZText {
            Layout.fillWidth: true
            visible: !pinDetailPopup.pinView.isLocal && pinDetailPopup.pinView.msgId !== ""
            text: I18n.t("Tin nhắn gốc không có trong lịch sử đã tải; nội dung lấy từ danh sách ghim.",
                         "The original message is not in the loaded history; the content comes from the pinboard.")
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontCaption
            font.italic: true
            color: ThemeManager.secondaryTextColor
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ZButton {
                variant: "secondary"
                text: I18n.t("Bỏ ghim", "Unpin")
                onClicked: { ZaloClient.pins.unpin(pinDetailPopup.pinView.topicId); pinDetailPopup.close(); }
            }
            ZButton {
                objectName: "pinDetailEditNote"
                visible: pinDetailPopup.detailType === 1 && ZaloClient.currentConversationIsGroup
                variant: "secondary"
                text: I18n.t("Sửa", "Edit")
                onClicked: editNoteDialog.open()
            }
            Item { Layout.fillWidth: true }
            ZButton {
                visible: pinDetailPopup.pinView.isLocal
                variant: "secondary"
                text: I18n.t("Xem trong chat", "Show in chat")
                onClicked: {
                    pinDetailPopup.jumpRequested(pinDetailPopup.pinView.msgId, pinDetailPopup.pinView.cliMsgId);
                }
            }
            ZButton {
                visible: pinDetailPopup.fullText !== ""
                variant: "primary"
                text: pinDetailText.selectedText !== "" ? I18n.t("Sao chép đoạn chọn", "Copy selection")
                                                             : I18n.t("Sao chép", "Copy")
                onClicked: pinDetailPopup.copyRequested(pinDetailText.selectedText !== "" ? pinDetailText.selectedText
                                                                                  : pinDetailPopup.fullText)
            }
        }
        ZConfirmDialog {
            id: editNoteDialog
            objectName: "editNoteDialog"
            maxWidth: 360
            title: I18n.t("Sửa ghi chú", "Edit note")
            okText: I18n.t("Lưu", "Save")
            okEnabled: TextUtils.trimmed(noteField.text) !== "" && TextUtils.trimmed(noteField.text) !== pinDetailPopup.fullText
            onAboutToShow: noteField.text = pinDetailPopup.fullText
            onAccepted: {
                ZaloClient.editNote(pinDetailPopup.pinView.topicId, noteField.text);
                pinDetailPopup.close();
            }
            ZTextField {
                id: noteField
                Layout.fillWidth: true
                placeholderText: I18n.t("Nội dung ghi chú", "Note text")
            }
        }
    }
}
