#include "models/message_model_internal.h"

#include <QSet>
#include <algorithm>

namespace Zalos::Core::Models {

QVector<MessageItem>& MessageModel::threadFor(const QString& convId) {
    if (!convId.isEmpty() && convId == m_currentConvId) return m_items;
    return m_store[convId];
}

qsizetype MessageModel::residentMessageCount() const {
    qsizetype count = m_items.size();
    for (const QVector<MessageItem>& thread : m_store) count += thread.size();
    return count;
}

const QVector<MessageItem>& MessageModel::threadOf(const QString& convId) const {
    static const QVector<MessageItem> kEmpty;
    if (!convId.isEmpty() && convId == m_currentConvId) return m_items;
    const auto it = m_store.constFind(convId);
    return it != m_store.constEnd() ? it.value() : kEmpty;
}

void MessageModel::setReaction(const QString& convId, const QString& msgId, const QString& summary) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId,
                       [&](MessageItem& m) { m.reaction = summary; }, this, {ReactionRole});
}

void MessageModel::markRecalled(const QString& convId, const QString& msgId, const QString& placeholder, const QString& kind) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId, [&](MessageItem& m) {
        m.isRecalled = true;
        m.text = placeholder;
        m.removeExtra(QStringLiteral("styles"));
        m.insertExtra(QStringLiteral("recall"), kind);
        m.setMessageType(MessageType::Text);
        m.setMediaUrl(QString());
        m.setHref(QString());
        m.reaction.clear();
    }, this, {IsRecalledRole, TextRole, DisplayTextRole, RichTextRole, HasRichMarkupRole, JumboEmojiSizeRole,
              MessageTypeRole, MediaUrlRole, HrefRole, ExtraRole, ReactionRole,
              CanReactRole, CanReplyRole, CanForwardRole, HasMenuRole,
              RowKindRole, CardKindRole, LayoutFlagsRole, LinkifiedTextRole, LinkifiedDescRole});
}

void MessageModel::setMedia(const QString& convId, const QString& msgId, const QString& mediaUrl) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId,
                       [&](MessageItem& m) { m.setMediaUrl(mediaUrl); }, this, {MediaUrlRole});
}

void MessageModel::setAttachment(const QString& convId, const QString& msgId, const QString& mediaUrl, const QString& href,
                                 qint64 fileSize) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId, [&](MessageItem& m) {
        if (!mediaUrl.isEmpty()) m.setMediaUrl(mediaUrl);
        if (!href.isEmpty()) {
            m.setHref(href);
            if (m.extra().contains(QStringLiteral("animatedUrl"))) m.insertExtra(QStringLiteral("animatedUrl"), href);
        }
        if (fileSize > 0) m.setFileSize(fileSize);
    }, this, {MediaUrlRole, HrefRole, FileSizeRole, ExtraRole, MediaRunRole,
              RowKindRole, CardKindRole, LayoutFlagsRole, LinkifiedTextRole, LinkifiedDescRole});
}

void MessageModel::setSticker(const QString& convId, const QString& msgId, const QVariantMap& info) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId, [&](MessageItem& m) {
        m.setMediaUrl(info.value("url").toString());
        m.insertExtra(QStringLiteral("sticker"), info);
    }, this, {MediaUrlRole, ExtraRole});
}

void MessageModel::setMessageExtra(const QString& convId, const QString& msgId, const QString& text, const QVariantMap& extra) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId, [&](MessageItem& m) {
        if (!text.isEmpty()) m.text = text;
        for (auto it = extra.cbegin(); it != extra.cend(); ++it) {
            m.insertExtra(it.key(), it.value());
        }
    }, this, {TextRole, RichTextRole, HasRichMarkupRole, JumboEmojiSizeRole, ExtraRole,
              RowKindRole, CardKindRole, LayoutFlagsRole, LinkifiedTextRole, LinkifiedDescRole});
}

void MessageModel::setStatus(const QString& convId, const QString& msgId, const QString& status) {
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId,
                       [&](MessageItem& m) { m.setStatus(status); }, this, {StatusRole});
}

void MessageModel::setSender(const QString& convId, const QString& msgId, const QString& senderId) {
    auto apply = [&](MessageItem& m) {
        m.senderId = senderId;
        m.senderName.clear();
        m.senderAvatar.clear();
    };
    if (convId != m_currentConvId) {
        auto it = m_store.find(convId);
        if (it == m_store.end()) return;
        for (auto& m : *it) {
            if (m.id == msgId) {
                apply(m);
                break;
            }
        }
        return;
    }
    const int row = activeRowOf(msgId);
    if (row < 0 || row >= m_items.size()) return;
    const int oldStart = runStartOf(row);
    apply(m_items[row]);
    resetRunStarts(qMax(0, oldStart));
    const int last = int(m_items.size()) - 1;
    emitRows(index(qMax(0, qMin(oldStart, row - 1))), index(qMin(last, row + 1)),
                     {SenderIdRole, SenderNameRole, SenderAvatarRole, FirstInGroupRole, LastInGroupRole, MediaRunRole,
                      InMediaRunRole, RunHeadRole});
    refreshRunsAround(row);
}

void MessageModel::markSeenUpTo(const QString& convId, const QString& msgId) {
    markOwnUpTo(convId, msgId, QStringLiteral("seen"));
}

void MessageModel::recordGroupSeen(const QString& convId, const QString& msgId, const QString& userId) {
    if (userId.isEmpty()) return;
    Detail::updateItem(m_store, m_items, m_activeRowById, m_currentConvId, convId, msgId, [&](MessageItem& m) {
        if (!m.seenUids().contains(userId)) {
            m.mutableSeenUids().append(userId);
            m.setStatus(MessageStatus::Seen);
        }
    }, this, {SeenUidsRole, SeenAvatarsRole, StatusRole});
}

void MessageModel::markDeliveredUpTo(const QString& convId, const QString& msgId) {
    markOwnUpTo(convId, msgId, QStringLiteral("delivered"));
}

void MessageModel::markOwnUpTo(const QString& convId, const QString& msgId, const QString& status) {
    const bool active = !convId.isEmpty() && convId == m_currentConvId;
    if (!active && !m_store.contains(convId)) return;
    QVector<MessageItem>& thread = threadFor(convId);
    int targetRow = -1;
    if (active) {
        targetRow = denseValue(m_activeRowById, msgId, -1);
    } else {
        const auto target = std::find_if(thread.cbegin(), thread.cend(), [&](const MessageItem& m) { return m.id == msgId; });
        if (target != thread.cend()) targetRow = int(target - thread.cbegin());
    }
    const int end = targetRow < 0 ? int(thread.size()) : targetRow + 1;
    const bool delivered = status == QLatin1String("delivered");
    const MessageStatus newStatus = MessageItem::parseStatus(status);
    int first = -1;
    int last = -1;
    for (int i = 0; i < end; ++i) {
        const MessageItem& m = std::as_const(thread)[i];
        if (!m.isMine || m.statusKind() == MessageStatus::Seen || m.id.startsWith(QLatin1String("local-"))) continue;
        if (delivered && m.statusKind() == MessageStatus::Delivered) continue;
        if (newStatus == MessageStatus::Custom) thread[i].setStatus(status);
        else thread[i].setStatus(newStatus);
        if (first < 0) first = i;
        last = i;
    }
    if (active && first >= 0) emitRows(index(first), index(last), {StatusRole});
}

bool MessageModel::contains(const QString& convId, const QString& msgId) const {
    if (!convId.isEmpty() && convId == m_currentConvId) return m_activeRowById.contains(msgId);
    const auto& thread = threadOf(convId);
    return std::any_of(thread.cbegin(), thread.cend(), [&](const MessageItem& m) { return m.id == msgId; });
}

qint64 MessageModel::oldestTimestamp(const QString& convId) const {
    qint64 oldest = 0;
    for (const auto& m : threadOf(convId)) {
        if (m.ts > 0 && (oldest == 0 || m.ts < oldest)) oldest = m.ts;
    }
    return oldest;
}

qint64 MessageModel::latestTimestamp(const QString& convId) const {
    const auto& thread = threadOf(convId);
    return thread.isEmpty() ? 0 : thread.constLast().ts;
}

qint64 MessageModel::provisionalTsOf(const QString& convId, const QString& msgId, const QString& cliMsgId) const {
    const bool hasCli = !cliMsgId.isEmpty() && cliMsgId != QLatin1String("0");
    const auto& thread = threadOf(convId);
    for (auto it = thread.crbegin(); it != thread.crend(); ++it) {
        if (it->tsOrigin != TsOrigin::Provisional) continue;
        if (it->id == msgId || (hasCli && it->cliMsgId == cliMsgId)) return it->ts;
    }
    return 0;
}

QString MessageModel::oldestMessageId(const QString& convId) const {
    for (const auto& m : threadOf(convId)) {
        bool numeric = false;
        m.id.toULongLong(&numeric);
        if (numeric) return m.id;
    }
    return {};
}

QString MessageModel::latestMessageId(const QString& convId) const {
    const auto& thread = threadOf(convId);
    for (auto it = thread.crbegin(); it != thread.crend(); ++it) {
        bool numeric = false;
        it->id.toULongLong(&numeric);
        if (numeric) return it->id;
    }
    return {};
}

QString MessageModel::latestOwnMessageIdAtOrBefore(const QString& convId, qint64 ts) const {
    if (convId.isEmpty() || ts <= 0) return {};
    const auto& thread = threadOf(convId);
    QString bestId;
    qint64 bestTs = 0;
    for (auto it = thread.crbegin(); it != thread.crend(); ++it) {
        if (!it->isMine || it->tsOrigin == TsOrigin::Provisional || it->id.startsWith(QLatin1String("local-")) || it->ts <= 0
            || it->ts > ts) continue;
        bool numeric = false;
        it->id.toULongLong(&numeric);
        if (!numeric) continue;
        if (it->ts > bestTs) {
            bestTs = it->ts;
            bestId = it->id;
        }
    }
    return bestId;
}

MessageItem MessageModel::message(const QString& convId, const QString& msgId) const {
    if (!convId.isEmpty() && convId == m_currentConvId) {
        const int row = denseValue(m_activeRowById, msgId, -1);
        return (row >= 0 && row < m_items.size()) ? m_items.at(row) : MessageItem{};
    }
    for (const auto& m : threadOf(convId)) {
        if (m.id == msgId) return m;
    }
    return {};
}

QVector<MessageItem> MessageModel::bankCardMessages(const QString& convId) const {
    QVector<MessageItem> out;
    for (const auto& m : threadOf(convId)) {
        if (m.type() == MessageType::Bankcard) out.append(m);
    }
    return out;
}

int MessageModel::countIncomingAfter(const QString& convId, const QString& readPoint) const {
    bool ok = false;
    const qulonglong point = readPoint.toULongLong(&ok);
    if (!ok) return 0;
    int count = 0;
    for (const auto& m : threadOf(convId)) {
        if (m.isMine || m.isRecalled) continue;
        bool numeric = false;
        const qulonglong id = m.id.toULongLong(&numeric);
        if (numeric && id > point) ++count;
    }
    return count;
}

bool MessageModel::hasLocalEcho(const QString& convId) const {
    const auto& thread = threadOf(convId);
    return std::any_of(thread.cbegin(), thread.cend(),
                       [](const MessageItem& m) { return m.id.startsWith(QLatin1String("local-")); });
}

bool MessageModel::hasLocalEchoMediaUrl(const QString& mediaUrl) const {
    if (mediaUrl.isEmpty()) return false;
    const auto isEcho = [&mediaUrl](const QVector<MessageItem>& thread) {
        return std::any_of(thread.cbegin(), thread.cend(), [&mediaUrl](const MessageItem& m) {
            return m.mediaUrl() == mediaUrl && m.id.startsWith(QLatin1String("local-"));
        });
    };
    if (isEcho(m_items)) return true;
    for (auto it = m_store.cbegin(); it != m_store.cend(); ++it) {
        if (isEcho(it.value())) return true;
    }
    return false;
}

void MessageModel::removeMessagesUpTo(const QString& convId, const QString& lastMsgId) {
    bool ok = false;
    const qulonglong last = lastMsgId.toULongLong(&ok);
    if (!ok) return;
    const qint64 lastTs = message(convId, lastMsgId).ts;
    auto older = [last, lastTs](const MessageItem& m) {
        bool numeric = false;
        const qulonglong id = m.id.toULongLong(&numeric);
        return numeric ? id <= last : m.id.contains(QLatin1Char('_')) && m.ts <= lastTs;
    };
    if (m_currentConvId != convId) {
        auto it = m_store.find(convId);
        if (it != m_store.end()) {
            for (const MessageItem& m : std::as_const(*it)) {
                if (older(m)) {
                    m_richTextLru.remove(m.id);
                    m_derivedLru.remove(m.id);
                    m_sharedOrigins.remove(m.id);
                }
            }
            it->erase(std::remove_if(it->begin(), it->end(), older), it->end());
        }
        return;
    }
    int prefix = 0;
    while (prefix < m_items.size() && older(m_items.at(prefix))) ++prefix;
    const bool restOlder = std::any_of(m_items.cbegin() + prefix, m_items.cend(), older);
    if (prefix == 0 && !restOlder) return;
    const bool markerRemoved = !m_unreadMarkerId.isEmpty()
        && std::any_of(m_items.cbegin(), m_items.cend(),
                       [&](const MessageItem& m) { return m.id == m_unreadMarkerId && older(m); });
    if (!restOlder) {
        beginRemoveRows(QModelIndex(), 0, prefix - 1);
        for (int i = 0; i < prefix; ++i) {
            const QString& id = m_items.at(i).id;
            m_richTextLru.remove(id);
            m_derivedLru.remove(id);
            m_sharedOrigins.remove(id);
        }
        m_items.erase(m_items.begin(), m_items.begin() + prefix);
        resetRunStarts(0);
        recomputeLastMineRow();
        rebuildActiveIndex();
        endRemoveRows();
        if (!m_items.isEmpty()) {
            emitRows(index(0), index(0), {FirstInGroupRole, DateSeparatorRole});
            refreshRunsAround(0);
        }
    } else {
        beginResetModel();
        resetRunStarts(0);
        for (const MessageItem& m : std::as_const(m_items)) {
            if (older(m)) {
                m_richTextLru.remove(m.id);
                m_derivedLru.remove(m.id);
                m_sharedOrigins.remove(m.id);
            }
        }
        m_items.erase(std::remove_if(m_items.begin(), m_items.end(), older), m_items.end());
        recomputeLastMineRow();
        rebuildActiveIndex();
        endResetModel();
    }
    if (markerRemoved) {
        m_unreadMarkerId.clear();
        emit unreadMarkerChanged(-1);
    }
}

void MessageModel::clearThread(const QString& convId) {
    if (auto it = m_store.find(convId); it != m_store.end()) {
        if (!m_sharedOrigins.isEmpty()) {
            for (const MessageItem& m : std::as_const(*it)) {
                if (!m.id.isEmpty()) m_sharedOrigins.remove(m.id);
            }
        }
        m_store.erase(it);
    }
    if (m_currentConvId != convId) return;
    if (!m_sharedOrigins.isEmpty()) {
        for (const MessageItem& m : std::as_const(m_items)) {
            if (!m.id.isEmpty()) m_sharedOrigins.remove(m.id);
        }
    }
    beginResetModel();
    resetRunStarts(0);
    m_items.clear();
    m_activeRowById.clear();
    m_activeRowByCliId.clear();
    m_lastMineRow = -1;
    m_richTextLru.clear();
    m_derivedLru.clear();
    endResetModel();
}

void MessageModel::trimThreadWindow(const QString& convId, int maxItems) {
    if (convId.isEmpty() || maxItems <= 0 || convId == m_currentConvId) return;
    auto it = m_store.find(convId);
    if (it == m_store.end() || it->size() <= maxItems) return;
    const int drop = int(it->size()) - maxItems;
    if (!m_sharedOrigins.isEmpty()) {
        for (int i = 0; i < drop; ++i) {
            const QString& id = it->at(i).id;
            if (!id.isEmpty()) m_sharedOrigins.remove(id);
        }
    }
    it->erase(it->begin(), it->begin() + drop);
}

void MessageModel::clearAll() {
    beginResetModel();
    resetRunStarts(0);
    m_items.clear();
    m_activeRowById.clear();
    m_activeRowByCliId.clear();
    m_store.clear();
    m_currentConvId.clear();
    m_unreadMarkerId.clear();
    m_pendingUnread = 0;
    m_lastMineRow = -1;
    m_sharedOrigins.clear();
    clearRichTextCache();
    endResetModel();
}

void MessageModel::loadConversation(const QString& conversationId) {
    beginResetModel();
    resetRunStarts(0);
    m_unreadMarkerId.clear();
    m_pendingUnread = 0;
    m_richTextLru.clear();
    m_derivedLru.clear();
    if (conversationId != m_currentConvId) {
        if (!m_currentConvId.isEmpty()) {
            if (!m_items.isEmpty()) m_store.insert(m_currentConvId, std::move(m_items));
            else m_store.remove(m_currentConvId);
        }
        m_currentConvId = conversationId;
        m_items = conversationId.isEmpty() ? QVector<MessageItem>{} : m_store.take(conversationId);
    }
    recomputeLastMineRow();
    rebuildActiveIndex();
    endResetModel();
}

QString MessageModel::messageIdAt(int row) const {
    return data(index(row, 0), IdRole).toString();
}

void MessageModel::setSharedOrigin(const QString& msgId, const QVariantMap& origin) {
    if (msgId.isEmpty()) return;
    if (origin.isEmpty()) m_sharedOrigins.remove(msgId);
    else m_sharedOrigins.insert(msgId, origin);
    m_derivedLru.remove(msgId);
    const int row = denseValue(m_activeRowById, msgId, -1);
    if (row >= 0 && row < m_items.size()) {
        const QModelIndex idx = index(row, 0);
        emitRows(idx, idx, {ExtraRole, RowKindRole, CardKindRole, LayoutFlagsRole, LinkifiedTextRole, LinkifiedDescRole});
    }
}

void MessageModel::refreshPollCards(const QString& convId) {
    const bool isActive = !convId.isEmpty() && convId == m_currentConvId;
    QVector<MessageItem>& thread = threadFor(convId);
    QSet<qint64> seen;
    for (int i = int(thread.size()) - 1; i >= 0; --i) {
        MessageItem& m = thread[i];
        if (m.type() != MessageType::Poll) continue;
        const qint64 pollId = m.pollData().value(QStringLiteral("poll_id")).toLongLong();
        const bool card = pollId <= 0 || !seen.contains(pollId);
        if (pollId > 0) seen.insert(pollId);
        if (m.pollCard == card) continue;
        m.pollCard = card;
        if (isActive) emitRows(index(i), index(i), {PollCardRole});
    }
}

void MessageModel::setPollData(qint64 pollId, const QVariantMap& data, const QString& convId) {
    if (pollId <= 0) return;
    auto matches = [pollId](const MessageItem& item) {
        return item.type() == MessageType::Poll && item.pollData().value("poll_id").toLongLong() == pollId;
    };
    auto applyPoll = [&](MessageItem& item) {
        item.setPollData(data);
        if (!data.value("question").toString().isEmpty()) {
            item.text = data.value("question").toString();
            item.invalidateDerived();
        }
    };
    if (convId.isEmpty() || convId == m_currentConvId) {
        for (int i = 0; i < m_items.size(); ++i) {
            if (!matches(m_items[i])) continue;
            applyPoll(m_items[i]);
            resetRunStarts(i);
            emitRows(index(i), index(i), {PollDataRole, TextRole, RichTextRole, HasRichMarkupRole});
        }
    }
    if (!convId.isEmpty()) {
        if (convId != m_currentConvId) {
            auto it = m_store.find(convId);
            if (it != m_store.end()) {
                for (MessageItem& item : *it) {
                    if (matches(item)) applyPoll(item);
                }
            }
        }
        return;
    }
    for (auto it = m_store.begin(); it != m_store.end(); ++it) {
        for (MessageItem& item : it.value()) {
            if (matches(item)) applyPoll(item);
        }
    }
}

}
