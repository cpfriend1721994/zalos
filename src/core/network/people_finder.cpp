#include "people_finder.h"

#include "models/text_fold.h"
#include "views/social_views.h"
#include "zalo_client_internal.h"
#include "zalo_session.h"

#include <QSet>
#include <QVariantMap>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;
using Views::SocialViews;

namespace {
constexpr int kMinPhoneDigits = 9;
constexpr int kMatchDelayMs = 200;
constexpr int kMaxLocalMatches = 12;
constexpr int kUserMissing = 216;

bool isPhoneLimit(int code) { return code == 312 || code == 313; }
QString autoMode() { return QStringLiteral("auto"); }
}

UserLookup::UserLookup(PeopleFinder* finder) : QObject(finder), m_finder(finder), m_user(new Views::SocialUserView(this)) {}

void UserLookup::settle(bool busy, bool hasResult, const QString& error) {
    if (m_busy == busy && m_hasResult == hasResult && m_error == error) return;
    m_busy = busy;
    m_hasResult = hasResult;
    m_error = error;
    emit changed();
}

void UserLookup::clear() {
    ++m_gen;
    m_user->clear();
    settle(false, false, {});
}

bool UserLookup::refuseSignedOut() {
    if (m_finder->session()) return false;
    clear();
    settle(false, false, m_finder->t("Bạn cần đăng nhập trước.", "Please sign in first."));
    return true;
}

void UserLookup::find(const QString& query) {
    const QString trimmed = query.trimmed();
    if (trimmed.isEmpty()) {
        clear();
        return;
    }
    if (refuseSignedOut()) return;
    if (SocialViews::looksLikePhone(trimmed)) {
        start(SocialViews::phoneDigits(trimmed), true, trimmed);
        return;
    }
    const QString username = SocialViews::normalizeUsernameQuery(trimmed);
    if (username.isEmpty()) clear();
    else start(username, false, QStringLiteral("@") + username);
}

void UserLookup::start(const QString& key, bool byPhone, const QString& subtitle) {
    if (refuseSignedOut()) return;
    const quint64 gen = ++m_gen;
    m_user->clear();
    settle(true, false, {});
    m_finder->ask(key, byPhone, [this, gen, byPhone, subtitle](const PeopleFinder::Answer& answer) {
        if (gen != m_gen) return;
        if (answer.uid.isEmpty()) {
            settle(false, false, m_finder->failureText(answer, byPhone));
            return;
        }
        const bool isFriend = m_finder->m_hooks.isFriend(answer.uid);
        m_finder->m_hooks.remember(answer.uid, answer.name, answer.avatar, answer.profile);
        m_user->apply(QVariantMap{
            {"uid", answer.uid},
            {"name", answer.name},
            {"avatar", answer.avatar},
            {"isFriend", isFriend},
            {"subtitle", subtitle},
        });
        settle(false, true, {});
        emit found();
    });
}

FriendSearch::FriendSearch(PeopleFinder* finder)
    : UserLookup(finder), m_matches(new Views::LocalPeopleModel(this)), m_mode(autoMode()) {
    m_matchTimer.setSingleShot(true);
    m_matchTimer.setInterval(kMatchDelayMs);
    connect(&m_matchTimer, &QTimer::timeout, this, &FriendSearch::refreshMatches);
}

bool FriendSearch::foundIsSelf() const {
    return !user()->uid().isEmpty() && user()->uid() == m_finder->m_hooks.myUid();
}

void FriendSearch::setQuery(const QString& query) {
    if (m_query == query) return;
    m_query = query;
    emit queryChanged();
}

void FriendSearch::setText(const QString& text) {
    settle(busy(), hasResult(), {});
    setQuery(text.trimmed());
    if (!text.isEmpty()) {
        m_matchTimer.start();
        return;
    }
    m_matchTimer.stop();
    m_matches->clear();
}

void FriendSearch::setMode(const QString& mode) {
    if (m_mode != mode) {
        m_mode = mode;
        emit modeChanged();
    }
    settle(busy(), false, {});
    refreshMatches();
}

void FriendSearch::refreshMatches() {
    const bool remoteOnly = m_mode == QLatin1String("phone")
        || (m_mode == autoMode() && (m_query.startsWith(QLatin1Char('@')) || SocialViews::looksLikePhone(m_query)));
    if (m_query.isEmpty() || remoteOnly) m_matches->clear();
    else m_matches->setRows(m_finder->searchLocal(m_query));
}

void FriendSearch::refuse(const QString& vi, const QString& en) {
    settle(busy(), hasResult(), m_finder->t(vi, en));
}

void FriendSearch::search() {
    const bool phoneOnly = m_mode == QLatin1String("phone");
    const bool usernameOnly = m_mode == QLatin1String("username");
    settle(busy(), false, error());
    setRequest(false, false, {});
    if (m_query.isEmpty() && phoneOnly) {
        refuse("Vui lòng nhập số điện thoại để tìm kiếm.", "Please enter a phone number to search.");
        return;
    }
    if (m_query.isEmpty() && !usernameOnly) {
        refuse("Nhập tên, số điện thoại hoặc @username để tìm.", "Enter a name, phone number, or @username to search.");
        return;
    }
    if (usernameOnly) {
        searchUsername();
        return;
    }
    if (phoneOnly || SocialViews::looksLikePhone(m_query)) {
        const QString digits = SocialViews::phoneDigits(m_query);
        if (SocialViews::phoneDigitCount(digits) < kMinPhoneDigits) {
            refuse("Số điện thoại không hợp lệ (cần ít nhất 9 số).", "Invalid phone number (at least 9 digits required).");
            return;
        }
        start(digits, true, digits);
        return;
    }
    if (!m_query.startsWith(QLatin1Char('@'))) {
        refreshMatches();
        if (m_matches->count() > 0) {
            settle(busy(), false, {});
            return;
        }
    }
    searchUsername();
}

void FriendSearch::searchUsername() {
    const QString username = SocialViews::normalizeUsernameQuery(m_query);
    if (username.isEmpty()) {
        refuse("Vui lòng nhập tên người dùng để tìm kiếm.", "Please enter a username to search.");
        return;
    }
    setRequest(false, false, {});
    start(username, false, QStringLiteral("@") + username);
}

void FriendSearch::setRequest(bool pending, bool ok, const QString& message) {
    ++m_requestGen;
    if (m_requestPending == pending && m_requestOk == ok && m_requestMessage == message) return;
    m_requestPending = pending;
    m_requestOk = ok;
    m_requestMessage = message;
    emit requestChanged();
}

void FriendSearch::sendRequest(const QString& greeting) {
    setRequest(true, false, {});
    m_finder->deliverRequest(user()->uid(), greeting, [this, gen = m_requestGen](bool ok, const QString& text) {
        if (gen == m_requestGen) setRequest(false, ok, text);
    });
}

void FriendSearch::reset() {
    m_matchTimer.stop();
    clear();
    setRequest(false, false, {});
    setQuery({});
    m_matches->clear();
    if (m_mode == autoMode()) return;
    m_mode = autoMode();
    emit modeChanged();
}

PeopleFinder::PeopleFinder(Hooks hooks, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_sidebar(new UserLookup(this)), m_addFriend(new FriendSearch(this)) {}

void PeopleFinder::reset() {
    dropPendingReplies();
    m_sidebar->clear();
    m_addFriend->reset();
}

void PeopleFinder::ask(const QString& key, bool byPhone, std::function<void(const Answer&)> done) {
    ZaloSession* s = session();
    if (!s) return;
    const auto reply = whileCurrent([done = std::move(done)](bool ok, const QJsonValue& data, const QString& error, int code) {
        Answer answer;
        answer.profile = data.toObject();
        if (ok) answer.uid = idOf(answer.profile.value("uid"));
        answer.name = pickName(answer.profile);
        answer.avatar = answer.profile.value("avatar").toString();
        answer.missing = answer.uid.isEmpty() && (ok || code == kUserMissing);
        answer.error = error;
        answer.code = code;
        done(answer);
    });
    if (byPhone) s->findUserByPhone(key, reply);
    else s->findUserByUsername(key, reply);
}

QString PeopleFinder::missingText(bool byPhone) const {
    return byPhone ? t("Số điện thoại chưa đăng ký Zalo hoặc không cho phép tìm kiếm.",
                       "This number isn't on Zalo or doesn't allow search.")
                   : t("Không tìm thấy người dùng với tên này.", "No user found with this username.");
}

QString PeopleFinder::failureText(const Answer& answer, bool byPhone) const {
    if (byPhone && isPhoneLimit(answer.code)) {
        return t("Bạn đã vượt quá giới hạn tìm kiếm theo số điện thoại trong giờ. Vui lòng thử lại sau.",
                 "Hourly phone search limit reached. Please try again later.");
    }
    if (answer.missing) return missingText(byPhone);
    return t("Không tìm được: ", "Search failed: ") + err(answer.error, answer.code);
}

void PeopleFinder::openFromLink(const QString& key, bool byPhone, bool chat) {
    ask(key, byPhone, [this, byPhone, chat](const Answer& answer) {
        if (answer.missing) {
            notice(missingText(byPhone));
        } else if (answer.uid.isEmpty()) {
            failNotice("Không mở được liên kết: ", "Couldn't open the link: ", {}, answer.code);
        } else {
            m_hooks.remember(answer.uid, answer.name, answer.avatar, answer.profile);
            m_hooks.open(answer.uid, answer.name, answer.avatar, chat);
        }
    });
}

QVariantList PeopleFinder::searchLocal(const QString& query) const {
    QVariantList out;
    const QStringList terms = Models::foldTerms(query);
    if (terms.isEmpty()) return out;

    struct Candidate {
        QString uid;
        QString name;
        QString avatar;
        bool isFriend{false};
        QString subtitle;
    };
    QList<Candidate> found;
    QSet<QString> seen;
    const QString myUid = m_hooks.myUid();

    m_hooks.eachKnownPerson([&](const QString& uid, const QString& name, const QString& avatar, Origin origin) {
        if (uid.isEmpty() || name.isEmpty() || uid == myUid || seen.contains(uid)) return;
        if (m_hooks.isHidden(uid)) return;
        if (!Models::containsAllTerms(Models::foldForSearch(name), terms)) return;
        seen.insert(uid);
        const bool isFriend = origin == Origin::Friend || m_hooks.isFriend(uid);
        found.append({uid, name, avatar, isFriend,
                      isFriend ? t("Bạn bè", "Friend")
                               : origin == Origin::Chat ? t("Đã trò chuyện", "Recent chat") : t("Người dùng đã biết", "Known user")});
    });

    std::stable_sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
        if (a.isFriend != b.isFriend) return a.isFriend;
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });

    const qsizetype limit = qMin<qsizetype>(found.size(), kMaxLocalMatches);
    for (qsizetype i = 0; i < limit; ++i) {
        const Candidate& c = found.at(i);
        out.append(QVariantMap{
            {"uid", c.uid},
            {"name", c.name},
            {"avatar", c.avatar},
            {"isFriend", c.isFriend},
            {"subtitle", c.subtitle},
        });
    }
    return out;
}

void PeopleFinder::sendFriendRequest(const QString& uid, const QString& message) {
    deliverRequest(uid, message, {});
}

void PeopleFinder::deliverRequest(const QString& uid, const QString& message, std::function<void(bool, const QString&)> done) {
    const auto finish = [this, uid, done = std::move(done)](bool ok, const QString& error, int code) {
        if (ok) emit friendRequestSent(uid);
        const QString text = ok ? t("Đã gửi lời mời kết bạn.", "Friend request sent.")
                                : t("Không gửi được lời mời: ", "Couldn't send the request: ") + err(error, code);
        if (done) done(ok, text);
        emit friendRequestFinished(ok, text);
    };
    ZaloSession* s = session();
    if (!s) {
        finish(false, QStringLiteral("not_logged_in"), -1);
        return;
    }
    s->sendFriendRequest(uid, message, whileCurrent([finish](bool ok, const QJsonValue&, const QString& error, int code) {
        finish(ok, error, code);
    }));
}

}
