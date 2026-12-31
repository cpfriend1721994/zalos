pragma ComponentBehavior: Bound
import QtQuick
import Zalos

ContactCardItem {
    id: card
    required property MessageExtraView extra
    readonly property string uid: card.extra.contactUid
    property string coverUrl: ""

    function refreshCover(): void {
        card.coverUrl = ZaloClient.userCover(card.uid);
    }

    phone: card.extra.contactPhone
    official: card.extra.contactOfficial
    covered: card.coverUrl !== ""
    canOpen: card.uid !== ""
    canMessage: card.uid !== "" && card.uid !== ZaloClient.myUid
    onProfileRequested: ZaloClient.viewProfile(card.uid)
    onMessageRequested: ZaloClient.openConversationWithContact(card.uid, card.name, card.avatarUrl)
    onCopyRequested: {
        ZaloClient.copyText(card.phone);
        ZaloClient.showNotice(I18n.t("Đã sao chép số điện thoại", "Phone number copied"));
    }
    Component.onCompleted: {
        card.refreshCover();
        if (card.uid !== "") ZaloClient.requestUserCover(card.uid);
    }

    Connections {
        target: ZaloClient
        function onUserCoverChanged(userId: string): void {
            if (userId === card.uid) card.refreshCover();
        }
    }

    Loader {
        anchors.fill: parent
        z: -1
        active: card.covered
        sourceComponent: ZRoundedImage {
            radius: Theme.radiusLarge
            blur: Theme.glassBlur
            tint: Theme.glassTint
            tintContrast: 45
            errorGlyph: false
            source: card.coverUrl
        }
    }
}
