#include "views/friend_card.h"

#include "models/contact_model.h"
#include "network/friend_book.h"
#include "network/shared_media.h"
#include "network/user_profile.h"
#include "network/zalo_client.h"
#include "platform/language.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QLocale>
#include <QTextDocument>

#include <algorithm>
#include <iterator>
#include <utility>

namespace Zalos::Core::Views {

using Models::SharedKind;
using Network::FriendBook;
using Network::ZaloClient;
using Platform::L;
using Platform::PersonFacts;

namespace {

constexpr int kPhotosShown = 5;
constexpr int kNoteSaveDelayMs = 500;

struct Pace {
    int days;
    const char* vi;
    const char* en;
};

constexpr Pace kPaces[] = {
    {0, "Không nhắc", "Never"},
    {7, "Mỗi tuần", "Every week"},
    {14, "Mỗi 2 tuần", "Every 2 weeks"},
    {30, "Mỗi tháng", "Every month"},
    {90, "Mỗi 3 tháng", "Every 3 months"},
};

}

FriendCard::FriendCard(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, [this]() {
        emit languageChanged();
        emit changed();
    });
    m_noteTimer.setSingleShot(true);
    m_noteTimer.setInterval(kNoteSaveDelayMs);
    connect(&m_noteTimer, &QTimer::timeout, this, &FriendCard::saveNote);
    if (!m_client) return;
    m_book = m_client->friendBook();
    connect(m_book, &FriendBook::changed, this, &FriendCard::changed);
    connect(m_client->contactModel(), &Models::ContactModel::countChanged, this, &FriendCard::changed);
    connect(m_client->profile(), &Network::UserProfile::changed, this, &FriendCard::changed);
    connect(m_client->sharedMedia(), &Network::SharedMedia::updated, this, [this](const QString& convId) {
        if (convId == m_uid) refreshPhotos();
    });
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, &FriendCard::saveNote);
    m_book->refreshActivity();
}

FriendCard::~FriendCard() {
    saveNote();
}

void FriendCard::setUid(const QString& uid) {
    if (m_uid == uid) return;
    saveNote();
    m_uid = uid;
    showNote();
    refreshPhotos();
    if (known()) m_client->sharedMedia()->fetch(m_uid);
    emit changed();
}

bool FriendCard::known() const {
    return m_client && m_client->friendIds().contains(m_uid);
}

bool FriendCard::close() const {
    return m_book && m_book->isClose(m_uid);
}

QString FriendCard::closeLabel() const {
    return close() ? L("Bạn thân", "Close friend") : L("Thêm bạn thân", "Add close friend");
}

QString FriendCard::closeTip() const {
    return close() ? L("Bỏ khỏi bạn thân", "Remove from close friends") : L("Thêm vào bạn thân", "Add to close friends");
}

void FriendCard::toggleClose() {
    if (known()) m_book->setClose(m_uid, !close());
}

PersonFacts FriendCard::facts() const {
    PersonFacts facts;
    if (!known()) return facts;
    const QLocale locale(L("vi", "en"));
    const Offline::ChatActivity activity = m_book->activity(m_uid);
    if (activity.messages > 0) {
        facts.list.append({locale.toString(activity.messages), L("tin nhắn", "messages")});
        facts.list.append({QDateTime::fromMSecsSinceEpoch(activity.firstTs).toString(QStringLiteral("M/yyyy")), L("nhắn từ", "since")});
    }
    if (const auto birthday = m_book->birthday(m_uid)) {
        const QDate today = QDate::currentDate();
        const int days = int(today.daysTo(birthday->onOrAfter(today)));
        if (days == 0) facts.list.append({L("Hôm nay", "Today"), L("sinh nhật", "birthday")});
        else facts.list.append({L("%1 ngày", "%1 d").arg(days), L("tới sinh nhật", "to birthday")});
    }
    const auto* profile = m_client->profile();
    const qsizetype groups = profile->userId() == m_uid ? profile->relatedGroups().size() : 0;
    if (groups > 0) facts.list.append({locale.toString(groups), L("nhóm chung", "shared groups")});
    return facts;
}

QString FriendCard::factsHint() const {
    if (!known() || m_book->activity(m_uid).messages == 0) return {};
    return L("Tính theo tin nhắn đã lưu trên máy này.", "Based on messages saved on this computer.");
}

QStringList FriendCard::paces() const {
    QStringList labels;
    for (const Pace& pace : kPaces) labels.append(L(pace.vi, pace.en));
    return labels;
}

int FriendCard::pace() const {
    const int days = m_book ? m_book->reminderDays(m_uid) : 0;
    const auto found = std::ranges::find(kPaces, days, &Pace::days);
    return found == std::end(kPaces) ? 0 : int(found - std::begin(kPaces));
}

void FriendCard::choosePace(int index) {
    if (known() && index >= 0 && index < int(std::size(kPaces))) m_book->setReminderDays(m_uid, kPaces[index].days);
}

QString FriendCard::reminderHint() const {
    const QDate day = m_book ? m_book->reminderDay(m_uid) : QDate();
    if (!day.isValid())
        return L("Nhắc khi hai bạn đã lâu không nhắn tin. Chỉ mình bạn thấy.", "Get a nudge when you two haven't chatted for a while. Only you see it.");
    if (day <= QDate::currentDate()) return L("Đã đến lúc hỏi thăm.", "It's time to say hello.");
    return L("Sẽ nhắc ngày %1 nếu tới lúc đó hai bạn chưa nhắn tin. Chỉ mình bạn thấy.",
             "You'll get a nudge on %1 if you two haven't chatted by then. Only you see it.").arg(day.toString(QStringLiteral("d/M/yyyy")));
}

void FriendCard::refreshPhotos() {
    m_photos.setRows(known() ? m_client->sharedMedia()->recentPictures(m_uid, kPhotosShown) : QVector<Models::SharedItem>{});
}

void FriendCard::openPhoto(const QString& msgId) {
    if (!known()) return;
    const SharedViewerItems shown = sharedViewerItems(m_client->sharedMedia()->recentPictures(m_uid, kPhotosShown), msgId);
    if (!shown.items.isEmpty()) emit viewerRequested(shown.items, shown.index);
}

void FriendCard::editNoteIn(QQuickTextDocument* document) {
    if (document) editNoteInDocument(document->textDocument());
}

void FriendCard::editNoteInDocument(QTextDocument* document) {
    if (m_noteText) m_noteText->disconnect(this);
    m_noteText = document;
    showNote();
    connect(document, &QTextDocument::contentsChanged, this, [this]() {
        m_noteEdited = true;
        m_noteTimer.start();
    });
}

void FriendCard::showNote() {
    if (!m_noteText) return;
    m_noteText->setPlainText(m_book ? m_book->note(m_uid) : QString());
    m_noteTimer.stop();
    m_noteEdited = false;
}

void FriendCard::saveNote() {
    m_noteTimer.stop();
    if (std::exchange(m_noteEdited, false) && known() && m_noteText) m_book->setNote(m_uid, m_noteText->toPlainText());
}

}
