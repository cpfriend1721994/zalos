pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

Rectangle {
    id: root
    objectName: "kikiView"
    color: ThemeManager.chatBackgroundColor

    readonly property bool available: ZaloClient.kikiAvailable
    readonly property string kikiState: ZaloClient.kikiState
    readonly property bool loading: root.kikiState === "loading"
    readonly property bool offline: root.kikiState === "offline"
    readonly property bool failed: root.kikiState === "error"
    readonly property bool retryable: root.offline || root.failed
    readonly property ListModel previewRows: ListModel {
        ListElement { mine: false; w: 0.56; h: 44 }
        ListElement { mine: true; w: 0.38; h: 36 }
        ListElement { mine: false; w: 0.7; h: 64 }
        ListElement { mine: true; w: 0.46; h: 36 }
        ListElement { mine: false; w: 0.42; h: 44 }
    }

    ColumnLayout {
        anchors.fill: root
        spacing: 0

        Rectangle {
            id: header
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.dp(56)
            color: ThemeManager.surfaceColor
            border.color: ThemeManager.borderColor
            border.width: 1

            RowLayout {
                anchors.fill: header
                anchors.leftMargin: Theme.dp(20)
                anchors.rightMargin: Theme.dp(20)
                spacing: Theme.dp(12)

                Rectangle {
                    id: headerBadge
                    Layout.preferredWidth: Theme.dp(36)
                    Layout.preferredHeight: Theme.dp(36)
                    radius: headerBadge.width / 2
                    color: ThemeManager.accentTonalColor

                    ZIcon {
                        anchors.centerIn: headerBadge
                        name: "kiki"
                        size: 20
                        color: ThemeManager.accentTonalTextColor
                    }
                }

                ZText {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: I18n.t("Trợ lý Kiki", "Kiki Assistant")
                    elide: Text.ElideRight
                    font.pixelSize: Theme.fontSubtitle
                    font.weight: Font.DemiBold
                }
            }
        }

        Item {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true

            Rectangle {
                id: previewFrame
                objectName: "kikiPreview"
                anchors.centerIn: body
                width: Math.min(body.width - Theme.dp(40), Theme.dp(640))
                height: Math.min(body.height - Theme.dp(40), Theme.dp(460))
                radius: Theme.dp(12)
                color: ThemeManager.surfaceColor
                border.color: ThemeManager.borderColor
                border.width: 1
                clip: true

                Column {
                    id: previewBody
                    anchors.left: previewFrame.left
                    anchors.right: previewFrame.right
                    anchors.top: previewFrame.top
                    anchors.margins: Theme.dp(24)
                    spacing: Theme.dp(14)
                    opacity: 0.5

                    Repeater {
                        model: root.previewRows
                        delegate: Rectangle {
                            id: previewRow
                            required property bool mine
                            required property real w
                            required property int h
                            x: previewRow.mine ? previewBody.width - previewRow.width : 0
                            width: previewBody.width * previewRow.w
                            height: Theme.dp(previewRow.h)
                            radius: Theme.dp(12)
                            color: previewRow.mine ? ThemeManager.accentTonalColor : ThemeManager.inputFillColor
                        }
                    }
                }

                Rectangle {
                    id: previewInput
                    anchors.left: previewFrame.left
                    anchors.right: previewFrame.right
                    anchors.bottom: previewFrame.bottom
                    anchors.margins: Theme.dp(20)
                    height: Theme.dp(44)
                    radius: height / 2
                    color: ThemeManager.inputFillColor
                    opacity: 0.5
                }

                Rectangle {
                    id: statusCard
                    objectName: "kikiStatusCard"
                    anchors.centerIn: previewFrame
                    width: Math.min(previewFrame.width - Theme.dp(40), Theme.dp(380))
                    height: statusColumn.implicitHeight + Theme.dp(40)
                    radius: Theme.dp(12)
                    color: ThemeManager.surfaceAlpha96Color
                    border.color: ThemeManager.borderColor
                    border.width: 1

                    ColumnLayout {
                        id: statusColumn
                        anchors.left: statusCard.left
                        anchors.right: statusCard.right
                        anchors.top: statusCard.top
                        anchors.margins: Theme.dp(20)
                        spacing: Theme.spacingMedium

                        ZEmptyState {
                            objectName: "kikiStatus"
                            Layout.fillWidth: true
                            busy: root.loading
                            iconName: root.offline ? "globe" : (root.failed ? "info" : "kiki")
                            title: root.loading ? I18n.t("Đang khởi động Kiki Assistant...", "Kiki Assistant is starting up...")
                                   : root.offline ? I18n.t("Không có kết nối mạng", "No internet connection")
                                   : root.failed ? I18n.t("Không thể hiển thị Kiki Assistant", "Failed to load Kiki Assistant")
                                   : I18n.t("Trợ lý Kiki", "Kiki Assistant")
                            subtitle: root.loading ? ""
                                      : root.offline ? I18n.t("Không thể kết nối đến máy chủ. Vui lòng kiểm tra lại kết nối của máy tính.",
                                                              "Cannot connect to server. Please check your internet connection.")
                                      : root.failed ? I18n.t("Đã xảy ra lỗi. Vui lòng thử lại hoặc quay lại sau.",
                                                             "Something went wrong. Please try again later.")
                                      : I18n.t("Trợ lý Kiki sẽ mở trong trình duyệt của bạn.",
                                               "Kiki Assistant opens in your web browser.")
                        }

                        ZButton {
                            objectName: "kikiOpenButton"
                            Layout.alignment: Qt.AlignHCenter
                            visible: !root.loading
                            enabled: root.available || root.retryable
                            variant: "primary"
                            iconName: root.retryable ? "refresh" : "open_external"
                            text: root.retryable ? I18n.t("Thử lại", "Try again")
                                                 : I18n.t("Mở Trợ lý Kiki", "Open Kiki Assistant")
                            onClicked: ZaloClient.openKiki()
                        }
                    }
                }
            }
        }
    }
}
