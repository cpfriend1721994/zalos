#include "recent_search_model.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr int kShownPerKind = 5;
constexpr int kStoredEntries = 20;

}

QString RecentSearchModel::Entry::id() const {
    return keyword.isEmpty() ? QStringLiteral("chat:") + chat : QStringLiteral("word:") + keyword.toCaseFolded();
}

RecentSearchModel::RecentSearchModel(Hooks hooks, QObject* parent) : RowListModel(parent), m_hooks(std::move(hooks)) {
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &RecentSearchModel::refresh);
}

std::span<const RowColumn> RecentSearchModel::columns() const {
    static constexpr RowColumn kColumns[] = {
        column<&Row::convId>("convId"),
        column<&Row::convName>("convName"),
        column<&Row::avatar>("avatar"),
        column<&Row::avatarIcon>("avatarIcon"),
        column<&Row::text>("text"),
        column<&Row::isGroup>("isGroup"),
        column<&Row::memberAvatars>("memberAvatars"),
        column<&Row::memberCount>("memberCount"),
    };
    return kColumns;
}

void RecentSearchModel::load() {
    m_entries.clear();
    const QJsonArray saved = QJsonDocument::fromJson(m_hooks.load().toUtf8()).array();
    for (const QJsonValue& value : saved) {
        const QJsonObject stored = value.toObject();
        const Entry entry{stored.value(QLatin1String("chat")).toString(), stored.value(QLatin1String("keyword")).toString(),
                          stored.value(QLatin1String("hidden")).toBool()};
        if (!entry.chat.isEmpty() || !entry.keyword.isEmpty()) m_entries.append(entry);
    }
    refresh();
}

void RecentSearchModel::save() {
    QJsonArray saved;
    for (const Entry& entry : std::as_const(m_entries)) {
        QJsonObject stored{{QStringLiteral("chat"), entry.chat}};
        if (!entry.keyword.isEmpty()) stored.insert(QStringLiteral("keyword"), entry.keyword);
        if (entry.hidden) stored.insert(QStringLiteral("hidden"), true);
        saved.append(stored);
    }
    m_hooks.save(QString::fromUtf8(QJsonDocument(saved).toJson(QJsonDocument::Compact)));
}

void RecentSearchModel::reset() {
    m_entries.clear();
    refresh();
}

bool RecentSearchModel::concealed(const Entry& entry) const {
    return entry.hidden || (!entry.chat.isEmpty() && m_hooks.hiddenChat(entry.chat))
        || (!entry.keyword.isEmpty() && m_hooks.secretKeyword(entry.keyword));
}

void RecentSearchModel::addChat(const QString& chat) {
    if (!chat.isEmpty()) add({chat, QString()});
}

void RecentSearchModel::addKeyword(const QString& keyword, const QString& chat) {
    const QString text = keyword.simplified();
    if (!text.isEmpty()) add({chat, text});
}

void RecentSearchModel::add(const Entry& entry) {
    if (concealed(entry)) return;
    const QString id = entry.id();
    m_entries.removeIf([&id](const Entry& old) { return old.id() == id; });
    m_entries.prepend(entry);
    trim();
    save();
    refresh();
}

void RecentSearchModel::trim() {
    QList<Entry> kept;
    int chats = 0;
    int words = 0;
    for (const Entry& entry : std::as_const(m_entries)) {
        if (kept.size() >= kStoredEntries) break;
        if (!concealed(entry) && ++(entry.keyword.isEmpty() ? chats : words) > kShownPerKind) continue;
        kept.append(entry);
    }
    m_entries = std::move(kept);
}

void RecentSearchModel::touch(const QString& id) {
    const auto it = std::ranges::find_if(std::as_const(m_entries), [&id](const Entry& entry) { return entry.id() == id; });
    if (it == m_entries.cend()) return;
    const Entry entry = *it;
    add(entry);
}

void RecentSearchModel::remove(const QString& id) {
    if (id.isEmpty()) return;
    m_entries.removeIf([&id](const Entry& entry) { return entry.id() == id; });
    save();
    refresh();
}

void RecentSearchModel::clearAll() {
    m_entries.clear();
    save();
    refresh();
}

void RecentSearchModel::syncHidden() {
    bool changed = false;
    const bool anyHidden = m_hooks.anyHidden();
    for (Entry& entry : m_entries) {
        const bool before = entry.hidden;
        entry.hidden = before && anyHidden && !entry.keyword.isEmpty();
        entry.hidden = concealed(entry);
        changed = changed || entry.hidden != before;
    }
    if (changed) save();
    refresh();
}

void RecentSearchModel::forgetHidden() {
    if (m_entries.removeIf([this](const Entry& entry) { return concealed(entry); }) > 0) save();
    refresh();
}

void RecentSearchModel::setWatched(const QObject* viewer, bool watched) {
    if (!watched) {
        m_viewers.remove(viewer);
        return;
    }
    m_viewers.insert(viewer);
    refresh();
}

void RecentSearchModel::refreshSoon() {
    if (!m_viewers.isEmpty()) m_refreshTimer.start();
}

RecentSearchModel::Row RecentSearchModel::chatRow(const Entry& entry) const {
    const Contact contact = m_hooks.contact(entry.chat);
    Row row;
    row.id = entry.id();
    row.convId = entry.chat;
    row.convName = contact.name;
    row.avatar = contact.avatar;
    row.isGroup = contact.isGroup;
    row.memberAvatars = contact.memberAvatars;
    row.memberCount = contact.memberCount;
    return row;
}

void RecentSearchModel::refresh() {
    m_refreshTimer.stop();
    QList<Row> words;
    QList<Row> chats;
    for (const Entry& entry : std::as_const(m_entries)) {
        if (concealed(entry)) continue;
        if (entry.keyword.isEmpty()) {
            if (chats.size() >= kShownPerKind) continue;
            if (const Row row = chatRow(entry); !row.convName.isEmpty()) chats.append(row);
        } else if (words.size() < kShownPerKind) {
            Row row;
            row.id = entry.id();
            row.convName = entry.keyword;
            row.avatarIcon = QStringLiteral("search");
            words.append(row);
        }
    }
    words += chats;
    if (words == m_rows) return;
    applyRows(m_rows, std::move(words));
    emit rowsChanged();
}

}
