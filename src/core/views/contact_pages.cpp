#include "views/contact_pages.h"

#include "models/contact_model.h"
#include "models/recent_search_model.h"
#include "network/composer_suggestions.h"
#include "network/friend_book.h"
#include "network/friend_requests.h"
#include "network/presence.h"
#include "network/zalo_client.h"
#include "platform/language.h"

#include <QDateTime>

#include <algorithm>
#include <span>
#include <utility>

namespace Zalos::Core::Views {

using Models::ContactModel;
using Network::FriendBook;
using Network::ZaloClient;
using Platform::BoardPerson;
using Platform::BoardSection;
using Platform::L;
using Platform::PeopleBoard;
using Platform::PhrasePair;

struct ContactPageSpec {
    const char* key;
    const char* icon;
    PhrasePair label;
    PhrasePair chip;
    PhrasePair title;
    PhrasePair empty;
    const char* emptyIcon{"contacts"};
    int (ContactModel::*count)() const {nullptr};
};

namespace {

constexpr int kBirthdayDays = 7;
constexpr int kQuietDays = 60;
constexpr int kQuietMessages = 20;
constexpr int kQuietShown = 6;
constexpr qint64 kDayMs = 86400000;

constexpr ContactPageSpec kPages[] = {
    {.key = "today", .icon = "today", .label = {"Hôm nay", "Today"}, .chip = {"Hôm nay", "Today"}, .title = {"Hôm nay", "Today"},
     .empty = {"Hôm nay chưa có gì mới", "Nothing new today"}, .emptyIcon = "today"},
    {.key = "friends", .icon = "user", .label = {"Bạn bè", "Friends"}, .chip = {"Bạn bè", "Friends"},
     .title = {"Danh sách bạn bè", "Friends list"}, .empty = {"Danh bạ chưa có bạn bè", "No friends yet"}, .count = &ContactModel::friendCount},
    {.key = "groups", .icon = "group", .label = {"Nhóm và cộng đồng", "Groups and communities"}, .chip = {"Nhóm", "Groups"},
     .title = {"Danh sách nhóm và cộng đồng", "Joined groups and communities"},
     .empty = {"Bạn chưa tham gia nhóm nào", "You haven't joined any groups"}, .emptyIcon = "group_add", .count = &ContactModel::groupCount},
    {.key = "oa", .icon = "briefcase", .label = {"Tài khoản OA", "Official accounts"}, .chip = {"OA", "OA"},
     .title = {"Danh sách tài khoản OA", "Official accounts list"}, .empty = {"Danh bạ chưa có bạn bè", "No friends yet"},
     .count = &ContactModel::oaCount},
    {.key = "strangers", .icon = "person_search", .label = {"Người lạ", "Strangers"}, .chip = {"Người lạ", "Strangers"},
     .title = {"Danh sách Người lạ", "Strangers list"}, .empty = {"Danh bạ chưa có bạn bè", "No friends yet"}, .count = &ContactModel::strangerCount},
    {.key = "deleted", .icon = "trash", .label = {"Tài khoản đã xóa", "Deleted accounts"}, .chip = {"Đã xóa", "Deleted"},
     .title = {"Danh sách tài khoản đã xóa", "Deleted accounts list"}, .empty = {"Danh bạ chưa có bạn bè", "No friends yet"},
     .count = &ContactModel::deletedCount},
    {.key = "invites", .icon = "user_check", .label = {"Lời mời kết bạn", "Friend requests"}, .chip = {"Lời mời", "Requests"},
     .title = {"Lời mời kết bạn", "Friend requests"}, .empty = {"Không có lời mời kết bạn nào", "No friend requests"},
     .emptyIcon = "user_add", .count = &ContactModel::inviteCount},
};

constexpr int kFriendsPage = 1;

constexpr QLatin1String kRecentSection("recent");

QString latin(const char* text) { return QString::fromLatin1(text); }

QString dayLabel(const QDate& date, const QDate& today) {
    const qint64 away = today.daysTo(date);
    if (away == 0) return L("Hôm nay", "Today");
    if (away == 1) return L("Ngày mai", "Tomorrow");
    return date.toString(QStringLiteral("d/M"));
}

QString sinceLabel(qint64 days) {
    constexpr int kMonth = 30;
    constexpr int kYear = 365;
    if (days < kYear) return L("%1 tháng trước", "%1 mo ago").arg(days / kMonth);
    return L("%1 năm trước", "%1 yr ago").arg(days / kYear);
}

}

ContactPages::ContactPages(QObject* parent) : RowListModel(parent), m_client(ZaloClient::s_instance) {
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &ContactPages::refresh);
    if (m_client) {
        connect(m_client->contactModel(), &ContactModel::filterChanged, this, &ContactPages::refresh);
        connect(m_client->contactModel(), &ContactModel::countChanged, this, &ContactPages::refresh);
        connect(m_client->friendRequests(), &Network::FriendRequests::unreadCountChanged, this, &ContactPages::refresh);
    }
    refresh();
}

std::span<const Models::RowColumn> ContactPages::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Row::key>("key"),     Models::column<&Row::glyph>("glyph"),   Models::column<&Row::label>("label"),
        Models::column<&Row::chip>("chip"),   Models::column<&Row::people>("people"), Models::column<&Row::alert>("alert"),
        Models::column<&Row::current>("current"),
    };
    return kColumns;
}

void ContactPages::refresh() {
    QList<Row> rows;
    rows.reserve(std::size(kPages));
    const ContactModel* model = m_client ? m_client->contactModel() : nullptr;
    for (const ContactPageSpec& spec : kPages) {
        const QString key = latin(spec.key);
        const int count = model && spec.count ? (model->*spec.count)() : 0;
        const bool invites = key == QLatin1String("invites");
        const bool alert = invites && m_client && m_client->friendRequests()->unreadCount() > 0;
        QString chip = spec.chip.now();
        if (invites && !alert && count > 0) chip += QStringLiteral(" (%1)").arg(count);
        rows.append({key, key, latin(spec.icon), spec.label.now(), chip, count, alert, model && model->activeCategory() == key});
    }
    applyRows(m_rows, std::move(rows));
    emit changed();
}

const ContactPageSpec& ContactPages::page() const {
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).current) return kPages[i];
    }
    return kPages[kFriendsPage];
}

bool ContactPages::searching() const {
    return m_client && !m_client->contactModel()->searchQuery().isEmpty();
}

bool ContactPages::showsToday() const {
    return page().key == kPages[0].key && !searching();
}

QString ContactPages::title() const { return page().title.now(); }

QString ContactPages::glyph() const { return latin(page().icon); }

QString ContactPages::emptyTitle() const {
    return searching() ? L("Không tìm thấy kết quả phù hợp", "No matching results") : page().empty.now();
}

QString ContactPages::emptyGlyph() const {
    return searching() ? QStringLiteral("search") : latin(page().emptyIcon);
}

void ContactPages::open(const QString& key) {
    if (!m_client) return;
    m_client->contactModel()->setCategoryFilter(key == latin(page().key) ? latin(kPages[kFriendsPage].key) : key);
    if (key != QLatin1String("invites")) return;
    m_client->friendRequests()->markSeen();
    m_client->friendRequests()->refresh();
}

FriendsToday::FriendsToday(QObject* parent) : QObject(parent), m_client(ZaloClient::s_instance) {
    if (!m_client) return;
    m_book = m_client->friendBook();
    connect(&Platform::Language::instance(), &Platform::Language::changed, this, &FriendsToday::refresh);
    connect(m_book, &FriendBook::changed, this, &FriendsToday::refresh);
    connect(m_client->presence(), &Network::Presence::statusChanged, this, &FriendsToday::refresh);
    connect(m_client->contactModel(), &ContactModel::countChanged, this, &FriendsToday::refresh);
    m_client->recentSearches()->setWatched(this, true);
    connect(m_client->recentSearches(), &Models::RecentSearchModel::rowsChanged, this, &FriendsToday::refresh);
    m_midnight.setSingleShot(true);
    connect(&m_midnight, &QTimer::timeout, this, &FriendsToday::refresh);
    m_book->refreshActivity();
    refresh();
}

FriendsToday::~FriendsToday() {
    if (m_client) m_client->recentSearches()->setWatched(this, false);
}

BoardPerson FriendsToday::person(const QString& uid) const {
    BoardPerson out;
    out.uid = uid;
    out.name = m_client->displayNameOf(uid);
    out.avatarUrl = m_client->avatarOf(uid);
    out.tip = out.name;
    out.online = m_client->presence()->isOnline(uid);
    return out;
}

FriendsToday::People FriendsToday::birthdays(const QDate& today) const {
    QList<std::pair<QDate, BoardPerson>> found;
    for (auto it = m_book->birthdays().cbegin(); it != m_book->birthdays().cend(); ++it) {
        const auto birthday = m_client->friendIds().contains(it.key()) ? FriendBook::parseBirthday(it.value()) : std::nullopt;
        if (!birthday) continue;
        const QDate date = birthday->onOrAfter(today);
        if (today.daysTo(date) > kBirthdayDays) continue;
        BoardPerson someone = person(it.key());
        someone.detail = dayLabel(date, today);
        someone.accent = date == today;
        if (const int age = birthday->ageOn(date); age > 0) someone.tip += L(" · tròn %1 tuổi", " · turning %1").arg(age);
        found.append({date, someone});
    }
    std::ranges::sort(found, [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first < b.first : a.second.name.localeAwareCompare(b.second.name) < 0;
    });
    People people;
    for (const auto& entry : std::as_const(found)) people.append(entry.second);
    return people;
}

QStringList FriendsToday::byActivity(const std::function<bool(const QString&)>& wanted) const {
    QStringList ids;
    for (const QString& uid : m_client->friendIds()) {
        if (wanted(uid)) ids.append(uid);
    }
    std::ranges::sort(ids, [this](const QString& a, const QString& b) {
        const auto left = m_book->activity(a);
        const auto right = m_book->activity(b);
        return left.messages != right.messages ? left.messages > right.messages : a < b;
    });
    return ids;
}

FriendsToday::People FriendsToday::quietFriends(qint64 now) const {
    const auto quiet = [&](const QString& uid) {
        return m_book->activity(uid).messages >= kQuietMessages && now - m_book->lastContact(uid) >= kQuietDays * kDayMs
            && !m_book->hiddenFromQuiet(uid) && !m_book->outOfSight(uid);
    };
    People people;
    for (const QString& uid : byActivity(quiet).mid(0, kQuietShown)) {
        BoardPerson someone = person(uid);
        someone.detail = sinceLabel((now - m_book->lastContact(uid)) / kDayMs);
        people.append(someone);
    }
    return people;
}

FriendsToday::People FriendsToday::recentSearches() const {
    People chats;
    People words;
    for (const auto& row : m_client->recentSearches()->rows()) {
        const bool chat = !row.convId.isEmpty();
        (chat ? chats : words).append({.uid = row.id, .name = row.convName, .avatarUrl = row.avatar, .detail = {}, .tip = row.convName,
                                       .icon = row.avatarIcon, .memberAvatars = row.memberAvatars, .memberCount = row.memberCount,
                                       .isGroup = row.isGroup, .online = chat && !row.isGroup && m_client->presence()->isOnline(row.convId)});
    }
    return chats + words;
}

void FriendsToday::refresh() {
    if (!m_client) return;
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 nowMs = now.toMSecsSinceEpoch();
    PeopleBoard board;
    const auto add = [&board](BoardSection section) {
        if (!section.people.isEmpty()) board.sections.append(std::move(section));
    };
    const People celebrating = birthdays(now.date());
    const bool today = !celebrating.isEmpty() && celebrating.first().accent;
    add({.key = QStringLiteral("birthday"), .title = L("Sinh nhật", "Birthdays"),
         .hint = today ? L("Bấm vào người có sinh nhật hôm nay để viết lời chúc.", "Click someone whose birthday is today to write a wish.") : QString(),
         .dismissTip = {}, .maxRows = 2, .people = celebrating});
    add({.key = kRecentSection, .title = L("Tìm gần đây", "Recent searches"), .hint = {},
         .dismissTip = L("Xóa khỏi tìm gần đây", "Remove from recent searches"), .maxRows = 2, .people = recentSearches()});
    add({.key = QStringLiteral("quiet"), .title = L("Lâu rồi chưa nói chuyện", "It's been a while"),
         .hint = L("Tính theo tin nhắn đã lưu trên máy này.", "Based on messages saved on this computer."),
         .dismissTip = L("Ẩn", "Hide"), .maxRows = 1, .people = quietFriends(nowMs)});
    const QDateTime tomorrow = now.date().addDays(1).startOfDay();
    m_midnight.start(int(now.msecsTo(tomorrow)) + 1000);
    if (board == m_board) return;
    m_board = std::move(board);
    emit changed();
}

bool FriendsToday::quiet() const {
    return m_board.sections.isEmpty();
}

void FriendsToday::greet(const QString& uid) {
    if (m_client->draftFor(uid).isEmpty())
        m_client->setDraft(uid, L("Chúc mừng sinh nhật! 🎂", "Happy birthday! 🎂"));
}

void FriendsToday::open(const QString& section, const QString& uid) {
    if (!m_client || uid.isEmpty()) return;
    if (section == kRecentSection) {
        m_client->openRecentSearch(uid);
        return;
    }
    const auto birthday = section == QLatin1String("birthday") ? m_book->birthday(uid) : std::nullopt;
    const QDate today = QDate::currentDate();
    const bool celebrates = birthday && birthday->onOrAfter(today) == today;
    if (celebrates) greet(uid);
    m_client->openConversationWithContact(uid, m_client->displayNameOf(uid), m_client->avatarOf(uid));
    if (celebrates) m_client->suggestions()->updateStickers(L("sinh nhật", "birthday"));
}

void FriendsToday::showAll(const QString& section) {
    if (!m_client) return;
    if (section == kRecentSection) m_client->startSearch(QString());
    else m_client->contactModel()->setCategoryFilter(latin(kPages[kFriendsPage].key));
}

void FriendsToday::dismiss(const QString& section, const QString& uid) {
    if (!m_client) return;
    if (section == kRecentSection) m_client->recentSearches()->remove(uid);
    else m_book->hideFromQuiet(uid);
}

}
