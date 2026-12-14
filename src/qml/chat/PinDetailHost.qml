import QtQuick
import Zalos

PopupHost {
    property string topicId: ""
    readonly property var detail: topicId !== "" ? ZaloClient.pins.detail(topicId) : ({})
}
