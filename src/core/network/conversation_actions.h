#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

#include "session_service.h"

Q_MOC_INCLUDE("views/label_views.h")

namespace Zalos::Core::Models { class ConversationModel; class MessageModel; }
namespace Zalos::Core::Offline { class ZaloOfflineStore; }
namespace Zalos::Core::Views { class ConversationBulkState; class ConversationMenuState; }

namespace Zalos::Core::Network {

class LabelManager;
class MessageRemoval;
class ReadState;

class ConversationActions : public SessionService {
    Q_OBJECT
    QML_ANONYMOUS
    Q_PROPERTY(Zalos::Core::Views::ConversationMenuState* menuState READ menuState CONSTANT FINAL)
    Q_PROPERTY(Zalos::Core::Views::ConversationBulkState* bulkState READ bulkState CONSTANT FINAL)

public:
    struct Hooks : ServiceHooks {
        std::function<ZaloSession*()> network;
        std::function<QString()> myUid;
        std::function<QString()> currentConversation;
        std::function<bool(const QString& convId)> isGroup;
        std::function<bool(const QString& convId)> isHidden;
        std::function<bool(const QString& convId)> isReadOnly;
        std::function<bool(const QString& convId)> historyLoaded;
        std::function<QJsonObject(const QString& msgId)> rawMessage;
        std::function<void(const QString& convId, bool isGroup)> ensureConversation;
        std::function<void(const QString& convId, bool isGroup)> sendSeen;
        std::function<void(const QString& convId)> closeNotification;
    };

    ConversationActions(Hooks hooks, Models::ConversationModel* conversations, Models::MessageModel* messages,
                        Offline::ZaloOfflineStore* store, ReadState* readState, MessageRemoval* removal,
                        LabelManager* labels, QObject* parent = nullptr);

    void reset() override;

    Views::ConversationMenuState* menuState() const { return m_menuState; }
    Views::ConversationBulkState* bulkState() const { return m_bulkState; }
    Q_INVOKABLE void showMenuForRow(const QString& convId, bool pinned, bool muted, bool unread, int labelId, bool revealed);
    Q_INVOKABLE void showMenuFor(const QString& convId, bool revealed);
    Q_INVOKABLE bool showBulkMenuFor(const QStringList& ids);
    Views::ConversationBulkState* bulkStateOf(const QStringList& ids);
    QStringList selectableConversationIds(const QStringList& ids) const;

    Q_INVOKABLE void pinConversation(const QString& id);
    Q_INVOKABLE void pinConversations(const QStringList& ids, bool pin);
    void applyPinnedList(const QJsonArray& prefixedIds);
    void applyRemotePins(const QJsonArray& prefixedIds, bool pin);

    Q_INVOKABLE void muteConversation(const QString& id);
    Q_INVOKABLE void muteConversationFor(const QString& id, int seconds);
    Q_INVOKABLE void muteConversationsFor(const QStringList& ids, int seconds);
    bool isMuted(const QString& id) const { return m_mutedIds.contains(id); }
    bool isThreadMuted(const QString& id);
    void rememberMuted(const QString& id) { m_mutedIds.insert(id); }
    void requestMuteSnapshot(int attempt = 0);
    void applyRemoteMute(const QString& act, const QJsonObject& data);

    Q_INVOKABLE void archiveConversation(const QString& id, bool archive);
    Q_INVOKABLE void archiveConversations(const QStringList& ids, bool archive);
    Q_INVOKABLE bool isConversationArchived(const QString& id) const { return m_archivedThreads.contains(id); }
    void loadArchivedChats();

    void setConversationAutoDelete(const QString& id, qint64 ttl);
    qint64 conversationAutoDelete(const QString& id) const { return m_autoDeleteTtl.value(id, 0); }
    void noteAutoDelete(const QString& id, qint64 ttl);
    void loadAutoDeleteSettings();

    Q_INVOKABLE void markConversationRead(const QString& id);
    Q_INVOKABLE void markConversationsRead(const QStringList& ids);
    Q_INVOKABLE void markConversationsUnread(const QStringList& ids);
    Q_INVOKABLE void markLabelConversationsRead(int labelId);
    Q_INVOKABLE int markAllConversationsRead();
    void markThreadsRead(const QStringList& ids);

    Q_INVOKABLE void labelConversations(const QStringList& ids, int labelId);
    Q_INVOKABLE void deleteConversationsWithUndo(const QStringList& ids);

    quint64 muteSyncEpochForTesting() const { return m_muteSyncEpoch; }

signals:
    void flagsChanged();
    void currentFlagsChanged();

private:
    using StepDone = std::function<void(bool ok, const QString& error, int code)>;

    bool requireOnline();
    StepDone bulkTally(qsizetype total, const QString& vi, const QString& en);
    void saveRow(const QString& id);
    void setMute(const QString& id, int seconds, StepDone done);
    void setArchived(const QString& id, bool archive, StepDone done);
    void showUnreadMark(const QString& id, bool unread);
    void markReadAndDismiss(const QStringList& ids);
    void readColdThreadTails(const QVector<QPair<QString, qint64>>& queries);

    Hooks m_hooks;
    Models::ConversationModel* m_conversations;
    Models::MessageModel* m_messages;
    Offline::ZaloOfflineStore* m_store;
    ReadState* m_readState;
    MessageRemoval* m_removal;
    LabelManager* m_labels;
    Views::ConversationMenuState* m_menuState;
    Views::ConversationBulkState* m_bulkState;

    QSet<QString> m_mutedIds;
    QHash<QString, qint64> m_muteUntil;
    quint64 m_muteSyncEpoch{0};
    QSet<QString> m_archivedThreads;
    QHash<QString, quint64> m_archiveOpGen;
    QHash<QString, qint64> m_autoDeleteTtl;
};

}
