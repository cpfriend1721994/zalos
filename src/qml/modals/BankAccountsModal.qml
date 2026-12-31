pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZModal {
    id: root
    cardHeight: root.viewMode === "list" ? root.listPreferredHeight : Theme.dp(680)
    title: root.viewMode === "form"
           ? (bankDraft.editing ? I18n.t("Chỉnh sửa tài khoản", "Edit bank account")
                                 : I18n.t("Thêm tài khoản ngân hàng", "Add bank account"))
           : I18n.t("Tài khoản ngân hàng", "Bank accounts")
    leadingVisible: root.viewMode === "form"
    headerLeading: ZIconButton {
        objectName: "bankBackButton"
        visible: root.viewMode === "form"
        width: Theme.dp(28)
        height: Theme.dp(28)
        iconName: "arrow_left"
        iconSize: 16
        iconColor: ThemeManager.secondaryTextColor
        tooltip: I18n.t("Quay lại danh sách tài khoản", "Back to saved accounts")
        onClicked: root.showList()
    }
    onCloseRequested: ZaloClient.ui.closeBankAccounts()

    property string viewMode: "list"
    property int pendingDeleteId: 0
    property bool pendingDeleteDefault: false
    property int qrBin: 0
    property string qrBankName: ""
    property string qrAccount: ""
    property string qrHolder: ""
    readonly property bool inConversation: ZaloClient.currentConversationId !== ""
    readonly property int listVisibleRows: Math.max(5, Math.min(7, ZaloClient.bankAccounts.list.count))
    readonly property real listPreferredHeight: root.listVisibleRows * Theme.dp(74) + (root.listVisibleRows - 1) * Theme.dp(10) + Theme.dp(128)
    BankQrView {
        id: accountQrView
        bin: root.qrBin
        account: root.qrAccount
        holder: root.qrHolder
    }
    BankAccountDraft {
        id: bankDraft
        accounts: ZaloClient.bankAccounts
        directory: ZaloClient.bankDirectory
    }

    function showList(): void {
        bankDraft.clear();
        root.viewMode = "list";
    }

    function showCreateForm(): void {
        bankDraft.clear();
        root.viewMode = "form";
    }

    function openAccountQr(account: BankAccountView): void {
        root.qrBin = account.bin;
        root.qrBankName = account.bankName;
        root.qrAccount = account.numAccBank;
        root.qrHolder = account.nameAccBank;
        accountQrLazy.open();
    }

    function startEdit(account: BankAccountView): void {
        bankDraft.edit(account);
        root.viewMode = "form";
    }

    Component.onCompleted: {
        ZaloClient.bankAccounts.refresh();
        if (ZaloClient.ui.bankPrefillText === "") return;
        root.viewMode = "form";
        bankDraft.prefill(ZaloClient.ui.bankPrefillText);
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

            Loader {
                active: root.viewMode === "form"
                visible: active
                Layout.fillWidth: true
                sourceComponent: BankAccountForm {
                    draft: bankDraft
                    onCloseRequested: root.showList()
                }
            }

            ColumnLayout {
                objectName: "bankListSection"
                visible: root.viewMode === "list"
                Layout.fillWidth: true
                spacing: 10

                ZEmptyState {
                    objectName: "bankEmptyState"
                    Layout.fillWidth: true
                    visible: ZaloClient.bankAccounts.list.count === 0
                    busy: ZaloClient.bankAccounts.loading
                    iconName: "bank"
                    title: ZaloClient.bankAccounts.loading
                           ? I18n.t("Đang tải danh sách tài khoản…", "Loading saved accounts…")
                           : I18n.t("Chưa có tài khoản nào", "No saved accounts yet")
                    subtitle: ZaloClient.bankAccounts.loading
                              ? I18n.t("Đang đồng bộ các tài khoản ngân hàng đã lưu của bạn", "Syncing your saved bank accounts")
                              : I18n.t("Thêm tài khoản để gửi nhanh cho người khác trong cuộc trò chuyện.",
                                       "Add an account to send it quickly in a conversation.")
                }

                Repeater {
                    model: ZaloClient.bankAccounts.list.count
                    delegate: Rectangle {
                        id: accountRow
                        required property int index
                        readonly property BankAccountView account: ZaloClient.bankAccounts.list.at(accountRow.index)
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
                                size: Theme.dp(34)
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                ZText {
                                    Layout.fillWidth: true
                                    text: accountRow.account.bankName + (accountRow.account.isDefault ? "  ·  " + I18n.t("Mặc định", "Default") : "")
                                    elide: Text.ElideRight
                                    font.weight: Font.DemiBold
                                }
                                ZText {
                                    Layout.fillWidth: true
                                    text: accountRow.account.numAccBank
                                    elide: Text.ElideRight
                                    font.pixelSize: Theme.fontSmall
                                    color: Theme.zaloBlueTonalText
                                }
                                ZCaption {
                                    Layout.fillWidth: true
                                    visible: accountRow.account.nameAccBank !== ""
                                    text: accountRow.account.nameAccBank
                                    elide: Text.ElideRight
                                }
                            }
                            ZButton {
                                visible: root.inConversation
                                variant: "primary"
                                text: I18n.t("Gửi", "Send")
                                onClicked: {
                                    ZaloClient.bankCards.sendBankCard(accountRow.account.bin, accountRow.account.numAccBank,
                                                            accountRow.account.nameAccBank);
                                    ZaloClient.ui.closeBankAccounts();
                                }
                            }
                            ZIconButton {
                                objectName: "bankRowQrButton"
                                width: Theme.dp(28)
                                height: Theme.dp(28)
                                iconName: "qr_code"
                                iconSize: 16
                                iconColor: ThemeManager.secondaryTextColor
                                tooltip: I18n.t("Hiện mã QR", "Show QR code")
                                onClicked: root.openAccountQr(accountRow.account)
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
                                    deleteDialogLazy.open();
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        visible: root.viewMode === "list"
        Layout.fillWidth: true
        spacing: 8

        ZButton {
            objectName: "bankAddAccountButton"
            Layout.fillWidth: true
            variant: "primary"
            iconName: "plus"
            text: I18n.t("Thêm tài khoản ngân hàng", "Add bank account")
            onClicked: root.showCreateForm()
        }
    }

    ZLazyConfirm {
        id: deleteDialogLazy
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa tài khoản ngân hàng?", "Delete this bank account?")
        okText: I18n.t("Xóa", "Delete")
        onAccepted: ZaloClient.bankAccounts.remove(root.pendingDeleteId, root.pendingDeleteDefault)
    }

    LazyPopup {
        id: accountQrLazy
        destroyOnClose: true
        ZDialog {
            id: accountQrPopup
            objectName: "bankAccountQrPopup"
            parent: ZOverlay.overlay
            anchors.centerIn: parent
            showClose: false
            padding: Theme.dp(20)
            contentSpacing: Theme.dp(12)

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(10)

                BankLogo {
                    bin: root.qrBin
                    shortName: root.qrBankName
                    size: Theme.dp(30)
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.dp(1)
                    ZText {
                        Layout.fillWidth: true
                        text: root.qrHolder !== "" ? (root.qrBankName + " (" + root.qrHolder + ")") : root.qrBankName
                        elide: Text.ElideRight
                        font.pixelSize: Theme.fontBodyLarge
                        font.weight: Font.DemiBold
                    }
                    RowLayout {
                        spacing: Theme.dp(4)
                        ZText {
                            text: root.qrAccount
                            font.pixelSize: Theme.fontSubtitle
                            font.weight: Font.Bold
                            color: Theme.zaloBlueTonalText
                        }
                        ZIconButton {
                            width: Theme.dp(24)
                            height: Theme.dp(24)
                            iconName: "copy"
                            iconSize: 14
                            iconColor: Theme.zaloBlueTonalText
                            tooltip: I18n.t("Sao chép số tài khoản", "Copy account number")
                            onClicked: {
                                ZaloClient.copyText(root.qrAccount);
                                ZaloClient.showNotice(I18n.t("Đã sao chép số tài khoản", "Account number copied"));
                            }
                        }
                    }
                }
                ZIconButton {
                    width: Theme.dp(28)
                    height: Theme.dp(28)
                    iconName: "close"
                    iconSize: 16
                    iconColor: ThemeManager.secondaryTextColor
                    tooltip: I18n.t("Đóng", "Close")
                    onClicked: accountQrPopup.close()
                }
            }

            ZQrCode {
                objectName: "bankAccountQrCode"
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: Theme.dp(280)
                qr: accountQrView
            }

            ZHint {
                Layout.alignment: Qt.AlignHCenter
                text: I18n.t("Quét mã để chuyển khoản.", "Scan to transfer.")
            }
        }
    }
}
