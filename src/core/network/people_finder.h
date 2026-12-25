#pragma once

#include <QJsonObject>
#include <QTimer>
#include <QVariantList>

#include <functional>

#include "session_service.h"

Q_MOC_INCLUDE("views/social_views.h")

namespace Zalos::Core::Views { class LocalPeopleModel; class SocialUserView; }

namespace Zalos::Core::Network {

class PeopleFinder;

class UserLookup : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed FINAL)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY changed FINAL)
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    Q_PROPERTY(Zalos::Core::Views::SocialUserView* user READ user CONSTANT FINAL)

public:
    explicit UserLookup(PeopleFinder* finder);

    bool busy() const { return m_busy; }
    bool hasResult() const { return m_hasResult; }
    QString error() const { return m_error; }
    Views::SocialUserView* user() const { return m_user; }

    Q_INVOKABLE void find(const QString& query);
    Q_INVOKABLE void clear();

signals:
    void changed();
    void found();

protected:
    void start(const QString& key, bool byPhone, const QString& subtitle);
    void settle(bool busy, bool hasResult, const QString& error);

    PeopleFinder* m_finder;

private:
    bool refuseSignedOut();

    Views::SocialUserView* m_user;
    bool m_busy{false};
    bool m_hasResult{false};
    QString m_error;
    quint64 m_gen{0};
};

class FriendSearch : public UserLookup {
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
    Q_PROPERTY(QString query READ query NOTIFY queryChanged FINAL)
    Q_PROPERTY(Zalos::Core::Views::LocalPeopleModel* matches READ matches CONSTANT FINAL)
    Q_PROPERTY(bool foundIsSelf READ foundIsSelf NOTIFY changed FINAL)
    Q_PROPERTY(bool requestPending READ requestPending NOTIFY requestChanged FINAL)
    Q_PROPERTY(bool requestOk READ requestOk NOTIFY requestChanged FINAL)
    Q_PROPERTY(QString requestMessage READ requestMessage NOTIFY requestChanged FINAL)

public:
    explicit FriendSearch(PeopleFinder* finder);

    QString mode() const { return m_mode; }
    QString query() const { return m_query; }
    Views::LocalPeopleModel* matches() const { return m_matches; }
    bool foundIsSelf() const;
    bool requestPending() const { return m_requestPending; }
    bool requestOk() const { return m_requestOk; }
    QString requestMessage() const { return m_requestMessage; }

    void setMode(const QString& mode);
    Q_INVOKABLE void setText(const QString& text);
    Q_INVOKABLE void search();
    Q_INVOKABLE void searchUsername();
    Q_INVOKABLE void sendRequest(const QString& greeting);
    Q_INVOKABLE void reset();

signals:
    void modeChanged();
    void queryChanged();
    void requestChanged();

private:
    void refuse(const QString& vi, const QString& en);
    void refreshMatches();
    void setQuery(const QString& query);
    void setRequest(bool pending, bool ok, const QString& message);

    Views::LocalPeopleModel* m_matches;
    QTimer m_matchTimer;
    QString m_mode;
    QString m_query;
    bool m_requestPending{false};
    bool m_requestOk{false};
    QString m_requestMessage;
    quint64 m_requestGen{0};
};

class PeopleFinder : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(Zalos::Core::Network::UserLookup* sidebar READ sidebar CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Network::FriendSearch* addFriend READ addFriend CONSTANT FINAL)

public:
    enum class Origin { Friend, Chat, Known };
    using PersonVisitor = std::function<void(const QString& uid, const QString& name, const QString& avatar, Origin origin)>;

    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<bool(const QString& uid)> isFriend;
        std::function<bool(const QString& uid)> isHidden;
        std::function<void(const PersonVisitor& visit)> eachKnownPerson;
        std::function<void(const QString& uid, const QString& name, const QString& avatar, const QJsonObject& profile)> remember;
        std::function<void(const QString& uid, const QString& name, const QString& avatar, bool chat)> open;
    };

    explicit PeopleFinder(Hooks hooks, QObject* parent = nullptr);

    UserLookup* sidebar() const { return m_sidebar; }
    FriendSearch* addFriend() const { return m_addFriend; }
    QVariantList searchLocal(const QString& query) const;
    void openFromLink(const QString& key, bool byPhone, bool chat);
    void reset();

    Q_INVOKABLE void sendFriendRequest(const QString& uid, const QString& message);

signals:
    void friendRequestSent(const QString& uid);
    void friendRequestFinished(bool ok, const QString& message);

private:
    friend class UserLookup;
    friend class FriendSearch;

    struct Answer {
        QString uid;
        QString name;
        QString avatar;
        QJsonObject profile;
        bool missing{false};
        QString error;
        int code{0};
    };

    void ask(const QString& key, bool byPhone, std::function<void(const Answer&)> done);
    void deliverRequest(const QString& uid, const QString& message, std::function<void(bool ok, const QString& text)> done);
    QString missingText(bool byPhone) const;
    QString failureText(const Answer& answer, bool byPhone) const;

    Hooks m_hooks;
    UserLookup* m_sidebar;
    FriendSearch* m_addFriend;
};

}
