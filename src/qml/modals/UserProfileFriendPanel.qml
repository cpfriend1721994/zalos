pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: panel
    required property FriendCard card
    spacing: Theme.dp8

    ZText {
        text: I18n.t("Bạn và người này", "You and this person")
        font.weight: Font.DemiBold
    }

    FactRowItem {
        id: factRow
        objectName: "friendFacts"
        Layout.fillWidth: true
        visible: factRow.implicitHeight > 0
        facts: panel.card.facts
    }

    ZCaption {
        Layout.fillWidth: true
        visible: panel.card.factsHint !== ""
        wrapMode: Text.Wrap
        text: panel.card.factsHint
    }

    RowLayout {
        id: photoRow
        spacing: Theme.dp4
        Repeater {
            model: panel.card.photos
            delegate: InfoMediaCell {
                objectName: "friendPhoto"
                Layout.preferredWidth: (panel.width - 4 * photoRow.spacing) / 5
                Layout.preferredHeight: width
                radius: 4
                color: ThemeManager.controlFillColor
                onOpened: function(msgId: string): void { panel.card.openPhoto(msgId); }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp4
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Nhắc hỏi thăm", "Keep in touch")
        }
        ZComboBox {
            objectName: "friendReminder"
            model: panel.card.paces
            currentIndex: panel.card.pace
            onActivated: function(index: int): void { panel.card.choosePace(index); }
        }
    }

    ZCaption {
        objectName: "friendReminderHint"
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: panel.card.reminderHint
    }

    ZText {
        Layout.topMargin: Theme.dp4
        text: I18n.t("Ghi chú riêng", "Private note")
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Math.max(Theme.dp(64), noteField.implicitHeight + 2 * Theme.dp10)
        radius: Theme.radiusSmall
        color: ThemeManager.inputFillColor
        border.width: 1
        border.color: noteField.activeFocus ? Theme.zaloBlue : ThemeManager.borderColor

        ZTextArea {
            id: noteField
            objectName: "friendNote"
            anchors.fill: parent
            anchors.margins: Theme.dp10
            textFormat: TextEdit.PlainText
            placeholderText: I18n.t("Sở thích, size áo, tên con…", "Likes, shirt size, kids' names…")
            Component.onCompleted: panel.card.editNoteIn(noteField.textDocument)
        }
    }

    ZCaption {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: I18n.t("Chỉ lưu trên máy này, người kia không thấy.", "Saved only on this computer. They can't see it.")
    }
}
