pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZConfirmDialog {
    id: reminderDialog
    objectName: "reminderEditorDialog"

    required property string editId
    required property string editTitle
    required property string editEmoji
    required property real editMs
    required property int editRepeat
    signal saveRequested(string id, string title, string dateText, string timeText, string emoji, int repeatIndex)

    maxWidth: 320
    title: reminderDialog.editId !== "" ? I18n.t("Sửa nhắc hẹn", "Edit reminder") : I18n.t("Thêm nhắc hẹn", "Add reminder")
    okEnabled: TextUtils.trimmed(remTitle.text) !== "" && reminderDialog.reminderMs() > 0
    okText: reminderDialog.editId !== "" ? I18n.t("Lưu", "Save") : I18n.t("Thêm", "Add")

    function reminderMs(): real {
        return TextUtils.reminderMs(remDate.text, remTime.text);
    }

    onAboutToShow: {
        const whenMs = reminderDialog.editMs > 0 ? reminderDialog.editMs : TextUtils.nowMs() + 3600000;
        remTitle.text = reminderDialog.editTitle;
        remEmoji.text = reminderDialog.editEmoji !== "" ? reminderDialog.editEmoji : "⏰";
        remDate.text = TextUtils.localDateText(whenMs);
        remTime.text = TextUtils.localTimeText(whenMs);
        remRepeat.currentIndex = reminderDialog.editRepeat;
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 8
        ZTextField {
            id: remTitle
            Layout.fillWidth: true
            placeholderText: I18n.t("Nội dung nhắc hẹn", "Reminder title")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ZTextField { id: remDate; Layout.fillWidth: true; placeholderText: "dd/MM/yyyy" }
            ZTextField { id: remTime; Layout.preferredWidth: 90; placeholderText: "HH:mm" }
        }
        ZText {
            visible: (remDate.text !== "" || remTime.text !== "") && reminderDialog.reminderMs() < 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Nhập ngày dd/MM/yyyy và giờ HH:mm trong tương lai.", "Enter a future date as dd/MM/yyyy and time as HH:mm.")
            font.pixelSize: Theme.fontCaption
            color: Theme.dangerText
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ZTextField { id: remEmoji; Layout.preferredWidth: 70; placeholderText: "⏰" }
            ZComboBox {
                id: remRepeat
                Layout.fillWidth: true
                model: ZaloClient.reminderDetail.repeatNames
            }
        }
    }

    onAccepted: reminderDialog.saveRequested(reminderDialog.editId, remTitle.text, remDate.text, remTime.text, remEmoji.text, remRepeat.currentIndex)
}
