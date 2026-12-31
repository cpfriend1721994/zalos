#pragma once

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QString>
#include <QVariant>

namespace Zalos::Core::Platform::ThemeDetail {

QString gtkSettingsIniValue(const QByteArray& content, const QString& targetKey);
QHash<QString, QString> parseKdeGlobals(const QByteArray& content);
QString kdeLookup(const QHash<QString, QString>& map, const QString& group, const QString& key);
QString kdeValue(const QByteArray& content, const QString& group, const QString& key);
QColor kdeRgb(const QString& value);
QVariant plainPortalValue(const QVariant& raw);

}
