pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Rectangle {
    id: picker
    objectName: "callScreenPicker"
    required property bool open
    required property string selectedScreenId
    signal screenSelected(string sourceId)
    implicitHeight: pickerHeader.implicitHeight + pickerGrid.implicitHeight + pickerFooter.implicitHeight + 68
    radius: 14
    color: "#F2151A22"
    border.color: "#45FFFFFF"
    border.width: 1
    clip: true

    MouseArea {
        anchors.fill: picker
    }

    ColumnLayout {
        anchors.fill: picker
        anchors.margins: 18
        spacing: 14

        RowLayout {
            id: pickerHeader
            Layout.fillWidth: true
            spacing: 8

            ZText {
                Layout.fillWidth: true
                text: I18n.t("Chọn màn hình để chia sẻ", "Choose a screen to share")
                color: "#FFFFFF"
                font.pixelSize: Theme.fontTitle
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Rectangle {
                id: pickerClose
                width: Theme.dp(30)
                height: Theme.dp(30)
                radius: width / 2
                color: pickerCloseMouse.containsMouse ? "#28FFFFFF" : "#14FFFFFF"
                ZIcon {
                    anchors.centerIn: pickerClose
                    name: "close"
                    size: 16
                    color: "#FFFFFF"
                }
                MouseArea {
                    id: pickerCloseMouse
                    anchors.fill: pickerClose
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: ZaloClient.calls.closeScreenPicker()
                }
            }
        }

        Flickable {
            id: pickerFlick
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: pickerGrid.implicitHeight
            clip: true

            Grid {
                id: pickerGrid
                width: pickerFlick.width
                columns: picker.width >= 480 ? 2 : 1
                spacing: 12

                Repeater {
                    model: picker.open ? ZaloClient.calls.screenSources : 0
                    delegate: Rectangle {
                        id: srcCard
                        required property CallScreenSourceView modelData
                        readonly property string sourceId: srcCard.modelData.sourceId
                        readonly property bool isSelected: picker.selectedScreenId === sourceId
                        readonly property string previewUrl: srcCard.modelData.preview
                        readonly property bool isAll: srcCard.modelData.isAll
                        readonly property int screenIdx: srcCard.modelData.index + 1
                        readonly property int screenCount: srcCard.modelData.screenCount
                        readonly property int w: srcCard.modelData.width
                        readonly property int h: srcCard.modelData.height
                        readonly property string monName: srcCard.modelData.name
                        objectName: "screenSourceCard_" + sourceId
                        width: pickerGrid.columns > 1 ? Math.floor((pickerGrid.width - pickerGrid.spacing) / pickerGrid.columns) : pickerGrid.width
                        height: Math.round(width * 0.56) + 54
                        radius: 10
                        color: srcMouse.containsMouse ? "#24FFFFFF" : "#14FFFFFF"
                        border.width: isSelected ? 2 : 1
                        border.color: isSelected ? "#0068FF" : "#30FFFFFF"

                        ColumnLayout {
                            anchors.fill: srcCard
                            anchors.margins: 8
                            spacing: 6

                            Rectangle {
                                id: srcThumb
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 6
                                color: "#0C0F14"
                                clip: true

                                Image {
                                    anchors.fill: srcThumb
                                    source: srcCard.previewUrl
                                    fillMode: Image.PreserveAspectFit
                                    cache: false
                                    asynchronous: true
                                    sourceSize.width: 480
                                    visible: srcCard.previewUrl !== ""
                                }

                                ZIcon {
                                    anchors.centerIn: srcThumb
                                    name: "screen_share"
                                    size: 32
                                    color: "#8EA4C2"
                                    visible: srcCard.previewUrl === ""
                                }

                                Rectangle {
                                    id: srcCheck
                                    visible: srcCard.isSelected
                                    anchors.top: srcThumb.top
                                    anchors.right: srcThumb.right
                                    anchors.margins: Theme.dp(6)
                                    width: Theme.dp(22)
                                    height: Theme.dp(22)
                                    radius: width / 2
                                    color: "#0068FF"
                                    ZIcon {
                                        anchors.centerIn: srcCheck
                                        name: "check"
                                        size: 14
                                        color: "#FFFFFF"
                                    }
                                }
                            }

                            ZText {
                                Layout.fillWidth: true
                                text: srcCard.isAll
                                      ? I18n.t("Tất cả màn hình", "All monitors")
                                      : (srcCard.modelData.isPrimary
                                         ? I18n.t("Màn hình %1 (Chính)", "Monitor %1 (Primary)").arg(srcCard.screenIdx)
                                         : I18n.t("Màn hình %1", "Monitor %1").arg(srcCard.screenIdx))
                                color: "#FFFFFF"
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            ZText {
                                Layout.fillWidth: true
                                text: srcCard.isAll
                                      ? I18n.t("%1×%2 · %3 màn hình", "%1×%2 · %3 monitors").arg(srcCard.w).arg(srcCard.h).arg(srcCard.screenCount)
                                      : (srcCard.monName !== ""
                                         ? (srcCard.monName + " · " + srcCard.w + "×" + srcCard.h)
                                         : (srcCard.w + "×" + srcCard.h))
                                color: "#9DB2CE"
                                font.pixelSize: Theme.fontCaption
                                elide: Text.ElideRight
                            }
                        }

                        MouseArea {
                            id: srcMouse
                            anchors.fill: srcCard
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: picker.screenSelected(srcCard.sourceId)
                            onDoubleClicked: ZaloClient.calls.startScreenShareTarget(srcCard.sourceId)
                        }
                    }
                }
            }
        }

        RowLayout {
            id: pickerFooter
            Layout.fillWidth: true
            spacing: 10

            Item { Layout.fillWidth: true }

            ZButton {
                variant: "secondary"
                text: I18n.t("Hủy", "Cancel")
                onClicked: ZaloClient.calls.closeScreenPicker()
            }

            ZButton {
                objectName: "callScreenPickerShareBtn"
                variant: "primary"
                enabled: picker.selectedScreenId !== ""
                text: I18n.t("Chia sẻ", "Share")
                onClicked: if (picker.selectedScreenId !== "") ZaloClient.calls.startScreenShareTarget(picker.selectedScreenId)
            }
        }
    }
}
