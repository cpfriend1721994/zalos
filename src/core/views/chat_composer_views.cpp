#include "views/chat_composer_views.h"

#include "models/rich_composer.h"
#include "base/text_fold.h"

#include <QMetaObject>
#include <QObject>

#include <algorithm>

namespace Zalos::Core::Views {

namespace {

QVariantList membersOf(QObject* client, const QString& groupId) {
    QVariantList rows;
    if (!client || groupId.isEmpty()) return rows;
    QMetaObject::invokeMethod(client, "groupMembers", Qt::DirectConnection,
                              Q_RETURN_ARG(QVariantList, rows), Q_ARG(QString, groupId));
    return rows;
}

QVariantList quickMessagesOf(QObject* client) {
    if (!client) return {};
    QObject* service = client->property("quickMessages").value<QObject*>();
    return service ? service->property("items").toList() : QVariantList{};
}

}

DraftAttachmentModel::DraftAttachmentModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> DraftAttachmentModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::url>("url"),
        Models::column<&Entry::name>("name"),
        Models::column<&Entry::isImage>("isImage"),
        Models::column<&Entry::isVideo>("isVideo"),
        Models::column<&Entry::size>("fileSize"),
    };
    return kColumns;
}

void DraftAttachmentModel::addRow(const QVariantMap& row) {
    const QString url = row.value(QStringLiteral("url")).toString();
    if (url.isEmpty() || indexOfUrl(url) >= 0) return;
    const int at = int(m_items.size());
    beginInsertRows(QModelIndex(), at, at);
    m_items.append(entryOf(row));
    endInsertRows();
    emit countChanged();
}

void DraftAttachmentModel::addRows(const QVariantList& rows) {
    for (const QVariant& row : rows) addRow(row.toMap());
}

void DraftAttachmentModel::putRow(const QVariantMap& row, const QString& replacedUrl) {
    const int at = indexOfUrl(replacedUrl);
    if (at < 0) {
        addRow(row);
        return;
    }
    Entry entry = entryOf(row);
    if (entry.url.isEmpty()) return;
    m_items[at] = std::move(entry);
    emit dataChanged(index(at), index(at));
}

void DraftAttachmentModel::removeAt(int index) {
    if (index < 0 || index >= m_items.size()) return;
    beginRemoveRows(QModelIndex(), index, index);
    m_items.removeAt(index);
    endRemoveRows();
    emit countChanged();
}

void DraftAttachmentModel::clear() {
    if (m_items.isEmpty()) return;
    beginRemoveRows(QModelIndex(), 0, int(m_items.size()) - 1);
    m_items.clear();
    endRemoveRows();
    emit countChanged();
}

QString DraftAttachmentModel::urlAt(int index) const {
    return index < 0 || index >= m_items.size() ? QString() : m_items.at(index).url;
}

QStringList DraftAttachmentModel::urls() const {
    QStringList out;
    out.reserve(int(m_items.size()));
    for (const Entry& entry : m_items) out.append(entry.url);
    return out;
}

bool DraftAttachmentModel::isImageAt(int index) const {
    return index >= 0 && index < m_items.size() && m_items.at(index).isImage;
}

int DraftAttachmentModel::indexOfUrl(const QString& url) const {
    for (int i = 0; i < int(m_items.size()); ++i) {
        if (m_items.at(i).url == url) return i;
    }
    return -1;
}

DraftAttachmentModel::Entry DraftAttachmentModel::entryOf(const QVariantMap& row) {
    Entry entry;
    entry.url = row.value(QStringLiteral("url")).toString();
    entry.name = row.value(QStringLiteral("name")).toString();
    entry.isImage = row.value(QStringLiteral("isImage")).toBool();
    entry.isVideo = row.value(QStringLiteral("isVideo")).toBool();
    entry.size = row.value(QStringLiteral("size")).toLongLong();
    return entry;
}

ChatComposerView::ChatComposerView(QObject* parent) : ChatSuggestView(parent) {}

void ChatComposerView::setClient(QObject* client) {
    if (m_client == client) return;
    m_client = client;
    emit clientChanged();
}

void ChatComposerView::setGroupId(const QString& groupId) {
    if (m_groupId == groupId) return;
    m_groupId = groupId;
    emit groupIdChanged();
}

QVariantList ChatComposerView::mentionCandidates(const QString& query, const QString& allHint) const {
    constexpr qsizetype kMaxRows = 50;
    const QString folded = foldForSearch(query);
    QVariantList out;
    const bool allMatches = folded.isEmpty() || QStringLiteral("all").startsWith(folded)
                            || foldForSearch(QStringLiteral("tất cả")).startsWith(folded);
    if (allMatches) {
        out.append(QVariantMap{{QStringLiteral("uid"), QStringLiteral("-1")},
                               {QStringLiteral("name"), QStringLiteral("All")},
                               {QStringLiteral("insertName"), QStringLiteral("All")},
                               {QStringLiteral("avatar"), QString()},
                               {QStringLiteral("hint"), allHint}});
    }
    for (const QVariant& row : membersOf(m_client, m_groupId)) {
        if (out.size() >= kMaxRows) break;
        const QVariantMap member = row.toMap();
        const QString name = member.value(QStringLiteral("name")).toString();
        const QString realName = member.value(QStringLiteral("realName"), name).toString();
        if (member.value(QStringLiteral("isMe")).toBool() || name.isEmpty() || realName.isEmpty()) continue;
        if (!folded.isEmpty()) {
            QString foldedName = member.value(QStringLiteral("foldedName")).toString();
            if (foldedName.isEmpty()) foldedName = foldForSearch(name);
            if (!foldedName.contains(folded)
                && (realName == name || !foldForSearch(realName).contains(folded))) continue;
        }
        out.append(QVariantMap{{QStringLiteral("uid"), member.value(QStringLiteral("id")).toString()},
                               {QStringLiteral("name"), name},
                               {QStringLiteral("insertName"), realName},
                               {QStringLiteral("avatar"), member.value(QStringLiteral("avatar")).toString()},
                               {QStringLiteral("hint"), realName == name ? QString() : realName}});
    }
    return out;
}

bool ChatComposerView::hasQuickMessages() const {
    return !quickMessagesOf(m_client).isEmpty();
}

QVariantList ChatComposerView::quickMatches(const QString& query, int limit) const {
    const QString folded = foldForSearch(query);
    QVariantList out;
    for (const QVariant& row : quickMessagesOf(m_client)) {
        if (out.size() >= limit) break;
        const QVariantMap entry = row.toMap();
        const QString keyword = entry.value(QStringLiteral("keyword")).toString();
        if (!folded.isEmpty() && !foldForSearch(keyword).startsWith(folded)) continue;
        const QString text = entry.value(QStringLiteral("text")).toString();
        out.append(QVariantMap{{QStringLiteral("keyword"), keyword},
                               {QStringLiteral("text"), text},
                               {QStringLiteral("preview"), text.simplified()}});
    }
    return out;
}

bool ChatComposerView::hasDigitRun(const QString& text, int count) const {
    int run = 0;
    for (const QChar c : text) {
        run = (c >= QLatin1Char('0') && c <= QLatin1Char('9')) ? run + 1 : 0;
        if (run >= count) return true;
    }
    return count <= 0;
}

bool ChatComposerView::isPrintableToken(const QString& text) const {
    if (text.isEmpty()) return false;
    for (const QChar c : text) {
        if (c.unicode() < 0x21 || c.unicode() > 0x7e) return false;
    }
    return true;
}

bool ChatComposerView::hasWhitespace(const QString& text) const {
    for (const QChar c : text) {
        if (c.isSpace() || c.unicode() == 0xFEFF) return true;
    }
    return false;
}

}
