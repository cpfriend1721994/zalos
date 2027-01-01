#include "message_removal.h"

#include "base/json_view.h"
#include "models/message_model.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QEventLoop>
#include <QJsonArray>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {


MessageRemoval::MessageRemoval(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_recallTimer(new QTimer(this)),
      m_pendingMsgDeleteTimer(new QTimer(this)), m_pendingDeleteTimer(new QTimer(this)),
      m_deleteQueueTimer(new QTimer(this)) {
    m_recallTimer->setSingleShot(true);
    m_recallTimer->setInterval(kRecallUndoMs);
    connect(m_recallTimer, &QTimer::timeout, this, &MessageRemoval::commitPendingRecall);
    m_pendingMsgDeleteTimer->setSingleShot(true);
    m_pendingMsgDeleteTimer->setInterval(kMessageDeleteUndoMs);
    connect(m_pendingMsgDeleteTimer, &QTimer::timeout, this, &MessageRemoval::commitPendingMessageDeletes);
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
    m_recallingTogether.clear();
    m_msgDeletesInFlight = 0;
    m_deletesInFlight.clear();
    m_pendingMsgDeleteTimer->stop();
    m_pendingMsgDeletes.clear();
    m_msgDeleteRestore.clear();
    m_pendingDeleteTimer->stop();
    m_pendingDeletes.clear();
    m_deleteQueueTimer->stop();
    m_deleteQueue.clear();
    m_deletesOpen.clear();
    m_deleteRestore.clear();
    emit pendingMessageDeleteChanged();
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
    if (!Models::MessageModel::isServerId(msgId) || m_recallingTogether.contains(msgId)) return false;
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    if (raw.isEmpty()) return false;
    const QString from = idOf(raw.value("uidFrom"));
    return from == "0" || from == m_hooks.myUid();
}

bool MessageRemoval::canRecallTogether(const QString& convId, const QStringList& msgIds) const {
    const Models::MessageModel* model = m_hooks.messages ? m_hooks.messages() : nullptr;
    const ZaloSession* active = session();
    if (!model || !active || msgIds.isEmpty()) return false;
    const qint64 windowMs = active->recallWindowMs();
    const qint64 oldest = windowMs > 0 ? QDateTime::currentMSecsSinceEpoch() - windowMs : 0;
    return std::all_of(msgIds.cbegin(), msgIds.cend(), [&](const QString& msgId) {
        const Models::MessageItem item = model->message(convId, msgId);
        return !item.id.isEmpty() && item.isMine && !item.isRecalled && !item.isE2EE && !item.cliMsgId.isEmpty()
               && item.type() != Models::MessageType::Call && item.ts > oldest && Models::MessageModel::isServerId(msgId)
               && !m_recallingTogether.contains(msgId);
    });
}

bool MessageRemoval::recallMessages(const QString& convId, const QStringList& msgIds) {
    if (msgIds.size() > kMaxRecallTogether || !canRecallTogether(convId, msgIds)
        || !std::ranges::all_of(msgIds, [this](const QString& msgId) { return canRecall(msgId); })) {
        notice(t("Có tin nhắn đã chọn không thu hồi được nữa.", "Some selected messages can no longer be recalled."));
        return false;
    }
    if (msgIds.contains(m_pendingRecallId)) undoRecallMessage();
    QJsonArray entries;
    qint64 clientId = QDateTime::currentMSecsSinceEpoch();
    for (const QString& msgId : msgIds) {
        entries.append(QJsonObject{{"cliMsgId", clientId++},
                                   {"cliMsgIdUndo", m_hooks.rawMessage(msgId).value("cliMsgId")},
                                   {"globalMsgId", msgId}});
        m_recallingTogether.claim(msgId);
    }
    ++m_recallsInFlight;
    emit recallingTogetherChanged();
    session()->undoMessages(convId, m_hooks.isGroup(convId), entries,
        whileCurrent([this, convId, msgIds](bool ok, const QJsonValue&, const QString& error, int code) {
            --m_recallsInFlight;
            for (const QString& msgId : msgIds) m_recallingTogether.release(msgId);
            if (ok) {
                for (const QString& msgId : msgIds) emit recalled(convId, msgId, t("Tin nhắn đã được thu hồi", "Message recalled"));
            } else {
                failNotice("Không thu hồi được các tin nhắn: ", "Couldn't recall the messages: ", error, code);
            }
            emit recallingTogetherChanged();
            if (!hasOpenWork()) emit settled();
        }));
    return true;
}

void MessageRemoval::recallMessage(const QString& msgId) {
    if (!Models::MessageModel::isServerId(msgId) || m_recallingTogether.contains(msgId)) return;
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
    commitPendingMessageDeletes();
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
    stageMessageDeletes({msgId});
}

void MessageRemoval::deleteMessagesForMe(const QStringList& msgIds) {
    stageMessageDeletes(msgIds);
}

void MessageRemoval::stageMessageDeletes(const QStringList& msgIds) {
    commitPendingMessageDeletes();
    Models::MessageModel* model = m_hooks.messages ? m_hooks.messages() : nullptr;
    QSet<QString> seen;
    for (const QString& msgId : msgIds) {
        if (msgId.isEmpty() || seen.contains(msgId)) continue;
        seen.insert(msgId);
        if (m_msgDeleteRestore.contains(msgId) || m_deletesInFlight.contains(msgId)) continue;
        const QString convId = m_hooks.threadOf(msgId);
        const QJsonObject raw = m_hooks.rawMessage(msgId);
        const Models::MessageItem item = model ? model->message(convId, msgId) : Models::MessageItem{};
        if (item.id.isEmpty()) {
            sendDeleteForMe(convId, msgId, raw, std::nullopt);
            continue;
        }
        m_pendingMsgDeletes.append(PendingMessageDelete{convId, item, raw});
        model->removeMessage(convId, msgId);
    }
    if (m_pendingMsgDeletes.isEmpty()) return;
    if (m_hooks.revalidateReply) m_hooks.revalidateReply();
    m_pendingMsgDeleteTimer->start();
    emit pendingMessageDeleteChanged();
}

void MessageRemoval::undoDeleteMessages() {
    if (m_pendingMsgDeletes.isEmpty()) return;
    m_pendingMsgDeleteTimer->stop();
    const QVector<PendingMessageDelete> items = std::exchange(m_pendingMsgDeletes, {});
    emit pendingMessageDeleteChanged();
    if (Models::MessageModel* model = m_hooks.messages ? m_hooks.messages() : nullptr) {
        QStringList order;
        QHash<QString, QVector<Models::MessageItem>> grouped;
        for (const PendingMessageDelete& entry : items) {
            if (!grouped.contains(entry.convId)) order.append(entry.convId);
            grouped[entry.convId].append(entry.item);
        }
        for (const QString& convId : std::as_const(order)) model->mergeMessages(convId, grouped.value(convId));
    }
    notice(items.size() > 1 ? t("Đã khôi phục %1 tin nhắn", "Restored %1 messages").arg(items.size())
                            : t("Đã khôi phục tin nhắn", "Message restored"));
}

void MessageRemoval::commitPendingMessageDeletes() {
    if (m_pendingMsgDeletes.isEmpty()) return;
    m_pendingMsgDeleteTimer->stop();
    const QVector<PendingMessageDelete> items = std::exchange(m_pendingMsgDeletes, {});
    emit pendingMessageDeleteChanged();
    for (const PendingMessageDelete& entry : items) sendDeleteForMe(entry.convId, entry.item.id, entry.raw, entry);
}

QVector<Models::MessageItem> MessageRemoval::withoutDeleting(QVector<Models::MessageItem> items) const {
    if (m_pendingMsgDeletes.isEmpty() && m_msgDeletesInFlight == 0) return items;
    items.removeIf([this](const Models::MessageItem& item) {
        return m_deletesInFlight.contains(item.id)
               || std::any_of(m_pendingMsgDeletes.cbegin(), m_pendingMsgDeletes.cend(),
                              [&item](const PendingMessageDelete& entry) { return entry.item.id == item.id; });
    });
    return items;
}

void MessageRemoval::sendDeleteForMe(const QString& convId, const QString& msgId, const QJsonObject& raw,
                                     std::optional<PendingMessageDelete> backup) {
    ZaloSession* active = session();
    if (raw.isEmpty() || !active) {
        emit removed(convId, msgId, false);
        return;
    }
    if (!m_deletesInFlight.claim(msgId)) return;
    if (backup) m_msgDeleteRestore.insert(msgId, *backup);
    ++m_msgDeletesInFlight;
    active->deleteMessage(convId, m_hooks.isGroup(convId), raw, true,
        whileCurrent([this, convId, msgId](bool ok, const QJsonValue&, const QString& error, int code) {
            --m_msgDeletesInFlight;
            m_deletesInFlight.release(msgId);
            const PendingMessageDelete restored = m_msgDeleteRestore.take(msgId);
            if (!ok) {
                if (!restored.item.id.isEmpty() && m_hooks.messages && m_hooks.messages()) {
                    m_hooks.messages()->mergeMessages(restored.convId, {restored.item});
                }
                failNotice("Không xóa được tin nhắn: ", "Couldn't delete the message: ", error, code);
            } else {
                emit removed(convId, msgId, false);
            }
            if (!hasOpenWork()) emit settled();
        }));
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
        sendDeleteForMe(m_hooks.threadOf(id), id, m_hooks.rawMessage(id), std::nullopt);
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
