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

    Image {
        id: picture
        anchors.fill: parent
        source: root.logoUrl
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        smooth: true
        mipmap: true
    }
}
