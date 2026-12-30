pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Text {
    id: root
    property string source: ""

    text: ZaloClient.links.linkifyText(root.source)
    textFormat: Text.StyledText
    linkColor: Theme.linkColor
    elide: Text.ElideRight
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    color: ThemeManager.textColor
    onLinkActivated: function(link: string): void { ZaloClient.links.openLink(link); }

    HoverHandler {
        cursorShape: root.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
