#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

#include <functional>

#include "base/bounded_hash.h"
#include "offline/offline_store.h"
#include "session_service.h"

Q_MOC_INCLUDE("views/chat_reaction_views.h")

namespace Zalos::Core::Models { class MessageModel; }
namespace Zalos::Core::Views { class ReactionDetailView; }

namespace Zalos::Core::Network {

class ReactionBoard : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY unreadChanged FINAL)
    Q_PROPERTY(QString unreadIcon READ unreadIcon NOTIFY unreadChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<Offline::ZaloOfflineStore*()> store;
        std::function<Models::MessageModel*()> messages;
        std::function<bool()> cacheUsable;
        std::function<QString()> myUid;
        std::function<QString()> currentThread;
        std::function<QString(const QString& msgId, const QString& fallback)> threadOf;
        std::function<bool(const QString& convId)> isGroup;
        std::function<bool(const QString& convId)> isHidden;
        std::function<QJsonObject(const QString& msgId)> rawMessage;
        std::function<QPair<QString, QString>(const QString& uid)> person;
    };

    explicit ReactionBoard(Hooks hooks, QObject* parent = nullptr);

    int unreadCount() const { return int(m_unreadIds.size()); }
    QString unreadIcon() const { return m_unreadIcon; }
    bool hasUnread(const QString& msgId) const { return m_unreadIds.contains(msgId); }
    int cacheCountForTesting() const { return int(m_events.size()); }
    int clearMarkCountForTesting() const { return int(m_clearedTs.size()); }

    void reset();
    void receive(const QJsonArray& reactions, bool isGroup, bool live = false);
    void refreshSummaries(const QString& convId, const QStringList& ids);
    void refreshUnread();
    void syncUnread();
    void dropUnread(const QString& msgId);
    void forget(const QString& msgId) { m_events.remove(msgId); }
    void prune();

    Q_INVOKABLE QVariantList options() const;
    Q_INVOKABLE void react(const QString& msgId, const QString& reactionKey);
    Q_INVOKABLE void removeMine(const QString& msgId);
    Q_INVOKABLE QVariantMap details(const QString& msgId) const;
    Q_INVOKABLE Zalos::Core::Views::ReactionDetailView* detailView(const QString& msgId);
    Q_INVOKABLE QString nextUnreadId() const;
    Q_INVOKABLE void markSeen(const QString& msgId);
    Q_INVOKABLE void markSeenLater(const QString& msgId);

signals:
    void unreadChanged();
    void sourcesChanged();
    void seen(const QString& convId, const QString& msgId);
    void arrived(const QString& convId, const QString& msgId, const QString& uid, const QString& icon);

private:
    QVector<Offline::ZaloOfflineStore::ReactionEvent>& eventsOf(const QString& msgId);
    bool addEvent(const QString& msgId, const QString& uid, const QString& icon, const QString& eventId, qint64 ts);
    void dropPending(const QString& msgId, const QString& icon);
    void clearOf(const QString& msgId, const QString& uid, qint64 clearTs = 0);
    void refreshSummary(const QString& convId, const QString& msgId);
    bool adoptParked(const QString& convId, const QString& parkedId, const QString& msgId);
    void flushProbes();

    Hooks m_hooks;
    QHash<QString, QVector<Offline::ZaloOfflineStore::ReactionEvent>> m_events;
    BoundedHash<QString, qint64> m_clearedTs;
    QHash<QString, QHash<QString, QString>> m_probes;
    bool m_probeScheduled{false};
    QStringList m_unreadIds;
    QString m_unreadIcon;
    Views::ReactionDetailView* m_detailView{nullptr};
};

}
