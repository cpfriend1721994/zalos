#pragma once

#include <QDate>
#include <QElapsedTimer>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <optional>

#include "offline/offline_store.h"
#include "session_service.h"

class QDateTime;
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
        std::function<bool()> signedIn;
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

    bool isClose(const QString& uid) const { return m_records.value(uid).close; }
    void setClose(const QString& uid, bool close);
    void hideFromQuiet(const QString& uid);
    bool hiddenFromQuiet(const QString& uid) const;

    QString note(const QString& uid) const { return m_records.value(uid).note; }
    void setNote(const QString& uid, const QString& note);
    bool noteMatches(const QString& uid, const QStringList& terms, const QString& foldedName) const;
    QString foldedNote(const QString& uid) const { return m_foldedNotes.value(uid); }

    qint64 lastContact(const QString& uid) const;
    bool outOfSight(const QString& uid) const { return m_hooks.outOfSight(uid); }
    int reminderDays(const QString& uid) const { return m_records.value(uid).remindDays; }
    void setReminderDays(const QString& uid, int days);
    void remindLater(const QString& uid);
    QDate reminderDay(const QString& uid) const;
    QStringList dueReminders(const QDate& today) const;
    void announceReminders(const QDateTime& now);

    std::optional<Birthday> birthday(const QString& uid) const;
    const QHash<QString, QString>& birthdays() const { return m_birthdays; }
    Offline::ChatActivity activity(const QString& uid) const { return m_activity.value(uid); }

    static std::optional<Birthday> parseBirthday(const QString& text);
    void setActivityForTesting(const QHash<QString, Offline::ChatActivity>& activity) { applyActivity(activity); }

signals:
    void changed();
    void contactsChanged();
    void remindersDue(const QStringList& uids);

private:
    using Activity = QHash<QString, Offline::ChatActivity>;

    void update(const QString& uid, const Offline::FriendRecord& record);
    void applyActivity(Activity activity);
    void askMissingBirthdays();
    void restartReminders();

    Hooks m_hooks;
    QHash<QString, Offline::FriendRecord> m_records;
    QHash<QString, QString> m_birthdays;
    QHash<QString, QString> m_foldedNotes;
    Activity m_activity;
    QTimer m_reminderTimer;
    QElapsedTimer m_activityAge;
    QString m_account;
    bool m_activityRunning{false};
    bool m_birthdaysAsked{false};
};

}
