#include "views/message_extra_views.h"

#include <cmath>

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

MediaRunView::MediaRunView(QObject* parent) : QObject(parent) {}

void MediaRunView::setSource(const QVariant& value) {
    m_source = value;
    const QVariantList entries = value.toList();
    m_tiles.resize(this, entries.size());
    for (qsizetype i = 0; i < entries.size(); ++i) m_tiles[i]->setSource(entries.at(i));
    emit changed();
}

qreal MediaRunView::baseWidth() const {
    qreal total = 0.0;
    for (const MediaTileView* tile : m_tiles.active) total += tile->isSticker() ? 130.0 : 150.0;
    return total;
}

QVariantList MediaRunView::tiles() const {
    QVariantList out;
    out.reserve(m_tiles.size());
    for (MediaTileView* tile : m_tiles.active) out.append(QVariant::fromValue<QObject*>(tile));
    return out;
}

MessageExtraView::MessageExtraView(QObject* parent) : QObject(parent) {}

void MessageExtraView::setSource(const QVariant& value) {
    m_source = value;
    m_map = value.toMap();
    refresh();
}

void MessageExtraView::setFallbackStickers(const QVariantList& value) {
    m_fallbackStickers = value;
    refresh();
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
    const QVariantMap map = m_source.toMap();
    m_animatedUrl = textOf(map, QStringLiteral("animatedUrl"));
    m_hasAnimatedUrl = flagOf(map, QStringLiteral("animatedUrl"));
    m_hasReminderEvent = flagOf(map, QStringLiteral("reminderEventId"));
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
