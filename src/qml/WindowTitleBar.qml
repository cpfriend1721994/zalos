import QtQuick
import Zalos

Rectangle {
    id: root
    objectName: "windowTitleBar"

    required property Window window
    readonly property bool maximized: root.window && root.window.visibility === Window.Maximized
    readonly property color glyphColor: root.window && root.window.active ? ThemeManager.textColor : ThemeManager.secondaryTextColor

    function toggleMaximized(): void {
        if (!root.window) return;
        if (root.maximized) root.window.showNormal();
        else root.window.showMaximized();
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
        anchors.left: parent.left
        anchors.right: buttons.left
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

    Image {
        id: appIcon
        objectName: "windowTitleIcon"
        anchors.left: parent.left
        anchors.leftMargin: Theme.dp(10)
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
        readonly property real minX: appIcon.x + appIcon.width + Theme.dp(8)
        readonly property real maxX: buttons.x - Theme.dp(8)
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
        id: buttons
        anchors.right: parent.right
        anchors.rightMargin: Theme.dp(6)
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.dp(6)

        ZIconButton {
            objectName: "titleBarMinimize"
            width: Theme.dp(24)
            height: Theme.dp(24)
            radius: width / 2
            iconName: "window_minimize"
            iconSize: 14
            iconColor: root.glyphColor
            tooltip: I18n.t("Thu nhỏ", "Minimize")
            onClicked: if (root.window) root.window.showMinimized()
        }

        ZIconButton {
            objectName: "titleBarMaximize"
            width: Theme.dp(24)
            height: Theme.dp(24)
            radius: width / 2
            iconName: root.maximized ? "window_restore" : "window_maximize"
            iconSize: root.maximized ? 12 : 14
            iconColor: root.glyphColor
            tooltip: root.maximized ? I18n.t("Thu về", "Restore") : I18n.t("Phóng to", "Maximize")
            onClicked: root.toggleMaximized()
        }

        ZIconButton {
            id: closeButton
            objectName: "titleBarClose"
            width: Theme.dp(24)
            height: Theme.dp(24)
            radius: width / 2
            iconName: "close"
            iconSize: 16
            iconColor: closeButton.hovered ? Theme.badgeRed : root.glyphColor
            tooltip: I18n.t("Đóng", "Close")
            onClicked: if (root.window) root.window.close()
        }
    }
}
