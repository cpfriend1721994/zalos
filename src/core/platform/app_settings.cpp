#include "app_settings.h"

#include <QSettings>

namespace Zalos::Core::Platform::AppSettings {

namespace {
QString queueCursorsKey(const QString& uid) {
    return QStringLiteral("queueCursors/") + uid;
}
}

QString readString(const QString& key, const QString& fallback) {
    QSettings settings;
    return settings.value(key, fallback).toString();
}

void writeString(const QString& key, const QString& value) {
    QSettings settings;
    settings.setValue(key, value);
}

bool readBool(const QString& key, bool fallback) {
    QSettings settings;
    return settings.value(key, fallback).toBool();
}

void writeBool(const QString& key, bool value) {
    QSettings settings;
    settings.setValue(key, value);
}

int readInt(const QString& key, int fallback) {
    QSettings settings;
    return settings.value(key, fallback).toInt();
}

void writeInt(const QString& key, int value) {
    QSettings settings;
    settings.setValue(key, value);
}

void removeKey(const QString& key) {
    QSettings settings;
    settings.remove(key);
}

int apiType(int fallback) {
    return readInt(QStringLiteral("api/apiType"), fallback);
}

int apiVersion(int fallback) {
    return readInt(QStringLiteral("api/apiVersion"), fallback);
}

void saveApiBuild(const QString& bundleUrl, int type, int version) {
    QSettings settings;
    settings.setValue(QStringLiteral("api/bundleUrl"), bundleUrl);
    settings.setValue(QStringLiteral("api/apiType"), type);
    settings.setValue(QStringLiteral("api/apiVersion"), version);
}

QString queueCursorsJson(const QString& uid) {
    if (uid.isEmpty()) return {};
    return readString(queueCursorsKey(uid));
}

void setQueueCursorsJson(const QString& uid, const QString& json) {
    if (uid.isEmpty()) return;
    writeString(queueCursorsKey(uid), json);
}

void clearQueueCursors(const QString& uid) {
    if (uid.isEmpty()) return;
    removeKey(queueCursorsKey(uid));
}

}
