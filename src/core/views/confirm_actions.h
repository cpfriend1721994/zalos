#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>

#include "models/poll_view.h"
#include "views/conversation_selection.h"
#include "views/message_selection.h"

namespace Zalos::Core::Network {
class ZaloClient;
}

namespace Zalos::Core::Platform {
struct ConfirmRequest;
}

namespace Zalos::Core::Views {

class ConfirmActions : public QObject {
    Q_OBJECT

public:
    explicit ConfirmActions(QObject* parent = nullptr) : QObject(parent) {}

    Q_INVOKABLE void deleteForEveryone(const QString& msgId);
    Q_INVOKABLE void deleteSelectedMessages(Zalos::Core::Views::MessageSelection* selection);
    Q_INVOKABLE void recallSelectedMessages(Zalos::Core::Views::MessageSelection* selection);
    Q_INVOKABLE void deleteCloudItems(const QStringList& msgIds);
    Q_INVOKABLE void deleteConversation(const QString& convId);
    Q_INVOKABLE void deleteConversations(const QStringList& convIds, Zalos::Core::Views::ConversationSelection* selection);
    Q_INVOKABLE void markAllRead();
    Q_INVOKABLE void reportMessage(const QString& text);
    Q_INVOKABLE void reportUser(const QString& userId);
    Q_INVOKABLE void blockUser(const QString& userId);
    Q_INVOKABLE void unfriend(const QString& userId);
    Q_INVOKABLE void deleteAvatar(const QString& photoId);
    Q_INVOKABLE void translateMessage(const QString& msgId, const QString& text);
    Q_INVOKABLE void removeReminder(const QString& reminderId);
    Q_INVOKABLE void removeLabel(int labelId, const QString& labelName);
    Q_INVOKABLE void removeBankAccount(int accountId, bool isDefault);
    Q_INVOKABLE void upgradeGroup(const QString& groupId);
    Q_INVOKABLE void disbandGroup(const QString& groupId);
    Q_INVOKABLE void transferGroupOwner(const QString& groupId, const QString& memberId, const QString& name);
    Q_INVOKABLE void removeGroupMember(const QString& groupId, const QString& memberId, const QString& name);
    Q_INVOKABLE void blockGroupMember(const QString& groupId, const QString& memberId, const QString& name);
    Q_INVOKABLE void deleteQuickMessage(qint64 id);
    Q_INVOKABLE void lockPoll(qint64 pollId);
    Q_INVOKABLE void leavePoll(Zalos::Core::Models::PollVoteDraft* draft);
    Q_INVOKABLE void deleteCatalog(const QString& catalogId);
    Q_INVOKABLE void deleteProduct(const QString& catalogId, const QString& productId);
    Q_INVOKABLE void deleteSelectedProducts();
    Q_INVOKABLE void deleteAutoReply(qint64 ruleId);
    Q_INVOKABLE void clearMediaArchive();

private:
    using Action = std::function<void(Network::ZaloClient&)>;

    static void ask(Platform::ConfirmRequest request, Action action);
};

}
