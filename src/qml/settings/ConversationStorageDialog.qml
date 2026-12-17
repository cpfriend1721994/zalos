pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: root
    objectName: "conversationStorageDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.dp(440), T.Overlay.overlay.width - Theme.dp(32))
    title: I18n.t("Dữ liệu theo hội thoại", "Data by chat")
    contentSpacing: Theme.dp(10)

    property list<var> usageRows: []
    readonly property SelectionSet pickedSet: SelectionSet {}
    readonly property VariantRowModel usageModel: VariantRowModel { rows: root.usageRows }
    readonly property bool allPicked: root.usageModel.count > 0 && root.pickedSet.count === root.usageModel.count
    readonly property real pickedBytes: {
        if (root.pickedSet.count === 0) return 0;
        const rows = root.usageRows;
        const ids = root.pickedSet.ids();
        return TextUtils.sumForIds(rows, "convId", ids, "usageBytes");
    }

    function reload(): void {
        ZaloClient.mediaArchive.refreshStatsAsync();
        root.usageRows = ZaloClient.conversationStorageRows();
        root.pickedSet.clear();
    }

    function togglePickAll(): void {
        if (root.allPicked) root.pickedSet.clear();
        else root.pickedSet.replace(TextUtils.stringsOf(root.usageRows, "convId"));
    }

    onAboutToShow: root.reload()

    ZText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontCaption
        color: ThemeManager.secondaryTextColor
        text: I18n.t("Chỉ xóa ảnh, video, tệp và tin thoại đã tự lưu trên máy này. Tin nhắn vẫn còn trong hội thoại và trên tài khoản Zalo.",
                     "Only removes photos, videos, files and voice messages saved on this computer. Messages stay in the chat and on your Zalo account.")
    }

    RowLayout {
        Layout.fillWidth: true
        visible: root.usageModel.count > 0
        spacing: Theme.dp(8)

        ZCheckBox {
            objectName: "conversationStorageSelectAll"
            checked: root.allPicked
            text: I18n.t("Chọn tất cả", "Select all")
            onToggled: root.togglePickAll()
        }

        Item { Layout.fillWidth: true }

        ZText {
            objectName: "conversationStorageCount"
            font.pixelSize: Theme.fontCaption
            color: ThemeManager.secondaryTextColor
            text: root.pickedSet.count > 0
                  ? I18n.t("Đã chọn %1 · %2", "%1 selected · %2").arg(root.pickedSet.count)
                        .arg(ZaloClient.storage.formatBytes(root.pickedBytes))
                  : I18n.t("Chưa chọn hội thoại nào", "No chats selected")
        }
    }

    ListView {
        id: usageList
        objectName: "conversationStorageList"
        T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(340)
        clip: true
        reuseItems: true
        spacing: 2
        model: root.usageModel
        delegate: Rectangle {
            id: usageRow
            required property string convId
            required property string convName
            required property string convAvatar
            required property bool convIsGroup
            required property real usageBytes
            required property int usageFiles
            readonly property bool chosen: root.pickedSet.count > 0 && root.pickedSet.contains(usageRow.convId)
            width: usageList.width
            height: Theme.dp(48)
            radius: Theme.dp(6)
            color: usageMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

            function flip(): void {
                root.pickedSet.toggle(usageRow.convId);
            }

            MouseArea {
                id: usageMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: usageRow.flip()
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.dp(6)
                anchors.rightMargin: Theme.dp(10)
                spacing: Theme.dp(10)

                ZCheckBox {
                    checked: usageRow.chosen
                    onToggled: usageRow.flip()
                }

                ZAvatar {
                    size: 32
                    avatarUrl: usageRow.convAvatar
                    name: usageRow.convName
                    isGroup: usageRow.convIsGroup
                    showStatusDot: false
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    ZText {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: usageRow.convName !== "" ? usageRow.convName
                              : (usageRow.convIsGroup ? I18n.t("Nhóm chưa đặt tên", "Unnamed group") : I18n.t("Người dùng Zalo", "Zalo user"))
                    }
                    ZText {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontCaption
                        color: ThemeManager.secondaryTextColor
                        text: usageRow.usageFiles + I18n.t(" tệp", " files")
                    }
                }

                ZText {
                    font.pixelSize: Theme.fontSmall
                    color: ThemeManager.secondaryTextColor
                    text: ZaloClient.storage.formatBytes(usageRow.usageBytes)
                }
            }
        }

        ZEmptyState {
            anchors.centerIn: parent
            width: usageList.contentItem.width - Theme.dp(24)
            visible: usageList.count === 0
            iconName: "folder"
            title: I18n.t("Chưa có dữ liệu đã lưu theo hội thoại", "No saved chat data yet")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        Item { Layout.fillWidth: true }

        ZButton {
            variant: "secondary"
            text: I18n.t("Đóng", "Close")
            onClicked: root.close()
        }

        ZButton {
            objectName: "conversationStorageClear"
            variant: "danger"
            text: I18n.t("Dọn dữ liệu", "Clear data")
            enabled: root.pickedSet.count > 0
            onClicked: clearConfirm.open()
        }
    }

    ZConfirmDialog {
        id: clearConfirm
        objectName: "conversationStorageConfirm"
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Dọn dữ liệu đã lưu?", "Clear saved data?")
        okText: I18n.t("Dọn dữ liệu", "Clear data")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Xóa %1 đã lưu trên máy này của %2 hội thoại. Tin nhắn không bị xóa; ảnh và tệp cũ có thể không mở lại được nếu Zalo không còn giữ.",
                         "Removes %1 saved on this computer for %2 chats. Messages are kept; older photos and files may not open again if Zalo no longer keeps them.")
                  .arg(ZaloClient.storage.formatBytes(root.pickedBytes)).arg(root.pickedSet.count)
        }
        onAccepted: {
            ZaloClient.clearConversationMedia(root.pickedSet.ids());
            root.reload();
        }
    }
}
