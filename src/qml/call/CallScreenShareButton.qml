pragma ComponentBehavior: Bound
import QtQuick
import Zalos

CallActionButton {
    id: shareButton
    required property string phase
    readonly property bool sharing: ZaloClient.calls.capture.screenShareOn || ZaloClient.calls.capture.screenSharePending
    visible: ZaloClient.calls.isVideo && ZaloClient.calls.videoSupported && shareButton.phase === "connected"
    enabled: ZaloClient.calls.capture.screenShareAvailable || shareButton.sharing
    iconName: shareButton.sharing ? "stop_screen_share" : "screen_share"
    activeAccent: shareButton.sharing
    tooltip: shareButton.sharing ? I18n.t("Dừng chia sẻ màn hình", "Stop sharing screen") : I18n.t("Chia sẻ màn hình", "Share screen")
    onClicked: ZaloClient.calls.capture.requestScreenShare()
}
