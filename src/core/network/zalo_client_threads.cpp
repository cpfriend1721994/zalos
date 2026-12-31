#include "base/epoch_time.h"
#include "call/call_bridge.h"
#include "models/message_splitter.h"
#include "models/rich_composer.h"
#include "network/conversation_actions.h"
#include "network/hidden_chats.h"
#include "network/message_scheduler.h"
#include "network/zalo_api_client.h"
#include "offline/media_archive.h"
#include "platform/app_lock.h"
#include "platform/desktop_notifications.h"
#include "platform/notification_icon.h"
#include "zalo_client_internal.h"
#include "friend_book.h"
#include "friend_requests.h"
#include "app_preferences.h"
#include "base/background_job.h"
#include "bank_catalog.h"
#include "read_state.h"
#include "base/app_settings.h"
#include "base/json_view.h"
#include "guarded_network_access_manager.h"
#include "base/text_fold.h"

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
        if (m_readState->pointOf(thread) != 0) continue;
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
        if (thread == m_currentConvId || m_readState->isMarkedUnread(thread) || m_hiddenChats->contains(thread)) continue;
        if (!m_conversationModel->contains(thread)) continue;
        if (hint.newest > 0 && m_readState->pointOf(thread) >= hint.newest) continue;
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
        const qulonglong point = m_readState->pointOf(id);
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
        m_readState->advancePoint(id, point);
        if (!m_conversationModel->contains(id)) {
            if (isGroup) continue;
            ensureConversation(id, false);
        }
        if (id == m_currentConvId || m_readState->isMarkedUnread(id)) continue;

        const auto conv = m_conversationModel->conversation(id);
        if (conv.unreadCount == 0) {
            if (m_messageModel->countIncomingAfter(id, point) > 0) sendSeenFor(id, isGroup);
            continue;
        }
        if (m_messageModel->threadSize(id) > 0) {
            applyUnreadCount(id, m_messageModel->countIncomingAfter(id, QString::number(m_readState->pointOf(id))));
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

void ZaloClient::showMessageNotification(const QString& threadId, const QString& title, const QString& body) {
    Platform::DesktopNotifications::Request request;
    const bool hide = m_settings->antiPeeking() || m_appLock->locked();
    request.title = hide || title.isEmpty() ? QStringLiteral("Zalos") : title;
    request.body = hide ? L("Bạn có tin nhắn mới", "You have a new message") : leftWhole(body, 200);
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

void ZaloClient::notifyWhenAway(const QString& key, const QString& text) {
    if (!m_windowViewing && m_settings->notifyNewMessage()) showSystemNotification(key, text);
}

void ZaloClient::showSystemNotification(const QString& key, const QString& text, int timeoutMs) {
    Platform::DesktopNotifications::Request request;
    request.title = QStringLiteral("Zalos");
    request.body = text;
    request.actions = {{QStringLiteral("default"), L("Mở", "Open")}};
    request.timeoutMs = timeoutMs;
    m_notifications->show(key, request);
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
    if (key.startsWith(QLatin1String("keep_in_touch:"))) {
        const QString uid = key.mid(14);
        if (action == QLatin1String("later")) {
            if (!locked) m_friendBook->remindLater(uid);
            m_notifications->close(key);
            return;
        }
        if (uid.isEmpty()) {
            m_contactModel->setCategoryFilter(QStringLiteral("today"));
            setCurrentNavigationTab(QStringLiteral("contacts"));
        } else {
            openConversationWithContact(uid, displayNameOf(uid), avatarOf(uid));
        }
        emit windowActivationRequested(activationToken);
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
    if (key.startsWith(QLatin1String("system:"))) {
        emit windowActivationRequested(activationToken);
        return;
    }
    if (!key.startsWith(QLatin1String("thread:"))) return;
    const QString convId = key.mid(7);
    if (action == QLatin1String("mark-read")) {
        if (locked) return;
        m_conversationActions->markThreadsRead({convId});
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
    local.setMessageType(Models::MessageType::Voice);
    local.text = L("Tin nhắn thoại", "Voice message");
    local.setHref(QUrl::fromLocalFile(filePath).toString());
    local.setExtra(QVariantMap{{"durationMs", durationMs}});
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
    const qint64 ttl = m_conversationActions->conversationAutoDelete(convId);
    m_apiClient->session()->sendVoice(convId, isGroup, filePath, local.cliMsgId,
        [this, convId, localId](bool ok, const QJsonValue&, const QString& error, int code) {
            m_messageModel->setStatus(convId, localId, ok ? QStringLiteral("sent") : QStringLiteral("failed"));
            if (!ok) failNotice("Chưa gửi được tin nhắn thoại: ", "Voice message not sent: ", error, code);
        }, ttl);
}

namespace {

QString draftMentionsGroup(const QString& uid) { return QStringLiteral("draftMentions/") + uid; }

QVariantList cleanDraftMentions(const QString& draft, const QVariantList& mentions) {
    QVariantList out;
    for (const QVariant& v : mentions) {
        const QVariantMap m = v.toMap();
        const QString uid = m.value(QStringLiteral("uid")).toString();
        const int pos = m.value(QStringLiteral("pos"), -1).toInt();
        const int len = m.value(QStringLiteral("len")).toInt();
        if (uid.isEmpty() || pos < 0 || len < 2 || pos > draft.size() - len || draft.at(pos) != QLatin1Char('@')) continue;
        out.append(QVariantMap{{QStringLiteral("uid"), uid}, {QStringLiteral("pos"), pos}, {QStringLiteral("len"), len}});
    }
    return out;
}

QString draftMentionsJson(const QString& draft, const QVariantList& mentions) {
    QJsonArray out;
    for (const QVariant& v : mentions) {
        const QVariantMap m = v.toMap();
        const int pos = m.value(QStringLiteral("pos")).toInt();
        out.append(QJsonObject{{QStringLiteral("uid"), m.value(QStringLiteral("uid")).toString()},
                               {QStringLiteral("pos"), pos},
                               {QStringLiteral("label"), draft.mid(pos, m.value(QStringLiteral("len")).toInt())}});
    }
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QVariantList draftMentionsFromJson(const QString& draft, const QString& json) {
    QVariantList out;
    for (const QJsonValue& v : QJsonDocument::fromJson(json.toUtf8()).array()) {
        const QJsonObject o = v.toObject();
        const int pos = o.value(QStringLiteral("pos")).toInt(-1);
        const QString label = o.value(QStringLiteral("label")).toString();
        if (pos < 0 || label.isEmpty() || draft.mid(pos, label.size()) != label) continue;
        out.append(QVariantMap{{QStringLiteral("uid"), o.value(QStringLiteral("uid")).toString()},
                               {QStringLiteral("pos"), pos}, {QStringLiteral("len"), int(label.size())}});
    }
    return cleanDraftMentions(draft, out);
}

QString draftStylesGroup(const QString& uid) { return QStringLiteral("draftStyles/") + uid; }

QVariantList cleanDraftStyles(const QString& draft, const QVariantList& styles) {
    QVariantList out;
    const int size = int(draft.size());
    for (const QVariant& v : styles) {
        const QVariantMap m = v.toMap();
        const QString st = m.value(QStringLiteral("st")).toString();
        const int start = m.value(QStringLiteral("start"), -1).toInt();
        const int len = qMin(m.value(QStringLiteral("len")).toInt(), size - start);
        if (start < 0 || len <= 0 || !Models::RichComposer::isKnownStyle(st)) continue;
        out.append(QVariantMap{{QStringLiteral("start"), start}, {QStringLiteral("len"), len}, {QStringLiteral("st"), st}});
    }
    return out;
}

QString draftStylesJson(const QString& draft, const QVariantList& styles) {
    const QJsonObject out{{QStringLiteral("size"), int(draft.size())},
                          {QStringLiteral("styles"), QJsonArray::fromVariantList(styles)}};
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QVariantList draftStylesFromJson(const QString& draft, const QString& json) {
    const QJsonObject saved = QJsonDocument::fromJson(json.toUtf8()).object();
    if (saved.value(QStringLiteral("size")).toInt(-1) != draft.size()) return {};
    return cleanDraftStyles(draft, saved.value(QStringLiteral("styles")).toArray().toVariantList());
}

void storeDraftMarks(const QString& group, const QString& convId, const QString& json) {
    AppSettings::Scope settings(group);
    if (json.isEmpty()) settings.remove(convId);
    else settings.setValue(convId, json);
}

}

void ZaloClient::setDraft(const QString& convId, const QString& text) {
    setDraftWithMentions(convId, text, {});
}

void ZaloClient::setDraftWithMentions(const QString& convId, const QString& text, const QVariantList& mentions,
                                      const QVariantList& styles) {
    if (convId.isEmpty()) return;
    if (text.size() > Models::MessageSplitter::kMaxComposerChars) {
        noticeTextTooLong();
        return;
    }
    const QString clean = text.trimmed().isEmpty() || !composerLockReasonFor(convId).isEmpty() ? QString() : text;
    const QVariantList tags = cleanDraftMentions(clean, mentions);
    const QVariantList marks = cleanDraftStyles(clean, styles);
    const bool sameText = m_conversationModel->draft(convId) == clean;
    const bool sameTags = m_draftMentions.value(convId) == tags;
    const bool sameMarks = m_draftStyles.value(convId) == marks;
    if (sameText && ((sameTags && sameMarks) || clean.isEmpty())) return;
    m_conversationModel->setDraft(convId, clean);
    if (tags.isEmpty()) m_draftMentions.remove(convId);
    else m_draftMentions.insert(convId, tags);
    if (marks.isEmpty()) m_draftStyles.remove(convId);
    else m_draftStyles.insert(convId, marks);
    if (m_myUid.isEmpty()) return;
    if (!sameText) {
        AppSettings::Scope settings(QStringLiteral("drafts/") + m_myUid);
        if (clean.isEmpty()) settings.remove(convId);
        else settings.setValue(convId, clean);
    }
    if (!tags.isEmpty() || !sameTags)
        storeDraftMarks(draftMentionsGroup(m_myUid), convId, tags.isEmpty() ? QString() : draftMentionsJson(clean, tags));
    if (!marks.isEmpty() || !sameMarks)
        storeDraftMarks(draftStylesGroup(m_myUid), convId, marks.isEmpty() ? QString() : draftStylesJson(clean, marks));
}

void ZaloClient::saveComposerDraft(const QString& convId, const QString& text) {
    const QVariantList styles = m_composer->plainLength() == text.size() ? m_composer->styles() : QVariantList();
    setDraftWithMentions(convId, text, m_composer->mentionsFor(text), styles);
}

QVariantList ZaloClient::currentMembersOnly(const QString& convId, const QVariantList& mentions) const {
    const GroupRoster roster = m_groupRosters.value(convId);
    const int total = m_groups.value(convId).memberCount;
    if (mentions.isEmpty() || total <= 0 || roster.memberKeys.size() < total) return mentions;
    QVariantList out;
    for (const QVariant& v : mentions) {
        const QString uid = v.toMap().value(QStringLiteral("uid")).toString();
        if (uid == QLatin1String("-1") || roster.hasMember(uid)) out.append(v);
    }
    return out;
}

void ZaloClient::restoreDraftMarks(const QString& convId) {
    m_composer->restoreStyles(m_draftStyles.value(convId));
    m_composer->setMentions(isGroupThread(convId) ? currentMembersOnly(convId, m_draftMentions.value(convId)) : QVariantList());
}

void ZaloClient::dropLockedDraft(const QString& convId) {
    if (!draftFor(convId).isEmpty() && !composerLockReasonFor(convId).isEmpty()) setDraft(convId, QString());
}

QString ZaloClient::draftFor(const QString& convId) const {
    return m_conversationModel->draft(convId);
}

void ZaloClient::loadDrafts() {
    m_conversationModel->clearDrafts();
    m_draftMentions.clear();
    m_draftStyles.clear();
    if (m_myUid.isEmpty()) return;
    AppSettings::Scope settings(QStringLiteral("drafts/") + m_myUid);
    for (const QString& convId : settings.childKeys()) {
        const QString draft = settings.value(convId).toString();
        if (draft.size() > Models::MessageSplitter::kMaxComposerChars) {
            settings.remove(convId);
            continue;
        }
        m_conversationModel->setDraft(convId, draft);
    }
    AppSettings::Scope tagSettings(draftMentionsGroup(m_myUid));
    for (const QString& convId : tagSettings.childKeys()) {
        const QVariantList tags = draftMentionsFromJson(draftFor(convId), tagSettings.value(convId).toString());
        if (tags.isEmpty()) tagSettings.remove(convId);
        else m_draftMentions.insert(convId, tags);
    }
    AppSettings::Scope styleSettings(draftStylesGroup(m_myUid));
    for (const QString& convId : styleSettings.childKeys()) {
        const QVariantList marks = draftStylesFromJson(draftFor(convId), styleSettings.value(convId).toString());
        if (marks.isEmpty()) styleSettings.remove(convId);
        else m_draftStyles.insert(convId, marks);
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
            for (const auto& men : it->mentions()) {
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

QVariantList ZaloClient::scheduledMessages() const {
    return m_scheduler->entriesFor(m_currentConvId);
}

bool ZaloClient::scheduleMessage(const QString& text, qint64 sendAtMs) {
    if (text.trimmed().size() > Models::MessageSplitter::kMaxComposerChars) {
        noticeTextTooLong();
        return false;
    }
    const bool isGroup = currentConversationIsGroup();
    const QJsonArray mentions = isGroup ? composerMentions(currentMembersOnly(m_currentConvId, m_composer->mentionCopyFor(text)), leadingSpaces(text),
                                                           text.trimmed().size())
                                        : QJsonArray();
    QString error;
    if (!m_scheduler->schedule(m_currentConvId, isGroup, text, sendAtMs, &error, mentions)) {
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

}
