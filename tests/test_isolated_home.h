#pragma once

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QString>
#include <QTemporaryDir>

namespace TestSupport {

struct IsolatedHome {
    QTemporaryDir dir;

    explicit IsolatedHome(const QString& tag)
        : dir(QDir::tempPath() + QStringLiteral("/zalos-test-%1-XXXXXX").arg(tag)) {
        if (!dir.isValid()) return;
        const QString base = dir.path();
        const QString configDir = base + QStringLiteral("/config");
        const QString dataDir = base + QStringLiteral("/data");
        const QString cacheDir = base + QStringLiteral("/cache");
        const QString runtimeDir = base + QStringLiteral("/runtime");
        QDir().mkpath(configDir);
        QDir().mkpath(dataDir);
        QDir().mkpath(cacheDir);
        QDir().mkpath(runtimeDir);
        QFile::setPermissions(runtimeDir, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
        qputenv("HOME", base.toUtf8());
        qputenv("XDG_CONFIG_HOME", configDir.toUtf8());
        qputenv("XDG_DATA_HOME", dataDir.toUtf8());
        qputenv("XDG_CACHE_HOME", cacheDir.toUtf8());
        qputenv("XDG_RUNTIME_DIR", runtimeDir.toUtf8());
    }
};

}
