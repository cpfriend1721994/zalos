#include "message_removal.h"

#include "json_view.h"
#include "models/message_model.h"
#include "zalo_session.h"

#include <QEventLoop>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

using Detail::idOf;

MessageRemoval::MessageRemoval(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_recallTimer(new QTimer(this)),
      m_pendingDeleteTimer(new QTimer(this)), m_deleteQueueTimer(new QTimer(this)) {
    m_recallTimer->setSingleShot(true);
    m_recallTimer->setInterval(kRecallUndoMs);
    connect(m_recallTimer, &QTimer::timeout, this, &MessageRemoval::commitPendingRecall);
    m_pendingDeleteTimer->setSingleShot(true);
    m_pendingDeleteTimer->setInterval(kDeleteUndoMs);
    connect(m_pendingDeleteTimer, &QTimer::timeout, this, &MessageRemoval::commitPendingDelete);
    m_deleteQueueTimer->setSingleShot(true);
    m_deleteQueueTimer->setInterval(kDeletePaceMs);
    connect(m_deleteQueueTimer, &QTimer::timeout, this, &MessageRemoval::pumpDeleteQueue);
}

void MessageRemoval::reset() {
    dropPendingReplies();
    undoRecallMessage();
    m_recallsInFlight = 0;
    m_deletesInFlight.clear();
    m_pendingDeleteTimer->stop();
    m_pendingDeletes.clear();
    m_deleteQueueTimer->stop();
    m_deleteQueue.clear();
    m_deletesOpen.clear();
    m_deleteRestore.clear();
    emit pendingDeleteChanged();
}

QString MessageRemoval::undoTargetOf(const QJsonObject& msg) {
    const QJsonValue raw = msg.value("content");
    if (!raw.isObject()) return {};
    const QJsonObject content = raw.toObject();
    if (!content.contains(QLatin1String("deleteMsg"))) return {};
    const QString id = idOf(content.value(QLatin1String("globalMsgId")));
    if (id.isEmpty() || id == "0" || id == idOf(msg.value("msgId"))) return {};
    return id;
}

bool MessageRemoval::canRecall(const QString& msgId) const {
    if (!Models::MessageModel::isServerId(msgId)) return false;
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    if (raw.isEmpty()) return false;
    const QString from = idOf(raw.value("uidFrom"));
    return from == "0" || from == m_hooks.myUid();
}

void MessageRemoval::recallMessage(const QString& msgId) {
    if (!Models::MessageModel::isServerId(msgId)) return;
    if (m_hooks.rawMessage(msgId).isEmpty() || !session()) return;
    if (msgId == m_pendingRecallId) return;
    commitPendingRecall();
    m_pendingRecallId = msgId;
    m_pendingRecallConvId = m_hooks.threadOf(msgId);
    m_recallTimer->start();
    emit pendingRecallChanged();
}

void MessageRemoval::undoRecallMessage() {
    if (m_pendingRecallId.isEmpty()) return;
    m_recallTimer->stop();
    m_pendingRecallId.clear();
    m_pendingRecallConvId.clear();
    emit pendingRecallChanged();
}

void MessageRemoval::commitPendingRecall() {
    if (m_pendingRecallId.isEmpty()) return;
    m_recallTimer->stop();
    const QString convId = std::exchange(m_pendingRecallConvId, {});
    const QString msgId = std::exchange(m_pendingRecallId, {});
    emit pendingRecallChanged();
    sendRecall(convId, msgId);
}

void MessageRemoval::finishPending(int replyWaitMs) {
    commitPendingRecall();
    commitPendingDelete();
    if (!hasOpenWork()) return;
    const qsizetype waitMs = std::min<qsizetype>(replyWaitMs + m_deleteQueue.size() * kDeletePaceMs, kMaxFinishWaitMs);
    QEventLoop loop;
    connect(this, &MessageRemoval::settled, &loop, &QEventLoop::quit);
    QTimer::singleShot(static_cast<int>(waitMs), &loop, &QEventLoop::quit);
    loop.exec(QEventLoop::ExcludeUserInputEvents);
}

void MessageRemoval::sendRecall(const QString& convId, const QString& msgId) {
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    ZaloSession* active = session();
    if (raw.isEmpty() || !active) return;
    ++m_recallsInFlight;
    active->undoMessage(convId, m_hooks.isGroup(convId), raw,
        whileCurrent([this, convId, msgId](bool ok, const QJsonValue&, const QString& error, int code) {
            --m_recallsInFlight;
            if (ok) emit recalled(convId, msgId, t("Tin nhắn đã được thu hồi", "Message recalled"));
            else failNotice("Không thu hồi được tin nhắn: ", "Couldn't recall the message: ", error, code);
            if (!hasOpenWork()) emit settled();
        }));
}

void MessageRemoval::deleteMessageForMe(const QString& msgId) {
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    const QString convId = m_hooks.threadOf(msgId);
    ZaloSession* active = session();
    if (raw.isEmpty() || !active) {
        emit removed(convId, msgId, false);
        return;
    }
    if (!m_deletesInFlight.claim(msgId)) return;
    active->deleteMessage(convId, m_hooks.isGroup(convId), raw, true,
        whileCurrent([this, convId, msgId](bool ok, const QJsonValue&, const QString& error, int code) {
            m_deletesInFlight.release(msgId);
            if (!ok) {
                failNotice("Không xóa được tin nhắn: ", "Couldn't delete the message: ", error, code);
                return;
            }
            emit removed(convId, msgId, false);
        }));
}

void MessageRemoval::deleteMessagesForMe(const QStringList& msgIds) {
    for (const QString& id : msgIds) deleteMessageForMe(id);
}

void MessageRemoval::deleteMessageForEveryone(const QString& msgId) {
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    const QString convId = m_hooks.threadOf(msgId);
    ZaloSession* active = session();
    if (raw.isEmpty() || !active || !m_hooks.isGroup(convId)) {
        notice(t("Chưa xóa được tin nhắn này cho mọi người.", "This message couldn't be deleted for everyone."));
        return;
    }
    if (!m_deletesInFlight.claim(msgId)) return;
    active->deleteMessage(convId, true, raw, false,
        whileCurrent([this, convId, msgId](bool ok, const QJsonValue&, const QString& error, int code) {
            m_deletesInFlight.release(msgId);
            if (!ok) {
                failNotice("Không xóa được tin nhắn: ", "Couldn't delete the message: ", error, code);
                return;
            }
            emit removed(convId, msgId, true);
            notice(t("Đã xóa tin nhắn cho mọi người.", "Message deleted for everyone."));
        }));
}

void MessageRemoval::deleteCloudItems(const QStringList& msgIds) {
    for (const QString& id : msgIds) {
        if (id.isEmpty()) continue;
        if (!m_hooks.mapToCloud(id)) return;
        deleteMessageForMe(id);
    }
}

void MessageRemoval::deleteConversationWithUndo(const QString& id) {
    if (id.isEmpty() || !m_hooks.conversations()->contains(id)) return;
    stageConversationDeletes({id});
}

void MessageRemoval::stageConversationDeletes(const QStringList& ids) {
    commitPendingDelete();
    Models::ConversationModel* conversations = m_hooks.conversations();
    conversations->beginBatch();
    for (const QString& id : ids) {
        if (!conversations->contains(id)) continue;
        m_pendingDeletes.append(conversations->conversation(id));
        m_hooks.leaveConversation(id);
        conversations->removeConversation(id);
    }
    conversations->endBatch();
    if (m_pendingDeletes.isEmpty()) return;
    m_pendingDeleteTimer->start();
    emit pendingDeleteChanged();
}

void MessageRemoval::undoDeleteConversation() {
    if (m_pendingDeletes.isEmpty()) return;
    m_pendingDeleteTimer->stop();
    Models::ConversationModel* conversations = m_hooks.conversations();
    conversations->beginBatch();
    for (const Models::ConversationItem& item : std::as_const(m_pendingDeletes)) conversations->upsertConversation(item);
    conversations->endBatch();
    m_pendingDeletes.clear();
    emit pendingDeleteChanged();
}

void MessageRemoval::commitPendingDelete() {
    if (m_pendingDeletes.isEmpty()) return;
    m_pendingDeleteTimer->stop();
    const QVector<Models::ConversationItem> items = std::exchange(m_pendingDeletes, {});
    for (const Models::ConversationItem& item : items) m_deleteRestore.insert(item.id, item);
    emit pendingDeleteChanged();
    for (const Models::ConversationItem& item : items) m_deleteQueue.append(item.id);
    pumpDeleteQueue();
}

void MessageRemoval::pumpDeleteQueue() {
    if (m_deleteQueue.isEmpty() || m_deleteQueueTimer->isActive()) return;
    const QString id = m_deleteQueue.takeFirst();
    m_deletesOpen.insert(id);
    m_hooks.deleteConversation(id);
    m_deleteQueueTimer->start();
}

void MessageRemoval::restoreConversation(const QString& id) {
    if (const auto item = takeDeletedConversation(id)) m_hooks.conversations()->upsertConversation(*item);
    finishDelete(id);
}

void MessageRemoval::finishDelete(const QString& id) {
    m_deleteRestore.remove(id);
    if (m_deletesOpen.remove(id) && !hasOpenWork()) emit settled();
}

std::optional<Models::ConversationItem> MessageRemoval::takeDeletedConversation(const QString& id) {
    const auto it = m_deleteRestore.constFind(id);
    if (it == m_deleteRestore.cend()) return std::nullopt;
    const Models::ConversationItem item = *it;
    m_deleteRestore.erase(it);
    return item;
}

}
