pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Zalos

ColumnLayout {
    id: infoRows
    Layout.fillWidth: true
    spacing: 12
    property bool editing: false
    property int genderValue: 0
    readonly property alias birthdayText: birthdayField.text

    function syncDrafts(force: bool): void {
        infoRows.genderValue = ZaloClient.profileGender;
        if (force || !birthdayField.activeFocus) birthdayField.text = ZaloClient.profileDob;
    }

    component GenderOption: Rectangle {
        id: genderOption
        property int optionValue: 0
        property string optionLabel: ""
        readonly property bool selected: infoRows.genderValue === genderOption.optionValue

        Layout.fillWidth: true
        Layout.preferredHeight: Theme.dp(34)
        radius: Theme.radiusSmall
        color: genderOption.selected ? Theme.zaloBlueLight : ThemeManager.inputFillColor
        border.color: genderOption.selected ? Theme.zaloBlue : ThemeManager.controlBorderColor
        border.width: 1

        ZText {
            anchors.centerIn: parent
            text: genderOption.optionLabel
            font.weight: genderOption.selected ? Font.DemiBold : Font.Normal
            color: genderOption.selected ? Theme.zaloBlueTonalText : ThemeManager.textColor
        }

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: infoRows.genderValue = genderOption.optionValue
        }
    }

    ZText {
        text: I18n.t("Thông tin cá nhân", "Personal Information")
        font.weight: Font.DemiBold
    }

    RowLayout {
        id: profileLoadingRow
        visible: ZaloClient.profileLoading
        Layout.fillWidth: true
        Layout.topMargin: Theme.dp(6)
        Layout.bottomMargin: Theme.dp(6)
        spacing: Theme.dp(8)
        ZBusyIndicator {
            width: Theme.dp(18)
            height: Theme.dp(18)
            running: profileLoadingRow.visible
        }
        ZText {
            Layout.fillWidth: true
            text: I18n.t("Đang tải thông tin cá nhân…", "Loading profile details…")
            color: ThemeManager.secondaryTextColor
        }
    }

    RowLayout {
        objectName: "profileZaloNameRow"
        visible: !ZaloClient.profileLoading && ZaloClient.profileZaloName !== ""
                 && ZaloClient.profileZaloName !== ZaloClient.profileDisplayName
        Layout.fillWidth: true
        spacing: 10

        ZIcon { name: "contact_card"; size: 16; color: ThemeManager.secondaryTextColor }

        ZText {
            text: I18n.t("Tên Zalo", "Zalo name")
            color: ThemeManager.secondaryTextColor
            Layout.preferredWidth: Theme.dp(80)
        }

        TextEdit {
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: ZaloClient.profileZaloName
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            wrapMode: TextEdit.Wrap
        }
    }

    RowLayout {
        visible: !ZaloClient.profileLoading
        Layout.fillWidth: true
        spacing: 10

        ZIcon { name: "phone"; size: 16; color: ThemeManager.secondaryTextColor }

        ZText {
            text: I18n.t("Điện thoại", "Phone")
            color: ThemeManager.secondaryTextColor
            Layout.preferredWidth: Theme.dp(80)
        }

        TextEdit {
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: ZaloClient.profilePhone !== ""
                  ? ZaloClient.social.formatPhone(ZaloClient.profilePhone)
                  : I18n.t("Không công khai", "Private")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            wrapMode: TextEdit.Wrap
        }

        Item {
            visible: ZaloClient.profilePhone !== ""
            Layout.preferredWidth: Theme.dp(24)
            Layout.preferredHeight: Theme.dp(24)

            ZIcon {
                anchors.centerIn: parent
                name: "copy"
                size: 14
                color: ThemeManager.secondaryTextColor
            }

            MouseArea {
                id: profilePhoneCopyMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    ZaloClient.copyText(ZaloClient.profilePhone);
                    ZaloClient.showNotice(I18n.t("Đã sao chép số điện thoại", "Phone number copied"));
                }
            }

            ZTip {
                shown: profilePhoneCopyMouse.containsMouse
                openDelay: 400
                text: I18n.t("Sao chép số điện thoại", "Copy phone number")
            }
        }
    }

    RowLayout {
        visible: !ZaloClient.profileLoading
        Layout.fillWidth: true
        spacing: 10

        ZIcon { name: "user"; size: 16; color: ThemeManager.secondaryTextColor }

        ZText {
            text: I18n.t("Giới tính", "Gender")
            color: ThemeManager.secondaryTextColor
            Layout.preferredWidth: Theme.dp(80)
        }

        TextEdit {
            visible: !infoRows.editing
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: ZaloClient.profileGender === 1
                  ? I18n.t("Nữ", "Female")
                  : I18n.t("Nam", "Male")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            wrapMode: TextEdit.Wrap
        }

        RowLayout {
            visible: infoRows.editing
            Layout.fillWidth: true
            spacing: Theme.dp(8)

            GenderOption {
                optionValue: 0
                optionLabel: I18n.t("Nam", "Male")
            }

            GenderOption {
                optionValue: 1
                optionLabel: I18n.t("Nữ", "Female")
            }
        }
    }

    RowLayout {
        visible: !ZaloClient.profileLoading
        Layout.fillWidth: true
        spacing: 10

        ZIcon { name: "cake"; size: 16; color: ThemeManager.secondaryTextColor }

        ZText {
            text: I18n.t("Ngày sinh", "Birthday")
            color: ThemeManager.secondaryTextColor
            Layout.preferredWidth: Theme.dp(80)
        }

        TextEdit {
            visible: !infoRows.editing
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: ZaloClient.profileDob !== ""
                  ? ZaloClient.profileDob
                  : I18n.t("Chưa cập nhật", "Not updated")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            wrapMode: TextEdit.Wrap
        }

        ZTextField {
            id: birthdayField
            visible: infoRows.editing
            Layout.fillWidth: true
            placeholderText: "dd/MM/yyyy"
        }
    }
}
