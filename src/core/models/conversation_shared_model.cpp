#include "conversation_shared_model.h"

#include "list_diff.h"
#include "base/byte_format.h"
#include "base/text_fold.h"

#include <QDateTime>
#include <QLocale>
#include <QUrl>

#include <algorithm>
#include <utility>

namespace Zalos::Core::Models {

namespace {

constexpr double kEpochFloorMs = 946684800000.0;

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

void finalizeItem(ConversationSharedItem& item, const QString& preFoldedName = QString()) {
    item.category = ConversationSharedModel::normalizeCategory(item.category);
    if (item.id.isEmpty()) item.id = item.msgId;
    if (item.msgId.isEmpty()) item.msgId = item.id;
    if (item.title.isEmpty()) item.title = item.name;
    if (item.name.isEmpty()) item.name = item.title;
    if (item.title.isEmpty() && item.category == QLatin1String("links")) item.title = item.url;
    if (item.role.isEmpty() && item.category == QLatin1String("members")) {
        item.role = QStringLiteral("member");
    }

    QString msgType = item.messageType.trimmed().toLower();
    if (msgType == QLatin1String("photo")) msgType = QStringLiteral("image");
    item.isVideo = item.isVideo || msgType == QLatin1String("video");
    if (msgType.isEmpty() || msgType == QLatin1String("media")) {
        if (item.category == QLatin1String("media")) {
            msgType = item.isVideo ? QStringLiteral("video") : QStringLiteral("image");
        } else if (item.category == QLatin1String("files")) {
            msgType = QStringLiteral("file");
        } else if (item.category == QLatin1String("links")) {
            msgType = QStringLiteral("link");
        } else if (item.category == QLatin1String("reminders")) {
            msgType = QStringLiteral("reminder");
        } else if (item.category == QLatin1String("members")) {
            msgType = QStringLiteral("member");
        }
    }
    item.messageType = msgType;

    if (item.fileSizeText.isEmpty() && item.fileSize > 0.0) {
        item.fileSizeText = ConversationSharedModel::formatFileSizeText(item.fileSize);
    }

    item.ext = item.ext.trimmed().toLower();
    if (item.ext.isEmpty()
        && (item.category == QLatin1String("files") || item.category == QLatin1String("media")
            || item.messageType == QLatin1String("file") || item.messageType == QLatin1String("image")
            || item.messageType == QLatin1String("video"))) {
        item.ext = ConversationSharedModel::extractExtension(item.title, item.url);
    }

    if (!item.explicitTimeText.isEmpty()) {
        item.timeText = item.explicitTimeText;
    } else if (item.timeText.isEmpty() && item.category != QLatin1String("reminders")) {
        item.timeText = ConversationSharedModel::formatTimestampText(item.timestamp);
    }

    if (item.foldedSearch.isEmpty()) {
        QStringList parts;
        if (item.category == QLatin1String("reminders")) {
            if (!item.title.isEmpty()) parts.append(foldForSearch(item.title));
        } else if (item.category == QLatin1String("members")) {
            if (!preFoldedName.isEmpty()) parts.append(preFoldedName);
            else if (!item.name.isEmpty()) parts.append(foldForSearch(item.name));
            if (!item.id.isEmpty()) parts.append(foldForSearch(item.id));
        } else {
            if (!item.title.isEmpty()) parts.append(foldForSearch(item.title));
            if (!item.url.isEmpty()) parts.append(foldForSearch(item.url));
            if (item.category == QLatin1String("media") && !item.thumb.isEmpty() && item.thumb != item.url) {
                parts.append(foldForSearch(item.thumb));
            }
            if (!item.sender.isEmpty()) parts.append(foldForSearch(item.sender));
            if (!item.ext.isEmpty()) parts.append(foldForSearch(item.ext));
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

    item.category = cat;
    item.id = map.value(QStringLiteral("id")).toString();
    item.msgId = map.value(QStringLiteral("msgId")).toString();
    item.url = map.value(QStringLiteral("url")).toString();
    if (item.url.isEmpty()) item.url = map.value(QStringLiteral("href")).toString();
    item.thumb = map.value(QStringLiteral("thumb")).toString();
    if (item.thumb.isEmpty()) item.thumb = map.value(QStringLiteral("previewThumb")).toString();
    item.avatar = map.value(QStringLiteral("avatar")).toString();
    item.name = map.value(QStringLiteral("name")).toString();
    item.title = map.value(QStringLiteral("title")).toString();
    item.sender = map.value(QStringLiteral("sender")).toString();
    if (item.sender.isEmpty()) item.sender = map.value(QStringLiteral("senderName")).toString();
    item.role = map.value(QStringLiteral("role")).toString();
    item.emoji = map.value(QStringLiteral("emoji")).toString();
    item.creatorUid = map.value(QStringLiteral("creatorUid")).toString();
    item.repeat = map.value(QStringLiteral("repeat")).toInt();
    item.isMe = map.value(QStringLiteral("isMe")).toBool();
    item.isVideo = map.value(QStringLiteral("isVideo")).toBool();
    item.messageType = map.value(QStringLiteral("messageType")).toString();
    if (item.messageType.isEmpty()) item.messageType = map.value(QStringLiteral("itemType")).toString();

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
    item.fileSizeText = map.value(QStringLiteral("fileSizeText")).toString();
    item.ext = map.value(QStringLiteral("ext")).toString();
    item.explicitTimeText = map.value(QStringLiteral("timeText")).toString();
    if (item.explicitTimeText.isEmpty()) item.explicitTimeText = map.value(QStringLiteral("timeStr")).toString();

    finalizeItem(item, map.value(QStringLiteral("foldedName")).toString());
    return item;
}

bool sameItem(const ConversationSharedItem& a, const ConversationSharedItem& b) {
    return a.id == b.id && a.msgId == b.msgId && a.category == b.category
        && a.messageType == b.messageType && a.sender == b.sender && a.title == b.title
        && a.name == b.name && a.url == b.url && a.thumb == b.thumb && a.avatar == b.avatar
        && a.role == b.role && a.emoji == b.emoji && a.creatorUid == b.creatorUid
        && a.ext == b.ext && a.timeText == b.timeText && a.explicitTimeText == b.explicitTimeText
        && a.fileSizeText == b.fileSizeText && a.timestamp == b.timestamp
        && a.fileSize == b.fileSize && a.repeat == b.repeat && a.isVideo == b.isVideo
        && a.isMe == b.isMe && a.foldedSearch == b.foldedSearch;
}

QVector<int> diffItemRoles(const ConversationSharedItem& a, const ConversationSharedItem& b) {
    QVector<int> roles;
    if (a.id != b.id) roles << ConversationSharedModel::IdRole;
    if (a.msgId != b.msgId) roles << ConversationSharedModel::MsgIdRole;
    if (a.category != b.category) roles << ConversationSharedModel::CategoryRole;
    if (a.messageType != b.messageType) roles << ConversationSharedModel::MessageTypeRole;
    if (a.sender != b.sender) roles << ConversationSharedModel::SenderRole;
    if (a.title != b.title) roles << ConversationSharedModel::TitleRole;
    if (a.name != b.name) roles << ConversationSharedModel::NameRole;
    if (a.url != b.url) roles << ConversationSharedModel::UrlRole;
    if (a.thumb != b.thumb) roles << ConversationSharedModel::ThumbRole;
    if (a.avatar != b.avatar) roles << ConversationSharedModel::AvatarRole;
    if (a.role != b.role) roles << ConversationSharedModel::RoleRole;
    if (a.emoji != b.emoji) roles << ConversationSharedModel::EmojiRole;
    if (a.creatorUid != b.creatorUid) roles << ConversationSharedModel::CreatorUidRole;
    if (a.ext != b.ext) roles << ConversationSharedModel::ExtRole;
    if (a.timeText != b.timeText || a.explicitTimeText != b.explicitTimeText || a.timestamp != b.timestamp) {
        roles << ConversationSharedModel::TimeTextRole;
    }
    if (a.fileSize != b.fileSize) roles << ConversationSharedModel::FileSizeRole;
    if (a.fileSizeText != b.fileSizeText) roles << ConversationSharedModel::FileSizeTextRole;
    if (a.timestamp != b.timestamp) {
        roles << ConversationSharedModel::TimestampRole << ConversationSharedModel::StartTimeRole << ConversationSharedModel::MonthTextRole;
    }
    if (a.repeat != b.repeat) roles << ConversationSharedModel::RepeatRole;
    if (a.isVideo != b.isVideo) roles << ConversationSharedModel::IsVideoRole;
    if (a.isMe != b.isMe) roles << ConversationSharedModel::IsMeRole;
    return roles;
}

QVector<int> diffEntryRoles(const DiffEntry& a, const DiffEntry& b) {
    return diffItemRoles(a.item, b.item);
}

QString compositeDiffKey(const ConversationSharedItem& item) {
    if (item.id.isEmpty()) return {};
    return item.category + QChar(0x1F) + item.id;
}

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
    case IdRole: return item.id;
    case MsgIdRole: return item.msgId;
    case CategoryRole: return item.category;
    case MessageTypeRole: return item.messageType;
    case SenderRole: return item.sender;
    case TitleRole: return item.title;
    case NameRole: return item.name;
    case UrlRole: return item.url;
    case ThumbRole: return item.thumb;
    case AvatarRole: return item.avatar;
    case RoleRole: return item.role;
    case EmojiRole: return item.emoji;
    case CreatorUidRole: return item.creatorUid;
    case ExtRole: return item.ext;
    case TimeTextRole:
        if (!item.explicitTimeText.isEmpty()) return item.explicitTimeText;
        if (item.category == QLatin1String("reminders")) return formatDueText(item.timestamp, m_english);
        return item.timeText;
    case FileSizeRole: return item.fileSize;
    case FileSizeTextRole: return item.fileSizeText;
    case TimestampRole:
    case StartTimeRole:
        return item.timestamp;
    case RepeatRole: return item.repeat;
    case IsVideoRole: return item.isVideo;
    case IsMeRole: return item.isMe;
    case MonthTextRole: return formatMonthText(item.timestamp, m_english);
    default: return {};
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
    m_categoryCounts.clear();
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
    return m_categoryCounts.value(normCat, 0);
}

QString ConversationSharedModel::idAt(int row) const {
    if (row < 0 || row >= m_items.size()) return {};
    return m_items.at(row).id;
}

QString ConversationSharedModel::msgIdAt(int row) const {
    if (row < 0 || row >= m_items.size()) return {};
    return m_items.at(row).msgId;
}

QString ConversationSharedModel::urlAt(int row) const {
    if (row < 0 || row >= m_items.size()) return {};
    return m_items.at(row).url;
}

QString ConversationSharedModel::titleAt(int row) const {
    if (row < 0 || row >= m_items.size()) return {};
    return m_items.at(row).title;
}

void ConversationSharedModel::setTypedItems(QVector<ConversationSharedItem> items) {
    for (ConversationSharedItem& item : items) finalizeItem(item);
    publishAll(std::move(items));
}

void ConversationSharedModel::setCategoryTypedItems(const QString& category, QVector<ConversationSharedItem> items) {
    const QString normCat = normalizeCategory(category);
    if (normCat.isEmpty()) return;
    for (ConversationSharedItem& item : items) {
        item.category = normCat;
        finalizeItem(item);
    }

    int start = -1;
    int oldCount = 0;
    bool contiguous = true;
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).category == normCat) {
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
            if (existing.category != normCat) nextAll.append(existing);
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

        ListDiffOps<DiffEntry> ops;
        ops.reset = [this, start, oldCount](QVector<DiffEntry>&& value) {
            if (start == 0 && oldCount == int(m_items.size())) {
                beginResetModel();
                m_items.clear();
                m_items.reserve(value.size());
                for (DiffEntry& entry : value) m_items.append(std::move(entry.item));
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
                updateCategoryCounts();
                endInsertRows();
            }
        };
        ops.removeRows = [this, start](int first, int last, const std::function<void()>& mutate) {
            beginRemoveRows(QModelIndex(), start + first, start + last);
            mutate();
            m_items.remove(start + first, last - first + 1);
            updateCategoryCounts();
            endRemoveRows();
        };
        ops.moveRow = [this, start](int from, int to, const std::function<void()>& mutate) {
            beginMoveRows(QModelIndex(), start + from, start + from, QModelIndex(), start + to);
            mutate();
            m_items.move(start + from, start + to);
            endMoveRows();
        };
        ops.insertRows = [this, start, &curSlice](int first, int last, const std::function<void()>& mutate) {
            beginInsertRows(QModelIndex(), start + first, start + last);
            mutate();
            const int count = last - first + 1;
            m_items.insert(start + first, count, ConversationSharedItem{});
            for (int k = 0; k < count; ++k) m_items[start + first + k] = curSlice.at(first + k).item;
            updateCategoryCounts();
            endInsertRows();
        };
        ops.changed = [this, start, &curSlice](int row, const QVector<int>& roles) {
            m_items[start + row] = curSlice.at(row).item;
            emit dataChanged(index(start + row), index(start + row), roles);
        };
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

QString ConversationSharedModel::normalizeCategory(QStringView category) {
    const QString lower = category.trimmed().toString().toLower();
    if (lower == QLatin1String("reminder") || lower == QLatin1String("reminders")) {
        return QStringLiteral("reminders");
    }
    if (lower == QLatin1String("member") || lower == QLatin1String("members")) {
        return QStringLiteral("members");
    }
    if (lower == QLatin1String("media") || lower == QLatin1String("photo")
        || lower == QLatin1String("image") || lower == QLatin1String("video")) {
        return QStringLiteral("media");
    }
    if (lower == QLatin1String("file") || lower == QLatin1String("files")) {
        return QStringLiteral("files");
    }
    if (lower == QLatin1String("link") || lower == QLatin1String("links")) {
        return QStringLiteral("links");
    }
    return lower;
}

QString ConversationSharedModel::formatFileSizeText(double bytes) {
    if (bytes <= 0.0) return {};
    return formatByteCount(bytes);
}

QString ConversationSharedModel::formatTimestampText(double timestampMs) {
    if (timestampMs < kEpochFloorMs) return {};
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
    if (timestampMs < kEpochFloorMs) return {};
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
    const QHash<QString, int> prevCounts = m_categoryCounts;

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

        ListDiffOps<DiffEntry> ops;
        ops.reset = [this](QVector<DiffEntry>&& value) {
            beginResetModel();
            m_items.clear();
            m_items.reserve(value.size());
            for (DiffEntry& entry : value) m_items.append(std::move(entry.item));
            updateCategoryCounts();
            endResetModel();
        };
        ops.removeRows = [this](int first, int last, const std::function<void()>& mutate) {
            beginRemoveRows(QModelIndex(), first, last);
            mutate();
            m_items.remove(first, last - first + 1);
            updateCategoryCounts();
            endRemoveRows();
        };
        ops.moveRow = [this](int from, int to, const std::function<void()>& mutate) {
            beginMoveRows(QModelIndex(), from, from, QModelIndex(), to);
            mutate();
            m_items.move(from, to);
            endMoveRows();
        };
        ops.insertRows = [this, &curEntries](int first, int last, const std::function<void()>& mutate) {
            beginInsertRows(QModelIndex(), first, last);
            mutate();
            const int count = last - first + 1;
            m_items.insert(first, count, ConversationSharedItem{});
            for (int k = 0; k < count; ++k) m_items[first + k] = curEntries.at(first + k).item;
            updateCategoryCounts();
            endInsertRows();
        };
        ops.changed = [this, &curEntries](int row, const QVector<int>& roles) {
            m_items[row] = curEntries.at(row).item;
            emit dataChanged(index(row), index(row), roles);
        };
        applyKeyedListDiff(curEntries, std::move(nextEntries), diffEntryRoles, ops);
        updateCategoryCounts();
    }

    if (int(m_items.size()) != prevTotal) emit countChanged();
    if (m_categoryCounts != prevCounts) emit categoryCountsChanged();
}

void ConversationSharedModel::updateCategoryCounts() {
    m_categoryCounts.clear();
    bool previews = false;
    for (const ConversationSharedItem& item : std::as_const(m_items)) {
        if (!item.category.isEmpty()) ++m_categoryCounts[item.category];
        if (!previews && item.category == QLatin1String("links") && !item.thumb.isEmpty()) previews = true;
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

QString ConversationSharedFilterModel::idAt(int row) const {
    if (row < 0 || row >= rowCount()) return {};
    return data(index(row, 0), ConversationSharedModel::IdRole).toString();
}

QString ConversationSharedFilterModel::msgIdAt(int row) const {
    if (row < 0 || row >= rowCount()) return {};
    return data(index(row, 0), ConversationSharedModel::MsgIdRole).toString();
}

QString ConversationSharedFilterModel::urlAt(int row) const {
    if (row < 0 || row >= rowCount()) return {};
    return data(index(row, 0), ConversationSharedModel::UrlRole).toString();
}

QString ConversationSharedFilterModel::titleAt(int row) const {
    if (row < 0 || row >= rowCount()) return {};
    return data(index(row, 0), ConversationSharedModel::TitleRole).toString();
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
    QString cat;
    QString msgType;
    bool isVideo = false;
    if (shared) {
        const ConversationSharedItem* item = shared->itemAtRow(sourceRow);
        if (!item) return false;
        cat = item->category;
        msgType = item->messageType;
        isVideo = item->isVideo;
    } else if (model) {
        const QModelIndex idx = model->index(sourceRow, 0);
        cat = ConversationSharedModel::normalizeCategory(
            model->data(idx, ConversationSharedModel::CategoryRole).toString());
        msgType = model->data(idx, ConversationSharedModel::MessageTypeRole).toString().trimmed().toLower();
        isVideo = model->data(idx, ConversationSharedModel::IsVideoRole).toBool()
            || msgType == QLatin1String("video");
    } else {
        return false;
    }

    if (!m_normCategory.isEmpty() && m_normCategory != QLatin1String("all")) {
        if (cat != m_normCategory) return false;
    }

    if (!m_normTab.isEmpty() && m_normTab != QLatin1String("all")) {
        if (m_normTab == QLatin1String("image") || m_normTab == QLatin1String("photo")) {
            if (isVideo || (cat != QLatin1String("media") && msgType != QLatin1String("image"))) return false;
        } else if (m_normTab == QLatin1String("video")) {
            if (!isVideo && msgType != QLatin1String("video")) return false;
        } else {
            const QString tabCat = ConversationSharedModel::normalizeCategory(m_normTab);
            if (cat != tabCat) return false;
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

    QString cat;
    bool isVideo = false;
    QString folded;
    if (shared) {
        const ConversationSharedItem* item = shared->itemAtRow(sourceRow);
        if (!item) return false;
        cat = item->category;
        isVideo = item->isVideo;
        folded = item->foldedSearch;
    } else if (model) {
        const QModelIndex idx = model->index(sourceRow, 0);
        cat = ConversationSharedModel::normalizeCategory(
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

    if (cat == QLatin1String("media")) {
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
