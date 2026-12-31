#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QSet>
#include <QVariantList>
#include <QVector>

#include <functional>

#include "models/contact_model.h"
#include "session_service.h"

namespace Zalos::Core::Network {

class FriendRequests : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(int unreadCount READ unreadCount NOTIFY unreadCountChanged FINAL)
    Q_PROPERTY(QVariantList sent READ sent NOTIFY sentChanged FINAL)
    Q_PROPERTY(bool sentLoading READ sentLoading NOTIFY sentChanged FINAL)
    Q_PROPERTY(QVariantList groupInvites READ groupInvites NOTIFY groupInvitesChanged FINAL)
    Q_PROPERTY(bool groupInvitesLoading READ groupInvitesLoading NOTIFY groupInvitesChanged FINAL)
    Q_PROPERTY(QVariantList recommendations READ recommendations NOTIFY recommendationsChanged FINAL)
    Q_PROPERTY(bool recommendationsLoading READ recommendationsLoading NOTIFY recommendationsChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> accountUid;
        std::function<bool(const QString&)> isKnownContact;
        std::function<bool()> viewingIncoming;
    };

    explicit FriendRequests(Hooks hooks, QObject* parent = nullptr);

    const QVector<Models::ContactItem>& incoming() const { return m_incoming; }
    int unreadCount() const { return m_unreadCount; }
    QVariantList sent() const { return m_sent; }
    bool sentLoading() const { return m_sentLoading; }
    QVariantList groupInvites() const { return m_groupInvites; }
    bool groupInvitesLoading() const { return m_groupInvitesLoading; }
    QVariantList recommendations() const;
    bool recommendationsLoading() const { return m_recommendationsLoading; }

    void expect(const QString& uid);
    void withdraw(const QString& uid);
    void reset();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void markSeen();
    Q_INVOKABLE void accept(const QString& uid);
    Q_INVOKABLE void reject(const QString& uid);
    Q_INVOKABLE void refreshSent();
    Q_INVOKABLE void cancelSent(const QString& uid);
    Q_INVOKABLE void refreshGroupInvites();
    Q_INVOKABLE void joinGroup(const QString& groupId);
    Q_INVOKABLE void deleteGroupInvite(const QString& groupId, bool blockFuture = false);
    Q_INVOKABLE void refreshRecommendations();
    Q_INVOKABLE void removeRecommendation(const QString& uid);

signals:
    void incomingChanged();
    void unreadCountChanged();
    void sentChanged();
    void groupInvitesChanged();
    void recommendationsChanged();
    void arrived(const QString& uid, const QString& name, const QString& avatar, const QString& message);
    void accepted(const QString& uid);
    void rejected(const QString& uid);
    void cancelled(const QString& uid);
    void groupJoined();

private:
    void applyIncoming(const QJsonObject& data);
    void announceNew();
    void settle(const QString& uid);
    bool markAllSeen();
    void loadSeen();
    void saveSeen() const;
    void updateUnread();
    void setUnread(int count);
    void dropGroupInvite(const QString& groupId);

    Hooks m_hooks;
    QVector<Models::ContactItem> m_incoming;
    QSet<QString> m_announced;
    QSet<QString> m_expected;
    QSet<QString> m_seen;
    bool m_seeded{false};
    bool m_seenLoaded{false};
    int m_unreadCount{0};
    QVariantList m_sent;
    QVariantList m_groupInvites;
    QVariantList m_recommendations;
    QSet<QString> m_removedRecommendations;
    QElapsedTimer m_sinceRemoval;
    bool m_sentLoading{false};
    bool m_groupInvitesLoading{false};
    bool m_recommendationsLoading{false};
};

}
