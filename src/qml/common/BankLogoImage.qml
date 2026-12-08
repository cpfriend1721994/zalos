pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    property int bin: 0
    property int logoHeight: Theme.dp(20)
    readonly property string logoUrl: (ZaloClient.bankDirectory.logoRevision,
                                       root.bin > 0 ? ZaloClient.bankDirectory.logoSource(root.bin) : "")

    implicitHeight: logoHeight
    implicitWidth: logoHeight * 2.6
    visible: logoUrl.length > 0 && picture.status === Image.Ready

    Rectangle {
        anchors.fill: parent
        radius: Theme.dp(4)
        color: Theme.logoPlate
    }

    Image {
        id: picture
        anchors.fill: parent
        anchors.margins: Theme.dp(2)
        source: root.logoUrl
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        sourceSize.width: Math.max(64, Math.ceil(root.implicitWidth * 2))
        sourceSize.height: Math.max(32, Math.ceil(root.implicitHeight * 2))
        smooth: true
        mipmap: true
    }
}
