#include "models/message_model_internal.h"

#include "models/message_merge.h"

#include <QScopeGuard>
#include <algorithm>
#include <iterator>

namespace Zalos::Core::Models {

void MessageModel::recomputeLastMineRow() {
    m_lastMineRow = -1;
    for (int r = int(m_items.size()) - 1; r >= 0; --r) {
        if (m_items.at(r).isMine) {
            m_lastMineRow = r;
            break;
        }
    }
}

void MessageModel::reindexActiveRows(int from, int to) {
    from = qMax(0, from);
    to = qMin(int(m_items.size()) - 1, to);
    for (int i = from; i <= to; ++i) {
        const MessageItem& m = m_items.at(i);
        if (!m.id.isEmpty()) m_activeRowById.insert_or_assign(m.id, i);
        if (!m.cliMsgId.isEmpty() && m.cliMsgId != QLatin1String("0")) m_activeRowByCliId.insert_or_assign(m.cliMsgId, i);
    }
}

bool MessageModel::moveRowsIntoOrder(const QVector<int>& changedRows) {
    const int n = int(m_items.size());
    QVector<int> moved = changedRows;
    std::sort(moved.begin(), moved.end());
    moved.erase(std::unique(moved.begin(), moved.end()), moved.end());
    if (moved.isEmpty() || moved.size() > kMaxRowMoves || moved.first() < 0 || moved.last() >= n) return false;
    QVector<bool> isMoved(n, false);
    for (int r : std::as_const(moved)) isMoved[r] = true;
    QVector<int> fixed;
    fixed.reserve(n - moved.size());
    for (int r = 0; r < n; ++r) {
        if (isMoved.at(r)) continue;
        if (!fixed.isEmpty() && m_items.at(r).ts < m_items.at(fixed.last()).ts) return false;
        fixed.append(r);
    }
    const auto before = [this](int a, int b) {
        const qint64 ta = m_items.at(a).ts;
        const qint64 tb = m_items.at(b).ts;
        return ta < tb || (ta == tb && a < b);
    };
    std::sort(moved.begin(), moved.end(), before);
    QVector<int> target;
    target.reserve(n);
    std::merge(fixed.cbegin(), fixed.cend(), moved.cbegin(), moved.cend(), std::back_inserter(target), before);
    QVector<int> rowOf(n);
    QVector<int> origAt(n);
    for (int r = 0; r < n; ++r) {
        rowOf[r] = r;
        origAt[r] = r;
    }
    StringSet touchedIds;
    const auto touch = [&](int row) {
        if (row >= 0 && row < n) touchedIds.insert(m_items.at(row).id);
    };
    touch(m_lastMineRow);
    int minRow = n;
    for (int p = 0; p < n; ++p) {
        const int orig = target.at(p);
        if (!isMoved.at(orig)) continue;
        const int src = rowOf.at(orig);
        const int anchor = p == 0 ? -1 : rowOf.at(target.at(p - 1));
        if (src == anchor + 1) continue;
        const int dest = anchor + 1;
        const int finalRow = src < dest ? dest - 1 : dest;
        touch(src - 1);
        touch(src + 1);
        beginMoveRows(QModelIndex(), src, src, QModelIndex(), dest);
        m_items.move(src, finalRow);
        const int lo = qMin(src, finalRow);
        const int hi = qMax(src, finalRow);
        origAt.move(src, finalRow);
        for (int r = lo; r <= hi; ++r) rowOf[origAt.at(r)] = r;
        reindexActiveRows(lo, hi);
        minRow = qMin(minRow, lo);
        resetRunStarts(lo);
        recomputeLastMineRow();
        endMoveRows();
        touch(finalRow - 1);
        touch(finalRow);
        touch(finalRow + 1);
    }
    if (minRow >= n) return true;
    touch(m_lastMineRow);
    QVector<int> rows;
    rows.reserve(touchedIds.size() + 2);
    for (const QString& id : std::as_const(touchedIds)) {
        const int row = denseValue(m_activeRowById, id, -1);
        if (row >= 0 && row < n) rows.append(row);
    }
    std::sort(rows.begin(), rows.end());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
    for (int row : std::as_const(rows)) {
        emit dataChanged(index(row), index(row),
                         {FirstInGroupRole, LastInGroupRole, DateSeparatorRole, ShowStatusRole, UnreadMarkerRole});
    }
    for (int row : std::as_const(rows)) refreshRunsAround(row);
    return true;
}

void MessageModel::rebuildActiveIndex() {
    m_activeRowById.clear();
    m_activeRowByCliId.clear();
    m_activeRowById.reserve(m_items.size());
    for (int i = 0; i < m_items.size(); ++i) {
        const MessageItem& m = m_items.at(i);
        if (!m.id.isEmpty()) m_activeRowById.insert_or_assign(m.id, i);
        if (!m.cliMsgId.isEmpty() && m.cliMsgId != QLatin1String("0")) {
            m_activeRowByCliId.insert_or_assign(m.cliMsgId, i);
        }
    }
}

int MessageModel::activeRowOf(const QString& msgId) const {
    if (msgId.isEmpty()) return -1;
    const auto it = m_activeRowById.find(msgId);
    if (it != m_activeRowById.end()) return it->second;
    return denseValue(m_activeRowByCliId, msgId, -1);
}

struct MessageModel::MergeBatch {
    QVector<MessageItem>& base;
    const int baseSize;
    const bool active;
    StringMap<int>& byId;
    StringMap<int>& byCliId;
    QVector<MessageItem> added;
    QVector<int> movedRows;
    bool needSort{false};
    bool baseMoved{false};

    int count() const { return baseSize + int(added.size()); }
    bool shown(int row) const { return active && row < baseSize; }
    MessageItem& at(int row) { return row < baseSize ? base[row] : added[row - baseSize]; }
    MergeRows rows() const { return {base, added}; }
};

void MessageModel::noteTimeChange(MergeBatch& batch, int row) {
    const qint64 ts = batch.at(row).ts;
    if (row < batch.baseSize) {
        batch.movedRows.append(row);
        if (batch.active) refreshTimeAround(row);
    }
    if ((row > 0 && ts < batch.at(row - 1).ts) || (row + 1 < batch.count() && ts > batch.at(row + 1).ts)) {
        batch.needSort = true;
        if (row < batch.baseSize) batch.baseMoved = true;
    }
}

void MessageModel::settleTime(MergeBatch& batch, int row, qint64 oldTs, bool wasProvisional) {
    const qint64 ts = batch.at(row).ts;
    const QString timeStr = batch.at(row).timeStr;
    for (int r = row + 1; wasProvisional && ts > oldTs && r < batch.count(); ++r) {
        MessageItem& later = batch.at(r);
        if (later.tsOrigin != TsOrigin::Provisional) break;
        if (later.ts >= ts) continue;
        later.adoptTime(ts, timeStr);
        noteTimeChange(batch, r);
    }
    noteTimeChange(batch, row);
}

void MessageModel::enrichKnownRow(MergeBatch& batch, int row, const MessageItem& incoming) {
    const QString key = QStringLiteral("animatedUrl");
    MessageItem& known = batch.at(row);
    const QString animated = incoming.extra.value(key).toString();
    if (!animated.isEmpty() && known.extra.value(key).toString().isEmpty()) {
        known.extra.insert(key, animated);
        known.invalidateDerived();
        if (batch.shown(row)) {
            emit dataChanged(index(row), index(row), {ExtraRole, MediaRunRole, LayoutFlagsRole});
            refreshRunsAround(row);
        }
    }
    if (!known.isMine || !incoming.isMine || incoming.ts <= 0 || incoming.tsOrigin <= known.tsOrigin) return;
    if (incoming.tsOrigin != TsOrigin::Server && incoming.ts == known.ts) return;
    const qint64 oldTs = known.ts;
    const bool wasProvisional = known.tsOrigin == TsOrigin::Provisional;
    known.tsOrigin = incoming.tsOrigin;
    if (incoming.ts == oldTs) return;
    known.adoptTime(incoming.ts, incoming.timeStr);
    settleTime(batch, row, oldTs, wasProvisional);
}

void MessageModel::replaceRow(MergeBatch& batch, int row, const MessageItem& incoming) {
    MessageItem& existing = batch.at(row);
    MessageItem merged = mergedMessage(existing, incoming);
    const QString oldId = existing.id;
    const QString oldCliId = hasClientId(existing) ? existing.cliMsgId : QString();
    const qint64 oldTs = existing.ts;
    const bool wasProvisional = existing.tsOrigin == TsOrigin::Provisional;
    batch.byId.erase(oldId);
    batch.byId.insert_or_assign(merged.id, row);
    existing = std::move(merged);
    existing.invalidateDerived();
    if (batch.active) resetRunStarts(row);
    if (batch.shown(row)) {
        if (!oldCliId.isEmpty()) batch.byCliId.erase(oldCliId);
        if (hasClientId(existing)) batch.byCliId.insert_or_assign(existing.cliMsgId, row);
    }
    if (oldId != existing.id) m_richTextLru.remove(oldId);
    if (batch.shown(row)) {
        emit dataChanged(index(row), index(row));
        refreshRunsAround(row);
    }
    if (existing.ts != oldTs) settleTime(batch, row, oldTs, wasProvisional);
}

void MessageModel::addRow(MergeBatch& batch, const MessageItem& incoming) {
    const int row = batch.count();
    batch.byId.insert_or_assign(incoming.id, row);
    if (hasClientId(incoming)) batch.byCliId.insert_or_assign(incoming.cliMsgId, row);
    if (row > 0 && incoming.ts < batch.rows().at(row - 1).ts) batch.needSort = true;
    batch.added.append(incoming);
    batch.added.last().invalidateDerived();
}

void MessageModel::mergeMessages(const QString& convId, const QVector<MessageItem>& items) {
    if (items.isEmpty()) return;
    if (items.size() == 1) {
        const MessageItem& m = items.constFirst();
        if (m.id.isEmpty()) return;
        const bool hasPoll = m.messageType == QLatin1String("poll");
        const auto pollCards = qScopeGuard([this, hasPoll, &convId]() {
            if (hasPoll) refreshPollCards(convId);
        });
        const bool active = !convId.isEmpty() && m_currentConvId == convId;
        if (active) {
            const auto known = m_activeRowById.find(m.id);
            const int cliRow = (known == m_activeRowById.end() && hasClientId(m))
                                   ? denseValue(m_activeRowByCliId, m.cliMsgId, -1)
                                   : -1;
            const QVector<MessageItem> noAdded;
            const int echoRow = (known == m_activeRowById.end() && cliRow < 0)
                                    ? localEchoRow(MergeRows{m_items, noAdded}, m)
                                    : -1;
            if (known == m_activeRowById.end() && cliRow < 0 && echoRow < 0
                && (m_items.isEmpty() || m.ts >= m_items.constLast().ts)) {
                MessageItem copy = m;
                copy.invalidateDerived();
                appendRows({std::move(copy)});
                if (m_pendingUnread > 0) placeUnreadMarker();
                return;
            }
        } else {
            QVector<MessageItem>& base = threadFor(convId);
            const bool hasCli = hasClientId(m);
            int matchRow = -1;
            bool matchIsId = false;
            for (int i = 0; i < base.size(); ++i) {
                const MessageItem& cur = base.at(i);
                if (cur.id == m.id) {
                    matchRow = i;
                    matchIsId = true;
                    break;
                }
                if (hasCli && cur.cliMsgId == m.cliMsgId) {
                    matchRow = i;
                    break;
                }
            }
            if (matchRow < 0) {
                const QVector<MessageItem> noAdded;
                matchRow = localEchoRow(MergeRows{base, noAdded}, m);
            }
            if (matchRow < 0 || (!matchIsId && !isLocalEcho(base.at(matchRow).id)
                                 && base.at(matchRow).senderId != m.senderId)) {
                MessageItem copy = m;
                copy.invalidateDerived();
                const bool needSort = !base.isEmpty() && copy.ts < base.constLast().ts;
                base.append(std::move(copy));
                if (needSort) std::stable_sort(base.begin(), base.end(), Detail::earlier);
                return;
            }
        }
    }
    const bool hasPoll = std::any_of(items.cbegin(), items.cend(),
                                     [](const MessageItem& m) { return m.messageType == QLatin1String("poll"); });
    const auto pollCards = qScopeGuard([this, hasPoll, &convId]() {
        if (hasPoll) refreshPollCards(convId);
    });
    const bool active = !convId.isEmpty() && m_currentConvId == convId;
    QVector<MessageItem>& base = threadFor(convId);
    StringMap<int> storedById;
    StringMap<int> storedByCliId;
    if (!active) {
        storedById.reserve(base.size());
        for (int i = 0; i < base.size(); ++i) {
            const MessageItem& m = base.at(i);
            storedById.insert_or_assign(m.id, i);
            if (hasClientId(m)) storedByCliId.insert_or_assign(m.cliMsgId, i);
        }
    }
    MergeBatch batch{base, int(base.size()), active, active ? m_activeRowById : storedById, active ? m_activeRowByCliId : storedByCliId, {}, {}};
    for (const MessageItem& m : items) {
        if (m.id.isEmpty()) continue;
        if (const auto known = batch.byId.find(m.id); known != batch.byId.end()) {
            enrichKnownRow(batch, known->second, m);
            continue;
        }
        int row = hasClientId(m) ? denseValue(batch.byCliId, m.cliMsgId, -1) : -1;
        if (row < 0) row = localEchoRow(batch.rows(), m);
        const bool replaces = row >= 0 && (isLocalEcho(batch.rows().at(row).id) || batch.rows().at(row).senderId == m.senderId);
        if (replaces) replaceRow(batch, row, m);
        else addRow(batch, m);
    }
    if (batch.added.isEmpty() && !batch.needSort) return;
    if (active) {
        showMerged(batch);
        return;
    }
    base.append(std::move(batch.added));
    if (batch.needSort) std::stable_sort(base.begin(), base.end(), Detail::earlier);
}

void MessageModel::showMerged(MergeBatch& batch) {
    const auto marker = qScopeGuard([this]() {
        if (m_pendingUnread > 0) placeUnreadMarker();
    });
    if (batch.baseMoved && moveRowsIntoOrder(batch.movedRows)) {
        batch.baseMoved = false;
        batch.needSort = !continuesInOrder(m_items, batch.added);
        if (batch.added.isEmpty()) return;
    }
    if (!batch.needSort) {
        appendRows(std::move(batch.added));
        return;
    }
    std::stable_sort(batch.added.begin(), batch.added.end(), Detail::earlier);
    QVector<MessageItem> sorted;
    sorted.reserve(batch.count());
    sorted.append(m_items);
    sorted.append(batch.added);
    if (batch.baseMoved) std::stable_sort(sorted.begin(), sorted.end(), Detail::earlier);
    else std::inplace_merge(sorted.begin(), sorted.begin() + batch.baseSize, sorted.end(), Detail::earlier);

    const qsizetype extra = sorted.size() - m_items.size();
    if (!batch.baseMoved && sameIdsFrom(m_items, sorted, 0)) appendRows(sorted.mid(m_items.size()));
    else if (extra > 0 && sameIdsFrom(m_items, sorted, extra)) prependRows(std::move(sorted), int(extra));
    else if (batch.baseMoved || !insertRuns(batch.added)) resetRows(std::move(sorted));
}

void MessageModel::prependRows(QVector<MessageItem> sorted, int count) {
    beginInsertRows(QModelIndex(), 0, count - 1);
    resetRunStarts(0);
    m_items = std::move(sorted);
    recomputeLastMineRow();
    rebuildActiveIndex();
    endInsertRows();
    if (count >= m_items.size()) return;
    emit dataChanged(index(count), index(count), {FirstInGroupRole, DateSeparatorRole});
    refreshRunsAround(count);
    emit olderPrepended(count);
}

void MessageModel::insertRowsAt(int at, QVector<MessageItem> added) {
    const int count = int(added.size());
    const int prevMine = m_lastMineRow;
    beginInsertRows(QModelIndex(), at, at + count - 1);
    resetRunStarts(at);
    m_items.insert(at, count, MessageItem());
    std::move(added.begin(), added.end(), m_items.begin() + at);
    recomputeLastMineRow();
    rebuildActiveIndex();
    endInsertRows();
    if (at > 0) emit dataChanged(index(at - 1), index(at - 1), {LastInGroupRole});
    emit dataChanged(index(at + count), index(at + count), {FirstInGroupRole, DateSeparatorRole});
    if (prevMine >= 0 && prevMine < at && m_lastMineRow >= at) {
        emit dataChanged(index(prevMine), index(prevMine), {ShowStatusRole});
    }
    refreshRunsAround(at);
    refreshRunsAround(at + count);
    if (at == 0) emit olderPrepended(count);
}

bool MessageModel::insertRuns(const QVector<MessageItem>& added) {
    struct Run {
        int at;
        qsizetype from;
        qsizetype count;
    };
    QVector<Run> runs;
    auto place = m_items.cbegin();
    for (qsizetype i = 0; i < added.size(); ++i) {
        place = std::upper_bound(place, m_items.cend(), added.at(i), Detail::earlier);
        const int at = int(place - m_items.cbegin());
        if (!runs.isEmpty() && runs.constLast().at == at) ++runs.last().count;
        else runs.append({at, i, 1});
        if (runs.size() > kMaxInsertRuns) return false;
    }
    rebuildActiveIndex();
    for (auto run = runs.crbegin(); run != runs.crend(); ++run) {
        QVector<MessageItem> rows = added.mid(run->from, run->count);
        if (run->at == m_items.size()) appendRows(std::move(rows));
        else insertRowsAt(run->at, std::move(rows));
    }
    return true;
}

void MessageModel::appendRows(QVector<MessageItem> added) {
    const int before = int(m_items.size());
    const int prevMine = m_lastMineRow;
    beginInsertRows(QModelIndex(), before, before + int(added.size()) - 1);
    m_items.append(std::move(added));
    for (int row = before; row < m_items.size(); ++row) {
        const MessageItem& item = m_items.at(row);
        if (!item.id.isEmpty()) m_activeRowById.insert_or_assign(item.id, row);
        if (hasClientId(item)) m_activeRowByCliId.insert_or_assign(item.cliMsgId, row);
    }
    recomputeLastMineRow();
    endInsertRows();
    if (before > 0) {
        emit dataChanged(index(before - 1), index(before - 1), {LastInGroupRole});
        if (prevMine >= 0 && prevMine != m_lastMineRow && prevMine < m_items.size()) {
            emit dataChanged(index(prevMine), index(prevMine), {ShowStatusRole});
        }
        refreshRunsAround(before);
    }
    int incoming = 0;
    bool outgoing = false;
    for (int row = before; row < m_items.size(); ++row) {
        const MessageItem& item = m_items.at(row);
        if (!item.isMine && item.messageType != QLatin1String("system")) ++incoming;
        if (item.isMine && item.status == QLatin1String("sending") && isLocalEcho(item.id)) outgoing = true;
    }
    if (incoming > 0) emit incomingAppended(incoming);
    if (outgoing) emit outgoingAppended();
}

void MessageModel::resetRows(QVector<MessageItem> sorted) {
    beginResetModel();
    resetRunStarts(0);
    m_items = std::move(sorted);
    recomputeLastMineRow();
    rebuildActiveIndex();
    endResetModel();
}

void MessageModel::setUnreadMarker(const QString& convId, int unreadCount) {
    if (convId != m_currentConvId) return;
    clearUnreadMarker();
    m_pendingUnread = qMax(0, unreadCount);
    if (m_pendingUnread > 0) placeUnreadMarker();
}

void MessageModel::clearUnreadMarker() {
    m_pendingUnread = 0;
    if (m_unreadMarkerId.isEmpty()) return;
    const QString old = m_unreadMarkerId;
    m_unreadMarkerId.clear();
    resetRunStarts(0);
    const int row = denseValue(m_activeRowById, old, -1);
    if (row >= 0 && row < m_items.size()) {
        emit dataChanged(index(row), index(row), {UnreadMarkerRole});
    }
    emit unreadMarkerChanged(-1);
}

void MessageModel::placeUnreadMarker() {
    int seen = 0;
    for (int row = m_items.size() - 1; row >= 0; --row) {
        const MessageItem& item = m_items.at(row);
        if (item.isMine || item.messageType == QLatin1String("system")) continue;
        if (++seen < m_pendingUnread) continue;
        m_pendingUnread = 0;
        m_unreadMarkerId = item.id;
        resetRunStarts(0);
        emit dataChanged(index(row), index(row), {UnreadMarkerRole});
        emit unreadMarkerChanged(row);
        return;
    }
}

int MessageModel::unreadMarkerRow() const {
    if (m_unreadMarkerId.isEmpty()) return -1;
    const int row = denseValue(m_activeRowById, m_unreadMarkerId, -1);
    return (row >= 0 && row < m_items.size()) ? row : -1;
}

void MessageModel::confirmMessage(const QString& convId, const QString& localId, const QString& serverId) {
    const bool active = m_currentConvId == convId;
    const bool alreadyPresent = active
        ? m_activeRowById.contains(serverId)
        : std::any_of(threadOf(convId).cbegin(), threadOf(convId).cend(),
                      [&](const MessageItem& m) { return m.id == serverId; });
    if (alreadyPresent) {
        removeMessage(convId, localId);
        return;
    }
    if (!active) {
        for (auto& m : threadFor(convId)) {
            if (m.id == localId) { m.id = serverId; break; }
        }
        return;
    }
    const int row = denseValue(m_activeRowById, localId, -1);
    if (row >= 0 && row < m_items.size()) {
        m_items[row].id = serverId;
        resetRunStarts(row);
        m_activeRowById.erase(localId);
        m_activeRowById.insert_or_assign(serverId, row);
        m_richTextLru.remove(localId);
        m_derivedLru.remove(localId);
        if (auto it = m_sharedOrigins.find(localId); it != m_sharedOrigins.end()) {
            const QVariantMap origin = std::move(it.value());
            m_sharedOrigins.erase(it);
            m_sharedOrigins.insert(serverId, origin);
        }
        emit dataChanged(index(row), index(row), {IdRole, IsLocalRole, CanReactRole, CanReplyRole, CanForwardRole});
        refreshRunsAround(row);
    }
}

void MessageModel::removeMessage(const QString& convId, const QString& msgId) {
    if (m_currentConvId != convId) {
        auto it = m_store.find(convId);
        if (it != m_store.end()) {
            it->erase(std::remove_if(it->begin(), it->end(), [&](const MessageItem& m) { return m.id == msgId; }),
                      it->end());
        }
        m_richTextLru.remove(msgId);
        m_derivedLru.remove(msgId);
        m_sharedOrigins.remove(msgId);
        return;
    }
    const int row = denseValue(m_activeRowById, msgId, -1);
    if (row >= 0 && row < m_items.size()) {
        const bool wasUnreadMarker = !m_unreadMarkerId.isEmpty() && msgId == m_unreadMarkerId;
        const bool wasMine = m_items[row].isMine;
        const QString removedId = m_items.at(row).id;
        const QString removedCli = m_items.at(row).cliMsgId;
        beginRemoveRows(QModelIndex(), row, row);
        m_items.removeAt(row);
        resetRunStarts(row);
        if (wasMine || row < m_lastMineRow) recomputeLastMineRow();
        if (denseValue(m_activeRowById, removedId, -1) == row) m_activeRowById.erase(removedId);
        if (!removedCli.isEmpty() && denseValue(m_activeRowByCliId, removedCli, -1) == row) m_activeRowByCliId.erase(removedCli);
        m_richTextLru.remove(removedId);
        m_derivedLru.remove(removedId);
        m_sharedOrigins.remove(removedId);
        reindexActiveRows(row, int(m_items.size()) - 1);
        endRemoveRows();
        if (wasUnreadMarker) {
            m_unreadMarkerId.clear();
            emit unreadMarkerChanged(-1);
        }
        if (row < m_items.size()) {
            emit dataChanged(index(row), index(row), {FirstInGroupRole, DateSeparatorRole, UnreadMarkerRole});
        }
        if (row > 0 && row - 1 < m_items.size()) {
            emit dataChanged(index(row - 1), index(row - 1), {LastInGroupRole, ShowStatusRole});
        }
        if (wasMine && m_lastMineRow >= 0 && m_lastMineRow != row - 1) {
            emit dataChanged(index(m_lastMineRow), index(m_lastMineRow), {ShowStatusRole});
        }
        refreshRunsAround(qMin(row, int(m_items.size()) - 1));
    }
}

}
