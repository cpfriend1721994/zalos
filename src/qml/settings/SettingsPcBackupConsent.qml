pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZConfirmDialog {
    id: pcConsent
    objectName: "pcBackupConsentDialog"
    maxWidth: 380
    title: I18n.t("Dùng bản sao lưu Zalo PC?", "Use a Zalo PC backup?")
    okText: I18n.t("Tiếp tục", "Continue")

    ZText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: I18n.t("Zalos cần lấy khóa sao lưu từ Zalo để xử lý tệp .zl.zip; tài khoản có thể ghi nhận đây là một lần đăng nhập Zalo PC.",
                     "Zalos needs your backup key from Zalo for .zl.zip; Zalo may log this as a Zalo PC sign-in.")
    }
}
