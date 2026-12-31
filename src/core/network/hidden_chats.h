#pragma once

#include <QtQml/qqmlregistration.h>

#include <QObject>
#include <QSet>
#include <QString>

#include <functional>
#include <utility>

class QTimer;

namespace Zalos::Core::Network {

class ZaloApiClient;

class HiddenChats : public QObject {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(bool hasHiddenPin READ hasHiddenPin NOTIFY pinChanged FINAL)
    Q_PROPERTY(bool hiddenUnread READ hiddenUnread NOTIFY unreadChanged FINAL)
    Q_PROPERTY(int retryAfterSeconds READ retryAfterSeconds NOTIFY retryChanged FINAL)

public:
    struct Hooks {
        std::function<bool()> loggedIn;
        std::function<QString(const QString& vi, const QString& en)> localize;
        std::function<QString(const QString& error)> friendlyError;
    };

    explicit HiddenChats(ZaloApiClient* api, QObject* parent = nullptr);

    void setHooks(Hooks hooks) { m_hooks = std::move(hooks); }
    static QString pinDigest(const QString& pin);
    static bool couldBePin(const QString& text);

    const QSet<QString>& threads() const { return m_threads; }
    bool contains(const QString& id) const { return m_threads.contains(id); }
    bool hasHiddenPin() const { return !m_pinHash.isEmpty(); }
    bool hiddenUnread() const { return m_unread; }
    QString unlockedId() const { return m_unlockedId; }
    void unlock(const QString& id) { m_unlockedId = id; }
    void relockUnless(const QString& currentId);
    void loadDismissedAt(qint64 ts) { m_dismissedAt = ts; }
    void markUnread(qint64 ts);
    void reset();

    void load();
    void setThreads(const QSet<QString>& ids);
    void setHidden(const QString& id, bool isGroup, bool hide, const QString& currentId, bool allowed);
    void setPin(const QString& pin, const std::function<void()>& onSaved);
    void applyRemotePin(const QString& hash);
    void applyRemoteReset();

    int retryAfterSeconds() const;
    Q_INVOKABLE bool attemptPin(const QString& pin);
    bool revealForQuery(const QString& query);
    Q_INVOKABLE void resetPin();
    Q_INVOKABLE void dismissUnread();

signals:
    void pinChanged();
    void unreadChanged();
    void threadsChanged();
    void dropRequested(const QSet<QString>& ids);
    void opFinished(const QString& op, bool ok);
    void notice(const QString& message);
    void retryChanged();

private:
    bool loggedIn() const { return m_hooks.loggedIn && m_hooks.loggedIn(); }
    bool checkPin(const QString& pin);
    void resetAttempts();
    void saveAttempts() const;
    QString localized(const QString& vi, const QString& en) const;
    QString friendly(const QString& error) const;

    ZaloApiClient* m_api;
    Hooks m_hooks;
    QSet<QString> m_threads;
    QString m_pinHash;
    QString m_unlockedId;
    bool m_unread{false};
    qint64 m_dismissedAt{0};
    int m_failedAttempts{0};
    qint64 m_blockedUntil{0};
    QString m_lastRevealKey;
    bool m_lastRevealResult{false};
    QTimer* m_refreshTimer{nullptr};
};

}
