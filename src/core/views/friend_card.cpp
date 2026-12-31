#include "views/friend_card.h"

#include "models/contact_model.h"
#include "network/friend_book.h"
#include "network/zalo_client.h"
#include "platform/language.h"

namespace Zalos::Core::Views {

using Network::FriendBook;
using Network::ZaloClient;
using Platform::L;

FriendCard::FriendCard(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &FriendCard::changed);
    if (!m_client) return;
    m_book = m_client->friendBook();
    connect(m_book, &FriendBook::changed, this, &FriendCard::changed);
    connect(m_client->contactModel(), &Models::ContactModel::countChanged, this, &FriendCard::changed);
}

void FriendCard::setUid(const QString& uid) {
    if (m_uid == uid) return;
    m_uid = uid;
    emit changed();
}

bool FriendCard::known() const {
    return m_client && m_client->friendIds().contains(m_uid);
}

bool FriendCard::close() const {
    return m_book && m_book->isClose(m_uid);
}

QString FriendCard::closeTip() const {
    return close() ? L("Bỏ khỏi bạn thân", "Remove from close friends") : L("Thêm vào bạn thân", "Add to close friends");
}

void FriendCard::toggleClose() {
    if (known()) m_book->setClose(m_uid, !close());
}

}
