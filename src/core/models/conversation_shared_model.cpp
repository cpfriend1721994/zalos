#include "conversation_shared_model.h"

#include "base/byte_format.h"
#include "base/epoch_time.h"
#include "base/text_fold.h"
#include "list_diff.h"

#include <QDateTime>
#include <QLocale>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

namespace {

QString extractExtFromCandidate(const QString& candidate) {
    if (candidate.isEmpty()) return {};
    const qsizetype slash = candidate.lastIndexOf(QLatin1Char('/'));
    const QString leaf = slash >= 0 ? candidate.mid(slash + 1) : candidate;
    const qsizetype dot = leaf.lastIndexOf(QLatin1Char('.'));
    if (dot <= 0 || dot + 1 >= leaf.size()) return {};
    const QString ext = leaf.mid(dot + 1);
    if (ext.size() > 16) return {};
    for (const QChar ch : ext) {
        if (!ch.isLetterOrNumber()) return {};
    }
    return ext.toLower();
}

SharedMessageType defaultMessageType(const ConversationSharedItem& item) {
    switch (item.category) {
    case SharedCategory::Media: return item.isVideo() ? SharedMessageType::Video : SharedMessageType::Image;
    case SharedCategory::Files: return SharedMessageType::File;
    case SharedCategory::Links: return SharedMessageType::Link;
    case SharedCategory::Reminders: return SharedMessageType::Reminder;
    case SharedCategory::Members: return SharedMessageType::Member;
    case SharedCategory::None: break;
    }
    return SharedMessageType::None;
}

void finalizeItem(ConversationSharedItem& item, const QString& preFoldedName = QString()) {
    if (item.title.isEmpty() && item.category == SharedCategory::Links) item.title = item.url;
    if (item.category == SharedCategory::Members && item.roleText().isEmpty()) {
        item.ensureExtra().role = QStringLiteral("member");
    }

    if (item.messageType == SharedMessageType::Video) item.setVideo(true);
    if (item.messageType == SharedMessageType::None) item.messageType = defaultMessageType(item);

    if (item.extra) {
        const QString trimmedExt = item.extra.constData()->ext.trimmed().toLower();
        if (trimmedExt != item.extra.constData()->ext) item.ensureExtra().ext = trimmedExt;
    }
    if (item.extText().isEmpty()
        && (item.category == SharedCategory::Files || item.category == SharedCategory::Media
            || item.messageType == SharedMessageType::File || item.messageType == SharedMessageType::Image
            || item.messageType == SharedMessageType::Video)) {
        const QString extracted = ConversationSharedModel::extractExtension(item.title, item.url);
        if (!extracted.isEmpty()) item.ensureExtra().ext = extracted;
    }

    if (item.foldedSearch.isEmpty()) {
        QStringList parts;
        if (item.category == SharedCategory::Reminders) {
            if (!item.title.isEmpty()) parts.append(foldForSearch(item.title));
        } else if (item.category == SharedCategory::Members) {
            if (!preFoldedName.isEmpty()) parts.append(preFoldedName);
            else if (!item.title.isEmpty()) parts.append(foldForSearch(item.title));
            if (!item.id.isEmpty()) parts.append(foldForSearch(item.id));
        } else {
            if (!item.title.isEmpty()) parts.append(foldForSearch(item.title));
            if (!item.url.isEmpty()) parts.append(foldForSearch(item.url));
            if (item.category == SharedCategory::Media && !item.thumb.isEmpty() && item.thumb != item.url) {
                parts.append(foldForSearch(item.thumb));
            }
            if (!item.sender.isEmpty()) parts.append(foldForSearch(item.sender));
            const QString ext = item.extText();
            if (!ext.isEmpty()) parts.append(foldForSearch(ext));
        }
        item.foldedSearch = parts.join(QLatin1Char(' '));
    }
}

ConversationSharedItem buildFromMap(const QVariantMap& map, SharedCategory category) {
    ConversationSharedItem item;
    item.category = category;
    item.id = map.value(QStringLiteral("id")).toString();
    if (item.id.isEmpty()) item.id = map.value(QStringLiteral("msgId")).toString();
    item.url = map.value(QStringLiteral("url")).toString();
    if (item.url.isEmpty()) item.url = map.value(QStringLiteral("href")).toString();
    item.thumb = map.value(QStringLiteral("thumb")).toString();
    if (item.thumb.isEmpty()) item.thumb = map.value(QStringLiteral("previewThumb")).toString();
    const QString avatar = map.value(QStringLiteral("avatar")).toString();
    if (!avatar.isEmpty()) {
        if (item.category == SharedCategory::Members) item.thumb = avatar;
        else item.ensureExtra().avatar = avatar;
    }
    item.title = map.value(QStringLiteral("title")).toString();
    if (item.title.isEmpty()) item.title = map.value(QStringLiteral("name")).toString();
    item.sender = map.value(QStringLiteral("sender")).toString();
    if (item.sender.isEmpty()) item.sender = map.value(QStringLiteral("senderName")).toString();
    const QString role = map.value(QStringLiteral("role")).toString();
    if (!role.isEmpty()) item.ensureExtra().role = role;
    const QString emoji = map.value(QStringLiteral("emoji")).toString();
    if (!emoji.isEmpty()) item.ensureExtra().emoji = emoji;
    const QString creatorUid = map.value(QStringLiteral("creatorUid")).toString();
    if (!creatorUid.isEmpty()) item.ensureExtra().creatorUid = creatorUid;
    item.repeat = map.value(QStringLiteral("repeat")).toInt();
    item.setMe(map.value(QStringLiteral("isMe")).toBool());
    item.setVideo(map.value(QStringLiteral("isVideo")).toBool());
    QString rawMsgType = map.value(QStringLiteral("messageType")).toString();
    if (rawMsgType.isEmpty()) rawMsgType = map.value(QStringLiteral("itemType")).toString();
    item.messageType = ConversationSharedModel::messageTypeFromString(rawMsgType);

    for (const QLatin1String key : {QLatin1String("timestamp"), QLatin1String("ts"), QLatin1String("startTime")}) {
        const QVariant val = map.value(key);
        if (val.isValid() && !val.isNull()) {
            const double parsed = val.toDouble();
            if (parsed > 0.0) {
                item.timestamp = parsed;
                break;
            }
        }
    }

    item.fileSize = map.value(QStringLiteral("fileSize")).toDouble();
    const QString fileSizeText = map.value(QStringLiteral("fileSizeText")).toString();
    if (!fileSizeText.isEmpty()) item.ensureExtra().fileSizeText = fileSizeText;
    const QString ext = map.value(QStringLiteral("ext")).toString();
    if (!ext.isEmpty()) item.ensureExtra().ext = ext;
    QString explicitTime = map.value(QStringLiteral("timeText")).toString();
    if (explicitTime.isEmpty()) explicitTime = map.value(QStringLiteral("timeStr")).toString();
    if (!explicitTime.isEmpty()) {
        item.ensureExtra().timeText = explicitTime;
        item.setExplicitTime(true);
    }

    finalizeItem(item, map.value(QStringLiteral("foldedName")).toString());
    return item;
}

bool sameExtra(const ConversationSharedItem& a, const ConversationSharedItem& b) {
    if (a.extra.constData() == b.extra.constData()) return true;
    return a.avatarText() == b.avatarText()
        && a.roleText() == b.roleText()
        && a.emojiText() == b.emojiText()
        && a.creatorUidText() == b.creatorUidText()
        && a.extText() == b.extText()
        && a.timeTextValue() == b.timeTextValue()
        && a.fileSizeTextValue() == b.fileSizeTextValue();
}

bool sameItem(const ConversationSharedItem& a, const ConversationSharedItem& b) {
    return a.id == b.id && a.category == b.category && a.messageType == b.messageType
        && a.sender == b.sender && a.title == b.title && a.url == b.url && a.thumb == b.thumb
        && a.timestamp == b.timestamp && a.fileSize == b.fileSize && a.repeat == b.repeat
        && a.flags == b.flags && a.foldedSearch == b.foldedSearch && sameExtra(a, b);
}

QVector<int> diffItemRoles(const ConversationSharedItem& a, const ConversationSharedItem& b) {
    QVector<int> roles;
    if (a.id != b.id) roles << ConversationSharedModel::IdRole << ConversationSharedModel::MsgIdRole;
    if (a.category != b.category) roles << ConversationSharedModel::CategoryRole;
    if (a.messageType != b.messageType) roles << ConversationSharedModel::MessageTypeRole;
    if (a.sender != b.sender) roles << ConversationSharedModel::SenderRole;
    if (a.title != b.title) roles << ConversationSharedModel::TitleRole << ConversationSharedModel::NameRole;
    if (a.url != b.url) roles << ConversationSharedModel::UrlRole;
    if (a.thumbText() != b.thumbText()) roles << ConversationSharedModel::ThumbRole;
    if (a.avatarText() != b.avatarText()) roles << ConversationSharedModel::AvatarRole;
    if (a.roleText() != b.roleText()) roles << ConversationSharedModel::RoleRole;
    if (a.emojiText() != b.emojiText()) roles << ConversationSharedModel::EmojiRole;
    if (a.creatorUidText() != b.creatorUidText()) roles << ConversationSharedModel::CreatorUidRole;
    if (a.extText() != b.extText()) roles << ConversationSharedModel::ExtRole;
    if (a.timeTextValue() != b.timeTextValue() || a.hasExplicitTime() != b.hasExplicitTime()
        || a.timestamp != b.timestamp) {
        roles << ConversationSharedModel::TimeTextRole;
    }
    if (a.fileSize != b.fileSize) roles << ConversationSharedModel::FileSizeRole;
    if (a.fileSizeTextValue() != b.fileSizeTextValue() || a.fileSize != b.fileSize) {
        roles << ConversationSharedModel::FileSizeTextRole;
    }
    if (a.timestamp != b.timestamp) {
        roles << ConversationSharedModel::TimestampRole << ConversationSharedModel::StartTimeRole
              << ConversationSharedModel::MonthTextRole;
    }
    if (a.repeat != b.repeat) roles << ConversationSharedModel::RepeatRole;
    if (a.isVideo() != b.isVideo()) roles << ConversationSharedModel::IsVideoRole;
    if (a.isMe() != b.isMe()) roles << ConversationSharedModel::IsMeRole;
    return roles;
}

}

QString ConversationSharedItem::avatarText() const {
    if (category == SharedCategory::Members) return thumb;
    return extra ? extra.constData()->avatar : QString();
}

QString ConversationSharedItem::thumbText() const {
    if (category == SharedCategory::Members) return {};
    return thumb;
}

QString ConversationSharedItem::roleText() const {
    return extra ? extra.constData()->role : QString();
}

QString ConversationSharedItem::emojiText() const {
    return extra ? extra.constData()->emoji : QString();
}

QString ConversationSharedItem::creatorUidText() const {
    return extra ? extra.constData()->creatorUid : QString();
}

QString ConversationSharedItem::extText() const {
    return extra ? extra.constData()->ext : QString();
}

QString ConversationSharedItem::timeTextValue() const {
    return extra ? extra.constData()->timeText : QString();
}

QString ConversationSharedItem::fileSizeTextValue() const {
    return extra ? extra.constData()->fileSizeText : QString();
}

ConversationSharedModel::ConversationSharedModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ConversationSharedModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : int(m_items.size());
}

QVariant ConversationSharedModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) return {};
    const ConversationSharedItem& item = m_items.at(index.row());
    switch (role) {
    case IdRole:
    case MsgIdRole:
        return item.id;
    case CategoryRole:
        return categoryToString(item.category);
    case MessageTypeRole:
        return messageTypeToString(item.messageType);
    case SenderRole:
        return item.sender;
    case TitleRole:
    case NameRole:
        return item.title;
    case UrlRole:
        return item.url;
    case ThumbRole:
        return item.thumbText();
    case AvatarRole:
        return item.avatarText();
    case RoleRole:
        return item.roleText();
    case EmojiRole:
        return item.emojiText();
    case CreatorUidRole:
        return item.creatorUidText();
    case ExtRole:
        return item.extText();
    case TimeTextRole: {
        if (item.hasExplicitTime()) return item.timeTextValue();
        if (item.category == SharedCategory::Reminders) return formatDueText(item.timestamp, m_english);
        const QString custom = item.timeTextValue();
        return !custom.isEmpty() ? custom : formatTimestampText(item.timestamp);
    }
    case FileSizeRole:
        return item.fileSize;
    case FileSizeTextRole: {
        const QString custom = item.fileSizeTextValue();
        return !custom.isEmpty() ? custom : formatFileSizeText(item.fileSize);
    }
    case TimestampRole:
    case StartTimeRole:
        return item.timestamp;
    case RepeatRole:
        return item.repeat;
    case IsVideoRole:
        return item.isVideo();
    case IsMeRole:
        return item.isMe();
    case MonthTextRole:
        return formatMonthText(item.timestamp, m_english);
    default:
        return {};
    }
}

QHash<int, QByteArray> ConversationSharedModel::roleNames() const {
    static const QHash<int, QByteArray> kRoles{
        {IdRole, "id"},
        {MsgIdRole, "msgId"},
        {CategoryRole, "category"},
        {MessageTypeRole, "messageType"},
        {SenderRole, "sender"},
        {TitleRole, "title"},
        {NameRole, "name"},
        {UrlRole, "url"},
        {ThumbRole, "thumb"},
        {AvatarRole, "avatar"},
        {RoleRole, "role"},
        {EmojiRole, "emoji"},
        {CreatorUidRole, "creatorUid"},
        {ExtRole, "ext"},
        {TimeTextRole, "timeText"},
        {FileSizeRole, "fileSize"},
        {FileSizeTextRole, "fileSizeText"},
        {TimestampRole, "timestamp"},
        {StartTimeRole, "startTime"},
        {RepeatRole, "repeat"},
        {IsVideoRole, "isVideo"},
        {IsMeRole, "isMe"},
        {MonthTextRole, "monthText"}
    };
    return kRoles;
}

void ConversationSharedModel::setEnglish(bool english) {
    if (m_english == english) return;
    m_english = english;
    emit englishChanged();
    if (!m_items.isEmpty()) {
        emit dataChanged(index(0), index(int(m_items.size()) - 1), {TimeTextRole, MonthTextRole});
    }
}

void ConversationSharedModel::setCategoryItems(const QString& category, const QVariantList& items) {
    const SharedCategory shown = categoryFromString(category);
    if (shown == SharedCategory::None) return;
    QVector<ConversationSharedItem> next;
    next.reserve(items.size());
    for (const QVariant& entry : items) next.append(buildFromMap(entry.toMap(), shown));
    replaceItems(std::move(next));
}

void ConversationSharedModel::setCategoryTypedItems(const QString& category, QVector<ConversationSharedItem> items) {
    const SharedCategory shown = categoryFromString(category);
    if (shown == SharedCategory::None) return;
    for (ConversationSharedItem& item : items) {
        item.category = shown;
        finalizeItem(item);
    }
    replaceItems(std::move(items));
}

void ConversationSharedModel::clear() {
    if (m_items.isEmpty()) return;
    beginResetModel();
    m_items.clear();
    endResetModel();
    emit countChanged();
    syncLinkPreviews();
}

void ConversationSharedModel::replaceItems(QVector<ConversationSharedItem> next) {
    if (std::equal(m_items.cbegin(), m_items.cend(), next.cbegin(), next.cend(), sameItem)) return;
    const qsizetype before = m_items.size();
    const SharedCategory shown = m_items.isEmpty() ? SharedCategory::None : m_items.constFirst().category;
    ListDiffOps<ConversationSharedItem> ops;
    ops.reset = [this](QVector<ConversationSharedItem>&& items) {
        if (!m_items.isEmpty()) {
            beginRemoveRows(QModelIndex(), 0, int(m_items.size()) - 1);
            m_items.clear();
            endRemoveRows();
        }
        if (items.isEmpty()) return;
        beginInsertRows(QModelIndex(), 0, int(items.size()) - 1);
        m_items = std::move(items);
        endInsertRows();
    };
    ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
        beginRemoveRows(QModelIndex(), first, last);
        mutate();
        endRemoveRows();
    };
    ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
        beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
        mutate();
        endMoveRows();
    };
    ops.insertRows = [this](int first, int last, const std::function<void()>& mutate) {
        beginInsertRows(QModelIndex(), first, last);
        mutate();
        endInsertRows();
    };
    ops.changed = [this](int row, const QVector<int>& roles) { emit dataChanged(index(row), index(row), roles); };
    applyKeyedListDiff(m_items, std::move(next), diffItemRoles, ops);
    syncLinkPreviews();
    if (m_items.size() != before || (!m_items.isEmpty() && m_items.constFirst().category != shown)) emit countChanged();
}

const ConversationSharedItem* ConversationSharedModel::itemAtRow(int row) const {
    if (row < 0 || row >= m_items.size()) return nullptr;
    return &m_items.at(row);
}

SharedCategory ConversationSharedModel::categoryFromString(QStringView category) {
    const QString lower = category.trimmed().toString().toLower();
    if (lower == QLatin1String("media") || lower == QLatin1String("photo")
        || lower == QLatin1String("image") || lower == QLatin1String("video")) {
        return SharedCategory::Media;
    }
    if (lower == QLatin1String("file") || lower == QLatin1String("files")) return SharedCategory::Files;
    if (lower == QLatin1String("link") || lower == QLatin1String("links")) return SharedCategory::Links;
    if (lower == QLatin1String("reminder") || lower == QLatin1String("reminders")) return SharedCategory::Reminders;
    if (lower == QLatin1String("member") || lower == QLatin1String("members")) return SharedCategory::Members;
    return SharedCategory::None;
}

QString ConversationSharedModel::categoryToString(SharedCategory category) {
    switch (category) {
    case SharedCategory::Media: return QStringLiteral("media");
    case SharedCategory::Files: return QStringLiteral("files");
    case SharedCategory::Links: return QStringLiteral("links");
    case SharedCategory::Reminders: return QStringLiteral("reminders");
    case SharedCategory::Members: return QStringLiteral("members");
    case SharedCategory::None: return {};
    }
    return {};
}

SharedMessageType ConversationSharedModel::messageTypeFromString(QStringView type) {
    const QString lower = type.trimmed().toString().toLower();
    if (lower == QLatin1String("image") || lower == QLatin1String("photo")) return SharedMessageType::Image;
    if (lower == QLatin1String("video")) return SharedMessageType::Video;
    if (lower == QLatin1String("file")) return SharedMessageType::File;
    if (lower == QLatin1String("link")) return SharedMessageType::Link;
    if (lower == QLatin1String("reminder")) return SharedMessageType::Reminder;
    if (lower == QLatin1String("member")) return SharedMessageType::Member;
    return SharedMessageType::None;
}

QString ConversationSharedModel::messageTypeToString(SharedMessageType type) {
    switch (type) {
    case SharedMessageType::Image: return QStringLiteral("image");
    case SharedMessageType::Video: return QStringLiteral("video");
    case SharedMessageType::File: return QStringLiteral("file");
    case SharedMessageType::Link: return QStringLiteral("link");
    case SharedMessageType::Reminder: return QStringLiteral("reminder");
    case SharedMessageType::Member: return QStringLiteral("member");
    case SharedMessageType::None: return {};
    }
    return {};
}

QString ConversationSharedModel::formatFileSizeText(double bytes) {
    if (bytes <= 0.0) return {};
    return formatByteCount(bytes);
}

QString ConversationSharedModel::formatTimestampText(double timestampMs) {
    if (timestampMs < double(kMinPlausibleEpochMs)) return {};
    return QDateTime::fromMSecsSinceEpoch(qint64(timestampMs)).toString(QStringLiteral("dd/MM/yyyy HH:mm"));
}

QString ConversationSharedModel::formatDueText(double timestampMs, bool english) {
    if (timestampMs <= 0.0) return {};
    const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(timestampMs));
    const QString text = when.toString(QStringLiteral("dd/MM HH:mm"));
    const bool overdue = timestampMs < double(QDateTime::currentMSecsSinceEpoch());
    if (english) return (overdue ? QStringLiteral("Overdue ") : QStringLiteral("Due ")) + text;
    return (overdue ? QStringLiteral("Quá hạn ") : QStringLiteral("Hạn ")) + text;
}

QString ConversationSharedModel::formatMonthText(double timestampMs, bool english) {
    if (timestampMs < double(kMinPlausibleEpochMs)) return {};
    const QDate date = QDateTime::fromMSecsSinceEpoch(qint64(timestampMs)).date();
    if (english) return QLocale(QLocale::English).toString(date, QStringLiteral("MMMM yyyy"));
    return QStringLiteral("Tháng %1, %2").arg(date.month()).arg(date.year());
}

QString ConversationSharedModel::extractExtension(const QString& title, const QString& url) {
    const QString fromTitle = extractExtFromCandidate(title);
    if (!fromTitle.isEmpty()) return fromTitle;
    return extractExtFromCandidate(QUrl(url).fileName());
}

void ConversationSharedModel::syncLinkPreviews() {
    const bool previews = std::any_of(m_items.cbegin(), m_items.cend(), [](const ConversationSharedItem& item) {
        return item.category == SharedCategory::Links && !item.thumb.isEmpty();
    });
    if (previews == m_hasLinkPreviews) return;
    m_hasLinkPreviews = previews;
    emit linkPreviewsChanged();
}

ConversationSharedFilterModel::ConversationSharedFilterModel(QObject* parent) : CountedProxyModel(parent) {}

void ConversationSharedFilterModel::setSource(ConversationSharedModel* source) {
    if (m_source == source) return;
    if (m_source) disconnect(m_source, &ConversationSharedModel::countChanged, this, nullptr);
    m_source = source;
    if (source) connect(source, &ConversationSharedModel::countChanged, this, &ConversationSharedFilterModel::syncCount);
    setSourceModel(source);
    emit sourceChanged();
}

void ConversationSharedFilterModel::setSearchQuery(const QString& query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    const QString folded = foldForSearch(query.trimmed());
    if (folded != m_foldedQuery) {
        changeFilter([&]() {
            m_foldedQuery = folded;
            m_searchTerms = foldTerms(query);
        });
    }
    emit filterChanged();
}

void ConversationSharedFilterModel::setCategory(const QString& category) {
    if (m_category == category) return;
    m_category = category;
    const SharedCategory shown = ConversationSharedModel::categoryFromString(category);
    if (shown != m_categoryEnum) changeFilter([&]() { m_categoryEnum = shown; });
    emit filterChanged();
}

int ConversationSharedFilterModel::sourceCount() const {
    const ConversationSharedItem* first = m_source ? m_source->itemAtRow(0) : nullptr;
    return first && inCategory(*first) ? m_source->count() : 0;
}

bool ConversationSharedFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
    const ConversationSharedItem* item = m_source && !sourceParent.isValid() ? m_source->itemAtRow(sourceRow) : nullptr;
    return item && inCategory(*item) && matchesSearch(*item);
}

bool ConversationSharedFilterModel::inCategory(const ConversationSharedItem& item) const {
    return m_categoryEnum == SharedCategory::None || item.category == m_categoryEnum;
}

bool ConversationSharedFilterModel::matchesSearch(const ConversationSharedItem& item) const {
    if (m_foldedQuery.isEmpty()) return true;
    if (m_searchTerms.isEmpty() ? item.foldedSearch.contains(m_foldedQuery) : containsAllTerms(item.foldedSearch, m_searchTerms)) return true;
    if (item.category != SharedCategory::Media) return false;
    if (item.isVideo()) return m_foldedQuery == QLatin1String("video") || m_foldedQuery == QLatin1String("clip");
    return m_foldedQuery == QLatin1String("anh") || m_foldedQuery == QLatin1String("photo") || m_foldedQuery == QLatin1String("image");
}

void ConversationSharedFilterModel::syncCount() {
    CountedProxyModel::syncCount();
    const int current = sourceCount();
    if (m_sourceCount == current) return;
    m_sourceCount = current;
    emit sourceCountChanged();
}

}
