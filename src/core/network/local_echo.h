#pragma once

#include "base/json_view.h"
#include "models/message_model.h"

#include <QJsonObject>
#include <QJsonValue>

namespace Zalos::Core::Network {

inline QString settleSentEcho(Models::MessageModel* messages, const QString& convId, const QString& localId, const QJsonValue& reply) {
    const QString serverId = idOf(reply.toObject().value("msgId"));
    messages->setStatus(convId, localId, QStringLiteral("sent"));
    if (!serverId.isEmpty()) messages->confirmMessage(convId, localId, serverId);
    return serverId;
}

}
