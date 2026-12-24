import QtQuick
import Zalos

Item {
    id: root
    property string name: ""
    property color color: "#FFFFFF"
    property real size: 20
    property bool filled: true
    property bool scaleWithUi: true
    readonly property int scaledSize: root.scaleWithUi ? Theme.dp(Math.round(root.size)) : Math.max(1, Math.round(root.size))

    implicitWidth: root.scaledSize
    implicitHeight: root.scaledSize
    width: root.scaledSize
    height: root.scaledSize

    Image {
        anchors.fill: parent
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        visible: root.name !== ""
        source: !root.visible || root.name === "" ? ""
                : root.name === "dot"
                  ? "image://icon/dot/transparent/" + TextUtils.urlEncode(root.color.toString()) + "/1000"
                  : "image://icon/" + (root.filled ? "f" : "s") + "/" + TextUtils.urlEncode(root.color.toString()) + "/" + root.name
        sourceSize.width: Math.max(1, root.scaledSize)
        sourceSize.height: Math.max(1, root.scaledSize)
        smooth: true
        cache: true
    }
}
