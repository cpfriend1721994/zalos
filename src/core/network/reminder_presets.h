#pragma once

#include "base/text_fold.h"
#include "platform/language.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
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
    return leftWhole(title, kMaxLength - 1) + QChar(0x2026);
}

inline constexpr Platform::PhrasePair kRepeatNames[] = {
    {"Không lặp", "No repeat"}, {"Hàng ngày", "Daily"}, {"Hàng tuần", "Weekly"}, {"Hàng tháng", "Monthly"}};

inline QStringList repeatNames() {
    QStringList names;
    for (const Platform::PhrasePair& name : kRepeatNames) names << name.now();
    return names;
}

inline QString repeatText(int repeat) {
    return repeat > 0 && repeat < int(std::size(kRepeatNames)) ? kRepeatNames[repeat].now() : QString();
}

inline QString defaultEmoji() {
    return QStringLiteral("⏰");
}

}
