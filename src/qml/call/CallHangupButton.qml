pragma ComponentBehavior: Bound
import QtQuick
import Zalos

CallActionButton {
    id: hangupButton
    required property string phase
    iconName: hangupButton.phase === "ended" ? "close" : "call_end"
    activeDanger: true
    tooltip: hangupButton.phase === "ended" ? I18n.t("Đóng", "Close") : I18n.t("Kết thúc", "End call")
    onClicked: ZaloClient.calls.hangup()
}
