#pragma once

#include <QThreadPool>
#include <QTest>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlEngine>
#include <QNetworkCookie>
#include <QNetworkReply>
#include <QSettings>
#include <QScopeGuard>
#include <QSoundEffect>
#include <QQmlComponent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <QProcess>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QQuickImageProvider>
#include <QDateTime>
#include <QBuffer>
#include <QElapsedTimer>
#include <functional>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QUrl>
#include <QUrlQuery>
#include <QVideoSink>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include "core/paint/avatar_item.h"
#include "core/paint/message_row_item.h"
#include "core/paint/scene_paint.h"
#include "core/media/software_video_item.h"
#include "core/media/video_frame_image.h"
#include "core/call/portal_screen_cast.h"
#include <QPainter>
#include <QSvgRenderer>
#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QDBusMetaType>
#include <QDBusVariant>
#include "multimedia_support.h"
#include "platform/app_updater.h"

#include "core/network/zalo_client.h"
#include "core/network/zalo_crypto.h"
#include "core/platform/theme_manager.h"
#include "core/platform/system_tray.h"
#include "core/platform/swipe_back.h"
#include <QPointingDevice>
#include "core/platform/wheel_boost.h"
#include "core/platform/wheel_zoom.h"
#include "core/platform/shortcut_map.h"
#include "core/platform/app_lock.h"
#include "core/offline/media_archive.h"
#include "core/platform/media_controls.h"
#include "core/offline/data_transfer.h"
#include "core/platform/middle_autoscroll.h"
#include "core/network/zalo_client_internal.h"
#include "core/media/voice_playback.h"
#include "core/models/cloud_items_model.h"
#include "core/models/emoji_catalog.h"
#include "core/models/message_search_model.h"
#include "core/models/poll_view.h"
#include "core/models/message_splitter.h"
#include "core/network/bank_directory.h"
#include "core/network/business_tools.h"
#include "core/network/group_admin.h"
#include "core/network/hidden_chats.h"
#include "core/network/label_manager.h"
#include "core/network/app_preferences.h"
#include "core/network/bank_accounts.h"
#include "core/network/friend_requests.h"
#include "core/network/file_transfers.h"
#include "core/network/gif_library.h"
#include "core/network/media_saver.h"
#include "core/network/message_parser.h"
#include "core/network/poll_board.h"
#include "core/network/people_finder.h"
#include "core/network/blocked_users.h"
#include "core/network/read_state.h"
#include "core/network/reaction_board.h"
#include "core/network/incoming_batch.h"
#include "core/network/message_removal.h"
#include "core/network/shared_media.h"
#include "core/network/user_profile.h"
#include "core/network/qr_login.h"
#include "core/network/linked_devices.h"
#include "core/network/pin_board.h"
#include "core/network/reminder_board.h"
#include "core/platform/autostart.h"
#include "core/platform/render_settings.h"
#include "core/platform/sound_preview.h"
#include "core/network/update_controller.h"
#include "core/network/service_hooks.h"
#include "core/network/deep_link.h"
#include "core/platform/screenshot_service.h"
#include "core/platform/ui_state.h"
#include "core/views/bank_views.h"
#include "core/views/chat_pin_views.h"
#include "core/views/chat_reaction_views.h"
#include "core/views/file_state_views.h"
#include "core/views/label_views.h"
#include "core/views/social_views.h"
#include "core/base/text_fold.h"
#include "core/network/error_catalog.h"
#include "core/base/url_policy.h"
#include "core/platform/window_frame.h"
#include "core/network/qr_encoder.h"
#include <QClipboard>
#include <QJSEngine>
#include <QNetworkInformation>
#include <QStyleHints>
#include <QWheelEvent>
#include "core/crypto/db_cross.h"
#include "core/models/conversation_model.h"
#include "core/models/message_model.h"
#include "core/fs/file_utils.h"
#include "core/platform/file_picker.h"
#include "core/media/media_utils.h"
#include "core/offline/offline_store.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_session.h"
#include "core/network/sticker_store.h"
#include "core/models/rich_composer.h"
#include <QTextDocument>
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/sound_engine.h"
#include "core/call/call_bridge.h"
#include "core/call/h264_codec.h"
#include "core/call/camera_sender.h"
#include "core/media/voice_recorder.h"
#include "core/network/message_scheduler.h"
#include "core/platform/app_lock.h"
#include "core/platform/desktop_notifications.h"
#include "core/platform/shortcut_map.h"
#include "core/platform/single_instance.h"
#include "core/platform/storage_manager.h"
#include "core/sync/mobile_history_sync.h"
#include "core/platform/render_profile.h"

#include "core/db/sqlite_db.h"
#include <lzma.h>
#include <openssl/evp.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>
#include "test_support_loopback.h"

inline void selectConversationSettled(Zalos::Core::Network::ZaloClient& client, const QString& id, const QString& name, const QString& avatar) {
    client.selectConversation(id, name, avatar);
    QTRY_VERIFY_WITH_TIMEOUT(!client.isCacheMergePendingForTesting(id), 5000);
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
    removeSystemTestDatabase();
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
}

inline void systemTestPerTest() {
    removeSystemTestDatabase();
}

inline void systemTestTeardown() {
    QSettings settings;
    settings.setValue("auth/isLoggedIn", false);
    settings.setValue("auth/userName", "");
    settings.setValue("auth/userPhone", "");
    settings.remove("settings/closeToTray");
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

inline void findVisual(QQuickItem* node, const QString& name, QList<QQuickItem*>& out) {
    if (!node) return;
    if (node->objectName() == name && node->isVisible()) out.append(node);
    for (QQuickItem* child : node->childItems()) findVisual(child, name, out);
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
