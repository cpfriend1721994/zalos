pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZPill {
    id: binPill

    required property int bin

    visible: binPill.bin > 0
    implicitHeight: binPill.textHeight + Theme.dp4
    sidePadding: Theme.dp8 / 2
    radius: Theme.dp4
    color: ThemeManager.hoverColor
    text: "BIN " + binPill.bin
    textColor: ThemeManager.secondaryTextColor
    textSize: Theme.fontBadge
    textWeight: Font.Normal
}
