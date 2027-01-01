#include "views/info_action_model.h"

#include "network/blocked_users.h"
#include "network/conversation_actions.h"
#include "network/group_admin.h"
#include "platform/language.h"
#include "platform/ui_state.h"
#include "views/confirm_actions.h"

#include <algorithm>

namespace Zalos::Core::Views {

using Network::ZaloClient;
using Platform::L;

namespace {

constexpr int kMostColumns = 3;

int balancedColumns(int count) {
    const int rows = std::max(1, (count + kMostColumns - 1) / kMostColumns);
    return std::max(1, (count + rows - 1) / rows);
}

}

InfoActionModel::InfoActionModel(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {
    if (!m_client) return;
    connect(m_client, &ZaloClient::currentConversationChanged, this, &InfoActionModel::refresh);
    connect(m_client, &ZaloClient::currentConversationDetailsChanged, this, &InfoActionModel::refresh);
    connect(m_client, &ZaloClient::currentConversationFlagsChanged, this, &InfoActionModel::refresh);
    connect(m_client, &ZaloClient::conversationFlagsChanged, this, &InfoActionModel::refresh);
    connect(m_client, &ZaloClient::composerStateChanged, this, &InfoActionModel::refresh);
    connect(m_client, &ZaloClient::groupMembersChanged, this, &InfoActionModel::refresh);
    connect(m_client->groupAdmin(), &Network::GroupAdmin::settingsChanged, this, &InfoActionModel::refresh);
    connect(m_client->groupAdmin(), &Network::GroupAdmin::groupMetaChanged, this, &InfoActionModel::refresh);
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &InfoActionModel::refresh);
    refresh();
}

std::span<const Models::RowColumn> InfoActionModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::id>("name"),     Models::column<&Row::icon>("icon"), Models::column<&Row::caption>("caption"),
        Models::column<&Row::usable>("usable"), Models::column<&Row::lit>("lit"),   Models::column<&Row::danger>("danger"),
    };
    return kColumns;
}

QList<InfoActionModel::Row> InfoActionModel::currentRows() const {
    const QString id = m_client->currentConversationId();
    const bool opened = !id.isEmpty();
    const bool group = m_client->currentConversationIsGroup();
    const bool kept = opened && !m_client->currentConversationIsCloud();
    const bool person = kept && !group && !m_client->currentConversationIsOfficial();
    const QString role = group ? m_client->myGroupRole(id) : QString();
    const bool owner = role == QLatin1String("owner");
    const bool muted = m_client->currentConversationMuted();
    const bool pinned = m_client->currentConversationPinned();
    const bool hidden = m_client->isConversationHidden(id);
    const bool blocked = m_client->currentConversationBlocked();

    QList<Row> rows;
    const auto add = [&rows, opened](const char* name, const char* icon, const QString& caption) -> Row& {
        rows.append({QString::fromLatin1(name), QString::fromLatin1(icon), caption, opened});
        return rows.last();
    };
    add("infoMuteAction", muted ? "bell_off" : "bell", muted ? L("Bật thông báo", "Unmute") : L("Tắt thông báo", "Mute")).lit = muted;
    add("infoPinAction", "pin", pinned ? L("Bỏ ghim", "Unpin") : L("Ghim hội thoại", "Pin chat")).lit = pinned;
    if (kept && (hidden || m_client->canHideConversation(id)))
        add("infoHideRow", hidden ? "eye" : "eye_off", hidden ? L("Bỏ ẩn", "Unhide") : L("Ẩn trò chuyện", "Hide chat"));
    if (m_client->currentConversationCanCreateGroup() && m_client->groupAdmin()->canAddMembers(id))
        add("infoAddMemberAction", "user_add", L("Thêm thành viên", "Add member"));
    if (owner || role == QLatin1String("admin")) add("infoManageGroupAction", "settings", L("Quản lý nhóm", "Manage group"));
    if (person) add("infoBlockAction", "block", blocked ? L("Bỏ chặn", "Unblock") : L("Chặn", "Block")).lit = blocked;
    if (kept) add("infoDeleteHistoryAction", "trash", L("Xóa hội thoại", "Delete conversation")).danger = true;
    if (person) add("infoReportAction", "flag", L("Báo xấu", "Report")).danger = true;
    if (owner) add("infoDisbandGroupAction", "group_disband", L("Giải tán", "Disband")).danger = true;
    if (group) add("infoLeaveGroupAction", "logout", L("Rời nhóm", "Leave group")).danger = true;
    return rows;
}

void InfoActionModel::refresh() {
    if (!m_client) return;
    applyRows(m_rows, currentRows());
    const int columns = balancedColumns(int(m_rows.size()));
    if (m_gridColumns == columns) return;
    m_gridColumns = columns;
    emit gridColumnsChanged();
}

void InfoActionModel::run(const QString& name, QQuickItem* anchor) {
    if (!m_client || m_client->currentConversationId().isEmpty()) return;
    const QString id = m_client->currentConversationId();
    if (name == QLatin1String("infoMuteAction")) m_client->conversationActions()->muteConversation(id);
    else if (name == QLatin1String("infoPinAction")) m_client->conversationActions()->pinConversation(id);
    else if (name == QLatin1String("infoHideRow")) m_client->requestHiddenFlow(m_client->isConversationHidden(id) ? QStringLiteral("unhide") : QStringLiteral("hide"), id, true);
    else if (name == QLatin1String("infoAddMemberAction")) m_client->ui()->openAddMembers(id);
    else if (name == QLatin1String("infoManageGroupAction")) m_client->groupAdmin()->openManage(id);
    else if (name == QLatin1String("infoBlockAction")) toggleBlock(id);
    else if (name == QLatin1String("infoDeleteHistoryAction")) ConfirmActions().deleteConversation(id);
    else if (name == QLatin1String("infoDisbandGroupAction")) ConfirmActions().disbandGroup(id);
    else if (name == QLatin1String("infoReportAction")) emit reportRequested(anchor);
    else if (name == QLatin1String("infoLeaveGroupAction")) emit leaveRequested();
}

void InfoActionModel::toggleBlock(const QString& id) {
    if (m_client->currentConversationBlocked()) m_client->blockList()->unblock(id);
    else ConfirmActions().blockUser(id);
}

}
