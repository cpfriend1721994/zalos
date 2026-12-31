pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: scaleCard
    objectName: "interfaceScaleRow"
    readonly property list<int> scaleMilestones: [80, 100, 125, 150]
    Layout.fillWidth: true
    implicitHeight: scaleCol.implicitHeight + Theme.dp(24)
    radius: Theme.radiusMedium
    color: ThemeManager.cardBackgroundColor
    activeFocusOnTab: true
    readonly property bool cardFocused: scaleCard.activeFocus || scaleSlider.activeFocus
    border.color: Theme.activeness
    border.width: scaleCard.cardFocused ? 2 : 0
    property real wheelDeltaAccum: 0

    MouseArea {
        anchors.fill: parent
        z: -1
        onClicked: scaleSlider.forceActiveFocus()
    }

    HoverHandler { id: scaleHover }

    WheelHandler {
        enabled: scaleCard.cardFocused || scaleHover.hovered
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: function(event: WheelEvent): void {
            scaleCard.wheelDeltaAccum += event.angleDelta.y;
            if (Math.abs(scaleCard.wheelDeltaAccum) >= 120) {
                const steps = scaleCard.wheelDeltaAccum > 0 ? 1 : -1;
                scaleCard.wheelDeltaAccum = 0;
                ZaloClient.settings.stepInterfaceScale(steps);
            }
            event.accepted = true;
        }
    }

    Keys.onUpPressed: function(event: KeyEvent): void { ZaloClient.settings.stepInterfaceScale(1); event.accepted = true; }
    Keys.onRightPressed: function(event: KeyEvent): void { ZaloClient.settings.stepInterfaceScale(1); event.accepted = true; }
    Keys.onDownPressed: function(event: KeyEvent): void { ZaloClient.settings.stepInterfaceScale(-1); event.accepted = true; }
    Keys.onLeftPressed: function(event: KeyEvent): void { ZaloClient.settings.stepInterfaceScale(-1); event.accepted = true; }

    ColumnLayout {
        id: scaleCol
        anchors.left: scaleCard.left
        anchors.right: scaleCard.right
        anchors.verticalCenter: scaleCard.verticalCenter
        anchors.leftMargin: Theme.dp(16)
        anchors.rightMargin: Theme.dp(12)
        spacing: Theme.dp(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(2)

                ZText {
                    objectName: "interfaceScaleTitle"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Tỉ lệ giao diện", "Interface scale")
                }
                ZCaption {
                    objectName: "interfaceScaleHint"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: I18n.t("Phóng to hoặc thu nhỏ chữ, biểu tượng và giao diện",
                                 "Scale text, icons, and layout")
                }
            }

            TextMetrics {
                id: scalePillMetrics
                font.family: Theme.fontFamily
                font.weight: Font.DemiBold
                font.pixelSize: Theme.fontSmall
                text: "150%"
            }

            ZPill {
                Layout.preferredWidth: Math.ceil(scalePillMetrics.advanceWidth) + Theme.dp(16)
                Layout.preferredHeight: Theme.dp(24)
                text: Math.round(scaleSlider.value) + "%"
                textSize: Theme.fontSmall
            }

            ZButton {
                objectName: "interfaceScaleResetButton"
                variant: "tonal"
                implicitHeight: Theme.dp(26)
                visible: ZaloClient.settings.interfaceScale !== 100
                enabled: ZaloClient.settings.interfaceScale !== 100
                text: I18n.t("Đặt lại", "Reset")
                onClicked: ZaloClient.settings.interfaceScale = 100
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            ZIconButton {
                objectName: "interfaceScaleZoomOut"
                iconName: "zoom_out"
                iconSize: 18
                enabled: ZaloClient.settings.interfaceScale > 80
                opacity: enabled ? 1.0 : 0.4
                tooltip: I18n.t("Thu nhỏ", "Zoom out")
                onClicked: {
                    scaleSlider.forceActiveFocus();
                    ZaloClient.settings.stepInterfaceScale(-1);
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.dp(4)

                ZSlider {
                    id: scaleSlider
                    objectName: "interfaceScaleSlider"
                    Layout.fillWidth: true
                    implicitHeight: Theme.dp(24)
                    from: 80
                    to: 150
                    stepSize: 5
                    live: true
                    value: ZaloClient.settings.interfaceScale

                    onPressedChanged: {
                        if (pressed) {
                            scaleSlider.forceActiveFocus();
                        } else {
                            const next = Math.round(scaleSlider.value);
                            if (ZaloClient.settings.interfaceScale !== next)
                                ZaloClient.settings.interfaceScale = next;
                        }
                    }

                    onMoved: {
                        if (!pressed) {
                            const next = Math.round(scaleSlider.value);
                            if (ZaloClient.settings.interfaceScale !== next)
                                ZaloClient.settings.interfaceScale = next;
                        }
                    }

                    Keys.forwardTo: [scaleCard]

                    background: Item {
                        id: scaleBackground
                        x: scaleSlider.leftPadding
                        y: scaleSlider.topPadding + scaleSlider.availableHeight / 2 - height / 2
                        width: scaleSlider.availableWidth
                        height: Theme.dp(12)

                        Rectangle {
                            id: scaleTrack
                            anchors.verticalCenter: scaleBackground.verticalCenter
                            width: scaleBackground.width
                            height: Theme.dp(4)
                            radius: height / 2
                            color: ThemeManager.controlBorderColor

                            Rectangle {
                                width: scaleSlider.visualPosition * scaleTrack.width
                                height: scaleTrack.height
                                radius: scaleTrack.radius
                                color: Theme.zaloBlue
                            }
                        }

                        Repeater {
                            model: 15
                            Rectangle {
                                required property int index
                                readonly property real ratio: index / 14.0
                                x: Math.round(ratio * (scaleBackground.width - width))
                                anchors.verticalCenter: scaleBackground.verticalCenter
                                width: index % 5 === 0 ? Theme.dp(3) : Theme.dp(2)
                                height: index % 5 === 0 ? Theme.dp(10) : Theme.dp(6)
                                radius: width / 2
                                color: ratio <= scaleSlider.visualPosition ? Theme.zaloBlue : ThemeManager.secondaryTextColor
                                opacity: ratio <= scaleSlider.visualPosition ? 0.9 : 0.45
                            }
                        }
                    }

                    handle: Rectangle {
                        x: scaleSlider.leftPadding + scaleSlider.visualPosition * (scaleSlider.availableWidth - width)
                        y: scaleSlider.topPadding + scaleSlider.availableHeight / 2 - height / 2
                        width: Theme.dp(16)
                        height: Theme.dp(16)
                        radius: width / 2
                        color: scaleSlider.pressed ? Theme.zaloBlueHover : Theme.zaloBlue
                        border.color: ThemeManager.surfaceColor
                        border.width: 2
                    }
                }

                Item {
                    id: milestoneRow
                    Layout.fillWidth: true
                    implicitHeight: Theme.dp(18)

                    Repeater {
                        model: scaleCard.scaleMilestones
                        Item {
                            id: milestoneItem
                            required property int modelData
                            readonly property real posRatio: (modelData - 80) / 70.0
                            readonly property bool isCurrent: Math.round(scaleSlider.value) === modelData
                            x: Math.max(0, Math.min(milestoneRow.width - width, posRatio * milestoneRow.width - width / 2))
                            width: milestoneLabel.implicitWidth + Theme.dp(8)
                            height: milestoneRow.height

                            ZText {
                                id: milestoneLabel
                                anchors.centerIn: parent
                                text: milestoneItem.modelData + "%"
                                font.pixelSize: Theme.fontCaption
                                font.weight: milestoneItem.isCurrent ? Font.DemiBold : Font.Normal
                                color: milestoneItem.isCurrent ? Theme.linkColor : ThemeManager.secondaryTextColor
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    scaleSlider.forceActiveFocus();
                                    ZaloClient.settings.interfaceScale = milestoneItem.modelData;
                                }
                            }
                        }
                    }
                }
            }

            ZIconButton {
                objectName: "interfaceScaleZoomIn"
                iconName: "zoom_in"
                iconSize: 18
                enabled: ZaloClient.settings.interfaceScale < 150
                opacity: enabled ? 1.0 : 0.4
                tooltip: I18n.t("Phóng to", "Zoom in")
                onClicked: {
                    scaleSlider.forceActiveFocus();
                    ZaloClient.settings.stepInterfaceScale(1);
                }
            }
        }
    }
}
