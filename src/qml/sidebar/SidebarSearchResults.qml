pragma ComponentBehavior: Bound
import QtQuick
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
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            objectName: "peopleHitList"
            visible: results.peopleShown
            clip: true
            reuseItems: true
            cacheBuffer: Theme.dp(240)
            boundsBehavior: Flickable.StopAtBounds
            model: ZaloClient.peopleSearch
            delegate: SidebarSearchHitDelegate {
                id: personRow
                width: peopleHitList.width
                height: Theme.dp(56)
                onClicked: {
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
            ZScroll.vertical: ZScrollBar { policy: ZScroll.AsNeeded }
            visible: results.messagesShown
            clip: true
            reuseItems: true
            cacheBuffer: Theme.dp(240)
            boundsBehavior: Flickable.StopAtBounds
            model: ZaloClient.messageSearch
            delegate: SidebarSearchHitDelegate {
                id: hitRow
                required property string msgId
                required property string senderName
                required property real ts
                width: messageHitList.width
                height: Theme.dp(60)
                detail: (hitRow.senderName !== "" ? hitRow.senderName + ": " : "") + hitRow.text
                note: TextUtils.formatLocalTime(hitRow.ts, "dd/MM/yy")
                onClicked: ZaloClient.openMessageFromSearch(hitRow.convId, hitRow.msgId)
                onContextRequested: function(x: real, y: real): void {
                    results.messageMenuRequested(hitRow.msgId, hitRow.convId, hitRow.text, hitRow, x, y);
                }
            }
        }
    }
}
