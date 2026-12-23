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
        spacing: Theme.dp(2)
        ListModel {
            id: fontSizeModel
            ListElement { vi: "Chữ nhỏ"; en: "Small text"; st: "f_13" }
            ListElement { vi: "Chữ thường"; en: "Normal text"; st: "f_" }
            ListElement { vi: "Chữ lớn"; en: "Large text"; st: "f_18" }
            ListElement { vi: "Chữ rất lớn"; en: "Giant text"; st: "f_20" }
        }
        Repeater {
            model: fontSizeModel
            ZMenuRow {
                id: sizeRow
                required property string vi
                required property string en
                required property string st
                readonly property bool current: (ZaloClient.composer.active.size || "f_") === sizeRow.st
                checkable: true
                checked: sizeRow.current
                label: I18n.t(sizeRow.vi, sizeRow.en)
                onTriggered: { fontSizePopup.styleChosen(sizeRow.st); fontSizePopup.close(); }
            }
        }
    }
}
