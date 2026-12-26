#include "test_system_support.h"
#include <cstring>
#include <vector>
#include <QStringList>
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(ZalosPlugin)

int runUiTests(int argc, char** argv, int shard, int shards);
int runChatTests(int argc, char** argv, int shard, int shards);
int runSocialTests(int argc, char** argv);
int runDataTests(int argc, char** argv, int shard, int shards);
int runCallTests(int argc, char** argv);
int runPlatformTests(int argc, char** argv);

int main(int argc, char** argv) {
    QString suite;
    int shard = 0;
    int shards = 1;
    std::vector<char*> filteredArgv;
    filteredArgv.reserve(argc);
    for (int i = 0; i < argc; ++i) {
        if (std::strncmp(argv[i], "--suite=", 8) == 0) {
            suite = QString::fromUtf8(argv[i] + 8);
        } else if (std::strncmp(argv[i], "--shard=", 8) == 0) {
            const QStringList parts = QString::fromUtf8(argv[i] + 8).split(QLatin1Char('/'));
            if (parts.size() == 2) {
                shard = parts.at(0).toInt();
                shards = parts.at(1).toInt();
            }
        } else {
            filteredArgv.push_back(argv[i]);
        }
    }
    int filteredArgc = static_cast<int>(filteredArgv.size());

    std::unique_ptr<QTemporaryDir> isolatedHome;
    if (!suite.isEmpty()) {
        isolatedHome = std::make_unique<QTemporaryDir>(
            QDir::tempPath() + QStringLiteral("/zalos-test-%1-XXXXXX").arg(suite));
        if (isolatedHome->isValid()) {
            const QString base = isolatedHome->path();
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
    }

    QGuiApplication app(filteredArgc, filteredArgv.data());
    int rc = 0;
    if (suite.isEmpty() || suite == QLatin1String("ui")) rc |= runUiTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("chat")) rc |= runChatTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("social")) rc |= runSocialTests(filteredArgc, filteredArgv.data());
    if (suite.isEmpty() || suite == QLatin1String("data")) rc |= runDataTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("call")) rc |= runCallTests(filteredArgc, filteredArgv.data());
    if (suite.isEmpty() || suite == QLatin1String("platform")) rc |= runPlatformTests(filteredArgc, filteredArgv.data());
    return rc;
}
