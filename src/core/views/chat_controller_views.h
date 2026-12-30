#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

Q_MOC_INCLUDE("views/chat_composer_views.h")
Q_MOC_INCLUDE("views/chat_suggest_controller.h")
Q_MOC_INCLUDE("views/message_selection.h")

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class ChatSuggestController;
class DraftAttachmentModel;
class MessageSelection;

class ChatController : public QObject {
    Q_OBJECT

public:
    explicit ChatController(Network::ZaloClient* client);

    Q_INVOKABLE bool submitComposer(const QString& text, const QStringList& attachmentUrls);
    Q_INVOKABLE QVariantMap menuInfoFor(const QString& msgId) const;
    Q_INVOKABLE QString bankPrefill(const QString& text, int bin, const QString& bankName, const QString& account,
                                    const QString& holder) const;
    Q_INVOKABLE QVariantMap switchConversation(const QString& previousConvId, const QString& previousDraft,
                                               Zalos::Core::Views::MessageSelection* selection = nullptr,
                                               Zalos::Core::Views::ChatSuggestController* suggestions = nullptr,
                                               Zalos::Core::Views::DraftAttachmentModel* attachments = nullptr);
    Q_INVOKABLE QString beginDraft(const QString& convId);
    Q_INVOKABLE void finishDraft(const QString& convId, Zalos::Core::Views::DraftAttachmentModel* attachments);
    Q_INVOKABLE void saveConversationInfo(const QString& name, const QString& description,
                                          const QString& shownDescription, const QString& avatarPath);

private:
    Network::ZaloClient* m_client{nullptr};
};

}
