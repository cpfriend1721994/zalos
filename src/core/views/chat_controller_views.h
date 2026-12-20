#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

namespace Zalos::Core::Network { class ZaloClient; }

namespace Zalos::Core::Views {

class ChatController : public QObject {
    Q_OBJECT

public:
    explicit ChatController(Network::ZaloClient* client);

    Q_INVOKABLE bool submitComposer(const QString& text, const QVariantList& mentions, const QStringList& attachmentUrls);
    Q_INVOKABLE QVariantMap menuInfoFor(const QString& msgId) const;
    Q_INVOKABLE QVariantMap switchConversation(const QString& previousConvId, const QString& previousDraft);

private:
    Network::ZaloClient* m_client{nullptr};
};

}
