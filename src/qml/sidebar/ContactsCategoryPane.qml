pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Loader {
    id: pane

    required property bool compact
    required property ContactPages pages

    sourceComponent: pane.compact ? chips : rail

    Component {
        id: rail
        Rectangle {
            id: railBg
            implicitWidth: Theme.dp(260)
            color: ThemeManager.surfaceColor

            RowLayout {
                id: searchRow
                x: Theme.dp16
                width: railBg.width - Theme.dp28
                height: Theme.dp56
                spacing: Theme.dp4

                PanelSearchField {
                    id: contactsSearch
                    objectName: "contactsSearch"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.dp36
                    onSearchRequested: function(query: string): void { ZaloClient.contactModel.setSearchFilter(query); }
                    Component.onCompleted: contactsSearch.text = ZaloClient.contactModel.searchQuery
                }

                ZIconButton {
                    iconName: "user_add"
                    iconSize: 20
                    tooltip: I18n.t("Thêm bạn", "Add friend")
                    tooltipDelay: 0
                    pressTint: false
                    hoverScale: 1.08
                    fadeDuration: 140
                    onClicked: ZaloClient.ui.openAddFriend()
                }
            }

            Column {
                y: searchRow.height
                width: railBg.width

                Repeater {
                    model: pane.pages
                    ZTile {
                        id: cat
                        required property string key
                        required property string glyph
                        required property string label
                        required property int people
                        required property bool alert
                        required property bool current
                        objectName: "contactCategory_" + cat.key
                        width: railBg.width
                        height: Theme.dp48
                        leftAligned: true
                        leftInset: Theme.dp20
                        rightInset: Theme.dp(56)
                        itemSpacing: Theme.dp12
                        iconName: cat.glyph
                        iconSize: 20
                        iconColor: cat.current ? Theme.linkColor : ThemeManager.secondaryTextColor
                        text: cat.label
                        fontPx: Theme.fontBody
                        boldWhenSelected: true
                        selected: cat.current
                        selectedTextColor: Theme.linkColor
                        onClicked: pane.pages.open(cat.key)

                        ZHint {
                            objectName: "catCountText_" + cat.key
                            anchors.right: cat.right
                            anchors.rightMargin: Theme.dp20
                            anchors.verticalCenter: cat.verticalCenter
                            text: cat.people
                            visible: cat.people > 0 && !cat.alert
                        }
                        ZBadge {
                            objectName: "catBadge_" + cat.key
                            anchors.right: cat.right
                            anchors.rightMargin: Theme.dp20
                            anchors.verticalCenter: cat.verticalCenter
                            count: cat.people
                            visible: cat.people > 0 && cat.alert
                            size: 20
                            fontPixelSize: Theme.fontCaption
                            fontWeight: Font.DemiBold
                        }
                    }
                }
            }
        }
    }

    Component {
        id: chips
        Flow {
            spacing: Theme.dp4

            Repeater {
                model: pane.pages
                ZTile {
                    id: chipItem
                    required property string key
                    required property string chip
                    required property int people
                    required property bool alert
                    required property bool current
                    objectName: "contactCategoryChip_" + chipItem.key
                    height: Theme.dp28
                    radius: chipItem.height / 2
                    leftInset: Theme.dp10
                    rightInset: Theme.dp10 + (chipItem.alert ? chipBadge.width + Theme.dp6 : 0)
                    text: chipItem.chip
                    fontPx: Theme.fontCaption
                    color: ThemeManager.hoverColor
                    selected: chipItem.current
                    selectedColor: Theme.zaloBlue
                    selectedTextColor: "#FFFFFF"
                    onClicked: pane.pages.open(chipItem.key)

                    ZBadge {
                        id: chipBadge
                        anchors.right: chipItem.right
                        anchors.rightMargin: Theme.dp10
                        anchors.verticalCenter: chipItem.verticalCenter
                        count: chipItem.people
                        visible: chipItem.alert
                        sidePadding: 4
                        fontWeight: Font.DemiBold
                    }
                }
            }
        }
    }
}
