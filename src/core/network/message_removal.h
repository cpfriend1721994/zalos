#pragma once

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QVector>

#include <functional>
#include <optional>

#include "in_flight_keys.h"
#include "models/conversation_model.h"
#include "models/message_model.h"
#include "session_service.h"

class QTimer;

namespace Zalos::Core::Network {

class MessageRemoval : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(QString pendingDeleteConversation READ pendingDeleteConversation NOTIFY pendingDeleteChanged FINAL)
    Q_PROPERTY(int pendingDeleteCount READ pendingDeleteCount NOTIFY pendingDeleteChanged FINAL)
    Q_PROPERTY(int pendingMessageDeleteCount READ pendingMessageDeleteCount NOTIFY pendingMessageDeleteChanged FINAL)
    Q_PROPERTY(QString pendingRecallMessage READ pendingRecallMessage NOTIFY pendingRecallChanged FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<QString()> myUid;
        std::function<QJsonObject(const QString& msgId)> rawMessage;
        std::function<QString(const QString& msgId)> threadOf;
        std::function<bool(const QString& convId)> isGroup;
        std::function<bool(const QString& msgId)> mapToCloud;
        std::function<Models::ConversationModel*()> conversations;
        std::function<Models::MessageModel*()> messages;
        std::function<void()> revalidateReply;
        std::function<void(const QString& convId)> leaveConversation;
        std::function<void(const QString& convId)> deleteConversation;
    };

    static constexpr int kMaxRecallTogether = 50;

    explicit MessageRemoval(Hooks hooks, QObject* parent = nullptr);

    void reset();

    static QString undoTargetOf(const QJsonObject& msg);

    QString pendingRecallMessage() const { return m_pendingRecallId; }
    Q_INVOKABLE bool canRecall(const QString& msgId) const;
    Q_INVOKABLE void recallMessage(const QString& msgId);
    bool canRecallTogether(const QString& convId, const QStringList& msgIds) const;
    bool recallMessages(const QString& convId, const QStringList& msgIds);
    Q_INVOKABLE void undoRecallMessage();
    Q_INVOKABLE void commitPendingRecall();
    void finishPending(int replyWaitMs);

    int pendingMessageDeleteCount() const { return static_cast<int>(m_pendingMsgDeletes.size()); }
    Q_INVOKABLE void deleteMessageForMe(const QString& msgId);
    Q_INVOKABLE void deleteMessagesForMe(const QStringList& msgIds);
    Q_INVOKABLE void undoDeleteMessages();
    void commitPendingMessageDeletes();
    QVector<Models::MessageItem> withoutDeleting(QVector<Models::MessageItem> items) const;
    Q_INVOKABLE void deleteMessageForEveryone(const QString& msgId);
    Q_INVOKABLE void deleteCloudItems(const QStringList& msgIds);

    QString pendingDeleteConversation() const { return m_pendingDeletes.isEmpty() ? QString() : m_pendingDeletes.constFirst().id; }
    int pendingDeleteCount() const { return static_cast<int>(m_pendingDeletes.size()); }
    Q_INVOKABLE void deleteConversationWithUndo(const QString& id);
    void stageConversationDeletes(const QStringList& ids);
    Q_INVOKABLE void undoDeleteConversation();
    void commitPendingDelete();
    void restoreConversation(const QString& id);
    std::optional<Models::ConversationItem> takeDeletedConversation(const QString& id);
    void finishDelete(const QString& id);

signals:
    void pendingRecallChanged();
    void recallingTogetherChanged();
    void settled();
    void pendingDeleteChanged();
    void pendingMessageDeleteChanged();
    void recalled(const QString& convId, const QString& msgId, const QString& placeholder);
    void removed(const QString& convId, const QString& msgId, bool forEveryone);

private:
    static constexpr int kRecallUndoMs = 3000;
    static constexpr int kMessageDeleteUndoMs = 5000;
    static constexpr int kDeleteUndoMs = 5000;
    static constexpr int kDeletePaceMs = 1500;
    static constexpr int kMaxFinishWaitMs = 8000;

    struct PendingMessageDelete {
        QString convId;
        Models::MessageItem item;
        QJsonObject raw;
    };

    void sendRecall(const QString& convId, const QString& msgId);
    void stageMessageDeletes(const QStringList& msgIds);
    void sendDeleteForMe(const QString& convId, const QString& msgId, const QJsonObject& raw,
                         std::optional<PendingMessageDelete> backup);
    void pumpDeleteQueue();
    bool hasOpenWork() const {
        return m_recallsInFlight > 0 || m_msgDeletesInFlight > 0 || !m_deleteQueue.isEmpty() || !m_deletesOpen.isEmpty();
    }

    Hooks m_hooks;
    QString m_pendingRecallId;
    QString m_pendingRecallConvId;
    QTimer* m_recallTimer{nullptr};
    int m_recallsInFlight{0};
    InFlightKeys m_recallingTogether;
    int m_msgDeletesInFlight{0};
    InFlightKeys m_deletesInFlight;
    QVector<PendingMessageDelete> m_pendingMsgDeletes;
    QHash<QString, PendingMessageDelete> m_msgDeleteRestore;
    QTimer* m_pendingMsgDeleteTimer{nullptr};
    QVector<Models::ConversationItem> m_pendingDeletes;
    QHash<QString, Models::ConversationItem> m_deleteRestore;
    QStringList m_deleteQueue;
    QSet<QString> m_deletesOpen;
    QTimer* m_pendingDeleteTimer{nullptr};
    QTimer* m_deleteQueueTimer{nullptr};
};

}
