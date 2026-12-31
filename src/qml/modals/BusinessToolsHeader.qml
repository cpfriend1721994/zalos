pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

RowLayout {
    id: toolsHeader
    property alias title: titleText.text
    signal refreshRequested()
    Layout.fillWidth: true
    spacing: Theme.dp6
    ZText {
        id: titleText
        Layout.fillWidth: true
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }
    ZButton {
        variant: "secondary"
        text: I18n.t("Làm mới", "Refresh")
        enabled: !ZaloClient.business.loading
        onClicked: toolsHeader.refreshRequested()
    }
}
