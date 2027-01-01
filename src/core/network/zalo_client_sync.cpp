#include "base/epoch_time.h"
#include "network/conversation_actions.h"
#include "network/group_admin.h"
#include "network/hidden_chats.h"
#include "network/pin_board.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "zalo_client_internal.h"
#include "network/quick_messages.h"
#include "poll_board.h"
#include "reaction_board.h"
#include "bank_catalog.h"
#include "read_state.h"
#include "held_notices.h"
#include "incoming_batch.h"
#include "reminder_board.h"
#include "base/app_settings.h"
#include "base/json_view.h"
#include "guarded_network_access_manager.h"

#include <QPointer>

#include <algorithm>
#include <functional>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

constexpr qint64 kMinuteMs = 60000;

QString reminderKey(const QString& groupId, const QString& reminderId, qint64 minute) {
    return groupId + QLatin1Char('|') + reminderId + QLatin1Char('|') + QString::number(minute);
}

template <typename Entries>
QString reminderKeyNear(const Entries& entries, const QString& groupId, const QString& reminderId, qint64 ts) {
    for (const qint64 shift : {0, -1, 1}) {
        const QString key = reminderKey(groupId, reminderId, ts / kMinuteMs + shift);
        if (entries.contains(key)) return key;
    }
    return {};
}

}

void ZaloClient::resyncAfterReconnect() {
    if (!m_isLoggedIn) return;
    loadAccountData();
    loadAliases();
    loadLabels();
    m_readState->loadMarks();
    preloadRecentThreads();
    if (!m_currentConvId.isEmpty()) {
        m_historyLoaded.remove(m_currentConvId);
        if ((currentConversationIsGroup() || m_currentConvId == myCloudId()) && !m_loadingHistory) {
            fetchInitialConversationHistory(m_currentConvId);
        }
    }
    backfillReceipts();
}

void ZaloClient::backfillReceipts() {
    constexpr int kMaxThreads = 5;
    if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    QStringList threads;
    if (!m_currentConvId.isEmpty()) threads.append(m_currentConvId);
    for (const QString& id : std::as_const(m_residentThreads)) {
        if (threads.size() >= kMaxThreads) break;
        if (!threads.contains(id)) threads.append(id);
    }
    for (const QString& convId : std::as_const(threads)) fetchThreadReceipts(convId);
}

void ZaloClient::fetchThreadReceipts(const QString& convId) {
    if (!m_isLoggedIn || !m_apiClient || !m_apiClient->session()) return;
    if (convId == myCloudId() || convId.isEmpty()) return;
    const auto& items = m_messageModel->threadOf(convId);
    const bool hasOwn = std::any_of(items.cbegin(), items.cend(), [](const Models::MessageItem& item) {
        return item.isMine && !item.id.isEmpty() && !item.id.startsWith(QLatin1String("local-"));
    });
    if (!hasOwn) return;
    const bool isGroup = isGroupThread(convId);
    QStringList members;
    if (isGroup) {
        const QStringList roster = m_groupRosters.value(convId).members;
        if (roster.isEmpty()) {
            m_receiptRosters.insert(convId);
            requestGroupRoster(convId);
            return;
        }
        for (const QString& uid : roster) {
            if (!uid.isEmpty() && uid != m_myUid) members.append(uid);
        }
    }
    const quint64 gen = m_logoutGen;
    m_apiClient->session()->fetchMsgStatus(convId, isGroup, members,
        [this, convId, isGroup, gen](bool ok, const QJsonValue& data, const QString&, int) {
            if (!ok || gen != m_logoutGen || !m_isLoggedIn) return;
            const QList<ZaloSession::MsgStatusEntry> entries = ZaloSession::msgStatusEntriesOf(data, m_myUid);
            for (const ZaloSession::MsgStatusEntry& entry : entries) {
                if (!entry.seenMsgId.isEmpty()) handleSeen(convId, entry.seenMsgId, entry.uid, isGroup);
                if (!entry.deliveredMsgId.isEmpty()) handleDeliveredReceipt(convId, entry.deliveredMsgId, isGroup);
            }
        });
}

void ZaloClient::refreshMyCloud() {
    if (!m_isLoggedIn) return;
    const QString cloudId = myCloudId();
    if (cloudId.isEmpty() || m_currentConvId != cloudId || m_loadingHistory) return;
    m_historyLoaded.remove(cloudId);
    fetchInitialConversationHistory(cloudId);
}

QString ZaloClient::systemNoticeId(const QString& threadId, const QString& text, qint64 ts) {
    return QStringLiteral("sys-%1-%2-%3").arg(threadId).arg(ts).arg(qHash(text), 0, 16);
}

void ZaloClient::addSystemNotice(const QString& threadId, bool isGroup, const QString& text, qint64 ts,
                                 const QVariantMap& extra) {
    if (threadId.isEmpty() || text.isEmpty() || isGroupChatDeleted(threadId)) return;
    if (ts < kMinPlausibleEpochMs) ts = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem notice;
    notice.id = systemNoticeId(threadId, text, ts);
    notice.setMessageType(Models::MessageType::System);
    notice.senderId = QStringLiteral("system");
    notice.text = text;
    notice.setExtra(extra);
    notice.ts = ts;
    notice.timeStr = QDateTime::fromMSecsSinceEpoch(ts).toString("HH:mm");
    if (isThreadResident(threadId) || !cacheUsable()) m_messageModel->mergeMessages(threadId, {notice});
    if (m_offlineStore) m_offlineStore->saveMessage(threadId, notice, {}, isGroup);
    m_conversationModel->recordMessage(threadId, text, QString(), ts, false);
    if (m_offlineStore && m_conversationModel->contains(threadId)) m_offlineStore->saveConversation(m_conversationModel->conversation(threadId));
}

void ZaloClient::handleRemoteDeletes(const QJsonArray& entries, const QString& actor, bool isGroup) {
    const bool ownActor = actor == QLatin1String("0") || (!m_myUid.isEmpty() && actor == m_myUid);
    bool changed = false;
    for (const QJsonValue& v : entries) {
        const QJsonObject e = v.toObject();
        const QString from = idOf(e.value("uidFrom"));
        const QString to = idOf(e.value("uidTo"));
        const QString target = idOf(e.value("globalDelMsgId"));
        const QString thread = isGroup ? to : ((to == m_myUid || to == "0") ? from : to);
        if (thread.isEmpty() || target.isEmpty()) continue;
        const int type = e.value("type").toInt();
        if ((type == 2 || type == 4) && !ownActor) continue;
        changed = true;
        if (type == 2 || type == 4) {
            m_heldNotices->forgetUpTo(thread, target);
            clearThreadUpTo(thread, target);
        } else {
            m_heldNotices->forget(thread, target);
            m_messageModel->removeMessage(thread, target);
            m_rawMessages.remove(target);
            if (m_offlineStore) m_offlineStore->deleteMessage(target);
            if (m_mediaArchive) m_mediaArchive->removeForMessage(thread, target);
        }
    }
    if (changed) {
        revalidateReplyTarget();
        m_reactionBoard->refreshUnread();
    }
}

void ZaloClient::clearThreadUpTo(const QString& threadId, const QString& lastMsgId) {
    m_messageModel->removeMessagesUpTo(threadId, lastMsgId);
    deleteLocalHistoryAsync(threadId, lastMsgId, false, [this, threadId, gen = m_logoutGen](bool ok) {
        const bool cached = cacheUsable();
        if ((!ok && cached) || gen != m_logoutGen) return;
        const auto& shown = m_messageModel->threadOf(threadId);
        const bool keeps = std::any_of(shown.cbegin(), shown.cend(), [](const Models::MessageItem& item) {
            return !item.id.startsWith(QLatin1String("sys-"));
        });
        if (keeps || (cached && !m_offlineStore->dropEmptyConversation(threadId))) return;
        forgetConversation(threadId);
        m_cacheMerged.remove(threadId);
        m_reactionBoard->refreshUnread();
    });
}

void ZaloClient::handleReminderDue(const QString& groupId, const QJsonObject& data, bool replayed) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const ReminderBoard::Due due = ReminderBoard::dueFromJson(data, now);
    if ((due.id.isEmpty() && due.title.isEmpty()) || (due.at == 0 && replayed)) return;
    const qint64 at = due.at > 0 ? due.at : now;
    const QString event = reminderKey(groupId, due.id.isEmpty() ? due.title : due.id, at / kMinuteMs) + QLatin1Char('|')
                          + QString::number(static_cast<int>(due.lead));
    if (m_reminderEvents.contains(event)) return;
    m_reminderEvents.insert(event);

    const QString head = due.lead == ReminderBoard::Lead::HalfHour ? L("Nhắc hẹn - 30 phút nữa", "Reminder - In 30 minutes")
                         : due.lead == ReminderBoard::Lead::Day    ? L("Nhắc hẹn - 1 ngày nữa", "Reminder - In 1 day")
                                                                   : L("Nhắc hẹn", "Reminder");
    const QString text = due.title.isEmpty() ? head : head + QStringLiteral(": \"") + due.title + QLatin1Char('"');
    const bool alert = !replayed || now - at < 2 * kMinuteMs;
    QTimer::singleShot(m_reminderWaitMs, this, [this, gen = m_logoutGen, groupId, id = due.id, text, at, alert]() {
        if (gen == m_logoutGen) postReminderNotice(groupId, id, text, at, alert);
    });
}

void ZaloClient::postReminderNotice(const QString& groupId, const QString& reminderId, const QString& text, qint64 at, bool alert) {
    if (isGroupChatDeleted(groupId) || !reminderKeyNear(m_reminderCards, groupId, reminderId, at).isEmpty()) return;
    Models::MessageItem row;
    row.id = systemNoticeId(groupId, text, at);
    if (m_messageModel->contains(groupId, row.id)) return;
    if (m_offlineStore && !m_offlineStore->savedMessageSenders({row.id}).isEmpty()) return;
    addSystemNotice(groupId, true, text, at, reminderId.isEmpty() ? QVariantMap{} : QVariantMap{{"reminderEventId", reminderId}});
    m_reminderNotices.insert(reminderKey(groupId, reminderId, at / kMinuteMs), row.id);
    if (!alert) return;
    row.setMessageType(Models::MessageType::System);
    row.senderId = QStringLiteral("system");
    row.text = text;
    row.ts = at;
    IncomingBatch batch{.isGroup = true, .isOld = false};
    queueNotice(batch, groupId, row, text);
    announceIncoming(batch);
}

bool ZaloClient::noteReminderCard(const QString& groupId, const Models::MessageItem& item) {
    if (item.type() != Models::MessageType::Ecard) return false;
    const QString reminderId = item.extra().value(QStringLiteral("reminderEventId")).toString();
    if (reminderId.isEmpty()) return false;
    bool alerted = false;
    for (const QString& id : {reminderId, QString()}) {
        m_reminderCards.insert(reminderKey(groupId, id, item.ts / kMinuteMs));
        const QString key = reminderKeyNear(m_reminderNotices, groupId, id, item.ts);
        if (key.isEmpty()) continue;
        const QString noticeId = m_reminderNotices.take(key);
        m_messageModel->removeMessage(groupId, noticeId);
        if (m_offlineStore) m_offlineStore->deleteMessage(noticeId);
        if (m_notifiedMsgIds.value(groupId) != noticeId) continue;
        m_notifiedMsgIds.insert(groupId, item.id);
        alerted = true;
    }
    return alerted;
}

void ZaloClient::handleGroupControl(const QString& act, const QJsonObject& data, bool replayed) {
    const QString gid = idOf(data.value("groupId").isUndefined() ? data.value("group_id") : data.value("groupId"));
    if (gid.isEmpty()) return;
    const QString actor = idOf(data.value("sourceId"));
    const QString actorName = actor == m_myUid ? L("Bạn", "You")
                              : (displayNameOf(actor).isEmpty() ? L("Một thành viên", "A member") : displayNameOf(actor));
    QStringList names;
    QVariantList waveIds;
    QVariantList waveNames;
    bool meAffected = false;
    for (const QJsonValue& v : data.value("updateMembers").toArray()) {
        const QJsonObject m = v.toObject();
        const QString id = idOf(m.value("id"));
        if (id == m_myUid) meAffected = true;
        const QString n = id == m_myUid ? L("bạn", "you") : m.value("dName").toString(displayNameOf(id));
        if (!n.isEmpty()) names << n;
        if (!id.isEmpty() && id != m_myUid && !n.isEmpty()) {
            waveIds << id;
            waveNames << n;
        }
    }
    if (isGroupChatDeleted(gid) && !(act == QLatin1String("join") && meAffected)) return;
    const qint64 ts = data.value("time").toVariant().toLongLong() > 0 ? data.value("time").toVariant().toLongLong()
                                                                        : QDateTime::currentMSecsSinceEpoch();
    const QString who = names.join(", ");

    if (act == "update") {
        const QString name = data.value("groupName").toString();
        const bool nameChanged = !name.isEmpty() && name != m_groups.value(gid).name;
        const bool hasDesc = data.contains("desc") || data.contains("gdesc") || data.contains("description");
        if (hasDesc) {
            QString desc = data.value("gdesc").toString();
            if (desc.isEmpty()) desc = data.value("desc").toString();
            if (desc.isEmpty()) desc = data.value("description").toString();
            const bool known = m_groupDescs.contains(gid);
            if (!known || m_groupDescs.value(gid) != desc) {
                m_groupDescs.insert(gid, desc);
                emit groupDescriptionChanged(gid);
                if (known)
                    addSystemNotice(gid, true, L("%1 đã cập nhật mô tả nhóm", "%1 updated the group description").arg(actorName), ts);
            }
        } else {
            m_pendingDescActors.insert(gid, actorName);
            loadGroupInfo({gid});
        }
        if (nameChanged) {
            m_groups[gid].name = name;
            applyProfileToConversation(gid);
            addSystemNotice(gid, true, L("%1 đã đổi tên nhóm thành \"%2\"", "%1 renamed the group to \"%2\"").arg(actorName, name), ts);
        }
    } else if (act == "update_avatar") {
        QString avatar = data.value("avt").toString();
        if (avatar.isEmpty()) avatar = data.value("fullAvt").toString();
        if (!avatar.isEmpty()) {
            m_groups[gid].avatar = avatar;
            if (const QString full = data.value("fullAvt").toString(); !full.isEmpty()) rememberFullAvatar(gid, full, avatar);
            applyProfileToConversation(gid);
        } else {
            loadGroupInfo({gid});
        }
        addSystemNotice(gid, true, L("%1 đã đổi ảnh đại diện nhóm", "%1 changed the group photo").arg(actorName), ts);
    } else if (act == "join") {
        if (meAffected) {
            const bool unlocked = m_readOnlyThreads.remove(gid) > 0;
            if (unlocked) saveReadOnlyThreads();
            ensureConversation(gid, true);
            if (unlocked && gid == m_currentConvId) emit composerStateChanged();
        }
        loadGroupInfo({gid});
        if (m_groupAdmin->pendingCountFor(gid) > 0) m_groupAdmin->refreshPendingCount(gid);
        const QVariantMap waveExtra = meAffected || waveIds.isEmpty()
                                          ? QVariantMap{}
                                          : QVariantMap{{"waveIds", waveIds}, {"waveNames", waveNames}};
        addSystemNotice(gid, true, actor.isEmpty() || names.contains(actorName)
                                       ? L("%1 đã tham gia nhóm", "%1 joined the group").arg(who)
                                       : L("%1 đã thêm %2 vào nhóm", "%1 added %2").arg(actorName, who), ts, waveExtra);
    } else if (act == "remind_topic") {
        handleReminderDue(gid, data, replayed);
    } else if (act == "join_request") {
        m_groupAdmin->refreshPendingCount(gid);
    } else if (act == "leave" || act == "remove_member" || act == "block_member") {
        if (meAffected) {
            markThreadReadOnly(gid, act == "leave" ? QStringLiteral("left") : QStringLiteral("removed"), ts);
            return;
        }
        loadGroupInfo({gid});
        addSystemNotice(gid, true, act == "leave" ? L("%1 đã rời nhóm", "%1 left the group").arg(who)
                                                  : L("%1 đã xóa %2 khỏi nhóm", "%1 removed %2").arg(actorName, who), ts);
    } else if (act == "add_admin" || act == "remove_admin") {
        if (m_groupRosters.contains(gid)) {
            for (const QJsonValue& v : data.value("updateMembers").toArray()) {
                const QString id = idOf(v.toObject().value("id"));
                if (act == "add_admin") m_groupRosters[gid].admins.insert(id);
                else m_groupRosters[gid].admins.remove(id);
            }
            m_groupMembersCache.remove(gid);
            emit groupMembersChanged(gid);
            if (gid == m_currentConvId) emit composerStateChanged();
        }
        addSystemNotice(gid, true, act == "add_admin"
                                       ? L("%1 đã thêm %2 làm phó nhóm", "%1 made %2 a deputy").arg(actorName, who)
                                       : L("%1 đã xóa quyền phó nhóm của %2", "%1 removed %2 as deputy").arg(actorName, who), ts);
    } else if (act == "update_board" || act == "new_pin_topic") {
        if (const qint64 pollId = groupTopicPollId(data); pollId > 0) m_polls->refresh(pollId, true);
    } else if (act == "disperse" || act == "disband") {
        if (actor != m_myUid) markThreadReadOnly(gid, QStringLiteral("disbanded"), ts);
    } else if (act == "update_ttl") {
        QJsonValue raw = data.value("ttl");
        if (raw.isUndefined()) raw = data.value("data").toObject().value("ttl");
        qint64 ttl = raw.toVariant().toLongLong();
        if (ttl > 0 && ttl < 10000000) ttl *= 1000;
        m_conversationActions->noteAutoDelete(gid, ttl);
        addSystemNotice(gid, true, ttl > 0
                                       ? L("%1 đã đặt thời gian tự xóa cho tin nhắn là %2", "%1 set disappearing messages to %2")
                                             .arg(actorName, ttlText(ttl))
                                       : L("%1 đã tắt tin nhắn tự xóa", "%1 turned off disappearing messages").arg(actorName), ts);
    } else if (act == "change_owner") {
        loadGroupInfo({gid});
        if (!who.isEmpty())
            addSystemNotice(gid, true, L("%1 đã chuyển quyền trưởng nhóm cho %2", "%1 made %2 the group owner")
                                           .arg(actorName, who), ts);
        if (gid == m_currentConvId) emit composerStateChanged();
    } else if (act == "update_setting" || act == "force_sync" || act == "group_type" || act == "new_link"
               || act == "invite_multi" || act == "remove_multi") {
        if (act == "update_setting") {
            const QJsonObject groupSetting = data.value("groupSetting").toObject();
            if (!groupSetting.isEmpty()) {
                m_groupAdmin->rememberSettings(gid, groupSetting);
                if (gid == m_currentConvId) emit composerStateChanged();
            }
        }
        loadGroupInfo({gid});
    }
}

void ZaloClient::markThreadReadOnly(const QString& id, const QString& reason, qint64 ts) {
    if (id.isEmpty() || isGroupChatDeleted(id)) return;
    const QString current = m_readOnlyThreads.value(id);
    const bool disbanded = reason == QLatin1String("disbanded");
    if (!current.isEmpty() && (current == reason || !disbanded)) return;
    m_readOnlyThreads.insert(id, reason);
    saveReadOnlyThreads();
    dropLockedDraft(id);
    addSystemNotice(id, true, disbanded ? L("Trưởng nhóm đã giải tán nhóm", "The owner disbanded the group")
                              : reason == QLatin1String("left")
                                  ? L("Bạn đã rời nhóm", "You left the group")
                                  : L("Bạn đã bị xóa khỏi nhóm", "You were removed from the group"), ts);
    if (id == m_currentConvId) emit composerStateChanged();
}

void ZaloClient::loadReadOnlyThreads() {
    m_readOnlyThreads.clear();
    if (m_myUid.isEmpty()) return;
    AppSettings::Scope settings;
    const QVariantMap map = settings.value(QStringLiteral("readonlyThreads/") + m_myUid).toMap();
    for (auto it = map.cbegin(); it != map.cend(); ++it) m_readOnlyThreads.insert(it.key(), it.value().toString());
    emit composerStateChanged();
}

void ZaloClient::saveReadOnlyThreads() const {
    if (m_myUid.isEmpty()) return;
    QVariantMap map;
    for (auto it = m_readOnlyThreads.cbegin(); it != m_readOnlyThreads.cend(); ++it) map.insert(it.key(), it.value());
    AppSettings::Scope settings;
    settings.setValue(QStringLiteral("readonlyThreads/") + m_myUid, map);
}

void ZaloClient::applyStrangerRank(const QString& id, const QJsonObject& data) {
    StrangerRank r;
    const QString rank = data.value("userRank").toString(data.value("rank_type").toString(data.value("rank").toString()));
    r.rank = rank == QLatin1String("BLACK") ? 2 : (rank == QLatin1String("GRAY") ? 1 : 0);
    const QJsonObject render = data.value("data_render").toObject();
    const QString lang = m_appLanguage == QLatin1String("en") ? QStringLiteral("en") : QStringLiteral("vi");
    r.title = render.value("title").toObject().value(lang).toString();
    r.text = render.value("desc").toObject().value(lang).toString();
    m_strangerRanks.insert(id, r);
    if (id == m_currentConvId) emit composerStateChanged();
}

void ZaloClient::refreshStrangerRank(const QString& convId) {
    if (!m_isLoggedIn || m_strangerRanks.contains(convId) || !m_conversationModel->isStranger(convId)) return;
    m_strangerRanks.insert(convId, StrangerRank{});
    QPointer<ZaloClient> guard(this);
    m_apiClient->session()->fetchProfileRank(convId, [guard, convId](bool ok, const QJsonValue& data, const QString&, int) {
        if (!guard) return;
        if (!ok) {
            guard->m_strangerRanks.remove(convId);
            return;
        }
        guard->applyStrangerRank(convId, data.toObject());
    });
}

void ZaloClient::syncFriendContext() {
    if (m_conversationModel->setFriendContext(m_friendIds, m_officialIds, m_myUid, m_friendsKnown)) {
        emit currentConversationDetailsChanged();
    }
}

QString ZaloClient::composerLockReason() const {
    return composerLockReasonFor(m_currentConvId);
}

QString ZaloClient::composerLockReasonFor(const QString& convId) const {
    if (convId.isEmpty()) return {};
    if (m_readOnlyThreads.contains(convId)) {
        const QString reason = m_readOnlyThreads.value(convId);
        if (reason == QLatin1String("disbanded")) {
            return L("Trưởng nhóm đã giải tán nhóm", "The owner disbanded the group");
        }
        if (reason == QLatin1String("left") || isGroupChatDeleted(convId)) return L("Bạn đã rời nhóm", "You left the group");
        return L("Bạn đã bị xóa khỏi nhóm", "You were removed from the group");
    }
    if (!isGroupThread(convId)) return {};
    if (m_groupAdmin->settingsOf(convId).value("lockSendMsg").toVariant().toInt() != 1) return {};
    const auto roster = m_groupRosters.constFind(convId);
    if (roster == m_groupRosters.cend() || roster->memberKeys.isEmpty() || roster->isManagedBy(m_myUid)) return {};
    return L("Nhóm không cho phép thành viên gửi tin nhắn", "Only admins can send messages in this group");
}

QString ZaloClient::ttlText(qint64 ttlMs) const {
    const qint64 hours = ttlMs / 3600000;
    if (hours >= 24 && hours % 24 == 0) return L("%1 ngày", "%1 day(s)").arg(hours / 24);
    if (hours >= 1) return L("%1 giờ", "%1 hour(s)").arg(hours);
    return L("%1 phút", "%1 minute(s)").arg(qMax<qint64>(1, ttlMs / 60000));
}

void ZaloClient::handleSyncControl(const QString& actType, const QString& act, const QJsonValue& data, bool replayed) {
    const QJsonObject obj = data.toObject();
    if (actType == "hidden_chat") {
        auto threadOf = [](const QJsonValue& v) {
            QString id = idOf(v.toObject().value("thread_id"));
            if (id.size() > 1 && (id.startsWith('g') || id.startsWith('u')) && id.at(1).isDigit()) id.remove(0, 1);
            return id;
        };
        if (act == "add_remove") {
            QSet<QString> next = m_hiddenChats->threads();
            for (const QJsonValue& v : obj.value("add_items").toArray()) {
                const QString id = threadOf(v);
                if (!id.isEmpty()) next.insert(id);
            }
            for (const QJsonValue& v : obj.value("del_items").toArray()) next.remove(threadOf(v));
            m_hiddenChats->setThreads(next);
        } else if (act == "reset") {
            m_hiddenChats->applyRemoteReset();
        } else if (act == "change_pin") {
            m_hiddenChats->applyRemotePin(obj.value("pin").toString().toLower());
        }
        return;
    }
    if (actType == "group" && act == "update_pin_topic") {
        if (const qint64 pollId = groupTopicPollId(obj); pollId > 0) m_polls->refresh(pollId, true);
    }
    if (m_pinBoard->handleControl(act, data)) return;
    auto scheduleControlRefresh = [this](int flag) {
        m_controlRefreshPending |= flag;
        if (m_controlRefreshTimer && !m_controlRefreshTimer->isActive()) m_controlRefreshTimer->start();
    };
    if (actType == "group") {
        handleGroupControl(act, obj, replayed);
    } else if (actType == "alias") {
        scheduleControlRefresh(RefreshAlias);
    } else if (actType == "profile") {
        if (act == "update") scheduleControlRefresh(RefreshAccount);
        else if (act == "online_status") scheduleControlRefresh(RefreshPresence);
    } else if (actType == "mute") {
        if (replayed) scheduleControlRefresh(RefreshMute);
        else m_conversationActions->applyRemoteMute(act, obj);
    } else if (actType == "pinned_convers") {
        m_conversationActions->applyRemotePins(obj.value("pinIds").toArray(), obj.value("action").toInt() == 1);
    } else if (actType == "label_convers") {
        m_labelDebounce->start();
    } else if (actType == "mark_unread") {
        m_readState->applyRemoteMarks(act == "add", obj);
    } else if (actType == "archived_chat") {
        scheduleControlRefresh(RefreshArchived);
    } else if (actType == "conv_settings") {
        scheduleControlRefresh(RefreshAutoDelete);
    } else if (actType == "my_settings") {
        scheduleControlRefresh(RefreshServerSettings);
    } else if (actType == "quick_message") {
        scheduleControlRefresh(RefreshQuickMessages);
    }
}

}
