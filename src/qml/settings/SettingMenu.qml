pragma ComponentBehavior: Bound
import QtQuick
import Zalos

SettingsRow {
    id: row
    required property string setting
    property alias iconRole: box.iconRole
    property alias minimumWidth: box.chromeMinimumWidth
    property alias menuEnabled: box.enabled
    readonly property alias menuWidth: box.implicitWidth
    readonly property SettingEntry entry: SettingEntry { name: row.setting }

    objectName: row.setting
    visible: row.entry.shown
    title: row.entry.title
    subtitle: row.entry.subtitle

    SettingCombo {
        id: box
        entry: row.entry
    }
}
