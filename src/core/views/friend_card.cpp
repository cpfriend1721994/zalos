#include "views/friend_card.h"

#include "network/friend_book.h"
#include "network/friend_requests.h"
#include "network/people_finder.h"
#include "network/user_profile.h"
#include "network/zalo_client.h"
#include "platform/language.h"
#include "platform/ui_state.h"

#include <QDateTime>
#include <QLocale>

namespace Zalos::Core::Views {

using Network::FriendBook;
using Network::ZaloClient;
using Platform::L;

namespace {

enum RequestState { NoRequest, RequestSent, RequestReceived };

}

FriendCard::FriendCard(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &FriendCard::changed);
    if (!m_client) return;
    m_book = m_client->friendBook();
    connect(m_book, &FriendBook::changed, this, &FriendCard::changed);
    connect(m_client->profile(), &Network::UserProfile::changed, this, &FriendCard::changed);
    connect(m_client, &ZaloClient::loginStateChanged, this, &FriendCard::changed);
    connect(m_client, &ZaloClient::userProfileChanged, this, &FriendCard::changed);
    connect(m_client->people(), &Network::PeopleFinder::friendRequestFinished, this, [this](bool, const QString& message) {
        if (!m_requestPending) return;
        m_requestPending = false;
        emit changed();
        m_client->showNotice(message);
    });
    m_book->refreshActivity();
}

void FriendCard::setUid(const QString& uid) {
    if (m_uid == uid) return;
    m_uid = uid;
    emit changed();
}

QString FriendCard::chattedSince() const {
    if (!m_book || m_client->profile()->isSelf()) return {};
    const Offline::ChatActivity activity = m_book->activity(m_uid);
    if (activity.messages <= 0 || activity.firstTs <= 0) return {};
    const QString since = QDateTime::fromMSecsSinceEpoch(activity.firstTs).toString(QStringLiteral("M/yyyy"));
    const QString count = QLocale(L("vi", "en")).toString(activity.messages);
    return activity.messages == 1 ? L("%1 (%2 tin nhắn)", "%1 (%2 message)").arg(since, count)
                                  : L("%1 (%2 tin nhắn)", "%1 (%2 messages)").arg(since, count);
}

bool FriendCard::person() const {
    if (!m_client) return false;
    const auto* profile = m_client->profile();
    return !profile->isSelf() && !profile->isOfficial() && profile->userId() != m_client->myCloudId();
}

bool FriendCard::canAddFriend() const { return canReport() && !m_client->profile()->isFriend(); }

bool FriendCard::canCall() const { return person() && m_client->profile()->isFriend(); }

bool FriendCard::canReport() const { return person() && m_client->isLoggedIn(); }

QString FriendCard::requestText() const {
    const int state = m_client ? m_client->profile()->friendRequestState() : NoRequest;
    if (state == RequestReceived) return L("Đồng ý kết bạn", "Accept request");
    return state == RequestSent ? L("Thu hồi lời mời", "Cancel request") : L("Kết bạn", "Add friend");
}

QString FriendCard::relation() const {
    if (!m_client) return {};
    const auto* profile = m_client->profile();
    if (profile->isSelf()) return L("Bạn", "You");
    if (profile->isInactive()) return L("Tài khoản đã ngừng hoạt động", "Account no longer active");
    if (profile->isOfficial()) return L("Tài khoản chính thức", "Official account");
    return profile->isFriend() ? L("Bạn bè", "Friend") : L("Người lạ", "Stranger");
}

QString FriendCard::greeting() { return L("Xin chào, kết bạn với mình nhé!", "Hi, let's connect on Zalo!"); }

void FriendCard::request() {
    if (!m_client) return;
    const QString id = m_client->profile()->userId();
    const int state = m_client->profile()->friendRequestState();
    if (state == RequestReceived) {
        m_client->friendRequests()->accept(id);
    } else if (state == RequestSent) {
        m_client->friendRequests()->cancelSent(id);
    } else {
        m_requestPending = true;
        emit changed();
        m_client->people()->sendFriendRequest(id, greeting());
    }
}

void FriendCard::call(bool video) const {
    const QPointer<ZaloClient> client = m_client;
    if (!client) return;
    const QString id = client->profile()->userId();
    const QString name = client->profile()->displayName();
    const QString avatar = client->profile()->avatar();
    client->ui()->setShowUserProfileModal(false);
    client->startCallWithUser(id, name, avatar, video);
}

void FriendCard::shareContact() const {
    const QPointer<ZaloClient> client = m_client;
    if (!client) return;
    const QString id = client->profile()->userId();
    const QString name = client->profile()->displayName();
    client->ui()->setShowUserProfileModal(false);
    client->openShareCard(id, name);
}

}
