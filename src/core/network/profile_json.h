#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include "base/json_view.h"
#include "base/text_fold.h"

namespace Zalos::Core::Network::Detail {

inline QString pickName(const QJsonObject& obj) {
    for (const char* key : {"displayName", "display_name", "zaloName", "zalo_name", "name", "username"}) {
        const QString v = obj.value(key).toString().trimmed();
        if (!v.isEmpty()) return v;
    }
    return {};
}

inline QString pickAvatar(const QJsonObject& obj) {
    for (const char* key : {"avatar", "avt", "avatarUrl", "fullAvt"}) {
        const QString v = obj.value(key).toString().trimmed();
        if (!v.isEmpty()) return v;
    }
    return {};
}

inline QString normalizeDisplayPhone(const QString& raw) {
    const QString digits = keepDigits(raw);
    if (digits.startsWith(QLatin1String("84")) && digits.size() >= 11 && digits.size() <= 12
        && digits.at(2) != QLatin1Char('0')) {
        return QLatin1Char('0') + digits.mid(2);
    }
    return raw.trimmed();
}

inline QJsonObject pickOwnProfileObject(const QJsonValue& data) {
    const QJsonObject root = data.toObject();
    const QJsonObject candidates[] = {
        root.value("profile").toObject(),
        root.value("info").toObject(),
        root.value("user").toObject(),
        root,
    };
    for (const QJsonObject& obj : candidates) {
        if (!obj.isEmpty() && (!pickName(obj).isEmpty() || !pickAvatar(obj).isEmpty())) return obj;
    }
    return candidates[0].isEmpty() ? root : candidates[0];
}

inline bool isOfficialAccount(const QJsonObject& user) {
    const QJsonValue oa = user.value("oaInfo");
    if (oa.isObject() && !oa.toObject().isEmpty()) return true;
    const QString id = idOf(user.value("userId").isUndefined() ? user.value("uid") : user.value("userId"));
    if (id.startsWith('g')) return false;
    if (user.value("type").toVariant().toInt() >= 1) return true;
    return false;
}

}
