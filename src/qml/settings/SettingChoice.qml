pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsRow {
    id: row
    required property string setting
    property alias held: bar.held
    readonly property SettingEntry entry: SettingEntry { name: row.setting }
    signal picked(string choice)

    objectName: row.setting
    visible: row.entry.shown
    title: row.entry.title
    subtitle: row.entry.subtitle

    SettingOptions {
        id: bar
        entry: row.entry
        onPicked: function(choice: string): void { row.picked(choice); }
    }
}
