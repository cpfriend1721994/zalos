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
        infoRows.genderValue = ZaloClient.profile.gender;
        if (force || !birthdayField.activeFocus) birthdayField.text = ZaloClient.profile.dob;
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

    component InfoField: RowLayout {
        id: infoField
        required property string icon
        required property string label
        required property string value
        property bool valueVisible: true

        visible: !ZaloClient.profile.loading
        Layout.fillWidth: true
        spacing: 10

        ZIcon { name: infoField.icon; size: 16; color: ThemeManager.secondaryTextColor }

        ZText {
            text: infoField.label
            color: ThemeManager.secondaryTextColor
            Layout.preferredWidth: Theme.dp(80)
        }

        TextEdit {
            visible: infoField.valueVisible
            textFormat: TextEdit.PlainText
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            text: infoField.value
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: ThemeManager.textColor
            selectionColor: ThemeManager.accentColor
            selectedTextColor: ThemeManager.selectionTextColor
            wrapMode: TextEdit.Wrap
        }
    }

    ZText {
        text: I18n.t("Thông tin cá nhân", "Personal Information")
        font.weight: Font.DemiBold
    }

    RowLayout {
        id: profileLoadingRow
        visible: ZaloClient.profile.loading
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

    InfoField {
        objectName: "profileZaloNameRow"
        visible: !ZaloClient.profile.loading && ZaloClient.profile.zaloName !== ""
                 && ZaloClient.profile.zaloName !== ZaloClient.profile.displayName
        icon: "contact_card"
        label: I18n.t("Tên Zalo", "Zalo name")
        value: ZaloClient.profile.zaloName
    }

    InfoField {
        icon: "phone"
        label: I18n.t("Điện thoại", "Phone")
        value: ZaloClient.profile.phone !== ""
               ? ZaloClient.social.formatPhone(ZaloClient.profile.phone)
               : I18n.t("Không công khai", "Private")

        ZIconButton {
            visible: ZaloClient.profile.phone !== ""
            Layout.preferredWidth: Theme.dp(24)
            Layout.preferredHeight: Theme.dp(24)
            iconName: "copy"
            iconSize: 14
            iconColor: ThemeManager.secondaryTextColor
            tooltip: I18n.t("Sao chép số điện thoại", "Copy phone number")
            onClicked: {
                ZaloClient.copyText(ZaloClient.profile.phone);
                ZaloClient.showNotice(I18n.t("Đã sao chép số điện thoại", "Phone number copied"));
            }
        }
    }

    InfoField {
        icon: "user"
        label: I18n.t("Giới tính", "Gender")
        value: ZaloClient.profile.gender === 1 ? I18n.t("Nữ", "Female") : I18n.t("Nam", "Male")
        valueVisible: !infoRows.editing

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

    InfoField {
        icon: "cake"
        label: I18n.t("Ngày sinh", "Birthday")
        value: ZaloClient.profile.dob !== "" ? ZaloClient.profile.dob : I18n.t("Chưa cập nhật", "Not updated")
        valueVisible: !infoRows.editing

        ZTextField {
            id: birthdayField
            visible: infoRows.editing
            Layout.fillWidth: true
            placeholderText: "dd/MM/yyyy"
        }
    }
}
