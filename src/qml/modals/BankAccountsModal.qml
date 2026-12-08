pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Item {
    id: root
    visible: ZaloClient.ui.showBankAccountsModal
    anchors.fill: parent
    z: 215

    property int editingId: 0
    property int selectedBin: 0
    property string selectedBankName: ""
    property string numberText: ""
    property string holderText: ""
    property string hintLine: ""
    property int pendingDeleteId: 0
    property bool pendingDeleteDefault: false
    readonly property bool inConversation: ZaloClient.currentConversationId.length > 0
    BankQrView {
        id: bankQr
        bin: root.numberText.length >= 6 ? root.selectedBin : 0
        account: root.numberText
        holder: root.holderText
    }
    BankHintsView {
        id: bankHints
        directory: ZaloClient.bankDirectory
    }
    BankSearchView {
        id: bankRows
        directory: ZaloClient.bankDirectory
        query: bankSearch.text
        limit: 6
    }
    readonly property bool canSave: root.selectedBin > 0 && root.numberText.length >= 6 && root.numberText.length <= 19
                                    && root.holderText.length > 0

    function resetForm(): void {
        root.editingId = 0;
        root.selectedBin = 0;
        root.selectedBankName = "";
        root.numberText = "";
        root.holderText = "";
        root.hintLine = "";
        pasteInput.text = "";
        bankSearch.text = "";
    }

    function closeModal(): void {
        root.resetForm();
        ZaloClient.ui.closeBankAccounts();
    }

    function applyHints(text: string): void {
        bankHints.text = text;
        if (bankHints.count === 0) {
            root.hintLine = !TextUtils.isBlank(text) ? I18n.t("Chưa nhận diện được tài khoản trong đoạn này.",
                                                             "No bank account found in this text.") : "";
            return;
        }
        const hint = bankHints.first;
        if (hint.bin > 0) {
            root.selectedBin = hint.bin;
            root.selectedBankName = hint.bankName;
        }
        root.numberText = hint.accountNumber;
        if (hint.holderName.length > 0) root.holderText = hint.holderName;
        root.hintLine = I18n.t("Đã nhận diện: ", "Detected: ") + (hint.bankName.length > 0 ? hint.bankName : I18n.t("chưa rõ ngân hàng", "bank not recognised"))
                        + " · " + hint.accountNumber;
    }

    function startEdit(account: BankAccountView): void {
        root.editingId = account.accountId;
        root.selectedBin = account.bin;
        root.selectedBankName = account.bankName;
        root.numberText = account.numAccBank;
        root.holderText = account.nameAccBank;
        root.hintLine = "";
    }

    function submit(): void {
        if (!root.canSave) return;
        if (root.editingId > 0) {
            ZaloClient.updateBankAccount(root.editingId, root.selectedBin, root.numberText, root.holderText);
        } else {
            ZaloClient.createBankAccount(root.selectedBin, root.numberText, root.holderText);
        }
        root.resetForm();
    }

    onVisibleChanged: {
        if (visible) {
            ZaloClient.refreshBankAccounts();
            root.resetForm();
            if (ZaloClient.ui.bankPrefillText.length > 0) {
                pasteInput.text = ZaloClient.ui.bankPrefillText;
            }
        }
    }

    ZModalScrim {
        shown: root.visible
        fadeDuration: 150
        onDismissed: root.closeModal()
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(480))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(680))
        scale: root.visible ? 1.0 : 0.94
        opacity: root.visible ? 1.0 : 0.0
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
        Behavior on opacity { NumberAnimation { duration: 150 } }
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: I18n.t("Tài khoản ngân hàng", "Bank accounts")
                    elide: Text.ElideRight
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                ZIconButton {
                    width: Theme.dp(28)
                    height: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: root.closeModal()
                }
            }

            ZScrollView {
                id: bodyScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: bodyScroll.availableWidth
                    spacing: 10

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: I18n.t("Dán tin nhắn chuyển khoản để tự điền", "Paste a transfer message to fill in automatically")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }

                    ZTextField {
                        id: pasteInput
                        objectName: "bankPasteInput"
                        Layout.fillWidth: true
                        placeholderText: I18n.t("Ví dụ: Vietcombank 0123456789 NGUYEN VAN A",
                                                "e.g. Vietcombank 0123456789 NGUYEN VAN A")
                        onTextChanged: root.applyHints(text)
                    }

                    Text {
                        visible: root.hintLine.length > 0
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: root.hintLine
                        wrapMode: Text.Wrap
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: Theme.zaloBlueTonalText
                    }

                    Rectangle {
                        objectName: "bankPreviewCard"
                        visible: root.selectedBin > 0 || root.numberText.length > 0
                        Layout.fillWidth: true
                        implicitHeight: previewRow.implicitHeight + Theme.dp(20)
                        radius: Theme.dp(10)
                        color: ThemeManager.inputFillColor
                        border.color: ThemeManager.borderColor
                        border.width: 1

                        RowLayout {
                            id: previewRow
                            anchors.fill: parent
                            anchors.margins: Theme.dp(10)
                            spacing: 10
                            ZQrCode {
                                objectName: "bankPreviewQr"
                                visible: bankQr.size > 0
                                zoomable: true
                                zoomCaption: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
                                implicitWidth: Theme.dp(84)
                                modules: bankQr.modules
                                dim: bankQr.size
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    text: root.selectedBin > 0 ? root.selectedBankName
                                                               : I18n.t("Chưa chọn ngân hàng", "No bank selected")
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    font.weight: Font.DemiBold
                                    color: ThemeManager.textColor
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: root.numberText.length > 0
                                    textFormat: Text.PlainText
                                    text: root.numberText
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSubtitle
                                    font.weight: Font.Bold
                                    color: Theme.zaloBlueTonalText
                                }
                                Text {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    text: root.holderText.length > 0 ? root.holderText
                                                                     : I18n.t("Chưa có tên chủ tài khoản", "Account holder not set")
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSmall
                                    color: ThemeManager.secondaryTextColor
                                }
                            }
                            ZIconButton {
                                visible: root.selectedBin > 0
                                width: Theme.dp(26)
                                height: Theme.dp(26)
                                iconName: "close"
                                iconSize: 14
                                iconColor: ThemeManager.secondaryTextColor
                                tooltip: I18n.t("Bỏ chọn ngân hàng", "Clear bank")
                                onClicked: {
                                    root.selectedBin = 0;
                                    root.selectedBankName = "";
                                }
                            }
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        visible: root.selectedBin === 0
                        Layout.fillWidth: true
                        text: I18n.t("Ngân hàng", "Bank")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }
                    ZTextField {
                        id: bankSearch
                        objectName: "bankSearchInput"
                        Layout.fillWidth: true
                        visible: root.selectedBin === 0
                        placeholderText: I18n.t("Tìm ngân hàng hoặc gõ: ACB 9489627", "Search bank or type e.g. ACB 9489627")
                        onTextChanged: {
                            if (TextUtils.hasSixDigits(text) && ZaloClient.bankHintCount(text) > 0) {
                                root.applyHints(text);
                                bankSearch.text = "";
                            }
                        }
                    }

                    Repeater {
                        model: root.selectedBin === 0 && !TextUtils.isBlank(bankSearch.text) ? bankRows.count : 0
                        delegate: Rectangle {
                            id: bankRow
                            required property int index
                            readonly property BankRowView row: bankRows.at(bankRow.index)
                            Layout.fillWidth: true
                            implicitHeight: Theme.dp(40)
                            radius: Theme.radiusSmall
                            color: bankMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Theme.dp(8)
                                anchors.rightMargin: Theme.dp(8)
                                spacing: 10
                                BankLogo {
                                    bin: bankRow.row.bin
                                    shortName: bankRow.row.shortName
                                    size: Theme.dp(28)
                                }
                                Text {
                                    Layout.fillWidth: true
                                    textFormat: Text.PlainText
                                    text: bankRow.row.shortName
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    color: ThemeManager.textColor
                                }
                            }
                            MouseArea {
                                id: bankMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.selectedBin = bankRow.row.bin;
                                    root.selectedBankName = bankRow.row.shortName;
                                    bankSearch.text = "";
                                }
                            }
                        }
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: I18n.t("Số tài khoản", "Account number")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }
                    ZTextField {
                        id: numberInput
                        objectName: "bankNumberInput"
                        Layout.fillWidth: true
                        placeholderText: I18n.t("Số tài khoản", "Account number")
                        inputMethodHints: Qt.ImhDigitsOnly
                        text: root.numberText
                        onTextEdited: root.numberText = text
                    }

                    Text {
                        textFormat: Text.PlainText
                        Layout.fillWidth: true
                        text: I18n.t("Tên chủ tài khoản", "Account holder")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        font.weight: Font.DemiBold
                        color: ThemeManager.secondaryTextColor
                    }
                    ZTextField {
                        id: holderInput
                        objectName: "bankHolderInput"
                        Layout.fillWidth: true
                        placeholderText: I18n.t("Tên chủ tài khoản (không dấu, viết hoa)", "Account holder (no accents, capitals)")
                        text: root.holderText
                        onTextEdited: root.holderText = text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Item { Layout.fillWidth: true }
                        ZButton {
                            objectName: "bankCancelEditButton"
                            visible: root.editingId > 0
                            variant: "secondary"
                            text: I18n.t("Hủy sửa", "Cancel edit")
                            onClicked: root.resetForm()
                        }
                        ZButton {
                            objectName: "bankSaveButton"
                            enabled: root.canSave
                            text: root.editingId > 0 ? I18n.t("Cập nhật", "Update") : I18n.t("Lưu tài khoản", "Save account")
                            onClicked: root.submit()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 1
                        color: ThemeManager.dividerColor
                    }

                    Text {
                        visible: ZaloClient.bankAccountList.count > 0
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        text: I18n.t("Tài khoản đã lưu", "Saved accounts")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }

                    ZEmptyState {
                        objectName: "bankEmptyState"
                        Layout.fillWidth: true
                        visible: ZaloClient.bankAccountList.count === 0
                        iconName: "bank"
                        title: I18n.t("Chưa có tài khoản nào", "No saved accounts yet")
                        subtitle: I18n.t("Thêm tài khoản để gửi nhanh cho người khác trong cuộc trò chuyện.",
                                         "Add an account to send it quickly in a conversation.")
                    }

                    Repeater {
                        model: ZaloClient.bankAccountList.count
                        delegate: Rectangle {
                            id: accountRow
                            required property int index
                            readonly property BankAccountView account: ZaloClient.bankAccountList.at(accountRow.index)
                            Layout.fillWidth: true
                            implicitHeight: accountContent.implicitHeight + Theme.dp(16)
                            radius: Theme.radiusSmall
                            color: ThemeManager.inputFillColor
                            border.color: ThemeManager.borderColor
                            border.width: 1

                            RowLayout {
                                id: accountContent
                                anchors.fill: parent
                                anchors.margins: Theme.dp(8)
                                spacing: 10
                                BankLogo {
                                    bin: accountRow.account.bin
                                    shortName: accountRow.account.bankName
                                    size: Theme.dp(36)
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2
                                    Text {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        text: accountRow.account.bankName + (accountRow.account.isDefault ? "  ·  " + I18n.t("Mặc định", "Default") : "")
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        font.weight: Font.DemiBold
                                        color: ThemeManager.textColor
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        text: accountRow.account.numAccBank
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSmall
                                        color: Theme.zaloBlueTonalText
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        textFormat: Text.PlainText
                                        visible: accountRow.account.nameAccBank.length > 0
                                        text: accountRow.account.nameAccBank
                                        elide: Text.ElideRight
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontCaption
                                        color: ThemeManager.secondaryTextColor
                                    }
                                }
                                ZButton {
                                    visible: root.inConversation
                                    variant: "primary"
                                    text: I18n.t("Gửi", "Send")
                                    onClicked: {
                                        ZaloClient.sendBankCard(accountRow.account.bin, accountRow.account.numAccBank,
                                                                accountRow.account.nameAccBank);
                                        root.closeModal();
                                    }
                                }
                                ZIconButton {
                                    width: Theme.dp(28)
                                    height: Theme.dp(28)
                                    iconName: "edit"
                                    iconSize: 16
                                    iconColor: ThemeManager.secondaryTextColor
                                    tooltip: I18n.t("Sửa tài khoản", "Edit account")
                                    onClicked: root.startEdit(accountRow.account)
                                }
                                ZIconButton {
                                    width: Theme.dp(28)
                                    height: Theme.dp(28)
                                    iconName: "trash"
                                    iconSize: 16
                                    iconColor: ThemeManager.secondaryTextColor
                                    tooltip: I18n.t("Xóa tài khoản", "Delete account")
                                    onClicked: {
                                        root.pendingDeleteId = accountRow.account.accountId;
                                        root.pendingDeleteDefault = accountRow.account.isDefault;
                                        deleteDialog.open();
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    ZConfirmDialog {
        id: deleteDialog
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa tài khoản ngân hàng?", "Delete this bank account?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.deleteBankAccount(root.pendingDeleteId, root.pendingDeleteDefault)
    }
}
