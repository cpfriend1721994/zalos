pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZDialog {
    id: root
    objectName: "hiddenPinPopup"
    parent: ZOverlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.dp(380), ZOverlay.overlay ? ZOverlay.overlay.width - Theme.dp(32) : Theme.dp(380))
    closePolicy: pinFlow.busy ? ZPopupBase.NoAutoClose : (ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside)
    title: pinFlow.title
    titleCentered: true
    closeEnabled: !pinFlow.busy

    function start(flowName: string, id: string, name: string, bypass: bool): void {
        if (pinFlow.start(flowName, id, name, bypass)) root.open();
    }

    HiddenPinFlow {
        id: pinFlow
        english: I18n.currentLanguage === "en"
        active: root.opened
        onStepEntered: {
            pinInput.text = "";
            if (pinFlow.pinStep) focusPinTimer.restart();
        }
        onRejected: {
            pinInput.text = "";
            pinInput.forceActiveFocus();
        }
        onCloseRequested: root.close()
    }

    Timer {
        id: focusPinTimer
        interval: 0
        onTriggered: pinInput.forceActiveFocus()
    }

    ZText {
        visible: text !== ""
        Layout.fillWidth: true
        text: pinFlow.body
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        color: pinFlow.step === HiddenPinFlow.ResetStep ? Theme.badgeRed : ThemeManager.secondaryTextColor
    }

    Item {
        visible: pinFlow.pinStep
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: 4 * Theme.dp(44) + 3 * Theme.dp(12)
        Layout.preferredHeight: Theme.dp(52)

        TextInput {
            font.family: Theme.fontFamily
            id: pinInput
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            anchors.fill: parent
            opacity: 0
            maximumLength: 4
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator {
                bottom: 0
                top: 9999
            }
            enabled: !pinFlow.busy
            onTextChanged: if (pinInput.text.length === 4) pinFlow.submit(pinInput.text)
        }

        Row {
            anchors.centerIn: parent
            spacing: Theme.dp(12)
            Repeater {
                model: 4
                Rectangle {
                    id: pinSlot
                    required property int index
                    width: Theme.dp(44)
                    height: Theme.dp(52)
                    radius: Theme.radiusMedium
                    color: ThemeManager.inputFillColor
                    border.width: 1
                    border.color: pinFlow.error !== "" ? Theme.badgeRed
                                : (pinInput.activeFocus && index === Math.min(pinInput.text.length, 3)) ? Theme.zaloBlue
                                : ThemeManager.borderColor
                    ZText {
                        anchors.centerIn: parent
                        text: pinSlot.index < pinInput.text.length ? "●" : ""
                        font.pixelSize: Theme.fontTitleLarge
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.IBeamCursor
            onClicked: pinInput.forceActiveFocus()
        }
    }

    ZText {
        visible: pinFlow.error !== ""
        Layout.fillWidth: true
        text: pinFlow.error
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        font.pixelSize: Theme.fontSmall
        color: Theme.badgeRed
    }

    Text {
        visible: pinFlow.step === HiddenPinFlow.OpenStep || pinFlow.step === HiddenPinFlow.UnhideStep
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.StyledText
        text: I18n.t("Quên mã PIN? Bạn phải <a href=\"reset\">cài đặt lại mã.</a>",
                     "Forgot your PIN? You have to <a href=\"reset\">reset it.</a>")
        linkColor: Theme.zaloBlue
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontSmall
        color: ThemeManager.secondaryTextColor
        onLinkActivated: { root.close(); ZaloClient.openSettings("security"); }
    }

    ZBusyIndicator {
        visible: pinFlow.busy
        running: pinFlow.busy
        Layout.alignment: Qt.AlignHCenter
        Layout.preferredWidth: Theme.dp(28)
        Layout.preferredHeight: Theme.dp(28)
    }

    RowLayout {
        visible: !pinFlow.pinStep || !pinFlow.busy
        Layout.fillWidth: true
        spacing: 10

        Item { Layout.fillWidth: true }

        ZButton {
            visible: pinFlow.step !== HiddenPinFlow.HiddenStep
            variant: "secondary"
            text: I18n.t("Hủy", "Cancel")
            enabled: !pinFlow.busy
            onClicked: root.close()
        }
        ZButton {
            visible: pinFlow.step === HiddenPinFlow.IntroStep
            text: I18n.t("Đặt mã PIN", "Set PIN")
            onClicked: pinFlow.choosePin()
        }
        ZButton {
            visible: pinFlow.step === HiddenPinFlow.ConfirmUnhideStep
            text: I18n.t("Bỏ ẩn trò chuyện", "Unhide")
            enabled: !pinFlow.busy
            onClicked: pinFlow.confirmUnhide()
        }
        ZButton {
            visible: pinFlow.step === HiddenPinFlow.ResetStep
            variant: "danger"
            text: I18n.t("Xóa mã PIN", "Remove PIN")
            enabled: !pinFlow.busy
            onClicked: pinFlow.resetPin()
        }
        ZButton {
            visible: pinFlow.step === HiddenPinFlow.HiddenStep
            text: I18n.t("Đóng", "Close")
            onClicked: root.close()
        }
    }
}
