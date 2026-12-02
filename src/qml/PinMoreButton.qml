import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: pinMoreBtn
    signal clicked()
    implicitWidth: Theme.dp(28)
    implicitHeight: Theme.dp(28)
    Layout.preferredWidth: Theme.dp(28)
    Layout.preferredHeight: Theme.dp(28)
    radius: width / 2
    color: pinMoreBtnMouse.containsMouse ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
    ZIcon { anchors.centerIn: parent; name: "more_horiz"; size: 18; color: ThemeManager.iconColor }
    MouseArea {
        id: pinMoreBtnMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: pinMoreBtn.clicked()
    }
}
