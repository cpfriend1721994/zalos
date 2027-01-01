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
        Repeater {
            model: PageList { name: "textColors" }
            ZTile {
                id: swatch
                required property string key
                required property string label
                width: Theme.dp28
                height: Theme.dp28
                radius: width / 2
                selected: (ZaloClient.composer.active.color || "c_") === swatch.key
                color: swatch.key === "c_" ? ThemeManager.textColor : "#" + TextUtils.substring(swatch.key, 2, swatch.key.length)
                borderWidth: 1
                selectedBorderWidth: 2
                selectedBorderColor: Theme.zaloBlue
                tooltip: swatch.label
                tooltipDelay: 0
                onClicked: { textColorPopup.styleChosen(swatch.key); textColorPopup.close(); }
            }
        }
    }
}
