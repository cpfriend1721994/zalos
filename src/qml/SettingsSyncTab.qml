pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: syncTab
    spacing: 12
    readonly property Item backupSectionItem: backupSectionTitle

    function refresh(): void {
        ZaloClient.mediaArchive.refreshStatsAsync();
        ZaloClient.dataTransfer.refreshEstimateAsync();
    }

    onVisibleChanged: if (visible) refresh()
    Component.onCompleted: if (visible) refresh()

    component SectionTitle: Text {
        Layout.fillWidth: true
        font.family: Theme.fontFamily
        font.weight: Font.DemiBold
        font.pixelSize: Theme.fontSubtitle
        color: ThemeManager.textColor
        wrapMode: Text.WordWrap
    }

    component SectionHint: Text {
        Layout.fillWidth: true
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
        wrapMode: Text.WordWrap
    }

    component SettingRow: Rectangle {
        id: settingRow
        property string title: ""
        property bool outlined: false
        default property alias trailing: trailingSlot.data

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), settingLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor
        border.color: outlined ? ThemeManager.borderColor : "transparent"
        border.width: outlined ? 1 : 0

        Flow {
            id: settingLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            Text {
                textFormat: Text.PlainText
                width: Math.max(Theme.dp(150), settingLayout.width - trailingSlot.width - settingLayout.spacing)
                text: settingRow.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
                wrapMode: Text.WordWrap
            }

            RowLayout {
                id: trailingSlot
                spacing: 8
            }
        }
    }

    component ToggleRow: Rectangle {
        id: toggleRow
        property string title: ""
        property bool checked: false
        signal toggled(bool value)

        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(48), toggleLayout.implicitHeight + Theme.dp(20))
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        RowLayout {
            id: toggleLayout
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.dp(16)
            anchors.rightMargin: Theme.dp(12)
            spacing: Theme.dp(12)

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                text: toggleRow.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: ThemeManager.textColor
                wrapMode: Text.WordWrap
            }

            ZSwitch {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                Layout.leftMargin: 12
                checked: toggleRow.checked
                onToggled: function(value) { toggleRow.toggled(value); }
            }
        }
    }

    SectionTitle { text: I18n.t("Đồng bộ từ điện thoại", "Sync from phone") }
    SectionHint {
        text: I18n.t("Chuyển lịch sử tin nhắn cũ từ Zalo trên điện thoại sang máy tính để xem lại cả khi mất mạng. Điện thoại sẽ hỏi xác nhận trước khi gửi.",
                     "Transfer older chat history from Zalo on your phone to this computer so it stays readable offline. Your phone asks for confirmation before sending.")
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: syncContentCol.implicitHeight + 32
        radius: 10
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: syncContentCol
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 14

                Rectangle {
                    Layout.preferredWidth: Theme.dp(44)
                    Layout.preferredHeight: Theme.dp(44)
                    radius: Theme.dp(22)
                    color: ZaloClient.mobileSyncState === 4 ? "#262BB673"
                           : (ZaloClient.mobileSyncState === 5 ? "#26E5383B" : "#1F0068FF")

                    ZIcon {
                        anchors.centerIn: parent
                        name: ZaloClient.mobileSyncState === 4 ? "check" : (ZaloClient.mobileSyncState === 5 ? "close" : "refresh")
                        size: 22
                        color: ZaloClient.mobileSyncState === 4 ? "#2BB673"
                               : (ZaloClient.mobileSyncState === 5 ? "#E5383B" : Theme.zaloBlue)
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: ZaloClient.mobileSyncState === 0
                              ? I18n.t("Đồng bộ tin nhắn từ điện thoại", "Sync messages from phone")
                              : (ZaloClient.mobileSyncState === 4
                                 ? I18n.t("Đã đồng bộ thành công ✅", "Synced successfully ✅")
                                 : (ZaloClient.mobileSyncState === 5
                                    ? I18n.t("Đồng bộ chưa thành công", "Sync didn't complete")
                                    : I18n.t("Đang đồng bộ...", "Syncing in progress...")))
                        wrapMode: Text.WordWrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBodyLarge
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: ZaloClient.mobileSyncStatus.length > 0
                              ? ZaloClient.mobileSyncStatus
                              : I18n.t("Giữ nguyên mọi tin nhắn đang có trên máy tính này.",
                                       "Keeps all messages already on this computer.")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSmall
                        color: ThemeManager.secondaryTextColor
                        wrapMode: Text.WordWrap
                    }
                }
            }

            ProgressBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 6
                visible: ZaloClient.mobileSyncState >= 1 && ZaloClient.mobileSyncState <= 3
                value: ZaloClient.mobileSyncProgress / 100.0
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                Item { Layout.fillWidth: true }

                Rectangle {
                    visible: ZaloClient.mobileSyncState === 1 || ZaloClient.mobileSyncState === 2
                    Layout.preferredWidth: 80
                    Layout.preferredHeight: 32
                    radius: 6
                    color: cancelHover.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: I18n.t("Hủy", "Cancel")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: ThemeManager.textColor
                    }
                    MouseArea {
                        id: cancelHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.cancelMobileSync()
                    }
                }

                Rectangle {
                    visible: ZaloClient.mobileSyncState === 0 || ZaloClient.mobileSyncState === 4 || ZaloClient.mobileSyncState === 5
                    Layout.preferredWidth: syncBtnText.implicitWidth + 24
                    Layout.preferredHeight: 34
                    radius: 6
                    color: syncBtnHover.containsMouse ? Theme.zaloBlueHover : Theme.zaloBlue

                    Text {
                        textFormat: Text.PlainText
                        id: syncBtnText
                        anchors.centerIn: parent
                        text: ZaloClient.mobileSyncState === 4
                              ? I18n.t("Đồng bộ lại", "Sync again")
                              : (ZaloClient.mobileSyncState === 5
                                 ? I18n.t("Thử lại", "Retry")
                                 : I18n.t("Bắt đầu đồng bộ", "Start sync"))
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                        color: "#FFFFFF"
                    }
                    MouseArea {
                        id: syncBtnHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: ZaloClient.requestMobileSync()
                    }
                }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SectionTitle { text: I18n.t("Tự lưu media về máy", "Auto-save media locally") }
    SectionHint {
        text: I18n.t("Tự tải ngầm ảnh, tin nhắn thoại, video và tệp vào kho riêng trên máy để xem lại ngay cả khi liên kết cũ đã hết hạn.",
                     "Automatically save photos, voice messages, videos and files into a local archive so they stay viewable even after links expire.")
    }

    ToggleRow {
        title: I18n.t("Tự lưu hình ảnh", "Auto-save photos")
        checked: ZaloClient.mediaArchive.autoSavePhotos
        onToggled: (v) => ZaloClient.mediaArchive.autoSavePhotos = v
    }
    ToggleRow {
        title: I18n.t("Tự lưu tin nhắn thoại", "Auto-save voice messages")
        checked: ZaloClient.mediaArchive.autoSaveVoice
        onToggled: (v) => ZaloClient.mediaArchive.autoSaveVoice = v
    }
    ToggleRow {
        title: I18n.t("Tự lưu video", "Auto-save videos")
        checked: ZaloClient.mediaArchive.autoSaveVideos
        onToggled: (v) => ZaloClient.mediaArchive.autoSaveVideos = v
    }
    ToggleRow {
        title: I18n.t("Tự lưu tệp tin", "Auto-save files")
        checked: ZaloClient.mediaArchive.autoSaveFiles
        onToggled: (v) => ZaloClient.mediaArchive.autoSaveFiles = v
    }
    SettingRow {
        outlined: true
        title: I18n.t("Giới hạn kích thước tự tải video & tệp", "Max size per auto-saved video or file")
        ZComboBox {
            id: mediaCapBox
            readonly property list<int> caps: [10, 25, 50, 100, 250, 500, 0]
            model: ["10 MB", "25 MB", "50 MB", "100 MB", "250 MB", "500 MB", I18n.t("Không giới hạn", "Unlimited")]
            currentIndex: Math.max(0, caps.indexOf(ZaloClient.mediaArchive.maxAutoSaveMb))
            onActivated: (index) => ZaloClient.mediaArchive.maxAutoSaveMb = mediaCapBox.caps[index]
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: ThemeManager.borderColor
    }

    SectionTitle {
        id: backupSectionTitle
        objectName: "backupSectionTitle"
        text: I18n.t("Sao lưu & chuyển máy", "Backup & transfer")
    }
    SectionHint {
        text: I18n.t("Xuất tin nhắn và media đã lưu thành một tệp dự phòng để chuyển sang máy khác, hoặc nhập lại vào đúng tài khoản này mà không ghi đè dữ liệu hiện có.",
                     "Export saved messages and media into a single backup file to move to another computer, or merge it back into this account without overwriting existing data.")
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: exportCardCol.implicitHeight + Theme.dp(24)
        radius: Theme.dp(10)
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ColumnLayout {
            id: exportCardCol
            anchors.fill: parent
            anchors.margins: Theme.dp(12)
            spacing: Theme.dp(10)

            Flow {
                Layout.fillWidth: true
                spacing: Theme.dp(12)
                ZCheckBox { id: expMessages; checked: true; text: I18n.t("Tin nhắn", "Messages"); onToggled: (v) => expMessages.checked = v }
                ZCheckBox { id: expPhotos; checked: true; text: I18n.t("Ảnh", "Photos"); onToggled: (v) => expPhotos.checked = v }
                ZCheckBox { id: expVideos; checked: true; text: I18n.t("Video", "Videos"); onToggled: (v) => expVideos.checked = v }
                ZCheckBox { id: expFiles; checked: true; text: I18n.t("Tệp", "Files"); onToggled: (v) => expFiles.checked = v }
                ZCheckBox { id: expVoice; checked: true; text: I18n.t("Tin thoại", "Voice"); onToggled: (v) => expVoice.checked = v }
            }

            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: I18n.t("Dung lượng dự kiến: ", "Estimated size: ")
                      + ZaloClient.storage.formatBytes(
                          ZaloClient.dataTransfer.estimateRevision >= 0
                          ? ZaloClient.dataTransfer.estimatedBytes(
                              expMessages.checked, expPhotos.checked, expVideos.checked,
                              expFiles.checked, expVoice.checked)
                          : 0)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Flow {
                objectName: "backupActionRow"
                Layout.fillWidth: true
                spacing: Theme.dp(8)
                ZButton {
                    text: I18n.t("Xuất dữ liệu…", "Export data…")
                    enabled: !ZaloClient.dataTransfer.busy
                             && (expMessages.checked || expPhotos.checked || expVideos.checked || expFiles.checked || expVoice.checked)
                    onClicked: exportBackupPicker.open()
                }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Xuất cho Zalo PC…", "Export for Zalo PC…")
                    enabled: !ZaloClient.dataTransfer.busy && expMessages.checked
                    onClicked: pcKeyDialog.ask("export", "")
                }
                ZButton {
                    variant: "secondary"
                    text: I18n.t("Nhập dữ liệu…", "Import data…")
                    enabled: !ZaloClient.dataTransfer.busy
                    onClicked: importBackupPicker.open()
                }
                ZButton {
                    variant: "secondary"
                    visible: ZaloClient.dataTransfer.busy
                    text: I18n.t("Hủy", "Cancel")
                    onClicked: ZaloClient.dataTransfer.cancel()
                }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Tệp .zbak chỉ Zalos mở được và không được bảo vệ, hãy cất giữ cẩn thận. Tệp .zl.zip mở được bằng Zalo PC và cần đang đăng nhập. Trò chuyện ẩn không được xuất.",
                             ".zbak opens only in Zalos and is not protected, so keep it somewhere safe. .zl.zip opens in Zalo PC and needs you to be signed in. Hidden chats are not exported.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            Rectangle {
                visible: ZaloClient.dataTransfer.busy
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(6)
                radius: Theme.dp(3)
                color: ThemeManager.controlBorderColor
                Rectangle {
                    width: parent.width * Math.max(0.02, ZaloClient.dataTransfer.progress)
                    height: parent.height
                    radius: Theme.dp(3)
                    color: Theme.zaloBlue
                }
            }

            Text {
                textFormat: Text.PlainText
                visible: ZaloClient.dataTransfer.statusText.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: ZaloClient.dataTransfer.statusText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
        }
    }

    ZFilePicker {
        id: exportBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu tệp sao lưu Zalos", "Save Zalos backup")
        nameFilters: [I18n.t("Tệp sao lưu Zalos (*.zbak)", "Zalos backups (*.zbak)")]
        currentFile: ZaloClient.downloadFileUrl("zalos-backup.zbak")
        onAccepted: ZaloClient.dataTransfer.startExport(
            selectedFile.toString(), expMessages.checked, expPhotos.checked,
            expVideos.checked, expFiles.checked, expVoice.checked)
    }

    ZFilePicker {
        id: exportPcBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu bản sao lưu Zalo PC", "Save Zalo PC backup")
        nameFilters: [I18n.t("Bản sao lưu Zalo PC (*.zl.zip)", "Zalo PC backups (*.zl.zip)")]
        onAccepted: ZaloClient.dataTransfer.startPcBackupExport(
            selectedFile.toString(),
            expMessages.checked, expPhotos.checked, expVideos.checked, expFiles.checked, expVoice.checked)
    }

    ZFilePicker {
        id: importBackupPicker
        fileMode: ZFilePicker.OpenFile
        title: I18n.t("Chọn bản sao lưu Zalos hoặc Zalo PC", "Choose Zalos or Zalo PC backup")
        nameFilters: [I18n.t("Bản sao lưu (*.zbak *.zl.zip)", "Backups (*.zbak *.zl.zip)")]
        onAccepted: {
            const file = selectedFile.toString()
            if (file.toLowerCase().endsWith(".zl.zip")) pcKeyDialog.ask("import", file)
            else ZaloClient.dataTransfer.startImport(file)
        }
    }

    ZConfirmDialog {
        id: pcKeyDialog
        objectName: "pcBackupConsentDialog"
        property string action: ""
        property string file: ""
        function ask(nextAction: string, nextFile: string): void {
            pcKeyDialog.action = nextAction
            pcKeyDialog.file = nextFile
            pcKeyDialog.open()
        }
        maxWidth: Theme.dp(380)
        title: I18n.t("Dùng bản sao lưu Zalo PC?", "Use a Zalo PC backup?")
        okText: I18n.t("Tiếp tục", "Continue")
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Để mở hoặc tạo tệp .zl.zip, Zalos cần lấy mã khóa sao lưu từ Zalo như Zalo PC. Zalo có thể ghi nhận đây là một lần đăng nhập Zalo PC trên tài khoản của bạn.",
                         "To open or create a .zl.zip file, Zalos needs to get your backup key from Zalo the way Zalo PC does. Zalo may record this as a Zalo PC sign-in on your account.")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
        onAccepted: {
            const nextAction = pcKeyDialog.action
            const nextFile = pcKeyDialog.file
            pcKeyDialog.action = ""
            pcKeyDialog.file = ""
            if (nextAction === "import") {
                ZaloClient.dataTransfer.startImport(nextFile)
            } else if (nextAction === "export") {
                exportPcBackupPicker.currentFile = ZaloClient.downloadFileUrl(
                    "backup_zalo_" + Qt.formatDateTime(new Date(), "dd_MM_yyyy") + ".zl.zip")
                exportPcBackupPicker.open()
            }
        }
        onRejected: {
            pcKeyDialog.action = ""
            pcKeyDialog.file = ""
        }
    }
}
