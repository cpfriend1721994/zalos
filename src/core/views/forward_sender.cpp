#include "views/forward_sender.h"

#include "network/zalo_client.h"
#include "platform/ui_state.h"

namespace Zalos::Core::Views {

ForwardSender::ForwardSender(QObject* parent) : QObject(parent), m_sent(new Models::SelectionSet(this)), m_pending(new Models::SelectionSet(this)) {}

bool ForwardSender::sendTo(const QString& id, const QString& name) {
    Network::ZaloClient* client = Network::ZaloClient::s_instance;
    if (!client || id.isEmpty() || m_sent->contains(id) || m_pending->contains(id)) return false;
    const Platform::ForwardRequest request = client->ui()->forwardRequest();
    if (!request.filePath.isEmpty() && !client->canSendFiles()) return false;
    if (request.mode == QLatin1String("pickContact")) {
        client->sendContactCard(client->currentConversationId(), id, name);
        m_sent->add(id);
        return true;
    }
    const bool fireAndForget = request.mode == QLatin1String("card") || !request.filePath.isEmpty();
    (fireAndForget ? m_sent : m_pending)->add(id);
    client->sendForwardRequest(id, request);
    return false;
}

}
