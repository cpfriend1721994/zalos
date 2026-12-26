pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T
import Zalos

Item {
    id: results
    required property bool searching
    required property string searchTab
    readonly property bool peopleShown: results.searching && results.searchTab === "people" && ZaloClient.peopleSearch.count > 0
    readonly property bool messagesShown: results.searching && results.searchTab === "messages" && ZaloClient.messageSearch.count > 0
    signal searchClearRequested()
    signal conversationMenuRequested(string convId, Item source, real x, real y)
    signal messageMenuRequested(string msgId, string convId, string text, Item source, real x, real y)
    visible: results.peopleShown || results.messagesShown

    Loader {
        anchors.fill: results
        active: results.searching
        sourceComponent: ListView {
            id: peopleHitList
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            objectName: "peopleHitList"
            visible: results.peopleShown
            clip: true
            reuseItems: true
            cacheBuffer: Theme.dp(240)
            boundsBehavior: Flickable.StopAtBounds
            model: ZaloClient.peopleSearch
            delegate: SidebarSearchHitDelegate {
                id: personRow
                required property string convId
                required property string convName
                required property string avatar
                required property bool isGroup
                required property string text
                width: peopleHitList.width
                height: Theme.dp(56)
                hitAvatar: personRow.avatar
                hitTitle: personRow.convName
                hitSubtitle: personRow.text
                hitIsGroup: personRow.isGroup
                onActivated: {
                    ZaloClient.openSearchResult(personRow.convId, personRow.convName, personRow.avatar, personRow.isGroup);
                    results.searchClearRequested();
                }
                onContextRequested: function(x: real, y: real): void {
                    results.conversationMenuRequested(personRow.convId, personRow, x, y);
                }
            }
        }
    }

    Loader {
        anchors.fill: results
        active: results.searching
        sourceComponent: ListView {
            id: messageHitList
            objectName: "messageHitList"
            T.ScrollBar.vertical: ZScrollBar { policy: T.ScrollBar.AsNeeded }
            visible: results.messagesShown
            clip: true
            reuseItems: true
            cacheBuffer: Theme.dp(240)
            boundsBehavior: Flickable.StopAtBounds
            model: ZaloClient.messageSearch
            delegate: SidebarSearchHitDelegate {
                id: hitRow
                required property string msgId
                required property string convId
                required property string convName
                required property string avatar
                required property bool isGroup
                required property string senderName
                required property string text
                required property real ts
                width: messageHitList.width
                height: Theme.dp(60)
                hitAvatar: hitRow.avatar
                hitTitle: hitRow.convName
                hitSubtitle: (hitRow.senderName !== "" ? hitRow.senderName + ": " : "") + hitRow.text
                hitDate: TextUtils.formatLocalTime(hitRow.ts, "dd/MM/yy")
                hitIsGroup: hitRow.isGroup
                onActivated: ZaloClient.openMessageFromSearch(hitRow.convId, hitRow.msgId)
                onContextRequested: function(x: real, y: real): void {
                    results.messageMenuRequested(hitRow.msgId, hitRow.convId, hitRow.text, hitRow, x, y);
                }
            }
        }
    }
}
