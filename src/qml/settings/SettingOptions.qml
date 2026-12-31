pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsSegmentedBar {
    id: bar
    required property SettingEntry entry
    property string held: ""

    objectName: bar.entry.optionsName
    maxOptionWidth: Theme.dp(bar.entry.optionWidth)
    optionCount: options.count
    value: bar.entry.value
    onPicked: function(choice: string): void { if (choice !== bar.held) bar.entry.value = choice; }

    Repeater {
        id: options
        model: bar.entry
        SettingsSegmentedOption {
            id: option
            required property string name
            required value
            required label
            required icon
            required tip
            required available
            objectName: option.name
        }
    }
}
