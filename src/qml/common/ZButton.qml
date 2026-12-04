import QtQuick.Templates as T
import QtQuick
import Zalos

T.Button {
    id: control
    property string variant: "primary"
    property string iconName: ""
    readonly property bool filled: variant === "primary" || variant === "danger"

    implicitHeight: Theme.dp(34)
    implicitWidth: Math.max(Theme.dp(72), label.implicitWidth + (iconName.length > 0 ? Theme.dp(22) : 0) + Theme.dp(28))
    hoverEnabled: true
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    opacity: enabled ? 1.0 : 0.5

    background: Rectangle {
        radius: Theme.radiusSmall
        color: {
            switch (control.variant) {
            case "danger": return control.hovered || control.pressed ? Qt.darker(Theme.badgeRed, 1.1) : Theme.badgeRed;
            case "secondary": return control.pressed ? ThemeManager.selectedColor
                                   : control.hovered ? ThemeManager.controlFillHoverColor : ThemeManager.controlFillColor;
            case "tonal": return control.hovered || control.pressed ? Qt.darker(Theme.zaloBlueLight, 1.06) : Theme.zaloBlueLight;
            }
            return control.hovered || control.pressed ? Theme.zaloBlueHover : Theme.zaloBlue;
        }
        border.color: control.variant === "secondary" ? ThemeManager.controlBorderColor : "transparent"
        border.width: control.variant === "secondary" ? 1 : 0
        Behavior on color { ColorAnimation { duration: 120 } }
    }

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: Theme.dp(6)
            ZIcon {
                visible: control.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName
                size: 16
                color: label.color
            }
            Text {
                textFormat: Text.PlainText
                id: label
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font: control.font
                color: control.filled ? "#FFFFFF"
                     : control.variant === "tonal" ? Theme.zaloBlueTonalText : ThemeManager.textColor
            }
        }
    }
}
