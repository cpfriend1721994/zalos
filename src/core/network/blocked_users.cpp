#include "blocked_users.h"

#include "zalo_client_internal.h"
#include "zalo_session.h"

#include <QJsonArray>
#include <QVariantMap>

#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr int kPageSize = 100;
constexpr int kMaxPages = 100;
}

BlockedUsers::BlockedUsers(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void BlockedUsers::reset() {
    dropPendingReplies();
    m_ids.clear();
    m_list.clear();
    m_pending.clear();
    m_pendingIds.clear();
    emit listChanged();
}

bool BlockedUsers::note(const QString& uid, bool blocked) {
    if (blocked == m_ids.contains(uid)) return false;
    if (blocked) m_ids.insert(uid);
    else m_ids.remove(uid);
    return true;
}

void BlockedUsers::block(const QString& uid) {
    setBlocked(uid, true);
}

void BlockedUsers::unblock(const QString& uid) {
    setBlocked(uid, false);
}

void BlockedUsers::applyLocal(const QString& uid, bool blocked) {
    note(uid, blocked);
    emit userChanged(uid, blocked);
}

void BlockedUsers::setBlocked(const QString& uid, bool block) {
    if (uid.isEmpty() || uid == m_hooks.myUid()) return;
    const QString failVi = block ? QStringLiteral("Không thể chặn: ") : QStringLiteral("Không thể bỏ chặn: ");
    const QString failEn = block ? QStringLiteral("Failed to block: ") : QStringLiteral("Failed to unblock: ");
    ZaloSession* s = session();
    if (!s) {
        failNotice(failVi, failEn, QStringLiteral("not_logged_in"));
        return;
    }
    applyLocal(uid, block);
    const auto done = whileCurrent([this, uid, block, failVi, failEn](bool ok, const QJsonValue&, const QString& error, int code) {
        if (ok) {
            notice(block ? t("Bạn đã chặn tin nhắn và cuộc gọi từ người này", "You blocked messages and calls from this person")
                         : t("Đã bỏ chặn người dùng này", "User unblocked"));
            refresh();
            return;
        }
        applyLocal(uid, !block);
        failNotice(failVi, failEn, error, code);
    });
    if (block) s->blockUser(uid, done);
    else s->unblockUser(uid, done);
}

void BlockedUsers::refresh() {
    if (!session()) return;
    m_pending.clear();
    m_pendingIds.clear();
    fetchPage(1, ++m_fetchGen);
}

void BlockedUsers::fetchPage(int page, quint64 gen) {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchBlockedUsers(page, kPageSize, whileCurrent([this, gen, page](bool ok, const QJsonValue& data, const QString&, int) {
        if (!session() || gen != m_fetchGen) return;
        const QJsonObject obj = data.toObject();
        const bool wellFormed = ok && (obj.contains("profiles") || data.isArray());
        if (!wellFormed) {
            m_pending.clear();
            m_pendingIds.clear();
            return;
        }
        const QJsonArray arr = obj.contains("profiles") ? obj.value("profiles").toArray() : data.toArray();
        for (const QJsonValue& v : arr) {
            const QJsonObject u = v.toObject();
            const QString uid = idOf(u.value("userId"));
            if (uid.isEmpty() || m_pendingIds.contains(uid)) continue;
            m_pendingIds.insert(uid);
            const QString name = pickName(u);
            const QString avatar = pickAvatar(u);
            if (!name.isEmpty() || !avatar.isEmpty()) m_hooks.rememberPerson(uid, name, avatar);
            const auto [knownName, knownAvatar] = m_hooks.person(uid);
            m_pending.append(QVariantMap{
                {"userId", uid},
                {"name", !name.isEmpty() ? name : knownName},
                {"avatar", !avatar.isEmpty() ? avatar : knownAvatar},
            });
        }
        if (arr.size() >= kPageSize && page < kMaxPages) {
            fetchPage(page + 1, gen);
            return;
        }
        if (m_ids != m_pendingIds) {
            m_ids = m_pendingIds;
            emit idsReplaced();
        }
        m_list = m_pending;
        m_pending.clear();
        m_pendingIds.clear();
        emit listChanged();
    }));
}

}
