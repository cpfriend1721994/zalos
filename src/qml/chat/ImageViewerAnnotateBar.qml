pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: bar

    required property string currentTool
    required property string drawHex
    required property int strokeCount
    required property string undoShortcut
    required property real maxBarWidth

    signal toolSelected(string tool)
    signal colorSelected(string hex)
    signal undoRequested()
    signal clearRequested()
    signal doneRequested()

    height: Theme.dp(44)
    width: Math.min(bar.maxBarWidth, annotateRow.implicitWidth + Theme.dp(28))
    radius: height / 2
    clip: true
    color: "#E0141414"
    border.color: "#26FFFFFF"
    border.width: 1

    MouseArea { anchors.fill: bar }

    component AnnotateToolBtn: ZIconButton {
        id: atb
        property string tool: ""
        readonly property bool current: bar.currentTool === atb.tool
        y: Math.round((annotateRow.height - height) / 2)
        width: Theme.dp(32)
        height: Theme.dp(32)
        iconColor: "#FFFFFF"
        color: atb.current ? Theme.zaloBlue : ThemeManager.hoverClearColor
        hoverColor: "#26FFFFFF"
        hoverMuted: atb.current
        pressedScale: 1.0
        activeFocusOnTab: false
        tooltipDelay: 300
        onClicked: bar.toolSelected(atb.tool)
    }

    component BarActionBtn: ZIconButton {
        y: Math.round((annotateRow.height - height) / 2)
        iconColor: "#FFFFFF"
        hoverColor: "#26FFFFFF"
        pressedScale: 1.0
        activeFocusOnTab: false
        tooltipDelay: 300
    }

    Flickable {
        id: annotateFlick
        anchors.fill: bar
        anchors.leftMargin: Theme.dp(14)
        anchors.rightMargin: Theme.dp(14)
        contentWidth: annotateRow.implicitWidth
        contentHeight: height
        clip: true
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width

        Row {
            id: annotateRow
            objectName: "imageViewerAnnotateRow"
            y: Math.round((annotateFlick.height - height) / 2)
            height: Theme.dp(32)
            spacing: Theme.dp(8)

            AnnotateToolBtn { tool: "pen"; iconName: "edit"; tooltip: I18n.t("Bút vẽ tự do", "Freehand pen") }
            AnnotateToolBtn { tool: "rect"; iconName: "window_maximize"; tooltip: I18n.t("Vẽ khung chữ nhật", "Rectangle frame") }
            AnnotateToolBtn { tool: "arrow"; iconName: "call_made"; tooltip: I18n.t("Vẽ mũi tên", "Arrow") }
            AnnotateToolBtn { tool: "text"; iconName: "format_text"; tooltip: I18n.t("Chèn chữ", "Text note") }

            Rectangle {
                y: Math.round((annotateRow.height - height) / 2)
                width: 1
                height: Theme.dp(24)
                color: "#33FFFFFF"
            }

            ListModel {
                id: swatchModel
                ListElement { hex: "#FF3B30" }
                ListElement { hex: "#FFCC00" }
                ListElement { hex: "#34C759" }
                ListElement { hex: "#007AFF" }
                ListElement { hex: "#FFFFFF" }
            }

            Repeater {
                model: swatchModel
                delegate: Rectangle {
                    id: swatchBtn
                    required property string hex
                    y: Math.round((annotateRow.height - height) / 2)
                    width: Theme.dp(22)
                    height: Theme.dp(22)
                    radius: width / 2
                    color: swatchBtn.hex
                    border.color: swatchBtn.hex === bar.drawHex ? "#FFFFFF" : "#4C000000"
                    border.width: swatchBtn.hex === bar.drawHex ? 2 : 1
                    scale: swatchBtn.hex === bar.drawHex ? 1.15 : 1.0
                    MouseArea {
                        anchors.fill: swatchBtn
                        cursorShape: Qt.PointingHandCursor
                        onClicked: bar.colorSelected(swatchBtn.hex)
                    }
                }
            }

            Rectangle {
                y: Math.round((annotateRow.height - height) / 2)
                width: 1
                height: Theme.dp(24)
                color: "#33FFFFFF"
            }

            BarActionBtn {
                enabled: bar.strokeCount > 0
                iconName: "undo"
                iconColor: bar.strokeCount > 0 ? "#FFFFFF" : "#777777"
                tooltip: I18n.t("Hoàn tác (" + bar.undoShortcut + ")", "Undo (" + bar.undoShortcut + ")")
                onClicked: bar.undoRequested()
            }

            BarActionBtn {
                enabled: bar.strokeCount > 0
                iconName: "trash"
                iconColor: bar.strokeCount > 0 ? "#FFFFFF" : "#777777"
                tooltip: I18n.t("Xóa toàn bộ nét vẽ", "Clear all drawings")
                onClicked: bar.clearRequested()
            }

            BarActionBtn {
                iconName: "check"
                tooltip: I18n.t("Xong", "Done")
                onClicked: bar.doneRequested()
            }
        }
    }
}
