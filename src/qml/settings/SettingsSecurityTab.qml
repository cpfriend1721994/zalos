pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: securityTab
    spacing: 12

    SettingsSectionTitle { text: I18n.t("Khóa ứng dụng bằng mã", "App passcode lock") }
    SettingsSectionHint {
        readonly property string lockShortcut: ZaloClient.shortcuts.primaryText("app.lock") || "Ctrl+L"
        text: I18n.t("Khi đã đặt mã, Zalos tự khóa lúc mở, khi bạn nhấn %1 và sau thời gian không dùng; thông báo sẽ ẩn nội dung khi đang khóa. Mã chỉ khóa giao diện: tin nhắn lưu trên máy không được mã hóa thêm.",
                     "With a passcode, Zalos locks on start, on %1 and after a period of inactivity; notifications hide their content while locked. It only locks the window: messages stored on this computer are not additionally encrypted.").arg(lockShortcut)
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: lockCol.implicitHeight + 32
        radius: 10
        color: ThemeManager.cardBackgroundColor
        border.color: ThemeManager.borderColor
        border.width: 1
        property string feedback: ""
        property bool feedbackOk: false
        id: lockCard

        ColumnLayout {
            id: lockCol
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10

            ZTextField {
                id: currentPasscode
                Layout.fillWidth: true
                visible: ZaloClient.appLock.hasPasscode
                echoMode: TextInput.Password
                placeholderText: I18n.t("Mã hiện tại", "Current passcode")
            }
            ZTextField {
                id: newPasscode
                Layout.fillWidth: true
                echoMode: TextInput.Password
                placeholderText: I18n.t("Mã mới", "New passcode")
            }
            ZTextField {
                id: confirmPasscode
                objectName: "confirmPasscodeInput"
                Layout.fillWidth: true
                visible: newPasscode.text.length > 0
                echoMode: TextInput.Password
                placeholderText: I18n.t("Nhập lại mã mới", "Re-enter new passcode")
                onAccepted: if (saveButton.enabled) saveButton.clicked()
            }
            Text {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
                text: newPasscode.text.length > 0 && confirmPasscode.text.length > 0 && confirmPasscode.text !== newPasscode.text
                      ? I18n.t("Hai lần nhập chưa khớp.", "The two entries do not match.")
                      : I18n.t("Ít nhất 4 ký tự", "At least 4 characters")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: ThemeManager.secondaryTextColor
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZButton {
                    id: saveButton
                    text: ZaloClient.appLock.hasPasscode ? I18n.t("Đổi mã", "Change passcode") : I18n.t("Đặt mã", "Set passcode")
                    enabled: newPasscode.text.length >= 4 && confirmPasscode.text === newPasscode.text
                    onClicked: {
                        const ok = ZaloClient.appLock.setPasscode(currentPasscode.text, newPasscode.text);
                        lockCard.feedbackOk = ok;
                        lockCard.feedback = ok ? I18n.t("Đã lưu mã khóa.", "Passcode saved.")
                                               : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                        currentPasscode.text = "";
                        newPasscode.text = "";
                        confirmPasscode.text = "";
                    }
                }
                ZButton {
                    visible: ZaloClient.appLock.hasPasscode
                    variant: "danger"
                    text: I18n.t("Xóa mã", "Remove passcode")
                    enabled: currentPasscode.text.length > 0
                    onClicked: {
                        const ok = ZaloClient.appLock.removePasscode(currentPasscode.text);
                        lockCard.feedbackOk = ok;
                        lockCard.feedback = ok ? I18n.t("Đã xóa mã khóa.", "Passcode removed.")
                                               : I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
                        currentPasscode.text = "";
                    }
                }
                Item { Layout.fillWidth: true }
            }
            Text {
                textFormat: Text.PlainText
                visible: lockCard.feedback.length > 0
                text: lockCard.feedback
                color: lockCard.feedbackOk ? Theme.onlineGreen : Theme.badgeRed
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
            }
            RowLayout {
                Layout.fillWidth: true
                visible: ZaloClient.appLock.hasPasscode
                spacing: 8
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Tự khóa khi không dùng", "Auto-lock when idle")
                    color: ThemeManager.textColor
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                }
                ZComboBox {
                    id: autoLockBox
                    readonly property list<int> minutes: [0, 1, 5, 15, 60]
                    readonly property list<var> labels: [I18n.t("Tắt", "Off"), I18n.t("1 phút", "1 minute"), I18n.t("5 phút", "5 minutes"),
                            I18n.t("15 phút", "15 minutes"), I18n.t("1 giờ", "1 hour")]
                    model: labels
                    currentIndex: Math.max(0, minutes.indexOf(ZaloClient.appLock.autoLockMinutes))
                    onActivated: (index) => ZaloClient.appLock.autoLockMinutes = autoLockBox.minutes[index]
                }
            }
        }
    }

    SettingsSectionTitle {
        Layout.topMargin: 12
        text: I18n.t("Thiết lập ẩn trò chuyện", "Hidden conversations")
    }
    SettingsSectionHint {
        text: ZaloClient.hiddenChats.hasHiddenPin
              ? I18n.t("Mã PIN dùng để ẩn trò chuyện và mở lại chúng bằng cách nhập mã PIN hoặc tên trò chuyện tại khung tìm kiếm. Mã PIN được đồng bộ với Zalo trên điện thoại.",
                       "The PIN hides conversations; type it, or a hidden conversation's name, in the search box to open them again. It is shared with Zalo on your phone.")
              : I18n.t("Chưa có mã PIN. Đặt mã PIN để ẩn các trò chuyện khỏi danh sách tin nhắn.",
                       "No PIN yet. Set one to hide conversations from your message list.")
    }
    RowLayout {
        objectName: "hiddenPinSettings"
        spacing: 8
        ZButton {
            visible: !ZaloClient.hiddenChats.hasHiddenPin
            text: I18n.t("Đặt mã PIN", "Set PIN")
            onClicked: ZaloClient.requestHiddenFlow("setPin", "", false)
        }
        ZButton {
            visible: ZaloClient.hiddenChats.hasHiddenPin
            variant: "secondary"
            text: I18n.t("Đổi mã PIN", "Change PIN")
            onClicked: ZaloClient.requestHiddenFlow("changePin", "", false)
        }
        ZButton {
            visible: ZaloClient.hiddenChats.hasHiddenPin
            variant: "danger"
            text: I18n.t("Xóa mã PIN", "Remove PIN")
            onClicked: ZaloClient.requestHiddenFlow("resetPin", "", false)
        }
    }
}
