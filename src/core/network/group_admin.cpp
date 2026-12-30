#include "base/epoch_time.h"
#include "group_admin.h"

#include "base/json_view.h"
#include "zalo_session.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QPointer>
#include <QRegularExpression>
#include <QUrl>

namespace Zalos::Core::Network {

namespace {

const QRegularExpression& groupLinkPattern() {
    static const QRegularExpression re(QStringLiteral(R"(^(?:https?://)?(?:www\.)?zalo\.me/g/([A-Za-z0-9_-]{4,64})/?(?:[?#].*)?$)"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

qint64 toMs(const QJsonValue& v) {
    const qint64 t = qint64(v.toDouble());
    return epochMs(t);
}

}

const QStringList& GroupAdmin::settingKeys() {
    static const QStringList keys{"blockName",      "signAdminMsg",   "setTopicOnly", "enableMsgHistory",
                                  "joinAppr",       "lockCreatePost", "lockCreatePoll", "lockSendMsg",
                                  "lockViewMember", "bannFeature",    "dirtyMedia",   "banDuration"};
    return keys;
}

bool GroupAdmin::isGroupLink(const QString& url) {
    return groupLinkPattern().match(url.trimmed()).hasMatch();
}

QString GroupAdmin::normalizeGroupLink(const QString& url) {
    const QRegularExpressionMatch m = groupLinkPattern().match(url.trimmed());
    return m.hasMatch() ? QStringLiteral("https://zalo.me/g/") + m.captured(1) : QString();
}

GroupAdmin::GroupAdmin(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {
    connect(this, &GroupAdmin::groupCreateFinished, this, [this](bool ok, const QString& message) {
        settleMemberForm(ok, message.isEmpty() ? t("Không thể tạo nhóm. Vui lòng thử lại.",
                                                   "Could not create the group. Please try again.")
                                               : message);
    });
    connect(this, &GroupAdmin::groupMembersAddFinished, this, [this](bool ok, const QString& message) {
        if (ok && m_memberFormBusy) notice(message);
        settleMemberForm(ok, message);
    });
}

bool GroupAdmin::isAdminOf(const QString& groupId) const {
    if (groupId.isEmpty() || !m_hooks.myRole) return false;
    const QString role = m_hooks.myRole(groupId);
    return role == QLatin1String("owner") || role == QLatin1String("admin");
}

bool GroupAdmin::canAdminister() const {
    return isAdminOf(m_groupId);
}

bool GroupAdmin::isOwner() const {
    if (m_groupId.isEmpty() || !m_hooks.myRole) return false;
    return m_hooks.myRole(m_groupId) == QLatin1String("owner");
}

QVariantMap GroupAdmin::settings() const {
    return settingsFor(m_groupId);
}

QVariantMap GroupAdmin::settingsFor(const QString& groupId) const {
    QVariantMap out;
    const auto it = m_settings.constFind(groupId);
    if (it == m_settings.cend()) return out;
    for (const QString& key : settingKeys()) out.insert(key, it->value(key).toInt() != 0);
    out.insert("addMemberOnly", it->value("addMemberOnly").toInt() != 0);
    return out;
}

bool GroupAdmin::canEditInfo(const QString& groupId) const {
    if (groupId.isEmpty() || !m_hooks.myRole) return false;
    const QString role = m_hooks.myRole(groupId);
    if (role == QLatin1String("owner") || role == QLatin1String("admin")) return true;
    if (role != QLatin1String("member")) return false;
    const QVariantMap st = settingsFor(groupId);
    return st.contains(QStringLiteral("blockName")) && !st.value(QStringLiteral("blockName")).toBool();
}

bool GroupAdmin::canAddMembers(const QString& groupId) const {
    if (groupId.isEmpty() || !m_hooks.myRole) return false;
    const QString role = m_hooks.myRole(groupId);
    if (role == QLatin1String("owner") || role == QLatin1String("admin")) return true;
    if (role != QLatin1String("member")) return false;
    const QVariantMap st = settingsFor(groupId);
    return st.contains(QStringLiteral("addMemberOnly")) && !st.value(QStringLiteral("addMemberOnly")).toBool();
}

bool GroupAdmin::isCommunityFor(const QString& groupId) const {
    return m_groupMeta.value(groupId).type == 2;
}

int GroupAdmin::maxMemberFor(const QString& groupId) const {
    return m_groupMeta.value(groupId).maxMember;
}

bool GroupAdmin::isCommunity() const {
    return isCommunityFor(m_groupId);
}

int GroupAdmin::maxMember() const {
    return maxMemberFor(m_groupId);
}

void GroupAdmin::copyLinkFor(const QString& groupId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) {
        notice(t("Cần kết nối tới Zalo để sao chép link nhóm", "Connect to Zalo to copy the group link"));
        return;
    }
    s->fetchGroupLink(groupId, whileCurrent([this](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!ok) {
            notice(t("Không lấy được link nhóm: ", "Could not get the group link: ") + err(e, code));
            return;
        }
        const QJsonObject o = data.toObject();
        const QString link = o.value("link").toString();
        if (o.value("enabled").toInt() != 1 || link.isEmpty()) {
            notice(t("Link nhóm đang tắt", "The group link is off"));
            return;
        }
        if (QClipboard* cb = QGuiApplication::clipboard()) cb->setText(link);
        notice(t("Đã sao chép link nhóm", "Group link copied"));
    }));
}

void GroupAdmin::rememberSettings(const QString& groupId, const QJsonObject& setting) {
    if (groupId.isEmpty() || setting.isEmpty()) return;
    m_confirmedSettings.insert(groupId, setting);
    m_settingGen[groupId] = m_settingGen.value(groupId) + 1;
    if (m_settings.value(groupId) == setting) return;
    m_settings.insert(groupId, setting);
    ++m_settingsRevision;
    emit settingsChanged();
}

void GroupAdmin::rememberGroupMeta(const QString& groupId, int type, int subType, int maxMember) {
    if (groupId.isEmpty()) return;
    const GroupMeta meta{type, subType, maxMember};
    if (m_groupMeta.value(groupId) == meta) return;
    m_groupMeta.insert(groupId, meta);
    emit groupMetaChanged();
}

int GroupAdmin::pendingCountFor(const QString& groupId) const {
    return isAdminOf(groupId) ? m_pendingCounts.value(groupId) : 0;
}

int GroupAdmin::pendingApproveCount(const QJsonValue& pendingApprove) {
    if (pendingApprove.isDouble()) return qMax(0, pendingApprove.toInt());
    if (pendingApprove.isArray()) return int(pendingApprove.toArray().size());
    if (pendingApprove.isString()) return qMax(0, pendingApprove.toString().toInt());
    if (!pendingApprove.isObject()) return 0;
    const QJsonObject o = pendingApprove.toObject();
    for (const char* key : {"total", "totalPending", "count"}) {
        const QJsonValue v = o.value(QLatin1String(key));
        if (v.isDouble()) return qMax(0, v.toInt());
    }
    return int(o.value("uids").toArray().size());
}

void GroupAdmin::rememberPendingApprove(const QString& groupId, const QJsonValue& pendingApprove) {
    if (groupId.isEmpty() || pendingApprove.isUndefined()) return;
    setPendingCount(groupId, pendingApproveCount(pendingApprove));
}

void GroupAdmin::setPendingCount(const QString& groupId, int count) {
    if (groupId.isEmpty()) return;
    count = qMax(0, count);
    if (m_pendingCounts.value(groupId) == count) return;
    if (count == 0) m_pendingCounts.remove(groupId);
    else m_pendingCounts.insert(groupId, count);
    emit pendingCountChanged(groupId);
}

void GroupAdmin::refreshPendingCount(const QString& groupId) {
    ZaloSession* s = session();
    if (!s || !isAdminOf(groupId)) return;
    const auto inFlight = m_pendingCountFetches.find(groupId);
    if (inFlight != m_pendingCountFetches.end()) {
        inFlight.value() = true;
        return;
    }
    m_pendingCountFetches.insert(groupId, false);
    const quint64 epoch = m_pendingEpoch;
    QPointer<GroupAdmin> self(this);
    s->fetchPendingMembers(groupId, [self, groupId, epoch](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || epoch != self->m_pendingEpoch) return;
        const bool again = self->m_pendingCountFetches.take(groupId);
        if (ok) {
            const QJsonObject o = data.toObject();
            self->setPendingCount(groupId, int(o.value("users").toArray().size()));
            if (self->m_manageOpen && groupId == self->m_groupId) self->applyPending(o);
        }
        if (again) self->refreshPendingCount(groupId);
    });
}

void GroupAdmin::reset() {
    dropPendingReplies();
    m_settings.clear();
    m_pendingCounts.clear();
    m_pendingCountFetches.clear();
    ++m_pendingEpoch;
    emit pendingCountChanged(QString());
    m_confirmedSettings.clear();
    m_settingGen.clear();
    m_groupMeta.clear();
    ++m_settingsRevision;
    emit groupMetaChanged();
    closeManage();
    closeJoin();
    if (m_createPending) failCreate(QStringLiteral("not_logged_in"), -1);
    if (m_addPending) failAdd(QStringLiteral("not_logged_in"), -1);
}

void GroupAdmin::openManage(const QString& groupId, const QString& focus) {
    if (groupId.isEmpty()) return;
    ++m_generation;
    m_groupId = groupId;
    m_manageOpen = true;
    m_manageFocus = focus;
    m_link = {};
    m_pending = {};
    m_pendingLoaded = false;
    m_pendingFailed = false;
    m_blocked = {};
    m_blockedLoaded = false;
    m_blockedFailed = false;
    emit manageChanged();
    emit linkChanged();
    emit settingsChanged();
    emit groupMetaChanged();
    emit pendingChanged();
    emit blockedChanged();
    reload();
}

void GroupAdmin::closeManage() {
    if (!m_manageOpen && m_groupId.isEmpty()) return;
    ++m_generation;
    m_manageOpen = false;
    m_manageFocus.clear();
    m_groupId.clear();
    emit manageChanged();
    emit groupMetaChanged();
}

void GroupAdmin::reload() {
    if (m_groupId.isEmpty()) return;
    if (m_hooks.groupChanged) m_hooks.groupChanged(m_groupId);
    loadLink();
    if (canAdminister()) {
        m_pendingFailed = false;
        m_blockedFailed = false;
        loadPending();
        loadBlocked();
    }
}

void GroupAdmin::retryLink() {
    if (m_groupId.isEmpty()) return;
    m_link = {};
    emit linkChanged();
    loadLink();
}

void GroupAdmin::loadLink() {
    ZaloSession* s = session();
    if (!s) {
        applyLinkError();
        return;
    }
    const quint64 gen = m_generation;
    QPointer<GroupAdmin> self(this);
    s->fetchGroupLink(m_groupId, [self, gen](bool ok, const QJsonValue& data, const QString&, int) {
        if (!self || gen != self->m_generation) return;
        if (ok) self->applyLink(data.toObject());
        else self->applyLinkError();
    });
}

void GroupAdmin::applyLinkError() {
    m_link = {{"loaded", true}, {"error", true}};
    emit linkChanged();
}

void GroupAdmin::applyLink(const QJsonObject& data) {
    const QString link = data.value("link").toString();
    const bool enabled = data.value("enabled").toInt() == 1 && !link.isEmpty();
    m_link = {{"loaded", true},
              {"error", false},
              {"enabled", enabled},
              {"link", enabled ? link : QString()},
              {"expiration", enabled ? toMs(data.value("expiration_date")) : 0}};
    emit linkChanged();
}

void GroupAdmin::createLink() {
    ZaloSession* s = session();
    if (!s || !canAdminister()) return;
    if (m_link.value("error").toBool()) {
        notice(t("Chưa tải được link nhóm, hãy thử lại trước khi tạo link mới",
                 "The group link did not load. Retry before creating a new one"));
        return;
    }
    const quint64 gen = m_generation;
    QPointer<GroupAdmin> self(this);
    s->newGroupLink(m_groupId, [self, gen](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!self) return;
        if (!ok) {
            self->notice(self->t("Không tạo được link nhóm: ", "Could not create the group link: ") + self->err(e, code));
            return;
        }
        if (gen != self->m_generation) return;
        QJsonObject o = data.toObject();
        if (!o.contains("enabled")) o.insert("enabled", 1);
        self->applyLink(o);
        self->notice(self->t("Đã tạo link tham gia nhóm mới", "New group invite link created"));
    });
}

void GroupAdmin::disableLink() {
    ZaloSession* s = session();
    if (!s || !canAdminister()) return;
    const quint64 gen = m_generation;
    QPointer<GroupAdmin> self(this);
    s->disableGroupLink(m_groupId, [self, gen](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!self) return;
        if (!ok) {
            self->notice(self->t("Không tắt được link nhóm: ", "Could not turn off the group link: ") + self->err(e, code));
            return;
        }
        if (gen != self->m_generation) return;
        self->applyLink(QJsonObject{{"enabled", 0}});
        self->notice(self->t("Đã tắt link tham gia nhóm", "Group invite link turned off"));
    });
}

void GroupAdmin::copyLink() {
    const QString link = m_link.value("link").toString();
    if (link.isEmpty()) return;
    if (QClipboard* cb = QGuiApplication::clipboard()) cb->setText(link);
    notice(t("Đã sao chép link nhóm", "Group link copied"));
}

void GroupAdmin::setSetting(const QString& key, bool value) {
    ZaloSession* s = session();
    if (!s || !canAdminister() || !settingKeys().contains(key)) return;
    const auto it = m_settings.constFind(m_groupId);
    if (it == m_settings.cend()) return;
    QJsonObject next = *it;
    next.insert(key, value ? 1 : 0);
    const QString groupId = m_groupId;
    const quint64 gen = m_settingGen.value(groupId) + 1;
    m_settingGen.insert(groupId, gen);
    m_settings.insert(groupId, next);
    ++m_settingsRevision;
    emit settingsChanged();
    s->updateGroupSettings(groupId, next, whileCurrent([this, groupId, next, gen](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            notice(t("Không đổi được cài đặt nhóm: ", "Could not change the group setting: ") + err(e, code));
            if (gen == m_settingGen.value(groupId)) {
                if (m_confirmedSettings.contains(groupId))
                    m_settings.insert(groupId, m_confirmedSettings.value(groupId));
                ++m_settingsRevision;
                emit settingsChanged();
            }
            return;
        }
        m_confirmedSettings.insert(groupId, next);
        if (gen == m_settingGen.value(groupId) && m_settings.value(groupId) != next) {
            m_settings.insert(groupId, next);
            ++m_settingsRevision;
            emit settingsChanged();
        }
    }));
}

void GroupAdmin::loadPending() {
    ZaloSession* s = session();
    if (!s) return;
    const quint64 gen = m_generation;
    QPointer<GroupAdmin> self(this);
    const QString groupId = m_groupId;
    s->fetchPendingMembers(groupId, [self, gen, groupId](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!self || gen != self->m_generation) return;
        if (ok) {
            self->applyPending(data.toObject());
            self->setPendingCount(groupId, int(self->m_pending.size()));
            return;
        }
        self->m_pendingFailed = true;
        emit self->pendingChanged();
        if (!self->m_blockedFailed) self->noticeListFailed(e, code);
    });
}

void GroupAdmin::noticeListFailed(const QString& error, int code) {
    notice(t("Không tải được danh sách của nhóm: ", "Couldn't load the group's lists: ") + err(error, code));
}

void GroupAdmin::applyPending(const QJsonObject& data) {
    QVariantList list;
    for (const QJsonValue& v : data.value("users").toArray()) {
        const QJsonObject u = v.toObject();
        const QString id = jsonIdText(u.value("uid"));
        if (id.isEmpty()) continue;
        list.append(QVariantMap{{"id", id}, {"name", u.value("dpn").toString()}, {"avatar", u.value("avatar").toString()}});
    }
    m_pending = list;
    m_pendingLoaded = true;
    m_pendingFailed = false;
    emit pendingChanged();
}

void GroupAdmin::reviewRequest(const QString& memberId, bool approve) {
    ZaloSession* s = session();
    if (!s || memberId.isEmpty() || !canAdminister()) return;
    const QString groupId = m_groupId;
    s->reviewPendingMembers(groupId, {memberId}, approve,
        whileCurrent([this, groupId, memberId, approve](bool ok, const QJsonValue& data, const QString& e, int code) {
            const int status = ok ? data.toObject().value(memberId).toInt(0) : -1;
            if (!ok || (status != 0 && status != 170 && status != 178)) {
                const QString why = !ok ? err(e, code)
                                        : status == 166 ? t("không đủ quyền", "insufficient permission")
                                                        : err(QString(), status);
                notice(t("Không xử lý được yêu cầu tham gia: ", "Could not handle the join request: ") + why);
                return;
            }
            if (groupId != m_groupId) return;
            QVariantList rest;
            for (const QVariant& v : std::as_const(m_pending)) {
                if (v.toMap().value("id").toString() != memberId) rest.append(v);
            }
            m_pending = rest;
            emit pendingChanged();
            setPendingCount(groupId, int(rest.size()));
            if (approve && m_hooks.groupChanged) m_hooks.groupChanged(groupId);
        }));
}

void GroupAdmin::reviewAll(bool approve) {
    ZaloSession* s = session();
    if (!s || m_pending.isEmpty() || !canAdminister()) return;
    QStringList ids;
    for (const QVariant& v : std::as_const(m_pending)) ids << v.toMap().value("id").toString();
    const QString groupId = m_groupId;
    s->reviewPendingMembers(groupId, ids, approve, whileCurrent([this, groupId, approve](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            notice(t("Không xử lý được yêu cầu tham gia: ", "Could not handle the join requests: ") + err(e, code));
            return;
        }
        if (approve && m_hooks.groupChanged) m_hooks.groupChanged(groupId);
        if (groupId == m_groupId) loadPending();
    }));
}

void GroupAdmin::loadBlocked() {
    ZaloSession* s = session();
    if (!s) return;
    const quint64 gen = m_generation;
    QPointer<GroupAdmin> self(this);
    s->fetchBlockedMembers(m_groupId, 1, 200, [self, gen](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!self || gen != self->m_generation) return;
        if (ok) {
            self->applyBlocked(data.toObject());
            return;
        }
        self->m_blockedFailed = true;
        emit self->blockedChanged();
        if (!self->m_pendingFailed) self->noticeListFailed(e, code);
    });
}

void GroupAdmin::applyBlocked(const QJsonObject& data) {
    QVariantList list;
    for (const QJsonValue& v : data.value("blocked_members").toArray()) {
        const QJsonObject u = v.toObject();
        const QString id = jsonIdText(u.value("id"));
        if (id.isEmpty()) continue;
        QString name = u.value("dName").toString();
        if (name.isEmpty()) name = u.value("zaloName").toString();
        list.append(QVariantMap{{"id", id}, {"name", name}, {"avatar", u.value("avatar").toString()}});
    }
    m_blocked = list;
    m_blockedLoaded = true;
    m_blockedFailed = false;
    emit blockedChanged();
}

void GroupAdmin::setBlocked(const QString& groupId, const QString& memberId, bool blocked) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty() || memberId.isEmpty()) return;
    s->setMembersBlocked(groupId, {memberId}, blocked,
        whileCurrent([this, groupId, memberId, blocked](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                notice((blocked ? t("Không chặn được thành viên: ", "Could not block the member: ")
                                : t("Không bỏ chặn được: ", "Could not unblock: ")) + err(e, code));
                return;
            }
            notice(blocked ? t("Đã chặn khỏi nhóm", "Blocked from the group")
                           : t("Đã bỏ chặn", "Unblocked"));
            if (m_hooks.groupChanged) m_hooks.groupChanged(groupId);
            if (groupId == m_groupId) loadBlocked();
        }));
}

void GroupAdmin::openJoin(const QString& link) {
    m_joinOpen = true;
    m_preview = {};
    emit joinChanged();
    if (!link.isEmpty()) previewLink(link);
}

void GroupAdmin::closeJoin() {
    if (!m_joinOpen && m_preview.isEmpty()) return;
    m_joinOpen = false;
    m_preview = {};
    emit joinChanged();
}

void GroupAdmin::previewLink(const QString& raw) {
    const QString link = normalizeGroupLink(raw);
    if (link.isEmpty()) {
        m_preview = {{"link", raw.trimmed()}, {"error", t("Link không phải link tham gia nhóm Zalo (zalo.me/g/…)",
                                                          "Not a Zalo group invite link (zalo.me/g/…)")}};
        emit joinChanged();
        return;
    }
    ZaloSession* s = session();
    if (!s) {
        m_preview = {{"link", link}, {"error", t("Cần kết nối tới Zalo để xem nhóm", "Connect to Zalo to see the group")}};
        emit joinChanged();
        return;
    }
    m_preview = {{"link", link}, {"loading", true}};
    emit joinChanged();
    s->fetchGroupLinkInfo(link, 1, whileCurrent([this, link](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (m_preview.value("link").toString() != link) return;
        if (!ok) {
            m_preview = {{"link", link},
                         {"error", t("Không mở được link nhóm: ", "Could not open the group link: ") + err(e, code)}};
            emit joinChanged();
            return;
        }
        applyPreview(link, data.toObject());
    }));
}

void GroupAdmin::applyPreview(const QString& link, const QJsonObject& g) {
    QVariantList members;
    for (const QJsonValue& v : g.value("currentMems").toArray()) {
        const QJsonObject m = v.toObject();
        QString name = m.value("dName").toString();
        if (name.isEmpty()) name = m.value("zaloName").toString();
        members.append(QVariantMap{{"id", jsonIdText(m.value("id"))}, {"name", name}, {"avatar", m.value("avatar").toString()}});
        if (members.size() >= 12) break;
    }
    const QString groupId = jsonIdText(g.value("groupId"));
    QString avatar = g.value("avt").toString();
    if (avatar.isEmpty()) avatar = g.value("fullAvt").toString();
    m_preview = {{"link", link},
                 {"groupId", groupId},
                 {"name", g.value("name").toString()},
                 {"desc", g.value("desc").toString()},
                 {"avatar", avatar},
                 {"totalMember", g.value("totalMember").toInt()},
                 {"members", members},
                 {"isMember", !groupId.isEmpty() && m_hooks.isMember && m_hooks.isMember(groupId)},
                 {"needsApproval", g.value("setting").toObject().value("joinAppr").toInt() == 1}};
    emit joinChanged();
}

void GroupAdmin::join() {
    ZaloSession* s = session();
    const QString link = m_preview.value("link").toString();
    if (!s || link.isEmpty() || m_preview.value("joining").toBool()) return;
    if (m_preview.value("isMember").toBool()) {
        if (m_hooks.openGroup) m_hooks.openGroup(m_preview.value("groupId").toString(), m_preview.value("name").toString(),
                                                 m_preview.value("avatar").toString());
        closeJoin();
        return;
    }
    m_preview.insert("joining", true);
    emit joinChanged();
    s->joinGroupLink(link, whileCurrent([this, link](bool ok, const QJsonValue&, const QString& e, int code) {
        const QVariantMap p = m_preview;
        const bool current = p.value("link").toString() == link;
        if (!ok && code != 178 && code != 240) {
            if (current) {
                m_preview.remove("joining");
                m_preview.insert("error", t("Không tham gia được nhóm: ", "Could not join the group: ") + err(e, code));
                emit joinChanged();
            }
            return;
        }
        const QString groupId = p.value("groupId").toString();
        if ((p.value("needsApproval").toBool() || code == 240) && code != 178) {
            notice(t("Đã gửi yêu cầu tham gia. Chờ trưởng hoặc phó nhóm duyệt.",
                     "Join request sent. Waiting for the group's owner or deputies."));
        } else {
            notice(t("Đã tham gia nhóm", "Joined the group"));
            if (m_hooks.groupChanged && !groupId.isEmpty()) m_hooks.groupChanged(groupId);
            if (m_hooks.openGroup && !groupId.isEmpty())
                m_hooks.openGroup(groupId, p.value("name").toString(), p.value("avatar").toString());
        }
        if (current) closeJoin();
    }));
}

QStringList GroupAdmin::invitedGroups(const QJsonObject& data, QStringList* failed) {
    QStringList done;
    const QJsonObject map = data.value("grid_message_map").toObject();
    for (auto it = map.begin(); it != map.end(); ++it) {
        if (it.value().toObject().value("error_code").toInt() == 0) done << it.key();
        else if (failed) failed->append(it.key());
    }
    return done;
}

void GroupAdmin::inviteToGroups(const QString& userId, const QStringList& groupIds) {
    ZaloSession* s = session();
    if (!s || userId.isEmpty() || groupIds.isEmpty()) return;
    s->inviteToGroups(userId, groupIds, whileCurrent([this, groupIds](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!ok) {
            notice(t("Không thêm được vào nhóm: ", "Could not add to the groups: ") + err(e, code));
            return;
        }
        QStringList failed;
        const QStringList done = invitedGroups(data.toObject(), &failed);
        for (const QString& id : done) {
            if (m_hooks.groupChanged) m_hooks.groupChanged(id);
        }
        if (failed.isEmpty())
            notice(t("Đã thêm vào %1 nhóm", "Added to %1 group(s)").arg(done.isEmpty() ? groupIds.size() : done.size()));
        else
            notice(t("Đã thêm vào %1 nhóm, %2 nhóm không thêm được", "Added to %1 group(s), %2 failed")
                       .arg(done.size()).arg(failed.size()));
    }));
}

void GroupAdmin::setMemberForm(bool busy, const QString& error) {
    if (m_memberFormBusy == busy && m_memberFormError == error) return;
    m_memberFormBusy = busy;
    m_memberFormError = error;
    emit memberFormChanged();
}

void GroupAdmin::settleMemberForm(bool ok, const QString& error) {
    if (!m_memberFormBusy) return;
    setMemberForm(false, ok ? QString() : error);
    if (ok) emit memberFormDone();
}

void GroupAdmin::resetMemberForm() {
    setMemberForm(false, QString());
}

void GroupAdmin::submitMemberForm(const QString& addToGroupId, const QString& name, const QStringList& memberIds) {
    if (m_memberFormBusy) return;
    setMemberForm(true, QString());
    if (addToGroupId.isEmpty()) createGroup(name, memberIds);
    else addMembersToGroup(addToGroupId, memberIds);
}

void GroupAdmin::finishCreate(bool ok, const QString& message) {
    m_createPending = false;
    emit groupCreateFinished(ok, message);
}

void GroupAdmin::failCreate(const QString& error, int code) {
    finishCreate(false, t("Không tạo được nhóm: ", "Couldn't create the group: ") + err(error, code));
}

void GroupAdmin::createGroup(const QString& name, const QStringList& members) {
    if (members.size() < 2) {
        emit groupCreateFinished(false, t("Nhóm cần ít nhất 3 thành viên (gồm cả bạn).", "A group needs at least 3 members including you."));
        return;
    }
    ZaloSession* s = session();
    if (!s) {
        failCreate(QStringLiteral("not_logged_in"), -1);
        return;
    }
    m_createPending = true;
    s->createGroup(name, members, whileCurrent([this, name](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!ok) {
            failCreate(e, code);
            return;
        }
        const QString groupId = jsonIdText(data.toObject().value("groupId"));
        finishCreate(true, t("Đã tạo nhóm.", "Group created."));
        if (!groupId.isEmpty()) emit groupCreated(groupId, name);
    }));
}

void GroupAdmin::changeGroupName(const QString& groupId, const QString& newName) {
    const QString name = newName.trimmed();
    if (groupId.isEmpty() || name.isEmpty()) return;
    ZaloSession* s = session();
    if (!s) {
        failNotice("Không đổi được tên nhóm: ", "Failed to rename group: ", QStringLiteral("not_logged_in"));
        return;
    }
    s->changeGroupName(groupId, name, whileCurrent([this, groupId, name](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            failNotice("Không đổi được tên nhóm: ", "Failed to rename group: ", e, code);
            return;
        }
        emit groupRenamed(groupId, name);
        notice(t("Đã đổi tên nhóm thành công", "Group name updated successfully"));
    }));
}

void GroupAdmin::changeGroupDescription(const QString& groupId, const QString& desc) {
    if (groupId.isEmpty()) return;
    const QString clean = desc.trimmed();
    ZaloSession* s = session();
    if (!s) {
        failNotice("Không đổi được mô tả nhóm: ", "Failed to change the group description: ", QStringLiteral("not_logged_in"));
        return;
    }
    const QString name = m_hooks.groupName ? m_hooks.groupName(groupId) : QString();
    s->updateGroupInfo(groupId, name, clean, whileCurrent([this, groupId, clean](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            failNotice("Không đổi được mô tả nhóm: ", "Failed to change the group description: ", e, code);
            return;
        }
        emit groupDescribed(groupId, clean);
        notice(t("Đã cập nhật mô tả nhóm", "Group description updated"));
    }));
}

void GroupAdmin::changeGroupAvatar(const QString& groupId, const QString& fileUrlOrPath) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) {
        notice(t("Cần kết nối tới Zalo để đổi ảnh nhóm.", "Connect to Zalo to change the group photo."));
        return;
    }
    notice(t("Đang tải ảnh nhóm lên…", "Uploading the group photo…"));
    const QUrl url(fileUrlOrPath);
    const QString path = url.isLocalFile() ? url.toLocalFile() : fileUrlOrPath;
    s->uploadGroupAvatar(groupId, path, whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            failNotice("Không đổi được ảnh nhóm: ", "Couldn't change the group photo: ", e, code);
            return;
        }
        emit groupInfoStale(groupId);
        notice(t("Đã đổi ảnh nhóm.", "Group photo changed."));
    }));
}

void GroupAdmin::finishAdd(bool ok, const QString& message) {
    m_addPending = false;
    emit groupMembersAddFinished(ok, message);
}

void GroupAdmin::failAdd(const QString& error, int code) {
    finishAdd(false, t("Thêm thành viên thất bại: ", "Failed to add members: ") + err(error, code));
}

void GroupAdmin::addMembersToGroup(const QString& groupId, const QStringList& memberIds) {
    if (groupId.isEmpty() || memberIds.isEmpty()) return;
    ZaloSession* s = session();
    if (!s) {
        finishAdd(false, t("Bạn cần đăng nhập trước.", "Please sign in first."));
        return;
    }
    m_addPending = true;
    s->addUserToGroup(groupId, memberIds,
        whileCurrent([this, groupId, count = memberIds.size()](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                failAdd(e, code);
                return;
            }
            emit groupInfoStale(groupId);
            finishAdd(true, t("Đã thêm %1 thành viên vào nhóm", "Added %1 member(s) to the group").arg(count));
        }));
}

void GroupAdmin::removeMemberFromGroup(const QString& groupId, const QString& memberId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty() || memberId.isEmpty()) return;
    s->removeUserFromGroup(groupId, memberId, whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& e, int code) {
        if (!ok) {
            failNotice("Xóa thành viên thất bại: ", "Failed to remove member: ", e, code);
            return;
        }
        emit groupInfoStale(groupId);
        notice(t("Đã xóa thành viên khỏi nhóm", "Member removed from group"));
    }));
}

void GroupAdmin::leaveGroup(const QString& groupId, bool silent, bool deleteChat) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->leaveGroup(groupId, silent, whileCurrent([this, groupId, deleteChat](bool ok, const QJsonValue& data, const QString& e, int code) {
        if (!ok) {
            failNotice("Rời nhóm thất bại: ", "Failed to leave group: ", e, code);
            return;
        }
        const bool deletes = deleteChat && data.toObject().value("memberError").toArray().isEmpty();
        if (!deletes) notice(t("Đã rời nhóm thành công", "Left group successfully"));
        emit groupLeft(groupId, deletes);
    }));
}

void GroupAdmin::leaveGroupWithOwner(const QString& groupId, const QString& newOwnerId, bool silent, bool deleteChat) {
    if (newOwnerId.trimmed().isEmpty()) {
        leaveGroup(groupId, silent, deleteChat);
        return;
    }
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->changeGroupOwner(groupId, newOwnerId,
        whileCurrent([this, groupId, newOwnerId, silent, deleteChat](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                failNotice("Không chuyển được quyền trưởng nhóm: ", "Could not transfer ownership: ", e, code);
                return;
            }
            emit groupOwnerChanged(groupId, newOwnerId);
            leaveGroup(groupId, silent, deleteChat);
        }));
}

void GroupAdmin::setGroupDeputy(const QString& groupId, const QString& memberId, bool add) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty() || memberId.isEmpty()) return;
    s->setGroupDeputy(groupId, memberId, add,
        whileCurrent([this, groupId, memberId, add](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                notice((add ? t("Không thêm được phó nhóm: ", "Could not add deputy: ")
                            : t("Không gỡ được phó nhóm: ", "Could not remove deputy: ")) + err(e, code));
                return;
            }
            emit groupDeputyChanged(groupId, memberId, add);
            notice(add ? t("Đã thêm phó nhóm", "Deputy added") : t("Đã gỡ quyền phó nhóm", "Deputy removed"));
        }));
}

void GroupAdmin::transferGroupOwner(const QString& groupId, const QString& memberId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty() || memberId.isEmpty()) return;
    s->changeGroupOwner(groupId, memberId,
        whileCurrent([this, groupId, memberId](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                failNotice("Không chuyển được quyền trưởng nhóm: ", "Could not transfer ownership: ", e, code);
                return;
            }
            emit groupOwnerChanged(groupId, memberId);
            emit groupInfoStale(groupId);
            notice(t("Đã chuyển quyền trưởng nhóm", "Ownership transferred"));
        }));
}

void GroupAdmin::upgradeGroupToCommunity(const QString& groupId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->upgradeGroupToCommunity(groupId,
        whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                failNotice("Không thể nâng cấp lên Cộng đồng: ", "Could not upgrade to Community: ", e, code);
                return;
            }
            emit groupInfoStale(groupId);
            notice(t("Đã nâng cấp nhóm lên Cộng đồng", "Group upgraded to Community"));
        }));
}

void GroupAdmin::disperseGroup(const QString& groupId) {
    ZaloSession* s = session();
    if (!s || groupId.isEmpty()) return;
    s->disperseGroup(groupId,
        whileCurrent([this, groupId](bool ok, const QJsonValue&, const QString& e, int code) {
            if (!ok) {
                failNotice("Không giải tán được nhóm: ", "Could not disband the group: ", e, code);
                return;
            }
            emit groupDispersed(groupId);
            notice(t("Đã giải tán nhóm", "Group disbanded"));
        }));
}

}
