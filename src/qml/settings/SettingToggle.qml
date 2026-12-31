pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsToggleRow {
    id: row
    required property string setting
    readonly property SettingEntry entry: SettingEntry { name: row.setting }

    objectName: row.setting
    visible: row.entry.shown
    title: row.entry.title
    subtitle: row.entry.subtitle
    checked: row.entry.on
    onToggled: function(value: bool): void { row.entry.on = value; }
}
