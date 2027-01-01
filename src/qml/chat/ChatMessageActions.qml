pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Rectangle {
    id: root
    objectName: "messageActions"
    required property bool canReply
    required property bool canForward

    signal replyRequested()
    signal forwardRequested()
    signal menuRequested(Item anchor, real x, real y)

    width: actionRow.implicitWidth + Theme.dp4
    height: Theme.dp(22)
    radius: root.height / 2
    color: Theme.reactionBackground
    border.color: ThemeManager.borderColor
    border.width: 1
    Row {
        id: actionRow
        anchors.centerIn: root
        spacing: Theme.dp(1)
        ListModel {
            id: actionModel
            ListElement { icon: "reply"; vi: "Trả lời"; en: "Reply"; act: "reply" }
            ListElement { icon: "forward"; vi: "Chuyển tiếp"; en: "Forward"; act: "forward" }
            ListElement { icon: "more_horiz"; vi: "Thêm"; en: "More"; act: "more" }
        }
        Repeater {
            model: actionModel
            Rectangle {
                id: actionBtn
                required property string icon
                required property string vi
                required property string en
                required property string act
                visible: actionBtn.act === "more" || (actionBtn.act === "reply" ? root.canReply : root.canForward)
                width: Theme.dp(20)
                height: Theme.dp(18)
                radius: actionBtn.height / 2
                color: actMouse.containsMouse ? ThemeManager.inputFillHoverColor : ThemeManager.hoverClearColor
                ZIcon {
                    anchors.centerIn: actionBtn
                    name: actionBtn.icon
                    size: 13
                    color: actMouse.containsMouse ? ThemeManager.textColor : ThemeManager.secondaryTextColor
                }
                MouseArea {
                    id: actMouse
                    anchors.fill: actionBtn
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: function(mouse: MouseEvent): void {
                        if (actionBtn.act === "reply") root.replyRequested();
                        else if (actionBtn.act === "forward") root.forwardRequested();
                        else root.menuRequested(actMouse, mouse.x, mouse.y);
                    }
                    ZLazyTip {
                        host: actMouse
                        shown: actMouse.containsMouse
                        openDelay: 400
                        text: I18n.t(actionBtn.vi, actionBtn.en)
                    }
                }
            }
        }
    }
}
