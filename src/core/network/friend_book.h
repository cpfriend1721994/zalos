#pragma once

#include <QDate>
#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

#include "offline/offline_store.h"
#include "session_service.h"

class QJsonObject;

namespace Zalos::Core::Network {

class FriendBook : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS

public:
    struct Hooks : ServiceHooks {
        std::function<Offline::ZaloOfflineStore*()> store;
        std::function<QString()> account;
        std::function<const QSet<QString>&()> friends;
        std::function<qint64(const QString& uid)> lastMessageTs;
        std::function<bool(const QString& uid)> outOfSight;
    };

    struct Birthday {
        int day{0};
        int month{0};
        int year{0};

        QDate onOrAfter(const QDate& from) const;
        int ageOn(const QDate& date) const { return year > 0 ? date.year() - year : 0; }
    };

    explicit FriendBook(Hooks hooks, QObject* parent = nullptr);

    void reset() override;
    void load();
    void learnBirthdays(const QJsonObject& profiles);
    void refreshActivity();

    void hideFromQuiet(const QString& uid);
    bool hiddenFromQuiet(const QString& uid) const;

    qint64 lastContact(const QString& uid) const;
    bool outOfSight(const QString& uid) const { return m_hooks.outOfSight(uid); }

    std::optional<Birthday> birthday(const QString& uid) const;
    const QHash<QString, QString>& birthdays() const { return m_birthdays; }
    Offline::ChatActivity activity(const QString& uid) const { return m_activity.value(uid); }

    static std::optional<Birthday> parseBirthday(const QString& text);
    void setActivityForTesting(const QHash<QString, Offline::ChatActivity>& activity) { applyActivity(activity); }

signals:
    void changed();

private:
    using Activity = QHash<QString, Offline::ChatActivity>;

    void applyActivity(Activity activity);
    void askMissingBirthdays();

    Hooks m_hooks;
    QHash<QString, qint64> m_hiddenAt;
    QHash<QString, QString> m_birthdays;
    Activity m_activity;
    QElapsedTimer m_activityAge;
    QString m_account;
    bool m_activityRunning{false};
    bool m_birthdaysAsked{false};
};

}
