pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: dataTab
    spacing: Theme.dp8
    readonly property Item autoSaveSectionItem: autoSaveTitle
    readonly property Item backupSectionItem: backupTitle

    onVisibleChanged: if (visible) ZaloClient.mediaArchive.refreshStatsAsync()
    Component.onCompleted: if (visible) ZaloClient.mediaArchive.refreshStatsAsync()

    SettingsPhoneSyncCard { objectName: "phoneSyncCard" }

    SettingsSectionTitle {
        id: autoSaveTitle
        Layout.topMargin: Theme.dp12
        text: I18n.t("Tự lưu media về máy", "Auto-save media locally")
    }
    ZNote {
        Layout.leftMargin: Theme.dp4
        Layout.topMargin: Theme.dp(-4)
        text: I18n.t("Giữ sẵn một bản trên máy này để vẫn xem được khi liên kết hết hạn",
                     "Keeps a copy on this computer so it stays viewable after links expire")
    }

    SettingsTileFlow {
        id: autoSaveTiles
        objectName: "autoSaveTiles"
        count: 4

        SettingTile {
            setting: "autoSavePhotosTile"
            glyph: "image"
            width: autoSaveTiles.tileWidth
        }
        SettingTile {
            setting: "autoSaveVideosTile"
            glyph: "video"
            width: autoSaveTiles.tileWidth
        }
        SettingTile {
            setting: "autoSaveFilesTile"
            glyph: "file"
            width: autoSaveTiles.tileWidth
        }
        SettingTile {
            setting: "autoSaveVoiceTile"
            glyph: "mic"
            width: autoSaveTiles.tileWidth
        }
    }

    SettingsGroupCard {
        objectName: "autoSaveGroup"
        Layout.topMargin: Theme.dp4

        SettingMenu {
            setting: "autoSaveLimitRow"
            menuEnabled: ZaloClient.mediaArchive.autoSaveVideos || ZaloClient.mediaArchive.autoSaveFiles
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
                onClicked: Confirm.clearMediaArchive()
            }
        }
    }

    SettingsSectionTitle {
        id: backupTitle
        Layout.topMargin: Theme.dp12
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
}
