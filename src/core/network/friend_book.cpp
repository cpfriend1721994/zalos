#include "friend_book.h"

#include "zalo_session.h"
#include "core/base/memory_tuning.h"
#include "core/base/text_fold.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonObject>
#include <QRegularExpression>
#include <QThreadPool>
#include <QTimeZone>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

namespace {

constexpr qint64 kActivityFreshMs = 60000;
constexpr int kFirstReminderDelayMs = 60000;
constexpr int kReminderEveryMs = 1800000;
constexpr int kQuietUntilHour = 8;
constexpr int kQuietFromHour = 22;
constexpr int kProfileBatch = 100;
constexpr int kMaxProfileBatches = 10;

QString birthdayText(const QJsonObject& profile) {
    const QString text = profile.value(QLatin1String("sdob")).toString();
    const qint64 seconds = profile.value(QLatin1String("dob")).toVariant().toLongLong();
    if (!text.isEmpty() && !(text == QLatin1String("01/01/1970") && seconds == 0)) return text;
    if (seconds == 0) return {};
    return QDateTime::fromSecsSinceEpoch(seconds, QTimeZone::utc()).toString(QStringLiteral("dd/MM/yyyy"));
}

}

QDate FriendBook::Birthday::onOrAfter(const QDate& from) const {
    const auto in = [this](int inYear) {
        const QDate date(inYear, month, day);
        return date.isValid() ? date : QDate(inYear, month, QDate(inYear, month, 1).daysInMonth());
    };
    const QDate next = in(from.year());
    return next >= from ? next : in(from.year() + 1);
}

FriendBook::FriendBook(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {
    m_reminderTimer.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_reminderTimer, &QTimer::timeout, this, [this]() {
        m_reminderTimer.setInterval(kReminderEveryMs);
        announceReminders(QDateTime::currentDateTime());
    });
}

void FriendBook::reset() {
    dropPendingReplies();
    m_records.clear();
    m_foldedNotes.clear();
    m_reminderTimer.stop();
    m_birthdays.clear();
    m_activity.clear();
    m_activityAge.invalidate();
    m_activityRunning = false;
    m_birthdaysAsked = false;
    m_account.clear();
    emit contactsChanged();
    emit changed();
}

void FriendBook::load() {
    const QString account = m_hooks.account();
    const auto* store = m_hooks.store();
    if (account.isEmpty() || account == m_account || !store) return;
    m_account = account;
    m_records = store->loadFriendBook(account);
    m_foldedNotes.clear();
    for (auto it = m_records.cbegin(); it != m_records.cend(); ++it) {
        if (!it->note.isEmpty()) m_foldedNotes.insert(it.key(), foldForSearch(it->note));
    }
    restartReminders();
    m_birthdays = store->loadBirthdays();
    emit contactsChanged();
    emit changed();
}

std::optional<FriendBook::Birthday> FriendBook::parseBirthday(const QString& text) {
    static const QRegularExpression kPattern(QStringLiteral(R"(^(\d{1,2})[/-](\d{1,2})(?:[/-](\d{4}))?$)"));
    const auto match = kPattern.match(text);
    if (!match.hasMatch()) return std::nullopt;
    const Birthday day{match.capturedView(1).toInt(), match.capturedView(2).toInt(), match.capturedView(3).toInt()};
    constexpr int kLeapYear = 2000;
    if (!QDate(kLeapYear, day.month, day.day).isValid()) return std::nullopt;
    return day;
}

std::optional<FriendBook::Birthday> FriendBook::birthday(const QString& uid) const {
    return parseBirthday(m_birthdays.value(uid));
}

void FriendBook::learnBirthdays(const QJsonObject& profiles) {
    bool learned = false;
    for (auto it = profiles.begin(); it != profiles.end(); ++it) {
        QString uid = it.key();
        if (uid.endsWith(QLatin1String("_0"))) uid.chop(2);
        const QString text = birthdayText(it.value().toObject());
        if (!parseBirthday(text) || m_birthdays.value(uid) == text) continue;
        m_birthdays.insert(uid, text);
        learned = true;
    }
    if (learned) {
        if (auto* store = m_hooks.store()) store->saveBirthdays(m_birthdays);
        emit changed();
    }
    if (m_birthdays.isEmpty()) askMissingBirthdays();
}

void FriendBook::askMissingBirthdays() {
    ZaloSession* s = session();
    if (!s || std::exchange(m_birthdaysAsked, true)) return;
    const QStringList friends = m_hooks.friends().values();
    const qsizetype wanted = std::min<qsizetype>(friends.size(), kProfileBatch * kMaxProfileBatches);
    for (qsizetype from = 0; from < wanted; from += kProfileBatch) {
        s->fetchUserInfo(friends.mid(from, kProfileBatch), whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
            if (ok) learnBirthdays(data.toObject().value(QLatin1String("changed_profiles")).toObject());
        }));
    }
}

void FriendBook::update(const QString& uid, const Offline::FriendRecord& record) {
    if (record == Offline::FriendRecord{}) m_records.remove(uid);
    else m_records.insert(uid, record);
    if (auto* store = m_hooks.store()) store->saveFriendRecord(m_hooks.account(), uid, record);
}

void FriendBook::setClose(const QString& uid, bool close) {
    Offline::FriendRecord record = m_records.value(uid);
    if (uid.isEmpty() || record.close == close) return;
    record.close = close;
    update(uid, record);
    emit contactsChanged();
    emit changed();
}

void FriendBook::hideFromQuiet(const QString& uid) {
    Offline::FriendRecord record = m_records.value(uid);
    record.quietTs = qMax<qint64>(1, lastContact(uid));
    update(uid, record);
    emit changed();
}

bool FriendBook::hiddenFromQuiet(const QString& uid) const {
    const qint64 hiddenAt = m_records.value(uid).quietTs;
    return hiddenAt > 0 && lastContact(uid) <= hiddenAt;
}

void FriendBook::setNote(const QString& uid, const QString& note) {
    Offline::FriendRecord record = m_records.value(uid);
    const QString text = note.trimmed();
    if (uid.isEmpty() || record.note == text) return;
    record.note = text;
    if (text.isEmpty()) m_foldedNotes.remove(uid);
    else m_foldedNotes.insert(uid, foldForSearch(text));
    update(uid, record);
    emit contactsChanged();
    emit changed();
}

bool FriendBook::noteMatches(const QString& uid, const QStringList& terms, const QString& foldedName) const {
    const QString note = foldedNote(uid);
    return !note.isEmpty() && containsAllTerms(foldedName + QLatin1Char(' ') + note, terms);
}

qint64 FriendBook::lastContact(const QString& uid) const {
    return qMax(m_activity.value(uid).lastTs, m_hooks.lastMessageTs(uid));
}

void FriendBook::setReminderDays(const QString& uid, int days) {
    Offline::FriendRecord record = m_records.value(uid);
    if (uid.isEmpty() || days < 0 || record.remindDays == days) return;
    record.remindDays = days;
    record.remindFrom = days > 0 ? QDateTime::currentMSecsSinceEpoch() : 0;
    record.remindShown = 0;
    update(uid, record);
    restartReminders();
    emit changed();
}

void FriendBook::remindLater(const QString& uid) {
    Offline::FriendRecord record = m_records.value(uid);
    if (record.remindDays == 0) return;
    record.remindFrom = QDateTime::currentMSecsSinceEpoch();
    update(uid, record);
    emit changed();
}

QDate FriendBook::reminderDay(const QString& uid) const {
    const Offline::FriendRecord record = m_records.value(uid);
    if (record.remindDays == 0) return {};
    return QDateTime::fromMSecsSinceEpoch(qMax(record.remindFrom, lastContact(uid))).date().addDays(record.remindDays);
}

QStringList FriendBook::dueReminders(const QDate& today) const {
    QList<std::pair<QDate, QString>> due;
    for (auto it = m_records.cbegin(); it != m_records.cend(); ++it) {
        if (it->remindDays == 0 || !m_hooks.friends().contains(it.key()) || outOfSight(it.key())) continue;
        if (const QDate day = reminderDay(it.key()); day <= today) due.append({day, it.key()});
    }
    std::ranges::sort(due);
    QStringList uids;
    for (const auto& entry : std::as_const(due)) uids.append(entry.second);
    return uids;
}

void FriendBook::announceReminders(const QDateTime& now) {
    if (!m_hooks.signedIn() || now.time().hour() < kQuietUntilHour || now.time().hour() >= kQuietFromHour) return;
    QStringList fresh;
    for (const QString& uid : dueReminders(now.date())) {
        Offline::FriendRecord record = m_records.value(uid);
        if (record.remindShown >= reminderDay(uid).startOfDay().toMSecsSinceEpoch()) continue;
        record.remindShown = now.toMSecsSinceEpoch();
        update(uid, record);
        fresh.append(uid);
    }
    if (fresh.isEmpty()) return;
    emit changed();
    emit remindersDue(fresh);
}

void FriendBook::restartReminders() {
    const bool wanted = std::ranges::any_of(m_records, [](const Offline::FriendRecord& record) { return record.remindDays > 0; });
    if (!wanted) m_reminderTimer.stop();
    else if (!m_reminderTimer.isActive()) {
        m_reminderTimer.start(kFirstReminderDelayMs);
        refreshActivity();
    }
}

void FriendBook::refreshActivity() {
    const auto* store = m_hooks.store();
    if (!store || m_activityRunning || (m_activityAge.isValid() && m_activityAge.elapsed() < kActivityFreshMs)) return;
    const QString path = store->databasePath();
    if (path.isEmpty()) return;
    m_activityRunning = true;
    const auto finish = whileCurrent([this](const Activity& activity) { applyActivity(activity); });
    QThreadPool::globalInstance()->start([path, finish]() {
        const Zalos::Core::ThreadHeapRelease heapRelease;
        const Activity activity = Offline::ZaloOfflineStore::chatActivityAt(path);
        if (QObject* app = QCoreApplication::instance())
            QMetaObject::invokeMethod(app, [finish, activity]() { finish(activity); }, Qt::QueuedConnection);
    });
}

void FriendBook::applyActivity(Activity activity) {
    m_activityRunning = false;
    m_activityAge.start();
    m_activity = std::move(activity);
    emit changed();
}

}
