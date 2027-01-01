#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <functional>

#include "models/message_model.h"
#include "session_service.h"

class QTimer;

namespace Zalos::Core::Network {

class ReadState : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    using MarkDone = std::function<void(bool ok, const QString& error, int code)>;

    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QString()> currentConversation;
        std::function<bool(const QString& convId)> isGroup;
        std::function<bool()> blocksSeen;
        std::function<QHash<QString, QString>()> loadPoints;
        std::function<void(const QString& convId, const QString& msgId)> savePoint;
        std::function<QVector<QPair<QString, bool>>()> unreadThreads;
    };

    explicit ReadState(Hooks hooks, QObject* parent = nullptr);

    void reset();

    qulonglong pointOf(const QString& convId);
    bool advancePoint(const QString& convId, const QString& msgId);
    void resetPoints();
    static constexpr int kDefaultSyncDelayMs = 4000;
    static constexpr qint64 kReadPointMaxWaitMs = 15000;

    void scheduleSync(int delayMs = -1);
    void deferSync();
    void fetchPoints(const QStringList& groups, const QStringList& users, std::function<void(bool ok)> done);

    void sendSeen(const QString& convId, bool isGroup, const QVector<Models::MessageItem>& rows,
                  const QHash<QString, QJsonObject>& raws);
    int seenRowLimit() const { return canSendSeen() ? kSeenBatchRows : 0; }

    Q_INVOKABLE bool isMarkedUnread(const QString& id) const { return m_markedUnread.contains(id); }
    Q_INVOKABLE void toggleMark(const QString& id);
    void setMark(const QString& id, bool unread, MarkDone done);
    void forgetMark(const QString& id) { m_markedUnread.remove(id); }
    void loadMarks();
    void applyRemoteMarks(bool add, const QJsonObject& data);

    void setSyncTimingsForTesting(int defaultDelayMs, qint64 maxWaitMs) {
        m_defaultSyncDelayMs = defaultDelayMs;
        m_readPointMaxWaitMs = maxWaitMs;
    }
    int pendingSeenForTesting() const { return static_cast<int>(m_seenInFlight.size()); }
    qulonglong seenUpToForTesting(const QString& convId) const { return m_seenUpTo.value(convId); }

signals:
    void pointsReceived(const QJsonArray& clearUnreads);
    void markChanged(const QString& id, bool unread);

private:
    static constexpr int kSeenBatchRows = 50;
    static constexpr int kSeenBurst = 4;
    static constexpr int kSeenPaceMs = 250;

    struct PendingSeen {
        QString convId;
        bool isGroup{false};
        QJsonArray msgs;
        QStringList ids;
        qulonglong newest{0};
    };

    static QStringList markedIdsOf(const QJsonObject& data);
    bool canSendSeen() const { return session() && !m_hooks.blocksSeen(); }
    void syncPoints();
    void announcePoints(const QJsonValue& data);
    void pumpSeenQueue();
    void postSeen(const PendingSeen& pending);

    Hooks m_hooks;
    QHash<QString, qulonglong> m_points;
    bool m_pointsLoaded{false};
    QTimer* m_syncTimer{nullptr};
    QElapsedTimer m_syncFirstAsk;
    int m_defaultSyncDelayMs{kDefaultSyncDelayMs};
    qint64 m_readPointMaxWaitMs{kReadPointMaxWaitMs};
    bool m_syncPending{false};
    int m_syncInFlight{0};
    int m_syncRetries{0};

    QHash<QString, qulonglong> m_seenUpTo;
    QSet<QString> m_seenInFlight;
    QVector<PendingSeen> m_seenQueue;
    QTimer* m_seenPaceTimer{nullptr};
    int m_seenBudget{kSeenBurst};

    QSet<QString> m_markedUnread;
};

}
