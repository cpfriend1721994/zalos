pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ZPopup {
    id: customAccentPopup
    property Item anchorItem: null
    parent: customAccentPopup.anchorItem
    x: customAccentPopup.anchorItem ? (customAccentPopup.anchorItem.width - customAccentPopup.width) : 0
    y: customAccentPopup.anchorItem ? (customAccentPopup.anchorItem.height + Theme.dp6) : 0
    margins: Theme.dp8
    width: Theme.dp(220) + customAccentPopup.leftPadding + customAccentPopup.rightPadding
    height: customAccentBody.implicitHeight + customAccentPopup.topPadding + customAccentPopup.bottomPadding
    closePolicy: ZPopupBase.CloseOnEscape | ZPopupBase.CloseOnPressOutside

    property bool customAccentError: false
    property real pickHue: 0.0
    property real pickSat: 1.0
    property real pickVal: 1.0
    readonly property string pickedHex: ThemeManager.hexFromHsv(customAccentPopup.pickHue, customAccentPopup.pickSat, customAccentPopup.pickVal)
    readonly property color pickedColor: customAccentPopup.pickedHex
    readonly property string hueHex: ThemeManager.hexFromHsv(customAccentPopup.pickHue, 1, 1)

    function applyCustomInput(): void {
        const ok = ThemeManager.setCustomAccent(hexField.text);
        customAccentPopup.customAccentError = !ok;
        if (ok) customAccentPopup.close();
    }

    onOpened: {
        customAccentPopup.pickHue = ThemeManager.hueOfHex(ThemeManager.customAccentHex);
        customAccentPopup.pickSat = ThemeManager.saturationOfHex(ThemeManager.customAccentHex);
        customAccentPopup.pickVal = ThemeManager.valueOfHex(ThemeManager.customAccentHex);
        hexField.text = customAccentPopup.pickedHex;
        hexField.forceActiveFocus();
    }

    ColumnLayout {
        id: customAccentBody
        width: Theme.dp(220)
        spacing: Theme.dp10

        Rectangle {
            id: svField
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(140)
            radius: Theme.dp6
            clip: true
            color: customAccentPopup.hueHex

            function pick(mx: real, my: real): void {
                customAccentPopup.pickSat = Math.max(0, Math.min(1, mx / svField.width));
                customAccentPopup.pickVal = Math.max(0, Math.min(1, 1 - my / svField.height));
                hexField.text = customAccentPopup.pickedHex;
            }

            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "#FFFFFFFF" }
                    GradientStop { position: 1.0; color: "#00FFFFFF" }
                }
            }

            Rectangle {
                anchors.fill: parent
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#00000000" }
                    GradientStop { position: 1.0; color: "#FF000000" }
                }
            }

            Rectangle {
                width: Theme.dp14
                height: width
                radius: width / 2
                x: customAccentPopup.pickSat * svField.width - width / 2
                y: (1 - customAccentPopup.pickVal) * svField.height - height / 2
                color: customAccentPopup.pickedColor
                border.width: 2
                border.color: "#FFFFFF"
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.CrossCursor
                onPressed: function(mouse: MouseEvent): void { svField.pick(mouse.x, mouse.y); }
                onPositionChanged: function(mouse: MouseEvent): void { if (pressed) svField.pick(mouse.x, mouse.y); }
            }
        }

        Item {
            id: hueBar
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp14

            function pickHueAt(mx: real): void {
                customAccentPopup.pickHue = Math.max(0, Math.min(1, mx / hueBar.width));
                hexField.text = customAccentPopup.pickedHex;
            }

            Image {
                anchors.fill: parent
                source: "image://icon/hue"
                sourceSize: Qt.size(Math.round(hueBar.width), Math.round(hueBar.height))
            }

            Rectangle {
                width: Theme.dp16
                height: width
                radius: width / 2
                x: customAccentPopup.pickHue * hueBar.width - width / 2
                y: (hueBar.height - height) / 2
                color: customAccentPopup.hueHex
                border.width: 2
                border.color: "#FFFFFF"
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onPressed: function(mouse: MouseEvent): void { hueBar.pickHueAt(mouse.x); }
                onPositionChanged: function(mouse: MouseEvent): void { if (pressed) hueBar.pickHueAt(mouse.x); }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.dp8

            Rectangle {
                Layout.preferredWidth: Theme.dp28
                Layout.preferredHeight: Theme.dp28
                radius: width / 2
                color: customAccentPopup.pickedColor
                border.width: 1
                border.color: ThemeManager.borderColor
            }

            ZTextField {
                id: hexField
                objectName: "accentCustomInput"
                Layout.fillWidth: true
                placeholderText: "#RRGGBB"
                onAccepted: customAccentPopup.applyCustomInput()
            }
        }

        ZButton {
            objectName: "accentCustomApply"
            Layout.alignment: Qt.AlignRight
            text: I18n.t("Áp dụng", "Apply")
            onClicked: customAccentPopup.applyCustomInput()
        }

        ZText {
            objectName: "accentCustomStatus"
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            visible: text !== ""
            color: customAccentPopup.customAccentError ? ThemeManager.dangerHoverColor : ThemeManager.secondaryTextColor
            text: customAccentPopup.customAccentError
                  ? I18n.t("Mã màu không hợp lệ, hãy nhập dạng #RRGGBB", "Invalid color, enter the form #RRGGBB")
                  : (ThemeManager.customAccentAdjusted
                     ? I18n.t("Màu đã được chỉnh lại để dễ đọc trên nền này", "Color was adjusted to stay readable on this background")
                     : "")
        }
    }
}
