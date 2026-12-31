#include "views/page_list.h"

#include "platform/language.h"

namespace Zalos::Core::Views {

struct PageSpec {
    const char* key;
    const char* glyph;
    const char* vi;
    const char* en;
    const char* page{""};
    bool startsGroup{false};
};

namespace {

constexpr PageSpec kSettingsPages[] = {
    {"general", "settings", "Cài đặt chung", "General", "SettingsGeneralTab.qml"},
    {"appearance", "palette", "Giao diện chung", "Appearance", "SettingsAppearanceTab.qml"},
    {"navigation", "sidebar_panel", "Thanh điều hướng", "Navigation bar", "SettingsNavigationTab.qml"},
    {"conversations", "format_list_bulleted", "Hội thoại", "Conversations", "SettingsConversationTab.qml", true},
    {"chat", "chat", "Trò chuyện", "Chat Settings", "SettingsChatTab.qml"},
    {"notifications", "bell", "Thông báo", "Notifications", "SettingsNotificationsTab.qml"},
    {"privacy", "lock", "Quyền riêng tư", "Privacy", "SettingsPrivacyTab.qml", true},
    {"security", "shield", "Bảo mật", "Security", "SettingsSecurityTab.qml"},
    {"data", "archive", "Dữ liệu", "Data", "SettingsDataTab.qml", true},
    {"cache", "trash", "Bộ nhớ tạm", "Temporary cache", "SettingsCacheTab.qml"},
    {"about", "info", "Về ứng dụng", "About", "SettingsAboutTab.qml", true},
};

constexpr PageSpec kBusinessPages[] = {
    {"profile", "biz_tools", "Hồ sơ kinh doanh", "Profile"},
    {"catalog", "catalog", "Danh mục sản phẩm", "Catalog"},
    {"autoreply", "autoreply", "Trả lời tự động", "Auto Reply"},
    {"package", "briefcase", "Gói zBusiness", "Package"},
};

}

PageList::PageList(QObject* parent) : RowListModel(parent) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &PageList::refresh);
}

void PageList::setName(const QString& name) {
    if (m_name == name) return;
    m_name = name;
    m_specCount = 0;
    if (name == QLatin1String("settings")) use(kSettingsPages);
    else if (name == QLatin1String("business")) use(kBusinessPages);
    else qWarning("PageList: unknown list %s", qPrintable(name));
    m_current = -1;
    refresh();
}

std::span<const Models::RowColumn> PageList::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::key>("key"),   Models::column<&Row::label>("label"),
        Models::column<&Row::glyph>("glyph"), Models::column<&Row::startsGroup>("startsGroup"),
    };
    return kColumns;
}

QString PageList::at(QString Row::*field) const {
    return m_current >= 0 && m_current < m_rows.size() ? m_rows.at(m_current).*field : QString();
}

void PageList::refresh() {
    QList<Row> rows;
    rows.reserve(m_specCount);
    for (const PageSpec& spec : std::span(m_specs, size_t(m_specCount))) {
        const QString key = QString::fromLatin1(spec.key);
        rows.append({key, key, Platform::L(spec.vi, spec.en), QString::fromLatin1(spec.glyph), QString::fromLatin1(spec.page), spec.startsGroup});
    }
    applyRows(m_rows, std::move(rows));
    emit changed();
}

void PageList::open(int row) {
    if (row == m_current || row < 0 || row >= m_rows.size()) return;
    m_current = row;
    emit changed();
}

void PageList::openKey(const QString& key) {
    int row = 0;
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).key == key) row = i;
    }
    open(row);
}

void PageList::step(int delta) {
    open(qBound(0, m_current + delta, int(m_rows.size()) - 1));
}

}
