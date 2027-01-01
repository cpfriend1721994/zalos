pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: form
    objectName: "bankFormSection"

    required property BankAccountDraft draft
    signal closeRequested()

    function fillInputs(): void {
        pasteInput.text = form.draft.pasteText;
        bankSearchInput.text = form.draft.bankQuery;
        numberInput.text = form.draft.number;
        holderInput.text = form.draft.holder;
    }

    Layout.fillWidth: true
    spacing: 10
    Component.onCompleted: form.fillInputs()

    Connections {
        target: form.draft
        function onRefilled(): void { form.fillInputs(); }
    }

    BankQrView {
        id: bankQr
        bin: form.draft.qrBin
        account: form.draft.number
        holder: form.draft.holder
    }
    BankSearchView {
        id: bankRows
        directory: ZaloClient.bankDirectory
        query: form.draft.bankQuery
        limit: 6
    }

    ZHint {
        Layout.fillWidth: true
        text: I18n.t("Dán tin nhắn chuyển khoản để tự điền", "Paste a transfer message to fill in automatically")
        font.weight: Font.DemiBold
    }

    ZTextField {
        id: pasteInput
        objectName: "bankPasteInput"
        Layout.fillWidth: true
        placeholderText: I18n.t("Ví dụ: Vietcombank 0123456789 NGUYEN VAN A",
                                "e.g. Vietcombank 0123456789 NGUYEN VAN A")
        onTextChanged: form.draft.pasteText = text
    }

    ZText {
        visible: form.draft.hintFound || form.draft.hintMissed
        Layout.fillWidth: true
        text: form.draft.hintFound
              ? I18n.t("Đã nhận diện: ", "Detected: ")
                + (form.draft.hintBank !== "" ? form.draft.hintBank : I18n.t("chưa rõ ngân hàng", "bank not recognised"))
                + " · " + form.draft.hintNumber
              : I18n.t("Chưa nhận diện được tài khoản trong đoạn này.", "No bank account found in this text.")
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontCaption
        color: Theme.zaloBlueTonalText
    }

    Rectangle {
        objectName: "bankPreviewCard"
        visible: form.draft.bin > 0 || form.draft.number !== ""
        Layout.fillWidth: true
        implicitHeight: previewRow.implicitHeight + Theme.dp20
        radius: Theme.dp10
        color: ThemeManager.inputFillColor
        border.color: ThemeManager.borderColor
        border.width: 1

        RowLayout {
            id: previewRow
            anchors.fill: parent
            anchors.margins: Theme.dp10
            spacing: 10
            ZQrCode {
                objectName: "bankPreviewQr"
                visible: bankQr.size > 0
                zoomable: true
                zoomCaption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
                implicitWidth: Theme.dp(84)
                qr: bankQr
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp6
                    ZText {
                        id: previewBankName
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.maximumWidth: previewBankName.implicitWidth
                        text: form.draft.bin > 0 ? form.draft.bankName
                                                   : I18n.t("Chưa chọn ngân hàng", "No bank selected")
                        elide: Text.ElideRight
                        font.weight: Font.DemiBold
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        id: previewBinBadge
                        visible: form.draft.bin > 0
                        Layout.alignment: Qt.AlignVCenter
                        radius: Theme.dp4
                        color: ThemeManager.hoverColor
                        implicitWidth: previewBinLbl.implicitWidth + Theme.dp8
                        implicitHeight: previewBinLbl.implicitHeight + Theme.dp4
                        ZText {
                            id: previewBinLbl
                            anchors.centerIn: previewBinBadge
                            text: "BIN " + form.draft.bin
                            font.pixelSize: Theme.fontBadge
                            color: ThemeManager.secondaryTextColor
                        }
                    }
                }
                ZText {
                    Layout.fillWidth: true
                    visible: form.draft.number !== ""
                    text: form.draft.number
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: Theme.zaloBlueTonalText
                }
                ZHint {
                    Layout.fillWidth: true
                    text: form.draft.holder !== "" ? form.draft.holder
                                                     : I18n.t("Chưa có tên chủ tài khoản", "Account holder not set")
                    elide: Text.ElideRight
                }
            }
            ZIconButton {
                visible: form.draft.bin > 0
                width: Theme.dp26
                height: Theme.dp26
                iconName: "close"
                iconSize: 14
                iconColor: ThemeManager.secondaryTextColor
                tooltip: I18n.t("Bỏ chọn ngân hàng", "Clear bank")
                onClicked: form.draft.clearBank()
            }
        }
    }

    ZHint {
        visible: form.draft.bin === 0
        Layout.fillWidth: true
        text: I18n.t("Ngân hàng", "Bank")
        font.weight: Font.DemiBold
    }
    ZTextField {
        id: bankSearchInput
        objectName: "bankSearchInput"
        Layout.fillWidth: true
        visible: form.draft.bin === 0
        placeholderText: I18n.t("Tìm ngân hàng hoặc gõ: ACB 9489627", "Search bank or type e.g. ACB 9489627")
        onTextChanged: form.draft.bankQuery = text
    }

    Repeater {
        model: form.draft.bin === 0 && !TextUtils.isBlank(form.draft.bankQuery) ? bankRows.count : 0
        delegate: ZTile {
            id: bankRow
            required property int index
            readonly property BankRowView row: bankRows.at(bankRow.index)
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp40
            radius: Theme.radiusSmall
            leftAligned: true
            leftInset: Theme.dp18 + bankRowLogo.width
            rightInset: Theme.dp8
            text: bankRow.row.shortName
            onClicked: form.draft.selectBank(bankRow.row.bin, bankRow.row.shortName)

            BankLogo {
                id: bankRowLogo
                x: Theme.dp8
                anchors.verticalCenter: parent.verticalCenter
                bin: bankRow.row.bin
                shortName: bankRow.row.shortName
                size: Theme.dp28
            }
        }
    }

    ZHint {
        Layout.fillWidth: true
        text: I18n.t("Số tài khoản", "Account number")
        font.weight: Font.DemiBold
    }
    ZTextField {
        id: numberInput
        objectName: "bankNumberInput"
        Layout.fillWidth: true
        placeholderText: I18n.t("Số tài khoản", "Account number")
        inputMethodHints: Qt.ImhDigitsOnly
        onTextEdited: form.draft.number = text
    }
    ZText {
        objectName: "bankDuplicateWarning"
        visible: form.draft.duplicate
        Layout.fillWidth: true
        text: I18n.t("Tài khoản ngân hàng này đã tồn tại.", "This bank account already exists.")
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontCaption
        color: Theme.dangerText
    }

    ZHint {
        Layout.fillWidth: true
        text: I18n.t("Tên chủ tài khoản", "Account holder")
        font.weight: Font.DemiBold
    }
    ZTextField {
        id: holderInput
        objectName: "bankHolderInput"
        Layout.fillWidth: true
        placeholderText: I18n.t("Tên chủ tài khoản (không dấu, viết hoa)", "Account holder (no accents, capitals)")
        onTextEdited: form.draft.holder = text
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        Item { Layout.fillWidth: true }
        ZButton {
            objectName: "bankCancelEditButton"
            variant: "secondary"
            text: I18n.t("Quay lại", "Back")
            onClicked: form.closeRequested()
        }
        ZButton {
            objectName: "bankSaveButton"
            enabled: form.draft.canSave
            text: form.draft.editing ? I18n.t("Cập nhật", "Update") : I18n.t("Lưu tài khoản", "Save account")
            onClicked: if (form.draft.submit()) form.closeRequested()
        }
    }
}
