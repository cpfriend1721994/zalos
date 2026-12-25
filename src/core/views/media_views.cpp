#include "views/media_views.h"

#include <algorithm>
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

QVariantList ImageViewerEntries::saveItems(const QList<int>& indexes) const {
    QVariantList out;
    out.reserve(indexes.size());
    QList<int> ordered = indexes;
    std::sort(ordered.begin(), ordered.end());
    for (const int index : std::as_const(ordered)) {
        const ImageViewerEntry* entry = at(index);
        if (!entry || entry->url().isEmpty()) continue;
        out.append(QVariantMap{{QStringLiteral("url"), entry->url()}, {QStringLiteral("isVideo"), entry->isVideo()}});
    }
    return out;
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

ImageViewerState::ImageViewerState(QObject* parent) : QObject(parent), m_entries(new ImageViewerEntries(this)) {
    connect(m_entries, &ImageViewerEntries::changed, this, &ImageViewerState::itemsChanged);
}

void ImageViewerState::setIndex(int value) {
    if (m_index == value) return;
    m_index = value;
    syncCurrent();
    emit indexChanged();
}

bool ImageViewerState::isSelected(int row) const {
    return m_selectedIndexes.contains(row);
}

void ImageViewerState::toggleSelected(int row) {
    if (row < 0 || row >= m_count) return;
    QList<int> next = m_selectedIndexes;
    if (next.removeAll(row) == 0) next.append(row);
    setSelectedIndexes(next);
}

void ImageViewerState::selectAll() {
    QList<int> next;
    next.reserve(m_count);
    for (int row = 0; row < m_count; ++row) next.append(row);
    setSelectedIndexes(next);
}

void ImageViewerState::clearSelection() {
    setSelectedIndexes({});
}

void ImageViewerState::setSelectionMode(bool on) {
    if (m_selectionMode != on) {
        m_selectionMode = on;
        emit selectionModeChanged();
    }
    if (!on) clearSelection();
}

void ImageViewerState::setComposingBackground(const QString& url) {
    if (!m_composing) return;
    m_entries->assignDrawing(url);
    syncCurrent();
}

void ImageViewerState::openDrawing(const QString& blankUrl) {
    setDraftUrl(QString());
    setComposing(false);
    m_entries->assignDrawing(blankUrl);
    showAt(0);
    setComposing(true);
}

void ImageViewerState::show(const QVariant& list, int start) {
    setDraftUrl(QString());
    m_entries->assign(list);
    setComposing(false);
    showAt(start);
}

void ImageViewerState::showDraft(const QString& url) {
    if (url.isEmpty()) return;
    show(QVariantList{QVariantMap{
             {QStringLiteral("url"), url},
             {QStringLiteral("thumb"), url},
             {QStringLiteral("isMine"), true},
         }},
         0);
    setDraftUrl(url);
}

void ImageViewerState::close() {
    setDraftUrl(QString());
    setOpen(false);
    setComposing(false);
    m_entries->clear();
    setSelectionMode(false);
    syncCurrent();
}

void ImageViewerState::showAt(int start) {
    setIndex(std::max(0, std::min(start, m_entries->count() - 1)));
    setSelectionMode(false);
    syncCurrent();
    setOpen(m_entries->count() > 0);
}

void ImageViewerState::syncCurrent() {
    const int total = m_entries->count();
    if (m_count != total) {
        m_count = total;
        emit countChanged();
    }
    const ImageViewerEntry* current = m_entries->at(m_index);
    if (!current) {
        setCurrentUrl(QString());
        setCurrentSenderName(QString());
        setCurrentIsMine(false);
        setCurrentTs(0.0);
        setCurrentIsVideo(false);
        setCurrentIsAnimated(false);
        return;
    }
    if (m_currentIsVideo != current->isVideo()) setCurrentUrl(QString());
    setCurrentIsVideo(current->isVideo());
    setCurrentIsAnimated(current->isAnimated());
    setCurrentSenderName(current->senderName());
    setCurrentIsMine(current->isMine());
    setCurrentTs(current->ts());
    setCurrentUrl(current->url());
}

void ImageViewerState::setOpen(bool value) {
    if (m_open == value) return;
    m_open = value;
    emit openChanged();
}

void ImageViewerState::setComposing(bool value) {
    if (m_composing == value) return;
    m_composing = value;
    emit composingChanged();
}

void ImageViewerState::setDraftUrl(const QString& value) {
    if (m_draftUrl == value) return;
    m_draftUrl = value;
    emit draftUrlChanged();
}

void ImageViewerState::setSelectedIndexes(const QList<int>& value) {
    if (m_selectedIndexes == value) return;
    m_selectedIndexes = value;
    emit selectedIndexesChanged();
}

void ImageViewerState::setCurrentUrl(const QString& value) {
    if (m_currentUrl == value) return;
    m_currentUrl = value;
    emit currentUrlChanged();
}

void ImageViewerState::setCurrentSenderName(const QString& value) {
    if (m_currentSenderName == value) return;
    m_currentSenderName = value;
    emit currentSenderNameChanged();
}

void ImageViewerState::setCurrentIsMine(bool value) {
    if (m_currentIsMine == value) return;
    m_currentIsMine = value;
    emit currentIsMineChanged();
}

void ImageViewerState::setCurrentTs(double value) {
    if (m_currentTs == value) return;
    m_currentTs = value;
    emit currentTsChanged();
}

void ImageViewerState::setCurrentIsVideo(bool value) {
    if (m_currentIsVideo == value) return;
    m_currentIsVideo = value;
    emit currentIsVideoChanged();
}

void ImageViewerState::setCurrentIsAnimated(bool value) {
    if (m_currentIsAnimated == value) return;
    m_currentIsAnimated = value;
    emit currentIsAnimatedChanged();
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

GifGridModel::GifGridModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> GifGridModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::gifId>("gifId"),
        Models::column<&Entry::preview>("preview"),
        Models::column<&Entry::url>("url"),
        Models::column<&Entry::width>("gifWidth"),
        Models::column<&Entry::height>("gifHeight"),
    };
    return kColumns;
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

StickerGridModel::StickerGridModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> StickerGridModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::stickerId>("stickerId"),
        Models::column<&Entry::cateId>("cateId"),
        Models::column<&Entry::stickerType>("stickerType"),
        Models::column<&Entry::url>("url"),
        Models::column<&Entry::animatedUrl>("animatedUrl"),
        Models::column<&Entry::spriteUrl>("spriteUrl"),
        Models::column<&Entry::frames>("frames"),
        Models::column<&Entry::duration>("duration"),
        Models::column<&Entry::stickerText>("stickerText"),
        Models::column<&Entry::raw>("stickerData"),
    };
    return kColumns;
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

KikiChatModel::KikiChatModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> KikiChatModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::isUser>("isUser"),
        Models::column<&Entry::text>("text"),
        Models::column<&Entry::isNotice>("isNotice"),
        Models::column<&Entry::templateTitle>("templateTitle"),
    };
    return kColumns;
}

void KikiChatModel::clear() {
    if (m_entries.isEmpty()) return;
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
}

ChatSearchHitModel::ChatSearchHitModel(QObject* parent) : RowListModel(parent) {}

std::span<const Models::RowColumn> ChatSearchHitModel::columns() const {
    static constexpr Models::RowColumn kColumns[] = {
        Models::column<&Entry::msgId>("msgId"),
        Models::column<&Entry::avatar>("avatar"),
        Models::column<&Entry::senderName>("senderName"),
        Models::column<&Entry::text>("text"),
        Models::column<&Entry::ts>("ts"),
    };
    return kColumns;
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
