pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: languageTab
    spacing: 14

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        SettingsSectionTitle { text: I18n.t("Ngôn ngữ", "Language") }
        SettingsSectionHint {
            text: I18n.t("Chọn ngôn ngữ hiển thị cho ứng dụng",
                         "Choose the display language for the app")
        }
    }

    SettingsLanguageOption { code: "vi"; label: "Tiếng Việt" }
    SettingsLanguageOption { code: "en"; label: "English" }
}
