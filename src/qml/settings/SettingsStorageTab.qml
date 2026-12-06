pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: storageTab
    spacing: 12
    property bool usageLoading: true
    property bool showCacheDetails: false

    ListModel {
        id: cacheItemsModel
    }

    function syncCacheItems(): void {
        cacheItemsModel.clear();
        if (storageTab.usageLoading)
            return;
        const items = ZaloClient.storage.cacheItems;
        for (let i = 0; i < items.length; ++i)
            cacheItemsModel.append({
                itemKey: String(items[i].key || ""),
                itemBytes: Number(items[i].bytes || 0),
                itemFiles: Number(items[i].files || 0)
            });
    }

    function refresh(): void {
        storageTab.usageLoading = true;
        ZaloClient.storage.refreshUsageAsync();
        ZaloClient.mediaArchive.refreshStatsAsync();
    }

    function labelFor(key: string): string {
        switch (key) {
        case "avatars": return I18n.t("Ảnh đại diện tạm", "Temporary avatars");
        case "videos": return I18n.t("Video tạm", "Temporary videos");
        case "voice": return I18n.t("Bản ghi âm tạm", "Temporary voice recordings");
        case "sounds": return I18n.t("Âm thanh thông báo", "Notification sounds");
        case "qmlcache": return I18n.t("Bộ nhớ đệm giao diện", "Interface cache");
        }
        return key;
    }

    onVisibleChanged: if (visible) refresh()
    onUsageLoadingChanged: storageTab.syncCacheItems()
    Component.onCompleted: {
        storageTab.syncCacheItems();
        if (visible) refresh();
    }

    Connections {
        target: ZaloClient.storage
        function onUsageReady() {
            storageTab.usageLoading = false;
        }
        function onUsageChanged() {
            if (storageTab.visible) storageTab.refresh();
        }
        function onUsageSummaryChanged() {
            storageTab.syncCacheItems();
        }
    }

    SettingsSectionTitle { text: I18n.t("Dữ liệu & bộ nhớ", "Data & storage") }
    SettingsSectionHint {
        text: I18n.t("Quản lý dung lượng Zalos sử dụng trên máy tính này.",
                     "Manage the space Zalos uses on this computer.")
    }

    SettingsSectionHint {
        text: I18n.t("Ảnh, video, tệp và tin nhắn thoại lưu lâu dài để không mất khi hết hạn. Không bị xóa khi dọn bộ nhớ tạm.",
                     "Photos, videos, files and voice messages kept long-term so expired links stay viewable. Not affected when clearing temporary cache.")
    }

    Rectangle {
        objectName: "mediaArchiveSummaryCard"
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(Theme.dp(56), summaryRow.implicitHeight + Theme.dp(20))
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1
        RowLayout {
            id: summaryRow
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(10)
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Kho media đã tự lưu", "Auto-saved media archive")
                    color: ThemeManager.textColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: ZaloClient.storage.formatBytes(ZaloClient.mediaArchive.totalBytes) + " · "
                          + ZaloClient.mediaArchive.totalFiles + I18n.t(" tệp", " files")
                          + (ZaloClient.mediaArchive.pendingCount > 0
                             ? " · " + ZaloClient.mediaArchive.pendingCount + I18n.t(" đang chờ tải", " queued")
                             : "")
                    color: ThemeManager.secondaryTextColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                }
            }
            ZButton {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                variant: "danger"
                text: I18n.t("Xóa kho", "Clear archive")
                enabled: ZaloClient.mediaArchive.totalBytes > 0
                onClicked: clearArchiveDialog.open()
            }
        }
    }
    SettingsSectionHint {
        text: I18n.t("Tệp bạn đã tải về được giữ trong thư mục này. Dọn bộ nhớ không xóa các tệp này.",
                     "Files you downloaded stay in this folder. Clearing storage never deletes them.")
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(56)
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(10)
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Thư mục tải xuống", "Downloads folder")
                    color: ThemeManager.textColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: storageTab.usageLoading
                          ? I18n.t("Đang tính…", "Calculating…")
                          : ZaloClient.storage.formatBytes(ZaloClient.storage.downloadsBytes) + " · "
                            + ZaloClient.storage.downloadsFiles + I18n.t(" tệp", " files")
                    color: ThemeManager.secondaryTextColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                }
            }
            ZButton {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                variant: "secondary"
                text: I18n.t("Mở thư mục", "Open folder")
                onClicked: {
                    if (!ZaloClient.storage.openDownloadsFolder())
                        ZaloClient.showNotice(I18n.t("Không mở được thư mục tải về.", "Couldn't open the downloads folder."));
                }
            }
        }
    }

    SettingsSectionHint {
        text: I18n.t("Ghi âm cuộc gọi được lưu trong thư mục riêng. Mở thư mục để nghe lại hoặc tự xóa.",
                     "Call recordings are saved in their own folder. Open it to listen again or delete them.")
    }
    SettingsRow {
        outlined: true
        title: I18n.t("Ghi âm cuộc gọi", "Call recordings")
        subtitle: I18n.t("Bản ghi âm được lưu trên máy này, không gửi cho ai.", "Recordings stay on this computer and are not sent to anyone.")
        ZButton {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            variant: "secondary"
            text: I18n.t("Mở thư mục", "Open folder")
            onClicked: {
                if (!ZaloClient.calls.openRecordingsFolder())
                    ZaloClient.showNotice(I18n.t("Không mở được thư mục ghi âm.", "Couldn't open the recordings folder."));
            }
        }
    }
    SettingsSectionHint {
        text: I18n.t("Dữ liệu tạm giúp mở ảnh, video nhanh hơn và tự dọn định kỳ. Xóa bộ nhớ tạm không xóa tin nhắn hay kho media đã lưu.",
                     "Temporary files speed up loading and are pruned automatically. Clearing them never deletes messages or your saved media archive.")
    }

    Rectangle {
        objectName: "tempCacheSummaryCard"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(56)
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(8)
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Bộ nhớ tạm", "Temporary cache")
                    color: ThemeManager.textColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                Text {
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: storageTab.usageLoading
                          ? I18n.t("Đang tính…", "Calculating…")
                          : ZaloClient.storage.formatBytes(ZaloClient.storage.cacheTotalBytes) + " · "
                            + ZaloClient.storage.cacheTotalFiles + I18n.t(" tệp", " files")
                    color: ThemeManager.secondaryTextColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                }
            }
            ZButton {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                variant: "secondary"
                text: storageTab.showCacheDetails ? I18n.t("Thu gọn", "Hide") : I18n.t("Chi tiết", "Details")
                onClicked: storageTab.showCacheDetails = !storageTab.showCacheDetails
            }
            ZButton {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                variant: "danger"
                text: I18n.t("Dọn ngay", "Clear all")
                enabled: !storageTab.usageLoading && ZaloClient.storage.cacheTotalBytes > 0
                onClicked: ZaloClient.storage.clearAllCaches()
            }
        }
    }
    ColumnLayout {
        visible: storageTab.showCacheDetails
        Layout.fillWidth: true
        spacing: Theme.dp(8)

        Repeater {
            model: cacheItemsModel
            delegate: Rectangle {
                id: usageRow
                required property string itemKey
                required property real itemBytes
                required property int itemFiles
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(50)
                radius: Theme.dp(10)
                color: ThemeManager.cardBackgroundColor
                border.color: ThemeManager.borderColor
                border.width: 1
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(14)
                    anchors.rightMargin: Theme.dp(10)
                    spacing: Theme.dp(10)
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 0
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: storageTab.labelFor(usageRow.itemKey)
                            color: ThemeManager.textColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                        }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: ZaloClient.storage.formatBytes(usageRow.itemBytes) + " · " + usageRow.itemFiles
                                  + I18n.t(" tệp", " files")
                            color: ThemeManager.secondaryTextColor
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                        }
                    }
                    ZButton {
                        Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                        variant: "danger"
                        text: I18n.t("Xóa", "Clear")
                        enabled: usageRow.itemBytes > 0
                        onClicked: ZaloClient.storage.clear(usageRow.itemKey)
                    }
                }
            }
        }
        SettingsRow {
            outlined: true
            title: I18n.t("Giới hạn bộ nhớ đệm ảnh đại diện", "Avatar cache limit")
            ZComboBox {
                id: avatarLimitBox
                readonly property list<int> sizes: [100, 300, 500, 1000, 2000]
                readonly property list<var> sizeLabels: ["100 MB", "300 MB", "500 MB", "1 GB", "2 GB"]
                model: sizeLabels
                currentIndex: Math.max(0, sizes.indexOf(ZaloClient.storage.avatarLimitMb))
                onActivated: (index) => ZaloClient.storage.avatarLimitMb = avatarLimitBox.sizes[index]
            }
        }
        SettingsRow {
            outlined: true
            title: I18n.t("Xóa bộ nhớ tạm không dùng sau", "Remove unused cache after")
            ZComboBox {
                id: ageBox
                readonly property list<int> days: [7, 31, 90, 365]
                readonly property list<var> ageLabels: [I18n.t("7 ngày", "7 days"), I18n.t("1 tháng", "1 month"), I18n.t("3 tháng", "3 months"), I18n.t("1 năm", "1 year")]
                model: ageLabels
                currentIndex: Math.max(0, days.indexOf(ZaloClient.storage.maxAgeDays))
                onActivated: (index) => ZaloClient.storage.maxAgeDays = ageBox.days[index]
            }
        }
    }

    ZConfirmDialog {
        id: clearArchiveDialog
        maxWidth: Theme.dp(360)
        danger: true
        title: I18n.t("Xóa kho media đã tự lưu?", "Clear auto-saved media archive?")
        okText: I18n.t("Xóa kho", "Clear")
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Thao tác này chỉ xóa các tệp trong kho tự lưu, không xóa tin nhắn hoặc tệp bạn đã chủ động tải về thư mục Tải xuống.",
                         "This clears only auto-saved files in the archive. Messages and files you downloaded to your Downloads folder are untouched.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
        onAccepted: ZaloClient.mediaArchive.clearArchive()
    }
}
