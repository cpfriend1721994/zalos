pragma ComponentBehavior: Bound
import QtQuick
import Zalos

CallActionButton {
    iconName: ZaloClient.calls.muted ? "mic_off" : "mic"
    activeDanger: ZaloClient.calls.muted
    tooltip: ZaloClient.calls.muted ? I18n.t("Bật micro", "Unmute") : I18n.t("Tắt micro", "Mute")
    onClicked: ZaloClient.calls.setMuted(!ZaloClient.calls.muted)
}
