import QtQuick
import Zalos

Text {
    id: root
    property string source: ""

    text: ZaloClient.linkifyText(root.source)
    textFormat: Text.StyledText
    linkColor: Theme.linkColor
    elide: Text.ElideRight
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    color: ThemeManager.textColor
    onLinkActivated: function(link: string): void { ZaloClient.openLink(link); }

    HoverHandler {
        cursorShape: root.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
