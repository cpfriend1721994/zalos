pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: storageTab
    spacing: 12
    property bool usageLoading: true
    property bool showCacheDetails: false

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
    Component.onCompleted: {
        if (visible) refresh();
    }

    Connections {
        target: ZaloClient.storage
        function onUsageReady(): void {
            storageTab.usageLoading = false;
        }
        function onUsageChanged(): void {
            if (storageTab.visible) storageTab.refresh();
        }
    }

    SettingsSectionTitle { text: I18n.t("Media đã lưu", "Saved media") }
    SettingsSectionHint {
        text: I18n.t("Lưu ảnh, video, tệp và tin thoại lâu dài; không bị xóa khi dọn bộ nhớ tạm.",
                     "Keeps media long-term; untouched when clearing temporary cache.")
    }

    Rectangle {
        objectName: "mediaArchiveSummaryCard"
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(Theme.dp(56), summaryRow.implicitHeight + Theme.dp(20))
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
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
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Kho media đã tự lưu", "Auto-saved media archive")
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: ZaloClient.storage.formatBytes(ZaloClient.mediaArchive.totalBytes) + " · "
                          + ZaloClient.mediaArchive.totalFiles + I18n.t(" tệp", " files")
                          + (ZaloClient.mediaArchive.pendingCount > 0
                             ? " · " + ZaloClient.mediaArchive.pendingCount + I18n.t(" đang chờ tải", " queued")
                             : "")
                    color: ThemeManager.secondaryTextColor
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
    SettingsRow {
        objectName: "conversationStorageRow"
        title: I18n.t("Dữ liệu theo hội thoại", "Data by chat")
        subtitle: I18n.t("Xem hội thoại nào chiếm nhiều dung lượng và dọn nhiều hội thoại cùng lúc.",
                         "See which chats use the most space and clear several at once.")
        ZButton {
            Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
            variant: "secondary"
            text: I18n.t("Xem", "View")
            enabled: ZaloClient.mediaArchive.totalBytes > 0
            onClicked: conversationStorageDialog.open()
        }
    }
    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle { text: I18n.t("Tải xuống & ghi âm", "Downloads & recordings") }
    SettingsSectionHint {
        text: I18n.t("Tệp đã tải về nằm tại đây và không bị xóa khi dọn bộ nhớ.",
                     "Downloaded files stay here and are never cleared.")
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(56)
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(10)
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Thư mục tải xuống", "Downloads folder")
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: storageTab.usageLoading
                          ? I18n.t("Đang tính…", "Calculating…")
                          : ZaloClient.storage.formatBytes(ZaloClient.storage.downloadsBytes) + " · "
                            + ZaloClient.storage.downloadsFiles + I18n.t(" tệp", " files")
                    color: ThemeManager.secondaryTextColor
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

    SettingsRow {
        title: I18n.t("Ghi âm cuộc gọi", "Call recordings")
        subtitle: I18n.t("Lưu cục bộ trên máy này; mở thư mục để nghe lại hoặc xóa.", "Saved locally on this computer; open folder to listen or delete.")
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
    Rectangle {
        antialiasing: true
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SettingsSectionTitle { text: I18n.t("Bộ nhớ tạm & dọn dẹp", "Cache & cleanup") }
    SettingsSectionHint {
        text: I18n.t("Giúp tải ảnh, video nhanh hơn và tự dọn định kỳ; xóa không ảnh hưởng tin nhắn hay kho media.",
                     "Speeds up loading and auto-prunes; clearing won't affect messages or saved media.")
    }

    Rectangle {
        objectName: "tempCacheSummaryCard"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(56)
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(10)
            spacing: Theme.dp(8)
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 0
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Bộ nhớ tạm", "Temporary cache")
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: storageTab.usageLoading
                          ? I18n.t("Đang tính…", "Calculating…")
                          : ZaloClient.storage.formatBytes(ZaloClient.storage.cacheTotalBytes) + " · "
                            + ZaloClient.storage.cacheTotalFiles + I18n.t(" tệp", " files")
                    color: ThemeManager.secondaryTextColor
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
            model: VariantRowModel { rows: ZaloClient.storage.cacheItemRows }
            delegate: Rectangle {
                id: usageRow
                required property string itemKey
                required property real itemBytes
                required property int itemFiles
                visible: !storageTab.usageLoading
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(50)
                radius: Theme.dp(10)
                color: ThemeManager.cardBackgroundColor
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.dp(14)
                    anchors.rightMargin: Theme.dp(10)
                    spacing: Theme.dp(10)
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 0
                        ZText {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: storageTab.labelFor(usageRow.itemKey)
                        }
                        ZText {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: ZaloClient.storage.formatBytes(usageRow.itemBytes) + " · " + usageRow.itemFiles
                                  + I18n.t(" tệp", " files")
                            color: ThemeManager.secondaryTextColor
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
            title: I18n.t("Giới hạn bộ nhớ đệm ảnh đại diện", "Avatar cache limit")
            ZComboBox {
                id: avatarLimitBox
                readonly property list<int> sizes: [100, 300, 500, 1000, 2000]
                readonly property list<var> sizeLabels: ["100 MB", "300 MB", "500 MB", "1 GB", "2 GB"]
                model: sizeLabels
                currentIndex: Math.max(0, sizes.indexOf(ZaloClient.storage.avatarLimitMb))
                onActivated: function(index: int): void { ZaloClient.storage.avatarLimitMb = avatarLimitBox.sizes[index]; }
            }
        }
        SettingsRow {
            title: I18n.t("Xóa bộ nhớ tạm không dùng sau", "Remove unused cache after")
            ZComboBox {
                id: ageBox
                readonly property list<int> days: [7, 31, 90, 365]
                readonly property list<var> ageLabels: [I18n.t("7 ngày", "7 days"), I18n.t("1 tháng", "1 month"), I18n.t("3 tháng", "3 months"), I18n.t("1 năm", "1 year")]
                model: ageLabels
                currentIndex: Math.max(0, days.indexOf(ZaloClient.storage.maxAgeDays))
                onActivated: function(index: int): void { ZaloClient.storage.maxAgeDays = ageBox.days[index]; }
            }
        }
    }

    ConversationStorageDialog {
        id: conversationStorageDialog
    }

    ZConfirmDialog {
        id: clearArchiveDialog
        danger: true
        title: I18n.t("Xóa kho media đã tự lưu?", "Clear auto-saved media archive?")
        okText: I18n.t("Xóa kho", "Clear")
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Chỉ xóa tệp trong kho tự lưu; tin nhắn và thư mục Tải xuống không bị ảnh hưởng.",
                         "Clears auto-saved files only; messages and Downloads are untouched.")
        }
        onAccepted: ZaloClient.mediaArchive.clearArchive()
    }
}
