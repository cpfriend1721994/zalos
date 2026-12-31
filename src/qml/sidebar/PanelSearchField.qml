pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ZSearchField {
    cornerRadius: Theme.dp8
    fillColor: ThemeManager.pinnedColor
    focusFillColor: ThemeManager.surfaceColor
    idleBorderColor: "transparent"
    iconSize: 16
    iconGap: Theme.dp6
    font.pixelSize: Theme.fontBody
    placeholderText: I18n.t("Tìm kiếm", "Search")
    placeholderTextColor: ThemeManager.secondaryTextColor
    placeholderOnFocus: false
}
