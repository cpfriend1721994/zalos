pragma ComponentBehavior: Bound
import QtQuick
import Zalos

CallActionButton {
    id: holdButton
    required property string phase
    visible: holdButton.phase === "connected" && !ZaloClient.calls.isGroup
    iconName: "pause"
    activeAccent: ZaloClient.calls.held
    tooltip: ZaloClient.calls.held ? I18n.t("Tiếp tục cuộc gọi", "Resume call") : I18n.t("Giữ máy", "Hold call")
    onClicked: ZaloClient.calls.setHold(!ZaloClient.calls.held)
}
