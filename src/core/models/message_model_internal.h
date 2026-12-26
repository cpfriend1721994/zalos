#pragma once

#include "base/media_caption.h"
#include "models/message_model.h"

#include <QDateTime>
#include <cmath>

namespace Zalos::Core::Models::Detail {

inline int scaledPx(int base, qreal scale) {
    return qMax(8, int(std::lround(base * scale)));
}

inline qint64 localDay(const MessageItem& m) {
    if (m.dayCache < 0)
        m.dayCache = static_cast<qint32>(QDateTime::fromMSecsSinceEpoch(m.ts).date().toJulianDay());
    return m.dayCache;
}

inline QString displayText(const MessageItem& item) {
    if (item.messageType != QLatin1String("image") && item.messageType != QLatin1String("video")) return item.text;
    if (item.captionCache == 0) return {};
    const QString caption = Zalos::Core::sanitizeMediaCaption(item.text, {item.mediaUrl, item.href});
    item.captionCache = caption.isEmpty() ? 0 : 1;
    return caption;
}

int itemJumboEmojiSize(const MessageItem& item);

}
