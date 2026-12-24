#include "views/message_extra_views.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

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

QVariant objectOrEmpty(const QVariantMap& map, const QString& key) {
    const QVariant value = map.value(key);
    return truthy(value) ? value : QVariant(QVariantMap{});
}

}

StickerEntryView::StickerEntryView(QObject* parent) : QObject(parent) {}

void StickerEntryView::apply(const QVariantMap& map) {
    m_id = textOf(map, QStringLiteral("id"));
    m_numericId = map.value(QStringLiteral("id")).toLongLong();
    m_cateId = map.value(QStringLiteral("cateId")).toLongLong();
    m_type = map.value(QStringLiteral("type")).toInt();
    m_url = textOf(map, QStringLiteral("url"));
    m_name = textOf(map, QStringLiteral("name"));
    emit changed();
}

MediaTileView::MediaTileView(QObject* parent) : QObject(parent) {}

void MediaTileView::setSource(const QVariant& value) {
    m_source = value;
    const QVariantMap map = value.toMap();
    m_msgId = textOf(map, QStringLiteral("msgId"));
    m_messageType = textOf(map, QStringLiteral("messageType"));
    m_mediaUrl = textOf(map, QStringLiteral("mediaUrl"));
    m_animatedUrl = textOf(map, QStringLiteral("animatedUrl"));
    m_href = textOf(map, QStringLiteral("href"));
    m_isSticker = m_messageType == QLatin1String("sticker");
    m_isMine = flagOf(map, QStringLiteral("isMine"));
    m_senderName = textOf(map, QStringLiteral("senderName"));
    m_ts = numberOf(map, QStringLiteral("ts"));
    m_stickerInfo = objectOrEmpty(map, QStringLiteral("sticker"));
    emit changed();
}

QVariantMap MediaTileView::menuInfo() const {
    return QVariantMap{{QStringLiteral("id"), m_msgId},
                       {QStringLiteral("text"), QString()},
                       {QStringLiteral("isMine"), m_isMine},
                       {QStringLiteral("messageType"), m_messageType},
                       {QStringLiteral("url"), m_href.isEmpty() ? m_mediaUrl : m_href}};
}

QVariantList MediaTileView::viewerItems() const {
    return QVariantList{QVariantMap{{QStringLiteral("msgId"), m_msgId},
                                    {QStringLiteral("url"), m_mediaUrl},
                                    {QStringLiteral("thumb"), m_mediaUrl},
                                    {QStringLiteral("senderName"), m_senderName},
                                    {QStringLiteral("isMine"), m_isMine},
                                    {QStringLiteral("ts"), m_ts}}};
}

namespace {

constexpr double kRunGap = 4.0;
constexpr double kStickerSide = 130.0;
constexpr double kNarrowRunWidth = 260.0;
constexpr double kWideRunWidth = 400.0;
constexpr double kNarrowRunAspect = 0.75;
constexpr double kWideRunAspect = 1.5;

double runTargetAspect(double width) {
    const double t = std::clamp((width - kNarrowRunWidth) / (kWideRunWidth - kNarrowRunWidth), 0.0, 1.0);
    return kNarrowRunAspect + (kWideRunAspect - kNarrowRunAspect) * t;
}

std::vector<std::size_t> linearPartition(const std::vector<double>& weights, std::size_t parts) {
    const std::size_t n = weights.size();
    std::vector<double> prefix(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i) prefix[i + 1] = prefix[i] + weights[i];
    const double inf = std::numeric_limits<double>::infinity();
    std::vector<std::vector<double>> best(parts + 1, std::vector<double>(n + 1, inf));
    std::vector<std::vector<std::size_t>> cut(parts + 1, std::vector<std::size_t>(n + 1, 0));
    best[0][0] = 0.0;
    for (std::size_t p = 1; p <= parts; ++p)
        for (std::size_t i = p; i <= n; ++i)
            for (std::size_t j = p - 1; j < i; ++j) {
                const double cost = std::max(best[p - 1][j], prefix[i] - prefix[j]);
                if (cost < best[p][i]) {
                    best[p][i] = cost;
                    cut[p][i] = j;
                }
            }
    std::vector<std::size_t> counts(parts, 0);
    std::size_t end = n;
    for (std::size_t p = parts; p >= 1; --p) {
        const std::size_t start = cut[p][end];
        counts[p - 1] = end - start;
        end = start;
    }
    return counts;
}

struct JustifiedRows {
    std::vector<std::size_t> counts;
    std::vector<double> heights;
    double height{0.0};
};

std::optional<JustifiedRows> justifyRows(const std::vector<double>& aspects, std::size_t parts, double width) {
    JustifiedRows out;
    out.counts = linearPartition(aspects, parts);
    std::size_t start = 0;
    for (std::size_t count : out.counts) {
        double sum = 0.0;
        for (std::size_t i = start; i < start + count; ++i) sum += aspects[i];
        const double span = width - kRunGap * static_cast<double>(count - 1);
        if (span <= 0.0) return std::nullopt;
        const double rowHeight = span / sum;
        out.heights.push_back(rowHeight);
        out.height += rowHeight;
        start += count;
    }
    out.height += kRunGap * static_cast<double>(parts - 1);
    return out;
}

std::optional<JustifiedRows> bestJustifiedRows(const std::vector<double>& aspects, double width, double maxHeight) {
    const double target = runTargetAspect(width);
    std::optional<JustifiedRows> best;
    bool bestFits = false;
    double bestKey = std::numeric_limits<double>::infinity();
    for (std::size_t parts = 1; parts <= aspects.size(); ++parts) {
        auto candidate = justifyRows(aspects, parts, width);
        if (!candidate) continue;
        const bool fits = candidate->height <= maxHeight;
        const double key = fits ? std::abs(std::log(width / candidate->height) - std::log(target)) : candidate->height;
        if (!best || (fits && !bestFits) || (fits == bestFits && key < bestKey)) {
            best = std::move(candidate);
            bestFits = fits;
            bestKey = key;
        }
    }
    return best;
}

struct ComputedRunRow {
    qreal y{0.0};
    qreal width{0.0};
    qreal height{0.0};
    QList<MediaRunCell> cells;
};

struct ComputedRunLayout {
    qreal width{0.0};
    qreal height{0.0};
    QList<ComputedRunRow> rows;
};

double photoAspect(const MediaTileView* tile) {
    const QVariantMap map = tile->source().toMap();
    const double w = map.value(QStringLiteral("mediaW")).toDouble();
    const double h = map.value(QStringLiteral("mediaH")).toDouble();
    if (w <= 0.0 || h <= 0.0) return 1.0;
    return std::min(std::max(w / h, 0.5), 2.0);
}

ComputedRunLayout computeRunLayout(const QList<MediaTileView*>& activeTiles, qreal availableWidth, qreal maxHeight) {
    std::vector<MediaTileView*> photos;
    std::vector<MediaTileView*> stickers;
    for (MediaTileView* tile : activeTiles) (tile->isSticker() ? stickers : photos).push_back(tile);

    const auto stickersPerRow = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::floor((availableWidth + kRunGap) / (kStickerSide + kRunGap))));
    const std::size_t stickerRowCount = (stickers.size() + stickersPerRow - 1) / stickersPerRow;
    const double stickerBlock = stickerRowCount == 0
        ? 0.0
        : static_cast<double>(stickerRowCount) * kStickerSide + static_cast<double>(stickerRowCount - 1) * kRunGap;

    ComputedRunLayout out;
    auto addRow = [&out](QList<MediaRunCell> cells, double rowWidth, double rowHeight) {
        const qreal rowY = out.rows.isEmpty() ? 0.0 : out.height + kRunGap;
        qreal xCursor = 0.0;
        for (MediaRunCell& cell : cells) {
            cell.x = xCursor;
            cell.y = rowY;
            xCursor += cell.width + kRunGap;
        }
        out.rows.append(ComputedRunRow{rowY, rowWidth, rowHeight, std::move(cells)});
        out.width = std::max(out.width, rowWidth);
        out.height = rowY + rowHeight;
    };

    if (!photos.empty()) {
        const double budget = maxHeight - stickerBlock - (stickerRowCount > 0 ? kRunGap : 0.0);
        std::vector<double> aspects;
        aspects.reserve(photos.size());
        for (const MediaTileView* photo : photos) aspects.push_back(photoAspect(photo));
        if (const auto block = bestJustifiedRows(aspects, availableWidth, budget)) {
            std::size_t start = 0;
            for (std::size_t r = 0; r < block->counts.size(); ++r) {
                const std::size_t count = block->counts[r];
                const double rowHeight = block->heights[r];
                QList<MediaRunCell> cells;
                cells.reserve(static_cast<qsizetype>(count));
                double rowWidth = kRunGap * static_cast<double>(count - 1);
                for (std::size_t i = start; i < start + count; ++i) {
                    const double cellWidth = aspects[i] * rowHeight;
                    cells.append(MediaRunCell{0.0, 0.0, cellWidth, rowHeight, photos[i]});
                    rowWidth += cellWidth;
                }
                addRow(std::move(cells), rowWidth, rowHeight);
                start += count;
            }
        }
    }

    for (std::size_t start = 0; start < stickers.size(); start += stickersPerRow) {
        const std::size_t end = std::min(stickers.size(), start + stickersPerRow);
        QList<MediaRunCell> cells;
        cells.reserve(static_cast<qsizetype>(end - start));
        for (std::size_t i = start; i < end; ++i) {
            cells.append(MediaRunCell{0.0, 0.0, kStickerSide, kStickerSide, stickers[i]});
        }
        const double rowWidth = static_cast<double>(end - start) * kStickerSide + static_cast<double>(end - start - 1) * kRunGap;
        addRow(std::move(cells), rowWidth, kStickerSide);
    }

    return out;
}

}

MediaRunView::MediaRunView(QObject* parent) : QObject(parent) {}

void MediaRunView::setSource(const QVariant& value) {
    m_source = value;
    const QVariantList entries = value.toList();
    if (entries.isEmpty() && m_tiles.size() == 0) return;
    m_tiles.resize(this, entries.size());
    for (qsizetype i = 0; i < entries.size(); ++i) m_tiles[i]->setSource(entries.at(i));
    ++m_revision;
    emit changed();
}

MediaRunLayout MediaRunView::flatLayoutRun(qreal availableWidth, qreal maxHeight, bool bubbleRight, int revision) const {
    Q_UNUSED(revision);
    const ComputedRunLayout layout = computeRunLayout(m_tiles.active, availableWidth, maxHeight);
    MediaRunLayout out;
    out.width = layout.width;
    out.height = layout.height;
    qsizetype totalCells = 0;
    for (const ComputedRunRow& row : layout.rows) totalCells += row.cells.size();
    out.cells.reserve(totalCells);
    for (const ComputedRunRow& row : layout.rows) {
        for (MediaRunCell cell : row.cells) {
            if (bubbleRight) cell.x = std::max<qreal>(0.0, out.width - cell.x - cell.width);
            out.cells.append(cell);
        }
    }
    return out;
}

QVariantList MediaRunView::tiles() const {
    QVariantList out;
    out.reserve(m_tiles.size());
    for (MediaTileView* tile : m_tiles.active) out.append(QVariant::fromValue<QObject*>(tile));
    return out;
}

MediaRunLayoutBox::MediaRunLayoutBox(QObject* parent) : QObject(parent) {}

void MediaRunLayoutBox::setRun(MediaRunView* value) {
    if (m_run == value) return;
    if (m_run) disconnect(m_run, nullptr, this, nullptr);
    m_run = value;
    if (m_run) connect(m_run, &MediaRunView::changed, this, &MediaRunLayoutBox::recompute);
    emit changed();
    recompute();
}

void MediaRunLayoutBox::setAvailableWidth(qreal value) {
    if (qFuzzyCompare(m_availableWidth + 1.0, value + 1.0)) return;
    m_availableWidth = value;
    emit changed();
    recompute();
}

void MediaRunLayoutBox::setMaxHeight(qreal value) {
    if (qFuzzyCompare(m_maxHeight + 1.0, value + 1.0)) return;
    m_maxHeight = value;
    emit changed();
    recompute();
}

void MediaRunLayoutBox::setBubbleRight(bool value) {
    if (m_bubbleRight == value) return;
    m_bubbleRight = value;
    emit changed();
    recompute();
}

void MediaRunLayoutBox::setRevision(int value) {
    if (m_revision == value) return;
    m_revision = value;
    emit changed();
    recompute();
}

void MediaRunLayoutBox::recompute() {
    MediaRunLayout next;
    if (m_run && m_availableWidth > 0.0 && m_maxHeight > 0.0) {
        next = m_run->flatLayoutRun(m_availableWidth, m_maxHeight, m_bubbleRight, m_revision);
    }
    if (next == m_layout) return;
    m_layout = std::move(next);
    emit layoutChanged();
}

MessageExtraView::MessageExtraView(QObject* parent) : QObject(parent) {}

void MessageExtraView::setSource(const QVariant& value) {
    const bool wasEmpty = m_map.isEmpty();
    m_source = value;
    m_map = value.toMap();
    if (wasEmpty && m_map.isEmpty()) return;
    refresh();
}

void MessageExtraView::setFallbackStickers(const QVariantList& value) {
    m_fallbackStickers = value;
    if (m_suggestStickers) refresh();
}

QVariantList MessageExtraView::stickerViews() const {
    QVariantList out;
    out.reserve(m_stickerViews.size());
    for (StickerEntryView* entry : m_stickerViews.active) out.append(QVariant::fromValue<QObject*>(entry));
    return out;
}

QString MessageExtraView::waveText() const {
    QString text;
    QVariantList mentions;
    buildWave(text, mentions);
    return text;
}

QVariantList MessageExtraView::waveMentions() const {
    QString text;
    QVariantList mentions;
    buildWave(text, mentions);
    return mentions;
}

void MessageExtraView::buildWave(QString& text, QVariantList& mentions) const {
    for (qsizetype i = 0; i < m_waveIds.size(); ++i) {
        const QString label = QStringLiteral("@") + m_waveNames.value(i).toString();
        mentions.append(QVariantMap{{QStringLiteral("uid"), m_waveIds.value(i).toString()},
                                    {QStringLiteral("pos"), static_cast<int>(text.length())},
                                    {QStringLiteral("len"), static_cast<int>(label.length())}});
        text += label + QLatin1Char(' ');
    }
    text += QStringLiteral(u"\U0001F44B");
}

void MessageExtraView::refresh() {
    const QVariantMap& map = m_map;
    m_animatedUrl = textOf(map, QStringLiteral("animatedUrl"));
    m_hasAnimatedUrl = flagOf(map, QStringLiteral("animatedUrl"));
    m_hasReminderEvent = flagOf(map, QStringLiteral("reminderEventId"));
    m_reminderEventId = textOf(map, QStringLiteral("reminderEventId"));
    m_urgency = static_cast<int>(numberOf(map, QStringLiteral("urgency")));
    m_mediaWidth = numberOf(map, QStringLiteral("mediaW"));
    m_mediaHeight = numberOf(map, QStringLiteral("mediaH"));
    m_recall = textOf(map, QStringLiteral("recall"));
    m_stickerInfo = objectOrEmpty(map, QStringLiteral("sticker"));
    m_suggestStickers = flagOf(map, QStringLiteral("suggestStickers"));
    m_waveIds = map.value(QStringLiteral("waveIds")).toList();
    m_waveNames = map.value(QStringLiteral("waveNames")).toList();
    const QVariantList own = map.value(QStringLiteral("stickers")).toList();
    m_stickers = !own.isEmpty() ? own : (m_suggestStickers ? m_fallbackStickers : QVariantList());
    m_desc = m_suggestStickers && m_stickers.isEmpty() ? QString() : textOf(map, QStringLiteral("desc"));
    m_sharedMsgId = textOf(map, QStringLiteral("sharedMsgId"));
    m_sharedConvId = textOf(map, QStringLiteral("sharedConvId"));
    m_sharedConvName = textOf(map, QStringLiteral("sharedConvName"));
    m_sharedName = textOf(map, QStringLiteral("sharedName"));
    m_sharedAvatar = textOf(map, QStringLiteral("sharedAvatar"));
    m_stickerViews.resize(this, m_stickers.size());
    for (qsizetype i = 0; i < m_stickers.size(); ++i) m_stickerViews[i]->apply(m_stickers.at(i).toMap());
    emit changed();
}

}
