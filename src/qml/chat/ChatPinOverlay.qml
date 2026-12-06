pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: overlay
    signal collapseRequested()
    signal pinActivated(string pinId)
    signal pinMenuRequested(var topic, int index, Item anchor)
    color: Qt.rgba(0, 0, 0, ThemeManager.isDarkMode ? 0.5 : 0.3)
    focus: visible
    onVisibleChanged: if (visible) forceActiveFocus()
    Keys.onEscapePressed: overlay.collapseRequested()
    MouseArea {
        anchors.fill: parent
        onClicked: overlay.collapseRequested()
        onWheel: function(wheel) { wheel.accepted = true }
    }
    Rectangle {
        id: pinPanel
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.min(44 + pinPanelList.contentHeight + 8, parent.height * 0.7)
        color: ThemeManager.surfaceColor
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            anchors.fill: parent
            anchors.bottomMargin: 8
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.dp(44)
                Layout.leftMargin: Theme.dp(16)
                Layout.rightMargin: Theme.dp(10)
                Text {
                    Layout.fillWidth: true
                    text: I18n.t("Danh sách ghim (%1)", "Pinboard (%1)").arg(ZaloClient.pins.pins.length)
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBodyLarge
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                Rectangle {
                    Layout.preferredHeight: Theme.dp(28)
                    Layout.preferredWidth: pinCollapseLabel.implicitWidth + Theme.dp(36)
                    radius: Theme.dp(4)
                    color: pinCollapseMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    Text {
                        id: pinCollapseLabel
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: I18n.t("Thu gọn", "Collapse")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.weight: Font.Normal
                        color: ThemeManager.textColor
                    }
                    ZIcon {
                        anchors.right: parent.right
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        name: "chevron_down"
                        rotation: 180
                        size: 16
                        color: ThemeManager.iconColor
                    }
                    MouseArea {
                        id: pinCollapseMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: overlay.collapseRequested()
                    }
                }
            }
            ListView {
                id: pinPanelList
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: ZaloClient.pins.pins
                delegate: PinTopicRow {
                    id: pinPanelRow
                    required property var modelData
                    required property int index
                    width: pinPanelList.width
                    height: Theme.dp(56)
                    topic: pinPanelRow.modelData
                    onActivated: overlay.pinActivated(JsonField.str(pinPanelRow.modelData, "id"))
                    onMoreClicked: function(anchorItem) {
                        overlay.pinMenuRequested(pinPanelRow.modelData, pinPanelRow.index, anchorItem);
                    }
                }
            }
        }
    }
}
