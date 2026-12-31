#include "models/message_model_internal.h"

#include "base/file_name_policy.h"

#include <QSet>
#include <QUrl>
#include <algorithm>

namespace Zalos::Core::Models {

namespace {

const QString& groupLayoutIdOf(const MessageItem& m) {
    if (!m.layoutIdCached) {
        m.layoutIdCache = m.extra().value(QStringLiteral("groupLayoutId")).toString();
        m.layoutIdCached = true;
    }
    return m.layoutIdCache;
}

bool hasVisibleCaption(const MessageItem& item) {
    return item.captionCache >= 0 ? item.captionCache > 0 : !Detail::displayText(item).isEmpty();
}

bool isPlayableVideoFile(const MessageItem& m) {
    if (m.type() != MessageType::File) return false;
    if (Zalos::Core::FileNamePolicy::isVideoName(m.text)) return true;
    const QString urlPath = QUrl(m.href().isEmpty() ? m.mediaUrl() : m.href()).path();
    return Zalos::Core::FileNamePolicy::isVideoName(urlPath);
}

QString fullMediaUrlOf(const MessageItem& m) {
    const QString animUrl = m.extra().value(QStringLiteral("animatedUrl")).toString();
    if (!animUrl.isEmpty()) return animUrl;
    return m.href().isEmpty() ? m.mediaUrl() : m.href();
}

bool isMediaEntry(const MessageItem& m) {
    const bool isVideoFile = isPlayableVideoFile(m);
    if ((m.type() != MessageType::Image && m.type() != MessageType::Video && !isVideoFile)
        || m.isRecalled) {
        return false;
    }
    return !fullMediaUrlOf(m).isEmpty();
}

}

bool MessageModel::isRunTile(int row) const {
    if (row < 0 || row >= m_items.size()) return false;
    const auto& m = m_items.at(row);
    if (m.isRecalled || !m.quoteText().isEmpty()) return false;
    if (!m_unreadMarkerId.isEmpty() && m.id == m_unreadMarkerId) return false;
    return m.type() == MessageType::Sticker
        || (m.type() == MessageType::Image && !hasVisibleCaption(m));
}

bool MessageModel::runPairsWithPrevious(int idx) const {
    if (idx <= 0 || idx >= m_items.size() || !isRunTile(idx) || !isRunTile(idx - 1)) return false;
    const auto& a = m_items.at(idx - 1);
    const auto& b = m_items.at(idx);
    const QString& layoutA = groupLayoutIdOf(a);
    const QString& layoutB = groupLayoutIdOf(b);
    if (!layoutA.isEmpty() && !layoutB.isEmpty()) return layoutA == layoutB && a.senderId == b.senderId;
    return a.senderId == b.senderId && a.isMine == b.isMine && b.ts - a.ts <= kMediaRunGapMs && b.ts >= a.ts
           && Detail::localDay(a) == Detail::localDay(b);
}

bool MessageModel::joinsPrevious(int row) const {
    if (!runPairsWithPrevious(row)) return false;
    return ((row - runStartOf(row)) % 16) != 0;
}

int MessageModel::runStartOf(int row) const {
    if (m_runStarts.size() < m_items.size()) {
        const int old = m_runStarts.size();
        m_runStarts.resize(m_items.size());
        std::fill(m_runStarts.begin() + old, m_runStarts.end(), -1);
    }
    int cur = row;
    int start = cur;
    for (;;) {
        if (m_runStarts[cur] >= 0) {
            start = m_runStarts[cur];
            break;
        }
        if (cur == 0 || !runPairsWithPrevious(cur)) {
            start = cur;
            break;
        }
        --cur;
    }
    for (int r = cur; r <= row; ++r) m_runStarts[r] = start;
    return start;
}

void MessageModel::resetRunStarts(int fromRow) {
    if (fromRow < m_runStarts.size()) m_runStarts.resize(qMax(0, fromRow));
}

void MessageModel::refreshRunsAround(int row) {
    if (m_items.isEmpty()) return;
    const int last = int(m_items.size()) - 1;
    int from = runStartOf(qBound(0, row, last));
    int to = qBound(0, row, last);
    while (to < last && runPairsWithPrevious(to + 1)) ++to;
    from = qMax(0, qMin(from, row - 1));
    to = qMin(last, qMax(to, row + 1));
    emit dataChanged(index(from), index(to), {MediaRunRole, InMediaRunRole, RunHeadRole, LastInGroupRole});
}

int MessageModel::mediaIndexOf(const QString& msgId) const {
    int idx = 0;
    for (const auto& m : m_items) {
        if (!isMediaEntry(m)) continue;
        if (m.id == msgId) return idx;
        ++idx;
    }
    return -1;
}

QVector<int> MessageModel::albumRows(const QString& msgId) const {
    const int row = rowOfMessage(msgId);
    if (row < 0) return {};
    QVector<int> rows;
    const MessageItem& anchor = m_items.at(row);
    const QString layout = groupLayoutIdOf(anchor);
    if (!layout.isEmpty()) {
        int first = row;
        while (first > 0 && m_items.at(first - 1).senderId == anchor.senderId
               && groupLayoutIdOf(m_items.at(first - 1)) == layout) {
            --first;
        }
        int last = row;
        while (last + 1 < m_items.size() && m_items.at(last + 1).senderId == anchor.senderId
               && groupLayoutIdOf(m_items.at(last + 1)) == layout) {
            ++last;
        }
        rows.reserve(last - first + 1);
        for (int r = first; r <= last; ++r) rows.append(r);
        return rows;
    }
    int first = row;
    while (first > 0 && joinsPrevious(first)) --first;
    int last = row;
    while (last + 1 < m_items.size() && joinsPrevious(last + 1)) ++last;
    rows.reserve(last - first + 1);
    for (int r = first; r <= last; ++r) rows.append(r);
    return rows;
}

QStringList MessageModel::albumIds(const QString& msgId) const {
    const int row = rowOfMessage(msgId);
    if (row < 0 || m_items.at(row).type() != MessageType::Image) return {};
    QStringList ids;
    for (const int r : albumRows(msgId)) {
        const MessageItem& m = m_items.at(r);
        if (m.type() == MessageType::Image && !m.isRecalled) ids.append(m.id);
    }
    return ids;
}

bool MessageModel::isPickable(const MessageItem& item) {
    return (actionsFor(item) & ActionMenu) != 0
           && (!item.id.startsWith(QLatin1String("local-")) || item.type() == MessageType::Call);
}

QStringList MessageModel::pickIds(const QString& msgId) const {
    QStringList ids;
    for (const int r : albumRows(msgId)) {
        if (isPickable(m_items.at(r))) ids.append(m_items.at(r).id);
    }
    return ids;
}

QStringList MessageModel::pickRange(const QString& fromId, const QString& toId) const {
    const int from = rowOfMessage(fromId);
    const int to = rowOfMessage(toId);
    if (from < 0 || to < 0) return {};
    QStringList ids = pickIds(fromId);
    const int step = to < from ? -1 : 1;
    for (int r = from; r != to; r += step) {
        if (isPickable(m_items.at(r))) ids.append(m_items.at(r).id);
    }
    ids.append(pickIds(toId));
    ids.removeDuplicates();
    return ids;
}

QStringList MessageModel::albumUrls(const QString& msgId) const {
    QStringList urls;
    for (const int r : albumRows(msgId)) {
        const MessageItem& m = m_items.at(r);
        if (m.type() != MessageType::Image || m.isRecalled) continue;
        const QString url = fullMediaUrlOf(m);
        if (!url.isEmpty()) urls.append(url);
    }
    return urls;
}

QVariantList MessageModel::saveItems(const QStringList& msgIds) const {
    const QSet<QString> wanted(msgIds.cbegin(), msgIds.cend());
    QVariantList out;
    for (const auto& m : m_items) {
        if (m.isRecalled || !wanted.contains(m.id)) continue;
        const bool isFile = m.type() == MessageType::File;
        const QString url = fullMediaUrlOf(m);
        if (url.isEmpty() || (!isFile && !isMediaEntry(m))) continue;
        out.append(QVariantMap{{"url", url}, {"isVideo", m.type() == MessageType::Video},
                               {"isFile", isFile}, {"name", isFile ? m.text : QString()}});
    }
    return out;
}

QVariantList MessageModel::mediaItems() const {
    QVariantList out;
    for (const auto& m : m_items) {
        if (!isMediaEntry(m)) continue;
        const bool isVideoFile = isPlayableVideoFile(m);
        const QString animUrl = m.extra().value(QStringLiteral("animatedUrl")).toString();
        const QString full = fullMediaUrlOf(m);
        QString sName = m.senderName;
        if (sName.isEmpty() && !m.isMine && m_senderResolver && !m.senderId.isEmpty()
            && m.senderId != QLatin1String("0") && m.senderId != QLatin1String("system")) {
            sName = m_senderResolver(m.senderId).first;
        }
        out.append(QVariantMap{{"msgId", m.id}, {"url", full}, {"thumb", isVideoFile ? QString() : m.mediaUrl()},
                               {"senderName", sName}, {"isMine", m.isMine}, {"ts", m.ts},
                               {"isVideo", m.type() == MessageType::Video || isVideoFile},
                               {"animated", !animUrl.isEmpty()}});
    }
    return out;
}

}
