#pragma once

#include <QBuffer>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaMethod>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>
#include <QThreadPool>
#include <QUrl>
#include <cstring>
#include <functional>
#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "core/network/zalo_client.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/render_settings.h"

inline void selectConversationSettled(Zalos::Core::Network::ZaloClient& client, const QString& id, const QString& name, const QString& avatar) {
    client.selectConversation(id, name, avatar);
    QTRY_VERIFY_WITH_TIMEOUT(!client.isCacheMergePendingForTesting(id), 5000);
}

namespace Zalos::Core {
namespace Network {}
namespace Platform {}
namespace Models {}
namespace Paint {}
namespace Crypto {}
namespace Fs {}
namespace Media {}
namespace Call {}
namespace Offline {}
namespace Db {}
}

using namespace Zalos::Core;
using namespace Zalos::Core::Network;
using namespace Zalos::Core::Platform;
using namespace Zalos::Core::Models;
using namespace Zalos::Core::Paint;
using namespace Zalos::Core::Crypto;
using namespace Zalos::Core::Fs;
using namespace Zalos::Core::Media;
using namespace Zalos::Core::Call;
using namespace Zalos::Core::Offline;
namespace Db = Zalos::Core::Db;

namespace {
void loadMainWindow(QQmlApplicationEngine& engine) {
    engine.loadFromModule("Zalos", "Main");
}
}

inline void prepareEngine(QQmlEngine& engine) {
    engine.addImageProvider(QStringLiteral("avatar"), new Zalos::Core::Platform::AvatarImageProvider);
    engine.addImageProvider(QStringLiteral("media"), new Zalos::Core::Platform::AvatarImageProvider(false));
    engine.addImageProvider(QStringLiteral("cover"), new Zalos::Core::Platform::AvatarImageProvider(false));
    engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
    engine.addImportPath(QStringLiteral("qrc:/"));
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
}

inline QQuickWindow* openMainWindow(QQmlApplicationEngine& engine, const QSize& size = QSize()) {
    prepareEngine(engine);
    loadMainWindow(engine);
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
    if (window && size.isValid()) window->resize(size);
    return window;
}

inline void removeSystemTestDatabase() {
    QVERIFY2(QThreadPool::globalInstance()->waitForDone(30000), "background jobs still running");
    const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("offline.db");
    for (const char* suffix : {"", "-wal", "-shm"}) QFile::remove(path + QLatin1String(suffix));
}

inline void systemTestSetup() {
    Zalos::Core::Platform::RenderSettings::disableVulkanProbeForTesting();
    QCoreApplication::setOrganizationName("Zalos");
    QCoreApplication::setApplicationName("ZalosApp");
    QSettings settings;
    settings.setValue("auth/isLoggedIn", false);
    settings.setValue("auth/userName", "");
    settings.setValue("auth/userPhone", "");
    settings.remove("settings/closeToTray");
    settings.remove("settings/language");
    removeSystemTestDatabase();
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
}

inline void systemTestPerTest() {
    QSettings().remove(QStringLiteral("settings/language"));
    removeSystemTestDatabase();
}

inline void systemTestTeardown() {
    QSettings settings;
    settings.setValue("auth/isLoggedIn", false);
    settings.setValue("auth/userName", "");
    settings.setValue("auth/userPhone", "");
    settings.remove("settings/closeToTray");
    settings.remove("settings/language");
}

inline bool systemClassSelected(const QMetaObject* meta, int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] == '-') continue;
        const QString name = QString::fromLocal8Bit(argv[i]).section(QLatin1Char(':'), 0, 0);
        return meta->indexOfSlot((name + QStringLiteral("()")).toLatin1()) >= 0;
    }
    return true;
}

template <typename T>
int runSuite(int argc, char** argv) {
    T test;
    if (!systemClassSelected(test.metaObject(), argc, argv)) return 0;
    return QTest::qExec(&test, argc, argv);
}

template <typename T>
int runShardedSuite(int argc, char** argv, int shard, int shards, const QList<QByteArray>& heavy = {}) {
    T test;
    if (!systemClassSelected(test.metaObject(), argc, argv)) return 0;
    bool hasFilter = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            ++i;
            continue;
        }
        if (argv[i][0] != '-') {
            hasFilter = true;
            break;
        }
    }
    if (hasFilter || shards <= 1 || shard < 0 || shard >= shards) return QTest::qExec(&test, argc, argv);
    const QMetaObject* meta = test.metaObject();
    QList<QByteArray> selected;
    int light = 0;
    for (int i = meta->methodOffset(); i < meta->methodCount(); ++i) {
        const QMetaMethod method = meta->method(i);
        if (method.methodType() != QMetaMethod::Slot || method.parameterCount() != 0) continue;
        const QByteArray name(method.name());
        if (!name.startsWith("test")) continue;
        const int owner = heavy.indexOf(name);
        const int slot = owner >= 0 ? owner % shards : light++ % shards;
        if (slot == shard) selected.append(name);
    }
    if (selected.isEmpty()) return 0;
    std::vector<char*> args;
    args.push_back(argv[0]);
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            args.push_back(argv[i]);
            args.push_back(argv[++i]);
        } else if (argv[i][0] == '-') {
            args.push_back(argv[i]);
        }
    }
    for (QByteArray& name : selected) args.push_back(name.data());
    int count = static_cast<int>(args.size());
    return QTest::qExec(&test, count, args.data());
}

inline QQuickItem* findVisible(QQuickItem* root, const QString& name) {
    std::function<QQuickItem*(QQuickItem*)> walk = [&](QQuickItem* node) -> QQuickItem* {
        if (!node) return nullptr;
        if (node->objectName() == name && node->isVisible()) return node;
        for (QQuickItem* child : node->childItems()) {
            if (QQuickItem* hit = walk(child)) return hit;
        }
        return nullptr;
    };
    return walk(root);
}

inline QQuickItem* findItem(QQuickItem* root, const QString& name) {
    if (!root || root->objectName() == name) return root;
    for (QQuickItem* child : root->childItems()) {
        if (QQuickItem* hit = findItem(child, name)) return hit;
    }
    return nullptr;
}

inline void findVisual(QQuickItem* node, const QString& name, QList<QQuickItem*>& out) {
    if (!node) return;
    if (node->objectName() == name && node->isVisible()) out.append(node);
    for (QQuickItem* child : node->childItems()) findVisual(child, name, out);
}

inline QQuickItem* itemNamed(QQuickItem* node, const QString& name) {
    if (!node || node->objectName() == name) return node;
    for (QQuickItem* child : node->childItems()) {
        if (auto* found = itemNamed(child, name)) return found;
    }
    return nullptr;
}

inline qint64 statusKb(const char* key) {
    QFile f(QStringLiteral("/proc/self/status"));
    if (!f.open(QIODevice::ReadOnly)) return 0;
    for (const QByteArray& line : f.readAll().split('\n')) {
        if (line.startsWith(key)) return line.mid(qstrlen(key)).trimmed().split(' ').first().toLongLong();
    }
    return 0;
}

inline qint64 vmRssKb() {
    return statusKb("VmRSS:");
}

#ifdef __GLIBC__
inline qint64 heapInUse() {
    const struct mallinfo2 info = mallinfo2();
    return qint64(info.uordblks + info.hblkhd);
}
#else
inline qint64 heapInUse() {
    return vmRssKb() * 1024;
}
#endif
