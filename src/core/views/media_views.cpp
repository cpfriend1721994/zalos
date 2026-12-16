#include "views/media_views.h"

#include <cmath>
#include <utility>

namespace Zalos::Core::Views {

namespace {

bool truthy(const QVariant& value) {
    if (!value.isValid() || value.isNull()) return false;
    switch (value.typeId()) {
    case QMetaType::Bool:
        return value.toBool();
    case QMetaType::QString:
        return !value.toString().isEmpty();
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
    case QMetaType::Double:
    case QMetaType::Float: {
        const double number = value.toDouble();
        return number != 0.0 && !std::isnan(number);
    }
    default:
        return true;
    }
}

QString textOf(const QVariantMap& map, const QString& key) {
    const QVariant value = map.value(key);
    return truthy(value) ? value.toString() : QString();
}

bool flagOf(const QVariantMap& map, const QString& key) {
    return truthy(map.value(key));
}

double numberOf(const QVariantMap& map, const QString& key) {
    const QVariant value = map.value(key);
    return truthy(value) ? value.toDouble() : 0.0;
}

int intOr(const QVariantMap& map, const QString& key, int fallback) {
    const QVariant value = map.value(key);
    if (!truthy(value)) return fallback;
    const double number = value.toDouble();
    return std::isfinite(number) ? static_cast<int>(number) : fallback;
}

bool isAnimatedUrl(const QString& url) {
    if (url.isEmpty()) return false;
    qsizetype cut = url.indexOf(QLatin1Char('?'));
    QString clean = cut >= 0 ? url.left(cut) : url;
    cut = clean.indexOf(QLatin1Char('#'));
    if (cut >= 0) clean.truncate(cut);
    clean = clean.toLower();
    return clean.endsWith(QStringLiteral(".gif")) || clean.endsWith(QStringLiteral("_gif"))
        || clean.contains(QStringLiteral("zgif")) || clean.contains(QStringLiteral("zalo-gif"));
}

}

EmojiCellView::EmojiCellView(QObject* parent) : QObject(parent) {}

void EmojiCellView::apply(const QVariantMap& map) {
    m_glyph = textOf(map, QStringLiteral("glyph"));
    m_code = textOf(map, QStringLiteral("code"));
    const QString insert = textOf(map, QStringLiteral("insert"));
    m_insertText = insert.isEmpty() ? m_glyph : insert;
    m_icon = textOf(map, QStringLiteral("icon"));
    emit changed();
}

EmojiRowView::EmojiRowView(QObject* parent) : QObject(parent) {}

void EmojiRowView::apply(const QVariantMap& map) {
    m_isHeader = flagOf(map, QStringLiteral("isHeader"));
    m_nameVi = textOf(map, QStringLiteral("nameVi"));
    m_nameEn = textOf(map, QStringLiteral("nameEn"));
    const QVariantList items = map.value(QStringLiteral("items")).toList();
    m_cells.resize(this, items.size());
    for (qsizetype i = 0; i < items.size(); ++i) m_cells[i]->apply(items.at(i).toMap());
    emit changed();
}

QQmlListProperty<EmojiCellView> EmojiRowView::cells() {
    return m_cells.qmlProperty(this);
}

QString EmojiRowView::insertTextAt(int col) const {
    if (col < 0 || col >= m_cells.size()) return {};
    return m_cells.at(col)->insertText();
}

EmojiRowList::EmojiRowList(QObject* parent) : QObject(parent) {}

void EmojiRowList::setSource(const QVariantList& value) {
    m_source = value;
    m_rows.resize(this, value.size());
    for (qsizetype i = 0; i < value.size(); ++i) m_rows[i]->apply(value.at(i).toMap());
    emit changed();
}

QQmlListProperty<EmojiRowView> EmojiRowList::rows() {
    return m_rows.qmlProperty(this);
}

bool EmojiRowList::isHeaderAt(int row) const {
    if (row < 0 || row >= m_rows.size()) return false;
    return m_rows.at(row)->isHeader();
}

int EmojiRowList::cellCountAt(int row) const {
    if (row < 0 || row >= m_rows.size()) return 0;
    return m_rows.at(row)->cellCount();
}

QString EmojiRowList::insertTextAt(int row, int col) const {
    if (row < 0 || row >= m_rows.size()) return {};
    return m_rows.at(row)->insertTextAt(col);
}

int EmojiRowList::nextContentRow(int start, int step) const {
    if (step == 0) return -1;
    for (int row = start; row >= 0 && row < m_rows.size(); row += step) {
        const EmojiRowView* entry = m_rows.at(row);
        if (!entry->isHeader() && entry->cellCount() > 0) return row;
    }
    return -1;
}

StickerCategoryView::StickerCategoryView(QObject* parent) : QObject(parent) {}

void StickerCategoryView::apply(const QVariantMap& map) {
    m_packId = map.contains(QStringLiteral("id")) ? map.value(QStringLiteral("id")).toInt() : -1;
    m_iconUrl = textOf(map, QStringLiteral("iconUrl"));
    m_name = textOf(map, QStringLiteral("name"));
    emit changed();
}

StickerCategoryList::StickerCategoryList(QObject* parent) : QObject(parent) {}

void StickerCategoryList::setSource(const QVariantList& value) {
    m_source = value;
    m_categories.resize(this, value.size());
    for (qsizetype i = 0; i < value.size(); ++i) m_categories[i]->apply(value.at(i).toMap());
    emit changed();
}

QQmlListProperty<StickerCategoryView> StickerCategoryList::categories() {
    return m_categories.qmlProperty(this);
}

StickerInfoView::StickerInfoView(QObject* parent) : QObject(parent) {}

void StickerInfoView::setSource(const QVariant& value) {
    m_source = value;
    const QVariantMap map = value.toMap();
    m_url = textOf(map, QStringLiteral("url"));
    m_animatedUrl = textOf(map, QStringLiteral("animatedUrl"));
    m_spriteUrl = textOf(map, QStringLiteral("spriteUrl"));
    m_frames = intOr(map, QStringLiteral("frames"), 1);
    m_duration = intOr(map, QStringLiteral("duration"), 100);
    emit changed();
}

ImageViewerEntry::ImageViewerEntry(QObject* parent) : QObject(parent) {}

void ImageViewerEntry::apply(const QVariantMap& map) {
    m_url = textOf(map, QStringLiteral("url"));
    m_thumb = textOf(map, QStringLiteral("thumb"));
    m_isVideo = flagOf(map, QStringLiteral("isVideo"));
    m_isAnimated = !m_isVideo && (flagOf(map, QStringLiteral("animated")) || isAnimatedUrl(m_url));
    m_senderName = textOf(map, QStringLiteral("senderName"));
    m_isMine = flagOf(map, QStringLiteral("isMine"));
    m_ts = numberOf(map, QStringLiteral("ts"));
    emit changed();
}

ImageViewerEntries::ImageViewerEntries(QObject* parent) : QObject(parent) {}

QVariantList ImageViewerEntries::items() const {
    QVariantList out;
    out.reserve(m_items.size());
    for (ImageViewerEntry* entry : m_items.active) out.append(QVariant::fromValue<QObject*>(entry));
    return out;
}

ImageViewerEntry* ImageViewerEntries::at(int index) const {
    if (index < 0 || index >= m_items.size()) return nullptr;
    return m_items.at(index);
}

void ImageViewerEntries::assign(const QVariant& list) {
    const QVariantList entries = list.toList();
    m_items.resize(this, entries.size());
    for (qsizetype i = 0; i < entries.size(); ++i) m_items[i]->apply(entries.at(i).toMap());
    emit changed();
}

void ImageViewerEntries::assignDrawing(const QString& url) {
    m_items.resize(this, 1);
    m_items[0]->apply(QVariantMap{
        {QStringLiteral("msgId"), QString()},
        {QStringLiteral("url"), url},
        {QStringLiteral("thumb"), url},
        {QStringLiteral("isVideo"), false},
        {QStringLiteral("senderName"), QString()},
        {QStringLiteral("isMine"), true},
        {QStringLiteral("ts"), 0},
    });
    emit changed();
}

void ImageViewerEntries::clear() {
    m_items.resize(this, 0);
    emit changed();
}

AnnotationStroke::AnnotationStroke(QObject* parent) : QObject(parent) {}

void AnnotationStroke::start(const QString& type, const QString& color, qreal posX, qreal posY) {
    m_type = type;
    m_color = color;
    if (type == QStringLiteral("pen")) {
        m_points.clear();
        m_points.append(QPointF(posX, posY));
    } else if (type == QStringLiteral("rect")) {
        m_startX = posX;
        m_startY = posY;
        m_x = posX;
        m_y = posY;
    } else if (type == QStringLiteral("arrow")) {
        m_x1 = posX;
        m_y1 = posY;
        m_x2 = posX;
        m_y2 = posY;
    }
}

void AnnotationStroke::startText(const QString& color, const QString& text, qreal posX, qreal posY) {
    m_type = QStringLiteral("text");
    m_color = color;
    m_text = text;
    m_x = posX;
    m_y = posY;
}

void AnnotationStroke::addPoint(qreal posX, qreal posY) {
    if (!m_points.isEmpty()) {
        const QPointF last = m_points.constLast();
        if (qAbs(last.x() - posX) + qAbs(last.y() - posY) < 2) return;
    }
    m_points.append(QPointF(posX, posY));
    emit changed();
}

void AnnotationStroke::dragRect(qreal posX, qreal posY) {
    m_x = qMin(m_startX, posX);
    m_y = qMin(m_startY, posY);
    m_w = qAbs(posX - m_startX);
    m_h = qAbs(posY - m_startY);
    emit changed();
}

void AnnotationStroke::dragArrow(qreal posX, qreal posY) {
    m_x2 = posX;
    m_y2 = posY;
    emit changed();
}

AnnotationStrokes::AnnotationStrokes(QObject* parent) : QObject(parent) {}

AnnotationStroke* AnnotationStrokes::at(int index) const {
    if (index < 0 || index >= m_strokes.size()) return nullptr;
    return m_strokes.at(index);
}

AnnotationStroke* AnnotationStrokes::startStroke(const QString& type, const QString& color, qreal posX, qreal posY) {
    auto* stroke = m_strokes.acquire(this);
    stroke->start(type, color, posX, posY);
    return stroke;
}

void AnnotationStrokes::appendText(const QString& color, const QString& text, qreal posX, qreal posY) {
    auto* stroke = m_strokes.acquire(this);
    stroke->startText(color, text, posX, posY);
    m_strokes.append(stroke);
    emit changed();
}

void AnnotationStrokes::append(AnnotationStroke* stroke) {
    if (!stroke) return;
    m_strokes.append(stroke);
    emit changed();
}

void AnnotationStrokes::removeLast() {
    if (m_strokes.isEmpty()) return;
    m_strokes.popLast();
    emit changed();
}

void AnnotationStrokes::clear() {
    m_strokes.clear();
    emit changed();
}

GifGridModel::GifGridModel(QObject* parent) : QAbstractListModel(parent) {}

int GifGridModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() || !m_active ? 0 : static_cast<int>(m_items.size());
}

QVariant GifGridModel::data(const QModelIndex& index, int role) const {
    if (!m_active || !index.isValid() || index.row() < 0 || index.row() >= m_items.size()) return {};
    const Entry& entry = m_items.at(index.row());
    switch (role) {
    case GifIdRole: return entry.gifId;
    case PreviewRole: return entry.preview;
    case UrlRole: return entry.url;
    case GifWidthRole: return entry.width;
    case GifHeightRole: return entry.height;
    default: return {};
    }
}

QHash<int, QByteArray> GifGridModel::roleNames() const {
    return {{GifIdRole, QByteArrayLiteral("gifId")},
            {PreviewRole, QByteArrayLiteral("preview")},
            {UrlRole, QByteArrayLiteral("url")},
            {GifWidthRole, QByteArrayLiteral("gifWidth")},
            {GifHeightRole, QByteArrayLiteral("gifHeight")}};
}

void GifGridModel::setSource(const QVariantList& value) {
    if (m_source == value) return;
    if (m_active) beginResetModel();
    m_source = value;
    m_items.clear();
    m_items.reserve(value.size());
    for (const QVariant& item : value) {
        const QVariantMap map = item.toMap();
        m_items.append(Entry{
            textOf(map, QStringLiteral("id")),
            textOf(map, QStringLiteral("preview")),
            textOf(map, QStringLiteral("url")),
            intOr(map, QStringLiteral("width"), 0),
            intOr(map, QStringLiteral("height"), 0),
        });
    }
    if (m_active) endResetModel();
    emit sourceChanged();
    if (m_active) emit countChanged();
}

void GifGridModel::setActive(bool active) {
    if (m_active == active) return;
    const int prevCount = count();
    if (!m_items.isEmpty()) beginResetModel();
    m_active = active;
    if (!m_items.isEmpty()) endResetModel();
    emit activeChanged();
    if (prevCount != count()) emit countChanged();
}

StickerGridModel::StickerGridModel(QObject* parent) : QAbstractListModel(parent) {}

int StickerGridModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() || !m_active ? 0 : static_cast<int>(m_items.size());
}

QVariant StickerGridModel::data(const QModelIndex& index, int role) const {
    if (!m_active || !index.isValid() || index.row() < 0 || index.row() >= m_items.size()) return {};
    const Entry& entry = m_items.at(index.row());
    switch (role) {
    case StickerIdRole: return entry.stickerId;
    case CateIdRole: return entry.cateId;
    case StickerTypeRole: return entry.stickerType;
    case UrlRole: return entry.url;
    case AnimatedUrlRole: return entry.animatedUrl;
    case SpriteUrlRole: return entry.spriteUrl;
    case FramesRole: return entry.frames;
    case DurationRole: return entry.duration;
    case StickerTextRole: return entry.stickerText;
    case StickerDataRole: return QVariant::fromValue(entry.raw);
    default: return {};
    }
}

QHash<int, QByteArray> StickerGridModel::roleNames() const {
    return {{StickerIdRole, QByteArrayLiteral("stickerId")},
            {CateIdRole, QByteArrayLiteral("cateId")},
            {StickerTypeRole, QByteArrayLiteral("stickerType")},
            {UrlRole, QByteArrayLiteral("url")},
            {AnimatedUrlRole, QByteArrayLiteral("animatedUrl")},
            {SpriteUrlRole, QByteArrayLiteral("spriteUrl")},
            {FramesRole, QByteArrayLiteral("frames")},
            {DurationRole, QByteArrayLiteral("duration")},
            {StickerTextRole, QByteArrayLiteral("stickerText")},
            {StickerDataRole, QByteArrayLiteral("stickerData")}};
}

void StickerGridModel::setSource(const QVariantList& value) {
    if (m_source == value) return;
    if (m_active) beginResetModel();
    m_source = value;
    m_items.clear();
    m_items.reserve(value.size());
    for (const QVariant& item : value) {
        const QVariantMap map = item.toMap();
        m_items.append(Entry{
            textOf(map, QStringLiteral("id")),
            intOr(map, QStringLiteral("cateId"), 0),
            intOr(map, QStringLiteral("type"), 0),
            textOf(map, QStringLiteral("url")),
            textOf(map, QStringLiteral("animatedUrl")),
            textOf(map, QStringLiteral("spriteUrl")),
            intOr(map, QStringLiteral("frames"), 1),
            intOr(map, QStringLiteral("duration"), 100),
            textOf(map, QStringLiteral("text")),
            map,
        });
    }
    if (m_active) endResetModel();
    emit sourceChanged();
    if (m_active) emit countChanged();
}

void StickerGridModel::setActive(bool active) {
    if (m_active == active) return;
    const int prevCount = count();
    if (!m_items.isEmpty()) beginResetModel();
    m_active = active;
    if (!m_items.isEmpty()) endResetModel();
    emit activeChanged();
    if (prevCount != count()) emit countChanged();
}

QVariantMap StickerGridModel::rawAt(int index) const {
    if (index < 0 || index >= m_items.size()) return {};
    return m_items.at(index).raw;
}

KikiChatModel::KikiChatModel(QObject* parent) : QAbstractListModel(parent) {}

int KikiChatModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
}

QVariant KikiChatModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_entries.size()) return {};
    const Entry& entry = m_entries.at(index.row());
    switch (role) {
    case IsUserRole: return entry.isUser;
    case TextRole: return entry.text;
    case IsNoticeRole: return entry.isNotice;
    case TemplateTitleRole: return entry.templateTitle;
    default: return {};
    }
}

QHash<int, QByteArray> KikiChatModel::roleNames() const {
    return {{IsUserRole, QByteArrayLiteral("isUser")},
            {TextRole, QByteArrayLiteral("text")},
            {IsNoticeRole, QByteArrayLiteral("isNotice")},
            {TemplateTitleRole, QByteArrayLiteral("templateTitle")}};
}

void KikiChatModel::appendMessage(bool isUser, const QString& text, bool isNotice, const QString& templateTitle) {
    const int row = static_cast<int>(m_entries.size());
    beginInsertRows(QModelIndex(), row, row);
    m_entries.append(Entry{isUser, text, isNotice, templateTitle});
    endInsertRows();
    emit countChanged();
}

void KikiChatModel::clear() {
    if (m_entries.isEmpty()) return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}

ChatSearchHitModel::ChatSearchHitModel(QObject* parent) : QAbstractListModel(parent) {}

int ChatSearchHitModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() || !m_active ? 0 : static_cast<int>(m_hits.size());
}

QVariant ChatSearchHitModel::data(const QModelIndex& index, int role) const {
    if (!m_active || !index.isValid() || index.row() < 0 || index.row() >= m_hits.size()) return {};
    const Entry& entry = m_hits.at(index.row());
    switch (role) {
    case MsgIdRole: return entry.msgId;
    case AvatarRole: return entry.avatar;
    case SenderNameRole: return entry.senderName;
    case TextRole: return entry.text;
    case TsRole: return entry.ts;
    default: return {};
    }
}

QHash<int, QByteArray> ChatSearchHitModel::roleNames() const {
    return {{MsgIdRole, QByteArrayLiteral("msgId")},
            {AvatarRole, QByteArrayLiteral("avatar")},
            {SenderNameRole, QByteArrayLiteral("senderName")},
            {TextRole, QByteArrayLiteral("text")},
            {TsRole, QByteArrayLiteral("ts")}};
}

void ChatSearchHitModel::setActive(bool active) {
    if (m_active == active) return;
    const int prevCount = count();
    if (!m_hits.isEmpty()) beginResetModel();
    m_active = active;
    if (!m_hits.isEmpty()) endResetModel();
    emit activeChanged();
    if (prevCount != count()) emit countChanged();
}

void ChatSearchHitModel::setHitsReversed(const QVariantList& hits) {
    if (m_active) beginResetModel();
    m_hits.clear();
    m_msgIds.clear();
    m_hits.reserve(hits.size());
    m_msgIds.reserve(hits.size());
    for (qsizetype i = 0; i < hits.size(); ++i) {
        m_msgIds.append(textOf(hits.at(i).toMap(), QStringLiteral("msgId")));
    }
    for (qsizetype i = hits.size() - 1; i >= 0; --i) {
        const QVariantMap map = hits.at(i).toMap();
        m_hits.append(Entry{
            textOf(map, QStringLiteral("msgId")),
            textOf(map, QStringLiteral("avatar")),
            textOf(map, QStringLiteral("senderName")),
            textOf(map, QStringLiteral("text")),
            numberOf(map, QStringLiteral("ts")),
        });
    }
    if (m_active) endResetModel();
    emit hitsChanged();
    if (m_active) emit countChanged();
}

void ChatSearchHitModel::clear() {
    if (m_hits.isEmpty() && m_msgIds.isEmpty()) return;
    if (m_active) beginResetModel();
    m_hits.clear();
    m_msgIds.clear();
    if (m_active) endResetModel();
    emit hitsChanged();
    if (m_active) emit countChanged();
}

}
