pragma ComponentBehavior: Bound

import QtQuick
import Zalos

Rectangle {
    id: root
    objectName: "windowTitleBar"

    required property Window window
    readonly property bool maximized: root.window && root.window.visibility === Window.Maximized
    readonly property color glyphColor: root.window && root.window.active ? ThemeManager.textColor : ThemeManager.secondaryTextColor
    readonly property bool iconOnRight: leftRepeater.count > 0 && rightRepeater.count === 0

    function toggleMaximized(): void {
        if (!root.window) return;
        if (root.maximized) root.window.showNormal();
        else root.window.showMaximized();
    }

    function triggerAction(action: string): void {
        if (!root.window) return;
        if (action === "minimize") root.window.showMinimized();
        else if (action === "maximize") root.toggleMaximized();
        else if (action === "close") root.window.close();
    }

    implicitHeight: Theme.dp(36)
    color: ThemeManager.surfaceColor

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: ThemeManager.borderColor
    }

    Item {
        anchors.left: leftRepeater.count > 0 ? leftButtonsRow.right : parent.left
        anchors.right: rightRepeater.count > 0 ? rightButtonsRow.left : parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        DragHandler {
            target: null
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            onActiveChanged: if (active && root.window) root.window.startSystemMove()
        }

        TapHandler {
            acceptedButtons: Qt.LeftButton
            onDoubleTapped: root.toggleMaximized()
        }
    }

    component CaptionButton: ZIconButton {
        id: captionBtn
        required property string modelData
        objectName: modelData === "minimize" ? "titleBarMinimize"
                                             : (modelData === "maximize" ? "titleBarMaximize" : "titleBarClose")
        width: Theme.dp(24)
        height: Theme.dp(24)
        radius: width / 2
        iconName: modelData === "minimize"
                  ? "window_minimize"
                  : (modelData === "maximize" ? (root.maximized ? "window_restore" : "window_maximize") : "close")
        iconSize: modelData === "maximize" ? (root.maximized ? 12 : 14) : (modelData === "close" ? 16 : 14)
        iconColor: modelData === "close" && captionBtn.hovered ? Theme.badgeRed : root.glyphColor
        tooltip: modelData === "minimize"
                 ? I18n.t("Thu nhỏ", "Minimize")
                 : (modelData === "maximize"
                    ? (root.maximized ? I18n.t("Thu về", "Restore") : I18n.t("Phóng to", "Maximize"))
                    : I18n.t("Đóng", "Close"))
        onClicked: root.triggerAction(modelData)
    }

    Row {
        id: leftButtonsRow
        objectName: "titleBarLeftButtons"
        anchors.left: parent.left
        anchors.leftMargin: Theme.dp(6)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.dp(6)
        visible: leftRepeater.count > 0

        Repeater {
            id: leftRepeater
            model: ThemeManager.titleBarLeftButtons
            delegate: CaptionButton {}
        }
    }

    Image {
        id: appIcon
        objectName: "windowTitleIcon"
        x: root.iconOnRight
           ? Math.max(0, root.width - width - Theme.dp(10))
           : (leftRepeater.count > 0 ? (leftButtonsRow.x + leftButtonsRow.width + Theme.dp(8)) : Theme.dp(10))
        anchors.verticalCenter: parent.verticalCenter
        source: "qrc:/Zalos/assets/icons/zalos.svg"
        sourceSize.width: Math.ceil(Theme.dp(16) * Screen.devicePixelRatio)
        sourceSize.height: Math.ceil(Theme.dp(16) * Screen.devicePixelRatio)
        width: Theme.dp(16)
        height: Theme.dp(16)
        smooth: true
    }

    Text {
        objectName: "windowTitleText"
        readonly property real minX: root.iconOnRight
                                     ? (leftButtonsRow.x + leftButtonsRow.width + Theme.dp(8))
                                     : (appIcon.x + appIcon.width + Theme.dp(8))
        readonly property real maxX: root.iconOnRight
                                     ? (appIcon.x - Theme.dp(8))
                                     : (rightRepeater.count > 0 ? (rightButtonsRow.x - Theme.dp(8)) : (root.width - Theme.dp(10)))
        x: Math.max(minX, Math.min((root.width - width) / 2, maxX - width))
        width: Math.min(implicitWidth, Math.max(0, maxX - minX))
        anchors.verticalCenter: parent.verticalCenter
        text: root.window ? root.window.title : ""
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        font.weight: Font.DemiBold
        color: root.glyphColor
    }

    Row {
        id: rightButtonsRow
        objectName: "titleBarRightButtons"
        anchors.right: parent.right
        anchors.rightMargin: Theme.dp(6)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.dp(6)
        visible: rightRepeater.count > 0

        Repeater {
            id: rightRepeater
            model: ThemeManager.titleBarRightButtons
            delegate: CaptionButton {}
        }
    }
}
