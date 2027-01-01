#include <cstring>
#include <memory>
#include <vector>
#include <QGuiApplication>
#include <QStringList>
#include <QtQml/QQmlExtensionPlugin>

#include "test_isolated_home.h"

Q_IMPORT_QML_PLUGIN(ZalosPlugin)

int runUiTests(int argc, char** argv, int shard, int shards);
int runChatTests(int argc, char** argv, int shard, int shards);
int runSocialTests(int argc, char** argv, int shard, int shards);
int runDataTests(int argc, char** argv, int shard, int shards);
int runCallTests(int argc, char** argv, int shard, int shards);
int runPlatformTests(int argc, char** argv, int shard, int shards);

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

    std::unique_ptr<TestSupport::IsolatedHome> isolatedHome;
    if (!suite.isEmpty()) isolatedHome = std::make_unique<TestSupport::IsolatedHome>(suite);

    QGuiApplication app(filteredArgc, filteredArgv.data());
    int rc = 0;
    if (suite.isEmpty() || suite == QLatin1String("ui")) rc |= runUiTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("chat")) rc |= runChatTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("social")) rc |= runSocialTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("data")) rc |= runDataTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("call")) rc |= runCallTests(filteredArgc, filteredArgv.data(), shard, shards);
    if (suite.isEmpty() || suite == QLatin1String("platform")) rc |= runPlatformTests(filteredArgc, filteredArgv.data(), shard, shards);
    return rc;
}
