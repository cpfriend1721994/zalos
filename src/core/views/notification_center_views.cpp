#include "views/notification_center_views.h"

#include "models/contact_model.h"
#include "models/conversation_model.h"
#include "network/friend_requests.h"
#include "network/hidden_chats.h"
#include "network/app_preferences.h"
#include "network/reminder_board.h"
#include "network/zalo_client.h"
#include "network/zalo_client_internal.h"
#include "offline/offline_store.h"
#include "platform/app_settings.h"
#include "models/text_fold.h"

#include <QDateTime>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Views {

namespace {

constexpr int kRecentLimit = 100;
constexpr int kRefreshDelayMs = 120;
constexpr int kSeenLimit = 1000;

const QString kAll = QStringLiteral("all");
const QString kReminder = QStringLiteral("reminder");
const QString kFriendRequest = QStringLiteral("friendRequest");
const QString kMissedCall = QStringLiteral("missedCall");
const QString kReaction = QStringLiteral("reaction");
const QString kSeenSettingsKey = QStringLiteral("notifications/seenKeys");
const QString kMissedSeenSettingsKey = QStringLiteral("notifications/missedSeenUntil");

}

NotificationCenterModel::NotificationCenterModel(Network::ZaloClient* client, QObject* parent)
    : QAbstractListModel(parent), m_client(client), m_refreshTimer(new QTimer(this)), m_filter(kAll) {
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(kRefreshDelayMs);
    m_seenKeys = Platform::AppSettings::value(kSeenSettingsKey).toStringList();
    m_missedSeenUntilMs = Platform::AppSettings::value(kMissedSeenSettingsKey, 0).toLongLong();
    connect(m_refreshTimer, &QTimer::timeout, this, &NotificationCenterModel::refresh);
    m_dueTimer = new QTimer(this);
    m_dueTimer->setSingleShot(true);
    connect(m_dueTimer, &QTimer::timeout, this, &NotificationCenterModel::refresh);
    if (m_client) {
        connect(m_client->reminderBoard(), &Network::ReminderBoard::changed, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client, &Network::ZaloClient::currentConversationDetailsChanged, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client, &Network::ZaloClient::currentConversationFlagsChanged, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client->friendRequests(), &Network::FriendRequests::unreadCountChanged, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client, &Network::ZaloClient::notificationSourcesChanged, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client, &Network::ZaloClient::loginStateChanged, this, &NotificationCenterModel::scheduleRefresh);
        connect(m_client->settings(), &Network::AppPreferences::antiPeekingChanged, this, &NotificationCenterModel::scheduleRefresh);
    }
    scheduleRefresh();
}

int NotificationCenterModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(m_shown.size());
}

QVariant NotificationCenterModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= int(m_shown.size())) return {};
    const Entry& entry = m_entries.at(m_shown.at(index.row()));
    switch (role) {
    case KindRole: return entry.kind;
    case TitleRole: return entry.title;
    case SubtitleRole: return entry.subtitle;
    case TimeRole: return entry.time;
    case ConversationIdRole: return entry.convId;
    case SeenRole: return isSeen(entry);
    case IconRole: return entry.icon;
    default: return {};
    }
}

QHash<int, QByteArray> NotificationCenterModel::roleNames() const {
    return {{KindRole, "kind"},
            {TitleRole, "title"},
            {SubtitleRole, "subtitle"},
            {TimeRole, "time"},
            {ConversationIdRole, "conversationId"},
            {SeenRole, "seen"},
            {IconRole, "icon"}};
}

int NotificationCenterModel::unseenCount() const {
    int unseen = 0;
    for (const Entry& entry : m_entries) {
        if (!isSeen(entry)) ++unseen;
    }
    return unseen;
}

void NotificationCenterModel::refresh() {
    if (!m_client) return;
    QVector<Entry> next = collect();
    std::stable_sort(next.begin(), next.end(), [](const Entry& a, const Entry& b) { return a.time > b.time; });
    if (m_nextDueMs > 0) {
        const qint64 wait = m_nextDueMs - QDateTime::currentMSecsSinceEpoch() + 1000;
        m_dueTimer->start(int(std::clamp<qint64>(wait, 1000, 86400000)));
    } else {
        m_dueTimer->stop();
    }
    if (next == m_entries) return;
    m_entries = std::move(next);
    applyFilter();
    emit changed();
}

void NotificationCenterModel::setFilter(const QString& kind) {
    const bool known = kind == kAll || kind == kReminder || kind == kFriendRequest || kind == kMissedCall || kind == kReaction;
    if (!known || kind == m_filter) return;
    m_filter = kind;
    applyFilter();
    emit filterChanged();
}

void NotificationCenterModel::toggleFilter(const QString& kind) {
    setFilter(kind == m_filter ? kAll : kind);
}

void NotificationCenterModel::markSeenKey(const QString& key) {
    if (m_seenKeys.contains(key)) return;
    m_seenKeys.append(key);
    if (m_seenKeys.size() > kSeenLimit) m_seenKeys.remove(0, m_seenKeys.size() - kSeenLimit);
}

void NotificationCenterModel::persistSeen() {
    Platform::AppSettings::setValue(kSeenSettingsKey, m_seenKeys);
    Platform::AppSettings::setValue(kMissedSeenSettingsKey, m_missedSeenUntilMs);
}

bool NotificationCenterModel::isSeen(const Entry& entry) const {
    if (entry.kind == kMissedCall && entry.time > 0 && entry.time <= m_missedSeenUntilMs) return true;
    return m_seenKeys.contains(entry.key);
}

void NotificationCenterModel::markAllSeen() {
    bool added = false;
    qint64 missedUntil = m_missedSeenUntilMs;
    for (const Entry& entry : std::as_const(m_entries)) {
        if (isSeen(entry)) continue;
        if (entry.kind == kMissedCall) {
            missedUntil = std::max(missedUntil, entry.time);
        } else {
            markSeenKey(entry.key);
        }
        added = true;
    }
    if (!added) return;
    m_missedSeenUntilMs = missedUntil;
    persistSeen();
    if (!m_shown.isEmpty()) emit dataChanged(index(0), index(int(m_shown.size()) - 1), {SeenRole});
    emit changed();
}

void NotificationCenterModel::activate(int row) {
    if (!m_client || row < 0 || row >= int(m_shown.size())) return;
    const Entry entry = m_entries.at(m_shown.at(row));
    if (!isSeen(entry)) {
        if (entry.kind == kMissedCall) {
            m_missedSeenUntilMs = std::max(m_missedSeenUntilMs, entry.time);
        } else {
            markSeenKey(entry.key);
        }
        persistSeen();
        emit dataChanged(index(row), index(row), {SeenRole});
        emit changed();
    }
    if (entry.kind == kFriendRequest) {
        m_client->onNotificationAction(QStringLiteral("friend_request:") + entry.itemId, QStringLiteral("default"), QString());
    } else if (entry.kind == kReaction) {
        m_client->onNotificationAction(QStringLiteral("reaction:") + entry.convId + QLatin1Char(':') + entry.itemId,
                                       QStringLiteral("default"), QString());
    } else if (entry.kind == kReminder) {
        m_client->setCurrentNavigationTab(QStringLiteral("messages"));
        m_client->openConversationById(entry.convId);
        if (m_client->currentConversationId() == entry.convId) m_client->reminderBoard()->openDetail(entry.itemId);
    } else if (entry.kind == kMissedCall) {
        m_client->setCurrentNavigationTab(QStringLiteral("messages"));
        m_client->openConversationById(entry.convId);
    }
}

void NotificationCenterModel::scheduleRefresh() {
    m_refreshTimer->start();
}

QVector<NotificationCenterModel::Entry> NotificationCenterModel::collect() {
    QVector<Entry> out;
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    m_nextDueMs = 0;
    const bool hideContent = m_client->settings()->antiPeeking();
    const QString hiddenText = m_client->L(QStringLiteral("Nội dung đang được ẩn"), QStringLiteral("Content hidden"));

    const QString conv = m_client->currentConversationId();
    if (!conv.isEmpty() && !isHidden(conv)) {
        const QString chat = chatName(conv, QString());
        for (const QVariant& value : m_client->reminderBoard()->items()) {
            const QVariantMap reminder = value.toMap();
            const QString id = reminder.value(QStringLiteral("id")).toString();
            if (id.isEmpty()) continue;
            const qint64 due = reminder.value(QStringLiteral("startTime")).toLongLong();
            const bool recurring = reminder.value(QStringLiteral("repeat")).toInt() != 0;
            if (!recurring && due > 0 && due <= nowMs) continue;
            if (!recurring && due > nowMs && (m_nextDueMs == 0 || due < m_nextDueMs)) m_nextDueMs = due;
            QString title = reminder.value(QStringLiteral("title")).toString().trimmed();
            if (title.isEmpty()) title = m_client->L(QStringLiteral("Nhắc hẹn"), QStringLiteral("Reminder"));
            if (hideContent) title = hiddenText;
            Entry entry;
            entry.kind = kReminder;
            entry.icon = QStringLiteral("reminder");
            entry.key = kReminder + QLatin1Char(':') + conv + QLatin1Char(':') + id;
            entry.title = title;
            entry.subtitle = chat;
            entry.time = reminder.value(QStringLiteral("startTime")).toLongLong();
            entry.convId = conv;
            entry.itemId = id;
            out.append(entry);
        }
    }

    for (const Models::ContactItem& request : m_client->friendRequests()->incoming()) {
        if (request.id.isEmpty()) continue;
        Entry entry;
        entry.kind = kFriendRequest;
        entry.icon = QStringLiteral("user_add");
        entry.key = kFriendRequest + QLatin1Char(':') + request.id;
        QString title = request.name.trimmed();
        if (title.isEmpty()) title = m_client->displayNameOf(request.id);
        entry.title = title.isEmpty() ? request.id : title;
        const QString message = request.subtitle.simplified();
        if (hideContent) {
            entry.subtitle = hiddenText;
        } else {
            entry.subtitle = message.isEmpty()
                ? m_client->L(QStringLiteral("Đã gửi lời mời kết bạn"), QStringLiteral("Sent you a friend request"))
                : message;
        }
        entry.time = 0;
        entry.itemId = request.id;
        out.append(entry);
    }

    Offline::ZaloOfflineStore* store = m_client->offlineStore();
    if (store && store->isDatabaseOpen()) {
        for (const Offline::ZaloOfflineStore::MissedCallRow& call : store->recentMissedCalls(kRecentLimit)) {
            if (call.convId.isEmpty() || isHidden(call.convId)) continue;
            Entry entry;
            entry.kind = kMissedCall;
            entry.icon = call.text.contains(QStringLiteral("video"), Qt::CaseInsensitive) ? QStringLiteral("video") : QStringLiteral("phone");
            entry.key = kMissedCall + QLatin1Char(':') + call.msgId;
            entry.title = chatName(call.convId, call.senderName);
            entry.subtitle = call.text;
            entry.time = call.ts;
            entry.convId = call.convId;
            entry.itemId = call.msgId;
            out.append(entry);
        }
        for (const Offline::ZaloOfflineStore::UnreadReactionRow& row : store->recentUnreadReactions(kRecentLimit)) {
            if (row.convId.isEmpty() || isHidden(row.convId)) continue;
            const Offline::ZaloOfflineStore::UnreadReaction& reaction = row.reaction;
            Entry entry;
            entry.kind = kReaction;
            entry.icon = QStringLiteral("heart");
            entry.key = kReaction + QLatin1Char(':') + reaction.msgId + QLatin1Char(':') + reaction.eventId;
            entry.title = m_client->displayNameOf(reaction.uid);
            if (entry.title.isEmpty()) entry.title = m_client->L(QStringLiteral("Có người"), QStringLiteral("Someone"));
            QString snippet = store->messageText(reaction.msgId).simplified();
            snippet = Models::leftWhole(snippet, 80);
            const QString emoji = Network::Detail::reactionEmoji(reaction.icon);
            QString preview = snippet.isEmpty() ? m_client->L(QStringLiteral("Tin nhắn của bạn"), QStringLiteral("Your message")) : snippet;
            if (hideContent) preview = hiddenText;
            entry.subtitle = emoji + QLatin1Char(' ') + preview;
            entry.time = reaction.ts;
            entry.convId = row.convId;
            entry.itemId = reaction.msgId;
            out.append(entry);
        }
    }
    return out;
}

void NotificationCenterModel::applyFilter() {
    beginResetModel();
    m_shown.clear();
    for (int i = 0; i < m_entries.size(); ++i) {
        const Entry& entry = m_entries.at(i);
        if (m_filter == kAll || entry.kind == m_filter) m_shown.append(i);
    }
    endResetModel();
    emit countChanged();
}

QString NotificationCenterModel::chatName(const QString& convId, const QString& fallback) const {
    const QString name = m_client->conversationModel()->conversation(convId).name.trimmed();
    if (!name.isEmpty()) return name;
    const QString display = m_client->displayNameOf(convId);
    return display.isEmpty() ? fallback : display;
}

bool NotificationCenterModel::isHidden(const QString& convId) const {
    return m_client->hiddenChats() && m_client->hiddenChats()->contains(convId);
}

}
