#include "friend_book.h"

#include "zalo_session.h"
#include "core/base/memory_tuning.h"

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

FriendBook::FriendBook(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void FriendBook::reset() {
    dropPendingReplies();
    m_records.clear();
    m_birthdays.clear();
    m_activity.clear();
    m_activityAge.invalidate();
    m_activityRunning = false;
    m_birthdaysAsked = false;
    m_account.clear();
    emit closeChanged();
    emit changed();
}

void FriendBook::load() {
    const QString account = m_hooks.account();
    const auto* store = m_hooks.store();
    if (account.isEmpty() || account == m_account || !store) return;
    m_account = account;
    m_records = store->loadFriendBook(account);
    m_birthdays = store->loadBirthdays();
    emit closeChanged();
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
    emit closeChanged();
    emit changed();
}

void FriendBook::hideFromQuiet(const QString& uid) {
    Offline::FriendRecord record = m_records.value(uid);
    record.quietTs = qMax<qint64>(1, m_activity.value(uid).lastTs);
    update(uid, record);
    emit changed();
}

bool FriendBook::hiddenFromQuiet(const QString& uid) const {
    const qint64 hiddenAt = m_records.value(uid).quietTs;
    return hiddenAt > 0 && m_activity.value(uid).lastTs <= hiddenAt;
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
