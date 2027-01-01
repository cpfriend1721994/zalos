pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: fontSizePopup
    signal styleChosen(string st)
    modal: false
    focus: false
    minMenuWidth: Theme.dp(160)

    contentItem: ColumnLayout {
        spacing: Theme.dp2
        Repeater {
            model: PageList { name: "fontSizes" }
            ZMenuRow {
                id: sizeRow
                required property string key
                required label
                checkable: true
                checked: (ZaloClient.composer.active.size || "f_") === sizeRow.key
                onTriggered: fontSizePopup.styleChosen(sizeRow.key)
            }
        }
    }
}
