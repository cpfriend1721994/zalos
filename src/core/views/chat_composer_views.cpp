#include "views/chat_composer_views.h"

#include "models/text_fold.h"

#include <QMetaObject>
#include <QObject>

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
    return client->property("quickMessages").toList();
}

}

DraftAttachmentModel::DraftAttachmentModel(QObject* parent) : QAbstractListModel(parent) {}

int DraftAttachmentModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant DraftAttachmentModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) return {};
    const Entry& entry = m_items.at(index.row());
    switch (role) {
    case UrlRole: return entry.url;
    case NameRole: return entry.name;
    case IsImageRole: return entry.isImage;
    case IsVideoRole: return entry.isVideo;
    case FileSizeRole: return entry.size;
    default: return {};
    }
}

QHash<int, QByteArray> DraftAttachmentModel::roleNames() const {
    return {{UrlRole, "url"}, {NameRole, "name"}, {IsImageRole, "isImage"}, {IsVideoRole, "isVideo"},
            {FileSizeRole, "fileSize"}};
}

void DraftAttachmentModel::addRow(const QVariantMap& row) {
    const QString url = row.value(QStringLiteral("url")).toString();
    if (url.isEmpty() || containsUrl(url)) return;
    const int at = int(m_items.size());
    beginInsertRows(QModelIndex(), at, at);
    appendEntry(row);
    endInsertRows();
    emit countChanged();
}

void DraftAttachmentModel::addRows(const QVariantList& rows) {
    for (const QVariant& row : rows) addRow(row.toMap());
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

bool DraftAttachmentModel::containsUrl(const QString& url) const {
    for (const Entry& entry : m_items) {
        if (entry.url == url) return true;
    }
    return false;
}

void DraftAttachmentModel::appendEntry(const QVariantMap& row) {
    Entry entry;
    entry.url = row.value(QStringLiteral("url")).toString();
    entry.name = row.value(QStringLiteral("name")).toString();
    entry.isImage = row.value(QStringLiteral("isImage")).toBool();
    entry.isVideo = row.value(QStringLiteral("isVideo")).toBool();
    entry.size = row.value(QStringLiteral("size")).toLongLong();
    m_items.append(entry);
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
    const QString folded = Models::foldForSearch(query);
    QVariantList out;
    const bool allMatches = folded.isEmpty() || QStringLiteral("all").startsWith(folded)
                            || Models::foldForSearch(QStringLiteral("tất cả")).startsWith(folded);
    if (allMatches) {
        out.append(QVariantMap{{QStringLiteral("uid"), QStringLiteral("-1")},
                               {QStringLiteral("name"), QStringLiteral("All")},
                               {QStringLiteral("avatar"), QString()},
                               {QStringLiteral("hint"), allHint}});
    }
    for (const QVariant& row : membersOf(m_client, m_groupId)) {
        if (out.size() >= kMaxRows) break;
        const QVariantMap member = row.toMap();
        const QString name = member.value(QStringLiteral("name")).toString();
        if (member.value(QStringLiteral("isMe")).toBool() || name.isEmpty()) continue;
        if (!folded.isEmpty() && !Models::foldForSearch(name).contains(folded)) continue;
        out.append(QVariantMap{{QStringLiteral("uid"), member.value(QStringLiteral("id")).toString()},
                               {QStringLiteral("name"), name},
                               {QStringLiteral("avatar"), member.value(QStringLiteral("avatar")).toString()},
                               {QStringLiteral("hint"), QString()}});
    }
    return out;
}

bool ChatComposerView::hasQuickMessages() const {
    return !quickMessagesOf(m_client).isEmpty();
}

QVariantList ChatComposerView::quickMatches(const QString& query, int limit) const {
    const QString folded = Models::foldForSearch(query);
    QVariantList out;
    for (const QVariant& row : quickMessagesOf(m_client)) {
        if (out.size() >= limit) break;
        const QVariantMap entry = row.toMap();
        const QString keyword = entry.value(QStringLiteral("keyword")).toString();
        if (!folded.isEmpty() && !Models::foldForSearch(keyword).startsWith(folded)) continue;
        const QString text = entry.value(QStringLiteral("text")).toString();
        out.append(QVariantMap{{QStringLiteral("keyword"), keyword},
                               {QStringLiteral("text"), text},
                               {QStringLiteral("preview"), text.simplified()}});
    }
    return out;
}

void ChatComposerView::addMentionPick(const QString& uid, const QString& label) {
    m_mentionPicks.append(MentionPick{uid, label});
}

void ChatComposerView::clearMentionPicks() {
    m_mentionPicks.clear();
}

QVariantList ChatComposerView::collectMentions(const QString& text) const {
    QVariantList out;
    QList<qsizetype> used;
    for (const MentionPick& pick : m_mentionPicks) {
        qsizetype from = 0;
        while (true) {
            const qsizetype pos = text.indexOf(pick.label, from);
            if (pos < 0) break;
            if (!used.contains(pos)) {
                used.append(pos);
                out.append(QVariantMap{{QStringLiteral("uid"), pick.uid},
                                       {QStringLiteral("pos"), int(pos)},
                                       {QStringLiteral("len"), int(pick.label.size())}});
                break;
            }
            from = pos + 1;
        }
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
