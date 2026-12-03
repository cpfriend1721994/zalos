#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>

#include <memory>

class QSettings;

namespace Zalos::Core::Platform::AppSettings {

class Scope {
public:
    Scope();
    explicit Scope(const QString& group);
    ~Scope();
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

    QVariant value(const QString& key, const QVariant& fallback = QVariant()) const;
    void setValue(const QString& key, const QVariant& value);
    bool contains(const QString& key) const;
    void remove(const QString& key);
    QStringList childKeys() const;

private:
    std::unique_ptr<QSettings> m_settings;
};

QVariant value(const QString& key, const QVariant& fallback = QVariant());
void setValue(const QString& key, const QVariant& value);
QString readString(const QString& key, const QString& fallback = QString());
void writeString(const QString& key, const QString& value);
bool readBool(const QString& key, bool fallback = false);
void writeBool(const QString& key, bool value);
int readInt(const QString& key, int fallback = 0);
void writeInt(const QString& key, int value);
void removeKey(const QString& key);

int apiType(int fallback = 0);
int apiVersion(int fallback = 0);
void saveApiBuild(const QString& bundleUrl, int type, int version);

QString queueCursorsJson(const QString& uid);
void setQueueCursorsJson(const QString& uid, const QString& json);
void clearQueueCursors(const QString& uid);

}
