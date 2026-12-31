#include "views/message_selection.h"

#include "models/message_model.h"
#include "network/message_removal.h"

#include <utility>

namespace Zalos::Core::Views {

MessageSelection::MessageSelection(QObject* parent) : QObject(parent) {
    Network::ZaloClient* client = Network::ZaloClient::s_instance;
    if (!client) client = new Network::ZaloClient();
    m_client = client;
    m_set.setMaxCount(kLimit);
    connect(&m_set, &Models::SelectionSet::changed, this, &MessageSelection::changed);
    connect(client->removal(), &Network::MessageRemoval::recallingTogetherChanged, this, &MessageSelection::changed);
    connect(client->messageModel(), &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
                if (m_selectionMode && roles.contains(int(Models::MessageModel::IsRecalledRole))) emit changed();
            });
}

bool MessageSelection::offersRecall() const {
    return m_client && m_client->currentConversationId() != m_client->myCloudId();
}

bool MessageSelection::canRecall() const {
    return m_client && m_client->removal()->canRecallTogether(m_client->currentConversationId(), m_set.ids());
}

void MessageSelection::enter(const QString& msgId) {
    m_anchorId.clear();
    const bool wasSelecting = std::exchange(m_selectionMode, true);
    const bool hadItems = m_set.count() > 0;
    m_set.clear();
    if (!wasSelecting && !hadItems) emit changed();
    if (canPick(msgId)) toggle(msgId);
}

void MessageSelection::exit() {
    m_anchorId.clear();
    const bool wasSelecting = std::exchange(m_selectionMode, false);
    const bool hadItems = m_set.count() > 0;
    m_set.clear();
    if (wasSelecting && !hadItems) emit changed();
}

void MessageSelection::toggle(const QString& msgId) {
    if (!m_client || msgId.isEmpty()) return;
    if (!m_selectionMode) {
        enter(msgId);
        return;
    }
    const QStringList ids = m_client->messageModel()->pickIds(msgId);
    if (!m_set.contains(msgId)) {
        add(ids);
        if (m_set.contains(msgId)) m_anchorId = msgId;
        return;
    }
    QStringList kept = m_set.ids();
    kept.removeIf([&ids](const QString& id) { return ids.contains(id); });
    if (ids.contains(m_anchorId)) m_anchorId.clear();
    m_set.replace(kept);
}

void MessageSelection::selectRangeTo(const QString& msgId) {
    if (!m_client || msgId.isEmpty()) return;
    const QStringList range = m_anchorId.isEmpty() ? QStringList() : m_client->messageModel()->pickRange(m_anchorId, msgId);
    if (!range.isEmpty()) {
        add(range);
    } else if (!contains(msgId)) {
        toggle(msgId);
    } else {
        m_anchorId = msgId;
    }
}

bool MessageSelection::contains(const QString& msgId) const {
    return m_set.contains(msgId);
}

bool MessageSelection::canPick(const QString& msgId) const {
    return m_client && !m_client->messageModel()->pickIds(msgId).isEmpty();
}

void MessageSelection::add(const QStringList& ids) {
    if (m_set.addAll(ids) || !m_client) return;
    const QString text = m_client->appLanguage() == QLatin1String("en")
                             ? QStringLiteral("You can select up to %1 messages at a time")
                             : QStringLiteral("Chỉ chọn được tối đa %1 tin nhắn cùng lúc");
    m_client->showNotice(text.arg(kLimit));
}

}
