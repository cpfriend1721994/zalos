pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZDialog {
    id: root
    objectName: "backupDialog"
    parent: ZOverlay.overlay
    x: root.parent ? Math.round((root.parent.width - root.width) / 2) : 0
    y: Math.round((root.overlayHeight - root.height) / 2)
    width: Math.round(Math.min(Theme.dp(564), ZOverlay.overlay.width - Theme.dp32))
    title: I18n.t("Sao lưu dữ liệu", "Back up data")
    contentSpacing: Theme.dp12

    readonly property real overlayHeight: root.parent ? root.parent.height : 0
    readonly property BackupPlan plan: BackupPlan {}

    function chooseDestination(): void {
        if (root.plan.toPc) pcConsent.open();
        else exportBackupPicker.open();
    }

    onAboutToShow: {
        root.plan.restart();
        stepFlick.contentY = 0;
    }

    component SummaryLine: RowLayout {
        id: summaryLine
        property string name: ""
        property string value: ""
        Layout.fillWidth: true
        spacing: Theme.dp12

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

    component TargetOption: ZTile {
        id: targetOption
        property string glyph: ""
        property string label: ""
        property string hint: ""
        signal chosen()

        Layout.fillWidth: true
        Layout.preferredHeight: targetRow.implicitHeight + Theme.dp24
        radius: Theme.dp10
        opacity: targetOption.available ? 1 : 0.5
        color: ThemeManager.cardBackgroundColor
        selectedColor: Theme.zaloBlueLight
        borderWidth: targetOption.activeFocus ? 2 : 1
        selectedBorderWidth: 2
        borderColor: targetOption.activeFocus || (targetOption.hovered && targetOption.available) ? Theme.zaloBlue : ThemeManager.borderColor
        selectedBorderColor: Theme.zaloBlue
        onClicked: targetOption.chosen()
        activeFocusOnTab: targetOption.available
        Accessible.role: Accessible.RadioButton
        Accessible.name: targetOption.label
        Accessible.description: targetOption.hint
        Accessible.checkable: true
        Accessible.checked: targetOption.selected

        RowLayout {
            id: targetRow
            anchors.left: targetOption.left
            anchors.right: targetOption.right
            anchors.leftMargin: Theme.dp14
            anchors.rightMargin: Theme.dp12
            anchors.verticalCenter: targetOption.verticalCenter
            spacing: Theme.dp12

            ZIcon {
                name: targetOption.glyph
                size: 22
                color: targetOption.selected ? Theme.zaloBlueTonalText : ThemeManager.secondaryTextColor
            }

            ZTextPair {
                Layout.fillWidth: true
                title: targetOption.label
                titleLines: 0
                titleColor: targetOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
                detail: targetOption.hint
                detailLines: 0
            }

            ZRadio {
                enabled: targetOption.available
                checked: targetOption.selected
                onClicked: targetOption.click()
            }
        }

    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.ceil(wizardColumn.implicitHeight)

        ColumnLayout {
            id: wizardColumn
            width: root.availableWidth
            spacing: Theme.dp12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp4
                    Repeater {
                        model: 3
                        Rectangle {
                            id: stepBar
                            required property int index
                            Layout.fillWidth: true
                            Layout.preferredHeight: Theme.dp4
                            radius: height / 2
                            color: stepBar.index < root.plan.step ? Theme.zaloBlue : ThemeManager.borderColor
                        }
                    }
                }

                ZText {
                    objectName: "backupStepLabel"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    font.weight: Font.DemiBold
                    text: root.plan.stepText
                }
            }

            Flickable {
                id: stepFlick
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(stepColumn.implicitHeight, Math.max(Theme.dp(90), root.overlayHeight - Theme.dp(260)))
                contentHeight: stepColumn.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }

                ColumnLayout {
                    id: stepColumn
                    width: root.availableWidth
                    spacing: 0

                    ColumnLayout {
                        visible: root.plan.step === 1
                        Layout.fillWidth: true
                        spacing: Theme.dp10

                        ZNote {
                            text: I18n.t("Không gồm trò chuyện ẩn", "Hidden chats are not included")
                        }

                        SettingsTileFlow {
                            id: exportTiles
                            objectName: "exportTiles"
                            count: 5

                            Repeater {
                                model: root.plan
                                SettingsMediaTile {
                                    id: exportTile
                                    required property int index
                                    required property string name
                                    required property bool picked
                                    required glyph
                                    required label
                                    required caption
                                    objectName: exportTile.name
                                    width: exportTiles.tileWidth
                                    checked: exportTile.picked
                                    onToggled: function(value: bool): void { root.plan.pick(exportTile.index, value); }
                                }
                            }
                        }

                        ZNote {
                            objectName: "exportTotalLabel"
                            text: root.plan.anyPicked ? I18n.t("Tổng khoảng %1", "About %1 in total").arg(root.plan.totalSize)
                                                 : I18n.t("Hãy chọn ít nhất một loại", "Choose at least one kind")
                        }
                    }

                    ColumnLayout {
                        visible: root.plan.step === 2
                        Layout.fillWidth: true
                        spacing: Theme.dp10

                        TargetOption {
                            objectName: "backupTargetZalos"
                            glyph: "archive"
                            label: "Zalos"
                            hint: I18n.t("Đầy đủ nhất, tệp .zbak không mã hóa nên hãy giữ cẩn thận",
                                         "The most complete, the .zbak file is not encrypted so keep it safe")
                            selected: !root.plan.toPc
                            onChosen: root.plan.toPc = false
                        }

                        TargetOption {
                            objectName: "backupTargetPc"
                            glyph: "laptop"
                            label: "Zalo PC"
                            hint: root.plan.messagesPicked
                                  ? I18n.t("Tệp .zl.zip, một số loại tin có thể bị bỏ qua", "A .zl.zip file, some message types may be skipped")
                                  : I18n.t("Cần chọn Tin nhắn ở bước 1", "Select Messages in step 1 first")
                            available: root.plan.messagesPicked
                            selected: root.plan.toPc
                            onChosen: root.plan.toPc = true
                        }
                    }

                    ColumnLayout {
                        visible: root.plan.step === 3
                        Layout.fillWidth: true
                        spacing: Theme.dp10

                        SummaryLine {
                            objectName: "backupSummaryContent"
                            name: I18n.t("Nội dung", "Content")
                            value: root.plan.pickedNames
                        }
                        SummaryLine {
                            objectName: "backupSummaryTarget"
                            name: I18n.t("Mở bằng", "Opens in")
                            value: root.plan.toPc ? "Zalo PC (.zl.zip)" : "Zalos (.zbak)"
                        }
                        SummaryLine {
                            name: I18n.t("Dung lượng", "Size")
                            value: I18n.t("Khoảng %1", "About %1").arg(root.plan.totalSize)
                        }

                        SettingsTransferStatus {
                            objectName: "backupProgressCard"
                            visible: root.plan.running && ZaloClient.dataTransfer.busy
                        }

                        ZNote {
                            visible: root.plan.running
                            text: I18n.t("Bạn có thể đóng cửa sổ này, việc sao lưu vẫn tiếp tục", "You can close this window, the backup keeps going")
                        }

                        RowLayout {
                            objectName: "backupResultRow"
                            visible: root.plan.resultText !== ""
                            Layout.fillWidth: true
                            spacing: Theme.dp10

                            ZIcon {
                                Layout.alignment: Qt.AlignTop
                                name: root.plan.done ? "check" : "info"
                                size: 20
                                color: root.plan.done ? Theme.successText : Theme.dangerText
                            }
                            ZText {
                                objectName: "backupResultText"
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                text: root.plan.resultText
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
                    spacing: Theme.dp8

                    ZButton {
                        objectName: "backupNextButton"
                        variant: "accent"
                        enabled: root.plan.canContinue
                        text: root.plan.continueText
                        onClicked: {
                            if (root.plan.advance()) stepFlick.contentY = 0;
                            else if (root.plan.done || root.plan.running) root.close();
                            else root.chooseDestination();
                        }
                    }

                    ZButton {
                        objectName: "backupBackButton"
                        visible: root.plan.canGoBack
                        variant: "secondary"
                        text: I18n.t("Quay lại", "Back")
                        onClicked: {
                            root.plan.goBack();
                            stepFlick.contentY = 0;
                        }
                    }
                }
            }
        }
    }

    ZFilePicker {
        id: exportBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu tệp sao lưu Zalos", "Save Zalos backup")
        nameFilters: [I18n.t("Tệp sao lưu Zalos (*.zbak)", "Zalos backups (*.zbak)")]
        currentFile: root.plan.suggestedFile()
        onAccepted: root.plan.exportTo(TextUtils.urlText(selectedFile))
    }

    ZFilePicker {
        id: exportPcBackupPicker
        fileMode: ZFilePicker.SaveFile
        title: I18n.t("Lưu bản sao lưu Zalo PC", "Save Zalo PC backup")
        nameFilters: [I18n.t("Bản sao lưu Zalo PC (*.zl.zip)", "Zalo PC backups (*.zl.zip)")]
        onAccepted: root.plan.exportTo(TextUtils.urlText(selectedFile))
    }

    SettingsPcBackupConsent {
        id: pcConsent
        onAccepted: {
            exportPcBackupPicker.currentFile = root.plan.suggestedFile();
            exportPcBackupPicker.open();
        }
    }
}
