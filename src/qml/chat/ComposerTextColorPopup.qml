pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopupMenu {
    id: textColorPopup
    signal styleChosen(string st)
    modal: false
    focus: false
    minMenuWidth: 0

    contentItem: RowLayout {
        spacing: Theme.dp8
        ListModel {
            id: textColorModel
            ListElement { st: "c_"; hex: ""; vi: "Mặc định"; en: "Default" }
            ListElement { st: "c_db342e"; hex: "#db342e"; vi: "Đỏ"; en: "Red" }
            ListElement { st: "c_f27806"; hex: "#f27806"; vi: "Cam"; en: "Orange" }
            ListElement { st: "c_f7b503"; hex: "#f7b503"; vi: "Vàng"; en: "Yellow" }
            ListElement { st: "c_15a85f"; hex: "#15a85f"; vi: "Xanh lá"; en: "Green" }
        }
        Repeater {
            model: textColorModel
            ZTile {
                id: swatch
                required property string st
                required property string hex
                required property string vi
                required property string en
                width: Theme.dp28
                height: Theme.dp28
                radius: width / 2
                selected: (ZaloClient.composer.active.color || "c_") === swatch.st
                color: swatch.hex !== "" ? swatch.hex : ThemeManager.textColor
                borderWidth: 1
                selectedBorderWidth: 2
                selectedBorderColor: Theme.zaloBlue
                tooltip: I18n.t(swatch.vi, swatch.en)
                tooltipDelay: 0
                onClicked: { textColorPopup.styleChosen(swatch.st); textColorPopup.close(); }
            }
        }
    }
}
