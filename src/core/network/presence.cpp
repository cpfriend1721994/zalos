#include "presence.h"

#include "base/epoch_time.h"
#include "base/json_view.h"
#include "models/contact_model.h"
#include "models/conversation_model.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QTimer>

#include <utility>

namespace Zalos::Core::Network {

Presence::Presence(Hooks hooks, Models::ConversationModel* conversations, Models::ContactModel* contacts, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_conversations(conversations), m_contacts(contacts),
      m_refreshTimer(new QTimer(this)), m_typingTimer(new QTimer(this)), m_ownStatusTimer(new QTimer(this)) {
    m_refreshTimer->setInterval(kRefreshMs);
    connect(m_refreshTimer, &QTimer::timeout, this, &Presence::refresh);
    m_typingTimer->setInterval(kTypingSweepMs);
    connect(m_typingTimer, &QTimer::timeout, this, &Presence::expireTyping);
    connect(m_ownStatusTimer, &QTimer::timeout, this, &Presence::keepOwnStatus);
}

void Presence::reset() {
    withdrawOwnStatus();
    dropPendingReplies();
    m_refreshTimer->stop();
    m_typingTimer->stop();
    m_onlineIds.clear();
    m_typingUntil.clear();
    m_typingUser.clear();
    m_lastOnline = 0;
    m_lastTypingSent = 0;
}

void Presence::resume() {
    refresh();
    if (m_hooks.windowVisible()) m_refreshTimer->start();
}

void Presence::pause() {
    m_refreshTimer->stop();
}

void Presence::updateOwnStatus() {
    if (!session() || !m_hooks.sharesOwnStatus() || !m_hooks.windowVisible() || m_hooks.locked()) {
        withdrawOwnStatus();
        return;
    }
    if (!m_hooks.windowViewing()) {
        m_ownStatusTimer->stop();
        return;
    }
    if (m_ownStatusTimer->isActive()) return;
    if (!m_shownActive || !m_ownStatusSent.isValid() || m_ownStatusSent.elapsed() >= kRefocusGapMs) {
        reportOwnStatus(OwnStatus::EnterForeground);
    }
    m_ownStatusTimer->start(session()->activeReportIntervalMs());
}

void Presence::keepOwnStatus() {
    if (m_ownStatusTimer->isActive()) reportOwnStatus(OwnStatus::KeepForeground);
}

void Presence::reportOwnStatus(OwnStatus status) {
    ZaloSession* s = session();
    if (!s) return;
    m_shownActive = true;
    m_ownStatusSent.start();
    s->reportActive(static_cast<int>(status), [](bool, const QJsonValue&, const QString&, int) {});
}

void Presence::withdrawOwnStatus() {
    m_ownStatusTimer->stop();
    ZaloSession* s = session();
    if (!std::exchange(m_shownActive, false) || !s) return;
    ++m_withdrawalsInFlight;
    s->reportInactive([self = QPointer<Presence>(this)](bool, const QJsonValue&, const QString&, int) {
        if (self && --self->m_withdrawalsInFlight == 0) emit self->ownStatusSettled();
    });
}

void Presence::finishOwnStatus(int replyWaitMs) {
    withdrawOwnStatus();
    if (m_withdrawalsInFlight == 0) return;
    QEventLoop loop;
    connect(this, &Presence::ownStatusSettled, &loop, &QEventLoop::quit);
    QTimer::singleShot(replyWaitMs, &loop, &QEventLoop::quit);
    loop.exec(QEventLoop::ExcludeUserInputEvents);
}

int Presence::ownStatusIntervalForTesting() const {
    return m_ownStatusTimer->isActive() ? m_ownStatusTimer->interval() : 0;
}

void Presence::trimMemory() {
    const bool wasTyping = !m_typingUntil.isEmpty();
    for (auto it = m_typingUntil.cbegin(); it != m_typingUntil.cend(); ++it) m_conversations->setTyping(it.key(), false);
    m_typingTimer->stop();
    m_typingUntil.clear();
    m_typingUser.clear();
    if (wasTyping) emit statusChanged();
}

void Presence::setOnlineIds(const QSet<QString>& ids) {
    if (m_onlineIds == ids) return;
    m_onlineIds = ids;
    m_conversations->setOnlineIds(ids);
    m_contacts->setOnlineIds(ids);
    emit statusChanged();
}

void Presence::refresh() {
    ZaloSession* s = session();
    if (!s || !m_hooks.windowVisible()) return;
    s->fetchFriendOnlines(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!m_hooks.windowVisible()) return;
        if (ok) {
            QSet<QString> online;
            for (const QJsonValue& v : data.toObject().value("onlines").toArray()) {
                online.insert(idOf(v.toObject().value("userId")));
            }
            setOnlineIds(online);
        }
        const QString current = m_hooks.currentConversation();
        if (!current.isEmpty() && !m_hooks.isGroup(current) && !m_onlineIds.contains(current)) fetchLastOnline();
    }));
}

void Presence::fetchLastOnline() {
    ZaloSession* s = session();
    const QString convId = m_hooks.currentConversation();
    if (!s || convId.isEmpty()) return;
    s->fetchLastOnline(convId, whileCurrent([this, convId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok || convId != m_hooks.currentConversation()) return;
        const QJsonObject obj = data.toObject();
        if (!obj.value("settings").toObject().value("show_online_status").toBool(true)) return;
        const qint64 ts = epochMs(obj.value("lastOnline").toVariant().toLongLong());
        setLastOnline(ts > 0 && ts < kMinPlausibleEpochMs ? -1 : ts);
    }));
}

void Presence::setLastOnline(qint64 value) {
    if (m_lastOnline == value) return;
    m_lastOnline = value;
    emit statusChanged();
}

void Presence::handlePush(const QString& userId, qint64 lastOnline, int online) {
    if (!session() || userId.isEmpty()) return;
    const bool current = userId == m_hooks.currentConversation();
    if (online == 0 || online == 1) {
        const bool isOnlineNow = online == 1;
        if (isOnlineNow != m_onlineIds.contains(userId)) {
            if (isOnlineNow) m_onlineIds.insert(userId);
            else m_onlineIds.remove(userId);
            m_conversations->setOnline(userId, isOnlineNow);
            m_contacts->setOnline(userId, isOnlineNow);
            if (current) emit statusChanged();
        }
    }
    if (current && !m_hooks.isGroup(userId) && lastOnline > 0) {
        const qint64 ts = epochMs(lastOnline);
        setLastOnline(ts < kMinPlausibleEpochMs ? -1 : ts);
    }
}

QString Presence::lastOnlineText() const {
    if (m_lastOnline < 0) return {};
    if (m_lastOnline == 0) return t("Truy cập gần đây", "Recently active");
    const qint64 minutes = (QDateTime::currentMSecsSinceEpoch() - m_lastOnline) / 60000;
    if (minutes < 1) return t("Vừa mới truy cập", "Just now");
    if (minutes < 60) return t("Truy cập %1 phút trước", "Last seen %1m ago").arg(minutes);
    if (minutes < 24 * 60) return t("Truy cập %1 giờ trước", "Last seen %1h ago").arg(minutes / 60);
    const qint64 days = minutes / (24 * 60);
    if (days == 1) return t("Truy cập hôm qua", "Last seen yesterday");
    if (days < 7) return t("Truy cập %1 ngày trước", "Last seen %1d ago").arg(days);
    return t("Truy cập %1", "Last seen %1").arg(QDateTime::fromMSecsSinceEpoch(m_lastOnline).toString("dd/MM/yyyy"));
}

void Presence::notifyTyping() {
    ZaloSession* s = session();
    const QString convId = m_hooks.currentConversation();
    if (!s || m_hooks.blocksTyping() || convId.isEmpty() || convId == m_hooks.cloudId()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - m_lastTypingSent < kTypingSendGapMs) return;
    m_lastTypingSent = now;
    s->sendTyping(convId, m_hooks.isGroup(convId), [](bool, const QJsonValue&, const QString&, int) {});
}

void Presence::handleTyping(const QString& threadId, const QString& userId, bool isGroup) {
    if (userId == m_hooks.myUid() || threadId.isEmpty()) return;
    m_typingUntil.insert(threadId, QDateTime::currentMSecsSinceEpoch() + kTypingShownMs);
    QString typingName;
    if (isGroup && !userId.isEmpty()) {
        m_typingUser.insert(threadId, userId);
        typingName = m_hooks.displayName(userId);
    } else {
        m_typingUser.remove(threadId);
    }
    m_conversations->setTyping(threadId, true, typingName);
    if (!m_typingTimer->isActive()) m_typingTimer->start();
    if (threadId == m_hooks.currentConversation()) emit statusChanged();
}

void Presence::stopTyping(const QString& threadId) {
    const bool wasTyping = m_typingUntil.remove(threadId);
    m_typingUser.remove(threadId);
    m_conversations->setTyping(threadId, false);
    if (wasTyping && threadId == m_hooks.currentConversation()) emit statusChanged();
}

void Presence::expireTyping() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QStringList ended;
    for (auto it = m_typingUntil.cbegin(); it != m_typingUntil.cend(); ++it) {
        if (it.value() < now) ended.append(it.key());
    }
    for (const QString& threadId : std::as_const(ended)) stopTyping(threadId);
    if (m_typingUntil.isEmpty()) m_typingTimer->stop();
}

QString Presence::typingText(const QString& threadId) const {
    if (m_typingUser.contains(threadId) && m_hooks.isGroup(threadId)) {
        const QString name = m_hooks.displayName(m_typingUser.value(threadId));
        if (!name.isEmpty()) return t("%1 đang soạn tin...", "%1 is typing...").arg(name);
    }
    return t("Đang soạn tin...", "Typing...");
}

}
