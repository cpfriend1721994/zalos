pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import QtQuick.Layouts
import Zalos

Item {
    id: root
    objectName: "shortcutsDialog"
    anchors.fill: parent

    signal closeRequested()

    property real rowWidthMax: 0
    readonly property real columnGap: Theme.dp(24)
    readonly property real requiredColumnWidth: root.rowWidthMax + Theme.dp(24)
    readonly property real availableWidth: root.width - Theme.dp(32) - Theme.dp(40)
    readonly property int columnCount: root.requiredColumnWidth * 3 + root.columnGap * 2 <= root.availableWidth ? 3
                                       : (root.requiredColumnWidth * 2 + root.columnGap <= root.availableWidth ? 2 : 1)

    function noteRowWidth(w: real): void {
        if (w > root.rowWidthMax) root.rowWidthMax = w;
    }
    readonly property int groupsPerColumn: Math.max(1, Math.ceil(shortcutLayout.groupCount / root.columnCount))

    ShortcutLayout {
        id: shortcutLayout
        shortcuts: ZaloClient.shortcuts
    }

    ZModalScrim {
        onDismissed: root.closeRequested()
    }

    component KeyChip: Rectangle {
        id: chip
        property string label: ""
        implicitWidth: Math.max(Theme.dp(24), chipText.implicitWidth + Theme.dp(12))
        implicitHeight: Theme.dp(24)
        radius: Theme.dp(5)
        color: ThemeManager.inputFillColor
        border.color: ThemeManager.borderColor
        border.width: 1

        ZText {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }

    component KeyCombo: Row {
        id: combo
        property string keysText: ""
        spacing: 3

        Repeater {
            model: shortcutLayout.chipsFor(combo.keysText)
            delegate: KeyChip {
                required property string modelData
                label: modelData
            }
        }
    }

    component ShortcutRow: RowLayout {
        id: shortcutRow
        property string label: ""
        property list<string> combos: []
        spacing: 12
        onImplicitWidthChanged: if (shortcutRow.combos.length > 0) root.noteRowWidth(shortcutRow.implicitWidth)
        Component.onCompleted: if (shortcutRow.combos.length > 0) root.noteRowWidth(shortcutRow.implicitWidth)

        ZText {
            Layout.fillWidth: true
            text: shortcutRow.label
            elide: Text.ElideRight
        }

        Row {
            spacing: 8

            Repeater {
                model: shortcutRow.combos
                delegate: KeyCombo {
                    required property string modelData
                    keysText: modelData
                }
            }
        }
    }

    component ShortcutGroup: Rectangle {
        id: group
        required property ShortcutGroupView groupData
        visible: group.groupData.hasKeys || group.groupData.key === "interface"
        implicitHeight: content.implicitHeight + Theme.dp(24)
        radius: Theme.radiusMedium
        color: ThemeManager.cardBackgroundColor

        Column {
            id: content
            anchors.fill: parent
            anchors.margins: Theme.dp(12)
            spacing: 6

            ZText {
                text: ZaloClient.shortcuts.groupTitle(group.groupData.key, I18n.currentLanguage === "en")
                font.weight: Font.DemiBold
                color: ThemeManager.secondaryTextColor
            }

            Repeater {
                model: group.groupData.commands
                delegate: ShortcutRow {
                    id: entry
                    required property ShortcutCommandView modelData
                    width: content.width
                    visible: entry.combos.length > 0
                    label: ZaloClient.shortcuts.label(entry.modelData.command, I18n.currentLanguage === "en")
                    combos: entry.modelData.keys
                }
            }

            ShortcutRow {
                width: content.width
                visible: group.groupData.key === "interface"
                label: I18n.t("Phóng to / thu nhỏ giao diện", "Zoom interface in / out")
                combos: [I18n.t("Ctrl+Cuộn chuột", "Ctrl+Scroll")]
            }

            ShortcutRow {
                width: content.width
                visible: group.groupData.key === "interface"
                label: I18n.t("Đóng cửa sổ đang mở", "Close the open dialog")
                combos: ["Esc"]
            }
        }
    }

    ZModalCard {
        id: shortcutsCard
        objectName: "shortcutsDialogCard"
        width: Math.min(root.width - Theme.dp(32),
                        Math.max(Theme.dp(440), root.requiredColumnWidth * root.columnCount + root.columnGap * (root.columnCount - 1) + Theme.dp(40)))
        height: Math.min(root.height - Theme.dp(40),
                         Theme.dp(40) + shortcutsCard.headerImplicitHeight + 12 + noteText.implicitHeight + 12 + columns.implicitHeight)
        title: I18n.t("Phím tắt", "Keyboard shortcuts")
        headerIcon: "keyboard"
        contentMargins: Theme.dp(20)
        closeButtonSize: Theme.dp(32)
        closeIconColor: ThemeManager.textColor
        onCloseRequested: root.closeRequested()

        ZText {
            id: noteText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: I18n.t("Có thể đổi phím tắt trong tệp shortcuts-custom.json ở thư mục cấu hình Zalos",
                         "Shortcuts can be changed in shortcuts-custom.json in the Zalos config folder")
            font.pixelSize: Theme.fontSmall
            color: ThemeManager.secondaryTextColor
        }

        Flickable {
            id: shortcutsFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: width
            contentHeight: columns.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            T.ScrollBar.vertical: ZScrollBar { width: 6 }

            Row {
                id: columns
                width: shortcutsFlick.width
                spacing: root.columnGap

                readonly property real columnWidth: Math.floor((columns.width - columns.spacing * (root.columnCount - 1)) / root.columnCount)

                Repeater {
                    model: 3

                    Column {
                        id: shortcutColumn
                        required property int index
                        visible: shortcutColumn.index < root.columnCount
                        width: columns.columnWidth
                        spacing: Theme.dp(16)

                        Repeater {
                            model: shortcutColumn.visible
                                   ? Math.max(0, Math.min(root.groupsPerColumn, shortcutLayout.groupCount - shortcutColumn.index * root.groupsPerColumn))
                                   : 0
                            delegate: ShortcutGroup {
                                required property int index
                                groupData: shortcutLayout.groupAt(shortcutColumn.index * root.groupsPerColumn + index)
                                width: shortcutColumn.width
                            }
                        }
                    }
                }
            }
        }
    }
}
