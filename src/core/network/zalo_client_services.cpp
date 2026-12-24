#include "zalo_client_internal.h"
#include "friend_requests.h"
#include "platform/desktop_notifications.h"
#include "platform/ui_state.h"
#include "poll_board.h"
#include "views/social_views.h"
#include "zalo_api_client.h"
#include "zalo_session.h"

namespace Zalos::Core::Network {

using namespace Detail;

void ZaloClient::wirePolls() {
    PollBoard::Hooks hooks{baseHooks()};
    hooks.myUid = [this]() { return m_myUid; };
    hooks.managesGroup = [this](const QString& groupId) {
        const auto roster = m_groupRosters.constFind(groupId);
        return roster != m_groupRosters.cend() && (roster->creator == m_myUid || roster->admins.contains(m_myUid));
    };
    hooks.person = [this](const QString& uid) {
        return uid == m_myUid ? qMakePair(m_userName, m_userAvatar) : qMakePair(displayNameOf(uid), avatarOf(uid));
    };
    m_polls = new PollBoard(std::move(hooks), this);
    connect(m_polls, &PollBoard::viewChanged, m_messageModel, &Models::MessageModel::setPollData);
    connect(m_polls, &PollBoard::created, m_ui, &Platform::UiState::closeCreatePollModal);
}

void ZaloClient::wireFriendRequests() {
    FriendRequests::Hooks hooks{baseHooks()};
    hooks.accountUid = [this]() { return m_cachedUid.isEmpty() ? m_apiClient->session()->uid() : m_cachedUid; };
    hooks.isKnownContact = [this](const QString& uid) { return uid == m_myUid || m_friendIds.contains(uid); };
    hooks.viewingIncoming = [this]() {
        return m_currentNavigationTab == QLatin1String("contacts") && m_contactModel->activeCategory() == QLatin1String("invites");
    };
    m_friendRequests = new FriendRequests(std::move(hooks), this);
    const auto closeNotification = [this](const QString& uid) { m_notifications->close(QStringLiteral("friend_request:") + uid); };
    connect(m_friendRequests, &FriendRequests::arrived, this, &ZaloClient::showFriendRequestNotification);
    connect(m_friendRequests, &FriendRequests::incomingChanged, this, [this]() {
        for (const Models::ContactItem& item : m_friendRequests->incoming()) m_users[item.id] = {item.name, item.avatarUrl, 0};
        emit notificationSourcesChanged();
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::accepted, this, [this, closeNotification](const QString& uid) {
        if (m_activeProfile.userId == uid) {
            m_activeProfile.isFriend = true;
            m_activeProfile.friendRequestState = 0;
            emit currentProfileChanged();
        }
        closeNotification(uid);
        m_friendIds.insert(uid);
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::rejected, this, [this, closeNotification](const QString& uid) {
        setProfileFriendRequestState(uid, 0);
        closeNotification(uid);
        rebuildContacts();
    });
    connect(m_friendRequests, &FriendRequests::cancelled, this, [this](const QString& uid) { setProfileFriendRequestState(uid, 0); });
    connect(m_friendRequests, &FriendRequests::groupJoined, this, [this]() { loadAccountData(); });
    connect(m_friendRequests, &FriendRequests::sentChanged, this, [this]() { m_social->setSentRequests(m_friendRequests->sent()); });
    connect(m_friendRequests, &FriendRequests::groupInvitesChanged, this, [this]() { m_social->setGroupInvites(m_friendRequests->groupInvites()); });
    connect(m_friendRequests, &FriendRequests::recommendationsChanged, this,
            [this]() { m_social->setFriendRecommendations(m_friendRequests->recommendations()); });
}

}
