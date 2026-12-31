pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsMediaTile {
    id: tile
    required property string setting
    readonly property SettingEntry entry: SettingEntry { name: tile.setting }

    objectName: tile.setting
    label: tile.entry.title
    caption: tile.entry.subtitle
    checked: tile.entry.on
    onToggled: function(value: bool): void { tile.entry.on = value; }
}
