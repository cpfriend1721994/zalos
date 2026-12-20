#pragma once

#include <QDateTime>
#include <QString>
#include <QTime>

namespace Zalos::Core::Network::ReminderPresets {

inline bool isKnown(const QString& key) {
    return key == QLatin1String("tenMinutes") || key == QLatin1String("oneHour")
           || key == QLatin1String("tonight") || key == QLatin1String("tomorrow");
}

inline bool available(const QString& key, const QDateTime& now) {
    if (key == QLatin1String("tonight")) return now.time() < QTime(21, 0);
    return isKnown(key);
}

inline qint64 startMs(const QString& key, const QDateTime& now) {
    if (key == QLatin1String("tenMinutes")) return now.addSecs(10 * 60).toMSecsSinceEpoch();
    if (key == QLatin1String("oneHour")) return now.addSecs(60 * 60).toMSecsSinceEpoch();
    if (key == QLatin1String("tonight")) return QDateTime(now.date(), QTime(21, 0)).toMSecsSinceEpoch();
    return QDateTime(now.date().addDays(1), QTime(8, 0)).toMSecsSinceEpoch();
}

inline QString titleFrom(const QString& text) {
    constexpr qsizetype kMaxLength = 80;
    const QString title = text.simplified();
    if (title.size() <= kMaxLength) return title;
    qsizetype cut = kMaxLength - 1;
    if (title.at(cut - 1).isHighSurrogate()) --cut;
    return title.first(cut) + QChar(0x2026);
}

inline QString defaultEmoji() {
    return QStringLiteral("⏰");
}

}
