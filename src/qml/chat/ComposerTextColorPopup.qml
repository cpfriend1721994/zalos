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
        spacing: Theme.dp(8)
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
            Rectangle {
                id: swatch
                required property string st
                required property string hex
                required property string vi
                required property string en
                readonly property bool current: (ZaloClient.composer.active.color || "c_") === swatch.st
                width: Theme.dp(28)
                height: Theme.dp(28)
                radius: width / 2
                color: swatch.hex !== "" ? swatch.hex : ThemeManager.textColor
                border.color: swatch.current ? Theme.zaloBlue : ThemeManager.borderColor
                border.width: swatch.current ? 2 : 1
                MouseArea {
                    id: swatchMouse
                    anchors.fill: swatch
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: { textColorPopup.styleChosen(swatch.st); textColorPopup.close(); }
                }
                ZLazyTip {
                    host: swatch
                    shown: swatchMouse.containsMouse
                    text: I18n.t(swatch.vi, swatch.en)
                }
            }
        }
    }
}
