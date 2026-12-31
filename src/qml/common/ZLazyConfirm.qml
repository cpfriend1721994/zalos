pragma ComponentBehavior: Bound
import QtQuick
import Zalos

LazyPopup {
    id: root
    property string dialogName: ""
    property string title: ""
    property string message: ""
    property string okText: I18n.t("Đồng ý", "OK")
    property bool danger: false
    property real maxWidth: 360
    signal accepted()
    signal rejected()

    destroyOnClose: true
    popup: Component {
        ZConfirmDialog {
            objectName: root.dialogName
            title: root.title
            message: root.message
            okText: root.okText
            danger: root.danger
            maxWidth: root.maxWidth
            onAccepted: root.accepted()
            onRejected: root.rejected()
        }
    }
}
