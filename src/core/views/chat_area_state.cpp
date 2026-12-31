#include "views/chat_area_state.h"

#include "network/gif_library.h"
#include "network/sticker_store.h"
#include "network/zalo_client.h"
#include "platform/app_lock.h"
#include "platform/ui_state.h"
#include "views/message_selection.h"

#include <chrono>
#include <utility>

namespace Zalos::Core::Views {

using namespace std::chrono_literals;

ChatAreaState::ChatAreaState(QObject* parent) : QObject(parent), m_client(Network::ZaloClient::s_instance) {
    if (!m_client) return;
    connect(m_client, &Network::ZaloClient::currentConversationChanged, this, [this]() { setDocsWanted(false); });
    connect(m_client, &Network::ZaloClient::userProfileChanged, this, &ChatAreaState::docsChanged);
}

void ChatAreaState::setDocsWanted(bool wanted) {
    if (m_docsWanted == wanted) return;
    m_docsWanted = wanted;
    emit docsChanged();
}

bool ChatAreaState::docsShown() const {
    return m_docsWanted && m_client && m_client->currentConversationId() == m_client->myCloudId();
}

void ChatAreaState::setSearchOpen(bool open) {
    if (m_searchOpen == open) return;
    m_searchOpen = open;
    emit searchOpenChanged();
}

void ChatAreaState::setHits(const QStringList& hits) {
    if (m_hits == hits) return;
    m_hits = hits;
    emit hitsChanged();
}

void ChatAreaState::setCursor(int cursor) {
    if (m_cursor == cursor) return;
    m_cursor = cursor;
    emit hitsChanged();
}

void ChatAreaState::openSearch() {
    setDocsWanted(false);
    emit searchOpening();
    m_searchFocusPending = true;
    setSearchOpen(true);
    if (m_searchFocusPending) emit searchFocusRequested();
}

bool ChatAreaState::takeSearchFocus() {
    return std::exchange(m_searchFocusPending, false);
}

void ChatAreaState::closeSearch() {
    m_searchFocusPending = false;
    emit searchClosing();
    setHits({});
    setCursor(-1);
    setSearchOpen(false);
}

void ChatAreaState::toggleSearch() {
    if (m_searchOpen && !docsShown()) closeSearch();
    else openSearch();
}

void ChatAreaState::toggleDocs() {
    if (!m_docsWanted && m_searchOpen) closeSearch();
    setDocsWanted(!m_docsWanted);
}

bool ChatAreaState::escape() {
    if (m_selection && m_selection->selectionMode()) {
        m_selection->exit();
    } else if (m_resultsOpen) {
        emit resultsCloseRequested();
    } else if (m_searchOpen) {
        closeSearch();
    } else if (m_client && m_client->replyTarget().contains(QStringLiteral("id"))) {
        m_client->clearReplyTarget();
    } else if (m_client && m_infoCovers) {
        m_client->ui()->setShowConversationInfo(false);
    } else {
        return false;
    }
    return true;
}

bool ChatAreaState::goBack() {
    if (!m_client || m_client->appLock()->locked()) return false;
    if (m_client->ui()->showConversationInfo()) m_client->ui()->setShowConversationInfo(false);
    else m_client->openWelcomeScreen();
    return true;
}

void ChatAreaState::openHeaderTarget() const {
    if (!m_client) return;
    if (m_client->currentConversationIsGroup()) m_client->ui()->toggleConversationInfo();
    else m_client->viewProfile(m_client->currentConversationId());
}

EmojiPickerState::EmojiPickerState(QObject* parent) : QObject(parent), m_client(Network::ZaloClient::s_instance) {
    m_leaveTimer.setSingleShot(true);
    m_leaveTimer.setInterval(220ms);
    connect(&m_leaveTimer, &QTimer::timeout, this, [this]() {
        if (m_buttonTab < 0 && !m_popupHovered && !m_searching) setOpen(false);
    });
    if (!m_client) return;
    connect(m_client, &Network::ZaloClient::userInputReceived, this, &EmojiPickerState::closeAfterInput);
    connect(m_client->stickers(), &Network::StickerStore::packRequested, this, [this]() { show(1); });
}

void EmojiPickerState::setOpen(bool open) {
    if (m_open == open) return;
    m_open = open;
    if (open) prepare();
    emit openChanged();
}

void EmojiPickerState::setByHover(bool byHover) {
    if (m_byHover == byHover) return;
    m_byHover = byHover;
    emit byHoverChanged();
}

void EmojiPickerState::setPopupHovered(bool hovered) {
    if (m_popupHovered == hovered) return;
    m_popupHovered = hovered;
    emit popupHoveredChanged();
    if (!hovered) m_leaveTimer.start();
}

void EmojiPickerState::setButtonTab(int tab) {
    if (m_buttonTab == tab) return;
    m_buttonTab = tab;
    emit buttonTabChanged();
    if (tab < 0) {
        if (m_open) m_leaveTimer.start();
        return;
    }
    if (m_open && !m_split) return;
    if (!m_open) setByHover(true);
    showTab(tab);
}

void EmojiPickerState::show(int tab) {
    setByHover(false);
    showTab(tab);
}

void EmojiPickerState::showTab(int tab) {
    if (m_tab != tab) {
        m_tab = tab;
        emit tabChanged();
    }
    if (!m_open) {
        setOpen(true);
        return;
    }
    emit tabShown(tab);
    prepare();
}

void EmojiPickerState::prepare() const {
    if (!m_client) return;
    if (m_tab == 1) m_client->stickers()->load();
    else if (m_tab == 2 && m_client->gifs()->results().isEmpty()) m_client->gifs()->search(QString());
}

void EmojiPickerState::closeAfterInput() {
    if (!m_searching && !m_popupHovered) setOpen(false);
}

}
