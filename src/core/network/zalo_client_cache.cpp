#include "epoch_time.h"
#include "network/label_manager.h"
#include "network/url_policy.h"
#include "offline/data_transfer.h"
#include "offline/media_archive.h"
#include "platform/avatar_image_provider.h"
#include "platform/icon_image_provider.h"
#include "platform/storage_manager.h"
#include "sync/mobile_history_sync.h"
#include "zalo_client_internal.h"
#include "bank_catalog.h"
#include "platform/app_settings.h"
#include "core/platform/memory_tuning.h"
#include "json_view.h"
#include "guarded_network_access_manager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QPointer>
#include <QImage>
#include <QImageReader>
#include <QPixmapCache>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QThreadPool>
#include <QTimer>
#include <QUuid>

#include <functional>
#include <limits>

namespace Zalos::Core::Network {

using namespace Detail;
bool ZaloClient::loadOfflineCache() {
    if (!m_offlineStore || m_cachedUid.isEmpty() || m_offlineStore->ownerUid() != m_cachedUid) return false;
    if (m_myUid.isEmpty()) m_myUid = m_cachedUid;
    if (m_mediaArchive) m_mediaArchive->bindAccount(m_cachedUid);
    if (m_dataTransfer) m_dataTransfer->refreshEstimateAsync();
    loadDrafts();
    hydrateProfilesFromStore();
    const bool hasConversations = hydrateConversations();
    migrateCachedParses();
    return hasConversations;
}

void ZaloClient::hydrateProfilesFromStore() {
    for (const auto& p : m_offlineStore->loadProfiles()) {
        if (p.isGroup) {
            if (!m_groups.contains(p.id)) m_groups[p.id] = {p.name, p.avatar, p.memberCount};
            m_groupIds.insert(p.id);
        } else {
            if (!m_users.contains(p.id)) m_users[p.id] = {p.name, p.avatar, 0};
            if (p.isFriend) {
                m_friendIds.insert(p.id);
                m_friendsKnown = true;
            }
            if (p.isOfficial && !p.isFriend) m_officialIds.insert(p.id);
        }
    }
}

bool ZaloClient::hydrateConversations() {
    const auto convs = m_offlineStore->loadConversations();
    QStringList needPrefix;
    for (const auto& c : convs)
        if (c.isGroup && c.senderPrefix.isEmpty() && !c.lastMessage.isEmpty()) needPrefix.append(c.id);
    const auto latestByConv = m_offlineStore->loadLatestMessages(needPrefix);
    m_conversationModel->beginBatch();
    struct BatchGuard {
        Models::ConversationModel* model;
        ~BatchGuard() { model->endBatch(); }
    } batchGuard{m_conversationModel};
    m_offlineStore->beginBatch();
    for (const auto& c : convs) {
        Models::ConversationItem item = c;
        if (item.name.compare(QLatin1String("Cloud của tôi"), Qt::CaseInsensitive) == 0
            || item.name.compare(QLatin1String("My Cloud"), Qt::CaseInsensitive) == 0
            || item.name.compare(QLatin1String("Truyền File"), Qt::CaseInsensitive) == 0) {
            item.name = L("My Documents", "My Documents");
        }
        item.isOnline = false;
        if (item.isMuted) m_mutedIds.insert(item.id);
        if (item.isGroup) m_groupIds.insert(item.id);
        if (item.isGroup && item.senderPrefix.isEmpty() && !item.lastMessage.isEmpty()) {
            const auto latest = latestByConv.constFind(item.id);
            if (latest != latestByConv.cend()) {
                const auto& last = *latest;
                item.senderPrefix = previewPrefixFor(last, true);
                if (!last.isMine && last.messageType != QLatin1String("system") && !last.senderId.isEmpty()) {
                    m_lastGroupSender.insert(item.id, {last.senderId, item.lastTs});
                    if (item.senderPrefix.isEmpty() && !m_users.contains(last.senderId)) {
                        m_pendingUserLookups.insert(last.senderId);
                        if (m_userLookupTimer) m_userLookupTimer->start();
                    }
                }
                if (!item.senderPrefix.isEmpty()) m_offlineStore->saveConversation(item);
            }
        }
        m_conversationModel->upsertConversation(item);
    }
    m_offlineStore->endBatch();
    if (m_labelManager && !m_labelManager->loaded()) {
        const QString cachedLabels = m_offlineStore->metaValue(QStringLiteral("labels_cache"));
        if (!cachedLabels.isEmpty()) {
            const QJsonDocument doc = QJsonDocument::fromJson(cachedLabels.toUtf8());
            if (doc.isObject()) m_labelManager->applyCached(doc.object());
        }
    }
    rebuildContacts();
    purgeExpiredMessages();
    return !convs.isEmpty();
}

namespace {
bool rawHasRtfContent(const QJsonObject& raw) {
    const QJsonValue content = raw.value(QLatin1String("content"));
    if (content.isObject()) {
        const QJsonObject obj = content.toObject();
        return obj.value(QLatin1String("action")).toString().compare(QLatin1String("rtf"), Qt::CaseInsensitive) == 0
            || obj.contains(QLatin1String("styles"))
            || obj.contains(QLatin1String("textProperties"));
    }
    if (content.isString()) {
        const QString s = content.toString().trimmed();
        if (s.startsWith(QLatin1Char('{'))) {
            return s.contains(QLatin1String("\"rtf\""), Qt::CaseInsensitive)
                || s.contains(QLatin1String("\"styles\""));
        }
    }
    return false;
}
}

void ZaloClient::migrateCachedParses() {
    if (!m_offlineStore) return;
    const QString version = QString::number(kCacheParseVersion);
    if (m_offlineStore->metaValue(QStringLiteral("parse_version")) == version) return;
    const QString migrationName = QStringLiteral("cachedParseMigration");
    if (findChild<QTimer*>(migrationName)) return;
    const QString owner = m_offlineStore->ownerUid();
    const Offline::ZaloOfflineStore::StoredReparseFn parse =
        [this](const QJsonObject& raw, bool isGroup, Models::MessageItem* out) {
            const QString msgType = raw.value("msgType").toString();
            const QJsonValue content = raw.value("content");
            const bool webchatNotice = msgType == QLatin1String("webchat")
                && (content.isObject() || (content.isString() && (content.toString().trimmed().startsWith(QLatin1Char('{'))
                                                                  || isFriendSystemNoticeText(content.toString()))));
            if (!isReparsedOnLoad(msgType) && !webchatNotice && !rawHasRtfContent(raw) && !raw.contains("quote")
                && !raw.contains("mentions") && !raw.contains("textProperties")
                && !raw.contains("propertyExt") && !raw.contains("params")) return false;
            QString thread, preview;
            *out = toMessageItem(raw, isGroup, &thread, &preview);
            return out->messageType != QLatin1String("poll_update");
        };
    struct Cursor {
        qint64 afterRowId{0};
        QSet<QString> touched;
    };
    auto cursor = std::make_shared<Cursor>();
    QTimer* timer = new QTimer(this);
    timer->setObjectName(migrationName);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, timer, owner, parse, cursor, version]() {
        if (!m_offlineStore || m_offlineStore->ownerUid() != owner) {
            timer->deleteLater();
            return;
        }
        const qint64 before = cursor->afterRowId;
        if (m_offlineStore->reparseStoredChunk(parse, cursor->afterRowId, Offline::ZaloOfflineStore::kReparseChunkRows, cursor->touched,
                                               archivedUrl())) {
            timer->start(cursor->afterRowId == before ? 1000 : 0);
            return;
        }
        timer->deleteLater();
        m_conversationModel->beginBatch();
        m_offlineStore->beginBatch();
        const auto batch = qScopeGuard([this]() {
            m_offlineStore->endBatch();
            m_conversationModel->endBatch();
        });
        for (const QString& convId : std::as_const(cursor->touched)) {
            const auto latest = m_offlineStore->loadMessages(convId, nullptr, 1, 0);
            if (!latest.isEmpty()) {
                const QString prefix = previewPrefixFor(latest.first(), isGroupThread(convId));
                m_conversationModel->updateLastMessage(convId, latest.first().text, latest.first().timeStr, prefix, true);
                m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
            }
        }
        m_offlineStore->setMetaValue(QStringLiteral("parse_version"), version);
    });
    timer->start(0);
}

void ZaloClient::purgeExpiredMessages() {
    if (!m_offlineStore) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QSet<QString> touched;
    for (const auto& [convId, msgId] : m_offlineStore->purgeExpired(now)) {
        m_messageModel->removeMessage(convId, msgId);
        m_rawMessages.remove(msgId);
        if (m_mediaArchive) m_mediaArchive->removeForMessage(convId, msgId);
        touched.insert(convId);
    }
    revalidateReplyTarget();
    if (touched.contains(m_currentConvId)) refreshUnreadReactions();
    for (const QString& convId : std::as_const(touched)) {
        const auto latest = m_offlineStore->loadMessages(convId, nullptr, 1, 0);
        const QString prefix = latest.isEmpty() ? QString() : previewPrefixFor(latest.first(), isGroupThread(convId));
        m_conversationModel->updateLastMessage(convId, latest.isEmpty() ? QString() : latest.first().text,
                                               latest.isEmpty() ? QString() : latest.first().timeStr, prefix, true);
        m_offlineStore->saveConversation(m_conversationModel->conversation(convId));
    }
    scheduleExpiry();
}

void ZaloClient::scheduleExpiry() {
    if (!m_offlineStore) return;
    if (!m_expiryTimer) {
        m_expiryTimer = new QTimer(this);
        m_expiryTimer->setSingleShot(true);
        connect(m_expiryTimer, &QTimer::timeout, this, &ZaloClient::purgeExpiredMessages);
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 next = m_offlineStore->nextExpiry(now);
    if (next <= 0) {
        m_expiryTimer->stop();
        return;
    }
    m_expiryTimer->start(int(qBound<qint64>(1000, next - now + 500, 6LL * 60 * 60 * 1000)));
}

QJsonArray ZaloClient::withoutServerCopies(const QJsonArray& messages, bool isGroup, int* dropped) {
    if (!m_offlineStore) return messages;
    QHash<QString, QString> serverIds;
    QJsonArray out;
    QHash<QString, QStringList> pendingByThread;
    for (const QJsonValue& v : messages) {
        const QJsonObject msg = v.toObject();
        if (!Sync::MobileHistorySync::isPhoneLocalId(msg.value("msgId").toString())) continue;
        const QString from = idOf(msg.value("uidFrom"));
        const bool mine = from == QLatin1String("0") || from == m_myUid;
        const QString thread = (isGroup || mine) ? idOf(msg.value("idTo")) : from;
        pendingByThread[thread].append(msg.value("cliMsgId").toVariant().toString());
    }
    QHash<QString, Offline::ZaloOfflineStore::ServerCopyMap> copiesByThread;
    for (auto it = pendingByThread.cbegin(); it != pendingByThread.cend(); ++it)
        copiesByThread.insert(it.key(), m_offlineStore->serverCopiesFor(it.key(), it.value()));
    for (const QJsonValue& v : messages) {
        QJsonObject msg = v.toObject();
        const QString id = msg.value("msgId").toString();
        if (Sync::MobileHistorySync::isPhoneLocalId(id)) {
            const QString from = idOf(msg.value("uidFrom"));
            const bool mine = from == QLatin1String("0") || from == m_myUid;
            const QString thread = (isGroup || mine) ? idOf(msg.value("idTo")) : from;
            const QString cli = msg.value("cliMsgId").toVariant().toString();
            QString serverId;
            for (const auto& cand : copiesByThread.value(thread).value(cli)) {
                if (mine ? cand.mine : (!cand.mine && cand.senderId == from)) {
                    serverId = cand.id;
                    break;
                }
            }
            if (!serverId.isEmpty()) {
                serverIds.insert(id, serverId);
                if (dropped) ++*dropped;
                continue;
            }
        }
        if (jsonStringIs(msg.value("msgType"), QLatin1StringView("chat.undo"))) {
            QJsonObject content = msg.value("content").toObject();
            const QString serverId = serverIds.value(content.value("globalMsgId").toString());
            if (!serverId.isEmpty()) {
                content["globalMsgId"] = serverId;
                msg["content"] = content;
                msg["msgId"] = QStringLiteral("undo:%1").arg(serverId);
                out.append(msg);
                continue;
            }
        }
        out.append(v);
    }
    return out;
}

int ZaloClient::applyCorrectedSenders(const QHash<QString, QString>& senders) {
    if (senders.isEmpty() || !m_offlineStore) return 0;
    const int changed = m_offlineStore->correctMessageSenders(senders);
    for (auto it = senders.cbegin(); it != senders.cend(); ++it) {
        const QString thread = m_messageThread.value(it.key());
        if (thread.isEmpty()) continue;
        const Models::MessageItem shown = m_messageModel->message(thread, it.key());
        if (shown.id.isEmpty() || shown.isMine || shown.senderId == it.value()) continue;
        m_messageModel->setSender(thread, it.key(), it.value());
        auto raw = m_rawMessages.find(it.key());
        if (raw != m_rawMessages.end()) raw->insert(QStringLiteral("uidFrom"), it.value());
    }
    return changed;
}

void ZaloClient::refreshPhoneImportedThreads() {
    const QSet<QString> threads = std::exchange(m_phoneImportedResident, {});
    for (const QString& thread : threads) {
        m_cacheMerged.remove(thread);
        if (thread != m_currentConvId) continue;
        mergeCachedThreadAsync(thread);
        m_messageModel->loadConversation(thread);
    }
}

namespace {

struct CachePage {
    QVector<Models::MessageItem> rows;
    QHash<QString, QJsonObject> raws;
    bool ok{false};
};

CachePage readCachePage(const QString& dbPath, const QString& convId, qint64 beforeTs, int limit) {
    CachePage page;
    const QString connName = QStringLiteral("cache_page_") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(dbPath);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000"));
        if (db.open()) {
            QSqlQuery q(db);
            q.setForwardOnly(true);
            q.prepare(QStringLiteral(
                "SELECT * FROM (SELECT id, sender_name, text, time_str, is_mine, is_e2ee, reaction, "
                "message_type, media_url, ts, sender_id, sender_avatar, status, is_recalled, cli_msg_id, "
                "quote_msg_id, quote_sender, quote_text, raw, href, file_size, rowid AS r, seen_uids "
                "FROM messages WHERE conv_id = :conv_id AND ts <= :before "
                "AND (expire_on = 0 OR expire_on > :now) ORDER BY ts DESC, r DESC LIMIT :limit) "
                "ORDER BY ts ASC, r ASC;"));
            q.bindValue(QStringLiteral(":conv_id"), convId);
            q.bindValue(QStringLiteral(":before"), beforeTs);
            q.bindValue(QStringLiteral(":limit"), limit);
            q.bindValue(QStringLiteral(":now"), QDateTime::currentMSecsSinceEpoch());
            if (q.exec()) {
                page.ok = true;
                page.rows.reserve(limit);
                while (q.next()) {
                    Models::MessageItem item;
                    item.id = q.value(0).toString();
                    item.senderName = q.value(1).toString();
                    item.text = q.value(2).toString();
                    item.timeStr = q.value(3).toString();
                    item.isMine = q.value(4).toInt() == 1;
                    item.isE2EE = q.value(5).toInt() == 1;
                    item.reaction = q.value(6).toString();
                    item.messageType = Models::MessageModel::internMessageType(q.value(7).toString());
                    item.mediaUrl = q.value(8).toString();
                    item.ts = q.value(9).toLongLong();
                    if (item.ts < 946684800000LL) item.timeStr.clear();
                    item.senderId = q.value(10).toString();
                    item.senderAvatar = q.value(11).toString();
                    item.status = Models::MessageModel::internStatus(q.value(12).toString());
                    item.isRecalled = q.value(13).toInt() == 1;
                    item.cliMsgId = q.value(14).toString();
                    item.quoteMsgId = q.value(15).toString();
                    item.quoteSender = q.value(16).toString();
                    item.quoteText = q.value(17).toString();
                    item.href = q.value(19).toString();
                    item.fileSize = q.value(20).toLongLong();
                    const QString seenColumn = q.value(22).toString();
                    if (!seenColumn.isEmpty()) item.seenUids = seenColumn.split(QLatin1Char(','), Qt::SkipEmptyParts);
                    const QJsonObject raw = Offline::ZaloOfflineStore::decodeRaw(q.value(18));
                    if (item.messageType == QLatin1String("image")
                        && Offline::ZaloOfflineStore::isAnimatedImageHref(
                            raw.value(QLatin1String("msgType")).toString(), item.href)) {
                        item.extra.insert(QStringLiteral("animatedUrl"), item.href);
                    }
                    if (!item.isMine) UrlPolicy::sanitizeRemoteReferences(&item.mediaUrl, &item.href, &item.extra);
                    if (!raw.isEmpty()) page.raws.insert(item.id, raw);
                    page.rows.append(std::move(item));
                }
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connName);
    return page;
}

}

bool ZaloClient::claimCacheMerge(const QString& convId) {
    if (!m_offlineStore || convId.isEmpty() || m_cacheMerged.contains(convId)) return false;
    if (m_offlineStore->ownerUid().isEmpty() || m_offlineStore->ownerUid() != (m_myUid.isEmpty() ? m_cachedUid : m_myUid)) {
        return false;
    }
    m_cacheMerged.insert(convId);
    return true;
}

void ZaloClient::applyCachedFirstPage(const QString& convId, QVector<Models::MessageItem> rows,
                                      const QHash<QString, QJsonObject>& raws) {
    if (rows.isEmpty()) {
        m_cacheFloor.remove(convId);
    } else {
        m_cacheFloor.insert(convId, rows.first().ts);
    }
    mergeCacheRows(convId, std::move(rows), raws);
}

void ZaloClient::mergeCachedThread(const QString& convId) {
    if (!claimCacheMerge(convId)) return;
    QHash<QString, QJsonObject> raws;
    QVector<Models::MessageItem> cached = m_offlineStore->loadMessages(convId, &raws, kCachePageRows);
    applyCachedFirstPage(convId, std::move(cached), raws);
}

void ZaloClient::mergeCachedThreadAsync(const QString& convId, std::function<void()> done) {
    if (m_cacheMergeWaiters.contains(convId)) {
        if (done) m_cacheMergeWaiters[convId].append(std::move(done));
        return;
    }
    if (!claimCacheMerge(convId)) {
        if (done) done();
        return;
    }
    const QString dbPath = m_offlineStore->databasePath();
    if (dbPath.isEmpty()) {
        QHash<QString, QJsonObject> raws;
        QVector<Models::MessageItem> cached = m_offlineStore->loadMessages(convId, &raws, kCachePageRows);
        applyCachedFirstPage(convId, std::move(cached), raws);
        if (done) done();
        return;
    }
    const quint64 gen = m_logoutGen;
    const quint64 seq = ++m_cachePagingSeq;
    m_cachePagingInFlight.insert(convId, {gen, seq});
    QVector<std::function<void()>> waiters;
    if (done) waiters.append(std::move(done));
    m_cacheMergeWaiters.insert(convId, std::move(waiters));
    const bool ownsLoading = convId == m_currentConvId && !m_loadingHistory;
    if (ownsLoading) {
        m_loadingHistory = true;
        emit historyLoadingChanged();
    }
    QPointer<ZaloClient> guard(this);
    QThreadPool::globalInstance()->start([guard, this, dbPath, convId, gen, seq, ownsLoading]() {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
        CachePage page = readCachePage(dbPath, convId, std::numeric_limits<qint64>::max(), kCachePageRows);
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(
            app,
            [guard, this, convId, gen, seq, ownsLoading, page = std::move(page)]() mutable {
                if (!guard) return;
                const auto it = m_cachePagingInFlight.constFind(convId);
                const bool latest = it != m_cachePagingInFlight.cend() && it->logoutGen == gen && it->seq == seq;
                if (latest) m_cachePagingInFlight.remove(convId);
                if (latest && gen == m_logoutGen && cacheUsable() && m_cacheMerged.contains(convId)) {
                    applyCachedFirstPage(convId, std::move(page.rows), page.raws);
                }
                if (ownsLoading && gen == m_logoutGen && convId == m_currentConvId && m_loadingHistory) {
                    m_loadingHistory = false;
                    emit historyLoadingChanged();
                }
                if (gen != m_logoutGen) return;
                const QVector<std::function<void()>> waiters = m_cacheMergeWaiters.take(convId);
                for (const auto& waiter : waiters) waiter();
            },
            Qt::QueuedConnection);
    });
}

bool ZaloClient::loadOlderFromCache(const QString& convId) {
    if (!cacheUsable() || !m_cacheMerged.contains(convId)) return false;
    const qint64 floor = qMax(m_cacheFloor.value(convId), m_messageModel->oldestTimestamp(convId));
    if (floor <= 0) return false;
    const QString dbPath = m_offlineStore->databasePath();
    if (dbPath.isEmpty()) return false;
    const auto existing = m_cachePagingInFlight.constFind(convId);
    if (existing != m_cachePagingInFlight.cend() && existing->logoutGen == m_logoutGen) {
        return true;
    }
    const quint64 gen = m_logoutGen;
    const quint64 seq = ++m_cachePagingSeq;
    m_cachePagingInFlight.insert(convId, {gen, seq});
    if (convId == m_currentConvId && !m_loadingHistory) {
        m_loadingHistory = true;
        emit historyLoadingChanged();
    }
    QPointer<ZaloClient> guard(this);
    QThreadPool::globalInstance()->start([guard, this, dbPath, convId, floor, gen, seq]() {
        const Zalos::Core::Platform::ThreadHeapRelease heapRelease;
        CachePage page = readCachePage(dbPath, convId, floor, kCachePageRows + 1);
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(
            app,
            [guard, this, convId, floor, gen, seq, page = std::move(page)]() mutable {
                if (!guard) return;
                const auto it = m_cachePagingInFlight.constFind(convId);
                if (it != m_cachePagingInFlight.cend() && it->logoutGen == gen && it->seq == seq) {
                    m_cachePagingInFlight.remove(convId);
                }
                if (gen != m_logoutGen || !cacheUsable() || !m_cacheMerged.contains(convId)) {
                    if (convId == m_currentConvId && m_loadingHistory) {
                        m_loadingHistory = false;
                        emit historyLoadingChanged();
                    }
                    return;
                }
                const int before = m_messageModel->threadSize(convId);
                bool needMore = false;
                if (page.ok && !page.rows.isEmpty()) {
                    const qint64 next = page.rows.first().ts;
                    const bool stuck = next >= floor || page.rows.size() <= kCachePageRows;
                    const qint64 nextFloor = qMin(floor, next);
                    mergeCacheRows(convId, std::move(page.rows), page.raws);
                    m_cacheFloor.insert(convId, nextFloor);
                    needMore = !stuck && m_messageModel->threadSize(convId) == before;
                } else {
                    m_cacheFloor.insert(convId, floor);
                }
                if (needMore && loadOlderFromCache(convId)) return;
                if (convId == m_currentConvId && m_loadingHistory) {
                    m_loadingHistory = false;
                    emit historyLoadingChanged();
                }
            },
            Qt::QueuedConnection);
    });
    return true;
}

void ZaloClient::refreshReactionSummaries(const QString& convId, const QStringList& ids) {
    if (convId.isEmpty() || ids.isEmpty()) return;
    const bool probe = cacheUsable();
    QStringList unknown;
    for (const QString& id : ids) {
        if (!m_reactions.value(id).isEmpty()) refreshReactionSummary(convId, id);
        else if (probe && !id.isEmpty()) unknown.append(id);
    }
    if (unknown.isEmpty()) return;
    m_reactionProbes[convId].append(unknown);
    if (m_reactionProbeScheduled) return;
    m_reactionProbeScheduled = true;
    QTimer::singleShot(0, this, &ZaloClient::flushReactionProbes);
}

void ZaloClient::flushReactionProbes() {
    m_reactionProbeScheduled = false;
    QHash<QString, QStringList> probes = std::exchange(m_reactionProbes, {});
    if (probes.isEmpty() || !cacheUsable()) return;
    const QString dbPath = m_offlineStore->databasePath();
    if (dbPath.isEmpty()) return;
    const quint64 gen = m_logoutGen;
    QPointer<ZaloClient> guard(this);
    QThreadPool::globalInstance()->start([guard, this, dbPath, gen, probes = std::move(probes)]() {
        QHash<QString, QSet<QString>> reacted;
        const QString connName = QStringLiteral("reaction_probe_") + QUuid::createUuid().toString(QUuid::WithoutBraces);
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
            db.setDatabaseName(dbPath);
            db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=5000"));
            if (db.open()) {
                for (auto it = probes.cbegin(); it != probes.cend(); ++it) {
                    QSet<QString> found = Offline::ZaloOfflineStore::reactedMessageIds(db, it.value());
                    if (!found.isEmpty()) reacted.insert(it.key(), std::move(found));
                }
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(connName);
        if (reacted.isEmpty()) return;
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(
            app,
            [guard, this, gen, reacted = std::move(reacted)]() {
                if (!guard || gen != m_logoutGen || !cacheUsable()) return;
                m_offlineStore->beginBatch();
                for (auto it = reacted.cbegin(); it != reacted.cend(); ++it) {
                    for (const QString& id : it.value()) {
                        if (m_messageModel->contains(it.key(), id)) refreshReactionSummary(it.key(), id);
                    }
                }
                m_offlineStore->endBatch();
                pruneReactionCache();
            },
            Qt::QueuedConnection);
    });
}

void ZaloClient::pruneReactionCache() {
    if (!cacheUsable()) return;
    for (auto it = m_reactions.begin(); it != m_reactions.end();) {
        if (m_currentConvId.isEmpty() || m_messageThread.value(it.key()) != m_currentConvId) {
            it = m_reactions.erase(it);
        } else {
            ++it;
        }
    }
}

QJsonObject ZaloClient::rawMessage(const QString& msgId) const {
    if (msgId.isEmpty()) return {};
    const auto it = m_rawMessages.constFind(msgId);
    if (it != m_rawMessages.constEnd()) return it.value();
    if (!m_messageThread.contains(msgId) || !cacheUsable()) return {};
    return m_offlineStore->rawMessage(msgId);
}

void ZaloClient::mergeCacheRows(const QString& convId, QVector<Models::MessageItem> rows,
                                const QHash<QString, QJsonObject>& raws) {
    for (const auto& row : rows) m_messageThread.insert(row.id, convId);
    if (rows.isEmpty()) return;
    const bool isGroup = isGroupThread(convId);
    for (Models::MessageItem& row : rows) {
        const QJsonObject raw = raws.value(row.id);
        if (!raw.isEmpty() && !row.isRecalled) {
            mergeSeenUids(&row.seenUids, raw.value(QLatin1String("seenUids")).toArray());
            const QString type = raw.value("msgType").toString();
            if (raw.contains("mentions") || raw.contains("quote") || raw.contains("textProperties")
                || raw.contains("propertyExt") || raw.contains("params") || rawHasRtfContent(raw) || isReparsedOnLoad(type)) {
                QString thread, preview;
                Models::MessageItem rebuilt = toMessageItem(raw, isGroup, &thread, &preview);
                if (rebuilt.messageType == QLatin1String("poll_update")) continue;
                rebuilt.id = row.id;
                rebuilt.status = row.status;
                rebuilt.reaction = row.reaction;
                Offline::ZaloOfflineStore::keepArchivedAttachment(row, &rebuilt, archivedUrl());
                mergeSeenUids(&rebuilt.seenUids, row.seenUids);
                row = std::move(rebuilt);
            }
        }
        if (!row.seenUids.isEmpty() && row.isMine && row.status.isEmpty()) row.status = QStringLiteral("seen");
        if (row.messageType == QLatin1String("bankcard")
            && row.extra.value(QStringLiteral("accountHolder")).toString().isEmpty()) {
            const int bin = row.extra.value(QStringLiteral("binBank")).toInt();
            const QString accNum = row.extra.value(QStringLiteral("accountNumber")).toString();
            const QString savedHolder = lookupSavedBankHolder(bin, accNum);
            if (!savedHolder.isEmpty()) {
                row.extra.insert(QStringLiteral("accountHolder"), savedHolder);
                row.extra.insert(QStringLiteral("desc"), savedHolder);
                if (cacheUsable()) {
                    const QJsonObject patchedRaw = embedBankCardInRaw(
                        raws.value(row.id), row.id, row.cliMsgId, convId, row.ts, bin,
                        row.extra.value(QStringLiteral("bankName")).toString(), accNum, savedHolder);
                    m_rawMessages.insert(row.id, patchedRaw);
                    m_offlineStore->saveMessage(convId, row, patchedRaw, isGroup);
                }
            }
        }
    }
    m_messageModel->mergeMessages(convId, rows);
    if (m_offlineStore) m_offlineStore->beginBatch();
    const auto reactionBatch = qScopeGuard([this]() {
        if (m_offlineStore) m_offlineStore->endBatch();
    });
    QStringList ids;
    ids.reserve(rows.size());
    for (const auto& item : rows) {
        ids.append(item.id);
        resolveDeferredContent(convId, item, raws.value(item.id));
    }
    refreshReactionSummaries(convId, ids);
}

void ZaloClient::resolveDeferredContent(const QString& convId, const Models::MessageItem& item, const QJsonObject& raw) {
    if (item.messageType == QLatin1String("sticker") && !item.extra.contains(QStringLiteral("sticker"))) {
        const qint64 stickerId = raw.value(QLatin1String("content")).toObject().value(QLatin1String("id")).toVariant().toLongLong();
        if (stickerId > 0) resolveSticker(convId, item.id, stickerId);
    } else if (item.messageType == QLatin1String("bankcard")
               && (item.extra.value(QStringLiteral("accountNumber")).toString().isEmpty()
                   || item.extra.value(QStringLiteral("accountHolder")).toString().isEmpty())) {
        const QString dataUrl = item.extra.value(QStringLiteral("dataUrl")).toString();
        const QString key = convId + QLatin1Char(':') + item.id;
        if (!dataUrl.isEmpty() && !m_bankCardResolved.contains(key)) {
            resolveZInstantBankCard(convId, item.id, dataUrl);
        }
    }
}

bool ZaloClient::storeOnlyIngest(bool resident, bool cacheUsable, bool phoneImport) {
    return cacheUsable && (!resident || phoneImport);
}

bool ZaloClient::cacheUsable() const {
    if (!m_offlineStore) return false;
    const QString owner = m_offlineStore->ownerUid();
    return !owner.isEmpty() && owner == (m_myUid.isEmpty() ? m_cachedUid : m_myUid);
}

bool ZaloClient::isThreadResident(const QString& convId) const {
    return convId == m_currentConvId || m_cacheMerged.contains(convId) || m_messageModel->threadSize(convId) > 0;
}

void ZaloClient::touchResidentThread(const QString& convId) {
    if (convId.isEmpty()) return;
    m_residentThreads.removeAll(convId);
    m_residentThreads.append(convId);
}

void ZaloClient::evictColdThreads(int maxResident) {
    if (!cacheUsable()) return;
    constexpr int kResidentMessageBudget = 400;
    constexpr int kInactiveThreadWindow = 100;
    constexpr int kMinResidentThreads = 1;
    for (const QString& t : m_residentThreads) {
        if (t != m_currentConvId && !m_messageModel->hasLocalEcho(t)) {
            m_messageModel->trimThreadWindow(t, kInactiveThreadWindow);
        }
    }
    int residentMessages = 0;
    const QStringList& residentThreads = m_residentThreads;
    for (const QString& t : residentThreads) residentMessages += m_messageModel->threadSize(t);
    if (m_residentThreads.size() <= maxResident && residentMessages <= kResidentMessageBudget) return;
    QSet<QString> evicted;
    const auto stillOver = [&]() {
        const int remaining = m_residentThreads.size() - int(evicted.size());
        return remaining > maxResident || (residentMessages > kResidentMessageBudget && remaining > kMinResidentThreads);
    };
    for (int i = 0; i < m_residentThreads.size() && stillOver(); ++i) {
        const QString t = m_residentThreads.at(i);
        if (t == m_currentConvId || m_messageModel->hasLocalEcho(t)) continue;
        evicted.insert(t);
        residentMessages -= m_messageModel->threadSize(t);
    }
    if (evicted.isEmpty()) return;
    for (auto it = m_messageThread.begin(); it != m_messageThread.end();) {
        if (evicted.contains(it.value())) {
            m_rawMessages.remove(it.key());
            m_reactions.remove(it.key());
            m_seenSent.remove(it.key());
            it = m_messageThread.erase(it);
        } else {
            ++it;
        }
    }
    for (const QString& t : evicted) {
        m_messageModel->clearThread(t);
        m_serverSharedMedia.remove(t);
        m_cacheMerged.remove(t);
        m_cacheFloor.remove(t);
        m_residentThreads.removeAll(t);
    }
    releaseFreedMemory();
}

void ZaloClient::requestMemoryTrim() {
    if (m_memoryTrimTimer) m_memoryTrimTimer->start();
}

void ZaloClient::trimMemoryForBackground() {
    if (cacheUsable()) {
        m_rawMessages.clear();
        m_rawMessages.squeeze();
        evictColdThreads(m_currentConvId.isEmpty() ? 0 : 1);
    }
    m_groupMembersCache.clear();
    m_serverSharedMedia.clear();
    m_bankCardFetching.clear();
    if (m_conversationModel) m_conversationModel->trimMemory();
    if (m_messageModel) m_messageModel->clearRichTextCache();
    if (m_offlineStore) m_offlineStore->shrinkMemory();
    Platform::IconImageProvider::clearCaches();
    Platform::AvatarImageProvider::trimTransientCaches();
    QPixmapCache::clear();
    if (m_storage) {
        m_storage->cleanAvatarMemory();
        Platform::StorageManager::cleanTemporaryFiles();
    }
    m_typingUser.clear();
    m_typingUntil.clear();
    if (m_seenSent.size() > 5000) {
        m_seenSent.clear();
        m_seenSent.squeeze();
    }
    releaseFreedMemory();
}

void ZaloClient::setWindowVisible(bool visible) {
    if (m_windowVisible == visible) return;
    m_windowVisible = visible;
    if (!m_presenceTimer) return;
    if (visible && m_isLoggedIn) {
        scheduleReadPointSync(1000);
        refreshPresence();
        if (!m_presenceTimer->isActive()) m_presenceTimer->start();
    } else {
        m_presenceTimer->stop();
    }
}

void ZaloClient::setWindowViewing(bool viewing) {
    if (m_windowViewing == viewing) return;
    m_windowViewing = viewing;
    if (!viewing || !m_isLoggedIn || m_currentConvId.isEmpty()) return;
    if (m_markedUnread.contains(m_currentConvId)) return;
    if (m_conversationModel->conversation(m_currentConvId).unreadCount > 0) markThreadRead(m_currentConvId);
    else sendSeenForCurrent();
    emit conversationStatusChanged();
}

void ZaloClient::rememberMessageId(const QString& msgId) {
    constexpr int kMaxRecentIds = 5000;
    if (msgId.isEmpty() || m_recentIds.contains(msgId)) return;
    m_recentIds.insert(msgId);
    m_recentIdOrder.append(msgId);
    while (m_recentIdOrder.size() > kMaxRecentIds) m_recentIds.remove(m_recentIdOrder.takeFirst());
}

namespace {

void returnFreedHeap() {
    Zalos::Core::Platform::trimProcessHeap();
}

}

void ZaloClient::releaseFreedMemory() {
    if (!m_trimTimer) {
        m_trimTimer = new QTimer(this);
        m_trimTimer->setSingleShot(true);
        m_trimTimer->setInterval(2000);
        connect(m_trimTimer, &QTimer::timeout, this, [this]() {
            if (!m_windowVisible) returnFreedHeap();
        });
    }
    m_trimTimer->start();
}

void ZaloClient::startIdleMemoryTrim() {
    if (m_idleTrimTimer) return;
    m_idleTrimTimer = new QTimer(this);
    m_idleTrimTimer->setInterval(5 * 60 * 1000);
    connect(m_idleTrimTimer, &QTimer::timeout, this, [this]() {
        if (!m_windowVisible) returnFreedHeap();
    });
    m_idleTrimTimer->start();
}

void ZaloClient::persistMessage(const QString& convId, const QString& msgId) {
    if (!m_offlineStore || convId.isEmpty() || msgId.isEmpty()) return;
    const Models::MessageItem item = m_messageModel->message(convId, msgId);
    if (item.id.isEmpty()) return;
    m_offlineStore->saveMessage(convId, item, m_rawMessages.value(msgId), isGroupThread(convId));
    if (m_mediaArchive) m_mediaArchive->enqueueMessage(convId, item);
}

void ZaloClient::persistProfile(const QString& id, bool isGroup) {
    if (!m_offlineStore || id.isEmpty() || m_myUid.isEmpty()) return;
    const Profile p = isGroup ? m_groups.value(id) : m_users.value(id);
    m_offlineStore->saveProfile({id, p.name, p.avatar, isGroup, p.memberCount, !isGroup && m_friendIds.contains(id),
                                 !isGroup && m_officialIds.contains(id)});
}

}
