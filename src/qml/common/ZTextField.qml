import QtQuick.Templates as T
import QtQuick
import Zalos

T.TextField {
    id: control
    implicitHeight: Theme.dp(36)
    leftPadding: Theme.dp(10)
    rightPadding: Theme.dp(10)
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    color: ThemeManager.textColor
    placeholderTextColor: ThemeManager.placeholderColor
    selectionColor: Theme.zaloBlue
    selectedTextColor: "#FFFFFF"
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    background: Rectangle {
        radius: Theme.radiusSmall
        color: ThemeManager.inputFillColor
        border.color: control.activeFocus ? Theme.zaloBlue : ThemeManager.controlBorderColor
        border.width: 1
    }

    Loader {
        id: editMenuLoader
        active: false
        sourceComponent: ZEditMenu {
            target: control
        }
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: (point) => {
            editMenuLoader.active = true;
            editMenuLoader.item.openAt(point.position);
        }
    }
}
