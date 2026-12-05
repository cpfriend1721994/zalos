pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    property int bin: 0
    property string shortName: ""
    property int size: Theme.dp(40)
    readonly property string logoUrl: (ZaloClient.bankDirectory.logoRevision,
                                       root.bin > 0 ? ZaloClient.bankDirectory.logoSource(root.bin) : "")

    implicitWidth: root.size
    implicitHeight: root.size

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.zaloBlueLight
        clip: true

        Image {
            anchors.fill: parent
            anchors.margins: Theme.dp(4)
            visible: root.logoUrl.length > 0
            source: root.logoUrl
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            smooth: true
            mipmap: true
            sourceSize.width: root.size * 2
            sourceSize.height: root.size * 2
        }

        Text {
            anchors.centerIn: parent
            visible: root.logoUrl.length === 0
            textFormat: Text.PlainText
            text: root.shortName.length > 0 ? root.shortName : "•"
            width: root.size - Theme.dp(8)
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            font.capitalization: Font.AllUppercase
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(Theme.fontTiny, root.size * 0.32)
            font.weight: Font.DemiBold
            color: Theme.zaloBlueTonalText
        }
    }
}
