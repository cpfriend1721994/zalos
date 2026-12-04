pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: languageTab
    spacing: 14

    function choose(code: string): void {
        ZaloClient.setAppLanguage(code);
        I18n.setLanguage(code);
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 4
        SettingsSectionTitle { text: I18n.t("Ngôn ngữ", "Language") }
        SettingsSectionHint {
            text: I18n.t("Chọn ngôn ngữ hiển thị cho ứng dụng",
                         "Choose the display language for the app")
        }
    }

    GridLayout {
        objectName: "languageOptions"
        Layout.fillWidth: true
        columns: 2
        columnSpacing: Theme.dp(6)
        rowSpacing: Theme.dp(6)

        SettingsSegmentedOption {
            objectName: "languageOptionVi"
            label: "Tiếng Việt"
            selected: I18n.currentLanguage === "vi"
            onChosen: languageTab.choose("vi")
        }

        SettingsSegmentedOption {
            objectName: "languageOptionEn"
            label: "English"
            selected: I18n.currentLanguage === "en"
            onChosen: languageTab.choose("en")
        }
    }
}
