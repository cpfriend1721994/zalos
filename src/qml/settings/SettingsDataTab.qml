pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: dataTab
    spacing: Theme.dp(8)
    readonly property Item autoSaveSectionItem: autoSaveTitle
    readonly property Item backupSectionItem: backupTitle

    function captionFor(saved: bool, capped: bool): string {
        if (!saved) return I18n.t("Không tự lưu", "Not saved");
        return capped && ZaloClient.mediaArchive.maxAutoSaveMb > 0
            ? I18n.t("Tối đa %1 MB", "Up to %1 MB").arg(ZaloClient.mediaArchive.maxAutoSaveMb)
            : I18n.t("Mọi dung lượng", "Any size");
    }

    onVisibleChanged: if (visible) ZaloClient.mediaArchive.refreshStatsAsync()
    Component.onCompleted: if (visible) ZaloClient.mediaArchive.refreshStatsAsync()

    SettingsPhoneSyncCard { objectName: "phoneSyncCard" }

    SettingsSectionTitle {
        id: autoSaveTitle
        Layout.topMargin: Theme.dp(12)
        text: I18n.t("Tự lưu media về máy", "Auto-save media locally")
    }
    ZNote {
        Layout.leftMargin: Theme.dp(4)
        Layout.topMargin: Theme.dp(-4)
        text: I18n.t("Giữ sẵn một bản trên máy này để vẫn xem được khi liên kết hết hạn",
                     "Keeps a copy on this computer so it stays viewable after links expire")
    }

    SettingsTileFlow {
        id: autoSaveTiles
        objectName: "autoSaveTiles"
        count: 4

        SettingsMediaTile {
            objectName: "autoSavePhotosTile"
            width: autoSaveTiles.tileWidth
            iconName: "image"
            label: I18n.t("Ảnh", "Photos")
            checked: ZaloClient.mediaArchive.autoSavePhotos
            caption: dataTab.captionFor(checked, false)
            onToggled: function(v: bool): void { ZaloClient.mediaArchive.autoSavePhotos = v; }
        }
        SettingsMediaTile {
            objectName: "autoSaveVideosTile"
            width: autoSaveTiles.tileWidth
            iconName: "video"
            label: I18n.t("Video", "Videos")
            checked: ZaloClient.mediaArchive.autoSaveVideos
            caption: dataTab.captionFor(checked, true)
            onToggled: function(v: bool): void { ZaloClient.mediaArchive.autoSaveVideos = v; }
        }
        SettingsMediaTile {
            objectName: "autoSaveFilesTile"
            width: autoSaveTiles.tileWidth
            iconName: "file"
            label: I18n.t("Tệp", "Files")
            checked: ZaloClient.mediaArchive.autoSaveFiles
            caption: dataTab.captionFor(checked, true)
            onToggled: function(v: bool): void { ZaloClient.mediaArchive.autoSaveFiles = v; }
        }
        SettingsMediaTile {
            objectName: "autoSaveVoiceTile"
            width: autoSaveTiles.tileWidth
            iconName: "mic"
            label: I18n.t("Tin thoại", "Voice")
            checked: ZaloClient.mediaArchive.autoSaveVoice
            caption: dataTab.captionFor(checked, false)
            onToggled: function(v: bool): void { ZaloClient.mediaArchive.autoSaveVoice = v; }
        }
    }

    SettingsGroupCard {
        objectName: "autoSaveGroup"
        Layout.topMargin: Theme.dp(4)

        SettingsRow {
            objectName: "autoSaveLimitRow"
            title: I18n.t("Giới hạn mỗi video, tệp", "Limit per video or file")
            subtitle: I18n.t("Lớn hơn mức này sẽ không tự lưu", "Anything larger is not auto-saved")
            ZComboBox {
                id: mediaCapBox
                enabled: ZaloClient.mediaArchive.autoSaveVideos || ZaloClient.mediaArchive.autoSaveFiles
                readonly property list<int> caps: [10, 25, 50, 100, 250, 500, 0]
                readonly property list<var> sizeLabels: ["10 MB", "25 MB", "50 MB", "100 MB", "250 MB", "500 MB", I18n.t("Không giới hạn", "Unlimited")]
                model: sizeLabels
                currentIndex: Math.max(0, caps.indexOf(ZaloClient.mediaArchive.maxAutoSaveMb))
                onActivated: function(index: int): void { ZaloClient.mediaArchive.maxAutoSaveMb = mediaCapBox.caps[index]; }
            }
        }

        SettingsRow {
            objectName: "mediaArchiveSummaryCard"
            title: I18n.t("Đã tự lưu", "Auto-saved so far")
            subtitle: ZaloClient.storage.formatBytes(ZaloClient.mediaArchive.totalBytes) + " · " + ZaloClient.mediaArchive.totalFiles + I18n.t(" tệp", " files")
                      + (ZaloClient.mediaArchive.pendingCount > 0
                         ? " · " + ZaloClient.mediaArchive.pendingCount + I18n.t(" đang chờ tải", " queued")
                         : "")
            ZButton {
                objectName: "conversationStorageButton"
                variant: "secondary"
                text: I18n.t("Theo hội thoại", "By chat")
                enabled: ZaloClient.mediaArchive.totalBytes > 0
                onClicked: storageDialogLazy.open()
            }
            ZButton {
                variant: "danger"
                text: I18n.t("Xóa hết", "Clear all")
                enabled: ZaloClient.mediaArchive.totalBytes > 0
                onClicked: clearArchiveDialogLazy.open()
            }
        }
    }

    SettingsSectionTitle {
        id: backupTitle
        Layout.topMargin: Theme.dp(12)
        text: I18n.t("Sao lưu & chuyển máy", "Backup & transfer")
    }

    SettingsGroupCard {
        objectName: "backupGroup"

        SettingsRow {
            objectName: "backupRow"
            title: I18n.t("Tệp sao lưu", "Backup file")
            subtitle: I18n.t("Lưu dữ liệu ra tệp để cất giữ hoặc mang sang máy khác, khi nhập thì tin đang có vẫn giữ nguyên",
                             "Save your data to a file to keep or move to another computer, importing keeps existing messages")

            ZButton {
                objectName: "openBackupButton"
                variant: "secondary"
                text: I18n.t("Sao lưu…", "Back up…")
                enabled: !ZaloClient.dataTransfer.busy
                onClicked: backupDialogLazy.open()
            }
            ZButton {
                objectName: "importBackupButton"
                variant: "secondary"
                text: I18n.t("Nhập dữ liệu…", "Import…")
                enabled: !ZaloClient.dataTransfer.busy
                onClicked: importBackupPicker.open()
            }
        }
    }

    SettingsTransferStatus {
        objectName: "transferStatusCard"
        visible: ZaloClient.dataTransfer.busy || ZaloClient.dataTransfer.statusText !== ""
    }

    LazyPopup {
        id: backupDialogLazy
        SettingsBackupDialog {}
    }

    BackupFileCheck { id: backupFileCheck }

    ZFilePicker {
        id: importBackupPicker
        fileMode: ZFilePicker.OpenFile
        title: I18n.t("Chọn bản sao lưu Zalos hoặc Zalo PC", "Choose Zalos or Zalo PC backup")
        nameFilters: [I18n.t("Bản sao lưu (*.zbak *.zl.zip)", "Backups (*.zbak *.zl.zip)")]
        property string pickedFile: ""
        onAccepted: {
            importBackupPicker.pickedFile = TextUtils.urlText(importBackupPicker.selectedFile);
            if (backupFileCheck.isPcBackupArchive(importBackupPicker.pickedFile))
                importConsentLazy.open();
            else
                ZaloClient.dataTransfer.startImport(importBackupPicker.pickedFile);
        }
    }

    LazyPopup {
        id: importConsentLazy
        SettingsPcBackupConsent {
            onAccepted: ZaloClient.dataTransfer.startImport(importBackupPicker.pickedFile)
        }
    }

    LazyPopup {
        id: storageDialogLazy
        ConversationStorageDialog {}
    }

    ZLazyConfirm {
        id: clearArchiveDialogLazy
        danger: true
        title: I18n.t("Xóa kho media đã tự lưu?", "Clear auto-saved media archive?")
        message: I18n.t("Chỉ xóa tệp trong kho tự lưu; tin nhắn và thư mục Tải xuống không bị ảnh hưởng.",
                        "Clears auto-saved files only; messages and Downloads are untouched.")
        okText: I18n.t("Xóa kho", "Clear")
        onAccepted: ZaloClient.mediaArchive.clearArchive()
    }
}
