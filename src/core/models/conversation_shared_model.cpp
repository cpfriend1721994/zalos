#include "conversation_shared_model.h"

#include "base/byte_format.h"
#include "base/text_fold.h"

#include <QDateTime>
#include <QLocale>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr double kSharedEpochFloorMs = 946684800000.0;

struct DiffEntry {
    QString id;
    ConversationSharedItem item;
};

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

void setCategoryOnItem(ConversationSharedItem& item, const QString& normCat) {
    const SharedCategory cat = ConversationSharedModel::categoryFromString(normCat);
    item.category = cat;
    if (cat == SharedCategory::None && !normCat.isEmpty()) {
        item.ensureExtra().customCategory = normCat;
    } else if (item.extra) {
        item.extra->customCategory.clear();
    }
}

void setMessageTypeOnItem(ConversationSharedItem& item, const QString& normType) {
    const SharedMessageType type = ConversationSharedModel::messageTypeFromString(normType);
    item.messageType = type;
    if (type == SharedMessageType::None && !normType.isEmpty()) {
        item.ensureExtra().customMessageType = normType;
    } else if (item.extra) {
        item.extra->customMessageType.clear();
    }
}

void finalizeItem(ConversationSharedItem& item, const QString& preFoldedName = QString()) {
    const QString normCat = ConversationSharedModel::normalizeCategory(item.categoryName());
    setCategoryOnItem(item, normCat);

    if (item.title.isEmpty() && item.category == SharedCategory::Links) item.title = item.url;
    if (item.category == SharedCategory::Members && item.roleText().isEmpty()) {
        item.ensureExtra().role = QStringLiteral("member");
    }

    QString msgType = item.messageTypeName().trimmed().toLower();
    if (msgType == QLatin1String("photo")) msgType = QStringLiteral("image");
    item.setVideo(item.isVideo() || msgType == QLatin1String("video"));
    if (msgType.isEmpty() || msgType == QLatin1String("media")) {
        switch (item.category) {
        case SharedCategory::Media:
            msgType = item.isVideo() ? QStringLiteral("video") : QStringLiteral("image");
            break;
        case SharedCategory::Files:
            msgType = QStringLiteral("file");
            break;
        case SharedCategory::Links:
            msgType = QStringLiteral("link");
            break;
        case SharedCategory::Reminders:
            msgType = QStringLiteral("reminder");
            break;
        case SharedCategory::Members:
            msgType = QStringLiteral("member");
            break;
        case SharedCategory::None:
            break;
        }
    }
    setMessageTypeOnItem(item, msgType);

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

ConversationSharedItem buildFromMap(const QVariantMap& map, const QString& defaultCategory, bool forceCategory = false) {
    ConversationSharedItem item;

    QString cat = forceCategory
        ? ConversationSharedModel::normalizeCategory(defaultCategory)
        : ConversationSharedModel::normalizeCategory(map.value(QStringLiteral("category")).toString());
    if (cat.isEmpty()) cat = ConversationSharedModel::normalizeCategory(map.value(QStringLiteral("tab")).toString());
    if (cat.isEmpty() && !defaultCategory.isEmpty()) cat = ConversationSharedModel::normalizeCategory(defaultCategory);
    if (cat.isEmpty()) {
        const QString rawType = map.value(QStringLiteral("messageType")).toString().trimmed().toLower();
        const QString itemType = rawType.isEmpty()
            ? map.value(QStringLiteral("itemType")).toString().trimmed().toLower()
            : rawType;
        if (itemType == QLatin1String("image") || itemType == QLatin1String("video")
            || itemType == QLatin1String("media") || itemType == QLatin1String("photo")) {
            cat = QStringLiteral("media");
        } else if (itemType == QLatin1String("file")) {
            cat = QStringLiteral("files");
        } else if (itemType == QLatin1String("link")) {
            cat = QStringLiteral("links");
        } else if (itemType == QLatin1String("reminder")) {
            cat = QStringLiteral("reminders");
        } else if (itemType == QLatin1String("member")) {
            cat = QStringLiteral("members");
        } else if (map.contains(QStringLiteral("startTime"))) {
            cat = QStringLiteral("reminders");
        } else if (map.contains(QStringLiteral("role")) || map.contains(QStringLiteral("isMe"))) {
            cat = QStringLiteral("members");
        } else if (map.contains(QStringLiteral("isVideo"))) {
            cat = QStringLiteral("media");
        } else if (map.contains(QStringLiteral("fileSize"))) {
            cat = QStringLiteral("files");
        } else if (map.contains(QStringLiteral("url")) || map.contains(QStringLiteral("href"))) {
            cat = QStringLiteral("links");
        }
    }

    setCategoryOnItem(item, cat);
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
    setMessageTypeOnItem(item, rawMsgType.trimmed().toLower());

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
        && a.fileSizeTextValue() == b.fileSizeTextValue()
        && a.categoryName() == b.categoryName()
        && a.messageTypeName() == b.messageTypeName();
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
    if (a.category != b.category || a.categoryName() != b.categoryName()) roles << ConversationSharedModel::CategoryRole;
    if (a.messageType != b.messageType || a.messageTypeName() != b.messageTypeName()) {
        roles << ConversationSharedModel::MessageTypeRole;
    }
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

QVector<int> diffEntryRoles(const DiffEntry& a, const DiffEntry& b) {
    return diffItemRoles(a.item, b.item);
}

QString compositeDiffKey(const ConversationSharedItem& item) {
    if (item.id.isEmpty()) return {};
    return item.categoryName() + QChar(0x1F) + item.id;
}

}

QString ConversationSharedItem::categoryName() const {
    if (category == SharedCategory::None && extra) return extra.constData()->customCategory;
    return ConversationSharedModel::categoryToString(category);
}

QString ConversationSharedItem::messageTypeName() const {
    if (messageType == SharedMessageType::None && extra) return extra.constData()->customMessageType;
    return ConversationSharedModel::messageTypeToString(messageType);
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
        return item.categoryName();
    case MessageTypeRole:
        return item.messageTypeName();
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
    const QString normCat = normalizeCategory(category);
    QVector<ConversationSharedItem> next;
    next.reserve(items.size());
    for (const QVariant& entry : items) {
        next.append(buildFromMap(entry.toMap(), normCat, true));
    }
    setCategoryTypedItems(normCat, std::move(next));
}

void ConversationSharedModel::clear() {
    if (m_items.isEmpty()) return;
    beginResetModel();
    m_items.clear();
    m_categoryCounts.fill(0);
    m_customCategoryCounts.clear();
    endResetModel();
    emit countChanged();
    emit categoryCountsChanged();
    if (m_hasLinkPreviews) {
        m_hasLinkPreviews = false;
        emit linkPreviewsChanged();
    }
}

int ConversationSharedModel::countForCategory(const QString& category) const {
    const QString normCat = normalizeCategory(category);
    if (normCat.isEmpty() || normCat == QLatin1String("all")) return int(m_items.size());
    const SharedCategory cat = categoryFromString(normCat);
    if (cat != SharedCategory::None) return m_categoryCounts[size_t(cat)];
    return m_customCategoryCounts.value(normCat, 0);
}

template <typename Entry>
ListDiffOps<Entry> ConversationSharedModel::mirrorOps(int start, const QVector<Entry>& cur) {
    const int oldCount = int(cur.size());
    ListDiffOps<Entry> ops;
    ops.reset = [this, start, oldCount](QVector<Entry>&& value) {
        if (start == 0 && oldCount == int(m_items.size())) {
            beginResetModel();
            m_items.clear();
            m_items.reserve(value.size());
            for (Entry& entry : value) m_items.append(std::move(entry.item));
            updateCategoryCounts();
            endResetModel();
            return;
        }
        beginRemoveRows(QModelIndex(), start, start + oldCount - 1);
        m_items.remove(start, oldCount);
        updateCategoryCounts();
        endRemoveRows();
        if (!value.isEmpty()) {
            beginInsertRows(QModelIndex(), start, start + int(value.size()) - 1);
            m_items.insert(start, value.size(), ConversationSharedItem{});
            for (qsizetype k = 0; k < value.size(); ++k) m_items[start + k] = std::move(value[k].item);
            endInsertRows();
        }
    };
    ops.removeRows = [this, start](int first, int last, const std::function<void()>& mutate) {
        beginRemoveRows(QModelIndex(), start + first, start + last);
        mutate();
        m_items.remove(start + first, last - first + 1);
        endRemoveRows();
    };
    ops.moveRow = [this, start](int from, int to, const std::function<void()>& mutate) {
        beginMoveRows(QModelIndex(), start + from, start + from, QModelIndex(), start + to);
        mutate();
        m_items.move(start + from, start + to);
        endMoveRows();
    };
    ops.insertRows = [this, start, &cur](int first, int last, const std::function<void()>& mutate) {
        beginInsertRows(QModelIndex(), start + first, start + last);
        mutate();
        const int count = last - first + 1;
        m_items.insert(start + first, count, ConversationSharedItem{});
        for (int k = 0; k < count; ++k) m_items[start + first + k] = cur.at(first + k).item;
        endInsertRows();
    };
    ops.changed = [this, start, &cur](int row, const QVector<int>& roles) {
        m_items[start + row] = cur.at(row).item;
        emit dataChanged(index(start + row), index(start + row), roles);
    };
    return ops;
}

void ConversationSharedModel::setCategoryTypedItems(const QString& category, QVector<ConversationSharedItem> items) {
    const QString normCat = normalizeCategory(category);
    if (normCat.isEmpty()) return;
    const SharedCategory catEnum = categoryFromString(normCat);
    for (ConversationSharedItem& item : items) {
        setCategoryOnItem(item, normCat);
        finalizeItem(item);
    }

    auto sameCategory = [&](const ConversationSharedItem& item) {
        return catEnum != SharedCategory::None ? (item.category == catEnum) : (item.categoryName() == normCat);
    };

    int start = -1;
    int oldCount = 0;
    bool contiguous = true;
    for (int i = 0; i < m_items.size(); ++i) {
        if (sameCategory(m_items.at(i))) {
            if (start < 0) start = i;
            else if (i != start + oldCount) {
                contiguous = false;
                break;
            }
            ++oldCount;
        }
    }

    if (!contiguous) {
        QVector<ConversationSharedItem> nextAll;
        nextAll.reserve(m_items.size() - oldCount + items.size());
        for (const ConversationSharedItem& existing : std::as_const(m_items)) {
            if (!sameCategory(existing)) nextAll.append(existing);
        }
        nextAll.append(items);
        publishAll(std::move(nextAll));
        return;
    }

    if (oldCount == items.size()) {
        bool equal = true;
        for (int i = 0; i < oldCount; ++i) {
            if (!sameItem(m_items.at(start + i), items.at(i))) {
                equal = false;
                break;
            }
        }
        if (equal) return;
    }

    const int prevTotal = int(m_items.size());
    const int prevCatCount = oldCount;

    if (oldCount == 0 && !items.isEmpty()) {
        const int insertAt = int(m_items.size());
        beginInsertRows(QModelIndex(), insertAt, insertAt + int(items.size()) - 1);
        m_items.append(items);
        updateCategoryCounts();
        endInsertRows();
    } else if (items.isEmpty() && oldCount > 0) {
        beginRemoveRows(QModelIndex(), start, start + oldCount - 1);
        m_items.remove(start, oldCount);
        updateCategoryCounts();
        endRemoveRows();
    } else {
        QVector<DiffEntry> curSlice;
        curSlice.reserve(oldCount);
        for (int i = 0; i < oldCount; ++i) {
            const ConversationSharedItem& item = m_items.at(start + i);
            curSlice.append({item.id, item});
        }
        QVector<DiffEntry> nextSlice;
        nextSlice.reserve(items.size());
        for (ConversationSharedItem& item : items) {
            QString key = item.id;
            nextSlice.append({std::move(key), std::move(item)});
        }

        const ListDiffOps<DiffEntry> ops = mirrorOps(start, curSlice);
        applyKeyedListDiff(curSlice, std::move(nextSlice), diffEntryRoles, ops);
        updateCategoryCounts();
    }

    if (int(m_items.size()) != prevTotal) emit countChanged();
    if (countForCategory(normCat) != prevCatCount) emit categoryCountsChanged();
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

QString ConversationSharedModel::normalizeCategory(QStringView category) {
    const SharedCategory cat = categoryFromString(category);
    if (cat != SharedCategory::None) return categoryToString(cat);
    return category.trimmed().toString().toLower();
}

QString ConversationSharedModel::formatFileSizeText(double bytes) {
    if (bytes <= 0.0) return {};
    return formatByteCount(bytes);
}

QString ConversationSharedModel::formatTimestampText(double timestampMs) {
    if (timestampMs < kSharedEpochFloorMs) return {};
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
    if (timestampMs < kSharedEpochFloorMs) return {};
    const QDate date = QDateTime::fromMSecsSinceEpoch(qint64(timestampMs)).date();
    if (english) return QLocale(QLocale::English).toString(date, QStringLiteral("MMMM yyyy"));
    return QStringLiteral("Tháng %1, %2").arg(date.month()).arg(date.year());
}

QString ConversationSharedModel::extractExtension(const QString& title, const QString& url) {
    const QString fromTitle = extractExtFromCandidate(title);
    if (!fromTitle.isEmpty()) return fromTitle;
    return extractExtFromCandidate(QUrl(url).fileName());
}

void ConversationSharedModel::publishAll(QVector<ConversationSharedItem> next) {
    if (m_items.size() == next.size()) {
        bool equal = true;
        for (int i = 0; i < m_items.size(); ++i) {
            if (!sameItem(m_items.at(i), next.at(i))) {
                equal = false;
                break;
            }
        }
        if (equal) return;
    }

    const int prevTotal = int(m_items.size());
    const auto prevCounts = m_categoryCounts;
    const QHash<QString, int> prevCustomCounts = m_customCategoryCounts;

    if (m_items.isEmpty() || next.isEmpty()) {
        beginResetModel();
        m_items = std::move(next);
        updateCategoryCounts();
        endResetModel();
    } else {
        QVector<DiffEntry> curEntries;
        curEntries.reserve(m_items.size());
        for (const ConversationSharedItem& item : std::as_const(m_items)) {
            curEntries.append({compositeDiffKey(item), item});
        }
        QVector<DiffEntry> nextEntries;
        nextEntries.reserve(next.size());
        for (ConversationSharedItem& item : next) {
            QString key = compositeDiffKey(item);
            nextEntries.append({std::move(key), std::move(item)});
        }

        ListDiffOps<DiffEntry> ops = mirrorOps(0, curEntries);
        ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
            beginRemoveRows(QModelIndex(), first, last);
            mutate();
            m_items.remove(first, last - first + 1);
            updateCategoryCounts();
            endRemoveRows();
        };
        applyKeyedListDiff(curEntries, std::move(nextEntries), diffEntryRoles, ops);
        updateCategoryCounts();
    }

    if (int(m_items.size()) != prevTotal) emit countChanged();
    if (m_categoryCounts != prevCounts || m_customCategoryCounts != prevCustomCounts) emit categoryCountsChanged();
}

void ConversationSharedModel::updateCategoryCounts() {
    m_categoryCounts.fill(0);
    m_customCategoryCounts.clear();
    bool previews = false;
    for (const ConversationSharedItem& item : std::as_const(m_items)) {
        if (item.category != SharedCategory::None) {
            ++m_categoryCounts[size_t(item.category)];
        } else {
            const QString custom = item.categoryName();
            if (!custom.isEmpty()) ++m_customCategoryCounts[custom];
        }
        if (!previews && item.category == SharedCategory::Links && !item.thumb.isEmpty()) previews = true;
    }
    if (previews != m_hasLinkPreviews) {
        m_hasLinkPreviews = previews;
        emit linkPreviewsChanged();
    }
}

ConversationSharedFilterModel::ConversationSharedFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent) {
    connect(this, &QAbstractItemModel::rowsInserted, this, &ConversationSharedFilterModel::syncCounts);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &ConversationSharedFilterModel::syncCounts);
    connect(this, &QAbstractItemModel::rowsMoved, this, &ConversationSharedFilterModel::syncCounts);
    connect(this, &QAbstractItemModel::modelReset, this, &ConversationSharedFilterModel::syncCounts);
    connect(this, &QAbstractItemModel::layoutChanged, this, &ConversationSharedFilterModel::syncCounts);
}

void ConversationSharedFilterModel::setSource(ConversationSharedModel* source) {
    if (m_sharedSource.data() == source && sourceModel() == source) return;
    setSourceModel(source);
}

void ConversationSharedFilterModel::setSourceModel(QAbstractItemModel* model) {
    ConversationSharedModel* nextShared = qobject_cast<ConversationSharedModel*>(model);
    if (sourceModel() == model && m_sharedSource.data() == nextShared) return;

    for (const QMetaObject::Connection& conn : std::as_const(m_sourceConnections)) {
        disconnect(conn);
    }
    m_sourceConnections.clear();

    const bool sharedChanged = (m_sharedSource.data() != nextShared);
    m_sharedSource = nextShared;
    m_limitedRows = computeLimitedRowsFor(model, nextShared);

    QSortFilterProxyModel::setSourceModel(model);

    if (model) {
        m_sourceConnections.append(connect(model, &QAbstractItemModel::rowsInserted,
                                           this, &ConversationSharedFilterModel::onSourceStructureChanged));
        m_sourceConnections.append(connect(model, &QAbstractItemModel::rowsRemoved,
                                           this, &ConversationSharedFilterModel::onSourceStructureChanged));
        m_sourceConnections.append(connect(model, &QAbstractItemModel::rowsMoved,
                                           this, &ConversationSharedFilterModel::onSourceStructureChanged));
        m_sourceConnections.append(connect(model, &QAbstractItemModel::modelReset,
                                           this, &ConversationSharedFilterModel::onSourceStructureChanged));
        m_sourceConnections.append(connect(model, &QAbstractItemModel::layoutChanged,
                                           this, &ConversationSharedFilterModel::onSourceStructureChanged));
        m_sourceConnections.append(connect(model, &QAbstractItemModel::dataChanged,
                                           this, &ConversationSharedFilterModel::onSourceDataChanged));
    }

    syncCounts();
    if (sharedChanged) emit sourceChanged();
}

void ConversationSharedFilterModel::setSearchQuery(const QString& query) {
    if (m_searchQuery == query) return;
    const QString trimmed = query.trimmed();
    const QString folded = foldForSearch(trimmed);
    const QStringList terms = foldTerms(trimmed);
    if (trimmed == m_trimmedQuery && folded == m_foldedQuery && terms == m_searchTerms) {
        m_searchQuery = query;
        emit filterChanged();
        return;
    }
    applyFilterChange([&]() {
        m_searchQuery = query;
        m_trimmedQuery = trimmed;
        m_foldedQuery = folded;
        m_searchTerms = terms;
    });
    emit filterChanged();
}

void ConversationSharedFilterModel::setCategory(const QString& category) {
    const QString norm = ConversationSharedModel::normalizeCategory(category);
    if (m_category == category && m_normCategory == norm) return;
    if (m_normCategory == norm) {
        m_category = category;
        emit filterChanged();
        return;
    }
    applyFilterChange([&]() {
        m_category = category;
        m_normCategory = norm;
        m_categoryEnum = ConversationSharedModel::categoryFromString(norm);
    });
    emit filterChanged();
}

void ConversationSharedFilterModel::setTab(const QString& tab) {
    const QString norm = tab.trimmed().toLower();
    if (m_tab == tab && m_normTab == norm) return;
    if (m_normTab == norm) {
        m_tab = tab;
        emit filterChanged();
        return;
    }
    applyFilterChange([&]() {
        m_tab = tab;
        m_normTab = norm;
    });
    emit filterChanged();
}

void ConversationSharedFilterModel::setMaxCount(int maxCount) {
    const int clamped = maxCount > 0 ? maxCount : 0;
    if (m_maxCount == clamped) return;
    applyFilterChange([&]() {
        m_maxCount = clamped;
    });
    emit filterChanged();
}

int ConversationSharedFilterModel::sourceCount() const {
    return computeSourceCount();
}

bool ConversationSharedFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
    if (sourceParent.isValid()) return false;
    if (m_maxCount > 0) return m_limitedRows.contains(sourceRow);
    return matchesRowFor(sourceModel(), m_sharedSource.data(), sourceRow);
}

void ConversationSharedFilterModel::onSourceStructureChanged() {
    if (m_maxCount > 0) {
        applyFilterChange([]() {});
    } else {
        syncCounts();
    }
}

void ConversationSharedFilterModel::onSourceDataChanged(const QModelIndex&, const QModelIndex&, const QList<int>&) {
    if (m_maxCount > 0) {
        QSet<int> next = computeLimitedRowsFor(sourceModel(), m_sharedSource.data());
        if (next != m_limitedRows) {
            applyFilterChange([&]() { m_limitedRows = std::move(next); });
            return;
        }
    }
    syncCounts();
}

bool ConversationSharedFilterModel::matchesCategoryAndTabFor(const QAbstractItemModel* model,
                                                             const ConversationSharedModel* shared,
                                                             int sourceRow) const {
    SharedCategory catEnum = SharedCategory::None;
    SharedMessageType msgTypeEnum = SharedMessageType::None;
    QString cat;
    bool isVideo = false;
    if (shared) {
        const ConversationSharedItem* item = shared->itemAtRow(sourceRow);
        if (!item) return false;
        catEnum = item->category;
        msgTypeEnum = item->messageType;
        isVideo = item->isVideo();
        if (catEnum == SharedCategory::None) cat = item->categoryName();
    } else if (model) {
        const QModelIndex idx = model->index(sourceRow, 0);
        cat = ConversationSharedModel::normalizeCategory(
            model->data(idx, ConversationSharedModel::CategoryRole).toString());
        catEnum = ConversationSharedModel::categoryFromString(cat);
        const QString msgType = model->data(idx, ConversationSharedModel::MessageTypeRole).toString().trimmed().toLower();
        msgTypeEnum = ConversationSharedModel::messageTypeFromString(msgType);
        isVideo = model->data(idx, ConversationSharedModel::IsVideoRole).toBool()
            || msgTypeEnum == SharedMessageType::Video;
    } else {
        return false;
    }

    if (!m_normCategory.isEmpty() && m_normCategory != QLatin1String("all")) {
        if (m_categoryEnum != SharedCategory::None) {
            if (catEnum != m_categoryEnum) return false;
        } else {
            const QString actualCat = catEnum != SharedCategory::None
                ? ConversationSharedModel::categoryToString(catEnum)
                : cat;
            if (actualCat != m_normCategory) return false;
        }
    }

    if (!m_normTab.isEmpty() && m_normTab != QLatin1String("all")) {
        if (m_normTab == QLatin1String("image") || m_normTab == QLatin1String("photo")) {
            if (isVideo || (catEnum != SharedCategory::Media && msgTypeEnum != SharedMessageType::Image)) return false;
        } else if (m_normTab == QLatin1String("video")) {
            if (!isVideo && msgTypeEnum != SharedMessageType::Video) return false;
        } else {
            const SharedCategory tabCatEnum = ConversationSharedModel::categoryFromString(m_normTab);
            if (tabCatEnum != SharedCategory::None) {
                if (catEnum != tabCatEnum) return false;
            } else {
                const QString tabCat = ConversationSharedModel::normalizeCategory(m_normTab);
                const QString actualCat = catEnum != SharedCategory::None
                    ? ConversationSharedModel::categoryToString(catEnum)
                    : cat;
                if (actualCat != tabCat) return false;
            }
        }
    }

    return true;
}

bool ConversationSharedFilterModel::matchesRowFor(const QAbstractItemModel* model,
                                                  const ConversationSharedModel* shared,
                                                  int sourceRow) const {
    if (!matchesCategoryAndTabFor(model, shared, sourceRow)) return false;
    if (m_trimmedQuery.isEmpty()) return true;
    if (m_searchTerms.isEmpty() && m_foldedQuery.isEmpty()) return true;

    SharedCategory catEnum = SharedCategory::None;
    bool isVideo = false;
    QString folded;
    if (shared) {
        const ConversationSharedItem* item = shared->itemAtRow(sourceRow);
        if (!item) return false;
        catEnum = item->category;
        isVideo = item->isVideo();
        folded = item->foldedSearch;
    } else if (model) {
        const QModelIndex idx = model->index(sourceRow, 0);
        catEnum = ConversationSharedModel::categoryFromString(
            model->data(idx, ConversationSharedModel::CategoryRole).toString());
        isVideo = model->data(idx, ConversationSharedModel::IsVideoRole).toBool();
        const QString title = model->data(idx, ConversationSharedModel::TitleRole).toString();
        const QString url = model->data(idx, ConversationSharedModel::UrlRole).toString();
        const QString sender = model->data(idx, ConversationSharedModel::SenderRole).toString();
        const QString id = model->data(idx, ConversationSharedModel::IdRole).toString();
        const QString name = model->data(idx, ConversationSharedModel::NameRole).toString();
        folded = foldForSearch(title + QLatin1Char(' ') + url + QLatin1Char(' ') + sender
                               + QLatin1Char(' ') + id + QLatin1Char(' ') + name);
    } else {
        return false;
    }

    if (!m_searchTerms.isEmpty() && containsAllTerms(folded, m_searchTerms)) return true;
    if (m_searchTerms.isEmpty() && folded.contains(m_foldedQuery)) return true;

    if (catEnum == SharedCategory::Media) {
        if (isVideo && (m_foldedQuery == QLatin1String("video") || m_foldedQuery == QLatin1String("clip"))) {
            return true;
        }
        if (!isVideo && (m_foldedQuery == QLatin1String("anh") || m_foldedQuery == QLatin1String("photo")
                         || m_foldedQuery == QLatin1String("image"))) {
            return true;
        }
    }

    return false;
}

QSet<int> ConversationSharedFilterModel::computeLimitedRowsFor(const QAbstractItemModel* model,
                                                               const ConversationSharedModel* shared) const {
    QSet<int> accepted;
    if (m_maxCount <= 0 || !model) return accepted;
    const int total = model->rowCount();
    accepted.reserve(std::min(m_maxCount, total));
    for (int row = 0; row < total; ++row) {
        if (matchesRowFor(model, shared, row)) {
            accepted.insert(row);
            if (int(accepted.size()) >= m_maxCount) break;
        }
    }
    return accepted;
}

int ConversationSharedFilterModel::computeSourceCount() const {
    const QAbstractItemModel* model = sourceModel();
    if (!model) return 0;
    if (m_sharedSource && (m_normTab.isEmpty() || m_normTab == QLatin1String("all"))) {
        if (m_normCategory.isEmpty() || m_normCategory == QLatin1String("all")) {
            return m_sharedSource->count();
        }
        return m_sharedSource->countForCategory(m_normCategory);
    }
    const int total = model->rowCount();
    int matched = 0;
    for (int row = 0; row < total; ++row) {
        if (matchesCategoryAndTabFor(model, m_sharedSource.data(), row)) ++matched;
    }
    return matched;
}

void ConversationSharedFilterModel::syncCounts() {
    const int nextCount = rowCount();
    if (nextCount != m_lastCount) {
        m_lastCount = nextCount;
        emit countChanged();
    }
    const int nextSource = computeSourceCount();
    if (nextSource != m_lastSourceCount) {
        m_lastSourceCount = nextSource;
        emit sourceCountChanged();
    }
}

template <typename Fn>
void ConversationSharedFilterModel::applyFilterChange(Fn&& update) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    beginFilterChange();
    update();
    m_limitedRows = computeLimitedRowsFor(sourceModel(), m_sharedSource.data());
    endFilterChange(QSortFilterProxyModel::Direction::Rows);
#else
    update();
    m_limitedRows = computeLimitedRowsFor(sourceModel(), m_sharedSource.data());
    invalidateRowsFilter();
#endif
    syncCounts();
}

}
