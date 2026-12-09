pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    property int bin: 0
    property string shortName: ""
    property int size: Theme.dp(34)
    readonly property string logoUrl: (ZaloClient.bankDirectory.logoRevision,
                                       root.bin > 0 ? ZaloClient.bankDirectory.logoSource(root.bin) : "")

    implicitWidth: Math.round(root.size * 2.0)
    implicitHeight: root.size

    Rectangle {
        id: plate
        anchors.fill: parent
        radius: Theme.dp(6)
        color: Theme.logoPlate
        border.color: ThemeManager.borderColor
        border.width: 1
        clip: true

        Image {
            anchors.fill: parent
            anchors.margins: Theme.dp(4)
            visible: root.logoUrl !== ""
            source: root.logoUrl
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            smooth: true
            mipmap: true
            sourceSize.width: Math.max(64, root.implicitWidth * 2)
            sourceSize.height: Math.max(32, root.implicitHeight * 2)
        }

        Text {
            anchors.centerIn: parent
            visible: root.logoUrl === ""
            textFormat: Text.PlainText
            text: root.shortName !== "" ? root.shortName : "•"
            width: plate.width - Theme.dp(8)
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            font.capitalization: Font.AllUppercase
            font.family: Theme.fontFamily
            font.pixelSize: Math.max(Theme.fontTiny, root.size * 0.34)
            font.weight: Font.DemiBold
            color: "#1B2A4A"
        }
    }
}
