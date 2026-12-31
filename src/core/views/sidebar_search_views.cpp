#include "views/sidebar_search_views.h"

#include "models/conversation_model.h"
#include "models/message_search_model.h"
#include "models/recent_search_model.h"
#include "network/people_finder.h"
#include "network/zalo_client.h"
#include "views/social_views.h"

#include <algorithm>

namespace Zalos::Core::Views {

SidebarSearchController::SidebarSearchController(QObject* parent) : QObject(parent) {
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(150);
    connect(&m_debounce, &QTimer::timeout, this, &SidebarSearchController::applyInput);
    m_pickTimer.setSingleShot(true);
    m_pickTimer.setInterval(0);
    connect(&m_pickTimer, &QTimer::timeout, this, &SidebarSearchController::pickTab);
}

QObject* SidebarSearchController::client() const {
    return m_client;
}

void SidebarSearchController::setClient(QObject* client) {
    auto* zalo = qobject_cast<Network::ZaloClient*>(client);
    if (m_client == zalo) return;
    for (const QMetaObject::Connection& connection : std::as_const(m_connections)) disconnect(connection);
    m_connections.clear();
    m_client = zalo;
    if (m_client) {
        m_connections = {
            connect(m_client->conversationModel(), &Models::ConversationModel::filterChanged,
                    this, &SidebarSearchController::refreshQuery),
            connect(m_client->peopleSearch(), &Models::MessageSearchModel::countChanged,
                    this, &SidebarSearchController::onPeopleCountChanged),
            connect(m_client->messageSearch(), &Models::MessageSearchModel::countChanged,
                    this, &SidebarSearchController::refreshCounts),
            connect(m_client->hiddenSearch(), &Models::MessageSearchModel::countChanged,
                    this, &SidebarSearchController::refreshCounts),
            connect(m_client->recentSearches(), &Models::RecentSearchModel::countChanged,
                    this, &SidebarSearchController::refreshRecent),
        };
    }
    if (m_client) m_client->recentSearches()->setWatched(m_engaged);
    emit clientChanged();
    refreshQuery();
    refreshCounts();
    refreshRecent();
}

void SidebarSearchController::setListCount(int count) {
    if (m_listCount == count) return;
    m_listCount = count;
    refreshCounts();
}

bool SidebarSearchController::lookupEligible() const {
    if (!m_client || !searching()) return false;
    return m_client->social()->looksLikePhone(m_query) || m_query.startsWith(QLatin1Char('@'));
}

int SidebarSearchController::chatCount() const {
    return m_listCount + (m_client ? m_client->hiddenSearch()->count() : 0);
}

int SidebarSearchController::peopleCount() const {
    return m_client ? m_client->peopleSearch()->count() : 0;
}

int SidebarSearchController::messageCount() const {
    return m_client ? m_client->messageSearch()->count() : 0;
}

int SidebarSearchController::tabHits() const {
    if (m_tab == QLatin1String("people")) return peopleCount();
    if (m_tab == QLatin1String("messages")) return messageCount();
    return chatCount();
}

void SidebarSearchController::setInput(const QString& text, const QString& preedit, int cursor) {
    if (!m_client) return;
    m_input = text;
    m_input.insert(std::clamp<qsizetype>(cursor, 0, text.size()), preedit);
    m_client->people()->sidebar()->clear();
    if (!m_input.isEmpty()) {
        m_debounce.start();
        return;
    }
    m_debounce.stop();
    applyInput();
}

void SidebarSearchController::applyInput() {
    if (!m_client) return;
    m_client->conversationModel()->setSearchFilter(m_input);
    m_client->messageSearch()->setQuery(m_input);
    m_client->peopleSearch()->setQuery(m_input);
    m_client->hiddenSearch()->setQuery(m_input);
}

void SidebarSearchController::refreshQuery() {
    const QString query = m_client ? m_client->conversationModel()->searchQuery().trimmed() : QString();
    if (m_query == query) return;
    const bool wasSearching = searching();
    m_query = query;
    emit queryChanged();
    refreshRecent();
    if (wasSearching != searching()) pickTab();
}

void SidebarSearchController::refreshCounts() {
    emit countsChanged();
    m_pickTimer.start();
}

void SidebarSearchController::onPeopleCountChanged() {
    if (m_pendingFirstHit) openFirstPersonHit();
    refreshCounts();
}

void SidebarSearchController::pickTab() {
    if (!searching()) {
        m_tabPicked = false;
        setTab(QStringLiteral("chats"));
        return;
    }
    if (m_tabPicked || tabHits() > 0) return;
    if (chatCount() > 0) setTab(QStringLiteral("chats"));
    else if (peopleCount() > 0) setTab(QStringLiteral("people"));
    else if (messageCount() > 0) setTab(QStringLiteral("messages"));
}

void SidebarSearchController::setTab(const QString& tab) {
    if (m_tab == tab) return;
    m_tab = tab;
    emit tabChanged();
    emit countsChanged();
}

void SidebarSearchController::selectTab(const QString& tab) {
    setTab(tab);
    m_tabPicked = true;
}

void SidebarSearchController::cancelPendingHit() {
    m_pendingFirstHit = false;
}

void SidebarSearchController::openFirstPersonHit() {
    if (!m_client) return;
    Network::UserLookup* lookup = m_client->people()->sidebar();
    if (lookupEligible() && tabHits() == 0 && !lookup->hasResult() && !lookup->busy()) {
        lookup->find(m_query);
        return;
    }
    if (!searching() || m_tab != QLatin1String("people")) {
        m_pendingFirstHit = false;
        return;
    }
    if (m_client->openFirstPeopleHit()) {
        m_pendingFirstHit = false;
        noteOpened(m_client->currentConversationId());
        emit clearRequested();
    } else {
        m_pendingFirstHit = true;
    }
}

void SidebarSearchController::setEngaged(bool engaged) {
    if (m_engaged == engaged) return;
    m_engaged = engaged;
    if (m_client) m_client->recentSearches()->setWatched(engaged);
    emit engagedChanged();
    refreshRecent();
}

void SidebarSearchController::refreshRecent() {
    const bool shown = m_client && m_engaged && !searching() && m_client->recentSearches()->count() > 0;
    if (m_recentShown == shown) return;
    m_recentShown = shown;
    emit recentShownChanged();
    if (!shown && m_engaged && !searching()) emit clearRequested();
}

void SidebarSearchController::openPerson(const QString& id, const QString& name, const QString& avatar, bool isGroup) {
    if (!m_client) return;
    m_client->openSearchResult(id, name, avatar, isGroup);
    noteOpened(id);
    emit clearRequested();
}

void SidebarSearchController::openMessage(const QString& convId, const QString& msgId) {
    if (!m_client) return;
    if (searching()) m_client->recentSearches()->addKeyword(m_query, convId);
    m_client->openMessageFromSearch(convId, msgId);
}

void SidebarSearchController::noteOpened(const QString& id) {
    if (m_client && searching()) m_client->recentSearches()->addChat(id);
}

void SidebarSearchController::openRecent(int row) {
    if (!m_client) return;
    Models::RecentSearchModel* recent = m_client->recentSearches();
    const Models::RecentSearchModel::Row hit = recent->row(row);
    if (hit.id.isEmpty()) return;
    if (hit.convId.isEmpty()) {
        recent->touch(hit.id);
        emit inputRequested(hit.convName);
        return;
    }
    emit clearRequested();
    recent->touch(hit.id);
    m_client->openSearchResult(hit.convId, hit.convName, hit.avatar, hit.isGroup);
}

void SidebarSearchController::removeRecent(int row) {
    if (m_client) m_client->recentSearches()->removeRow(row);
}

void SidebarSearchController::clearRecent() {
    if (m_client) m_client->recentSearches()->clearAll();
}

}
