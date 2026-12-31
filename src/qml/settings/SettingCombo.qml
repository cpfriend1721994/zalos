pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZComboBox {
    id: box
    required property SettingEntry entry

    objectName: box.entry.optionsName
    chromeMinimumWidth: Theme.dp(box.entry.optionWidth)
    model: box.entry
    textRole: "label"
    currentIndex: box.entry.currentIndex
    onActivated: function(index: int): void { box.entry.choose(index); }
}
