#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QString>

#include <functional>

#include "session_service.h"

class QTimer;

namespace Zalos::Core::Models { class ContactModel; class ConversationModel; }

namespace Zalos::Core::Network {

class Presence : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QString()> cloudId;
        std::function<QString()> currentConversation;
        std::function<bool(const QString& convId)> isGroup;
        std::function<QString(const QString& uid)> displayName;
        std::function<bool()> blocksTyping;
        std::function<bool()> windowVisible;
        std::function<bool()> windowViewing;
        std::function<bool()> locked;
        std::function<bool()> sharesOwnStatus;
    };

    Presence(Hooks hooks, Models::ConversationModel* conversations, Models::ContactModel* contacts,
             QObject* parent = nullptr);

    void reset() override;
    void resume();
    void pause();
    void trimMemory();

    bool isOnline(const QString& uid) const { return m_onlineIds.contains(uid); }
    void setOnlineIds(const QSet<QString>& ids);
    void refresh();
    void handlePush(const QString& userId, qint64 lastOnline, int online);

    enum class OwnStatus { KeepForeground = 1, EnterForeground = 2 };
    void updateOwnStatus();
    void finishOwnStatus(int replyWaitMs);
    void keepOwnStatusForTesting() { keepOwnStatus(); }
    int ownStatusIntervalForTesting() const;

    void forgetLastOnline() { m_lastOnline = 0; }
    void fetchLastOnline();
    bool lastOnlineHidden() const { return m_lastOnline < 0; }
    QString lastOnlineText() const;

    Q_INVOKABLE void notifyTyping();
    void handleTyping(const QString& threadId, const QString& userId, bool isGroup);
    void stopTyping(const QString& threadId);
    bool isTyping(const QString& threadId) const { return m_typingUntil.contains(threadId); }
    QString typingText(const QString& threadId) const;

signals:
    void statusChanged();
    void ownStatusSettled();

private:
    static constexpr int kRefreshMs = 45000;
    static constexpr int kTypingSweepMs = 1000;
    static constexpr qint64 kTypingShownMs = 6000;
    static constexpr qint64 kTypingSendGapMs = 4000;
    static constexpr qint64 kRefocusGapMs = 5000;

    void expireTyping();
    void setLastOnline(qint64 value);
    void reportOwnStatus(OwnStatus status);
    void keepOwnStatus();
    void withdrawOwnStatus();

    Hooks m_hooks;
    Models::ConversationModel* m_conversations;
    Models::ContactModel* m_contacts;
    QTimer* m_refreshTimer;
    QTimer* m_typingTimer;
    QTimer* m_ownStatusTimer;
    QSet<QString> m_onlineIds;
    QHash<QString, qint64> m_typingUntil;
    QHash<QString, QString> m_typingUser;
    qint64 m_lastOnline{0};
    qint64 m_lastTypingSent{0};
    bool m_shownActive{false};
    int m_withdrawalsInFlight{0};
    QElapsedTimer m_ownStatusSent;
};

}
