#include "views/forward_sender.h"

#include "network/zalo_client.h"
#include "platform/ui_state.h"

namespace Zalos::Core::Views {

ForwardSender::ForwardSender(QObject* parent) : QObject(parent), m_sent(new IdSet(this)), m_pending(new IdSet(this)) {}

bool ForwardSender::sendTo(const QString& id, const QString& name) {
    Network::ZaloClient* client = Network::ZaloClient::s_instance;
    if (!client || id.isEmpty() || m_sent->contains(id) || m_pending->contains(id)) return false;
    const Platform::UiState* ui = client->ui();
    const QString mode = ui->forwardMode();
    const bool picksContact = mode == QLatin1String("pickContact");
    if (mode == QLatin1String("card")) {
        client->sendContactCard(id, ui->forwardCardUid(), QString());
    } else if (mode == QLatin1String("qrImage")) {
        client->sendFileToConversation(id, ui->forwardFilePath());
    } else if (picksContact) {
        client->sendContactCard(client->currentConversationId(), id, name);
    } else {
        m_pending->add(id);
        if (mode == QLatin1String("messages")) client->forwardMessagesTo(id);
        else if (mode == QLatin1String("share")) client->shareMessage(id, ui->forwardSourceMsgId());
        else client->forwardMessage(id, ui->forwardSourceMsgId());
        return false;
    }
    m_sent->add(id);
    return picksContact;
}

}
