#include "views/group_setting_rows.h"

#include "network/group_admin.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "views/social_views.h"

#include <span>
#include <utility>

namespace Zalos::Core::Views {

using Network::GroupAdmin;
using Network::ZaloClient;

namespace {

struct Setting {
    const char* key;
    Platform::PhrasePair label;
    bool communityOnly{false};
};

constexpr Setting kMemberRights[] = {
    {"blockName", {"Thay đổi tên và ảnh đại diện nhóm", "Change the group name and photo"}},
    {"setTopicOnly", {"Ghim tin nhắn, ghi chú, bình chọn lên đầu hội thoại", "Pin messages, notes and polls"}},
    {"lockCreatePost", {"Tạo mới ghi chú, nhắc hẹn", "Create notes and reminders"}},
    {"lockCreatePoll", {"Tạo mới bình chọn", "Create polls"}},
    {"lockSendMsg", {"Gửi tin nhắn", "Send messages"}},
    {"lockViewMember", {"Xem danh sách thành viên", "See the member list"}, true},
};

constexpr Setting kGroupModes[] = {
    {"joinAppr", {"Phê duyệt thành viên mới", "Approve new members"}},
    {"signAdminMsg", {"Đánh dấu tin nhắn từ trưởng và phó nhóm", "Highlight messages from the owner and deputies"}},
    {"enableMsgHistory", {"Cho phép thành viên mới đọc tin nhắn gần nhất", "New members can read recent messages"}},
};

std::span<const Setting> settingsOf(GroupSettingRows::Part part) {
    if (part == GroupSettingRows::MemberRights) return kMemberRights;
    return kGroupModes;
}

}

GroupSettingRows::GroupSettingRows(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &GroupSettingRows::refresh);
    if (m_client) {
        connect(m_client->social()->groupSettings(), &GroupSettingsView::changed, this, &GroupSettingRows::refresh);
        connect(m_client->groupAdmin(), &GroupAdmin::groupMetaChanged, this, &GroupSettingRows::refresh);
    }
    refresh();
}

std::span<const Models::RowColumn> GroupSettingRows::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::label>("label"),
        Models::column<&Row::picked>("picked"),
    };
    return kColumns;
}

void GroupSettingRows::setPart(Part part) {
    if (m_part == part) return;
    m_part = part;
    refresh();
    emit partChanged();
}

void GroupSettingRows::refresh() {
    QList<Row> rows;
    const GroupSettingsView* values = m_client ? m_client->social()->groupSettings() : nullptr;
    if (values && values->known()) {
        const bool community = m_client->groupAdmin()->isCommunity();
        for (const Setting& setting : settingsOf(m_part)) {
            if (setting.communityOnly && !community) continue;
            const QString key = QString::fromLatin1(setting.key);
            rows.append({key, setting.label.now(), values->flag(key) != (m_part == MemberRights)});
        }
    }
    applyRows(m_rows, std::move(rows));
}

void GroupSettingRows::choose(int row, bool on) const {
    if (!m_client || row < 0 || row >= m_rows.size()) return;
    m_client->groupAdmin()->setSetting(m_rows.at(row).id, on != (m_part == MemberRights));
}

}
