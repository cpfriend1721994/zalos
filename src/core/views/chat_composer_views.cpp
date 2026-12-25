#include "views/chat_composer_views.h"

#include "models/rich_composer.h"
#include "models/text_fold.h"
#include "network/gif_library.h"
#include "network/zalo_client.h"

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
    return client->property("quickMessages").toList();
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
        if (!folded.isEmpty()) {
            QString foldedName = member.value(QStringLiteral("foldedName")).toString();
            if (foldedName.isEmpty()) foldedName = Models::foldForSearch(name);
            if (!foldedName.contains(folded)) continue;
        }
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

ChatSuggestController::ChatSuggestController(QObject* parent) : QObject(parent) {
    m_gifTimer.setSingleShot(true);
    m_gifTimer.setInterval(250);
    connect(&m_gifTimer, &QTimer::timeout, this, [this]() {
        if (Network::ZaloClient* zalo = client()) zalo->gifs()->search(m_gifQuery);
    });
}

Network::ZaloClient* ChatSuggestController::client() const {
    return m_source ? qobject_cast<Network::ZaloClient*>(m_source->client()) : nullptr;
}

void ChatSuggestController::setSource(ChatComposerView* source) {
    if (m_source == source) return;
    if (m_source) m_source->disconnect(this);
    m_source = source;
    if (m_source) connect(m_source, &ChatComposerView::clientChanged, this, &ChatSuggestController::bindGifResults);
    bindGifResults();
    emit sourceChanged();
}

void ChatSuggestController::bindGifResults() {
    disconnect(m_gifResults);
    if (Network::ZaloClient* zalo = client())
        m_gifResults = connect(zalo->gifs(), &Network::GifLibrary::resultsChanged, this, &ChatSuggestController::applyGifResults);
}

void ChatSuggestController::applyGifResults() {
    Network::ZaloClient* zalo = client();
    if (!zalo || m_mode != QLatin1String("gif")) return;
    setItems(zalo->gifs()->results());
    setIndex(0);
}

void ChatSuggestController::setIsGroup(bool isGroup) {
    if (m_isGroup == isGroup) return;
    m_isGroup = isGroup;
    emit isGroupChanged();
}

void ChatSuggestController::setAllHint(const QString& allHint) {
    if (m_allHint == allHint) return;
    m_allHint = allHint;
    emit allHintChanged();
}

void ChatSuggestController::setMode(const QString& mode) {
    if (m_mode == mode) return;
    m_mode = mode;
    emit modeChanged();
}

void ChatSuggestController::setItems(const QVariantList& items) {
    if (m_items.isEmpty() && items.isEmpty()) return;
    m_items = items;
    emit itemsChanged();
}

void ChatSuggestController::setIndex(int index) {
    if (m_index == index) return;
    m_index = index;
    emit indexChanged();
}

void ChatSuggestController::invalidate() {
    m_lastText.clear();
    m_lastCursor = -1;
}

void ChatSuggestController::close() {
    if (m_mode.isEmpty() && m_items.isEmpty() && m_start < 0) return;
    setMode(QString());
    setItems(QVariantList());
    m_start = -1;
    setIndex(0);
    invalidate();
}

void ChatSuggestController::update(const QString& composed, int cursor) {
    if (composed == m_lastText && cursor == m_lastCursor) return;
    m_lastText = composed;
    m_lastCursor = cursor;
    if (!m_source) return;
    const QString before = composed.left(std::clamp<qsizetype>(cursor, 0, composed.size()));
    if (m_source->gifMatch(before)) {
        Network::ZaloClient* zalo = client();
        m_gifQuery = m_source->gifQuery(before);
        setMode(QStringLiteral("gif"));
        m_start = 0;
        setIndex(0);
        setItems(zalo ? zalo->gifs()->results() : QVariantList());
        m_gifTimer.start();
        return;
    }
    const int mentionAt = m_isGroup ? m_source->mentionStart(before) : -1;
    if (mentionAt >= 0) {
        setItems(m_source->mentionCandidates(m_source->mentionQuery(before), m_allHint));
        setMode(QStringLiteral("mention"));
        m_start = mentionAt;
        setIndex(0);
        return;
    }
    if (m_source->quickMatch(before) && m_source->hasQuickMessages()) {
        setItems(m_source->quickMatches(m_source->quickQuery(before), 8));
        setMode(QStringLiteral("quick"));
        m_start = 0;
        setIndex(0);
        return;
    }
    close();
}

void ChatSuggestController::accept(int at, const QString& composed, int cursor) {
    if (at < 0 || at >= count() || !m_source) return;
    const QVariantMap item = m_items.at(at).toMap();
    Network::ZaloClient* zalo = client();
    if (zalo) zalo->composer()->resetPreedit();
    const QString tail = composed.mid(std::clamp<qsizetype>(cursor, 0, composed.size()));
    if (m_mode == QLatin1String("mention")) {
        const QString label = QStringLiteral("@") + item.value(QStringLiteral("name")).toString();
        const QString head = composed.left(std::clamp<qsizetype>(m_start, 0, composed.size()));
        emit textReplaced(head + label + QLatin1Char(' ') + tail, m_start + int(label.size()) + 1);
        m_source->addMentionPick(item.value(QStringLiteral("uid")).toString(), label);
    } else if (m_mode == QLatin1String("quick")) {
        const QString text = item.value(QStringLiteral("text")).toString();
        emit textReplaced(text, int(text.size()));
    } else if (m_mode == QLatin1String("gif")) {
        emit textReplaced(tail, -1);
        if (zalo) zalo->sendGifFromUrl(item.value(QStringLiteral("url")).toString());
    }
    close();
}

}
