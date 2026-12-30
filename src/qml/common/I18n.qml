pragma Singleton
pragma ComponentBehavior: Bound
import QtQuick

QtObject {
    id: root

    property string currentLanguage: "en"

    signal languageChanged(string lang)

    function setLanguage(lang: string): void {
        if (lang === "en" || lang === "vi") {
            currentLanguage = lang;
            languageChanged(lang);
        }
    }

    function t(vi: string, en: string): string {
        return currentLanguage === "en" ? en : vi;
    }
}
