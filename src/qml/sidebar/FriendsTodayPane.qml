pragma ComponentBehavior: Bound
import QtQuick
import Zalos

Flickable {
    id: pane
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentWidth: pane.width
    contentHeight: board.implicitHeight + 2 * board.y
    ZScroll.vertical: ZScrollBar {}

    FriendsToday { id: today }

    PeopleBoardItem {
        id: board
        objectName: "friendsTodayBoard"
        y: Theme.dp12
        width: pane.width
        height: board.implicitHeight
        inset: Theme.dp12
        board: today.board
        onOpened: function(section: string, uid: string): void { today.open(section, uid); }
        onDismissed: function(section: string, uid: string): void { today.dismiss(section, uid); }
        onMoreRequested: function(section: string): void { today.showAll(section); }
    }

    ZEmptyState {
        objectName: "friendsTodayEmptyState"
        x: (pane.width - width) / 2
        y: (pane.height - height) / 2
        width: Math.min(pane.width - 48, 360)
        visible: today.quiet && !ZaloClient.isSyncing
        iconName: "today"
        title: I18n.t("Hôm nay chưa có gì mới", "Nothing new today")
        subtitle: I18n.t("Sinh nhật, tìm kiếm gần đây và những người lâu rồi chưa nói chuyện sẽ hiện ở đây.", "Birthdays, recent searches and people you haven't talked to in a while will show up here.")
        actionText: I18n.t("Xem danh sách bạn bè", "See all friends")
        onActionTriggered: today.showAll("")
    }
}
