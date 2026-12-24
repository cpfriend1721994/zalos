#include "views/conversation_selection.h"

#include "models/conversation_model.h"
#include "network/hidden_chats.h"

#include <algorithm>

namespace Zalos::Core::Views {

ConversationSelection::ConversationSelection(QObject* parent)
    : QObject(parent), m_set(new Models::SelectionSet(this)), m_pruneTimer(new QTimer(this)) {
    Network::ZaloClient* client = Network::ZaloClient::s_instance;
    if (!client) client = new Network::ZaloClient();
    m_client = client;
    m_set->setMaxCount(kLimit);
    m_pruneTimer->setSingleShot(true);
    m_pruneTimer->setInterval(0);
    connect(m_pruneTimer, &QTimer::timeout, this, &ConversationSelection::prune);
    connect(m_set, &Models::SelectionSet::changed, this, &ConversationSelection::changed);
    connect(client->conversationModel(), &QAbstractItemModel::rowsRemoved, this, &ConversationSelection::schedulePrune);
    connect(client->conversationModel(), &QAbstractItemModel::modelReset, this, &ConversationSelection::schedulePrune);
    connect(client->hiddenChats(), &Network::HiddenChats::threadsChanged, this, &ConversationSelection::schedulePrune);
    connect(client, &Network::ZaloClient::loginStateChanged, this, &ConversationSelection::handleSession);
}

void ConversationSelection::enter(const QString& convId) {
    m_set->clear();
    if (!convId.isEmpty()) m_set->add(convId);
    setSelectionMode(true);
    setAnchor(convId);
}

void ConversationSelection::exit() {
    setSelectionMode(false);
    m_set->clear();
    setAnchor(QString());
}

void ConversationSelection::toggle(const QString& convId) {
    if (convId.isEmpty()) return;
    setAnchor(convId);
    if (!m_set->toggle(convId)) notifyLimit();
}

void ConversationSelection::selectRangeTo(const QString& convId) {
    if (convId.isEmpty()) return;
    if (!m_selectionMode) {
        enter(convId);
        return;
    }
    if (!m_client) return;
    Models::ConversationModel* model = m_client->conversationModel();
    const int fromRow = model->rowOfConversation(m_anchorId);
    const int toRow = model->rowOfConversation(convId);
    if (fromRow < 0 || toRow < 0) {
        toggle(convId);
        return;
    }
    const bool complete = m_set->addAll(model->idsInRowRange(fromRow, toRow));
    setCursor(convId);
    if (!complete) notifyLimit();
}

void ConversationSelection::extendBy(int delta, int rowCount) {
    if (!m_client || !m_selectionMode || m_anchorId.isEmpty() || m_cursorId.isEmpty()) return;
    const QString cursorId = m_cursorId;
    Models::ConversationModel* model = m_client->conversationModel();
    const int anchorRow = model->rowOfConversation(m_anchorId);
    const int cursorRow = model->rowOfConversation(cursorId);
    if (anchorRow < 0 || cursorRow < 0 || rowCount <= 0) return;
    const int nextRow = std::max(0, std::min(rowCount - 1, cursorRow + delta));
    if (nextRow == cursorRow) return;
    const QString nextId = model->idAtRow(nextRow);
    if (nextId.isEmpty()) return;
    const bool widening = delta > 0 ? cursorRow >= anchorRow : cursorRow <= anchorRow;
    if (widening) {
        if (!m_set->addAll(model->idsInRowRange(anchorRow, nextRow))) {
            notifyLimit();
            return;
        }
    } else {
        m_set->remove(cursorId);
    }
    setCursor(nextId);
}

bool ConversationSelection::contains(const QString& convId) const {
    return m_set->count() > 0 && m_set->contains(convId);
}

void ConversationSelection::prune() {
    if (m_client) m_set->replace(m_client->selectableConversationIds(m_set->ids()));
}

void ConversationSelection::schedulePrune() {
    if (m_selectionMode && m_set->count() > 0) m_pruneTimer->start();
}

void ConversationSelection::handleSession() {
    if (m_selectionMode && m_client && !m_client->isLoggedIn() && !m_client->isOfflineMode()) exit();
}

void ConversationSelection::setSelectionMode(bool on) {
    if (m_selectionMode == on) return;
    m_selectionMode = on;
    emit changed();
}

void ConversationSelection::setAnchor(const QString& convId) {
    if (m_anchorId != convId) {
        m_anchorId = convId;
        emit anchorIdChanged();
    }
    setCursor(convId);
}

void ConversationSelection::setCursor(const QString& convId) {
    if (m_cursorId == convId) return;
    m_cursorId = convId;
    emit cursorIdChanged();
}

void ConversationSelection::notifyLimit() {
    if (!m_client) return;
    m_client->showNotice(L(QStringLiteral("Chỉ chọn được tối đa %1 hội thoại cùng lúc"),
                           QStringLiteral("You can select up to %1 conversations at a time")).arg(kLimit));
}

QString ConversationSelection::L(const QString& vi, const QString& en) const {
    return m_client && m_client->appLanguage() == QLatin1String("en") ? en : vi;
}

}
