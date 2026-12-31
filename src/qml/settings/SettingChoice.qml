pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsRow {
    id: row
    required property string setting
    readonly property SettingEntry entry: SettingEntry { name: row.setting }
    signal picked(string choice)

    objectName: row.setting
    visible: row.entry.shown
    title: row.entry.title
    subtitle: row.entry.subtitle

    SettingsSegmentedBar {
        objectName: row.entry.optionsName
        maxOptionWidth: Theme.dp(row.entry.optionWidth)
        optionCount: options.count
        value: row.entry.value
        onPicked: function(choice: string): void {
            row.entry.value = choice;
            row.picked(choice);
        }

        Repeater {
            id: options
            model: row.entry
            SettingsSegmentedOption {
                id: option
                required property string name
                required value
                required label
                required icon
                required tip
                objectName: option.name
            }
        }
    }
}
