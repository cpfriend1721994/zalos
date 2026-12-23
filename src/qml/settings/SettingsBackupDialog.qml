pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZDialog {
    id: root
    objectName: "backupDialog"
    parent: T.Overlay.overlay
    x: root.parent ? Math.round((root.parent.width - root.width) / 2) : 0
    y: Math.round((root.overlayHeight - root.height) / 2)
    width: Math.round(Math.min(Theme.dp(564), T.Overlay.overlay.width - Theme.dp(32)))
    title: I18n.t("Sao lưu dữ liệu", "Back up data")
    contentSpacing: Theme.dp(12)

    readonly property real overlayHeight: root.parent ? root.parent.height : 0
    property int step: 1
    property bool pickedPc: false
    property string phase: "idle"
    property string resultText: ""
    readonly property bool anyPicked: expMessages.checked || expPhotos.checked || expVideos.checked || expFiles.checked || expVoice.checked
    readonly property bool toPc: root.pickedPc && expMessages.checked
    readonly property bool running: root.phase === "running"
    readonly property bool done: root.phase === "done"
    readonly property string totalSize: root.sizeOf(expMessages.checked, expPhotos.checked, expVideos.checked, expFiles.checked, expVoice.checked)

    function sizeOf(messages: bool, photos: bool, videos: bool, files: bool, voice: bool): string {
        return ZaloClient.storage.formatBytes(ZaloClient.dataTransfer.estimateRevision >= 0
            ? ZaloClient.dataTransfer.estimatedBytes(messages, photos, videos, files, voice) : 0);
    }

    function joined(list: string, picked: bool, name: string): string {
        if (!picked) return list;
        return list === "" ? name : list + ", " + name;
    }

    function pickedNames(): string {
        let names = root.joined("", expMessages.checked, expMessages.label);
        names = root.joined(names, expPhotos.checked, expPhotos.label);
        names = root.joined(names, expVideos.checked, expVideos.label);
        names = root.joined(names, expFiles.checked, expFiles.label);
        return root.joined(names, expVoice.checked, expVoice.label);
    }

    function goTo(next: int): void {
        root.phase = "idle";
        root.resultText = "";
        root.step = next;
        stepFlick.contentY = 0;
    }

    function chooseDestination(): void {
        if (root.toPc) {
            pcConsent.open();
            return;
        }
        exportBackupPicker.open();
    }

    function beginTransfer(): void {
        root.resultText = "";
        root.phase = "running";
    }

    onAboutToShow: {
        root.goTo(1);
        ZaloClient.dataTransfer.refreshEstimateAsync();
    }

    component StepHint: ZText {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
    }

    component SummaryLine: RowLayout {
        id: summaryLine
        property string name: ""
        property string value: ""
        Layout.fillWidth: true
        spacing: Theme.dp(12)

        ZText {
            Layout.preferredWidth: Theme.dp(84)
            Layout.alignment: Qt.AlignTop
            wrapMode: Text.WordWrap
            text: summaryLine.name
            color: ThemeManager.secondaryTextColor
        }
        ZText {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: summaryLine.value
        }
    }

    component TargetOption: Rectangle {
        id: targetOption
        property string iconName: ""
        property string label: ""
        property string hint: ""
        property bool selected: false
        property bool available: true
        signal chosen()

        function pick(): void {
            if (targetOption.available) targetOption.chosen();
        }

        Layout.fillWidth: true
        implicitHeight: targetRow.implicitHeight + Theme.dp(24)
        radius: Theme.dp(10)
        opacity: targetOption.available ? 1 : 0.5
        color: targetOption.selected ? Theme.zaloBlueLight : ThemeManager.cardBackgroundColor
        border.width: targetOption.selected || targetOption.activeFocus ? 2 : 1
        border.color: targetOption.selected || targetOption.activeFocus || (targetMouse.containsMouse && targetOption.available)
                      ? Theme.zaloBlue : ThemeManager.borderColor
        activeFocusOnTab: targetOption.available
        Keys.onSpacePressed: function(event: KeyEvent): void { targetOption.pick(); event.accepted = true; }
        Keys.onReturnPressed: function(event: KeyEvent): void { targetOption.pick(); event.accepted = true; }
        Accessible.role: Accessible.RadioButton
        Accessible.name: targetOption.label
        Accessible.description: targetOption.hint
        Accessible.checkable: true
        Accessible.checked: targetOption.selected
        Accessible.onPressAction: targetOption.pick()

        RowLayout {
            id: targetRow
            anchors.left: targetOption.left
            anchors.right: targetOption.right
            anchors.leftMargin: Theme.dp(14)
            anchors.rightMargin: Theme.dp(12)
            anchors.verticalCenter: targetOption.verticalCenter
            spacing: Theme.dp(12)

            ZIcon {
                name: targetOption.iconName
                size: 22
                color: targetOption.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: targetOption.label
                    font.weight: Font.DemiBold
                    color: targetOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
                }
                ZText {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: targetOption.hint
                    font.pixelSize: Theme.fontCaption
                    color: ThemeManager.secondaryTextColor
                }
            }

            ZRadio {
                enabled: targetOption.available
                checked: targetOption.selected
                onClicked: targetOption.pick()
            }
        }

        MouseArea {
            id: targetMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: targetOption.available ? Qt.PointingHandCursor : Qt.ForbiddenCursor
            onClicked: targetOption.pick()
        }
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.ceil(wizardColumn.implicitHeight)

        ColumnLayout {
            id: wizardColumn
            width: root.availableWidth
            spacing: Theme.dp(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(8)

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(4)
                    Repeater {
                        model: 3
                        Rectangle {
                            id: stepBar
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp(4)
                            radius: height / 2
                            color: stepBar.index < root.step ? Theme.zaloBlue : ThemeManager.borderColor
                        }
                    }
                }

                ZText {
                    objectName: "backupStepLabel"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.weight: Font.DemiBold
                    text: root.step === 1 ? I18n.t("Bước 1/3: Chọn nội dung", "Step 1 of 3: Choose what to back up")
                        : (root.step === 2 ? I18n.t("Bước 2/3: Chọn ứng dụng sẽ mở tệp", "Step 2 of 3: Choose the app that will open it")
                                           : I18n.t("Bước 3/3: Lưu tệp", "Step 3 of 3: Save the file"))
                }
            }

            Flickable {
                id: stepFlick
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(stepColumn.implicitHeight, Math.max(Theme.dp(90), root.overlayHeight - Theme.dp(260)))
                contentHeight: stepColumn.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }

                ColumnLayout {
                    id: stepColumn
                    width: root.availableWidth
                    spacing: 0

                    ColumnLayout {
                        visible: root.step === 1
                        Layout.fillWidth: true
                        spacing: Theme.dp(10)

                        StepHint {
                            text: I18n.t("Không gồm trò chuyện ẩn", "Hidden chats are not included")
                        }

                        SettingsTileFlow {
                            id: exportTiles
                            objectName: "exportTiles"
                            count: 5

                            SettingsMediaTile {
                                id: expMessages
                                objectName: "expMessagesTile"
                                width: exportTiles.tileWidth
                                iconName: "chat"
                                label: I18n.t("Tin nhắn", "Messages")
                                checked: true
                                caption: root.sizeOf(true, false, false, false, false)
                                onToggled: function(v: bool): void { expMessages.checked = v; }
                            }
                            SettingsMediaTile {
                                id: expPhotos
                                objectName: "expPhotosTile"
                                width: exportTiles.tileWidth
                                iconName: "image"
                                label: I18n.t("Ảnh", "Photos")
                                checked: true
                                caption: root.sizeOf(false, true, false, false, false)
                                onToggled: function(v: bool): void { expPhotos.checked = v; }
                            }
                            SettingsMediaTile {
                                id: expVideos
                                objectName: "expVideosTile"
                                width: exportTiles.tileWidth
                                iconName: "video"
                                label: I18n.t("Video", "Videos")
                                checked: true
                                caption: root.sizeOf(false, false, true, false, false)
                                onToggled: function(v: bool): void { expVideos.checked = v; }
                            }
                            SettingsMediaTile {
                                id: expFiles
                                objectName: "expFilesTile"
                                width: exportTiles.tileWidth
                                iconName: "file"
                                label: I18n.t("Tệp", "Files")
                                checked: true
                                caption: root.sizeOf(false, false, false, true, false)
                                onToggled: function(v: bool): void { expFiles.checked = v; }
                            }
                            SettingsMediaTile {
                                id: expVoice
                                objectName: "expVoiceTile"
                                width: exportTiles.tileWidth
                                iconName: "mic"
                                label: I18n.t("Tin thoại", "Voice")
                                checked: true
                                caption: root.sizeOf(false, false, false, false, true)
                                onToggled: function(v: bool): void { expVoice.checked = v; }
                            }
                        }

                        StepHint {
                            objectName: "exportTotalLabel"
                            text: root.anyPicked ? I18n.t("Tổng khoảng %1", "About %1 in total").arg(root.totalSize)
                                                 : I18n.t("Hãy chọn ít nhất một loại", "Choose at least one kind")
                        }
                    }

                    ColumnLayout {
                        visible: root.step === 2
                        Layout.fillWidth: true
                        spacing: Theme.dp(10)

                        TargetOption {
                            objectName: "backupTargetZalos"
                            iconName: "archive"
                            label: "Zalos"
                            hint: I18n.t("Đầy đủ nhất, tệp .zbak không mã hóa nên hãy giữ cẩn thận",
                                         "The most complete, the .zbak file is not encrypted so keep it safe")
                            selected: !root.toPc
                            onChosen: root.pickedPc = false
                        }

                        TargetOption {
                            objectName: "backupTargetPc"
                            iconName: "laptop"
                            label: "Zalo PC"
                            hint: expMessages.checked
                                  ? I18n.t("Tệp .zl.zip, một số loại tin có thể bị bỏ qua", "A .zl.zip file, some message types may be skipped")
                                  : I18n.t("Cần chọn Tin nhắn ở bước 1", "Select Messages in step 1 first")
                            available: expMessages.checked
                            selected: root.toPc
                            onChosen: root.pickedPc = true
                        }
                    }

                    ColumnLayout {
                        visible: root.step === 3
                        Layout.fillWidth: true
                        spacing: Theme.dp(10)

                        SummaryLine {
                            objectName: "backupSummaryContent"
                            name: I18n.t("Nội dung", "Content")
                            value: root.pickedNames()
                        }
                        SummaryLine {
                            objectName: "backupSummaryTarget"
                            name: I18n.t("Mở bằng", "Opens in")
                            value: root.toPc ? "Zalo PC (.zl.zip)" : "Zalos (.zbak)"
                        }
                        SummaryLine {
                            name: I18n.t("Dung lượng", "Size")
                            value: I18n.t("Khoảng %1", "About %1").arg(root.totalSize)
                        }

                        SettingsTransferStatus {
                            objectName: "backupProgressCard"
                            visible: root.running && ZaloClient.dataTransfer.busy
                        }

                        StepHint {
                            visible: root.running
                            text: I18n.t("Bạn có thể đóng cửa sổ này, việc sao lưu vẫn tiếp tục", "You can close this window, the backup keeps going")
                        }

                        RowLayout {
                            objectName: "backupResultRow"
                            visible: root.resultText !== ""
                            Layout.fillWidth: true
                            spacing: Theme.dp(10)

                            ZIcon {
                                Layout.alignment: Qt.AlignTop
                                name: root.done ? "check" : "info"
                                size: 20
                                color: root.done ? Theme.onlineGreen : Theme.badgeRed
                            }
                            ZText {
                                objectName: "backupResultText"
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                text: root.resultText
                            }
                        }
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: footerFlow.implicitHeight

                Flow {
                    id: footerFlow
                    width: root.availableWidth
                    layoutDirection: Qt.RightToLeft
                    spacing: Theme.dp(8)

                    ZButton {
                        objectName: "backupNextButton"
                        variant: "accent"
                        enabled: root.anyPicked && (root.step < 3 || root.running || root.done || !ZaloClient.dataTransfer.busy)
                        text: root.step < 3 ? I18n.t("Tiếp tục", "Continue")
                            : (root.done ? I18n.t("Xong", "Done")
                               : (root.running ? I18n.t("Đóng", "Close") : I18n.t("Chọn chỗ lưu…", "Choose where to save…")))
                        onClicked: {
                            if (root.step < 3) root.goTo(root.step + 1);
                            else if (root.done || root.running) root.close();
                            else root.chooseDestination();
                        }
                    }

                    ZButton {
                        objectName: "backupBackButton"
                        visible: root.step > 1 && !root.running && !root.done
                        variant: "secondary"
                        text: I18n.t("Quay lại", "Back")
                        onClicked: root.goTo(root.step - 1)
                    }
                }
            }
        }
    }

    Connections {
        target: ZaloClient.dataTransfer
        function onExportFinished(ok: bool, destPath: string, message: string): void {
            if (!root.running) return;
            root.phase = ok ? "done" : "failed";
            root.resultText = message;
        }
    }

    ZFilePicker {
        id: exportBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu tệp sao lưu Zalos", "Save Zalos backup")
        nameFilters: [I18n.t("Tệp sao lưu Zalos (*.zbak)", "Zalos backups (*.zbak)")]
        currentFile: ZaloClient.downloadFileUrl("zalos-backup.zbak")
        onAccepted: {
            root.beginTransfer();
            ZaloClient.dataTransfer.startExport(
                TextUtils.urlText(selectedFile), expMessages.checked, expPhotos.checked,
                expVideos.checked, expFiles.checked, expVoice.checked);
        }
    }

    ZFilePicker {
        id: exportPcBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu bản sao lưu Zalo PC", "Save Zalo PC backup")
        nameFilters: [I18n.t("Bản sao lưu Zalo PC (*.zl.zip)", "Zalo PC backups (*.zl.zip)")]
        onAccepted: {
            root.beginTransfer();
            ZaloClient.dataTransfer.startPcBackupExport(
                TextUtils.urlText(selectedFile), expMessages.checked, expPhotos.checked,
                expVideos.checked, expFiles.checked, expVoice.checked);
        }
    }

    SettingsPcBackupConsent {
        id: pcConsent
        onAccepted: {
            exportPcBackupPicker.currentFile = ZaloClient.downloadFileUrl(
                "backup_zalo_" + TextUtils.formatLocalTime(TextUtils.nowMs(), "dd_MM_yyyy") + ".zl.zip");
            exportPcBackupPicker.open();
        }
    }
}
