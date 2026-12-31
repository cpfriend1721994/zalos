#pragma once

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaObject>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QThreadPool>

#include <functional>
#include <initializer_list>
#include <utility>

#include "base/media_caption.h"

namespace Zalos::Core::Network::Detail {

inline void runOffThread(std::function<bool()> work, std::function<void(bool)> done) {
    QThreadPool::globalInstance()->start([work = std::move(work), done = std::move(done)]() {
        const bool ok = work();
        QObject* app = QCoreApplication::instance();
        if (!app) return;
        QMetaObject::invokeMethod(app, [done, ok]() { done(ok); }, Qt::QueuedConnection);
    });
}

QJsonObject parseNestedJsonObject(const QJsonValue& raw);

inline QString pickString(const QJsonObject& obj, std::initializer_list<const char*> keys) {
    for (const char* key : keys) {
        const QString v = obj.value(QLatin1String(key)).toString().trimmed();
        if (!v.isEmpty()) return v;
    }
    return {};
}

inline QString captionOf(const QJsonObject& attach) {
    static const QRegularExpression placeholder(QStringLiteral("^\\[[^\\]]{1,24}\\]$"));
    QStringList mediaUrls;
    for (const char* key : {"href", "thumb", "thumbUrl", "hd", "hdUrl", "oriUrl", "normalUrl", "url"}) {
        const QString u = attach.value(QLatin1String(key)).toString().trimmed();
        if (!u.isEmpty()) mediaUrls.append(u);
    }
    for (const char* key : {"title", "description", "caption"}) {
        const QString candidate = attach.value(QLatin1String(key)).toString().trimmed();
        if (candidate.isEmpty() || placeholder.match(candidate).hasMatch()) continue;
        const QString clean = Zalos::Core::sanitizeMediaCaption(candidate, mediaUrls);
        if (!clean.isEmpty()) return clean;
    }
    return {};
}

inline QJsonObject unwrapCloudHistoryPayload(const QJsonValue& raw, QJsonArray* msgsOut) {
    QJsonValue val = raw;
    if (val.isString()) {
        const QJsonDocument doc = QJsonDocument::fromJson(val.toString().toUtf8());
        if (doc.isObject()) val = doc.object();
        else if (doc.isArray()) val = doc.array();
    }
    if (val.isArray()) {
        for (const QJsonValue& v : val.toArray()) msgsOut->append(v);
        return {};
    }
    QJsonObject obj = val.toObject();
    if (obj.contains("data") && !obj.contains("groupMsgs") && !obj.contains("msgs") && !obj.contains("messages")) {
        const QJsonValue inner = obj.value("data");
        if (inner.isString()) {
            const QJsonDocument doc = QJsonDocument::fromJson(inner.toString().toUtf8());
            if (doc.isArray()) {
                for (const QJsonValue& v : doc.array()) msgsOut->append(v);
                return obj;
            }
            if (doc.isObject()) obj = doc.object();
        } else if (inner.isObject()) {
            obj = inner.toObject();
        }
    }
    for (const char* key : {"groupMsgs", "msgs", "messages", "data"}) {
        for (const QJsonValue& v : obj.value(QLatin1String(key)).toArray()) msgsOut->append(v);
    }
    return obj;
}

}
