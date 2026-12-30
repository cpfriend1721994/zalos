pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZSurface {
    id: typingIndicatorPill
    objectName: "typingPill"
    readonly property bool isPartnerTyping: ZaloClient.currentConversationIsTyping
    implicitWidth: typingRow.implicitWidth + 20
    width: implicitWidth
    height: Theme.dp(22)
    radius: Theme.dp(11)
    visible: opacity > 0
    opacity: typingIndicatorPill.isPartnerTyping ? 1.0 : 0.0
    Behavior on opacity { NumberAnimation { duration: 180 } }

    Loader {
        id: typingRow
        anchors.fill: typingIndicatorPill
        anchors.leftMargin: 9
        anchors.rightMargin: 10
        active: typingIndicatorPill.visible
        sourceComponent: typingContent
    }

    Component {
        id: typingContent
        RowLayout {
            spacing: 5

            TypingDotsItem {
                Layout.alignment: Qt.AlignVCenter
                running: typingIndicatorPill.isPartnerTyping && typingIndicatorPill.visible && UiWindow.showing
            }

            ZText {
                text: ZaloClient.currentConversationStatus !== "" ? ZaloClient.currentConversationStatus : I18n.t("Đang soạn tin...", "Typing...")
                font.pixelSize: Theme.fontCaption
                font.italic: true
                color: Theme.zaloBlue
            }
        }
    }
}
