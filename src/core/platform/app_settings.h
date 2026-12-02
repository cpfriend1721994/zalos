#pragma once

#include <QString>

namespace Zalos::Core::Platform::AppSettings {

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
