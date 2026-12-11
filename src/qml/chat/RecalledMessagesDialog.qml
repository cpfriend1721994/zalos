pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

ZPopup {
    id: root
    objectName: "recalledMessagesDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: T.Overlay.overlay
    modal: true
    focus: true
    width: Math.min(Theme.dp(560), (T.Overlay.overlay ? T.Overlay.overlay.width : Theme.dp(560)) - Theme.dp(32))
    height: Math.min(Theme.dp(600), (T.Overlay.overlay ? T.Overlay.overlay.height : Theme.dp(600)) - Theme.dp(64))
    padding: Theme.spacingLarge
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    readonly property string conversationId: ZaloClient.currentConversationId
    readonly property bool hasConversation: conversationId !== ""
    property bool thisConversationOnly: false

    ListModel {
        id: archiveModel
    }

    function linkOf(kind: string, href: string, mediaUrl: string): string {
        if (kind === "image" || kind === "video") return href !== "" ? href : mediaUrl;
        if (kind === "link") return href;
        return "";
    }

    function kindLabel(kind: string): string {
        switch (kind) {
        case "image": return I18n.t("Xem hình ảnh", "View image");
        case "video": return I18n.t("Xem video", "View video");
        }
        return I18n.t("Mở liên kết", "Open link");
    }

    function openLink(url: string): void {
        if (TextUtils.startsWith(url, "https://") || TextUtils.startsWith(url, "http://"))
            ZaloClient.openExternalUrl(url);
    }

    function reload(): void {
        archiveModel.clear();
        if (root.thisConversationOnly && !root.hasConversation) return;
        const rows = ZaloClient.recalledMessages(root.thisConversationOnly ? root.conversationId : "");
        for (const row of rows) {
            archiveModel.append({
                msgId: row.msgId,
                senderName: row.senderName,
                kind: row.messageType,
                bodyText: row.text,
                linkUrl: root.linkOf(row.messageType, row.href, row.mediaUrl),
                ts: row.ts
            });
        }
    }

    onOpened: {
        root.thisConversationOnly = root.hasConversation;
        root.reload();
    }
    onThisConversationOnlyChanged: root.reload()

    contentItem: ColumnLayout {
        spacing: Theme.spacingMedium
        focus: true

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingSmall

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: I18n.t("Tin nhắn đã thu hồi", "Recalled messages")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBodyLarge
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }

            ZIconButton {
                objectName: "recalledCloseButton"
                iconName: "close"
                tooltip: I18n.t("Đóng", "Close")
                onClicked: root.close()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZButton {
                objectName: "recalledScopeConversation"
                variant: "tonal"
                active: root.thisConversationOnly
                text: I18n.t("Cuộc trò chuyện này", "This conversation")
                onClicked: root.thisConversationOnly = true
            }

            ZButton {
                objectName: "recalledScopeAll"
                variant: "tonal"
                active: !root.thisConversationOnly
                text: I18n.t("Tất cả", "All")
                onClicked: root.thisConversationOnly = false
            }
        }

        ListView {
            id: archiveList
            objectName: "recalledMessagesList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: archiveModel.count > 0
            clip: true
            spacing: Theme.dp(8)
            model: archiveModel
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: entry
                required property string msgId
                required property string senderName
                required property string kind
                required property string bodyText
                required property string linkUrl
                required property double ts

                width: archiveList.width
                implicitHeight: entryColumn.implicitHeight + Theme.dp(20)
                radius: Theme.radiusMedium
                color: ThemeManager.cardBackgroundColor

                ColumnLayout {
                    id: entryColumn
                    anchors.left: entry.left
                    anchors.right: entry.right
                    anchors.top: entry.top
                    anchors.margins: Theme.dp(10)
                    spacing: Theme.dp(4)

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.dp(8)

                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: entry.senderName !== "" ? entry.senderName : I18n.t("Không rõ người gửi", "Unknown sender")
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: ThemeManager.textColor
                        }

                        Text {
                            textFormat: Text.PlainText
                            text: TextUtils.dateLabel(entry.ts, I18n.currentLanguage === "en") + " " + TextUtils.localTimeText(entry.ts)
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        visible: entry.bodyText !== ""
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: entry.bodyText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.textColor
                    }

                    Text {
                        id: linkText
                        textFormat: Text.PlainText
                        visible: entry.linkUrl !== ""
                        Layout.fillWidth: true
                        text: root.kindLabel(entry.kind)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.underline: linkMouse.containsMouse
                        color: Theme.zaloBlue

                        MouseArea {
                            id: linkMouse
                            anchors.fill: linkText
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openLink(entry.linkUrl)
                        }
                    }
                }
            }
        }

        ZEmptyState {
            objectName: "recalledMessagesEmpty"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: archiveModel.count === 0
            title: I18n.t("Chưa có tin nhắn đã thu hồi nào.", "No recalled messages yet.")
        }
    }
}
