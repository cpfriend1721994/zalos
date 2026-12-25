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
    property bool showOfflineDot: false
    property list<var> memberAvatars: []
    property string iconName: ""

    AvatarCompositeView {
        id: compositeMembers
    }

    property bool loadSlow: false
    property bool retrying: false
    property bool reloading: false
    property int retryAttempt: 0
    readonly property int retryRevision: ZaloClient.imageRetryRevision

    onRetryRevisionChanged: {
        root.retryAttempt = 0;
        if (root.retrying) root.reload();
    }
    onMemberAvatarsChanged: compositeMembers.assign(root.memberAvatars, root.memberCount)
    onMemberCountChanged: compositeMembers.assign(root.memberAvatars, root.memberCount)
    onAvatarUrlChanged: {
        retryTimer.stop();
        root.retrying = false;
        root.retryAttempt = 0;
        root.loadSlow = false;
        if (root.avatarUrl !== "") slowTimer.restart();
        else slowTimer.stop();
    }
    Component.onCompleted: {
        compositeMembers.assign(root.memberAvatars, root.memberCount);
        if (root.imagePending) slowTimer.restart();
    }

    readonly property bool hasImage: avatarImage.status === Image.Ready
    readonly property bool imagePending: root.avatarUrl !== "" && root.retryAttempt < 2 && (root.retrying || avatarImage.status === Image.Loading || avatarImage.status === Image.Null)
    readonly property bool showFallback: !root.imagePending && !root.hasImage
    readonly property bool fallbackShown: {
        if (root.composite) return false;
        const status = avatarImage.status;
        if (status === Image.Ready) return root.loadSlow && avatarImage.opacity < 1.0;
        const waiting = root.avatarUrl !== "" && root.retryAttempt < 2
                        && (root.retrying || status === Image.Loading || status === Image.Null);
        return !waiting || root.loadSlow;
    }
    readonly property bool isMyDocs: !root.isGroup && root.name === "My Documents"
    readonly property bool unnamed: root.name === "" || TextUtils.isPlaceholderName(root.name)
    readonly property bool showVerifiedBadge: (root.isVerified || root.isMyDocs) && !root.isGroup
    readonly property color placeholderColor: ThemeManager.cardBackgroundColor
    readonly property int memberAvatarCount: compositeMembers.total
    readonly property bool composite: root.isGroup && root.avatarUrl === "" && root.memberAvatarCount > 0
    readonly property int shownMembers: compositeMembers.shownCount
    readonly property bool countCell: root.memberCount > 4

    function paletteColor(key: string): color {
        if (key === "") return ThemeManager.inputFillHoverColor;
        switch (TextUtils.paletteIndex(key)) {
        case 0: return "#0284C7";
        case 1: return "#059669";
        case 2: return "#EA580C";
        case 3: return "#DC2626";
        case 4: return "#7C3AED";
        case 5: return "#2563EB";
        default: return "#0D9488";
        }
    }

    function initials(text: string): string {
        return TextUtils.avatarInitials(text);
    }

    function reload(): void {
        retryTimer.stop();
        root.reloading = true;
        root.reloading = false;
    }

    function scheduleRetry(): void {
        root.retrying = true;
        if (retryTimer.running || root.retryAttempt >= 5) return;
        retryTimer.interval = root.retryAttempt === 0 ? 2000
                              : (root.retryAttempt === 1 ? 5000
                                 : (root.retryAttempt === 2 ? 15000 : 30000));
        retryTimer.start();
    }

    Timer {
        id: slowTimer
        interval: 120
        onTriggered: {
            if (root.imagePending) root.loadSlow = true;
        }
    }

    Timer {
        id: retryTimer
        onTriggered: {
            if (!root.retrying || (!root.composite && avatarImage.status !== Image.Error)) return;
            root.retryAttempt = root.retryAttempt + 1;
            root.reload();
        }
    }

    Loader {
        id: fallbackLoader
        anchors.fill: root
        active: root.fallbackShown
        visible: fallbackLoader.active
        sourceComponent: Rectangle {
            id: fallbackDisc
            radius: fallbackDisc.width / 2
            color: root.showFallback ? (root.isMyDocs ? "#0068FF" : ((root.unnamed || root.iconName !== "") ? ThemeManager.accentColor : root.paletteColor(root.name))) : root.placeholderColor

            ZText {
                id: initialsText
                anchors.centerIn: fallbackDisc
                visible: root.showFallback && !root.isGroup && !root.isMyDocs && !root.unnamed && root.iconName === "" && initialsText.text !== ""
                text: root.initials(root.name)
                font.weight: Font.DemiBold
                font.pixelSize: Math.max(9, Math.floor(root.scaledSize * (initialsText.text.length > 1 ? 0.36 : 0.42)))
                color: Theme.textOnColor
            }

            ZIcon {
                anchors.centerIn: fallbackDisc
                visible: root.showFallback && (root.isGroup || root.isMyDocs || root.unnamed || root.iconName !== "" || root.initials(root.name) === "")
                name: root.iconName !== "" ? root.iconName : (root.isMyDocs ? "my_docs" : (root.isGroup ? "group" : "user"))
                scaleWithUi: false
                size: Math.max(12, Math.floor(root.scaledSize * 0.5))
                color: Theme.textOnColor
            }
        }
    }

    Image {
        id: avatarImage
        anchors.fill: parent
        asynchronous: true
        cache: true
        smooth: true
        fillMode: Image.PreserveAspectFit
        sourceSize.width: root.scaledSize
        sourceSize.height: root.scaledSize
        source: root.avatarUrl !== "" && !root.reloading ? "image://avatar/" + TextUtils.urlEncode(root.avatarUrl) : ""
        visible: root.hasImage
        opacity: root.hasImage ? 1.0 : 0.0
        Behavior on opacity {
            enabled: root.loadSlow
            NumberAnimation { duration: 150 }
        }
        onStatusChanged: {
            if (avatarImage.status === Image.Ready) {
                slowTimer.stop();
                retryTimer.stop();
                root.retrying = false;
                root.retryAttempt = 0;
            } else if (avatarImage.status === Image.Loading) {
                if (!root.loadSlow && !slowTimer.running) slowTimer.restart();
            } else if (avatarImage.status === Image.Error) {
                slowTimer.stop();
                const transientFailure = root.avatarUrl !== "" && ZaloClient.isImageFailureTransient(root.avatarUrl);
                root.retrying = transientFailure;
                if (transientFailure) {
                    root.loadSlow = true;
                    root.scheduleRetry();
                }
            }
        }
    }

    Image {
        id: statusDot
        objectName: "statusDot"
        visible: root.showStatusDot && (root.isOnline || root.showOfflineDot) && !root.isGroup && !root.showVerifiedBadge
        readonly property color dotColor: root.isOnline ? Theme.onlineGreen : Theme.inactiveSubtle
        width: Math.max(Theme.dp(11), Math.round(root.scaledSize * 0.35))
        height: width
        readonly property int innerRatio: Math.round((Math.max(Theme.dp(6), width - (root.scaledSize >= Theme.dp(40) ? Theme.dp(4) : Theme.dp(3))) / width) * 1000)
        anchors.bottom: root.bottom
        anchors.right: root.right
        anchors.bottomMargin: -Math.round(width * 0.15)
        anchors.rightMargin: -Math.round(width * 0.15)
        source: visible
                ? "image://icon/dot/" + TextUtils.urlEncode(ThemeManager.surfaceColor.toString())
                  + "/" + TextUtils.urlEncode(statusDot.dotColor.toString()) + "/" + innerRatio
                : ""
        sourceSize.width: width
        sourceSize.height: height
        smooth: true
        cache: true
    }

    Loader {
        id: verifiedBadgeLoader
        active: root.showVerifiedBadge
        visible: verifiedBadgeLoader.active
        width: Math.max(Theme.dp(14), Math.round(root.scaledSize * 0.36))
        height: verifiedBadgeLoader.width
        anchors.bottom: root.bottom
        anchors.right: root.right
        anchors.bottomMargin: -Math.round(verifiedBadgeLoader.width * 0.12)
        anchors.rightMargin: -Math.round(verifiedBadgeLoader.width * 0.12)
        sourceComponent: verifiedBadgeComponent
    }

    Component {
        id: verifiedBadgeComponent

        Item {
            id: verifiedBadgeBox

            ZIcon {
                anchors.centerIn: verifiedBadgeBox
                name: "dot"
                scaleWithUi: false
                size: verifiedBadgeBox.width
                color: ThemeManager.surfaceColor
            }

            ZIcon {
                anchors.centerIn: verifiedBadgeBox
                name: "verified_badge"
                scaleWithUi: false
                size: Math.max(12, verifiedBadgeBox.width - 2)
                color: "#F59300"
            }

            ZIcon {
                anchors.centerIn: verifiedBadgeBox
                name: "verified_check"
                scaleWithUi: false
                size: Math.max(10, Math.round((verifiedBadgeBox.width - 2) * 0.78))
                color: Theme.textOnColor
            }
        }
    }

    Loader {
        id: compositeLoader
        anchors.fill: root
        active: root.composite
        visible: compositeLoader.active
        sourceComponent: Item {
            id: compositeBox
            readonly property int cells: root.shownMembers + (root.countCell ? 1 : 0)
            readonly property int cell: compositeBox.cells <= 2 ? Math.round(root.scaledSize * 0.62) : Math.round(root.scaledSize * 0.54)
            function cellX(i: int): real {
                if (compositeBox.cells <= 2) return i === 0 ? 0 : root.scaledSize - compositeBox.cell;
                if (compositeBox.cells === 3) return i === 0 ? (root.scaledSize - compositeBox.cell) / 2 : (i === 1 ? 0 : root.scaledSize - compositeBox.cell);
                return i % 2 === 0 ? 0 : root.scaledSize - compositeBox.cell;
            }
            function cellY(i: int): real {
                if (compositeBox.cells <= 2) return i === 0 ? 0 : root.scaledSize - compositeBox.cell;
                if (compositeBox.cells === 3) return i === 0 ? 0 : root.scaledSize - compositeBox.cell;
                return i < 2 ? 0 : root.scaledSize - compositeBox.cell;
            }

            Repeater {
                model: compositeMembers.cells
                delegate: Rectangle {
                    id: memberCell
                    required property AvatarMemberView modelData
                    required property int index
                    x: compositeBox.cellX(memberCell.index)
                    y: compositeBox.cellY(memberCell.index)
                    width: compositeBox.cell
                    height: compositeBox.cell
                    readonly property bool unnamed: memberCell.modelData.unnamed
                    property bool failed: false
                    readonly property bool pending: memberCell.modelData.hasAvatar && !memberCell.failed && (memberImage.status === Image.Loading || memberImage.status === Image.Null)
                    radius: memberCell.width / 2
                    color: memberCell.pending ? root.placeholderColor
                           : memberCell.unnamed ? (ThemeManager.isDarkMode ? "#4A5361" : "#B8C1CC")
                                                : root.paletteColor(memberCell.modelData.name)
                    border.color: ThemeManager.surfaceColor
                    border.width: 1
                    ZIcon {
                        anchors.centerIn: memberCell
                        visible: memberCell.unnamed && memberImage.status !== Image.Ready && !memberCell.pending
                        name: "user"
                        scaleWithUi: false
                        size: Math.max(8, Math.floor(compositeBox.cell * 0.6))
                        color: Theme.textOnColor
                    }
                    ZText {
                        anchors.centerIn: memberCell
                        visible: !memberCell.unnamed && memberImage.status !== Image.Ready && !memberCell.pending
                        text: TextUtils.substring(TextUtils.avatarInitials(memberCell.modelData.name), 0, 1)
                        font.weight: Font.DemiBold
                        font.pixelSize: Math.max(7, Math.floor(compositeBox.cell * 0.45))
                        color: Theme.textOnColor
                    }
                    Image {
                        id: memberImage
                        anchors.fill: memberCell
                        anchors.margins: 1
                        asynchronous: true
                        cache: true
                        smooth: true
                        sourceSize.width: compositeBox.cell
                        sourceSize.height: compositeBox.cell
                        source: memberCell.modelData.hasAvatar && !(memberCell.failed && root.reloading)
                                ? "image://avatar/" + TextUtils.urlEncode(memberCell.modelData.avatar) : ""
                        visible: memberImage.status === Image.Ready
                        onStatusChanged: {
                            if (memberImage.status === Image.Ready) {
                                memberCell.failed = false;
                            } else if (memberImage.status === Image.Error) {
                                memberCell.failed = ZaloClient.isImageFailureTransient(memberCell.modelData.avatar);
                                if (memberCell.failed) root.scheduleRetry();
                            }
                        }
                    }
                }
            }
            Loader {
                id: countCellLoader
                active: root.countCell
                visible: countCellLoader.active
                x: compositeBox.cellX(3)
                y: compositeBox.cellY(3)
                width: compositeBox.cell
                height: compositeBox.cell
                sourceComponent: Rectangle {
                    id: countDisc
                    radius: countDisc.width / 2
                    color: ThemeManager.cardBackgroundColor
                    border.color: ThemeManager.surfaceColor
                    border.width: 1
                    ZText {
                        anchors.centerIn: countDisc
                        text: root.memberCount > 99 ? "99+" : root.memberCount
                        font.pixelSize: Math.max(7, Math.floor(compositeBox.cell * (root.memberCount > 99 ? 0.32 : 0.42)))
                        color: ThemeManager.secondaryTextColor
                    }
                }
            }
        }
    }
}
