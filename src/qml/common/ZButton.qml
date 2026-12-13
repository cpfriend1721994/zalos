import QtQuick.Templates as T
import QtQuick
import Zalos

T.Button {
    id: control
    property string variant: "primary"
    property string iconName: ""
    property bool active: false
    readonly property color dangerHoverColor: Qt.darker(Theme.badgeRed, 1.1)
    readonly property bool filled: variant === "primary" || variant === "danger" || variant === "accent"

    implicitHeight: Theme.dp(34)
    implicitWidth: Math.max(Theme.dp(72), row.implicitWidth + Theme.dp(24))
    hoverEnabled: true
    HoverHandler { cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    readonly property bool themedDisabled: !control.enabled && ThemeManager.systemButtonStyle && control.variant !== "danger"
    opacity: enabled || control.themedDisabled ? 1.0 : 0.5

    background: Rectangle {
        radius: Theme.radiusSmall
        color: {
            if (control.themedDisabled) return ThemeManager.disabledButtonFillColor;
            switch (control.variant) {
            case "danger": return control.hovered || control.pressed ? control.dangerHoverColor : Theme.badgeRed;
            case "accent": return control.hovered || control.pressed ? ThemeManager.accentHoverColor : ThemeManager.accentColor;
            case "secondary": return control.pressed || control.hovered ? ThemeManager.secondaryButtonHoverColor : ThemeManager.secondaryButtonFillColor;
            case "tonal": return control.hovered || control.pressed ? ThemeManager.tonalButtonHoverColor : ThemeManager.tonalButtonFillColor;
            }
            return control.hovered || control.pressed ? ThemeManager.buttonHoverColor : ThemeManager.buttonFillColor;
        }
        border.color: control.active && control.variant === "tonal"
                      ? Theme.zaloBlue
                      : (control.variant === "secondary" ? ThemeManager.secondaryButtonBorderColor : "transparent")
        border.width: (control.active && control.variant === "tonal") || control.variant === "secondary" ? 1 : 0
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
                color: control.themedDisabled ? ThemeManager.disabledButtonTextColor
                     : control.variant === "primary" ? ThemeManager.buttonTextColor
                     : control.filled ? Theme.textOnColor
                     : control.variant === "tonal" ? ThemeManager.tonalButtonTextColor
                     : ThemeManager.secondaryButtonTextColor
            }
        }
    }
}
