#include "views/friend_card.h"

#include "network/friend_book.h"
#include "network/user_profile.h"
#include "network/zalo_client.h"
#include "platform/language.h"

#include <QDateTime>
#include <QLocale>

namespace Zalos::Core::Views {

using Network::FriendBook;
using Network::ZaloClient;
using Platform::L;

FriendCard::FriendCard(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &FriendCard::changed);
    if (!m_client) return;
    m_book = m_client->friendBook();
    connect(m_book, &FriendBook::changed, this, &FriendCard::changed);
    connect(m_client->profile(), &Network::UserProfile::changed, this, &FriendCard::changed);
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

}
