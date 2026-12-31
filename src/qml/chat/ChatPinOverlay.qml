pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: overlay
    signal collapseRequested()
    signal pinActivated(string pinId)
    signal pinMenuRequested(var topic, int index, Item anchor)
    color: ThemeManager.isDarkMode ? "#80000000" : "#4D000000"
    focus: visible
    onVisibleChanged: if (visible) forceActiveFocus()
    Component.onCompleted: overlay.forceActiveFocus()
    Keys.onEscapePressed: overlay.collapseRequested()
    MouseArea {
        anchors.fill: parent
        onClicked: overlay.collapseRequested()
        onWheel: function(wheel: WheelEvent): void { wheel.accepted = true }
    }
    Rectangle {
        anchors.top: overlay.top
        anchors.left: overlay.left
        anchors.right: overlay.right
        height: Math.min(Theme.dp(56) + pinPanelList.contentHeight + 8, overlay.height * 0.7)
        color: ThemeManager.pinBarColor
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            anchors.fill: parent
            anchors.bottomMargin: 8
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(56)
                Layout.leftMargin: Theme.dp(16)
                Layout.rightMargin: 10 + Theme.dp(28) + 6
                ZText {
                    Layout.fillWidth: true
                    text: I18n.t("Danh sách ghim (%1)", "Pinboard (%1)").arg(ZaloClient.pins.pins.length)
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                }
                PinListToggle {
                    text: I18n.t("Thu gọn", "Collapse")
                    expanded: true
                    onClicked: overlay.collapseRequested()
                }
            }
            ListView {
                id: pinPanelList
                ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.pins.pins
                delegate: PinTopicRow {
                    id: pinPanelRow
                    required property var modelData
                    required property int index
                    property bool reusing: false
                    ListView.onPooled: pinPanelRow.reusing = true
                    ListView.onReused: pinPanelRow.reusing = false
                    hoverable: !pinPanelRow.reusing
                    width: pinPanelList.width
                    height: Theme.dp(56)
                    topic: pinPanelRow.modelData
                    onActivated: overlay.pinActivated(pinPanelRow.topicId)
                    onMoreClicked: function(anchorItem: Item): void {
                        overlay.pinMenuRequested(pinPanelRow.modelData, pinPanelRow.index, anchorItem);
                    }
                }
            }
        }
    }
}
