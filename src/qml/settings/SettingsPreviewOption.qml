pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: previewOption
    property bool selected: false
    property string label: ""
    property color previewColor: "transparent"
    property color splitLeftColor: "transparent"
    default property alias preview: previewHost.data
    signal chosen()

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.dp(140)
    Layout.maximumWidth: Theme.dp(180)
    spacing: Theme.dp(8)

    Rectangle {
        objectName: "themePreviewFrame"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(90)
        radius: Theme.radiusMedium
        color: previewOption.previewColor
        border.width: 0
        clip: true

        Rectangle {
            visible: previewOption.splitLeftColor.a > 0
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.leftMargin: 1
            anchors.topMargin: 1
            anchors.bottomMargin: 1
            width: Math.max(0, Math.floor(parent.width / 2) - 1)
            radius: Math.max(0, parent.radius - 1)
            color: previewOption.splitLeftColor

            Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: Math.min(parent.radius, parent.width)
                color: parent.color
            }
        }

        Item {
            id: previewHost
            anchors.fill: parent
            anchors.margins: 2
        }

        Rectangle {
            anchors.fill: parent
            z: 10
            radius: parent.radius
            color: "transparent"
            border.color: previewOption.selected ? Theme.zaloBlue : ThemeManager.borderColor
            border.width: previewOption.selected ? 2 : 1
        }

        MouseArea {
            anchors.fill: parent
            z: 20
            cursorShape: Qt.PointingHandCursor
            onClicked: previewOption.chosen()
        }
    }

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        Layout.maximumWidth: previewOption.width
        spacing: 4

        ZRadio {
            checked: previewOption.selected
            onClicked: previewOption.chosen()
        }

        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            text: previewOption.label
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.textColor
            wrapMode: Text.WordWrap
        }
    }
}
