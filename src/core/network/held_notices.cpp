#include "held_notices.h"

#include "incoming_batch.h"

#include <QTimer>

#include <utility>

namespace Zalos::Core::Network {

HeldNotices::HeldNotices(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_askTimer(new QTimer(this)) {
    m_askTimer->setSingleShot(true);
    connect(m_askTimer, &QTimer::timeout, this, &HeldNotices::ask);
}

void HeldNotices::reset() {
    dropPendingReplies();
    m_threads.clear();
    m_askTimer->stop();
    m_lastSound.invalidate();
}

void HeldNotices::hold(const HeldNotice& notice) {
    if (notice.threadId.isEmpty()) return;
    const bool known = m_threads.contains(notice.threadId);
    HeldThread& thread = m_threads[notice.threadId];
    if (!known) {
        thread.isGroup = notice.isGroup;
        armDeadline(notice.threadId, thread);
    }
    thread.notices.append(notice);
    if (thread.notices.size() > kMaxPerThread) thread.notices.removeFirst();
    if (thread.askRound == 0 && !m_askTimer->isActive()) m_askTimer->start(m_askMs);
}

void HeldNotices::forget(const QString& threadId, const QString& msgId) {
    const auto it = m_threads.find(threadId);
    if (it == m_threads.end()) return;
    it->notices.removeIf([&msgId](const HeldNotice& notice) { return notice.item.id == msgId; });
    if (it->notices.isEmpty()) m_threads.erase(it);
}

void HeldNotices::forgetUpTo(const QString& threadId, const QString& lastMsgId) {
    const auto it = m_threads.find(threadId);
    const qulonglong last = numericMessageId(lastMsgId);
    if (it == m_threads.end() || last == 0) return;
    it->notices.removeIf([last](const HeldNotice& notice) { return numericMessageId(notice.item.id) <= last; });
    if (it->notices.isEmpty()) m_threads.erase(it);
}

void HeldNotices::askAgain() {
    if (m_threads.isEmpty()) return;
    for (auto it = m_threads.begin(); it != m_threads.end(); ++it) {
        it->askRound = 0;
        if (it->extensions >= kMaxExtensions) continue;
        ++it->extensions;
        armDeadline(it.key(), it.value());
    }
    m_askTimer->start(m_askMs);
}

void HeldNotices::armDeadline(const QString& threadId, HeldThread& thread) {
    thread.deadline = ++m_deadlineSeq;
    QTimer::singleShot(m_holdMs, this, [this, threadId, deadline = thread.deadline]() {
        const auto it = m_threads.constFind(threadId);
        if (it != m_threads.cend() && it->deadline == deadline) release({threadId});
    });
}

void HeldNotices::ask() {
    const quint64 round = ++m_round;
    QStringList groups;
    QStringList users;
    for (auto it = m_threads.begin(); it != m_threads.end(); ++it) {
        if (it->askRound != 0) continue;
        it->askRound = round;
        (it->isGroup ? groups : users).append(it.key());
    }
    for (qsizetype i = 0; i < qMax(groups.size(), users.size()); i += kAskBatch) {
        const QStringList askedGroups = groups.mid(i, kAskBatch);
        const QStringList askedUsers = users.mid(i, kAskBatch);
        m_hooks.fetchPoints(askedGroups, askedUsers, whileCurrent([this, round, asked = askedGroups + askedUsers](bool ok) {
            QStringList answered;
            for (const QString& id : asked) {
                const auto it = m_threads.find(id);
                if (it == m_threads.end() || it->askRound != round) continue;
                if (ok) answered.append(id);
                else it->askRound = 0;
            }
            if (!answered.isEmpty()) release(answered);
        }));
    }
}

void HeldNotices::release(const QStringList& threadIds) {
    QVector<HeldNotice> due;
    for (const QString& id : threadIds) {
        const HeldThread thread = m_threads.take(id);
        for (auto it = thread.notices.crbegin(); it != thread.notices.crend(); ++it) {
            if (!m_hooks.stillUnread(*it)) continue;
            due.append(*it);
            break;
        }
    }
    if (due.isEmpty()) return;
    const bool soundAllowed = !m_lastSound.isValid() || m_lastSound.hasExpired(kSoundGapMs);
    if (m_hooks.announce(due, soundAllowed)) m_lastSound.start();
}

}
