#pragma once

#include "base/epoch_time.h"
#include <QDateTime>
#include <QString>
#include <QStringList>

namespace Zalos::Core::Network {

inline QString messageCopyLine(qint64 tsMs, const QString& sender, const QString& text) {
    QStringList head;
    const qint64 ms = epochMs(tsMs);
    if (ms > 0) {
        const QDateTime when = QDateTime::fromMSecsSinceEpoch(ms);
        if (when.isValid())
            head << QStringLiteral("[") + when.toString(QStringLiteral("dd/MM/yyyy HH:mm")) + QStringLiteral("]");
    }
    const QString name = sender.trimmed();
    if (!name.isEmpty()) head << name + QStringLiteral(":");
    if (head.isEmpty()) return text;
    return head.join(QLatin1Char(' ')) + QStringLiteral(" ") + text;
}

}
