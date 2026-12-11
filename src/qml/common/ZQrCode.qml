pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Zalos

Rectangle {
    id: root
    property QrCodeView qr: null
    readonly property string imageUrl: root.qr ? root.qr.imageUrl : ""
    property bool zoomable: false
    property string zoomCaption: ""

    implicitWidth: Theme.dp(96)
    implicitHeight: implicitWidth
    color: "#FFFFFF"
    radius: Theme.dp(4)

    Image {
        anchors.fill: parent
        anchors.margins: Theme.dp(4)
        source: root.imageUrl
        asynchronous: true
        smooth: false
        fillMode: Image.PreserveAspectFit
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.zoomable && root.imageUrl.length > 0
        cursorShape: Qt.PointingHandCursor
        onClicked: zoomLoader.active = true
    }

    Loader {
        id: zoomLoader
        active: false
        sourceComponent: Component {
            ZPopup {
                id: zoom
                parent: T.Overlay.overlay
                anchors.centerIn: parent
                modal: true
                padding: Theme.dp(20)
                closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
                onClosed: zoomLoader.active = false
                Component.onCompleted: zoom.open()

                background: Rectangle {
                    radius: Theme.dp(16)
                    color: ThemeManager.surfaceColor
                    border.color: ThemeManager.borderColor
                    border.width: 1
                }

                contentItem: ColumnLayout {
                    spacing: Theme.dp(12)
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        visible: root.zoomCaption.length > 0
                        textFormat: Text.PlainText
                        text: root.zoomCaption
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                        color: ThemeManager.textColor
                    }
                    Image {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: Theme.dp(300)
                        Layout.preferredHeight: Theme.dp(300)
                        source: root.imageUrl
                        smooth: false
                        fillMode: Image.PreserveAspectFit
                    }
                }
            }
        }
    }
}
