pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    required property real contentEdge
    required property string reaction
    required property string msgId
    required property bool quickShown

    signal detailsRequested(Item anchor)
    signal barOpenChanged(bool open)

    implicitHeight: root.reaction !== "" ? 12 : 0

    Row {
        x: Math.max(0, root.contentEdge - width - 6)
        y: -10
        spacing: 4
        Loader {
            active: root.reaction !== ""
            visible: active
            sourceComponent: ChatReactionPill {
                id: reactionPill
                reaction: root.reaction
                onDetailsRequested: root.detailsRequested(reactionPill)
                onDetailsOpenChanged: root.barOpenChanged(reactionPill.detailsOpen && root.quickShown)
            }
        }
        Loader {
            active: root.quickShown
            visible: active
            sourceComponent: ChatQuickReactButton {
                msgId: root.msgId
                onBarOpened: root.barOpenChanged(true)
                onBarClosed: root.barOpenChanged(false)
            }
        }
    }
}
