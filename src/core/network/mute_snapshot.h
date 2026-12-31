#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSet>
#include <QString>

#include "base/json_view.h"

namespace Zalos::Core::Network::Detail {

struct MuteSnapshot {
    bool valid{false};
    QSet<QString> muted;
    QHash<QString, qint64> until;
};

struct MuteWindow {
    bool muted{false};
    qint64 untilMs{0};
};

inline qint64 normalizeMuteSec(qint64 ts) {
    return ts > 100000000000LL ? ts / 1000 : ts;
}

inline MuteWindow muteWindowFor(qint64 duration, qint64 muteMode, qint64 startTime, qint64 systemTime,
                                qint64 currentTime, qint64 localNowSec) {
    const bool infinite = duration < 0 || muteMode == 2 || muteMode == 3;
    if (infinite) return MuteWindow{true, 0};
    if (duration == 0) return MuteWindow{};
    const qint64 system = systemTime > 0 ? normalizeMuteSec(systemTime) : 0;
    const qint64 start = startTime > 0 ? normalizeMuteSec(startTime) : 0;
    const qint64 current = currentTime > 0 ? normalizeMuteSec(currentTime) : 0;
    qint64 until = 0;
    if (current > 0 && system > 0) until = localNowSec + (duration - (current - system));
    else if (start > 0) until = start + duration;
    else if (system > 0) until = system + duration;
    else until = localNowSec + duration;
    if (until <= localNowSec) return MuteWindow{};
    return MuteWindow{true, until * 1000};
}

inline qint64 jsonInt(const QJsonValue& v) {
    return v.toVariant().toLongLong();
}

inline QString normalizeMuteId(QString id) {
    id = id.trimmed();
    if (id.startsWith(QLatin1String("group_"))) return id.mid(6);
    if (id.size() > 1 && QStringLiteral("gGuU").contains(id.at(0))) {
        bool digits = true;
        for (qsizetype i = 1; i < id.size() && digits; ++i) digits = id.at(i).isDigit();
        if (digits) return id.mid(1);
    }
    return id;
}

inline QString muteEntryId(const QJsonObject& e) {
    for (const char* key : {"id", "toId", "toid", "grid", "groupId"}) {
        const QString id = normalizeMuteId(idOf(e.value(QLatin1String(key))));
        if (!id.isEmpty()) return id;
    }
    return {};
}

inline MuteSnapshot parseMuteSnapshot(const QJsonValue& value, qint64 localNowSec) {
    const QJsonObject obj = jsonObjectOf(value);
    MuteSnapshot out;
    if (jsonInt(obj.value("error_code")) != 0) return out;
    out.valid = obj.value("chatEntries").isArray() || obj.value("groupChatEntries").isArray();
    const qint64 topSystem = jsonInt(obj.value("systemTime"));
    const qint64 topCurrent = jsonInt(obj.value("currentTime"));
    for (const char* key : {"chatEntries", "groupChatEntries"}) {
        for (const QJsonValue& v : obj.value(key).toArray()) {
            const QJsonObject e = v.toObject();
            const QString id = muteEntryId(e);
            if (id.isEmpty()) continue;
            const qint64 entrySystem = jsonInt(e.value("systemTime"));
            const qint64 entryCurrent = jsonInt(e.value("currentTime"));
            const MuteWindow window = muteWindowFor(jsonInt(e.value("duration")), jsonInt(e.value("muteMode")),
                                                    jsonInt(e.value("startTime")),
                                                    entrySystem > 0 ? entrySystem : topSystem,
                                                    entryCurrent > 0 ? entryCurrent : topCurrent, localNowSec);
            if (!window.muted) continue;
            out.muted.insert(id);
            out.until.insert(id, window.untilMs);
        }
    }
    return out;
}

}
