pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    spacing: Theme.dp(8)

    SettingsGroupCard {
        objectName: "conversationsGroup"

        SettingChoice { setting: "convLabelStyleRow" }
        SettingToggle { setting: "splitPriorityInboxToggle" }

        SettingToggle { setting: "hideStrangersToggle" }
        SettingToggle { setting: "openLastChatToggle" }
        SettingToggle { setting: "rememberScrollToggle" }
    }
}
