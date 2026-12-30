pragma ComponentBehavior: Bound
import QtQuick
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
        sourceSize.width: width > 0 ? width : Theme.dp(96)
        sourceSize.height: height > 0 ? height : Theme.dp(96)
        source: root.imageUrl
        asynchronous: true
        smooth: false
        fillMode: Image.PreserveAspectFit
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.zoomable && root.imageUrl !== ""
        cursorShape: Qt.PointingHandCursor
        onClicked: zoomLoader.active = true
    }

    Loader {
        id: zoomLoader
        active: false
        sourceComponent: ZQrPopup {
            imageUrl: root.imageUrl
            caption: root.zoomCaption
            onClosed: zoomLoader.active = false
        }
    }
}
