pragma ComponentBehavior: Bound
import QtQuick.Templates as T
import QtQuick
import Zalos

T.TextField {
    id: control
    property bool placeholderOnFocus: true
    implicitHeight: Theme.dp(36)
    leftPadding: Theme.dp(10)
    rightPadding: Theme.dp(10)
    topPadding: 0
    bottomPadding: 0
    verticalAlignment: TextInput.AlignVCenter
    color: ThemeManager.textColor
    placeholderTextColor: ThemeManager.placeholderColor
    selectionColor: ThemeManager.accentColor
    selectedTextColor: ThemeManager.selectionTextColor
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
        property point pendingPosition
        sourceComponent: ZEditMenu {
            target: control
        }
        onLoaded: {
            const menu = editMenuLoader.item as ZEditMenu;
            menu.openAt(editMenuLoader.pendingPosition);
        }
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: function(point: QEventPoint): void {
            if (editMenuLoader.item) {
                const menu = editMenuLoader.item as ZEditMenu;
                menu.openAt(point.position);
            } else {
                editMenuLoader.pendingPosition = point.position;
                editMenuLoader.active = true;
            }
        }
    }

    Text {
        anchors.verticalCenter: control.verticalCenter
        x: control.leftPadding
        width: Math.max(0, control.width - control.leftPadding - control.rightPadding)
        visible: control.length === 0 && control.preeditText === "" && control.placeholderText !== ""
                 && (control.placeholderOnFocus || !control.activeFocus)
        text: control.placeholderText
        color: control.placeholderTextColor
        font: control.font
        elide: Text.ElideRight
        textFormat: Text.PlainText
    }
}
