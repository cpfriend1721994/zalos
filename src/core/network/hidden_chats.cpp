#include "hidden_chats.h"

#include "platform/app_lock.h"
#include "base/app_settings.h"
#include "zalo_api_client.h"
#include "base/json_view.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>

namespace Zalos::Core::Network {

namespace {

constexpr auto kFailedAttemptsKey = "security/hiddenPinFailures";
constexpr auto kBlockedUntilKey = "security/hiddenPinBlockedUntil";

bool isPinShaped(const QString& text) {
    static const QRegularExpression fourDigits(QStringLiteral("^\\d{4}$"));
    return fourDigits.match(text).hasMatch();
}

}

HiddenChats::HiddenChats(ZaloApiClient* api, QObject* parent)
    : QObject(parent), m_api(api), m_refreshTimer(new QTimer(this)) {
    m_refreshTimer->setInterval(24 * 60 * 60 * 1000);
    connect(m_refreshTimer, &QTimer::timeout, this, &HiddenChats::load);
    AppSettings::Scope settings;
    m_failedAttempts = qMax(0, settings.value(kFailedAttemptsKey, 0).toInt());
    m_blockedUntil = settings.value(kBlockedUntilKey, 0).toLongLong();
}

QString HiddenChats::localized(const QString& vi, const QString& en) const {
    return m_hooks.localize ? m_hooks.localize(vi, en) : vi;
}

QString HiddenChats::friendly(const QString& error) const {
    return m_hooks.friendlyError ? m_hooks.friendlyError(error) : error;
}

QString HiddenChats::pinDigest(const QString& pin) {
    return QString::fromLatin1(QCryptographicHash::hash(pin.toUtf8(), QCryptographicHash::Md5).toHex());
}

bool HiddenChats::couldBePin(const QString& text) {
    return isPinShaped(text);
}

int HiddenChats::retryAfterSeconds() const {
    const qint64 left = m_blockedUntil - QDateTime::currentMSecsSinceEpoch();
    return left > 0 ? int((left + 999) / 1000) : 0;
}

bool HiddenChats::attemptPin(const QString& pin) {
    if (retryAfterSeconds() > 0 || !isPinShaped(pin)) return false;
    return checkPin(pin);
}

bool HiddenChats::revealForQuery(const QString& query) {
    if (!isPinShaped(query) || m_pinHash.isEmpty()) {
        m_lastRevealKey.clear();
        return false;
    }
    if (retryAfterSeconds() > 0) return false;
    const QString key = QStringLiteral("%1|%2").arg(query, m_pinHash);
    if (key == m_lastRevealKey) return m_lastRevealResult;
    m_lastRevealKey = key;
    m_lastRevealResult = checkPin(query);
    return m_lastRevealResult;
}

bool HiddenChats::checkPin(const QString& pin) {
    if (m_pinHash.isEmpty()) return false;
    if (pinDigest(pin) == m_pinHash) {
        resetAttempts();
        return true;
    }
    if (++m_failedAttempts >= Platform::AppLock::kFreeAttempts) {
        m_blockedUntil = QDateTime::currentMSecsSinceEpoch() + Platform::AppLock::kPenaltySeconds * 1000;
        m_lastRevealKey.clear();
    }
    saveAttempts();
    emit retryChanged();
    return false;
}

void HiddenChats::resetAttempts() {
    if (m_failedAttempts == 0 && m_blockedUntil == 0) return;
    m_failedAttempts = 0;
    m_blockedUntil = 0;
    saveAttempts();
    emit retryChanged();
}

void HiddenChats::saveAttempts() const {
    AppSettings::Scope settings;
    if (m_failedAttempts > 0 || m_blockedUntil > 0) {
        settings.setValue(kFailedAttemptsKey, m_failedAttempts);
        settings.setValue(kBlockedUntilKey, m_blockedUntil);
    } else {
        settings.remove(kFailedAttemptsKey);
        settings.remove(kBlockedUntilKey);
    }
}

void HiddenChats::relockUnless(const QString& currentId) {
    if (!m_unlockedId.isEmpty() && m_unlockedId != currentId) m_unlockedId.clear();
}

void HiddenChats::markUnread(qint64 ts) {
    if (m_unread || (ts > 0 && ts <= m_dismissedAt)) return;
    m_unread = true;
    emit unreadChanged();
}

void HiddenChats::dismissUnread() {
    m_dismissedAt = QDateTime::currentMSecsSinceEpoch();
    AppSettings::Scope settings;
    settings.setValue("settings/hiddenUnreadDismissedAt", m_dismissedAt);
    if (!m_unread) return;
    m_unread = false;
    emit unreadChanged();
}

void HiddenChats::reset() {
    m_threads.clear();
    m_pinHash.clear();
    m_unlockedId.clear();
    m_unread = false;
    if (m_refreshTimer) m_refreshTimer->stop();
}

void HiddenChats::load() {
    if (!loggedIn()) return;
    m_api->session()->fetchHiddenConversations([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        const QJsonObject obj = data.toObject();
        QSet<QString> ids;
        for (const QJsonValue& v : obj.value(QStringLiteral("threads")).toArray()) {
            const QString id = idOf(v.toObject().value(QStringLiteral("thread_id")));
            if (!id.isEmpty()) ids.insert(id);
        }
        const QString pin = obj.value(QStringLiteral("pin")).toString().trimmed().toLower();
        if (pin != m_pinHash) {
            m_pinHash = pin;
            emit pinChanged();
        }
        setThreads(ids);
        if (m_refreshTimer) m_refreshTimer->start();
    });
}

void HiddenChats::setThreads(const QSet<QString>& ids) {
    m_threads = ids;
    emit threadsChanged();
}

void HiddenChats::setHidden(const QString& id, bool isGroup, bool hide, const QString& currentId, bool allowed) {
    const QString op = hide ? QStringLiteral("hide") : QStringLiteral("unhide");
    if (id.isEmpty() || !allowed) {
        emit opFinished(op, false);
        return;
    }
    m_api->session()->setHiddenConversation(id, isGroup, hide,
                                            [this, id, hide, op, currentId](bool ok, const QJsonValue&, const QString&, int) {
        if (!ok) {
            emit opFinished(op, false);
            return;
        }
        QSet<QString> next = m_threads;
        if (hide) {
            next.insert(id);
            if (id == currentId) m_unlockedId = id;
        } else {
            next.remove(id);
        }
        setThreads(next);
        emit opFinished(op, true);
    });
}

void HiddenChats::setPin(const QString& pin, const std::function<void()>& onSaved) {
    static const QRegularExpression fourDigits(QStringLiteral("^\\d{4}$"));
    if (!loggedIn() || !fourDigits.match(pin).hasMatch()) {
        emit opFinished(QStringLiteral("pin"), false);
        return;
    }
    const QString digest = pinDigest(pin);
    m_api->session()->updateHiddenConversPin(digest, [this, digest, onSaved](bool ok, const QJsonValue&,
                                                                             const QString& error, int code) {
        if (!ok) {
            emit notice(code < 0 && error != QLatin1String("decrypt_failed")
                            ? localized("Không có kết nối. Vui lòng thử lại sau", "No connection. Please try again later")
                            : localized("Có lỗi trong quá trình thay đổi mã PIN. Vui lòng thử lại (%1)",
                                        "Couldn't change the PIN. Please try again (%1)").arg(code));
            emit opFinished(QStringLiteral("pin"), false);
            return;
        }
        m_pinHash = digest;
        emit pinChanged();
        emit opFinished(QStringLiteral("pin"), true);
        if (onSaved) onSaved();
    });
}

void HiddenChats::resetPin() {
    if (!loggedIn()) {
        emit opFinished(QStringLiteral("reset"), false);
        return;
    }
    m_api->session()->resetHiddenConversPin([this](bool ok, const QJsonValue&, const QString& error, int) {
        if (!ok) {
            emit notice(localized("Không thể xóa mã PIN: ", "Couldn't remove the PIN: ") + friendly(error));
            emit opFinished(QStringLiteral("reset"), false);
            return;
        }
        applyRemoteReset();
        emit notice(localized("Đã xóa thành công mã PIN và các trò chuyện ẩn",
                              "The PIN and the hidden conversations were removed"));
        emit opFinished(QStringLiteral("reset"), true);
    });
}

void HiddenChats::applyRemotePin(const QString& hash) {
    m_pinHash = hash;
    emit pinChanged();
}

void HiddenChats::applyRemoteReset() {
    const QSet<QString> dropped = m_threads;
    m_pinHash.clear();
    emit pinChanged();
    emit dropRequested(dropped);
    setThreads({});
}

}
