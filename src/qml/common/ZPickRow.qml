pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: row

    property bool checked: false
    property bool checkEnabled: true
    property bool interactive: true
    property string avatarUrl: ""
    property string name: ""
    property string title: row.name
    property bool isGroup: false
    property int memberCount: 0
    property list<var> memberAvatars: []
    property int avatarSize: 32
    property real horizontalInset: Theme.dp(6)
    property real itemSpacing: Theme.dp(10)
    readonly property real contentImplicitHeight: content.implicitHeight
    default property alias trailing: content.data

    signal toggled()

    height: Theme.dp(44)
    radius: Theme.dp(6)
    color: mouse.containsMouse && row.interactive ? ThemeManager.hoverColor : ThemeManager.hoverClearColor

    MouseArea {
        id: mouse
        anchors.fill: row
        hoverEnabled: true
        cursorShape: row.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: row.toggled()
    }

    RowLayout {
        id: content
        anchors.fill: row
        anchors.leftMargin: row.horizontalInset
        anchors.rightMargin: row.horizontalInset
        spacing: row.itemSpacing

        ZCheckBox {
            round: true
            enabled: row.checkEnabled
            checked: row.checked
            onToggled: row.toggled()
        }

        ZAvatar {
            size: row.avatarSize
            avatarUrl: row.avatarUrl
            name: row.name
            isGroup: row.isGroup
            memberCount: row.memberCount
            memberAvatars: row.memberAvatars
            showStatusDot: false
        }

        ZText {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: row.title
        }
    }
}
