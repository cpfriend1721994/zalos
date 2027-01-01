#include "read_state.h"

#include "base/json_view.h"
#include "zalo_session.h"

#include <QTimer>

#include <utility>

namespace Zalos::Core::Network {

ReadState::ReadState(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_syncTimer(new QTimer(this)), m_seenPaceTimer(new QTimer(this)) {
    m_syncTimer->setSingleShot(true);
    connect(m_syncTimer, &QTimer::timeout, this, &ReadState::syncPoints);
    m_seenPaceTimer->setSingleShot(true);
    m_seenPaceTimer->setInterval(kSeenPaceMs);
    connect(m_seenPaceTimer, &QTimer::timeout, this, [this]() {
        m_seenBudget = kSeenBurst;
        pumpSeenQueue();
    });
}

void ReadState::reset() {
    dropPendingReplies();
    resetPoints();
    m_seenUpTo.clear();
    m_seenInFlight.clear();
    m_seenQueue.clear();
    m_seenPaceTimer->stop();
    m_seenBudget = kSeenBurst;
    m_markedUnread.clear();
}

qulonglong ReadState::pointOf(const QString& convId) {
    if (!m_pointsLoaded) {
        m_pointsLoaded = true;
        const QHash<QString, QString> stored = m_hooks.loadPoints();
        for (auto it = stored.cbegin(); it != stored.cend(); ++it) {
            bool ok = false;
            const qulonglong point = it.value().toULongLong(&ok);
            if (ok && point > 0) m_points.insert(it.key(), qMax(point, m_points.value(it.key())));
        }
    }
    return m_points.value(convId, 0);
}

bool ReadState::advancePoint(const QString& convId, const QString& msgId) {
    bool ok = false;
    const qulonglong point = msgId.toULongLong(&ok);
    if (convId.isEmpty() || !ok || point == 0 || point <= pointOf(convId)) return false;
    m_points.insert(convId, point);
    m_hooks.savePoint(convId, QString::number(point));
    return true;
}

void ReadState::resetPoints() {
    m_points.clear();
    m_pointsLoaded = false;
    m_syncRetries = 0;
    m_syncInFlight = 0;
    m_syncPending = false;
    m_syncTimer->stop();
}

void ReadState::scheduleSync(int delayMs) {
    if (!session()) return;
    const int wait = delayMs < 0 ? m_defaultSyncDelayMs : delayMs;
    if (m_syncTimer->isActive() && m_syncTimer->remainingTime() <= wait) return;
    if (!m_syncTimer->isActive()) m_syncFirstAsk.start();
    m_syncTimer->start(wait);
}

void ReadState::deferSync() {
    if (!m_syncTimer->isActive()) return;
    const qint64 untilDeadline = m_readPointMaxWaitMs - m_syncFirstAsk.elapsed();
    if (untilDeadline > 0) m_syncTimer->start(static_cast<int>(qMin<qint64>(m_syncTimer->interval(), untilDeadline)));
}

void ReadState::syncPoints() {
    if (!session()) return;
    if (m_syncInFlight > 0) {
        m_syncPending = true;
        return;
    }
    QStringList groups;
    QStringList users;
    const QVector<QPair<QString, bool>> unread = m_hooks.unreadThreads();
    for (const auto& [id, isGroup] : unread) {
        if (!m_markedUnread.contains(id)) (isGroup ? groups : users).append(id);
    }
    if (groups.isEmpty() && users.isEmpty()) return;
    constexpr int kBatch = 50;
    for (int i = 0; i * kBatch < qMax(groups.size(), users.size()); ++i) {
        ++m_syncInFlight;
        session()->fetchLastSeen(groups.mid(i * kBatch, kBatch), users.mid(i * kBatch, kBatch),
            whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
                if (!session()) return;
                if (m_syncInFlight > 0) --m_syncInFlight;
                if (m_syncInFlight == 0 && m_syncPending) {
                    m_syncPending = false;
                    scheduleSync(0);
                }
                if (!ok) {
                    if (m_syncRetries < 3) {
                        ++m_syncRetries;
                        scheduleSync(30000);
                    }
                    return;
                }
                m_syncRetries = 0;
                announcePoints(data);
            }));
    }
}

void ReadState::fetchPoints(const QStringList& groups, const QStringList& users, std::function<void(bool)> done) {
    if (!session()) {
        done(false);
        return;
    }
    session()->fetchLastSeen(groups, users,
        whileCurrent([this, done = std::move(done)](bool ok, const QJsonValue& data, const QString&, int) {
            if (!session()) return;
            if (ok) announcePoints(data);
            done(ok);
        }));
}

void ReadState::announcePoints(const QJsonValue& data) {
    emit pointsReceived(ZaloSession::readPointsOf(jsonObjectOf(data)));
}

void ReadState::sendSeen(const QString& convId, bool isGroup, const QVector<Models::MessageItem>& rows,
                         const QHash<QString, QJsonObject>& raws) {
    if (convId.isEmpty() || !canSendSeen()) return;
    const QString myUid = m_hooks.myUid();
    QJsonArray unseen;
    QStringList batchIds;
    const qulonglong seenUpTo = m_seenUpTo.value(convId);
    qulonglong newest = 0;
    int incoming = 0;
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) {
        if (it->isMine || it->isRecalled) continue;
        if (it->senderId == QLatin1String("0") || it->senderId == myUid) continue;
        bool ok = false;
        const qulonglong idNum = it->id.toULongLong(&ok);
        if (!ok || idNum == 0) continue;
        if (++incoming > kSeenBatchRows) break;
        if (idNum <= seenUpTo || m_seenInFlight.contains(it->id)) continue;
        newest = qMax(newest, idNum);
        if (!raws.isEmpty()) {
            const QJsonObject raw = raws.value(it->id);
            if (!raw.isEmpty()) {
                unseen.append(raw);
                batchIds.append(it->id);
                m_seenInFlight.insert(it->id);
                continue;
            }
        }
        const QString msgType = it->messageType();
        QJsonObject item{
            {"cliMsgId", it->cliMsgId.isEmpty() ? it->id : it->cliMsgId},
            {"msgId", it->id},
            {"uidFrom", it->senderId.isEmpty() ? convId : it->senderId},
            {"idTo", isGroup ? convId : QStringLiteral("0")},
            {"msgType", msgType.isEmpty() ? QStringLiteral("webchat") : msgType},
            {"st", 0},
            {"at", 0},
            {"cmd", 510},
            {"ts", it->ts}
        };
        unseen.append(item);
        batchIds.append(it->id);
        m_seenInFlight.insert(it->id);
    }
    if (unseen.isEmpty()) return;
    const PendingSeen pending{convId, isGroup, unseen, batchIds, newest};
    if (convId == m_hooks.currentConversation()) m_seenQueue.prepend(pending);
    else m_seenQueue.append(pending);
    pumpSeenQueue();
}

void ReadState::pumpSeenQueue() {
    while (m_seenBudget > 0 && !m_seenQueue.isEmpty()) {
        --m_seenBudget;
        postSeen(m_seenQueue.takeFirst());
    }
    if (m_seenBudget >= kSeenBurst) return;
    if (!m_seenPaceTimer->isActive()) m_seenPaceTimer->start();
}

void ReadState::postSeen(const PendingSeen& pending) {
    if (!canSendSeen()) {
        for (const QString& id : pending.ids) m_seenInFlight.remove(id);
        return;
    }
    session()->sendSeen(pending.convId, pending.isGroup, pending.msgs,
        whileCurrent([this, convId = pending.convId, batchIds = pending.ids, newest = pending.newest](bool ok, const QJsonValue&, const QString&, int) {
            for (const QString& id : batchIds) m_seenInFlight.remove(id);
            if (!ok) return;
            qulonglong& seenUpTo = m_seenUpTo[convId];
            seenUpTo = qMax(seenUpTo, newest);
        }));
}

void ReadState::toggleMark(const QString& id) {
    if (id.isEmpty() || !session()) return;
    setMark(id, !m_markedUnread.contains(id), [this](bool ok, const QString& error, int code) {
        if (!ok) failNotice("Không thể đánh dấu hội thoại: ", "Couldn't mark the conversation: ", error, code);
    });
}

void ReadState::setMark(const QString& id, bool unread, MarkDone done) {
    if (!session()) return;
    session()->setUnreadMark(id, m_hooks.isGroup(id), unread,
        whileCurrent([this, id, unread, done = std::move(done)](bool ok, const QJsonValue&, const QString& error, int code) {
            if (ok) {
                if (unread) m_markedUnread.insert(id);
                else m_markedUnread.remove(id);
                emit markChanged(id, unread);
            }
            done(ok, error, code);
        }));
}

QStringList ReadState::markedIdsOf(const QJsonObject& data) {
    QStringList ids;
    for (const char* key : {"convsUser", "convsGroup"}) {
        for (const QJsonValue& v : data.value(key).toArray()) {
            const QString id = idOf(v.isObject() ? v.toObject().value("id") : v);
            if (!id.isEmpty()) ids.append(id);
        }
    }
    return ids;
}

void ReadState::loadMarks() {
    if (!session()) return;
    session()->fetchUnreadMarks(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        QJsonObject obj = data.toObject();
        if (obj.value("data").isObject()) obj = obj.value("data").toObject();
        const QStringList ids = markedIdsOf(obj);
        const QSet<QString> marked(ids.cbegin(), ids.cend());
        const QSet<QString> previous = m_markedUnread;
        for (const QString& id : previous) {
            if (!marked.contains(id)) emit markChanged(id, false);
        }
        m_markedUnread = marked;
        for (const QString& id : marked) emit markChanged(id, true);
    }));
}

void ReadState::applyRemoteMarks(bool add, const QJsonObject& data) {
    const QStringList ids = markedIdsOf(data);
    for (const QString& id : ids) {
        if (add) {
            m_markedUnread.insert(id);
            if (id != m_hooks.currentConversation()) emit markChanged(id, true);
        } else if (m_markedUnread.remove(id)) {
            emit markChanged(id, false);
        }
    }
}

}
