pragma ComponentBehavior: Bound
import QtQuick
import Zalos

CallActionButton {
    id: cameraButton
    required property bool callActive
    readonly property bool cameraOn: ZaloClient.calls.capture.cameraOn
    visible: ZaloClient.calls.isVideo && cameraButton.callActive
    enabled: ZaloClient.calls.capture.cameraAvailable || cameraButton.cameraOn
    iconName: cameraButton.cameraOn ? "video" : "video_off"
    activeDanger: !cameraButton.cameraOn
    tooltip: cameraButton.cameraOn ? I18n.t("Tắt camera", "Turn off camera") : I18n.t("Bật camera", "Turn on camera")
    onClicked: ZaloClient.calls.capture.setCamera(!cameraButton.cameraOn)
}
