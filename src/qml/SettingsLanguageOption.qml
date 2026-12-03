pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: langOption
    property string code: "vi"
    property string label: ""
    readonly property bool selected: I18n.currentLanguage === code

    Layout.fillWidth: true
    implicitHeight: 48
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor
    border.color: selected ? Theme.zaloBlue : "transparent"
    border.width: selected ? 2 : 0

    function choose(): void {
        ZaloClient.setAppLanguage(code);
        I18n.setLanguage(code);
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 16
        spacing: 6

        ZRadio {
            checked: langOption.selected
            onClicked: langOption.choose()
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: langOption.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: langOption.selected ? Font.DemiBold : Font.Normal
            color: ThemeManager.textColor
            elide: Text.ElideRight
        }

        ZIcon {
            visible: langOption.selected
            name: "check"
            size: 16
            color: Theme.zaloBlue
        }
    }

    MouseArea {
        anchors.fill: parent
        z: -1
        cursorShape: Qt.PointingHandCursor
        onClicked: langOption.choose()
    }
}
