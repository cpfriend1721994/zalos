#include "conversation_actions.h"

#include "base/background_job.h"
#include "base/json_view.h"
#include "label_manager.h"
#include "message_removal.h"
#include "models/conversation_model.h"
#include "models/message_model.h"
#include "mute_snapshot.h"
#include "offline/offline_store.h"
#include "read_state.h"
#include "views/label_views.h"
#include "zalo_session.h"

#include <QDateTime>
#include <QPointer>
#include <QScopeGuard>
#include <QTimer>

#include <memory>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {

constexpr int kMaxMuteSnapshotAttempts = 3;
constexpr int kMuteUntilMorning = -2;

struct PrefixedThread {
    QString id;
    bool isGroup{false};
};

PrefixedThread prefixedThread(const QJsonValue& value) {
    QString id = idOf(value);
    const bool isGroup = id.startsWith('g');
    if (isGroup || id.startsWith('u')) id.remove(0, 1);
    return {id, isGroup};
}

QString threadIdInItem(const QJsonValue& value) {
    const QJsonObject item = value.toObject();
    for (const char* key : {"id", "conversationId", "threadId"}) {
        const QString id = idOf(item.value(QLatin1String(key)));
        if (!id.isEmpty()) return id;
    }
    return value.toString();
}

qint64 muteDuration(int seconds) {
    if (seconds != kMuteUntilMorning) return seconds;
    const QDateTime now = QDateTime::currentDateTime();
    QDateTime next(now.date(), QTime(8, 0));
    if (now.time().hour() >= 8) next = next.addDays(1);
    return qMax<qint64>(60, now.secsTo(next));
}

}

ConversationActions::ConversationActions(Hooks hooks, Models::ConversationModel* conversations, Models::MessageModel* messages,
                                         Offline::ZaloOfflineStore* store, ReadState* readState, MessageRemoval* removal,
                                         LabelManager* labels, QObject* parent)
    : SessionService(hooks, parent), m_hooks(std::move(hooks)), m_conversations(conversations), m_messages(messages),
      m_store(store), m_readState(readState), m_removal(removal), m_labels(labels),
      m_menuState(new Views::ConversationMenuState(this)), m_bulkState(new Views::ConversationBulkState(this)) {
    connect(m_readState, &ReadState::markChanged, this, &ConversationActions::showUnreadMark);
}

void ConversationActions::reset() {
    dropPendingReplies();
    m_mutedIds.clear();
    m_muteUntil.clear();
    m_archivedThreads.clear();
    m_archiveOpGen.clear();
    m_autoDeleteTtl.clear();
}

void ConversationActions::saveRow(const QString& id) {
    if (m_conversations->contains(id)) m_store->saveConversation(m_conversations->conversation(id));
}

bool ConversationActions::requireOnline() {
    if (session()) return true;
    notice(t("Cần kết nối tới Zalo để thực hiện thao tác này.", "Connect to Zalo to do this."));
    return false;
}

ConversationActions::StepDone ConversationActions::bulkTally(qsizetype total, const QString& vi, const QString& en) {
    struct Tally {
        qsizetype pending{0};
        int failed{0};
        QString error;
        int code{0};
    };
    auto tally = std::make_shared<Tally>();
    tally->pending = total;
    QPointer<ConversationActions> self(this);
    return [self, tally, total, vi, en](bool ok, const QString& error, int code) {
        if (!ok) {
            ++tally->failed;
            tally->error = error;
            tally->code = code;
        }
        if (--tally->pending > 0 || !self || tally->failed == 0) return;
        self->failNotice(vi.arg(tally->failed).arg(total), en.arg(tally->failed).arg(total), tally->error, tally->code);
    };
}

void ConversationActions::showMenuForRow(const QString& convId, bool pinned, bool muted, bool unread, int labelId,
                                         bool revealed) {
    Views::ConversationMenuState::Snapshot snap;
    snap.convId = convId;
    snap.pinned = pinned;
    snap.muted = muted;
    snap.unread = unread;
    snap.marked = m_readState->isMarkedUnread(convId);
    snap.revealed = revealed;
    snap.selectable = true;
    snap.labelId = labelId;
    m_menuState->apply(snap);
}

void ConversationActions::showMenuFor(const QString& convId, bool revealed) {
    const QVariantMap row = m_conversations->menuState(convId);
    Views::ConversationMenuState::Snapshot snap;
    snap.convId = convId;
    snap.pinned = row.value(QStringLiteral("pinned")).toBool();
    snap.muted = row.value(QStringLiteral("muted")).toBool();
    snap.unread = row.value(QStringLiteral("unread")).toBool();
    snap.marked = m_readState->isMarkedUnread(convId);
    snap.revealed = revealed;
    snap.labelId = row.value(QStringLiteral("labelId")).toInt();
    m_menuState->apply(snap);
}

bool ConversationActions::showBulkMenuFor(const QStringList& ids) {
    if (bulkStateOf(ids)->count() > 0) return true;
    notice(t("Hãy chọn ít nhất một hội thoại", "Select at least one conversation"));
    return false;
}

Views::ConversationBulkState* ConversationActions::bulkStateOf(const QStringList& ids) {
    Views::ConversationBulkState::Snapshot snap;
    const QStringList live = selectableConversationIds(ids);
    snap.ids = live;
    snap.count = static_cast<int>(live.size());
    if (snap.count > 0) {
        snap.allPinned = true;
        snap.allMuted = true;
        snap.allArchived = true;
        snap.commonLabelId = m_conversations->conversation(live.constFirst()).labelId;
    }
    for (const QString& id : live) {
        const Models::ConversationItem item = m_conversations->conversation(id);
        snap.allPinned = snap.allPinned && item.isPinned;
        snap.allMuted = snap.allMuted && item.isMuted;
        snap.allArchived = snap.allArchived && m_archivedThreads.contains(id);
        snap.anyUnread = snap.anyUnread || item.unreadCount > 0 || m_readState->isMarkedUnread(id);
        if (item.labelId != snap.commonLabelId) snap.commonLabelId = 0;
    }
    m_bulkState->apply(snap);
    return m_bulkState;
}

QStringList ConversationActions::selectableConversationIds(const QStringList& ids) const {
    QStringList out;
    out.reserve(ids.size());
    const bool revealHidden = m_conversations->hiddenPinReveal();
    for (const QString& id : ids) {
        if (id.isEmpty() || out.contains(id) || !m_conversations->contains(id)) continue;
        if (!revealHidden && m_hooks.isHidden(id)) continue;
        out.append(id);
    }
    return out;
}

void ConversationActions::pinConversation(const QString& id) {
    if (id.isEmpty()) return;
    const bool pinned = !m_conversations->conversation(id).isPinned;
    m_hooks.network()->apiPost("conversation", "/api/pinconvers/updatev2",
        {{"actionType", pinned ? 1 : 2}, {"conversations", QJsonArray{(m_hooks.isGroup(id) ? "g" : "u") + id}}},
        whileCurrent([this, id, pinned](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                notice(t("Không thể cập nhật ghim hội thoại.", "Couldn't update the pinned state."));
                return;
            }
            m_conversations->setPinned(id, pinned);
            saveRow(id);
            emit currentFlagsChanged();
        }));
}

void ConversationActions::pinConversations(const QStringList& ids, bool pin) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_conversations->conversation(id).isPinned != pin) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnline()) return;
    QJsonArray convs;
    for (const QString& id : std::as_const(targets)) convs.append((m_hooks.isGroup(id) ? "g" : "u") + id);
    session()->apiPost("conversation", "/api/pinconvers/updatev2", {{"actionType", pin ? 1 : 2}, {"conversations", convs}},
        whileCurrent([this, targets, pin](bool ok, const QJsonValue&, const QString& error, int code) {
            if (!ok) {
                if (pin) failNotice("Không thể ghim hội thoại: ", "Couldn't pin the conversations: ", error, code);
                else failNotice("Không thể bỏ ghim hội thoại: ", "Couldn't unpin the conversations: ", error, code);
                return;
            }
            m_conversations->beginBatch();
            m_store->beginBatch();
            for (const QString& id : targets) {
                m_conversations->setPinned(id, pin);
                saveRow(id);
            }
            m_store->endBatch();
            m_conversations->endBatch();
            if (targets.contains(m_hooks.currentConversation())) emit currentFlagsChanged();
            const QString n = QString::number(targets.size());
            notice(pin ? t("Đã ghim %1 hội thoại", "Pinned %1 conversations").arg(n)
                       : t("Đã bỏ ghim %1 hội thoại", "Unpinned %1 conversations").arg(n));
        }));
}

void ConversationActions::applyPinnedList(const QJsonArray& prefixedIds) {
    QSet<QString> pinned;
    m_conversations->beginBatch();
    for (const QJsonValue& v : prefixedIds) {
        const PrefixedThread thread = prefixedThread(v);
        if (thread.id.isEmpty()) continue;
        pinned.insert(thread.id);
        m_hooks.ensureConversation(thread.id, thread.isGroup);
        m_conversations->setPinned(thread.id, true);
    }
    QStringList unpinned;
    for (const auto& c : m_conversations->conversations()) {
        if (c.isPinned && !pinned.contains(c.id)) unpinned << c.id;
    }
    for (const QString& id : std::as_const(unpinned)) m_conversations->setPinned(id, false);
    m_conversations->endBatch();
}

void ConversationActions::applyRemotePins(const QJsonArray& prefixedIds, bool pin) {
    m_store->beginBatch();
    for (const QJsonValue& v : prefixedIds) {
        const PrefixedThread thread = prefixedThread(v);
        if (thread.id.isEmpty()) continue;
        if (pin) m_hooks.ensureConversation(thread.id, thread.isGroup);
        m_conversations->setPinned(thread.id, pin);
        saveRow(thread.id);
    }
    emit currentFlagsChanged();
    m_store->endBatch();
}

void ConversationActions::muteConversation(const QString& id) {
    muteConversationFor(id, isThreadMuted(id) ? 0 : -1);
}

void ConversationActions::muteConversationFor(const QString& id, int seconds) {
    if (id.isEmpty()) return;
    setMute(id, seconds, [this](bool ok, const QString& error, int code) {
        if (!ok) failNotice("Không thể thay đổi thông báo của hội thoại: ", "Couldn't change notifications for this chat: ", error, code);
    });
}

void ConversationActions::muteConversationsFor(const QStringList& ids, int seconds) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (seconds != 0 || m_conversations->conversation(id).isMuted) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnline()) return;
    const StepDone done = bulkTally(targets.size(), QStringLiteral("Không thể thay đổi thông báo của %1/%2 hội thoại: "),
                                    QStringLiteral("Couldn't change notifications for %1/%2 chats: "));
    for (const QString& id : std::as_const(targets)) setMute(id, seconds, done);
}

void ConversationActions::setMute(const QString& id, int seconds, StepDone done) {
    const qint64 duration = muteDuration(seconds);
    m_hooks.network()->setMute(id, m_hooks.isGroup(id), duration,
        whileCurrent([this, id, duration, done](bool ok, const QJsonValue&, const QString& error, int code) {
            if (ok) {
                const bool mute = duration != 0;
                ++m_muteSyncEpoch;
                if (mute) {
                    m_mutedIds.insert(id);
                    m_muteUntil.insert(id, duration > 0 ? QDateTime::currentMSecsSinceEpoch() + duration * 1000 : 0);
                } else {
                    m_mutedIds.remove(id);
                    m_muteUntil.remove(id);
                }
                m_conversations->setMuted(id, mute);
                saveRow(id);
                emit currentFlagsChanged();
            }
            done(ok, error, code);
        }));
}

bool ConversationActions::isThreadMuted(const QString& id) {
    if (!m_mutedIds.contains(id)) return false;
    const qint64 until = m_muteUntil.value(id, 0);
    if (until <= 0 || until > QDateTime::currentMSecsSinceEpoch()) return true;
    m_mutedIds.remove(id);
    m_muteUntil.remove(id);
    m_conversations->setMuted(id, false);
    saveRow(id);
    return false;
}

void ConversationActions::requestMuteSnapshot(int attempt) {
    ZaloSession* s = session();
    if (!s) return;
    s->apiGet("profile", "/api/social/profile/getmute", {{"imei", s->imei()}},
              whileCurrent([this, epoch = m_muteSyncEpoch, attempt](bool ok, const QJsonValue& data, const QString&, int) {
        const MuteSnapshot snap = ok ? parseMuteSnapshot(data, QDateTime::currentSecsSinceEpoch()) : MuteSnapshot{};
        if (!snap.valid || epoch != m_muteSyncEpoch) {
            if (attempt + 1 < kMaxMuteSnapshotAttempts) {
                QTimer::singleShot(attempt == 0 ? 2000 : 4000, this,
                                   whileCurrent([this, attempt]() { requestMuteSnapshot(attempt + 1); }));
            }
            return;
        }
        m_conversations->beginBatch();
        for (const QString& id : snap.muted) m_conversations->setMuted(id, true);
        for (const QString& oldId : std::as_const(m_mutedIds)) {
            if (!snap.muted.contains(oldId)) m_conversations->setMuted(oldId, false);
        }
        m_conversations->endBatch();
        m_mutedIds = snap.muted;
        m_muteUntil = snap.until;
        emit currentFlagsChanged();
    }));
}

void ConversationActions::applyRemoteMute(const QString& act, const QJsonObject& data) {
    QString id = normalizeMuteId(idOf(data.value("toId")));
    if (id.isEmpty()) id = muteEntryId(data);
    if (id.isEmpty()) return;
    const qint64 muteMode = jsonInt(data.value("muteMode"));
    const qint64 duration = jsonInt(data.value("duration"));
    ++m_muteSyncEpoch;
    const bool clears = act != "set" || (duration == 0 && muteMode != 2 && muteMode != 3);
    if (clears) {
        m_mutedIds.remove(id);
        m_muteUntil.remove(id);
    } else {
        const MuteWindow window = muteWindowFor(duration, muteMode, jsonInt(data.value("startTime")),
                                                jsonInt(data.value("systemTime")), jsonInt(data.value("currentTime")),
                                                QDateTime::currentSecsSinceEpoch());
        if (!window.muted) return;
        m_mutedIds.insert(id);
        m_muteUntil.insert(id, window.untilMs);
    }
    m_conversations->setMuted(id, !clears);
    saveRow(id);
    if (id == m_hooks.currentConversation()) emit currentFlagsChanged();
}

void ConversationActions::archiveConversation(const QString& id, bool archive) {
    if (id.isEmpty()) return;
    setArchived(id, archive, [this](bool ok, const QString& error, int code) {
        if (!ok) failNotice("Không thể lưu trữ hội thoại: ", "Couldn't archive the conversation: ", error, code);
    });
}

void ConversationActions::archiveConversations(const QStringList& ids, bool archive) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_archivedThreads.contains(id) != archive) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnline()) return;
    const StepDone done = bulkTally(targets.size(), QStringLiteral("Không thể chuyển %1/%2 hội thoại: "),
                                    QStringLiteral("Couldn't move %1/%2 conversations: "));
    for (const QString& id : std::as_const(targets)) setArchived(id, archive, done);
}

void ConversationActions::setArchived(const QString& id, bool archive, StepDone done) {
    if (m_archivedThreads.contains(id) == archive) {
        done(true, QString(), 0);
        return;
    }
    const auto show = [this, id](bool archived) {
        if (archived) m_archivedThreads.insert(id);
        else m_archivedThreads.remove(id);
        m_conversations->setArchivedThreads(m_archivedThreads);
        emit flagsChanged();
    };
    const quint64 opGen = ++m_archiveOpGen[id];
    show(archive);
    m_hooks.network()->setArchivedChat(id, m_hooks.isGroup(id), archive,
        whileCurrent([this, id, archive, opGen, show, done](bool ok, const QJsonValue&, const QString& error, int code) {
            if (ok || m_archiveOpGen.value(id) != opGen) {
                done(true, QString(), 0);
                return;
            }
            show(!archive);
            done(false, error, code);
        }));
}

void ConversationActions::loadArchivedChats() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchArchivedChats(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        m_archivedThreads.clear();
        for (const QJsonValue& v : data.toObject().value("items").toArray()) {
            const QString id = threadIdInItem(v);
            if (!id.isEmpty()) m_archivedThreads.insert(id);
        }
        m_conversations->setArchivedThreads(m_archivedThreads);
        emit flagsChanged();
    }));
}

void ConversationActions::setConversationAutoDelete(const QString& id, qint64 ttl) {
    if (id.isEmpty()) return;
    m_hooks.network()->setAutoDeleteChat(id, m_hooks.isGroup(id), ttl,
        whileCurrent([this, id, ttl](bool ok, const QJsonValue&, const QString& error, int code) {
            if (ok) noteAutoDelete(id, ttl);
            else failNotice("Không thể đặt tin tự xóa: ", "Couldn't set disappearing messages: ", error, code);
        }));
}

void ConversationActions::noteAutoDelete(const QString& id, qint64 ttl) {
    if (ttl > 0) m_autoDeleteTtl.insert(id, ttl);
    else m_autoDeleteTtl.remove(id);
    emit flagsChanged();
}

void ConversationActions::loadAutoDeleteSettings() {
    ZaloSession* s = session();
    if (!s) return;
    s->fetchAutoDeleteChats(whileCurrent([this](bool ok, const QJsonValue& data, const QString&, int) {
        if (!ok) return;
        m_autoDeleteTtl.clear();
        for (const QJsonValue& v : data.toObject().value("convers").toArray()) {
            const QJsonObject o = v.toObject();
            const QString id = idOf(o.value("destId"));
            const qint64 ttl = o.value("ttl").toVariant().toLongLong();
            if (!id.isEmpty() && ttl > 0) m_autoDeleteTtl.insert(id, ttl);
        }
        emit flagsChanged();
    }));
}

void ConversationActions::showUnreadMark(const QString& id, bool unread) {
    if (!m_conversations->contains(id)) return;
    if (!unread) m_conversations->clearUnread(id);
    else if (m_conversations->conversation(id).unreadCount == 0) m_conversations->setUnreadCount(id, 1);
    saveRow(id);
}

void ConversationActions::markConversationRead(const QString& id) {
    if (!id.isEmpty()) markReadAndDismiss({id});
}

void ConversationActions::markConversationsRead(const QStringList& ids) {
    QStringList marked;
    QStringList unread;
    for (const QString& id : selectableConversationIds(ids)) {
        if (m_readState->isMarkedUnread(id)) marked.append(id);
        else if (m_conversations->conversation(id).unreadCount > 0) unread.append(id);
    }
    markReadAndDismiss(unread);
    if (marked.isEmpty() || !requireOnline()) return;
    const StepDone done = bulkTally(marked.size(), QStringLiteral("Không thể đánh dấu đã đọc %1/%2 hội thoại: "),
                                    QStringLiteral("Couldn't mark %1/%2 conversations as read: "));
    for (const QString& id : std::as_const(marked)) m_readState->setMark(id, false, done);
}

void ConversationActions::markConversationsUnread(const QStringList& ids) {
    QStringList targets;
    for (const QString& id : selectableConversationIds(ids)) {
        if (!m_readState->isMarkedUnread(id) && m_conversations->conversation(id).unreadCount == 0) targets.append(id);
    }
    if (targets.isEmpty() || !requireOnline()) return;
    const StepDone done = bulkTally(targets.size(), QStringLiteral("Không thể đánh dấu chưa đọc %1/%2 hội thoại: "),
                                    QStringLiteral("Couldn't mark %1/%2 conversations as unread: "));
    for (const QString& id : std::as_const(targets)) m_readState->setMark(id, true, done);
}

void ConversationActions::markLabelConversationsRead(int labelId) {
    if (labelId <= 0) return;
    QStringList ids;
    for (const Models::ConversationItem& item : m_conversations->conversations()) {
        if (item.labelId == labelId && item.unreadCount > 0) ids << item.id;
    }
    markReadAndDismiss(ids);
}

int ConversationActions::markAllConversationsRead() {
    const QStringList ids = m_conversations->visibleUnreadIds();
    markReadAndDismiss(ids);
    return int(ids.size());
}

void ConversationActions::markReadAndDismiss(const QStringList& ids) {
    markThreadsRead(ids);
    for (const QString& id : ids) m_hooks.closeNotification(id);
}

void ConversationActions::markThreadsRead(const QStringList& ids) {
    if (ids.isEmpty()) return;
    const bool readable = m_store->isDatabaseOpen();
    QVector<QPair<QString, qint64>> cold;
    {
        m_conversations->beginBatch();
        const bool stored = m_store->beginBatch();
        const auto batch = qScopeGuard([this, stored]() {
            if (stored) m_store->endBatch();
            m_conversations->endBatch();
        });
        for (const QString& convId : ids) {
            if (convId.isEmpty()) continue;
            qulonglong newest = 0;
            for (const auto& m : m_messages->threadOf(convId)) {
                bool ok = false;
                const qulonglong id = m.id.toULongLong(&ok);
                if (ok && id > newest) newest = id;
            }
            if (newest > 0) m_readState->advancePoint(convId, QString::number(newest));
            if (readable && !m_hooks.historyLoaded(convId)) cold.append({convId, m_conversations->lastTsOf(convId)});
            m_conversations->clearUnread(convId);
            saveRow(convId);
            if (m_readState->isMarkedUnread(convId)) m_readState->toggleMark(convId);
            m_hooks.sendSeen(convId, m_hooks.isGroup(convId));
        }
    }
    if (!cold.isEmpty()) readColdThreadTails(cold);
}

void ConversationActions::readColdThreadTails(const QVector<QPair<QString, qint64>>& queries) {
    using Tails = QVector<Offline::ZaloOfflineStore::ReadTail>;
    const int limit = m_readState->seenRowLimit();
    const QString path = m_store->databasePath();
    const QString owner = m_hooks.myUid();
    runInBackground<Tails>(
        this,
        [path, queries, limit]() { return Offline::ZaloOfflineStore::readTailsAt(path, queries, limit); },
        whileCurrent([this, owner](const Tails& tails) {
            if (owner != m_hooks.myUid()) return;
            const bool stored = m_store->beginBatch();
            for (const auto& tail : tails) {
                if (tail.newest > 0) m_readState->advancePoint(tail.convId, QString::number(tail.newest));
            }
            if (stored) m_store->endBatch();
            for (const auto& tail : tails) {
                m_readState->sendSeen(tail.convId, m_hooks.isGroup(tail.convId), tail.incoming, tail.raws);
            }
        }));
}

void ConversationActions::labelConversations(const QStringList& ids, int labelId) {
    const QStringList targets = selectableConversationIds(ids);
    if (targets.isEmpty() || labelId <= 0 || !requireOnline()) return;
    m_labels->assignMany(targets, labelId);
}

void ConversationActions::deleteConversationsWithUndo(const QStringList& ids) {
    const QStringList live = selectableConversationIds(ids);
    if (live.isEmpty()) return;
    QStringList ready;
    int notLoaded = 0;
    int needsOnline = 0;
    for (const QString& id : live) {
        if (m_hooks.isReadOnly(id)) ready.append(id);
        else if (!session()) ++needsOnline;
        else if (m_hooks.rawMessage(m_messages->latestMessageId(id)).isEmpty()) ++notLoaded;
        else ready.append(id);
    }
    if (needsOnline > 0) {
        requireOnline();
        return;
    }
    if (notLoaded > 0) {
        notice(t("%1/%2 hội thoại chưa tải được tin nhắn mới nhất nên chưa xóa. Hãy mở hội thoại đó rồi thử lại.",
                 "%1/%2 chats haven't loaded their latest message, so they weren't deleted. Open them and try again.")
                   .arg(notLoaded).arg(live.size()));
    }
    if (!ready.isEmpty()) m_removal->stageConversationDeletes(ready);
}

}
