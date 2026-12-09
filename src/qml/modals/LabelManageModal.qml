pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    anchors.fill: parent
    property int editingId: 0
    property string newColor: ZaloClient.labels.palette[0]
    property string editColor: ""
    property string error: ""
    property int deleteId: 0
    property string deleteName: ""

    function close(): void { ZaloClient.labels.manageOpen = false; }

    function addLabel(): void {
        root.error = ZaloClient.labels.create(newName.text, root.newColor);
        if (root.error.length === 0) newName.text = "";
    }

    function saveEdit(text: string): void {
        root.error = ZaloClient.labels.edit(root.editingId, text, root.editColor);
        if (root.error.length === 0) root.editingId = 0;
    }

    ZModalScrim {
        onDismissed: root.close()
    }

    component Swatches: Row {
        id: swatches
        property string selected: ""
        signal picked(string color)
        spacing: 6
        Repeater {
            model: ZaloClient.labels.palette
            Rectangle {
                id: swatch
                required property string modelData
                width: Theme.dp(22)
                height: Theme.dp(22)
                radius: width / 2
                color: modelData
                border.color: swatches.selected === modelData ? ThemeManager.textColor : "transparent"
                border.width: 2
                ZIcon {
                    anchors.centerIn: parent
                    visible: swatches.selected === swatch.modelData
                    name: "check"
                    size: 12
                    color: "#FFFFFF"
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: swatches.picked(swatch.modelData)
                }
            }
        }
    }

    component IconAction: ZIconButton {
        id: action
        property string icon: ""
        property string tip: ""
        property bool danger: false
        signal triggered()
        width: Theme.dp(26)
        height: Theme.dp(26)
        iconName: action.icon
        iconSize: 15
        iconColor: action.danger ? Theme.badgeRed : ThemeManager.iconColor
        tooltip: action.tip
        onClicked: action.triggered()
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(root.width - Theme.dp(32), Theme.dp(460))
        height: Math.min(root.height - Theme.dp(40), Theme.dp(600))
        radius: Theme.dp(12)
        color: ThemeManager.surfaceColor
        border.color: ThemeManager.borderColor
        border.width: 1
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.dp(20)
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZIcon { name: "edit"; size: 20; color: Theme.zaloBlue }
                Text {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    text: I18n.t("Quản lý thẻ phân loại", "Manage labels")
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    color: ThemeManager.textColor
                }
                IconAction { icon: "close"; tip: I18n.t("Đóng", "Close"); onTriggered: root.close() }
            }

            Text {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: I18n.t("Gắn thẻ phân loại cho hội thoại bằng chuột phải trong danh sách tin nhắn. Thẻ phân loại được đồng bộ với Zalo trên các thiết bị khác.",
                             "Assign labels to conversations by right-clicking them in the chat list. Labels sync with Zalo on your other devices.")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: ThemeManager.secondaryTextColor
            }

            ZEmptyState {
                Layout.fillWidth: true
                visible: !ZaloClient.labels.loaded || ZaloClient.labelRows.count === 0
                busy: !ZaloClient.labels.loaded && ZaloClient.isLoggedIn
                iconName: "label"
                title: !ZaloClient.labels.loaded
                       ? (ZaloClient.isLoggedIn ? I18n.t("Đang tải thẻ phân loại…", "Loading labels…")
                                                : I18n.t("Cần kết nối tới Zalo", "Connect to Zalo first"))
                       : I18n.t("Chưa có thẻ phân loại nào", "No labels yet")
                subtitle: ZaloClient.labels.loaded
                          ? I18n.t("Thêm thẻ phân loại để sắp xếp các cuộc trò chuyện.", "Add a label to organize your conversations.")
                          : ""
            }

            ListView {
                id: list
                T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 2
                model: ZaloClient.labelRows.rows
                delegate: Rectangle {
                    id: labelRow
                    required property LabelView modelData
                    required property int index
                    readonly property int labelRowId: labelRow.modelData.id
                    readonly property string labelRowColor: labelRow.modelData.color
                    readonly property string labelRowText: labelRow.modelData.text
                    readonly property int labelRowCount: labelRow.modelData.count
                    readonly property bool editing: root.editingId === labelRow.labelRowId
                    width: list.width
                    height: editing ? editCol.implicitHeight + Theme.dp(16) : Theme.dp(44)
                    radius: Theme.radiusMedium
                    color: rowHover.hovered || editing ? ThemeManager.hoverColor : ThemeManager.hoverClearColor
                    HoverHandler { id: rowHover }

                    RowLayout {
                        visible: !labelRow.editing
                        anchors.fill: parent
                        anchors.leftMargin: Theme.dp(10)
                        anchors.rightMargin: Theme.dp(6)
                        spacing: Theme.dp(10)
                        Rectangle { Layout.preferredWidth: Theme.dp(14); Layout.preferredHeight: Theme.dp(14); radius: width / 2; color: labelRow.labelRowColor }
                        Text {
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            text: labelRow.labelRowText
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            color: ThemeManager.textColor
                        }
                        Text {
                            text: I18n.t("%1 hội thoại", "%1 chats").arg(labelRow.labelRowCount)
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: ThemeManager.secondaryTextColor
                        }
                        IconAction {
                            icon: "arrow_up"
                            tip: I18n.t("Lên", "Up")
                            enabled: labelRow.index > 0 && !ZaloClient.labels.busy
                            onTriggered: ZaloClient.labels.move(labelRow.labelRowId, -1)
                        }
                        IconAction {
                            icon: "arrow_down"
                            tip: I18n.t("Xuống", "Down")
                            enabled: labelRow.index < ZaloClient.labelRows.count - 1 && !ZaloClient.labels.busy
                            onTriggered: ZaloClient.labels.move(labelRow.labelRowId, 1)
                        }
                        IconAction {
                            icon: "edit"
                            tip: I18n.t("Sửa", "Edit")
                            onTriggered: {
                                root.error = "";
                                root.editColor = labelRow.labelRowColor;
                                root.editingId = labelRow.labelRowId;
                            }
                        }
                        IconAction {
                            icon: "trash"
                            danger: true
                            tip: I18n.t("Xóa", "Delete")
                            onTriggered: {
                                root.deleteId = labelRow.labelRowId;
                                root.deleteName = labelRow.labelRowText;
                                deleteDialog.open();
                            }
                        }
                    }

                    ColumnLayout {
                        id: editCol
                        visible: labelRow.editing
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 8
                        ZTextField {
                            id: editName
                            Layout.fillWidth: true
                            text: labelRow.labelRowText
                            maximumLength: ZaloClient.labels.maxNameLength
                            onAccepted: root.saveEdit(text)
                            onVisibleChanged: if (visible) { text = labelRow.labelRowText; forceActiveFocus(); }
                        }
                        Swatches {
                            selected: root.editColor
                            onPicked: (c) => root.editColor = c
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Item { Layout.fillWidth: true }
                            ZButton {
                                variant: "secondary"
                                text: I18n.t("Hủy", "Cancel")
                                onClicked: { root.editingId = 0; root.error = ""; }
                            }
                            ZButton {
                                text: I18n.t("Lưu", "Save")
                                enabled: !ZaloClient.labels.busy
                                onClicked: root.saveEdit(editName.text)
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: ThemeManager.dividerColor }

            Text {
                text: I18n.t("Thêm thẻ phân loại", "Add label")
                      + " (" + ZaloClient.labelRows.count + "/" + ZaloClient.labels.maxLabels + ")"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: ThemeManager.textColor
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ZTextField {
                    id: newName
                    Layout.fillWidth: true
                    placeholderText: I18n.t("Tên thẻ phân loại", "Label name")
                    maximumLength: ZaloClient.labels.maxNameLength
                    enabled: ZaloClient.labels.loaded && ZaloClient.labelRows.count < ZaloClient.labels.maxLabels
                    onAccepted: root.addLabel()
                }
                ZButton {
                    text: I18n.t("Thêm", "Add")
                    enabled: newName.enabled && !TextUtils.isBlank(newName.text) && !ZaloClient.labels.busy
                    onClicked: root.addLabel()
                }
            }
            Swatches {
                selected: root.newColor
                onPicked: (c) => root.newColor = c
            }
            Text {
                textFormat: Text.PlainText
                visible: root.error.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: root.error
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSmall
                color: Theme.badgeRed
            }
        }
    }

    ZConfirmDialog {
        id: deleteDialog
        maxWidth: 340
        danger: true
        title: I18n.t("Xóa thẻ phân loại?", "Delete label?")
        okText: I18n.t("Xóa", "Delete")
        Text {
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Thẻ “%1” sẽ bị gỡ khỏi mọi hội thoại trên tất cả thiết bị.",
                         "“%1” is removed from every conversation on all devices.").arg(root.deleteName)
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
        }
        onAccepted: ZaloClient.labels.remove(root.deleteId)
    }
}
