#include "views/conversation_menu_model.h"

#include "network/conversation_actions.h"
#include "network/label_manager.h"
#include "network/read_state.h"
#include "network/server_settings.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "views/confirm_actions.h"
#include "views/label_views.h"

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

namespace {

struct MuteChoice {
    int seconds;
    const char* vi;
    const char* en;
};

constexpr MuteChoice kMuteChoices[] = {
    {3600, "1 giờ", "For 1 hour"},
    {14400, "4 giờ", "For 4 hours"},
    {-2, "Đến 8 giờ sáng", "Until 8 AM"},
    {-1, "Cho đến khi mở lại", "Until I turn it back on"},
};

}

ConversationMenuModel::ConversationMenuModel(QObject* parent) : ActionMenuModel(parent) {
    if (!m_client) return;
    const auto* actions = m_client->conversationActions();
    follow(actions, &Network::ConversationActions::flagsChanged);
    follow(actions->menuState(), &ConversationMenuState::changed);
    follow(actions->bulkState(), &ConversationBulkState::changed);
    follow(m_client->labelRows(), &LabelRowsView::changed);
    follow(m_client->serverSettings(), &Network::ServerSettings::serverSettingsChanged);
}

void ConversationMenuModel::setSelection(ConversationSelection* selection) {
    assign(m_selection, QPointer<ConversationSelection>(selection));
}

void ConversationMenuModel::fill(MenuRows& rows) {
    if (m_menu == Conversation) fillConversation(rows);
    else if (m_menu == Bulk) fillBulk(rows);
    else if (m_menu == SearchHit) fillSearchHit(rows);
}

void ConversationMenuModel::addMute(MenuRows& rows, const char* id, const char* icon, const Pick& mute) {
    rows.submenu(QString::fromLatin1(id), icon, L("Tắt thông báo", "Mute"), QStringLiteral("muteSubMenu"), 120, [mute](MenuRows& choices) {
        for (const MuteChoice& choice : kMuteChoices) {
            choices.add(QStringLiteral("mute_%1").arg(choice.seconds), "", L(choice.vi, choice.en),
                        [mute, seconds = choice.seconds] { mute(seconds); });
        }
    });
}

void ConversationMenuModel::addLabels(MenuRows& rows, const char* id, const char* icon, int current, const Pick& label) {
    ZaloClient* client = m_client;
    if (!client->labels()->loaded()) return;
    rows.submenu(QString::fromLatin1(id), icon, L("Phân loại", "Label"), QStringLiteral("labelSubMenu"), 120,
                 [client, current, label](MenuRows& choices) {
                     for (const LabelView* view : client->labelRows()->views()) {
                         const int id = view->id();
                         choices.add(QStringLiteral("label_%1").arg(id), "", view->text(), [label, id] { label(id); })
                             .dot(view->dotColor()).check(id == current);
                     }
                     choices.divider("labelsDivider");
                     choices.add(QStringLiteral("manageLabelsRow"), "edit", L("Quản lý thẻ phân loại", "Manage labels"),
                                 [client] { client->labels()->setManageOpen(true); });
                 });
}

void ConversationMenuModel::fillConversation(MenuRows& rows) {
    ZaloClient* client = m_client;
    auto* actions = client->conversationActions();
    const auto* state = actions->menuState();
    const QString id = state->convId();
    if (state->selectable()) {
        rows.add(QStringLiteral("selectManyRow"), "grid_view", L("Chọn nhiều hội thoại", "Select conversations"),
                 [selection = m_selection, id] { if (selection) selection->enter(id); });
    }
    rows.add(QStringLiteral("pinConversationRow"), "pin",
             state->pinned() ? L("Bỏ ghim hội thoại", "Unpin conversation") : L("Ghim hội thoại", "Pin conversation"),
             [actions, id] { actions->pinConversation(id); });
    if (state->unread() && !state->marked()) {
        rows.add(QStringLiteral("markReadRow"), "check", L("Đánh dấu đã đọc", "Mark as read"), [actions, id] { actions->markConversationRead(id); });
    } else {
        rows.add(QStringLiteral("markUnreadRow"), "mark_unread",
                 state->marked() ? L("Bỏ đánh dấu chưa đọc", "Remove unread mark") : L("Đánh dấu chưa đọc", "Mark as unread"),
                 [client, id] { client->readState()->toggleMark(id); });
    }
    if (state->muted()) {
        rows.add(QStringLiteral("unmuteRow"), "bell", L("Bật thông báo", "Unmute"), [actions, id] { actions->muteConversationFor(id, 0); });
    } else {
        addMute(rows, "muteParentRow", "bell_off", [actions, id](int seconds) { actions->muteConversationFor(id, seconds); });
    }
    addLabels(rows, "labelParentRow", "label", state->labelId(), [client, id](int label) { client->labels()->assign(id, label); });
    addVisibility(rows);
    rows.add(QStringLiteral("deleteConversationRow"), "trash", L("Xóa hội thoại", "Delete conversation"),
             [id] { ConfirmActions().deleteConversation(id); }).danger();
}

void ConversationMenuModel::addVisibility(MenuRows& rows) {
    ZaloClient* client = m_client;
    auto* actions = client->conversationActions();
    const auto* state = actions->menuState();
    const QString id = state->convId();
    if (client->serverSettings()->splitPriorityInbox()) {
        const bool archived = actions->isConversationArchived(id);
        rows.add(QStringLiteral("archiveRow"), "archive",
                 archived ? L("Đưa về hội thoại chính", "Move back to main chats") : L("Chuyển sang mục Khác", "Move to Other chats"),
                 [actions, id, archived] { actions->archiveConversation(id, !archived); });
    }
    const bool hidden = client->isConversationHidden(id);
    if (!hidden && !client->canHideConversation(id)) return;
    rows.add(QStringLiteral("hideConversationRow"), hidden ? "eye" : "eye_off",
             hidden ? L("Bỏ ẩn trò chuyện", "Unhide conversation") : L("Ẩn trò chuyện", "Hide conversation"),
             [client, id, hidden, revealed = state->revealed()] {
                 client->requestHiddenFlow(hidden ? QStringLiteral("unhide") : QStringLiteral("hide"), id,
                                           revealed || id == client->currentConversationId());
             });
}

void ConversationMenuModel::fillBulk(MenuRows& rows) {
    auto* actions = m_client->conversationActions();
    const auto* state = actions->bulkState();
    const QStringList ids = state->ids();
    const QPointer<ConversationSelection> selection = m_selection;
    const auto exit = [selection] { if (selection) selection->exit(); };
    const auto run = [exit](auto step) { return [exit, step] { step(); exit(); }; };
    const bool pin = !state->allPinned();
    const bool read = state->anyUnread();
    rows.header(L("Đã chọn %1 hội thoại", "%1 conversations selected").arg(state->count()), Platform::MenuEntry::Kind::Caption);
    rows.add(QStringLiteral("bulkPinRow"), "pin", pin ? L("Ghim hội thoại", "Pin conversations") : L("Bỏ ghim hội thoại", "Unpin conversations"),
             run([actions, ids, pin] { actions->pinConversations(ids, pin); }));
    rows.add(QStringLiteral("bulkReadRow"), read ? "check" : "mark_unread",
             read ? L("Đánh dấu đã đọc", "Mark as read") : L("Đánh dấu chưa đọc", "Mark as unread"),
             run([actions, ids, read] {
                 if (read) actions->markConversationsRead(ids);
                 else actions->markConversationsUnread(ids);
             }));
    if (state->allMuted()) {
        rows.add(QStringLiteral("bulkUnmuteRow"), "bell", L("Bật thông báo", "Unmute"), run([actions, ids] { actions->muteConversationsFor(ids, 0); }));
    } else {
        addMute(rows, "bulkMuteParentRow", "bell_off", [actions, ids, exit](int seconds) {
            actions->muteConversationsFor(ids, seconds);
            exit();
        });
    }
    if (m_client->labels()->loaded()) rows.divider("bulkLabelDivider");
    addLabels(rows, "bulkLabelParentRow", "label", state->commonLabelId(), [actions, ids, exit](int label) {
        actions->labelConversations(ids, label);
        exit();
    });
    if (m_client->serverSettings()->splitPriorityInbox()) {
        rows.divider("bulkMoveDivider");
        const bool archive = !state->allArchived();
        rows.add(QStringLiteral("bulkArchiveRow"), "archive",
                 archive ? L("Chuyển sang mục Khác", "Move to Other chats") : L("Đưa về hội thoại chính", "Move back to main chats"),
                 run([actions, ids, archive] { actions->archiveConversations(ids, archive); }));
    }
    rows.add(QStringLiteral("bulkDeleteRow"), "trash", L("Xóa hội thoại", "Delete conversations"),
             [ids, selection] { ConfirmActions().deleteConversations(ids, selection); }).danger();
    rows.divider("bulkExitDivider");
    rows.add(QStringLiteral("bulkExitRow"), "close", L("Bỏ chọn tất cả", "Clear selection"), exit);
}

void ConversationMenuModel::fillSearchHit(MenuRows& rows) {
    ZaloClient* client = m_client;
    const QString id = m_msgId;
    rows.add(QStringLiteral("hitOpenRow"), "open_external", L("Mở tin nhắn", "Open message"),
             [client, conv = m_convId, id] { client->openMessageFromSearch(conv, id); });
    if (m_convId == client->currentConversationId()) {
        rows.add(QStringLiteral("hitReplyRow"), "reply", L("Trả lời", "Reply"), [client, id] { client->setReplyTarget(id); });
        rows.add(QStringLiteral("hitForwardRow"), "forward", L("Chuyển tiếp", "Forward"),
                 [client, id, text = m_text] { client->openForwardModal(id, text); });
    }
    if (!m_text.isEmpty()) {
        rows.add(QStringLiteral("hitCopyRow"), "copy", L("Sao chép", "Copy"), [client, text = m_text] { client->copyText(text); });
    }
}

}
