pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

ZPopup {
    id: root
    objectName: "passcodePopup"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.dp(380), parent ? parent.width - Theme.dp(32) : Theme.dp(380))
    modal: true
    padding: Theme.dp(22)
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    property string action: "set"
    property string error: ""

    readonly property bool needsCurrent: root.action === "change" || root.action === "remove"
    readonly property bool needsNew: root.action === "set" || root.action === "change"
    readonly property bool newValid: newField.text.length >= 4 && confirmField.text === newField.text
    readonly property bool canSave: root.action === "remove"
                                    ? currentField.text.length > 0
                                    : root.action === "change"
                                      ? currentField.text.length > 0 && root.newValid
                                      : root.newValid

    function start(actionName: string): void {
        root.action = actionName;
        root.error = "";
        currentField.text = "";
        newField.text = "";
        confirmField.text = "";
        root.open();
    }

    function save(): void {
        if (!root.canSave) return;
        root.error = "";
        const ok = root.action === "remove"
            ? ZaloClient.appLock.removePasscode(currentField.text)
            : ZaloClient.appLock.setPasscode(currentField.text, newField.text);
        if (!ok) {
            root.error = I18n.t("Mã hiện tại không đúng.", "The current passcode is wrong.");
            return;
        }
        ZaloClient.showNotice(root.action === "remove" ? I18n.t("Đã xóa mã khóa.", "Passcode removed.")
                                                      : I18n.t("Đã lưu mã khóa.", "Passcode saved."));
        root.close();
    }

    function stepTitle(): string {
        if (root.action === "change") return I18n.t("Đổi mã khóa", "Change passcode");
        if (root.action === "remove") return I18n.t("Xóa mã khóa", "Remove passcode");
        return I18n.t("Đặt mã khóa", "Set passcode");
    }

    function stepBody(): string {
        if (root.action === "remove") {
            return I18n.t("Nhập mã hiện tại để xóa mã khóa ứng dụng.", "Enter the current passcode to remove the app passcode.");
        }
        if (newField.text.length > 0 && confirmField.text.length > 0 && confirmField.text !== newField.text) {
            return I18n.t("Hai lần nhập chưa khớp.", "The two entries do not match.");
        }
        return I18n.t("Ít nhất 4 ký tự. Mã chỉ khóa giao diện trên máy này.",
                      "At least 4 characters. The passcode only locks the app window on this computer.");
    }

    background: Rectangle {
        color: ThemeManager.surfaceColor
        radius: Theme.radiusLarge
        border.color: ThemeManager.borderColor
    }

    contentItem: ColumnLayout {
        spacing: 14

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: root.stepTitle()
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
            color: ThemeManager.textColor
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: root.stepBody()
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: newField.text.length > 0 && confirmField.text.length > 0 && confirmField.text !== newField.text
                   ? Theme.badgeRed : ThemeManager.secondaryTextColor
        }

        ZTextField {
            id: currentField
            objectName: "passcodeCurrentInput"
            Layout.fillWidth: true
            visible: root.needsCurrent
            echoMode: TextInput.Password
            placeholderText: I18n.t("Mã hiện tại", "Current passcode")
            onAccepted: root.save()
        }

        ZTextField {
            id: newField
            objectName: "passcodeNewInput"
            Layout.fillWidth: true
            visible: root.needsNew
            echoMode: TextInput.Password
            placeholderText: I18n.t("Mã mới", "New passcode")
        }

        ZTextField {
            id: confirmField
            objectName: "passcodeConfirmInput"
            Layout.fillWidth: true
            visible: root.needsNew && newField.text.length > 0
            echoMode: TextInput.Password
            placeholderText: I18n.t("Nhập lại mã mới", "Re-enter new passcode")
            onAccepted: if (root.canSave) root.save()
        }

        Text {
            textFormat: Text.PlainText
            visible: root.error.length > 0
            Layout.fillWidth: true
            text: root.error
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: Theme.badgeRed
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: root.close()
            }

            ZButton {
                visible: root.action !== "remove"
                variant: "primary"
                objectName: "savePasscodeButton"
                text: root.action === "change" ? I18n.t("Lưu mã mới", "Save new passcode") : I18n.t("Đặt mã", "Set passcode")
                enabled: root.canSave
                onClicked: root.save()
            }

            ZButton {
                visible: root.action === "remove"
                variant: "danger"
                text: I18n.t("Xác nhận xóa mã", "Confirm removal")
                enabled: root.canSave
                onClicked: root.save()
            }
        }
    }
}
