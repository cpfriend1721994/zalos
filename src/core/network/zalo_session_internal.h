#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

namespace Zalos::Core::Network::Detail {

inline QString mentionInfoJson(const QJsonArray& mentions, qsizetype length) {
    QJsonArray valid;
    for (const QJsonValue& v : mentions) {
        const QJsonObject m = v.toObject();
        const QString uid = m.value("uid").toVariant().toString();
        const int pos = m.value("pos").toInt(-1);
        const int len = m.value("len").toInt();
        if (uid.isEmpty() || pos < 0 || len <= 0 || pos + len > length) continue;
        valid.append(QJsonObject{{"pos", pos}, {"uid", uid}, {"len", len}, {"type", uid == "-1" ? 1 : 0}});
    }
    return valid.isEmpty() ? QString() : QString::fromUtf8(QJsonDocument(valid).toJson(QJsonDocument::Compact));
}

}
