pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: previewOption
    property bool selected: false
    property string label: ""
    property color previewColor: "transparent"
    default property alias preview: previewHost.data
    signal chosen()

    Layout.fillWidth: true
    Layout.preferredWidth: Theme.dp(140)
    Layout.maximumWidth: Theme.dp(180)
    spacing: Theme.dp(8)

    Rectangle {
        id: previewFrame
        objectName: "themePreviewFrame"
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(90)
        radius: Theme.radiusMedium
        color: previewOption.previewColor
        border.width: 0
        clip: true

        Item {
            id: previewHost
            anchors.fill: parent
            anchors.margins: 2
        }

        Rectangle {
            anchors.fill: parent
            z: 10
            radius: previewFrame.radius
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
