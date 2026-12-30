#include "reaction_board.h"

#include "../db/sqlite_db.h"
#include "base/epoch_time.h"
#include "models/message_model.h"
#include "views/chat_reaction_views.h"
#include "base/json_view.h"
#include "reaction_catalog.h"
#include "zalo_session.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QMap>
#include <QSet>
#include <QThreadPool>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Network {

using namespace Detail;

namespace {
constexpr qint64 kNotifyWindowMs = 120000;
constexpr int kMaxClearedTs = 4096;

int reactionTypeOf(const QJsonValue& value) {
    if (value.isDouble()) return value.toInt(-1);
    if (value.isString()) {
        bool ok = false;
        const int type = value.toString().trimmed().toInt(&ok);
        return ok ? type : -1;
    }
    return -1;
}

bool isUsableId(const QString& id) { return !id.isEmpty() && id != QLatin1String("0"); }

QString parkedIdOf(const QString& convId, const QString& cliMsgId) {
    return QStringLiteral("cli:%1:%2").arg(convId, cliMsgId);
}
}

ReactionBoard::ReactionBoard(Hooks hooks, QObject* parent) : SessionService(hooks, parent), m_hooks(std::move(hooks)) {}

void ReactionBoard::reset() {
    dropPendingReplies();
    m_events.clear();
    m_clearedTs.clear();
    m_probes.clear();
    if (m_detailView) m_detailView->apply({});
    if (m_unreadIds.isEmpty() && m_unreadIcon.isEmpty()) return;
    m_unreadIds.clear();
    m_unreadIcon.clear();
    m_hooks.messages()->refreshUnreadReactions();
    emit unreadChanged();
}

QVariantList ReactionBoard::options() const {
    QVariantList out;
    for (const auto& r : kReactions)
        out.append(QVariantMap{{"key", QString::fromLatin1(r.key)}, {"emoji", QString::fromUtf8(r.emoji)}});
    return out;
}

void ReactionBoard::react(const QString& msgId, const QString& reactionKey) {
    if (!Models::MessageModel::isServerId(msgId)) return;
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    if (raw.isEmpty() || !session()) return;
    if (!(m_hooks.messages()->getMessageById(msgId).value("actions").toInt() & Models::MessageModel::ActionReact)) return;
    const ReactionDef* def = nullptr;
    for (const auto& r : kReactions) {
        if (reactionKey == QLatin1String(r.key)) def = &r;
    }
    if (!def) return;
    const QString convId = m_hooks.threadOf(msgId, m_hooks.currentThread());
    const QString icon = QString::fromLatin1(def->icon);
    session()->addReaction(convId, m_hooks.isGroup(convId), raw, icon, def->rType,
        whileCurrent([this, convId, msgId, icon](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                notice(t("Không thả được cảm xúc.", "Couldn't add the reaction."));
                return;
            }
            addEvent(msgId, m_hooks.myUid(), icon, QStringLiteral("pending:%1").arg(QDateTime::currentMSecsSinceEpoch()),
                     QDateTime::currentMSecsSinceEpoch());
            refreshSummary(convId, msgId);
        }));
}

QVariantMap ReactionBoard::details(const QString& msgId) const {
    Offline::ZaloOfflineStore* store = m_hooks.store();
    const QVector<Offline::ZaloOfflineStore::ReactionEvent> events =
        m_events.contains(msgId) ? m_events.value(msgId)
                                 : (store ? store->reactionEventsOf(msgId)
                                          : QVector<Offline::ZaloOfflineStore::ReactionEvent>());
    QMap<QString, int> counts;
    QStringList order;
    struct Person { QMap<QString, int> perEmoji; QStringList emojiOrder; int total{0}; };
    QHash<QString, Person> byUser;
    QStringList userOrder;
    for (const auto& e : events) {
        const QString emoji = reactionEmoji(e.icon);
        if (!counts.contains(emoji)) order.append(emoji);
        counts[emoji]++;
        if (!byUser.contains(e.uid)) userOrder.append(e.uid);
        Person& p = byUser[e.uid];
        if (!p.perEmoji.contains(emoji)) p.emojiOrder.append(emoji);
        p.perEmoji[emoji]++;
        p.total++;
    }
    const QString myUid = m_hooks.myUid();
    QVariantList people;
    for (const QString& uid : userOrder) {
        const Person& p = byUser.value(uid);
        const bool me = !myUid.isEmpty() && uid == myUid;
        auto [name, avatar] = m_hooks.person(uid);
        if (name.isEmpty()) name = t("Người dùng Zalo", "Zalo user");
        QStringList emojis = p.emojiOrder;
        std::stable_sort(emojis.begin(), emojis.end(), [&p](const QString& a, const QString& b) {
            return p.perEmoji.value(a) > p.perEmoji.value(b);
        });
        QVariantMap perEmoji;
        for (auto it = p.perEmoji.cbegin(); it != p.perEmoji.cend(); ++it) perEmoji.insert(it.key(), it.value());
        people.append(QVariantMap{{"uid", uid}, {"name", name}, {"avatar", avatar},
                                  {"emoji", emojis.value(0)}, {"emojis", emojis.join(QString())}, {"count", p.total},
                                  {"perEmoji", perEmoji}, {"isMe", me}});
    }
    std::sort(people.begin(), people.end(), [](const QVariant& a, const QVariant& b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        if (x.value("isMe").toBool() != y.value("isMe").toBool()) return x.value("isMe").toBool();
        if (x.value("count").toInt() != y.value("count").toInt()) return x.value("count").toInt() > y.value("count").toInt();
        return QString::localeAwareCompare(x.value("name").toString(), y.value("name").toString()) < 0;
    });
    QVariantList groups;
    for (const QString& emoji : order) groups.append(QVariantMap{{"emoji", emoji}, {"count", counts.value(emoji)}});
    std::stable_sort(groups.begin(), groups.end(), [](const QVariant& a, const QVariant& b) {
        return a.toMap().value("count").toInt() > b.toMap().value("count").toInt();
    });
    return {{"total", int(events.size())}, {"known", !events.isEmpty()}, {"groups", groups}, {"people", people}};
}

void ReactionBoard::removeMine(const QString& msgId) {
    const QJsonObject raw = m_hooks.rawMessage(msgId);
    if (raw.isEmpty() || !session()) return;
    bool mine = false;
    for (const auto& e : eventsOf(msgId)) mine = mine || e.uid == m_hooks.myUid();
    if (!mine) return;
    const QString convId = m_hooks.threadOf(msgId, m_hooks.currentThread());
    session()->addReaction(convId, m_hooks.isGroup(convId), raw, QString(), -1,
        whileCurrent([this, convId, msgId](bool ok, const QJsonValue&, const QString&, int) {
            if (!ok) {
                notice(t("Không gỡ được cảm xúc.", "Couldn't remove the reaction."));
                return;
            }
            clearOf(msgId, m_hooks.myUid());
            refreshSummary(convId, msgId);
        }));
}

void ReactionBoard::receive(const QJsonArray& reactions, bool isGroup, bool live) {
    if (reactions.isEmpty()) return;
    Offline::ZaloOfflineStore* store = m_hooks.store();
    if (store) store->beginBatch();
    QHash<QString, QString> dirty;
    bool unreadDirty = false;
    QHash<QString, QPair<QString, QString>> toNotify;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString myUid = m_hooks.myUid();
    struct ThreadKeys {
        QHash<QString, QString> idByCliMsgId;
        QHash<QString, bool> isMineByKey;
    };
    QHash<QString, ThreadKeys> threadKeys;
    const auto keysOf = [this, &threadKeys](const QString& convId) -> const ThreadKeys& {
        const auto found = threadKeys.constFind(convId);
        if (found != threadKeys.constEnd()) return found.value();
        ThreadKeys keys;
        for (const auto& item : m_hooks.messages()->threadOf(convId)) {
            if (!item.cliMsgId.isEmpty() && !keys.idByCliMsgId.contains(item.cliMsgId)) keys.idByCliMsgId.insert(item.cliMsgId, item.id);
            if (!keys.isMineByKey.contains(item.id)) keys.isMineByKey.insert(item.id, item.isMine);
            if (!item.cliMsgId.isEmpty() && !keys.isMineByKey.contains(item.cliMsgId)) keys.isMineByKey.insert(item.cliMsgId, item.isMine);
        }
        return threadKeys.insert(convId, keys).value();
    };
    for (const QJsonValue& v : reactions) {
        const QJsonObject r = v.toObject();
        QString uidFrom = idOf(r.value("uidFrom"));
        const bool self = uidFrom == "0" || uidFrom == myUid;
        if (self) uidFrom = myUid;
        const QString thread = (isGroup || self) ? idOf(r.value("idTo")) : uidFrom;
        const QJsonObject content = r.value("content").toObject();
        QString icon = content.value("rIcon").toString();
        const int rType = reactionTypeOf(content.value("rType"));
        if (icon.isEmpty() && rType >= 0) {
            for (const auto& def : kReactions) {
                if (def.rType == rType) { icon = QString::fromLatin1(def.icon); break; }
            }
        }
        QString eventId = idOf(r.value("msgId"));
        if (eventId.isEmpty()) eventId = idOf(r.value("actionId"));
        if (eventId.isEmpty()) eventId = idOf(r.value("cliMsgId"));
        qint64 ts = r.value("ts").toVariant().toLongLong();
        ts = epochMs(ts);
        const bool removal = icon.isEmpty() || rType < 0;
        for (const QJsonValue& target : content.value("rMsg").toArray()) {
            const QJsonObject tObj = target.toObject();
            QString msgId = idOf(tObj.value("gMsgID"));
            const QString cliMsgId = idOf(tObj.value("cMsgID"));
            const bool usedCliId = msgId.isEmpty() || msgId == QLatin1String("0");
            if (usedCliId) msgId = cliMsgId;
            if (msgId.isEmpty() || msgId == QLatin1String("0")) continue;
            const QString convId = m_hooks.threadOf(msgId, thread == "0" ? myUid : thread);
            if (usedCliId) {
                QString resolved = keysOf(convId).idByCliMsgId.value(cliMsgId);
                if (resolved.isEmpty() && store) {
                    resolved = store->resolveMessageIdByCliId(convId, cliMsgId);
                }
                msgId = resolved.isEmpty() ? parkedIdOf(convId, cliMsgId) : resolved;
            }
            if (removal) {
                clearOf(msgId, uidFrom, ts);
                if (!self && store && store->removeUnreadReactions(msgId, uidFrom)) unreadDirty = true;
            } else {
                const QString id = eventId.isEmpty()
                    ? QStringLiteral("anon:%1:%2:%3").arg(uidFrom, icon).arg(ts) : eventId;
                if (self) dropPending(msgId, icon);
                const bool fresh = addEvent(msgId, uidFrom, icon, id, ts);
                int ownership = 0;
                if (!self) {
                    const ThreadKeys& keys = keysOf(convId);
                    const auto owner = keys.isMineByKey.constFind(msgId);
                    if (owner != keys.isMineByKey.constEnd()) ownership = owner.value() ? 1 : 0;
                    else ownership = store ? store->isMineMessage(msgId) : -1;
                }
                const bool canNotifyOwn = (ownership == 1) || (!isGroup && ownership == -1);
                if (fresh && !self && store && !m_hooks.isHidden(convId) && canNotifyOwn
                    && store->addUnreadReaction(convId, msgId, id, uidFrom, icon, ts)) {
                    unreadDirty = true;
                    if (live && (ts <= 0 || now - ts < kNotifyWindowMs)) toNotify.insert(msgId, {convId, uidFrom + QLatin1Char('|') + icon});
                }
            }
            dirty.insert(msgId, convId);
        }
    }
    for (auto it = dirty.cbegin(); it != dirty.cend(); ++it) {
        refreshSummary(it.value(), it.key());
    }
    if (store) store->endBatch();
    prune();
    for (auto it = toNotify.cbegin(); it != toNotify.cend(); ++it) {
        const QString who = it.value().second.section(QLatin1Char('|'), 0, 0);
        const QString icon = it.value().second.section(QLatin1Char('|'), 1);
        emit arrived(it.value().first, it.key(), who, icon);
    }
    if (unreadDirty) refreshUnread();
}

void ReactionBoard::refreshUnread() {
    emit sourcesChanged();
    syncUnread();
}

void ReactionBoard::syncUnread() {
    QStringList ids;
    QString icon;
    Offline::ZaloOfflineStore* store = m_hooks.store();
    const QString convId = m_hooks.currentThread();
    if (store && !convId.isEmpty()) {
        QSet<QString> seen;
        for (const auto& r : store->unreadReactionsOf(convId)) {
            if (!seen.contains(r.msgId)) {
                seen.insert(r.msgId);
                ids.append(r.msgId);
            }
            if (ids.size() == 1 && r.msgId == ids.first()) icon = r.icon;
        }
    }
    const QString emoji = icon.isEmpty() ? QString() : reactionEmoji(icon);
    if (ids == m_unreadIds && emoji == m_unreadIcon) return;
    m_unreadIds = ids;
    m_unreadIcon = emoji;
    m_hooks.messages()->refreshUnreadReactions();
    emit unreadChanged();
}

void ReactionBoard::dropUnread(const QString& msgId) {
    if (auto* store = m_hooks.store()) store->removeUnreadReactions(msgId);
}

QString ReactionBoard::nextUnreadId() const {
    return m_unreadIds.isEmpty() ? QString() : m_unreadIds.first();
}

void ReactionBoard::markSeen(const QString& msgId) {
    Offline::ZaloOfflineStore* store = m_hooks.store();
    const QString convId = m_hooks.currentThread();
    if (msgId.isEmpty() || !store || convId.isEmpty()) return;
    QStringList eventIds;
    for (const auto& r : store->unreadReactionsOf(convId)) {
        if (r.msgId == msgId) eventIds.append(r.eventId);
    }
    if (!store->removeUnreadReactions(msgId)) return;
    emit seen(convId, msgId);
    refreshUnread();
    if (!session()) return;
    QStringList serverIds;
    for (const QString& e : std::as_const(eventIds)) {
        if (!e.startsWith(QLatin1String("anon:")) && !e.startsWith(QLatin1String("legacy:"))) serverIds.append(e);
    }
    if (!serverIds.isEmpty()) {
        session()->sendReactSeen(convId, m_hooks.isGroup(convId), serverIds,
                                 [](bool, const QJsonValue&, const QString&, int) {});
    }
}

void ReactionBoard::markSeenLater(const QString& msgId) {
    QMetaObject::invokeMethod(this, [this, msgId] { markSeen(msgId); }, Qt::QueuedConnection);
}

QVector<Offline::ZaloOfflineStore::ReactionEvent>& ReactionBoard::eventsOf(const QString& msgId) {
    auto it = m_events.find(msgId);
    if (it == m_events.end()) {
        Offline::ZaloOfflineStore* store = m_hooks.store();
        it = m_events.insert(msgId, store ? store->reactionEventsOf(msgId)
                                          : QVector<Offline::ZaloOfflineStore::ReactionEvent>());
    }
    return it.value();
}

bool ReactionBoard::addEvent(const QString& msgId, const QString& uid, const QString& icon, const QString& eventId,
                             qint64 ts) {
    if (ts > 0 && ts < m_clearedTs.value(msgId + QLatin1Char('|') + uid, 0)) return false;
    auto& events = eventsOf(msgId);
    for (const auto& e : std::as_const(events)) {
        if (e.eventId == eventId) return false;
    }
    events.append({uid, icon, eventId, ts});
    if (auto* store = m_hooks.store()) store->addReactionEvent(msgId, uid, icon, eventId, ts);
    return true;
}

void ReactionBoard::dropPending(const QString& msgId, const QString& icon) {
    auto& events = eventsOf(msgId);
    for (int i = 0; i < events.size(); ++i) {
        const auto& e = events.at(i);
        if (e.uid == m_hooks.myUid() && e.icon == icon && e.eventId.startsWith(QLatin1String("pending:"))) {
            if (auto* store = m_hooks.store()) store->removeReactionEvent(msgId, e.eventId);
            events.removeAt(i);
            return;
        }
    }
}

void ReactionBoard::clearOf(const QString& msgId, const QString& uid, qint64 clearTs) {
    const qint64 clearedAt = clearTs > 0 ? clearTs : QDateTime::currentMSecsSinceEpoch();
    const QString key = msgId + QLatin1Char('|') + uid;
    if (!m_clearedTs.contains(key) && m_clearedTs.size() >= kMaxClearedTs) {
        m_clearedTs.removeOldest();
    }
    qint64& mark = m_clearedTs[key];
    mark = qMax(mark, clearedAt);
    auto& events = eventsOf(msgId);
    events.erase(std::remove_if(events.begin(), events.end(), [&uid, clearTs](const auto& e) {
        return e.uid == uid && (clearTs <= 0 || e.ts <= clearTs);
    }), events.end());
    if (auto* store = m_hooks.store()) store->clearReactions(msgId, uid, clearTs);
}

void ReactionBoard::refreshSummary(const QString& convId, const QString& msgId) {
    QMap<QString, int> counts;
    QStringList order;
    for (const auto& e : eventsOf(msgId)) {
        const QString emoji = reactionEmoji(e.icon);
        if (!counts.contains(emoji)) order.append(emoji);
        counts[emoji]++;
    }
    std::stable_sort(order.begin(), order.end(), [&counts](const QString& a, const QString& b) {
        return counts.value(a) > counts.value(b);
    });
    int total = 0;
    for (int n : std::as_const(counts)) total += n;
    const QString summary = order.isEmpty() ? QString()
        : order.mid(0, 3).join("") + (total > 1 ? " " + QString::number(total) : QString());
    const Models::MessageItem current = m_hooks.messages()->message(convId, msgId);
    if (!current.id.isEmpty() && current.reaction == summary) return;
    m_hooks.messages()->setReaction(convId, msgId, summary);
    if (auto* store = m_hooks.store()) store->setMessageReaction(msgId, summary);
}

bool ReactionBoard::adoptParked(const QString& convId, const QString& parkedId, const QString& msgId) {
    const QVector<Offline::ZaloOfflineStore::ReactionEvent> parked = eventsOf(parkedId);
    m_events.remove(parkedId);
    for (const auto& e : parked) addEvent(msgId, e.uid, e.icon, e.eventId, e.ts);
    auto* store = m_hooks.store();
    return store && store->settleParkedReactions(parkedId, msgId, m_hooks.messages()->message(convId, msgId).isMine);
}

void ReactionBoard::refreshSummaries(const QString& convId, const QStringList& ids) {
    if (convId.isEmpty() || ids.isEmpty()) return;
    const bool probe = m_hooks.cacheUsable();
    const QSet<QString> wanted(ids.cbegin(), ids.cend());
    QHash<QString, QString> parkedIds;
    for (const auto& item : m_hooks.messages()->threadOf(convId)) {
        if (isUsableId(item.cliMsgId) && wanted.contains(item.id)) parkedIds.insert(item.id, parkedIdOf(convId, item.cliMsgId));
    }
    QHash<QString, QString> unknown;
    bool unreadDirty = false;
    for (const QString& id : ids) {
        const QString parkedId = parkedIds.value(id);
        if (!parkedId.isEmpty()) {
            if (!m_events.value(parkedId).isEmpty()) unreadDirty |= adoptParked(convId, parkedId, id);
            else if (probe) unknown.insert(parkedId, id);
        }
        if (!m_events.value(id).isEmpty()) refreshSummary(convId, id);
        else if (probe && !id.isEmpty()) unknown.insert(id, id);
    }
    if (unreadDirty) refreshUnread();
    if (unknown.isEmpty()) return;
    m_probes[convId].insert(unknown);
    if (m_probeScheduled) return;
    m_probeScheduled = true;
    QTimer::singleShot(0, this, &ReactionBoard::flushProbes);
}

void ReactionBoard::flushProbes() {
    m_probeScheduled = false;
    QHash<QString, QHash<QString, QString>> probes = std::exchange(m_probes, {});
    if (probes.isEmpty() || !m_hooks.cacheUsable()) return;
    const QString dbPath = m_hooks.store()->databasePath();
    if (dbPath.isEmpty()) return;
    const auto apply = whileCurrent([this](const QHash<QString, QHash<QString, QString>>& reacted) {
        if (!m_hooks.cacheUsable()) return;
        Offline::ZaloOfflineStore* store = m_hooks.store();
        store->beginBatch();
        bool unreadDirty = false;
        for (auto it = reacted.cbegin(); it != reacted.cend(); ++it) {
            for (auto hit = it.value().cbegin(); hit != it.value().cend(); ++hit) {
                if (!m_hooks.messages()->contains(it.key(), hit.value())) continue;
                if (hit.key() != hit.value()) unreadDirty |= adoptParked(it.key(), hit.key(), hit.value());
                refreshSummary(it.key(), hit.value());
            }
        }
        store->endBatch();
        prune();
        if (unreadDirty) refreshUnread();
    });
    QThreadPool::globalInstance()->start([dbPath, apply, probes = std::move(probes)]() {
        QHash<QString, QHash<QString, QString>> reacted;
        {
            Db::Database db = Db::Database::open(dbPath, Db::OpenMode::ReadOnly);
            if (db.isOpen()) {
                for (auto it = probes.cbegin(); it != probes.cend(); ++it) {
                    const QSet<QString> found = Offline::ZaloOfflineStore::reactedMessageIds(db, it.value().keys());
                    for (const QString& id : found) reacted[it.key()].insert(id, it.value().value(id));
                }
            }
        }
        if (reacted.isEmpty()) return;
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [apply, reacted = std::move(reacted)]() { apply(reacted); }, Qt::QueuedConnection);
    });
}

void ReactionBoard::prune() {
    if (!m_hooks.cacheUsable()) return;
    const QString current = m_hooks.currentThread();
    for (auto it = m_events.begin(); it != m_events.end();) {
        if (current.isEmpty() || m_hooks.threadOf(it.key(), QString()) != current) {
            it = m_events.erase(it);
        } else {
            ++it;
        }
    }
}

Views::ReactionDetailView* ReactionBoard::detailView(const QString& msgId) {
    if (!m_detailView) m_detailView = new Views::ReactionDetailView(this);
    m_detailView->apply(msgId.isEmpty() ? QVariantMap() : details(msgId));
    return m_detailView;
}

}
