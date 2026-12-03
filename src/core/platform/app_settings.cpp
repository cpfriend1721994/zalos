#include "app_settings.h"

#include <QSettings>

namespace Zalos::Core::Platform::AppSettings {

namespace {
QString queueCursorsKey(const QString& uid) {
    return QStringLiteral("queueCursors/") + uid;
}
}

Scope::Scope() : m_settings(std::make_unique<QSettings>()) {}

Scope::Scope(const QString& group) : m_settings(std::make_unique<QSettings>()) {
    m_settings->beginGroup(group);
}

Scope::~Scope() = default;

QVariant Scope::value(const QString& key, const QVariant& fallback) const {
    return m_settings->value(key, fallback);
}

void Scope::setValue(const QString& key, const QVariant& value) {
    m_settings->setValue(key, value);
}

bool Scope::contains(const QString& key) const {
    return m_settings->contains(key);
}

void Scope::remove(const QString& key) {
    m_settings->remove(key);
}

QStringList Scope::childKeys() const {
    return m_settings->childKeys();
}

QVariant value(const QString& key, const QVariant& fallback) {
    QSettings settings;
    return settings.value(key, fallback);
}

void setValue(const QString& key, const QVariant& value) {
    QSettings settings;
    settings.setValue(key, value);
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
