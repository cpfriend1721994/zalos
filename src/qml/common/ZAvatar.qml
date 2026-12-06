pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Item {
    id: root
    readonly property int scaledSize: Theme.dp(root.size)
    width: root.scaledSize
    height: root.scaledSize
    implicitWidth: root.scaledSize
    implicitHeight: root.scaledSize

    property string avatarUrl: ""
    property string name: ""
    property int size: 40
    property bool isOnline: false
    property int memberCount: 0
    property bool isGroup: memberCount > 0
    property bool isVerified: false
    property bool showStatusDot: false
    property list<var> memberAvatars: []

    readonly property bool hasImage: avatarImage.status === Image.Ready
    readonly property bool imagePending: root.avatarUrl.length > 0 && avatarImage.status === Image.Loading
    readonly property bool isMyDocs: !root.isGroup && root.name === "My Documents"
    readonly property bool showVerifiedBadge: (root.isVerified || root.isMyDocs) && !root.isGroup
    readonly property color placeholderColor: ThemeManager.cardBackgroundColor
    readonly property int memberAvatarCount: root.memberAvatars.length
    readonly property bool composite: root.isGroup && root.avatarUrl.length === 0 && root.memberAvatarCount > 0
    readonly property int shownMembers: root.memberCount > 4 ? 3 : Math.min(4, root.memberAvatarCount)
    readonly property bool countCell: root.memberCount > 4

    readonly property list<color> paletteColors: ["#0284C7", "#059669", "#EA580C", "#DC2626", "#7C3AED", "#2563EB", "#0D9488"]

    function paletteColor(key: string): color {
        return key.length > 0 ? root.paletteColors[TextUtils.paletteIndex(key)] : ThemeManager.inputFillHoverColor;
    }

    function initials(text: string): string {
        const trimmed = TextUtils.trimmed(text);
        const n = trimmed.length;
        let first = "";
        let lead = "";
        let words = 0;
        let inWord = false;
        for (let i = 0; i < n; i++) {
            const c = TextUtils.substring(trimmed, i, i + 1);
            if (TextUtils.isBlank(c)) {
                inWord = false;
            } else if (!inWord) {
                inWord = true;
                words++;
                if (words === 1) first = c;
                lead = c;
            }
        }
        if (words === 0) return "";
        if (words === 1) return TextUtils.upper(first);
        return TextUtils.upper(first + lead);
    }

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        visible: !root.hasImage && !root.composite
        color: root.imagePending ? root.placeholderColor : (root.isMyDocs ? Theme.zaloBlue : root.paletteColor(root.name || ""))

        Text {
            textFormat: Text.PlainText
            anchors.centerIn: parent
            visible: !root.imagePending && !root.isGroup && !root.isMyDocs && text.length > 0
            text: root.initials(root.name)
            font.family: Theme.fontFamily
            font.weight: Font.DemiBold
            font.pixelSize: Math.max(9, Math.floor(root.scaledSize * (text.length > 1 ? 0.36 : 0.42)))
            color: "#FFFFFF"
        }

        ZIcon {
            anchors.centerIn: parent
            visible: !root.imagePending && (root.isGroup || root.isMyDocs || root.initials(root.name).length === 0)
            name: root.isMyDocs ? "my_docs" : (root.isGroup ? "contacts" : "user")
            scaleWithUi: false
            size: Math.max(12, Math.floor(root.scaledSize * 0.5))
            color: "#FFFFFF"
        }
    }

    Image {
        id: avatarImage
        anchors.fill: parent
        asynchronous: true
        cache: true
        smooth: true
        mipmap: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: root.scaledSize
        sourceSize.height: root.scaledSize
        source: root.avatarUrl.length > 0 ? "image://avatar/" + TextUtils.urlEncode(root.avatarUrl) : ""
        visible: root.hasImage
        opacity: root.hasImage ? 1.0 : 0.0
        Behavior on opacity { NumberAnimation { duration: 150 } }
    }

    Image {
        id: statusDot
        objectName: "statusDot"
        visible: root.showStatusDot && root.isOnline && !root.isGroup && !root.showVerifiedBadge
        width: Math.max(Theme.dp(11), Math.round(root.scaledSize * 0.35))
        height: width
        readonly property int innerRatio: Math.round((Math.max(Theme.dp(6), width - (root.scaledSize >= Theme.dp(40) ? Theme.dp(4) : Theme.dp(3))) / width) * 1000)
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.bottomMargin: -Math.round(width * 0.15)
        anchors.rightMargin: -Math.round(width * 0.15)
        source: visible
                ? "image://icon/dot/" + TextUtils.urlEncode(ThemeManager.surfaceColor.toString())
                  + "/" + TextUtils.urlEncode(Theme.onlineGreen.toString()) + "/" + innerRatio
                : ""
        sourceSize.width: width
        sourceSize.height: height
        smooth: true
        mipmap: true
        cache: true
    }

    Item {
        id: verifiedBadgeBox
        visible: root.showVerifiedBadge
        width: Math.max(Theme.dp(14), Math.round(root.scaledSize * 0.36))
        height: width
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.bottomMargin: -Math.round(width * 0.12)
        anchors.rightMargin: -Math.round(width * 0.12)

        ZIcon {
            anchors.centerIn: parent
            name: "dot"
            scaleWithUi: false
            size: verifiedBadgeBox.width
            color: ThemeManager.surfaceColor
        }

        ZIcon {
            anchors.centerIn: parent
            name: "verified_badge"
            scaleWithUi: false
            size: Math.max(12, verifiedBadgeBox.width - 2)
            color: "#F59300"
        }

        ZIcon {
            anchors.centerIn: parent
            name: "verified_check"
            scaleWithUi: false
            size: Math.max(10, Math.round((verifiedBadgeBox.width - 2) * 0.78))
            color: "#FFFFFF"
        }
    }

    Item {
        id: compositeBox
        anchors.fill: parent
        visible: root.composite
        readonly property int cells: root.shownMembers + (root.countCell ? 1 : 0)
        readonly property int cell: cells <= 2 ? Math.round(root.scaledSize * 0.62) : Math.round(root.scaledSize * 0.54)
        function cellX(i: int): real {
            if (cells <= 2) return i === 0 ? 0 : root.scaledSize - cell;
            if (cells === 3) return i === 0 ? (root.scaledSize - cell) / 2 : (i === 1 ? 0 : root.scaledSize - cell);
            return i % 2 === 0 ? 0 : root.scaledSize - cell;
        }
        function cellY(i: int): real {
            if (cells <= 2) return i === 0 ? 0 : root.scaledSize - cell;
            if (cells === 3) return i === 0 ? 0 : root.scaledSize - cell;
            return i < 2 ? 0 : root.scaledSize - cell;
        }

        Repeater {
            model: root.composite ? TextUtils.sliceList(root.memberAvatars, 0, root.shownMembers) : 0
            delegate: Rectangle {
                id: memberCell
                required property var modelData
                required property int index
                x: compositeBox.cellX(memberCell.index)
                y: compositeBox.cellY(memberCell.index)
                width: compositeBox.cell
                height: compositeBox.cell
                readonly property bool unnamed: (memberCell.modelData.name || "").length === 0
                readonly property bool pending: memberImage.status === Image.Loading
                radius: width / 2
                color: memberCell.pending ? root.placeholderColor
                       : memberCell.unnamed ? (ThemeManager.isDarkMode ? "#4A5361" : "#B8C1CC")
                                            : root.paletteColor(memberCell.modelData.name)
                border.color: ThemeManager.surfaceColor
                border.width: 1
                ZIcon {
                    anchors.centerIn: parent
                    visible: memberCell.unnamed && memberImage.status !== Image.Ready && !memberCell.pending
                    name: "user"
                    scaleWithUi: false
                    size: Math.max(8, Math.floor(compositeBox.cell * 0.6))
                    color: "#FFFFFF"
                }
                Text {
                    textFormat: Text.PlainText
                    anchors.centerIn: parent
                    visible: !memberCell.unnamed && memberImage.status !== Image.Ready && !memberCell.pending
                    text: root.initials(memberCell.modelData.name).charAt(0)
                    font.family: Theme.fontFamily
                    font.weight: Font.DemiBold
                    font.pixelSize: Math.max(7, Math.floor(compositeBox.cell * 0.45))
                    color: "#FFFFFF"
                }
                Image {
                    id: memberImage
                    anchors.fill: parent
                    anchors.margins: 1
                    asynchronous: true
                    cache: true
                    smooth: true
                    mipmap: true
                    sourceSize.width: compositeBox.cell
                    sourceSize.height: compositeBox.cell
                    source: (memberCell.modelData.avatar || "").length > 0
                            ? "image://avatar/" + TextUtils.urlEncode(memberCell.modelData.avatar) : ""
                    visible: status === Image.Ready
                }
            }
        }
        Rectangle {
            visible: root.countCell
            x: compositeBox.cellX(3)
            y: compositeBox.cellY(3)
            width: compositeBox.cell
            height: compositeBox.cell
            radius: width / 2
            color: ThemeManager.cardBackgroundColor
            border.color: ThemeManager.surfaceColor
            border.width: 1
            Text {
                textFormat: Text.PlainText
                anchors.centerIn: parent
                text: root.memberCount > 99 ? "99+" : root.memberCount
                font.family: Theme.fontFamily
                font.pixelSize: Math.max(7, Math.floor(compositeBox.cell * (root.memberCount > 99 ? 0.32 : 0.42)))
                color: ThemeManager.secondaryTextColor
            }
        }
    }
}
