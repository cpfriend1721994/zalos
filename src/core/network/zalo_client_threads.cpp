#include "epoch_time.h"
#include "call/call_bridge.h"
#include "models/message_splitter.h"
#include "network/hidden_chats.h"
#include "network/message_scheduler.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/desktop_notifications.h"
#include "platform/notification_icon.h"
#include "zalo_client_internal.h"
#include "friend_requests.h"
#include "app_preferences.h"
#include "background_job.h"
#include "bank_catalog.h"
#include "platform/app_settings.h"
#include "json_view.h"
#include "guarded_network_access_manager.h"
#include "models/text_fold.h"

#include <QPointer>

#include <functional>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
QString threadOfPreloaded(const QJsonObject& msg, bool isGroup, const QString& myUid) {
    const QString uidFrom = idOf(msg.value("uidFrom"));
    if (isGroup) return idOf(msg.value("idTo"));
    return (uidFrom == QLatin1String("0") || uidFrom == myUid) ? idOf(msg.value("idTo")) : uidFrom;
}
}

void ZaloClient::preloadRecentThreads() {
    m_apiClient->session()->fetchLastMessages({}, {}, [this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        ingestPreloadedThreads(data.toObject());
        maybeOfferMobileSync();
    });
}

void ZaloClient::ingestPreloadedThreads(const QJsonObject& response) {
    QJsonObject obj = response;
    if (obj.value("data").isObject()) obj = obj.value("data").toObject();
    QJsonArray users = obj.value("msgs").toArray();
    for (const QJsonValue& v : obj.value("pageMsgs").toArray()) users.append(v);
    const QJsonArray groups = obj.value("groupMsgs").toArray();
    QHash<QString, UnreadHint> hints = unreadHintsOf(users, false);
    const QHash<QString, UnreadHint> groupHints = unreadHintsOf(groups, true);
    for (auto it = groupHints.cbegin(); it != groupHints.cend(); ++it) hints.insert(it.key(), it.value());
    markPreloadPending(users, false, hints);
    markPreloadPending(groups, true, hints);
    handleIncomingMessages(users, false, true);
    handleIncomingMessages(groups, true, true);
    applyReadPoints(obj.value("clearUnreads").toArray());
    applyUnreadHints(hints);
}

void ZaloClient::markPreloadPending(const QJsonArray& msgs, bool isGroup, const QHash<QString, UnreadHint>& hints) {
    for (const QJsonValue& v : msgs) {
        const QJsonObject msg = v.toObject();
        const QString uidFrom = idOf(msg.value("uidFrom"));
        if (uidFrom == QLatin1String("0") || uidFrom == m_myUid) continue;
        const QString thread = threadOfPreloaded(msg, isGroup, m_myUid);
        if (thread.isEmpty() || thread == QLatin1String("0") || hints.value(thread).count > 0) continue;
        if (readPointOf(thread) != 0) continue;
        const QString id = idOf(msg.value("msgId"));
        if (id.isEmpty() || m_recentIds.contains(id)) continue;
        m_preloadPendingIds.insert(id);
    }
}

QHash<QString, ZaloClient::UnreadHint> ZaloClient::unreadHintsOf(const QJsonArray& msgs, bool isGroup) const {
    QHash<QString, UnreadHint> out;
    for (const QJsonValue& v : msgs) {
        const QJsonObject msg = v.toObject();
        const QString thread = threadOfPreloaded(msg, isGroup, m_myUid);
        if (thread.isEmpty() || thread == QLatin1String("0")) continue;
        UnreadHint& hint = out[thread];
        bool numeric = false;
        const qulonglong id = idOf(msg.value("msgId")).toULongLong(&numeric);
        if (numeric) hint.newest = qMax(hint.newest, id);
        const QJsonObject ext = parseNestedJsonObject(msg.value("paramsExt"));
        hint.count = qMax(hint.count, ext.value("countUnread").toVariant().toInt());
    }
    return out;
}

void ZaloClient::applyUnreadHints(const QHash<QString, UnreadHint>& hints) {
    QHash<QString, int> hintCounts;
    QStringList ids;
    for (auto it = hints.cbegin(); it != hints.cend(); ++it) {
        const QString& thread = it.key();
        const UnreadHint& hint = it.value();
        if (thread == m_currentConvId || m_markedUnread.contains(thread) || m_hiddenChats->contains(thread)) continue;
        if (!m_conversationModel->contains(thread)) continue;
        if (hint.newest > 0 && readPointOf(thread) >= hint.newest) continue;
        hintCounts.insert(thread, hint.count);
        ids.append(thread);
    }
    incomingUnreadAsync(ids, [this, hintCounts](QHash<QString, int> counts) {
        for (auto it = hintCounts.cbegin(); it != hintCounts.cend(); ++it) {
            if (!m_conversationModel->contains(it.key())) continue;
            const int target = qMax(it.value(), qMax(0, counts.value(it.key(), 0)));
            if (target <= m_conversationModel->conversation(it.key()).unreadCount) continue;
            m_conversationModel->setUnreadCount(it.key(), target);
            if (m_offlineStore) m_offlineStore->saveConversation(m_conversationModel->conversation(it.key()));
        }
    });
}

void ZaloClient::incomingUnreadAsync(const QStringList& convIds, std::function<void(QHash<QString, int>)> done) {
    QHash<QString, int> counts;
    QStringList storeIds;
    QVector<QPair<QString, qulonglong>> queries;
    for (const QString& id : convIds) {
        const qulonglong point = readPointOf(id);
        if (point == 0) {
            counts.insert(id, 0);
        } else if (m_messageModel->threadSize(id) > 0) {
            counts.insert(id, m_messageModel->countIncomingAfter(id, QString::number(point)));
        } else if (!m_offlineStore) {
            counts.insert(id, 0);
        } else {
            storeIds.append(id);
            queries.append({id, point});
        }
    }
    if (queries.isEmpty()) {
        QMetaObject::invokeMethod(this, [done, counts]() { done(counts); }, Qt::QueuedConnection);
        return;
    }
    const QString path = m_offlineStore->databasePath();
    runInBackground<QVector<int>>(
        this,
        [path, queries]() { return Offline::ZaloOfflineStore::countIncomingAfterAt(path, queries); },
        [counts = std::move(counts), storeIds, done](QVector<int> values) mutable {
            for (int i = 0; i < storeIds.size() && i < values.size(); ++i) counts.insert(storeIds.at(i), values.at(i));
            done(counts);
        });
}

void ZaloClient::applyUnreadCount(const QString& convId, int unread) {
    if (unread < 0 || !m_conversationModel->contains(convId)) return;
    const auto conv = m_conversationModel->conversation(convId);
    if (unread >= conv.unreadCount) return;
    m_conversationModel->setUnreadCount(convId, unread);
    if (unread == 0 && m_notifications) m_notifications->close(QStringLiteral("thread:") + convId);
    if (m_offlineStore) m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
}
void ZaloClient::applyReadPoints(const QJsonArray& clearUnreads) {
    m_conversationModel->beginBatch();
    const auto batch = qScopeGuard([this]() { m_conversationModel->endBatch(); });
    QStringList pending;
    for (const QJsonValue& v : clearUnreads) {
        const QJsonObject e = v.toObject();
        if (e.value("type").toInt() == 2 && e.contains("sct")) continue;
        const QString id = idOf(e.value("idTo"));
        const QString point = idOf(e.value("lastMsgId"));
        if (id.isEmpty() || id == "0" || point.isEmpty() || point == "0") continue;
        const QJsonValue g = e.value("isGroup");
        const bool isGroup = g.toBool() || g.toInt() == 1 || isGroupThread(id);
        advanceReadPoint(id, point);
        if (!m_conversationModel->contains(id)) {
            if (isGroup) continue;
            ensureConversation(id, false);
        }
        if (id == m_currentConvId || m_markedUnread.contains(id)) continue;

        const auto conv = m_conversationModel->conversation(id);
        if (conv.unreadCount == 0) {
            if (m_messageModel->countIncomingAfter(id, point) > 0) sendSeenFor(id, isGroup);
            continue;
        }
        if (m_messageModel->threadSize(id) > 0) {
            applyUnreadCount(id, m_messageModel->countIncomingAfter(id, QString::number(readPointOf(id))));
            continue;
        }
        pending.append(id);
    }
    if (pending.isEmpty()) return;
    incomingUnreadAsync(pending, [this](QHash<QString, int> counts) {
        if (m_offlineStore) m_offlineStore->beginBatch();
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) applyUnreadCount(it.key(), it.value());
        if (m_offlineStore) m_offlineStore->endBatch();
    });
}

qulonglong ZaloClient::readPointOf(const QString& convId) {
    if (!m_readPointsLoaded) {
        m_readPointsLoaded = true;
        if (m_offlineStore) {
            const auto stored = m_offlineStore->loadReadPoints();
            for (auto it = stored.cbegin(); it != stored.cend(); ++it) {
                bool ok = false;
                const qulonglong point = it.value().toULongLong(&ok);
                if (ok && point > 0) m_readPoints.insert(it.key(), qMax(point, m_readPoints.value(it.key())));
            }
        }
    }
    return m_readPoints.value(convId, 0);
}

bool ZaloClient::advanceReadPoint(const QString& convId, const QString& msgId) {
    bool ok = false;
    const qulonglong point = msgId.toULongLong(&ok);
    if (convId.isEmpty() || !ok || point == 0 || point <= readPointOf(convId)) return false;
    m_readPoints.insert(convId, point);
    if (m_offlineStore) m_offlineStore->saveReadPoint(convId, QString::number(point));
    return true;
}

void ZaloClient::resetReadPoints() {
    m_readPoints.clear();
    m_readPointsLoaded = false;
    m_readPointSyncRetries = 0;
    m_readPointSyncInFlight = 0;
    m_readPointSyncPending = false;
    if (m_readPointSyncTimer) m_readPointSyncTimer->stop();
}

void ZaloClient::scheduleReadPointSync(int delayMs) {
    if (!m_readPointSyncTimer || !m_isLoggedIn) return;
    if (m_readPointSyncTimer->isActive() && m_readPointSyncTimer->remainingTime() <= delayMs) return;
    if (!m_readPointSyncTimer->isActive()) m_readPointSyncFirstAsk.start();
    m_readPointSyncTimer->start(delayMs);
}

void ZaloClient::syncReadPoints() {
    if (!m_isLoggedIn) return;
    if (m_readPointSyncInFlight > 0) {
        m_readPointSyncPending = true;
        return;
    }
    QStringList groups;
    QStringList users;
    const QString cloudId = myCloudId();
    for (const auto& c : m_conversationModel->conversations()) {
        if (c.unreadCount <= 0 || c.id.isEmpty() || c.id == QLatin1String("0") || m_markedUnread.contains(c.id)) continue;
        if (c.id == cloudId) continue;
        (c.isGroup || isGroupThread(c.id) ? groups : users).append(c.id);
    }
    if (groups.isEmpty() && users.isEmpty()) return;
    constexpr int kBatch = 50;
    const QString owner = m_myUid;
    const quint64 gen = m_logoutGen;
    for (int i = 0; i * kBatch < qMax(groups.size(), users.size()); ++i) {
        ++m_readPointSyncInFlight;
        m_apiClient->session()->fetchLastSeen(groups.mid(i * kBatch, kBatch), users.mid(i * kBatch, kBatch),
            [this, owner, gen](bool ok, const QJsonValue& data, const QString&, int) {
                if (owner != m_myUid || gen != m_logoutGen || !m_isLoggedIn) return;
                if (m_readPointSyncInFlight > 0) --m_readPointSyncInFlight;
                if (m_readPointSyncInFlight == 0 && m_readPointSyncPending) {
                    m_readPointSyncPending = false;
                    scheduleReadPointSync(0);
                }
                if (!ok) {
                    if (m_readPointSyncRetries < 3) {
                        ++m_readPointSyncRetries;
                        scheduleReadPointSync(30000);
                    }
                    return;
                }
                m_readPointSyncRetries = 0;
                QJsonObject obj = data.toObject();
                if (data.isString()) obj = QJsonDocument::fromJson(data.toString().toUtf8()).object();
                applyReadPoints(ZaloSession::readPointsOf(obj));
            });
    }
}

void ZaloClient::showMessageNotification(const QString& threadId, const QString& title, const QString& body) {
    Platform::DesktopNotifications::Request request;
    const bool hide = m_settings->antiPeeking() || m_appLock->locked();
    request.title = hide || title.isEmpty() ? QStringLiteral("Zalos") : title;
    request.body = hide ? L("Bạn có tin nhắn mới", "You have a new message") : Models::leftWhole(body, 200);
    request.category = QStringLiteral("im.received");
    request.actions = {{QStringLiteral("default"), L("Mở", "Open")},
                       {QStringLiteral("mark-read"), L("Đánh dấu đã đọc", "Mark as read")}};
    request.inlineReply = !m_appLock->locked();
    request.replyPlaceholder = L("Trả lời…", "Reply…");
    const QString avatarUrl = hide ? QString()
        : (isGroupThread(threadId) ? m_groups.value(threadId).avatar : avatarOf(threadId));
    const QString key = QStringLiteral("thread:") + threadId;
    const quint64 gen = m_logoutGen;
    Platform::NotificationIcon::resolveAsync(avatarUrl, this, [this, gen, key, request](const QString& imagePath) mutable {
        if (gen != m_logoutGen || !m_notifications) return;
        request.imagePath = m_settings->antiPeeking() || m_appLock->locked() ? QString() : imagePath;
        m_notifications->show(key, request);
    });
}

void ZaloClient::onNotificationAction(const QString& key, const QString& action, const QString& activationToken) {
    const bool locked = m_appLock && m_appLock->locked();
    if (key == QLatin1String("call")) {
        if (action == QLatin1String("answer") && !locked) m_calls->accept();
        else if (action == QLatin1String("decline")) m_calls->reject();
        if (action != QLatin1String("decline")) emit windowActivationRequested(activationToken);
        return;
    }
    if (key.startsWith(QLatin1String("reaction:"))) {
        const QString rest = key.mid(9);
        const int split = rest.lastIndexOf(QLatin1Char(':'));
        if (split <= 0) return;
        const QString convId = rest.left(split);
        const QString msgId = rest.mid(split + 1);
        if (m_currentNavigationTab != QLatin1String("messages")) setCurrentNavigationTab(QStringLiteral("messages"));
        openConversationById(convId);
        emit windowActivationRequested(activationToken);
        QPointer<ZaloClient> self(this);
        QTimer::singleShot(300, this, [self, convId, msgId]() {
            if (self && self->m_currentConvId == convId) emit self->reactionJumpRequested(msgId);
        });
        return;
    }
    if (key.startsWith(QLatin1String("friend_request:"))) {
        const QString uid = key.mid(15);
        if (action == QLatin1String("accept") && !locked && !uid.isEmpty()) {
            m_friendRequests->accept(uid);
        }
        openFriendRequests();
        emit windowActivationRequested(activationToken);
        return;
    }
    if (!key.startsWith(QLatin1String("thread:"))) return;
    const QString convId = key.mid(7);
    if (action == QLatin1String("mark-read")) {
        if (locked) return;
        markThreadRead(convId);
        m_notifications->close(key);
        return;
    }
    if (m_currentNavigationTab != QLatin1String("messages")) setCurrentNavigationTab(QStringLiteral("messages"));
    openConversationById(convId);
    emit windowActivationRequested(activationToken);
}

void ZaloClient::sendVoiceMessage(const QString& convId, const QString& filePath, int durationMs) {
    if (convId.isEmpty() || filePath.isEmpty()) return;
    const bool isGroup = isGroupThread(convId);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Models::MessageItem local = newLocalOutgoingItem(convId, now);
    local.messageType = QStringLiteral("voice");
    local.text = L("Tin nhắn thoại", "Voice message");
    local.href = QUrl::fromLocalFile(filePath).toString();
    local.extra = QVariantMap{{"durationMs", durationMs}};
    local.senderAvatar = m_userAvatar;
    m_messageModel->mergeMessages(convId, {local});
    m_conversationModel->recordMessage(convId, L("[Tin nhắn thoại]", "[Voice message]"), L("Bạn: ", "You: "), local.ts, false);
    if (m_offlineStore && m_conversationModel->contains(convId)) m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
    if (!m_isLoggedIn) {
        m_messageModel->setStatus(convId, local.id, QStringLiteral("failed"));
        emit notice(L("Đang ngoại tuyến nên chưa gửi được tin nhắn thoại.", "You're offline, so the voice message wasn't sent."));
        return;
    }
    const QString localId = local.id;
    const qint64 ttl = m_autoDeleteTtl.value(convId, 0);
    m_apiClient->session()->sendVoice(convId, isGroup, filePath, local.cliMsgId,
        [this, convId, localId](bool ok, const QJsonValue&, const QString& error, int code) {
            m_messageModel->setStatus(convId, localId, ok ? QStringLiteral("sent") : QStringLiteral("failed"));
            if (!ok) failNotice("Chưa gửi được tin nhắn thoại: ", "Voice message not sent: ", error, code);
        }, ttl);
}

void ZaloClient::setDraft(const QString& convId, const QString& text) {
    if (convId.isEmpty()) return;
    if (text.size() > Models::MessageSplitter::kMaxComposerChars) {
        noticeTextTooLong();
        return;
    }
    const QString clean = text.trimmed().isEmpty() || !composerLockReasonFor(convId).isEmpty() ? QString() : text;
    if (m_conversationModel->draft(convId) == clean) return;
    m_conversationModel->setDraft(convId, clean);
    if (m_myUid.isEmpty()) return;
    Platform::AppSettings::Scope settings(QStringLiteral("drafts/") + m_myUid);
    if (clean.isEmpty()) settings.remove(convId);
    else settings.setValue(convId, clean);
}

void ZaloClient::dropLockedDraft(const QString& convId) {
    if (!draftFor(convId).isEmpty() && !composerLockReasonFor(convId).isEmpty()) setDraft(convId, QString());
}

QString ZaloClient::draftFor(const QString& convId) const {
    return m_conversationModel->draft(convId);
}

void ZaloClient::loadDrafts() {
    m_conversationModel->clearDrafts();
    if (m_myUid.isEmpty()) return;
    Platform::AppSettings::Scope settings(QStringLiteral("drafts/") + m_myUid);
    for (const QString& convId : settings.childKeys()) {
        const QString draft = settings.value(convId).toString();
        if (draft.size() > Models::MessageSplitter::kMaxComposerChars) {
            settings.remove(convId);
            continue;
        }
        m_conversationModel->setDraft(convId, draft);
    }
}

void ZaloClient::selectAdjacentConversation(int delta) {
    const QString id = m_conversationModel->adjacentId(m_currentConvId, delta);
    if (!id.isEmpty() && id != m_currentConvId) openConversationById(id);
}

void ZaloClient::openPinnedConversation(int n) {
    const QStringList pinned = m_conversationModel->pinnedIds();
    if (n >= 1 && n <= pinned.size()) openConversationById(pinned.at(n - 1));
}

void ZaloClient::openConversationById(const QString& id) {
    if (id.isEmpty()) return;
    if (needsHiddenPin(id)) {
        requestHiddenFlow(QStringLiteral("open"), id, false);
        return;
    }
    const auto conv = m_conversationModel->conversation(id);
    const Profile p = m_users.value(id);
    const QString name = !conv.name.isEmpty() ? conv.name : p.name;
    const QString avatar = !conv.avatarUrl.isEmpty() ? conv.avatarUrl : p.avatar;
    selectConversation(id, name, avatar);
}

void ZaloClient::markConversationRead(const QString& convId) {
    if (convId.isEmpty()) return;
    markReadAndDismiss({convId});
}

int ZaloClient::markAllConversationsRead() {
    const QStringList ids = m_conversationModel->visibleUnreadIds();
    markReadAndDismiss(ids);
    return int(ids.size());
}

void ZaloClient::markReadAndDismiss(const QStringList& ids) {
    markThreadsRead(ids);
    for (const QString& id : ids) m_notifications->close(QStringLiteral("thread:") + id);
}

void ZaloClient::consumeMention(const QString& msgId) {
    if (m_currentMentionIds.removeAll(msgId) > 0) emit currentMentionsChanged();
}

void ZaloClient::collectCurrentMentions(const QString& convId, int unreadCount) {
    QStringList ids;
    if (unreadCount > 0 && !m_myUid.isEmpty()) {
        const auto& thread = m_messageModel->threadOf(convId);
        int seen = 0;
        for (auto it = thread.crbegin(); it != thread.crend() && seen < unreadCount; ++it) {
            if (it->isMine) continue;
            ++seen;
            for (const auto& men : it->mentions) {
                if (men.uid == m_myUid || men.uid == QLatin1String("-1")) {
                    ids.prepend(it->id);
                    break;
                }
            }
        }
    }
    if (ids != m_currentMentionIds) {
        m_currentMentionIds = ids;
        emit currentMentionsChanged();
    }
}

void ZaloClient::markThreadRead(const QString& convId) {
    if (convId.isEmpty()) return;
    markThreadsRead({convId});
}

void ZaloClient::markThreadsRead(const QStringList& ids) {
    if (ids.isEmpty()) return;
    const bool readable = m_offlineStore && m_offlineStore->isDatabaseOpen();
    QVector<QPair<QString, qint64>> cold;
    {
        m_conversationModel->beginBatch();
        const bool stored = m_offlineStore && m_offlineStore->beginBatch();
        const auto batch = qScopeGuard([this, stored]() {
            if (stored) m_offlineStore->endBatch();
            m_conversationModel->endBatch();
        });
        for (const QString& convId : ids) {
            if (convId.isEmpty()) continue;
            qulonglong newest = 0;
            for (const auto& m : m_messageModel->threadOf(convId)) {
                bool ok = false;
                const qulonglong id = m.id.toULongLong(&ok);
                if (ok && id > newest) newest = id;
            }
            if (newest > 0) advanceReadPoint(convId, QString::number(newest));
            const bool loaded = convId == m_currentConvId
                                || (m_cacheMerged.contains(convId) && !m_cacheMergeWaiters.contains(convId));
            if (readable && !loaded) cold.append({convId, m_conversationModel->lastTsOf(convId)});
            m_conversationModel->clearUnread(convId);
            if (m_offlineStore) m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
            if (m_markedUnread.contains(convId)) toggleUnreadMark(convId);
            sendSeenFor(convId, isGroupThread(convId));
        }
    }
    if (!cold.isEmpty()) readColdThreadTails(cold);
}

void ZaloClient::readColdThreadTails(const QVector<QPair<QString, qint64>>& queries) {
    const int limit = m_isLoggedIn && !m_settings->blockSeen() ? kSeenBatchRows : 0;
    const QString path = m_offlineStore->databasePath();
    const QString owner = m_myUid;
    const quint64 gen = m_logoutGen;
    using Tails = QVector<Offline::ZaloOfflineStore::ReadTail>;
    runInBackground<Tails>(
        this,
        [path, queries, limit]() { return Offline::ZaloOfflineStore::readTailsAt(path, queries, limit); },
        [this, owner, gen](const Tails& tails) {
            if (gen != m_logoutGen || owner != m_myUid) return;
            const bool stored = m_offlineStore && m_offlineStore->beginBatch();
            for (const auto& tail : tails) {
                if (tail.newest > 0) advanceReadPoint(tail.convId, QString::number(tail.newest));
            }
            if (stored) m_offlineStore->endBatch();
            for (const auto& tail : tails) {
                sendSeenRows(tail.convId, isGroupThread(tail.convId), tail.incoming, tail.raws);
            }
        });
}

QVariantList ZaloClient::scheduledMessages() const {
    return m_scheduler->entriesFor(m_currentConvId);
}

bool ZaloClient::scheduleMessage(const QString& text, qint64 sendAtMs) {
    if (text.trimmed().size() > Models::MessageSplitter::kMaxComposerChars) {
        noticeTextTooLong();
        return false;
    }
    QString error;
    if (!m_scheduler->schedule(m_currentConvId, currentConversationIsGroup(), text, sendAtMs, &error)) {
        if (error == QLatin1String("past")) emit notice(L("Hãy chọn thời điểm ở tương lai.", "Pick a time in the future."));
        return false;
    }
    emit notice(L("Đã hẹn giờ gửi lúc %1. Zalos cần đang mở để gửi.", "Scheduled for %1. Zalos must be running to send it.")
                    .arg(QDateTime::fromMSecsSinceEpoch(sendAtMs).toString("HH:mm dd/MM")));
    return true;
}

QVariantList ZaloClient::labelMemberCandidates() const {
    QVariantList rows;
    if (!m_conversationModel) return rows;
    const QString cloudId = myCloudId();
    for (const Models::ConversationItem& item : m_conversationModel->conversations()) {
        if (item.id == cloudId || m_conversationModel->isOfficialConversation(item)) continue;
        rows.append(QVariantMap{{QStringLiteral("id"), item.id},
                                {QStringLiteral("name"), item.name},
                                {QStringLiteral("avatar"), item.avatarUrl},
                                {QStringLiteral("isGroup"), item.isGroup},
                                {QStringLiteral("labelId"), item.labelId}});
    }
    return rows;
}

QVariantList ZaloClient::conversationStorageRows() const {
    QVariantList rows;
    if (!m_conversationModel || !m_mediaArchive) return rows;
    for (const Offline::MediaArchive::ConversationUsage& usage : m_mediaArchive->conversationUsage()) {
        if (usage.bytes <= 0 || !m_conversationModel->contains(usage.convId) || isConversationHidden(usage.convId)) continue;
        const Models::ConversationItem item = m_conversationModel->conversation(usage.convId);
        rows.append(QVariantMap{{QStringLiteral("convId"), item.id},
                                {QStringLiteral("convName"), item.name},
                                {QStringLiteral("convAvatar"), item.avatarUrl},
                                {QStringLiteral("convIsGroup"), item.isGroup},
                                {QStringLiteral("usageBytes"), double(usage.bytes)},
                                {QStringLiteral("usageFiles"), usage.files}});
    }
    return rows;
}

void ZaloClient::clearConversationMedia(const QStringList& ids) {
    QStringList targets = ids;
    targets.removeAll(QString());
    targets.removeDuplicates();
    if (!m_mediaArchive || targets.isEmpty()) return;
    m_mediaArchive->removeForConversations(targets);
    emit notice(targets.size() == 1 ? L("Đã dọn dữ liệu đã lưu của hội thoại trên máy này.",
                                    "Cleared this chat's saved data on this computer.")
                                : L("Đã dọn dữ liệu đã lưu của %1 hội thoại trên máy này.",
                                    "Cleared saved data of %1 chats on this computer.").arg(targets.size()));
}

void ZaloClient::markLabelConversationsRead(int labelId) {
    if (!m_conversationModel || labelId <= 0) return;
    QStringList ids;
    for (const Models::ConversationItem& item : m_conversationModel->conversations()) {
        if (item.labelId == labelId && item.unreadCount > 0) ids << item.id;
    }
    markReadAndDismiss(ids);
}

}
