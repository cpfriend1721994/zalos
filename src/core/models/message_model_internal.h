#pragma once

#include "base/media_caption.h"
#include "models/message_merge.h"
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
    if (item.type() != MessageType::Image && item.type() != MessageType::Video) return item.text;
    if (item.captionCache == 0) return {};
    const QString caption = Zalos::Core::sanitizeMediaCaption(item.text, {item.mediaUrl(), item.href()});
    item.captionCache = caption.isEmpty() ? 0 : 1;
    return caption;
}

inline bool earlier(const MessageItem& a, const MessageItem& b) {
    return a.ts < b.ts;
}

inline QString displayMessageType(const MessageItem& item) {
    if (item.type() != MessageType::Text && item.type() != MessageType::Call) return item.messageType();
    const QString text = item.text.trimmed();
    const bool groupEnded = text == QStringLiteral("Cuộc gọi nhóm đã kết thúc")
        || text.compare(QStringLiteral("Group call ended"), Qt::CaseInsensitive) == 0
        || text.compare(QStringLiteral("Group call end"), Qt::CaseInsensitive) == 0;
    if (groupEnded && (item.type() == MessageType::Text
                       || (item.type() == MessageType::Call && item.extra().value(QStringLiteral("group")).toBool())))
        return QStringLiteral("system");
    return item.messageType();
}

template <typename Fn>
void updateItem(QHash<QString, QVector<MessageItem>>& store, QVector<MessageItem>& visible,
                const StringMap<int>& activeRowById, const QString& currentConv,
                const QString& convId, const QString& msgId, Fn fn, MessageModel* model, const QList<int>& roles) {
    if (currentConv != convId) {
        auto it = store.find(convId);
        if (it == store.end()) return;
        for (auto& m : *it) {
            if (m.id == msgId) {
                fn(m);
                m.invalidateDerived();
                break;
            }
        }
        return;
    }
    const int row = denseValue(activeRowById, msgId, -1);
    if (row >= 0 && row < visible.size()) {
        fn(visible[row]);
        visible[row].invalidateDerived();
        model->resetRunStarts(row);
        model->emitRows(model->index(row), model->index(row), roles);
        if (roles.contains(MessageModel::TextRole) || roles.contains(MessageModel::MessageTypeRole)
            || roles.contains(MessageModel::MediaUrlRole) || roles.contains(MessageModel::IsRecalledRole))
            model->refreshRunsAround(row);
    }
}

int itemJumboEmojiSize(const MessageItem& item);

}
