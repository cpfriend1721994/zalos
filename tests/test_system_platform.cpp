#include "test_system_support.h"
#include "test_settle.h"
#include "core/network/update_controller.h"
#include "core/network/label_manager.h"
#include "core/network/link_opener.h"
#include "core/network/pin_board.h"
#include "core/network/sticker_store.h"
#include "core/sync/mobile_history_sync.h"
#include "core/network/service_hooks.h"
#include "core/models/conversation_model.h"
#include <QPainter>
#include "core/platform/app_lock.h"
#include "core/network/app_preferences.h"
#include "core/network/message_scheduler.h"
#include "core/base/app_settings.h"
#include "core/platform/autostart.h"
#include "core/platform/background_portal.h"
#include "core/platform/system_power_monitor.h"
#include "core/views/business_views.h"
#include "core/network/business_tools.h"
#include "core/call/call_bridge.h"
#include "core/call/camera_sender.h"
#include "core/crypto/db_cross.h"
#include "core/platform/desktop_notifications.h"
#include "core/fs/file_utils.h"
#include "core/views/social_views.h"
#include "core/platform/icon_image_provider.h"
#include "test_support_loopback.h"
#include "core/platform/media_controls.h"
#include "core/media/media_utils.h"
#include "core/paint/message_action_bar_item.h"
#include "core/paint/scene_paint.h"
#include "core/paint/window_buffers.h"
#include "core/platform/memory_map.h"
#include "core/platform/os_runtime.h"
#include "platform/avatar_image_ops.h"
#include "core/paint/text_block.h"
#include "core/network/message_parser.h"
#include "multimedia_support.h"
#include "core/network/qr_login.h"
#include "core/platform/render_profile.h"
#include "core/platform/screenshot_key.h"
#include "core/platform/screenshot_service.h"
#include "core/network/zalo_session.h"
#include "core/platform/single_instance.h"
#include "core/platform/language.h"
#include "core/platform/theme_manager.h"
#include "core/platform/tooltip_controller.h"
#include "core/media/voice_playback.h"
#include "core/media/voice_recorder.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_crypto.h"
#include "core/base/image_failures.h"
#include "test_support_ws.h"
#include "platform/app_updater.h"
#include "platform/avatar_image_provider.h"
#include "platform/notification_icon.h"
#include "platform/desktop_entry.h"
#include "platform/print_portal.h"
#include "platform/system_tray.h"
#include "platform/text_utils.h"
#include "platform/qr_image_provider.h"
#include "platform/popup_placement.h"
#include "platform/variant_roles.h"
#include "platform/window_state_keeper.h"
#include "platform/ui_state.h"
#include "views/app_shell.h"
#include "views/settings_views.h"
#include "views/update_notice.h"
#include "platform/idle_trim.h"
#include "platform/leftover_mounts.h"
#include "platform/input_activity.h"
#include "base/memory_tuning.h"
#include "base/text_fold.h"
#include "platform/shortcut_map.h"
#include "views/bank_views.h"
#include "views/annotation_canvas_item.h"
#include "views/media_views.h"
#include <QAccessible>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QQuickImageResponse>
#include <QSGNode>
#include <QSGRectangleNode>
#include <QSGRendererInterface>
#ifdef __linux__
#include <sys/mman.h>
#include <unistd.h>
#endif
#ifdef __GLIBC__
#include <malloc.h>
#endif
#include <QSignalSpy>
#include <QWindow>
#include <QTest>

#include <QVariantList>
#include <QVariantMap>

#include <QTemporaryDir>
#include <QUrl>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include "network/curl_reply.h"
#include "network/curl_runtime.h"
#include "network/guarded_network_access_manager.h"
#include "network/proxy_resolver.h"
#include "network/safe_network_access_manager.h"
#include "base/url_policy.h"

#include <QHash>

#include <QProcess>
#include <QLibrary>
#include <QScopeGuard>
#include <fcntl.h>
#include <unistd.h>
#include <atomic>
#include <functional>
#include <thread>
#include <vector>

namespace {

class BoxProbe : public QQuickItem {
public:
    BoxProbe(QQuickItem* parent, const QRectF& rect, const ScenePaint::BoxStyle& style)
        : QQuickItem(parent), m_rect(rect), m_style(style) {
        setFlag(ItemHasContents, true);
        setSize(QSizeF(rect.right() + 64.0, rect.bottom() + 64.0));
    }

    bool sawRectangleNode() const { return m_sawRectNode; }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        delete oldNode;
        auto* root = new QSGNode;
        ScenePaint::addBox(root, window(), m_rect, m_style, ScenePaint::pixelRatio(this));
        m_sawRectNode = false;
        for (QSGNode* child = root->firstChild(); child; child = child->nextSibling()) {
            if (dynamic_cast<QSGRectangleNode*>(child) != nullptr) {
                m_sawRectNode = true;
            }
        }
        return root;
    }

private:
    QRectF m_rect;
    ScenePaint::BoxStyle m_style;
    bool m_sawRectNode{false};
};

class PictureProbe : public QQuickItem {
public:
    PictureProbe(QQuickItem* parent, const QImage& image) : QQuickItem(parent), m_image(image) {
        setFlag(ItemHasContents, true);
        setSize(QSizeF(image.size()));
    }

protected:
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData*) override {
        delete oldNode;
        auto* root = new QSGNode;
        ScenePaint::addImage(root, window(), m_image, boundingRect());
        return root;
    }

private:
    QImage m_image;
};

QByteArray httpResponse(int status, const QByteArray& reason, const QByteArray& body, const QByteArray& extraHeaders = {}) {
    return "HTTP/1.1 " + QByteArray::number(status) + " " + reason + "\r\nContent-Length: " + QByteArray::number(body.size())
           + "\r\nConnection: close\r\n" + extraHeaders + "\r\n" + body;
}

class RawHttpServer {
public:
    using Handler = std::function<QByteArray(const QByteArray& path, const QByteArray& head)>;

    explicit RawHttpServer(Handler handler) : m_handler(std::move(handler)) {
        m_server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this]() {
            while (QTcpSocket* socket = m_server.nextPendingConnection()) {
                socket->setParent(&m_server);
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() { onReadyRead(socket); });
                QObject::connect(socket, &QTcpSocket::disconnected, socket, [this, socket]() {
                    m_buffers.remove(socket);
                    socket->deleteLater();
                });
            }
        });
    }

    ~RawHttpServer() {
        for (QTcpSocket* socket : m_server.findChildren<QTcpSocket*>()) socket->disconnect();
    }

    bool listening() const { return m_server.isListening(); }

    QUrl url(const QString& path) const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path));
    }

private:
    void onReadyRead(QTcpSocket* socket) {
        QByteArray& buffer = m_buffers[socket];
        buffer += socket->readAll();
        const qsizetype end = buffer.indexOf("\r\n\r\n");
        if (end < 0) return;
        const QByteArray head = buffer.left(end);
        m_buffers.remove(socket);
        const qsizetype lineEnd = head.indexOf("\r\n");
        const QList<QByteArray> first = (lineEnd < 0 ? head : head.left(lineEnd)).split(' ');
        const QByteArray response = m_handler(first.value(1), head);
        if (response.isEmpty()) return;
        socket->write(response);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QHash<QTcpSocket*, QByteArray> m_buffers;
    Handler m_handler;
};

}

namespace {
class CannedReply : public QNetworkReply {
public:
    CannedReply(const QNetworkRequest& request, const QByteArray& body, NetworkError error, QObject* parent)
        : QNetworkReply(parent), m_body(body) {
        setRequest(request);
        setUrl(request.url());
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this, error]() {
            if (error != NoError) setError(error, QStringLiteral("fixture error"));
            emit downloadProgress(m_body.size(), m_body.size());
            if (!m_body.isEmpty()) emit readyRead();
            setFinished(true);
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return m_body.size() - m_at + QNetworkReply::bytesAvailable(); }
    bool isSequential() const override { return true; }

protected:
    qint64 readData(char* data, qint64 maxSize) override {
        const qint64 n = qMin(maxSize, qint64(m_body.size()) - m_at);
        if (n <= 0) return -1;
        std::memcpy(data, m_body.constData() + m_at, size_t(n));
        m_at += n;
        return n;
    }

private:
    QByteArray m_body;
    qint64 m_at{0};
};

class CannedNetwork : public QNetworkAccessManager {
public:
    QHash<QString, QByteArray> pages;
    bool broken{false};

protected:
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
        const QString name = request.url().fileName();
        const auto page = pages.constFind(name);
        const bool package = name.contains(QStringLiteral("99.0.0"));
        if (page == pages.cend()) return new CannedReply(request, {}, QNetworkReply::ContentNotFoundError, this);
        if (broken && package) return new CannedReply(request, page->left(100), QNetworkReply::RemoteHostClosedError, this);
        return new CannedReply(request, *page, QNetworkReply::NoError, this);
    }
};
}

class TestSystemPlatform : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testTextUtilsLocalTimeAndExtension() {
        Zalos::Core::Platform::TextUtils utils;
        QCOMPARE(utils.formatLocalTime(0.0, QStringLiteral("dd/MM")), QString());
        QCOMPARE(utils.formatLocalTime(946684799000.0, QStringLiteral("dd/MM")), QString());
        const QString stamp = utils.formatLocalTime(1700000000000.0, QStringLiteral("dd/MM/yyyy"));
        QCOMPARE(stamp.size(), 10);
        QCOMPARE(utils.fileExtension(QStringLiteral("Report.PDF")), QStringLiteral("pdf"));
        QCOMPARE(utils.fileExtension(QStringLiteral(".hidden")), QString());
        QCOMPARE(utils.fileExtension(QStringLiteral("noext")), QString());
        QCOMPARE(utils.fileTypeIndex(QStringLiteral("docx")), 0);
        QCOMPARE(utils.fileTypeIndex(QStringLiteral("pdf")), 3);
        QCOMPARE(utils.fileTypeIndex(QStringLiteral("appimage")), 9);
        QCOMPARE(utils.fileTypeIndex(QStringLiteral("txt")), 11);
        QCOMPARE(utils.fileTypeIndex(QStringLiteral("unknown")), 12);
        QCOMPARE(utils.fileTypeIndex(QString()), 12);
        const double now = 1700000000000.0;
        QCOMPARE(utils.relativeTime(0.0, QStringLiteral("fb"), now, false), QStringLiteral("fb"));
        QCOMPARE(utils.relativeTime(now - 30000.0, {}, now, false), QStringLiteral("Vừa xong"));
        QCOMPARE(utils.relativeTime(now + 60000.0, {}, now, true), QStringLiteral("Now"));
        QCOMPARE(utils.relativeTime(now - 5 * 60000.0, {}, now, true), QStringLiteral("5 min"));
        QCOMPARE(utils.relativeTime(now - 3 * 3600000.0, {}, now, false), QStringLiteral("3 giờ"));
        QCOMPARE(utils.relativeTime(now - 2 * 86400000.0, {}, now, true), QStringLiteral("2 d"));
        QCOMPARE(utils.relativeTime(now - 8 * 86400000.0, {}, now, true), utils.formatLocalTime(now - 8 * 86400000.0, QStringLiteral("dd/MM")));
        const QDate today = QDate::currentDate();
        QCOMPARE(utils.dayKeyLabel(today.toString(QStringLiteral("yyyy-MM-dd")), true), QStringLiteral("Today"));
        QCOMPARE(utils.dayKeyLabel(today.addDays(-1).toString(QStringLiteral("yyyy-MM-dd")), false), QStringLiteral("Hôm qua"));
        QCOMPARE(utils.dayKeyLabel(QStringLiteral("2024-03-05"), true), QStringLiteral("05/03/2024"));
        QCOMPARE(utils.dayKeyLabel(QString(), true), QString());
        QCOMPARE(utils.dayKeyLabel(QStringLiteral("bad"), true), QStringLiteral("bad"));
        const QVariantList usageRows{QVariantMap{{QStringLiteral("id"), QStringLiteral("a")}, {QStringLiteral("bytes"), 10.0}},
                                     QVariantMap{{QStringLiteral("id"), QString()}, {QStringLiteral("bytes"), 5.0}},
                                     QVariantMap{{QStringLiteral("id"), QStringLiteral("b")}, {QStringLiteral("bytes"), 7.0}}};
        QCOMPARE(utils.stringsOf(usageRows, QStringLiteral("id")), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
        QCOMPARE(utils.stringsOf({}, QStringLiteral("id")), QStringList{});
        QCOMPARE(utils.sumForIds(usageRows, QStringLiteral("id"), {QStringLiteral("b"), QStringLiteral("a")}, QStringLiteral("bytes")), 17.0);
        QCOMPARE(utils.sumForIds(usageRows, QStringLiteral("id"), {QStringLiteral("z")}, QStringLiteral("bytes")), 0.0);
        QCOMPARE(utils.sumForIds(usageRows, QStringLiteral("id"), {}, QStringLiteral("bytes")), 0.0);
        QCOMPARE(utils.reversedTail({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}, 2),
                 (QStringList{QStringLiteral("c"), QStringLiteral("b")}));
        QCOMPARE(utils.reversedTail({QStringLiteral("a")}, 9), QStringList{QStringLiteral("a")});
    }

    void testTextUtilsClockText() {
        Zalos::Core::Platform::TextUtils utils;
        QCOMPARE(utils.selectionText(QStringLiteral("a\u2029b\u2028c\u00a0d\ufffc")), QStringLiteral("a\nb\nc d"));
        QCOMPARE(utils.clockText(0.0), QStringLiteral("00:00"));
        QCOMPARE(utils.clockText(-5.0), QStringLiteral("00:00"));
        QCOMPARE(utils.clockText(qQNaN()), QStringLiteral("00:00"));
        QCOMPARE(utils.clockText(9.999), QStringLiteral("00:09"));
        QCOMPARE(utils.clockText(65.0), QStringLiteral("01:05"));
        QCOMPARE(utils.clockText(6000.0), QStringLiteral("100:00"));
    }

    void testPopupPlacementAndVariantRoles() {
        Zalos::Core::Platform::PopupPlacement placement;
        QCOMPARE(placement.contextLeft(100, 50, 300), 100.0);
        QCOMPARE(placement.contextLeft(290, 50, 300), 242.0);
        QCOMPARE(placement.contextLeft(-5, 50, 300), 8.0);
        QCOMPARE(placement.contextTop(100, 40, 500), 100.0);
        QCOMPARE(placement.contextTop(480, 40, 500), 440.0);

        Zalos::Core::Platform::VariantRoles roles;
        QCOMPARE(roles.roleText(QVariant(QStringLiteral("plain")), QStringLiteral("icon")), QString());
        const QVariantList rows{QVariantMap{{QStringLiteral("icon"), QStringLiteral("star")}}};
        QCOMPARE(roles.indexedRoleText(QVariant(rows), 0, QStringLiteral("icon")), QStringLiteral("star"));
        QCOMPARE(roles.indexedRoleText(QVariant(rows), 3, QStringLiteral("icon")), QString());
        Zalos::Core::Views::OptionListModel options;
        options.append(QStringLiteral("v0"), QStringLiteral("Label 0"), QStringLiteral("Sans"));
        options.append(QStringLiteral("v1"), QStringLiteral("Label 1"));
        const QVariant model = QVariant::fromValue(static_cast<QObject*>(&options));
        QCOMPARE(roles.indexedRoleText(model, 0, QStringLiteral("label")), QStringLiteral("Label 0"));
        QCOMPARE(roles.indexedRoleText(model, 5, QStringLiteral("label")), QString());
        QCOMPARE(roles.indexedRoleText(model, 0, QStringLiteral("missing")), QString());
        QCOMPARE(roles.familyAt(model, 0, QStringLiteral("family"), true, QStringLiteral("Fallback")), QStringLiteral("Sans"));
        QCOMPARE(roles.familyAt(model, 1, QStringLiteral("family"), true, QStringLiteral("Fallback")), QStringLiteral("Fallback"));
        QCOMPARE(roles.familyAt(model, 0, QStringLiteral("family"), false, QStringLiteral("Fallback")), QStringLiteral("Fallback"));
        QCOMPARE(roles.familyAt(QVariant(QVariantList{QVariantMap{{QStringLiteral("family"), QStringLiteral("Serif")}}}), 0,
                                QStringLiteral("family"), true, QStringLiteral("Fallback")),
                 QStringLiteral("Serif"));
    }

    void testIdleTrimRunsOncePerQuietSpell() {
        using Zalos::Core::Platform::IdleTrim;
        using Zalos::Core::Platform::InputActivity;
        bool busy = true;
        int light = 0;
        int deep = 0;
        IdleTrim trim({.busy = [&busy]() { return busy; }, .light = [&light]() { ++light; }, .deep = [&deep]() { ++deep; }},
                      nullptr, 200, 600);
        QTest::qWait(500);
        QCOMPARE(light, 0);
        busy = false;
        QTRY_COMPARE(light, 1);
        QTRY_COMPARE(deep, 1);
        QVERIFY(trim.finished());
        QTest::qWait(500);
        QCOMPARE(light, 1);
        QCOMPARE(deep, 1);

        InputActivity activity;
        QObject::connect(&activity, &InputActivity::used, &trim, &IdleTrim::noteInput);
        QWindow window;
        window.installEventFilter(&activity);
        QElapsedTimer active;
        active.start();
        while (active.elapsed() < 500) {
            QMouseEvent move(QEvent::MouseMove, QPointF(5, 5), QPointF(5, 5), Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(&window, &move);
            QTest::qWait(20);
        }
        QCOMPARE(light, 1);
        QTRY_COMPARE(light, 2);
        QCOMPARE(deep, 1);
        QTRY_COMPARE(deep, 2);
    }

    void testDecodedImagesReleaseKeepsFailureMarks() {
        using Zalos::Core::Platform::AvatarImageProvider;
        const QString huge = QStringLiteral("https://cdn.example/idle-huge.jpg");
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(Qt::red);
        AvatarImageProvider::insertMemCache(QStringLiteral("idle#fixture"), image);
        ImageFailures::markTooLarge(huge);
        AvatarImageProvider::releaseDecodedImages();
        QImage out;
        QVERIFY(!AvatarImageProvider::lookupMemCache(QStringLiteral("idle#fixture"), &out));
        QVERIFY(ImageFailures::isTooLarge(huge));
        AvatarImageProvider::clearMemCache();
    }

    void testMapTilesFallBackToTheMirror() {
        const QUrl tile(QStringLiteral("https://tile.openstreetmap.org/15/26037/14446.png"));
        const QUrl mirrored(QStringLiteral("https://tile.openstreetmap.de/15/26037/14446.png"));
        QCOMPARE(AvatarImageProvider::mapTileMirror(tile), mirrored);
        QVERIFY(AvatarImageProvider::mapTileMirror(mirrored).isEmpty());
        QVERIFY(AvatarImageProvider::mapTileMirror(QUrl(QStringLiteral("https://cdn.example/15/1/1.png"))).isEmpty());

        QByteArray png;
        {
            QImage image(16, 16, QImage::Format_RGB32);
            image.fill(Qt::darkGreen);
            QBuffer out(&png);
            QVERIFY(out.open(QIODevice::WriteOnly) && image.save(&out, "PNG"));
        }
        const QByteArray refused("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        enum class Host { Up, Refuses, Unresolved };
        Host primary = Host::Unresolved;
        Host mirror = Host::Up;
        QStringList asked;
        TestSupport::LoopbackApi server([&](const TestSupport::LoopbackApi::Request& request) {
            const Host host = request.target.startsWith(QLatin1String("/tile.openstreetmap.org/")) ? primary : mirror;
            return host == Host::Up ? png : refused;
        });
        AvatarImageProvider::setGuardedGetForTesting([&](const auto& fetch, const QUrl& url, int, auto onReply, auto onError) {
            asked << url.host();
            if ((url.host().endsWith(QLatin1String(".org")) ? primary : mirror) == Host::Unresolved) {
                onError(QStringLiteral("host_not_found"), QNetworkReply::HostNotFoundError);
                return;
            }
            onReply(fetch(QUrl(server.baseUrl() + QLatin1Char('/') + url.host() + url.path())));
        });
        const auto restore = qScopeGuard([]() {
            AvatarImageProvider::setGuardedGetForTesting({});
            AvatarImageProvider::clearMemCache();
        });
        const QString org = QStringLiteral("tile.openstreetmap.org");
        const QString de = QStringLiteral("tile.openstreetmap.de");
        const auto loads = [&asked](int row) {
            asked.clear();
            const QString url = QStringLiteral("https://tile.openstreetmap.org/15/3/%1.png").arg(row);
            QFile::remove(AvatarImageProvider::cacheDirectory() + QLatin1Char('/') + AvatarImageProvider::cacheKey(QUrl(url)));
            AvatarImageProvider provider(false);
            const QScopedPointer<QQuickImageResponse> response(provider.requestImageResponse(url, QSize(16, 16)));
            QSignalSpy finished(response.data(), &QQuickImageResponse::finished);
            return finished.wait(8000) && response->errorString().isEmpty();
        };

        QVERIFY(loads(1));
        QCOMPARE(asked, (QStringList{org, de}));
        const QByteArray headers = server.lastRequest().headers.toLower();
        QVERIFY(headers.contains("user-agent: zalos/"));
        QVERIFY(!headers.contains("referer:"));
        QVERIFY(loads(2));
        QCOMPARE(asked, QStringList{de});

        mirror = Host::Refuses;
        QVERIFY(!loads(3));
        QCOMPARE(asked, QStringList{de});
        primary = Host::Up;
        QVERIFY(loads(3));
        QCOMPARE(asked, QStringList{org});

        primary = Host::Refuses;
        mirror = Host::Up;
        QVERIFY(loads(4));
        QCOMPARE(asked, (QStringList{org, de}));
        QVERIFY(loads(5));
        QCOMPARE(asked, (QStringList{org, de}));

        primary = Host::Unresolved;
        mirror = Host::Unresolved;
        QVERIFY(!loads(6));
        QCOMPARE(asked, (QStringList{org, de, de}));
        QVERIFY(ImageFailures::isTransient(QStringLiteral("https://tile.openstreetmap.org/15/3/6.png")));
    }

    void testDecodedImagesAreCachedReadyToUpload() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto cachedFormat = [&dir](const QString& name, QImage::Format format) {
            QImage image(8, 8, format);
            image.fill(format == QImage::Format_ARGB32 ? QColor(200, 100, 50, 128) : QColor(Qt::gray));
            const QUrl url = QUrl::fromLocalFile(dir.filePath(name));
            if (!image.save(url.toLocalFile())) return QImage::Format_Invalid;
            AvatarImageProvider provider(false);
            const QScopedPointer<QQuickImageResponse> response(provider.requestImageResponse(url.toString(), QSize(16, 0)));
            QSignalSpy finished(response.data(), &QQuickImageResponse::finished);
            if (!finished.wait(5000)) return QImage::Format_Invalid;
            QImage cached;
            AvatarImageProvider::lookupMemCache(AvatarImageProvider::cacheKey(url) + QStringLiteral("#16x0"), &cached);
            return cached.format();
        };
        QCOMPARE(cachedFormat(QStringLiteral("clear.png"), QImage::Format_ARGB32), QImage::Format_ARGB32_Premultiplied);
        QCOMPARE(cachedFormat(QStringLiteral("gray.png"), QImage::Format_Grayscale8), QImage::Format_Grayscale8);
        AvatarImageProvider::clearMemCache();
    }

    void testTexturesLiveOnlyWhileDrawn() {
        QQuickWindow win;
        win.resize(320, 200);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        const auto picture = [](int shade) {
            QImage image(12, 12, QImage::Format_ARGB32_Premultiplied);
            image.fill(QColor(shade, 0, 0));
            return image;
        };
        QList<PictureProbe*> probes;
        for (int i = 0; i < 24; ++i) probes.append(new PictureProbe(win.contentItem(), picture(i)));
        const QImage shared = picture(200);
        auto* first = new PictureProbe(win.contentItem(), shared);
        auto* second = new PictureProbe(win.contentItem(), shared);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 25);

        delete first;
        while (probes.size() > 4) delete probes.takeLast();
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 5);

        delete second;
        qDeleteAll(probes);
        QVERIFY(!win.grabWindow().isNull());
        QCOMPARE(ScenePaint::liveTextureCountForTesting(&win), 0);
    }

    void testTextBlockKeepsItsLinesWhenNothingWraps() {
        QFont font;
        font.setPixelSize(14);
        Zalos::Core::Paint::TextBlock block;
        block.setPlain(QStringLiteral("fixture first paragraph\nfixture second paragraph"), font);
        const qreal natural = block.naturalWidth();
        block.fit(natural + 40.0);
        QCOMPARE(block.lineCount(), 2);
        const qreal tall = block.height();
        QVERIFY(tall > 0.0);
        block.fit(natural / 4.0);
        QVERIFY(block.lineCount() > 2);
        QVERIFY(block.height() > tall);
        block.fit(natural);
        QCOMPARE(block.lineCount(), 2);
        QCOMPARE(block.height(), tall);
    }

    void testTextBlockRichFastPathAndDocumentFallback() {
        QFont font;
        font.setPixelSize(14);
        const QColor linkColor(QStringLiteral("#0068ff"));
        Zalos::Core::Paint::TextBlock block;

        block.setRich(QStringLiteral("<style>a{color:#0068ff;text-decoration:none}</style>"
                                     "<a href=\"https://example.test/path?a=1&amp;b=2\">example link</a>"),
                      font, linkColor);
        QVERIFY(!block.usesDocumentForTesting());
        const qreal linkNatural = block.naturalWidth();
        QVERIFY(linkNatural > 0.0);
        block.fit(linkNatural + 60.0);
        QCOMPARE(block.lineCount(), 1);
        QVERIFY(block.height() > 0.0);
        QCOMPARE(block.anchorAt(QPointF(8.0, block.height() / 2.0)),
                 QStringLiteral("https://example.test/path?a=1&b=2"));
        QCOMPARE(block.anchorAt(QPointF(linkNatural + 30.0, block.height() / 2.0)), QString());
        QCOMPARE(block.anchorAt(QPointF(8.0, block.height() + 10.0)), QString());

        block.fit(linkNatural / 2.0);
        QVERIFY(block.lineCount() >= 2);
        QCOMPARE(block.anchorAt(QPointF(6.0, 6.0)),
                 QStringLiteral("https://example.test/path?a=1&b=2"));

        block.setRich(QStringLiteral("<a href=\"zalos-mention:u1\">@An</a> fixture tail"), font, linkColor);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(block.naturalWidth() + 40.0);
        QCOMPARE(block.lineCount(), 1);
        QCOMPARE(block.anchorAt(QPointF(6.0, block.height() / 2.0)), QStringLiteral("zalos-mention:u1"));
        QCOMPARE(block.anchorAt(QPointF(block.naturalWidth() - 4.0, block.height() / 2.0)), QString());

        block.setPlain(QStringLiteral("@An fixture tail"), font);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(block.naturalWidth() + 40.0);
        QCOMPARE(block.anchorAt(QPointF(6.0, block.height() / 2.0)), QString());

        block.setRich(QStringLiteral("<span style=\"color:#ff00aa;font-size:18px;\"><b><i><u><s>hi</s></u></i></b></span>"
                                     "<br><span style=\"font-size:19px;\">😄</span>"),
                      font, linkColor);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(400.0);
        QCOMPARE(block.lineCount(), 2);
        QVERIFY(block.height() > 0.0);

        block.setRich(QStringLiteral("<img src=\"image://icon/pacman/19\" width=\"19\" height=\"19\" align=\"top\"/>"), font);
        QVERIFY(block.usesDocumentForTesting());
        block.fit(300.0);
        QVERIFY(block.lineCount() >= 1);
        QVERIFY(block.height() > 0.0);

        block.setRich(QString::fromUtf8("\u00A0\u00A0indented"), font);
        QVERIFY(block.usesDocumentForTesting());

        block.setRich(QStringLiteral("&nbsp;indented"), font);
        QVERIFY(block.usesDocumentForTesting());

        block.setRich(QStringLiteral("<ul><li>one</li></ul>"), font);
        QVERIFY(block.usesDocumentForTesting());

        block.setRich(QStringLiteral("<span style=\"font-family:monospace;\">code</span>"), font);
        QVERIFY(block.usesDocumentForTesting());

        const QString sameAnchorHtml = QStringLiteral("<a href=\"https://example.test/same\">same</a>");
        block.setRich(sameAnchorHtml, font, linkColor);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(block.naturalWidth() + 40.0);
        QCOMPARE(block.anchorAt(QPointF(6.0, block.height() / 2.0)), QStringLiteral("https://example.test/same"));
        block.setPlain(sameAnchorHtml, font);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(block.naturalWidth() + 40.0);
        QCOMPARE(block.anchorAt(QPointF(6.0, block.height() / 2.0)), QString());

        const QString sameDocHtml = QStringLiteral("<ul><li>same doc</li></ul>");
        block.setRich(sameDocHtml, font, linkColor);
        QVERIFY(block.usesDocumentForTesting());
        block.setPlain(sameDocHtml, font);
        QVERIFY(!block.usesDocumentForTesting());

        block.setPlain(QStringLiteral("line 1\nline 2\nline 3"), font, 2);
        block.fit(300.0);
        QCOMPARE(block.lineCount(), 2);
        QVERIFY(block.elided());

        block.setRich(QStringLiteral("<b>line 1</b><br><i>line 2</i><br><u>line 3</u>"), font, linkColor);
        QVERIFY(!block.usesDocumentForTesting());
        block.fit(300.0);
        QCOMPARE(block.lineCount(), 3);
        QVERIFY(!block.elided());

        block.clear();
        QVERIFY(!block.usesDocumentForTesting());
        QVERIFY(block.isEmpty());
    }

    void testWaylandBufferPagesAreDiscarded() {
#ifdef __linux__
        const auto mapBuffer = [](size_t bytes) -> unsigned char* {
            const int fd = ::memfd_create("wayland-shm", MFD_CLOEXEC);
            if (fd < 0) return nullptr;
            void* data = MAP_FAILED;
            if (::ftruncate(fd, off_t(bytes)) == 0) data = ::mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            ::close(fd);
            return data == MAP_FAILED ? nullptr : static_cast<unsigned char*>(data);
        };
        constexpr size_t kLarge = 2 * 1024 * 1024;
        constexpr size_t kSmall = 64 * 1024;
        unsigned char* large = mapBuffer(kLarge);
        unsigned char* small = mapBuffer(kSmall);
        QVERIFY(large != nullptr && small != nullptr);
        std::memset(large, 0xab, kLarge);
        std::memset(small, 0xab, kSmall);
        QCOMPARE(Zalos::Core::Platform::OsRuntime::discardWaylandBufferPages(), 1);
        QCOMPARE(int(large[0]), 0);
        QCOMPARE(int(large[kLarge - 1]), 0);
        QCOMPARE(int(small[0]), 0xab);
        std::memset(large, 0x12, kLarge);
        QCOMPARE(int(large[kLarge - 1]), 0x12);
        ::munmap(large, kLarge);
        ::munmap(small, kSmall);
#else
        QSKIP("Wayland buffers exist on Linux only");
#endif
    }

    void testMemoryMapSortsMappingsByOwner() {
        using Zalos::Core::Platform::MemoryMap;
        const QByteArray smaps =
            "7f0000000000-7f0000100000 rw-p 00000000 00:00 0 \nRss:                1024 kB\nAnonymous:          1024 kB\n"
            "7f0000200000-7f0000300000 rw-s 00000000 00:01 77                         /memfd:wayland-shm (deleted)\nRss: 2048 kB\n"
            "7f0000400000-7f0000500000 r-xp 00001000 fd:00 12                         /opt/fixture/zalos\nRss: 300 kB\nAnonymous: 0 kB\n"
            "7f0000600000-7f0000700000 rw-p 00001000 fd:00 13                         /opt/fixture/lib/libFixture.so.6\nRss: 40 kB\nAnonymous: 8 kB\n"
            "7f0000800000-7f0000900000 r--p 00000000 fd:00 14                         /opt/fixture/My Font.ttf\nRss: 16 kB\n"
            "7ffc00000000-7ffc00100000 rw-p 00000000 00:00 0                          [stack]\nRss: 32 kB\nAnonymous: 32 kB\n"
            "7f0000a00000-7f0000b00000 r--p 00000000 fd:00 15                         /opt/fixture/data.bin\nRss: 4 kB\n";
        const MemoryMap map = MemoryMap::parse(smaps, "/opt/fixture/zalos");
        QCOMPARE(map.mappings, 7);
        QCOMPARE(map.heapKb, 1024);
        QCOMPARE(map.windowBuffersKb, 2048);
        QCOMPARE(map.appKb, 300);
        QCOMPARE(map.librariesKb, 40);
        QCOMPARE(map.writtenPagesKb, 8);
        QCOMPARE(map.fontsKb, 16);
        QCOMPARE(map.stackKb, 32);
        QCOMPARE(map.otherKb, 4);
        QCOMPARE(map.totalKb(), 3464);
        QVERIFY(MemoryMap().report().isEmpty());
#ifdef __linux__
        const MemoryMap own = MemoryMap::ofThisProcess();
        QVERIFY(own.heapKb > 0 && own.appKb > 0 && own.librariesKb > 0);
        QVERIFY2(own.report().startsWith(QStringLiteral("total=")), qPrintable(own.report()));
#endif
    }

    void testRelocationPagesAreReleasedAndReadBack() {
#ifdef __linux__
        const quint64 first = Zalos::Core::Platform::OsRuntime::releaseRelocationPages();
        QVERIFY(first > 0);
        QCOMPARE(Zalos::Core::Platform::OsRuntime::releaseRelocationPages(), first);
        QLibrary library(QStringLiteral("libcurl"), 4);
        if (library.load()) QVERIFY(library.resolve("curl_version") != nullptr);
#else
        QSKIP("Relocation pages are released on Linux only");
#endif
    }

    void testFullRepaintRequestRepaintsTheWholeWindow() {
        QQuickWindow win;
        win.resize(400, 300);
        auto* bg = new BoxProbe(win.contentItem(), QRectF(0, 0, 400, 300), {.fill = QColor(14, 17, 22), .radius = 0.0});
        bg->setSize(QSizeF(400, 300));
        auto* dot = new BoxProbe(win.contentItem(), QRectF(10, 10, 20, 20), {.fill = QColor(230, 235, 240), .radius = 4.0});
        dot->setSize(QSizeF(40, 40));
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QVERIFY(!win.grabWindow().isNull());
        if (!win.rendererInterface() || win.rendererInterface()->graphicsApi() != QSGRendererInterface::Software)
            QSKIP("partial updates belong to the software renderer");
        const qreal dpr = win.effectiveDevicePixelRatio();
        if (!qFuzzyIsNull(dpr - qFloor(dpr))) QSKIP("Qt repaints everything at this ratio");
        QVERIFY(!Zalos::Core::Paint::releaseWindowBuffers(&win));

        static QString lastRegion;
        const QtMessageHandler previous = qInstallMessageHandler(
            [](QtMsgType, const QMessageLogContext&, const QString& message) {
                if (message.startsWith(QLatin1String("render QRegion"))) lastRegion = message;
            });
        QLoggingCategory::setFilterRules(QStringLiteral("qt.scenegraph.softwarecontext.renderer.debug=true"));
        dot->setOpacity(0.5);
        win.grabWindow();
        const QString partial = lastRegion;
        Zalos::Core::Paint::requestFullRepaint(&win);
        win.grabWindow();
        const QString full = lastRegion;
        QLoggingCategory::setFilterRules(QString());
        qInstallMessageHandler(previous);
        QVERIFY2(!partial.isEmpty() && !partial.contains(QLatin1String("400x300")), qPrintable(partial));
        QVERIFY2(full.contains(QLatin1String("0,0 400x300")), qPrintable(full));
    }

    void testCachedPicturesDropTheirPaintEngine() {
#ifdef __GLIBC__
        using Zalos::Core::Platform::AvatarImageOps::makeCircular;
        const auto used = []() {
            const struct mallinfo2 info = ::mallinfo2();
            return info.uordblks + info.hblkhd;
        };
        QImage source(120, 120, QImage::Format_RGB32);
        source.fill(Qt::red);
        constexpr int kCount = 300;
        constexpr int kSide = 60;
        QList<QImage> kept;
        kept.reserve(kCount);
        makeCircular(source, kSide);
        const size_t before = used();
        for (int i = 0; i < kCount; ++i) kept << makeCircular(source, kSide);
        const size_t after = used();
        const size_t each = after > before ? (after - before) / kCount : 0;
        QVERIFY2(each < size_t(kSide * kSide * 4 + 3072), qPrintable(QStringLiteral("%1 bytes per picture").arg(each)));
#else
        QSKIP("needs mallinfo2");
#endif
    }

    void testSlicedBoxLeavesNoPopupGhost() {
        QQuickWindow win;
        win.resize(600, 360);
        win.setColor(QColor(14, 17, 22));
        auto* bg = new BoxProbe(win.contentItem(), QRectF(0, 0, 600, 360), {.fill = QColor(14, 17, 22), .radius = 0.0});
        bg->setSize(QSizeF(600, 360));
        auto* bubble = new BoxProbe(win.contentItem(), QRectF(68, 40, 430, 260), {.fill = QColor(35, 42, 50), .radius = 8.0});
        bubble->setSize(QSizeF(600, 360));
        auto* popup = new BoxProbe(win.contentItem(), QRectF(48, 20, 470, 300), {.fill = QColor(230, 235, 240), .radius = 8.0});
        popup->setZ(10);
        popup->setSize(QSizeF(600, 360));
        auto* small = new BoxProbe(win.contentItem(), QRectF(68, 312, 230, 40),
                                   {.fill = QColor(35, 42, 50), .radius = 8.0, .sliceSmall = true});
        small->setSize(QSizeF(600, 360));

        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        QVERIFY(!win.grabWindow().isNull());

        if (win.rendererInterface()
            && win.rendererInterface()->graphicsApi() == QSGRendererInterface::Software) {
            QVERIFY2(!bubble->sawRectangleNode(), "opaque fill must use image node on software renderer");
        }

        popup->setVisible(false);
        QCoreApplication::processEvents();
        const QImage after = win.grabWindow();
        QVERIFY(!after.isNull());

        int ghosts = 0;
        for (int py = 0; py < after.height(); ++py) {
            for (int px = 0; px < after.width(); ++px) {
                if (after.pixelColor(px, py).red() > 45) ++ghosts;
            }
        }
        QCOMPARE(ghosts, 0);

        const qreal dpr = win.effectiveDevicePixelRatio();
        const int cx0 = qCeil(70.0 * dpr);
        const int cx1 = qFloor(496.0 * dpr);
        for (int py : {qRound(48.0 * dpr), qRound(292.0 * dpr)}) {
            for (int px = cx0; px < cx1; ++px) {
                QCOMPARE(after.pixelColor(px, py), QColor(35, 42, 50));
            }
        }
        for (int py = qCeil(321.0 * dpr); py < qFloor(343.0 * dpr); ++py) {
            for (int px = qCeil(70.0 * dpr); px < qFloor(296.0 * dpr); ++px) {
                QCOMPARE(after.pixelColor(px, py), QColor(35, 42, 50));
            }
        }
        for (int px = qCeil(78.0 * dpr); px < qFloor(288.0 * dpr); ++px) {
            QCOMPARE(after.pixelColor(px, qCeil(313.0 * dpr)), QColor(35, 42, 50));
            QCOMPARE(after.pixelColor(px, qFloor(350.0 * dpr)), QColor(35, 42, 50));
        }
    }

    void testInputActivityFollowsLastPointerDevice() {
        using Zalos::Core::Platform::InputActivity;
        QWindow win;
        win.resize(200, 200);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));
        InputActivity activity;
        win.installEventFilter(&activity);
        QCOMPARE(activity.touchActive(), false);
        QSignalSpy spy(&activity, &InputActivity::touchActiveChanged);
        QPointingDevice* touch = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
        const QPoint point(50, 50);
        QTest::touchEvent(&win, touch).press(0, point, &win);
        QTest::touchEvent(&win, touch).release(0, point, &win);
        QCOMPARE(activity.touchActive(), true);
        QTest::mouseClick(&win, Qt::LeftButton, Qt::NoModifier, point);
        QCOMPARE(activity.touchActive(), false);
        QCOMPARE(spy.count(), 2);
        QTest::touchEvent(&win, touch).press(0, point, &win);
        QTest::touchEvent(&win, touch).release(0, point, &win);
        QCOMPARE(activity.touchActive(), true);
        const QPointingDevice touchpad(QStringLiteral("fixture touchpad"), 4242, QInputDevice::DeviceType::TouchPad,
                                       QPointingDevice::PointerType::Finger, QInputDevice::Capability::Position, 1, 3);
        QMouseEvent touchpadPress(QEvent::MouseButtonPress, QPointF(point), QPointF(win.mapToGlobal(point)), Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier, &touchpad);
        QCoreApplication::sendEvent(&win, &touchpadPress);
        QCOMPARE(activity.touchActive(), false);
        win.removeEventFilter(&activity);
    }

    void testZaloBrandQrIsWhiteWithBlackDotsAndBadge() {
        const int dim = 21;
        QList<bool> modules(dim * dim, false);
        for (int i = 0; i < dim * dim; i += 3) modules[i] = true;
        const QString url = Zalos::Core::Platform::QrImageProvider::publish(
            dim, modules, Zalos::Core::Platform::QrImageProvider::Style::ZaloBrand);
        QVERIFY(!url.isEmpty());
        Zalos::Core::Platform::QrImageProvider provider;
        QSize size;
        const QImage image = provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(300, 300));
        QCOMPARE(image.size(), QSize(300, 300));
        QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));
        const double cell = 300.0 / (dim + 8);
        const double centre = (4 + dim / 2.0) * cell;
        const double radius = dim * cell * 0.125;
        QCOMPARE(image.pixelColor(int(centre), int(centre - 0.95 * radius)), QColor(Qt::black));
    }

    void testQrImageProviderRendersPublishedMatrix() {
        const QList<bool> modules{true, false, false, true};
        const QString url = Zalos::Core::Platform::QrImageProvider::publish(
            2, modules, Zalos::Core::Platform::QrImageProvider::Style::Plain);
        QVERIFY(url.startsWith(QStringLiteral("image://qr/")));
        Zalos::Core::Platform::QrImageProvider provider;
        QSize size;
        const QImage image = provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(64, 64));
        QCOMPARE(size, QSize(64, 64));
        QCOMPARE(image.size(), QSize(64, 64));
        QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));
        QVERIFY(Zalos::Core::Platform::QrImageProvider::publish(
                    0, {}, Zalos::Core::Platform::QrImageProvider::Style::Plain).isEmpty());
    }

    void testQrImageProviderDrawsCenteredBadge() {
        constexpr int dim = 29;
        QList<bool> modules(dim * dim, false);
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 7; ++x) modules[y * dim + x] = true;
        }
        for (int y = 10; y < 19; ++y) {
            for (int x = 10; x < 19; ++x) modules[y * dim + x] = true;
        }
        QImage badge(48, 24, QImage::Format_ARGB32);
        badge.fill(QColor(0, 150, 60));
        const QString url = Zalos::Core::Platform::QrImageProvider::publish(
            dim, modules, Zalos::Core::Platform::QrImageProvider::Style::Plain, badge);
        Zalos::Core::Platform::QrImageProvider provider;
        QSize size;
        const QImage image = provider.requestImage(url.mid(QStringLiteral("image://qr/").size()), &size, QSize(300, 300));
        QCOMPARE(image.size(), QSize(300, 300));
        const QColor center = image.pixelColor(150, 150);
        QVERIFY2(center.green() > center.red() + 40 && center.green() > center.blue() + 20, qPrintable(center.name()));
        const qreal cell = 300.0 / (dim + 4);
        QCOMPARE(image.pixelColor(int((2 + 3.5) * cell), int((2 + 3.5) * cell)), QColor(Qt::black));
        Zalos::Core::Platform::QrImageProvider::clearRegistry();
    }

    void testQrImageProviderDrawsCircularAvatarBadge() {
        constexpr int dim = 29;
        QList<bool> modules(dim * dim, false);
        for (int i = 0; i < dim * dim; i += 2) modules[i] = true;
        QImage avatar(128, 128, QImage::Format_ARGB32);
        avatar.fill(QColor(220, 40, 40));
        Zalos::Core::Platform::QrImageProvider provider;

        const QString brandUrl = Zalos::Core::Platform::QrImageProvider::publish(
            dim, modules, Zalos::Core::Platform::QrImageProvider::Style::ZaloBrand,
            avatar, Zalos::Core::Platform::QrImageProvider::BadgeShape::Circle);
        QSize size;
        const QImage brandImage = provider.requestImage(brandUrl.mid(QStringLiteral("image://qr/").size()), &size, QSize(300, 300));
        const QColor brandCenter = brandImage.pixelColor(150, 150);
        QVERIFY2(brandCenter.red() > brandCenter.green() + 100, qPrintable(brandCenter.name()));
        const qreal cell = 300.0 / (dim + 8);
        const qreal radius = dim * cell * 0.125;
        const QColor halo = brandImage.pixelColor(150, int(150 - radius * 1.1));
        QCOMPARE(halo, QColor(Qt::white));

        QImage rawQr(300, 300, QImage::Format_ARGB32);
        rawQr.fill(Qt::white);
        const QString rawUrl = Zalos::Core::Platform::QrImageProvider::publishImage(
            rawQr, avatar, Zalos::Core::Platform::QrImageProvider::BadgeShape::Circle);
        const QImage rawImage = provider.requestImage(rawUrl.mid(QStringLiteral("image://qr/").size()), &size, QSize(300, 300));
        const QColor rawCenter = rawImage.pixelColor(150, 150);
        QVERIFY2(rawCenter.red() > rawCenter.green() + 100, qPrintable(rawCenter.name()));

        const QImage initials = Zalos::Core::Platform::QrImageProvider::initialsAvatar(
            QStringLiteral("Fixture User"), QColor(30, 120, 200), 128);
        QCOMPARE(initials.size(), QSize(128, 128));
        QVERIFY(initials.pixelColor(4, 4).blue() > initials.pixelColor(4, 4).red() + 100);
        Zalos::Core::Platform::QrImageProvider::clearRegistry();
    }

    void testInitialsKeepWholeCharacters() {
        const QString flower = QStringLiteral("🌸");
        const QString flag = QStringLiteral("🇻🇳");
        const QString family = QStringLiteral("👨\u200D👩\u200D👧");
        const QString name = QStringLiteral("Đức Anh");
        const QString accented = QStringLiteral("Ánh Ức");
        const auto split = [](const QString& text) { return text.normalized(QString::NormalizationForm_D); };
        const auto joined = [](const QString& text) { return text.normalized(QString::NormalizationForm_C); };

        QCOMPARE(firstGrapheme(QString()), QString());
        QCOMPARE(firstGrapheme(QStringLiteral("L")), QStringLiteral("L"));
        QCOMPARE(firstGrapheme(QStringLiteral("Lan")), QStringLiteral("L"));
        QCOMPARE(firstGrapheme(flower + QStringLiteral("Lan")), flower);
        QCOMPARE(firstGrapheme(flag + flag), flag);
        QCOMPARE(firstGrapheme(family + QStringLiteral("A")), family);
        QCOMPARE(joined(firstGrapheme(split(accented))), QStringLiteral("Á"));

        TextUtils utils;
        const QList<std::pair<QString, QString>> initials{
            {QString(), QString()},
            {QStringLiteral("  \t "), QString()},
            {QStringLiteral("lan"), QStringLiteral("L")},
            {QStringLiteral(" Fixture  Middle user "), QStringLiteral("FU")},
            {name, QStringLiteral("ĐA")},
            {split(name), QStringLiteral("ĐA")},
            {accented, QStringLiteral("ÁỨ")},
            {split(accented), QStringLiteral("ÁỨ")},
            {flower + QStringLiteral(" Lan"), flower + QLatin1Char('L')},
            {QStringLiteral("Lan ") + flower, QLatin1Char('L') + flower},
            {flag + QStringLiteral(" An"), flag + QLatin1Char('A')},
            {family, family},
        };
        for (const auto& [text, letters] : initials) QCOMPARE(joined(utils.avatarInitials(text)), letters);

        const auto badge = [](const QString& text) { return QrImageProvider::initialsAvatar(text, QColor(30, 120, 200), 128); };
        const QImage blank = badge(QString());
        QCOMPARE(badge(QStringLiteral("   ")), blank);
        QVERIFY(badge(QStringLiteral("Lan")) != blank);
        QCOMPARE(badge(QStringLiteral("Lan")), badge(QStringLiteral("La")));
        QVERIFY(badge(QStringLiteral("Lan")) != badge(QStringLiteral("L")));
        QCOMPARE(badge(name), badge(QStringLiteral("ĐA")));
        QCOMPARE(badge(split(name)), badge(QStringLiteral("ĐA")));
        QCOMPARE(badge(flower + QStringLiteral(" Lan")), badge(flower + QLatin1Char('L')));
        QCOMPARE(badge(QStringLiteral("Lan ") + flower), badge(QLatin1Char('L') + flower));
        QCOMPARE(badge(flag + QStringLiteral(" An")), badge(flag + QLatin1Char('A')));
        QCOMPARE(badge(family + QStringLiteral(" An")), badge(family + QLatin1Char('A')));
    }

    void testNoMultimediaBackendDegradesHonestly() {
        qputenv("ZALOS_NO_MULTIMEDIA", "1");
        QVERIFY(!Zalos::Core::Platform::MultimediaSupport::available());
        QVERIFY(!Zalos::Core::Platform::MultimediaSupport::unavailableReason().isEmpty());
        {
            ZaloClient client;
            QVERIFY(!client.multimediaAvailable());
            QSignalSpy notices(&client, &ZaloClient::notice);
            client.voicePlayback()->toggleVoice(QStringLiteral("m-fixture"), QStringLiteral("https://example.invalid/voice.m4a"));
            QCOMPARE(notices.count(), 1);
            client.voiceRecorder()->refreshAvailability();
            QCOMPARE(client.voiceRecorder()->unavailableReason(), QStringLiteral("no_multimedia"));
            QVERIFY(!Zalos::Core::Call::CameraSender::cameraAvailable());
            QCOMPARE(client.calls()->devices()->labels(QStringLiteral("cam"), QString()), QStringList{QString()});
            QCOMPARE(client.calls()->devices()->labels(QStringLiteral("mic"), QString()), QStringList{QString()});
        }
        qunsetenv("ZALOS_NO_MULTIMEDIA");
    }

    void testAuthValidationEdgeCases() {
        ZaloClient client;
        client.logout();
        QCOMPARE(client.isLoggedIn(), false);

        QrLogin* qr = client.qrLogin();
        qr->refresh();
        QVERIFY(qr->secondsRemaining() > 0);
        QCOMPARE(qr->matrix().size(), qr->size() * qr->size());
        QCOMPARE(qr->step(), 0);

        qr->showCode(QStringLiteral("data:image/png;base64,aW1n"), QStringLiteral("token-fixture"));
        qr->showScanned(QStringLiteral("Fixture Scanner"), QString());
        client.logout();
        QCOMPARE(qr->step(), 0);
        QCOMPARE(qr->size(), 0);
        QVERIFY(qr->imageUrl().isEmpty());
        QVERIFY(qr->scannedUserName().isEmpty());
    }

    void testLogoutForgetsAccountState() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-forget-me"));
        client.setUserForTesting(QStringLiteral("u-forget-a"), QStringLiteral("Fixture A"), QString());
        client.setComposerUrgency(1);
        const QString brokenUrl = QStringLiteral("https://example.invalid/broken.png");
        client.markMediaBroken(brokenUrl);
        emit client.apiClient()->qrConfirmed();
        QVERIFY(client.isLoggingIn());
        QCOMPARE(client.displayNameOf(QStringLiteral("u-forget-a")), QStringLiteral("Fixture A"));

        client.logout();
        QVERIFY(!client.isLoggedIn());
        QVERIFY(!client.isLoggingIn());
        QVERIFY(client.myUid().isEmpty());
        QVERIFY(client.currentConversationId().isEmpty());
        QCOMPARE(client.composerUrgency(), 0);
        QVERIFY(!client.isMediaBroken(brokenUrl));
        QVERIFY(client.displayNameOf(QStringLiteral("u-forget-a")).isEmpty());
        QCOMPARE(client.kikiState(), QStringLiteral("idle"));
    }

    void testQrSignInCodeLifecycle() {
        int requests = 0;
        QrLogin::Hooks hooks;
        hooks.isLoggedIn = []() { return false; };
        hooks.isLoggingIn = []() { return false; };
        hooks.requestCode = [&requests]() { ++requests; };
        QrLogin qr(std::move(hooks));
        QSignalSpy codeChanged(&qr, &QrLogin::codeChanged);
        QSignalSpy matrixChanged(&qr, &QrLogin::matrixChanged);
        QSignalSpy stepChanged(&qr, &QrLogin::stepChanged);

        qr.showCode(QStringLiteral("data:image/png;base64,aW1n"), QStringLiteral("token-fixture"));
        QCOMPARE(codeChanged.count(), 1);
        QCOMPARE(matrixChanged.count(), 1);
        QVERIFY(qr.size() > 0);
        QCOMPARE(qr.matrix().size(), qr.size() * qr.size());
        QVERIFY(!qr.renderedUrl().isEmpty());

        qr.showScanned(QStringLiteral("Fixture Scanner"), QStringLiteral("https://example.invalid/a.jpg"));
        QCOMPARE(qr.step(), 1);
        QCOMPARE(requests, 0);
        qr.cancelScan();
        QCOMPARE(requests, 1);
        QCOMPARE(qr.step(), 0);
        QVERIFY(qr.scannedUserName().isEmpty());
        QVERIFY(qr.imageUrl().isEmpty());
        QVERIFY(qr.renderedUrl().isEmpty());

        qr.showCode(QStringLiteral("data:image/png;base64,aW1n"), QStringLiteral("token-fixture"));
        codeChanged.clear();
        stepChanged.clear();
        qr.reset();
        QCOMPARE(requests, 1);
        QCOMPARE(codeChanged.count(), 1);
        QCOMPARE(stepChanged.count(), 1);
        QCOMPARE(qr.size(), 0);
        QVERIFY(qr.imageUrl().isEmpty());
    }

    void testCryptoEngineSafety() {
        std::string privKey = "A1B2C3D4E5F60718293A4B5C6D7E8F90";
        auto derivedKey = DbCross::deriveAes256Key(privKey);
        QCOMPARE(static_cast<int>(derivedKey.size()), 32);
    }

    void testIrCameraNames() {
        QVERIFY(MediaUtils::isIrCamera("Integrated IR Camera"));
        QVERIFY(MediaUtils::isIrCamera("Windows Hello Infrared Sensor"));
        QVERIFY(!MediaUtils::isIrCamera("HD Web Camera 1080p"));
    }

    void testRemoteImageFormatAllowlist() {
        QImage pixel(2, 2, QImage::Format_RGB32);
        pixel.fill(Qt::white);
        QByteArray png;
        QBuffer pngBuf(&png);
        pngBuf.open(QIODevice::WriteOnly);
        QVERIFY(pixel.save(&pngBuf, "PNG"));
        QVERIFY(MediaUtils::isAllowedImageBytes(png));
        QVERIFY(MediaUtils::isAllowedImageFormat("jpeg"));
        QVERIFY(!MediaUtils::isAllowedImageFormat("svg"));

        const QByteArray svg = QByteArrayLiteral(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"2\" height=\"2\"><rect width=\"2\" height=\"2\"/></svg>");
        QVERIFY(!MediaUtils::isAllowedImageBytes(svg));
        QVERIFY(!MediaUtils::isAllowedImageBytes(QByteArrayLiteral("not an image")));
        QVERIFY(!MediaUtils::isAllowedImageBytes(QByteArray()));
    }

    void testTimestampedSaveNamesNeverCollide() {
        const QDateTime when(QDate(2026, 3, 4), QTime(5, 6, 7));
        QCOMPARE(MediaUtils::timestampedFileName(QStringLiteral("zalos-screenshot.png"), when),
                 QStringLiteral("zalos-screenshot_20260304_050607.png"));
        QCOMPARE(MediaUtils::timestampedFileName(QStringLiteral("photo.sample.jpg"), when),
                 QStringLiteral("photo.sample_20260304_050607.jpg"));
        QCOMPARE(MediaUtils::timestampedFileName(QStringLiteral("noext"), when), QStringLiteral("noext_20260304_050607"));
        QCOMPARE(MediaUtils::timestampedFileName(QStringLiteral("  "), when), QStringLiteral("zalos_20260304_050607"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString first = MediaUtils::availableTimestampedPath(dir.path(), QStringLiteral("shot.png"), when);
        QCOMPARE(QFileInfo(first).fileName(), QStringLiteral("shot_20260304_050607.png"));
        QFile f1(first);
        QVERIFY(f1.open(QIODevice::WriteOnly));
        f1.close();
        const QString second = MediaUtils::availableTimestampedPath(dir.path(), QStringLiteral("shot.png"), when);
        QCOMPARE(QFileInfo(second).fileName(), QStringLiteral("shot_20260304_050607-2.png"));
        QFile f2(second);
        QVERIFY(f2.open(QIODevice::WriteOnly));
        f2.close();
        QCOMPARE(QFileInfo(MediaUtils::availableTimestampedPath(dir.path(), QStringLiteral("shot.png"), when)).fileName(),
                 QStringLiteral("shot_20260304_050607-3.png"));
    }

    void testRenderGuardFallsBackToSoftware() {
        namespace RG = Zalos::Core::Platform::RenderGuard;
        using RP = Zalos::Core::Platform::RenderProfile;
        QSettings s;
        for (const char* k : {"render/guardVersion", "render/hardwareAcceleration", "render/hardwareFailed",
                              "render/vulkanBroken", "render/pending"}) s.remove(k);
        s.setValue("render/guardVersion", 2);
        s.setValue("render/hardwareAcceleration", true);
        s.sync();
        QVERIFY(!RG::hardwareAccelerationEnabled());
        QVERIFY(!RP::probeSystem().hardwareAcceleration);
        QVERIFY(RG::lastFailure().isEmpty());

        RG::setHardwareAccelerationEnabled(true);
        QVERIFY(RP::probeSystem().hardwareAcceleration);
        RG::markAttempt(RP::Backend::OpenGL);
        RG::markFirstFrame();
        QVERIFY(RP::probeSystem().hardwareAcceleration);

        RG::markAttempt(RP::Backend::Default);
        const RP::Inputs afterCrash = RP::probeSystem();
        QVERIFY(!afterCrash.hardwareAcceleration);
        QCOMPARE(afterCrash.hardwareFailed, QStringLiteral("default"));
        QVERIFY(!afterCrash.vulkanFailedBefore);
        QCOMPARE(RP::decide(afterCrash).backend, RP::Backend::Software);
        {
            Zalos::Core::Network::ZaloClient client;
            QVERIFY(!client.render()->hardwareAcceleration());
            QVERIFY(client.render()->accelerationFailed());
            QVERIFY(!client.render()->restartRequired());
            client.render()->setHardwareAcceleration(true);
            QVERIFY(!client.render()->accelerationFailed());
            QVERIFY(client.render()->restartRequired());
        }
        QVERIFY(RG::lastFailure().isEmpty());
        QVERIFY(RG::hardwareAccelerationEnabled());

        RG::recordFailure(RP::Backend::Vulkan);
        QVERIFY(!RG::hardwareAccelerationEnabled());
        QCOMPARE(RG::lastFailure(), QStringLiteral("vulkan"));
        QVERIFY(RG::vulkanFailedBefore());
        RG::setHardwareAccelerationEnabled(true);
        RP::Inputs retry = RP::probeSystem();
        retry.hasRenderNode = true;
        retry.qtHasVulkan = true;
        QCOMPARE(RP::decide(retry).backend, RP::Backend::OpenGL);

        RG::recordFailure(RP::Backend::Software);
        QVERIFY(RG::hardwareAccelerationEnabled());

        for (const char* k : {"render/guardVersion", "render/hardwareAcceleration", "render/hardwareFailed",
                              "render/vulkanBroken", "render/pending"}) s.remove(k);
        s.sync();
    }

    void testRequestsUseHttp11() {
        ZaloClient client;
        QNetworkReply* reply = client.apiClient()->session()->getWithCookies(QUrl("https://127.0.0.1:9/fixture"));
        QVERIFY(reply != nullptr);
        QCOMPARE(reply->request().attribute(QNetworkRequest::Http2AllowedAttribute).toBool(), false);
        reply->abort();
        reply->deleteLater();
    }

    void testMonochromeTrayIconIsTintedZMark() {
        const QColor tint(QStringLiteral("#123456"));
        const QImage icon = Zalos::Core::Platform::SystemTrayController::symbolicIconImage(tint);
        QVERIFY(!icon.isNull());
        QCOMPARE(icon.size(), QSize(64, 64));
        QCOMPARE(icon.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(icon.pixelColor(63, 63).alpha(), 0);
        QCOMPARE(icon.pixelColor(2, 32).alpha(), 0);
        QCOMPARE(icon.pixelColor(32, 9).alpha(), 255);
        QCOMPARE(icon.pixelColor(32, 14).alpha(), 255);
        QCOMPARE(icon.pixelColor(28, 32).alpha(), 255);
        QCOMPARE(icon.pixelColor(32, 50).alpha(), 255);
        QCOMPARE(icon.pixelColor(32, 55).alpha(), 255);
        QCOMPARE(icon.pixelColor(32, 11).alpha(), 0);
        QCOMPARE(icon.pixelColor(32, 52).alpha(), 0);
        QCOMPARE(icon.pixelColor(13, 24).alpha(), 0);
        int opaque = 0;
        for (int y = 0; y < icon.height(); ++y) {
            for (int x = 0; x < icon.width(); ++x) {
                const QColor px = icon.pixelColor(x, y);
                if (px.alpha() != 255) continue;
                ++opaque;
                QCOMPARE(px.red(), tint.red());
                QCOMPARE(px.green(), tint.green());
                QCOMPARE(px.blue(), tint.blue());
            }
        }
        QVERIFY(opaque > 0);
    }

    void testExternalUrlNormalisation() {
        QCOMPARE(LinkOpener::externalUrl(QStringLiteral("zalo.me/fixture")).host(), QStringLiteral("zalo.me"));
        QVERIFY(LinkOpener::externalUrl(QStringLiteral("  https://example.com/a?b=1 ")).isValid());
        QVERIFY(LinkOpener::externalUrl(QStringLiteral("mailto:fixture@example.com")).isValid());
        QVERIFY(LinkOpener::externalUrl(QStringLiteral("file:///tmp/fixture.txt")).isLocalFile());
        QVERIFY(!LinkOpener::externalUrl(QString()).isValid());
        QVERIFY(!LinkOpener::externalUrl(QStringLiteral("   ")).isValid());
        QVERIFY(!LinkOpener::externalUrl(QStringLiteral("javascript:alert(1)")).isValid());
        QVERIFY(!LinkOpener::externalUrl(QStringLiteral("smb://fixture.invalid/share")).isValid());
        QVERIFY(!LinkOpener::externalUrl(QStringLiteral("steam://run/1")).isValid());
        QVERIFY(!LinkOpener::externalUrl(QStringLiteral("vscode://fixture.invalid/x")).isValid());
        QVERIFY(LinkOpener::externalUrl(QStringLiteral("tel:0000")).isValid());
    }

    void testLinkCardHrefFallbacks() {
        QCOMPARE(MessageParser::linkHrefOf(QJsonObject{{"href", "https://example.com/a"}}, {}), QStringLiteral("https://example.com/a"));
        QCOMPARE(MessageParser::linkHrefOf(QJsonObject{{"href", ""}}, QJsonObject{{"href", "https://vt.example.com/x"}}),
                 QStringLiteral("https://vt.example.com/x"));
        QCOMPARE(MessageParser::linkHrefOf(QJsonObject{{"title", "Xem https://m.example.com/watch?v=1."}}, {}),
                 QStringLiteral("https://m.example.com/watch?v=1"));
        QCOMPARE(MessageParser::linkHrefOf(QJsonObject{{"description", "www.example.com/p"}}, {}),
                 QStringLiteral("https://www.example.com/p"));
        QVERIFY(MessageParser::linkHrefOf(QJsonObject{{"title", "Fixture"}}, {}).isEmpty());
    }

    void testExternalLaunchEnvironmentDropsBundledRuntime() {
        QProcessEnvironment env;
        env.insert("APPDIR", "/tmp/.mount_fixture");
        env.insert("APPIMAGE", "/home/fixture/Zalos.AppImage");
        env.insert("LD_LIBRARY_PATH", "/tmp/.mount_fixture/usr/lib/qt6-fallback/lib:/tmp/.mount_fixture/usr/lib:/usr/local/lib");
        env.insert("PATH", "/tmp/.mount_fixture/usr/bin:/usr/bin");
        env.insert("XDG_DATA_DIRS", "/tmp/.mount_fixture/usr/share:/usr/share");
        env.insert("QT_PLUGIN_PATH", "/usr/lib/zalos/qt6/plugins");
        env.insert("QML_IMPORT_PATH", "/usr/lib/zalos/qt6/qml");
        env.insert("GLIBC_TUNABLES", "glibc.malloc.arena_max=2");
        env.insert("ZALOS_BUNDLED_QT", "1");
        env.insert("HOME", "/home/fixture");
        const QProcessEnvironment out = Zalos::Core::Fs::FileUtils::launchEnvironment(env);
        QCOMPARE(out.value("LD_LIBRARY_PATH"), QStringLiteral("/usr/local/lib"));
        QCOMPARE(out.value("PATH"), QStringLiteral("/usr/bin"));
        QCOMPARE(out.value("XDG_DATA_DIRS"), QStringLiteral("/usr/share"));
        QCOMPARE(out.value("HOME"), QStringLiteral("/home/fixture"));
        for (const char* key : {"APPDIR", "APPIMAGE", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "GLIBC_TUNABLES", "ZALOS_BUNDLED_QT"})
            QVERIFY2(!out.contains(QString::fromLatin1(key)), key);

        QProcessEnvironment deb;
        deb.insert("LD_LIBRARY_PATH", "/usr/lib/zalos/qt6/lib");
        const QProcessEnvironment debOut = Zalos::Core::Fs::FileUtils::launchEnvironment(deb);
        QVERIFY(!debOut.contains("LD_LIBRARY_PATH"));
        QVERIFY(!debOut.value("PATH").isEmpty());
    }

    void testInheritedFilesStayOutOfChildren() {
#ifndef Q_OS_LINUX
        QSKIP("needs /proc/self/fd");
#else
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const int opened = ::open(QFile::encodeName(dir.path()).constData(), O_RDONLY | O_DIRECTORY);
        QVERIFY(opened >= 0);
        const int inherited = ::fcntl(opened, F_DUPFD, 200);
        ::close(opened);
        QVERIFY(inherited >= 200);
        const auto closeInherited = qScopeGuard([inherited] { ::close(inherited); });
        const auto childSeesIt = [inherited] {
            return QProcess::execute(QStringLiteral("sh"), {QStringLiteral("-c"), QStringLiteral("test -e /proc/$$/fd/%1").arg(inherited)});
        };
        QCOMPARE(childSeesIt(), 0);
        Zalos::Core::Fs::FileUtils::hideInheritedFilesFromChildren();
        QCOMPARE(childSeesIt(), 1);
        QVERIFY(::fcntl(inherited, F_GETFD) & FD_CLOEXEC);
        for (const int fd : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO}) {
            const int flags = ::fcntl(fd, F_GETFD);
            QVERIFY(flags < 0 || !(flags & FD_CLOEXEC));
        }
#endif
    }

    void testLeftoverMountsAreOnlyThoseOfFinishedRuns() {
#ifndef Q_OS_LINUX
        QSKIP("needs /proc");
#else
        using Zalos::Core::Platform::LeftoverMount;
        using Zalos::Core::Platform::LeftoverMounts;
        QTemporaryDir proc;
        QVERIFY(proc.isValid());
        const auto writeFile = [&proc](const QString& name, const QByteArray& content) {
            QFile file(proc.filePath(name));
            return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
        };
        const auto addProcess = [&](const QString& pid, const QString& exe, const QList<std::pair<int, QString>>& files,
                                    const QByteArray& maps = {}) {
            if (!QDir(proc.path()).mkpath(pid + QStringLiteral("/fd"))) return false;
            bool ok = writeFile(pid + QStringLiteral("/maps"), maps);
            ok = QFile::link(exe, proc.filePath(pid + QStringLiteral("/exe"))) && ok;
            ok = QFile::link(QStringLiteral("/"), proc.filePath(pid + QStringLiteral("/cwd"))) && ok;
            for (const auto& [fd, target] : files)
                ok = QFile::link(target, proc.filePath(QStringLiteral("%1/fd/%2").arg(pid).arg(fd))) && ok;
            return ok;
        };
        const QString oldest = QStringLiteral("/tmp/.mount_ZalosAAAAAA");
        const QString older = QStringLiteral("/tmp/.mount_ZalosBBBBBB");
        const QString own = QStringLiteral("/tmp/.mount_ZalosCCCCCC");
        const QString starting = QStringLiteral("/tmp/.mount_ZalosDDDDDD");
        const QString other = QStringLiteral("/tmp/.mount_OtherEEEEEE");
        const QString image = QStringLiteral("/home/fixture/Zalos.AppImage");
        const QString fuse = QStringLiteral("/dev/fuse");
        QVERIFY(QDir(proc.path()).mkpath(QStringLiteral("self")));
        QByteArray mountInfo = "20 1 0:5 / /proc rw - proc proc rw\n";
        int connection = 101;
        for (const QString& mount : {oldest, older, own, starting, other})
            mountInfo += "30 1 0:" + QByteArray::number(connection++) + " / " + mount.toUtf8() + " ro,nosuid shared:1 - fuse.App App ro\n";
        QVERIFY(writeFile(QStringLiteral("self/mountinfo"), mountInfo));

        QVERIFY(addProcess(QStringLiteral("10"), image, {{5, fuse}}));
        QVERIFY(addProcess(QStringLiteral("11"), image, {{5, fuse}, {1023, oldest}}));
        QVERIFY(addProcess(QStringLiteral("12"), image, {{6, fuse}, {1023, older}}));
        QVERIFY(addProcess(QStringLiteral("13"), own + QStringLiteral("/usr/bin/zalos"), {{1023, own}}));
        QVERIFY(addProcess(QStringLiteral("14"), image, {{1023, starting}}));
        QVERIFY(addProcess(QStringLiteral("15"), image, {{5, fuse}, {1023, other}}));
        QVERIFY(addProcess(QStringLiteral("16"), image, {{5, fuse}, {1023, own}}));

        const auto found = [&proc, &own] {
            QList<LeftoverMount> mounts = LeftoverMounts::find(proc.path(), own);
            std::sort(mounts.begin(), mounts.end(), [](const auto& a, const auto& b) { return a.connection < b.connection; });
            return mounts;
        };
        QCOMPARE(found(), (QList<LeftoverMount>{{oldest, 101}, {older, 102}}));

        QVERIFY(addProcess(QStringLiteral("17"), older + QStringLiteral("/usr/bin/zalos"), {}));
        QCOMPARE(found(), (QList<LeftoverMount>{{oldest, 101}}));
        QVERIFY(addProcess(QStringLiteral("18"), QStringLiteral("/usr/bin/sh"), {},
                           "7f00-7f01 r--p 0 0:101 9 " + oldest.toUtf8() + "/usr/lib/libfixture.so\n"));
        QVERIFY(found().isEmpty());
#endif
    }

    void testPrintPortalPdfAndLpErrors() {
        using Zalos::Core::Platform::PrintPortal;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage wide(400, 200, QImage::Format_RGB32);
        wide.fill(Qt::darkCyan);
        const QString autoPath = dir.filePath(QStringLiteral("auto.pdf"));
        QVERIFY(PrintPortal::writePdf(wide, autoPath, QStringLiteral("Fixture"), {}));
        QFile autoPdf(autoPath);
        QVERIFY(autoPdf.open(QIODevice::ReadOnly));
        QVERIFY(autoPdf.read(5) == QByteArrayLiteral("%PDF-"));
        QVERIFY(autoPdf.size() > 1000);

        const QVariantMap setup{{QStringLiteral("Width"), 148.0}, {QStringLiteral("Height"), 210.0},
                                {QStringLiteral("Orientation"), QStringLiteral("portrait")},
                                {QStringLiteral("MarginTop"), 5.0}, {QStringLiteral("MarginLeft"), 5.0}};
        QVERIFY(PrintPortal::writePdf(wide, dir.filePath(QStringLiteral("a5.pdf")), QStringLiteral("Fixture"), setup));
        QVERIFY(!PrintPortal::writePdf(QImage(), dir.filePath(QStringLiteral("none.pdf")), QStringLiteral("Fixture"), {}));

        QCOMPARE(PrintPortal::classifyLpFailure(QStringLiteral("lp: Error - No default destination.")), PrintPortal::Result::NoPrinter);
        QCOMPARE(PrintPortal::classifyLpFailure(QStringLiteral("lp: The printer or class does not exist.")), PrintPortal::Result::Failed);
        QCOMPARE(PrintPortal::classifyLpFailure(QStringLiteral("lp: Scheduler not responding.")), PrintPortal::Result::NoPrinter);
    }

    void testExpiredMediaRunKeepsHoverActions() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        auto* session = client.apiClient()->session();
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QString dead = QStringLiteral("https://expired.invalid/zalos-fixture.jpg");
        auto msg = [&](const QString& id, const QString& type, const QJsonValue& content, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-run"}, {"idTo", "u-me"},
                               {"msgType", type}, {"content", content}, {"ts", QString::number(ts)}};
        };
        QJsonArray msgs{
            msg("9401", "chat.photo", QJsonObject{{"thumb", dead}, {"href", dead}, {"title", ""}}, now - 90000),
            msg("9402", "chat.photo", QJsonObject{{"thumb", dead}, {"href", dead}, {"title", ""}}, now - 80000),
            msg("9403", "chat.video.msg", QJsonObject{{"thumb", dead}, {"href", dead}, {"title", ""}}, now - 70000),
        };
        client.setUserForTesting("u-run", "Fixture Run", "");
        emit session->messagesReceived(msgs, false, true);
        client.selectConversation("u-run", "Fixture Run", "");
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        std::function<QQuickItem*(QQuickItem*, const QString&)> findItem = [&](QQuickItem* root, const QString& name) -> QQuickItem* {
            if (!root) return nullptr;
            if (root->objectName() == name) return root;
            for (QQuickItem* child : root->childItems()) {
                if (QQuickItem* hit = findItem(child, name)) return hit;
            }
            return nullptr;
        };
        QQuickItem* tile = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((tile = findItem(window->contentItem(), QStringLiteral("mediaRunTile"))) != nullptr, 5000);
        QTest::qWait(1500);

        const QPointF center = tile->mapToScene(QPointF(tile->width() / 2.0, tile->height() / 2.0));
        QTest::mouseMove(window, center.toPoint());
        QTest::qWait(300);
        QQuickItem* actions = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((actions = findItem(window->contentItem(), QStringLiteral("messageActions"))) != nullptr
                                 && actions->isVisible() && actions->width() > 0, 3000);
        const QRectF bounds = actions->mapRectToScene(QRectF(QPointF(0, 0), QSizeF(actions->width(), actions->height())));
        QVERIFY(bounds.left() >= 0 && bounds.right() <= window->width());
        QVERIFY(bounds.top() >= 0 && bounds.bottom() <= window->height());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_expired_run_actions.png"));

        std::function<void(QQuickItem*, QList<QQuickItem*>&)> collectTiles = [&](QQuickItem* root, QList<QQuickItem*>& out) {
            if (!root) return;
            if (root->objectName() == QLatin1String("mediaRunTile") && root->isVisible()) out.append(root);
            for (QQuickItem* child : root->childItems()) collectTiles(child, out);
        };
        QList<QQuickItem*> tiles;
        collectTiles(window->contentItem(), tiles);
        QCOMPARE(tiles.size(), 2);
        for (QQuickItem* each : std::as_const(tiles)) {
            const QPointF at = each->mapToScene(QPointF(each->width() / 2.0, each->height() / 2.0));
            QTest::mouseMove(window, QPoint(0, 0));
            QTest::qWait(100);
            QTest::mouseMove(window, at.toPoint());
            QTest::qWait(300);
            QQuickItem* bar = nullptr;
            QTRY_VERIFY_WITH_TIMEOUT((bar = findItem(window->contentItem(), QStringLiteral("messageActions"))) != nullptr
                                     && bar->isVisible() && bar->width() > 0, 3000);
            const QRectF r = bar->mapRectToScene(QRectF(QPointF(0, 0), QSizeF(bar->width(), bar->height())));
            QVERIFY2(r.left() >= 0 && r.right() <= window->width() && r.top() >= 0 && r.bottom() <= window->height(),
                     qPrintable(QStringLiteral("bar %1 %2 %3 %4 in %5x%6").arg(r.left()).arg(r.top()).arg(r.right()).arg(r.bottom()).arg(window->width()).arg(window->height())));
        }

        QQuickItem* lowest = nullptr;
        std::function<void(QQuickItem*)> collect = [&](QQuickItem* root) {
            if (!root) return;
            if (root->objectName() == QLatin1String("mediaClickArea") && root->isVisible()
                && (!lowest || root->mapToScene(QPointF(0, 0)).y() > lowest->mapToScene(QPointF(0, 0)).y())) {
                lowest = root;
            }
            for (QQuickItem* child : root->childItems()) collect(child);
        };
        collect(window->contentItem());
        QVERIFY(lowest != nullptr);
        const QPointF videoCenter = lowest->mapToScene(QPointF(lowest->width() / 2.0, lowest->height() / 2.0));
        QTest::mouseMove(window, QPoint(0, 0));
        QTest::qWait(100);
        QTest::mouseMove(window, videoCenter.toPoint());
        QTest::qWait(300);
        QQuickItem* videoActions = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((videoActions = findItem(window->contentItem(), QStringLiteral("messageActions"))) != nullptr
                                 && videoActions->isVisible() && videoActions->width() > 0, 3000);
        const QRectF videoBounds = videoActions->mapRectToScene(QRectF(QPointF(0, 0), QSizeF(videoActions->width(), videoActions->height())));
        QVERIFY(videoBounds.left() >= 0 && videoBounds.right() <= window->width());
        QVERIFY(videoBounds.top() >= 0 && videoBounds.bottom() <= window->height());
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_expired_video_actions.png"));

        const QPointer<MessageActionBarItem> strip = qobject_cast<MessageActionBarItem*>(videoActions);
        QVERIFY(strip);
        const QRectF more = strip->zoneArea(MessageActionBarItem::Zone::More);
        QTest::mouseMove(window, strip->mapToScene(more.center()).toPoint());
        auto* tip = window->findChild<QObject*>(QStringLiteral("globalTooltip"));
        QVERIFY(tip != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(tip->property("opened").toBool(), 3000);
        QVERIFY(strip);
        QCOMPARE(strip->hoveredZone(), MessageActionBarItem::Zone::More);
        QCOMPARE(tip->property("text").toString(), Zalos::Core::Platform::L("Thêm", "More"));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_message_action_tip.png"));
    }

    void testMessageActionBarZones() {
        using Zone = MessageActionBarItem::Zone;
        QStringList shownTips;
        ZaloClient client;
        ThemeManager themeMgr;
        Zalos::Core::Platform::TooltipController tips;
        auto& language = Zalos::Core::Platform::Language::instance();
        const bool savedEnglish = language.english();
        const auto restore = qScopeGuard([&]() {
            language.setEnglish(savedEnglish);
            QAccessible::setActive(false);
        });
        language.setEnglish(false);
        QAccessible::setActive(false);
        QQmlEngine engine;
        prepareEngine(engine);
        QQmlComponent component(&engine);
        component.setData(R"(
import QtQuick
import Zalos
Window {
    id: win
    width: 320; height: 160; visible: true
    property bool rowHovered: rowHover.hovered
    property int rowTaps: 0
    Item {
        id: row
        anchors.fill: win.contentItem
        HoverHandler { id: rowHover }
        MouseArea { anchors.fill: row; acceptedButtons: Qt.LeftButton | Qt.RightButton; onPressed: win.rowTaps++ }
        ChatMessageActions { x: 100; y: 80; canReply: true; canForward: true }
    }
})", QUrl());
        QScopedPointer<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(object.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* bar = window->findChild<MessageActionBarItem*>(QStringLiteral("messageActions"));
        QVERIFY(bar != nullptr);
        QVERIFY2(bar->findChildren<QObject*>().size() <= 3, qPrintable(QString::number(bar->findChildren<QObject*>().size())));

        for (const int percent : {100, 125, 150}) {
            themeMgr.setInterfaceScalePercent(percent);
            const auto dp = [&](int px) { return qreal(qRound(px * themeMgr.uiScale())); };
            for (const bool reply : {false, true}) {
                for (const bool forward : {false, true}) {
                    bar->setCanReply(reply);
                    bar->setCanForward(forward);
                    QCOMPARE(bar->offers(Zone::Reply), reply);
                    QCOMPARE(bar->offers(Zone::Forward), forward);
                    QVERIFY(bar->offers(Zone::More));
                    const int count = 1 + int(reply) + int(forward);
                    QCOMPARE(bar->width(), count * dp(20) + (count - 1) * dp(1) + dp(4));
                    QCOMPARE(bar->height(), dp(22));
                    qreal right = 0.0;
                    for (const Zone zone : {Zone::Reply, Zone::Forward, Zone::More}) {
                        const QRectF area = bar->zoneArea(zone);
                        QCOMPARE(area.isEmpty(), !bar->offers(zone));
                        if (area.isEmpty()) continue;
                        QCOMPARE(area.size(), QSizeF(dp(20), dp(18)));
                        QCOMPARE(area.topLeft(), QPointF(area.topLeft().toPoint()));
                        if (right > 0.0) QCOMPARE(area.left(), right + dp(1));
                        right = area.right();
                        QVERIFY(bar->boundingRect().contains(area));
                    }
                }
            }
        }
        themeMgr.setInterfaceScalePercent(100);
        QVERIFY(bar->offers(Zone::Reply) && bar->offers(Zone::Forward));

        const auto at = [&](Zone zone) { return bar->mapToScene(bar->zoneArea(zone).center()).toPoint(); };
        const QPoint away(20, 20);
        connect(&tips, &Zalos::Core::Platform::TooltipController::changed, this, [&]() { shownTips.append(tips.text()); });
        QTest::mouseMove(window, away);
        QTRY_VERIFY(window->property("rowHovered").toBool());
        const auto picture = [&](Zone zone) {
            const QImage shot = window->grabWindow();
            const qreal ratio = shot.width() / qreal(window->width());
            const QRectF area = bar->mapRectToScene(bar->zoneArea(zone));
            return shot.copy(QRectF(area.topLeft() * ratio, area.size() * ratio).toRect());
        };
        const QImage idleReply = picture(Zone::Reply);
        const QImage idleMore = picture(Zone::More);
        const std::pair<Zone, QString> labels[] = {
            {Zone::Reply, QStringLiteral("Trả lời")}, {Zone::Forward, QStringLiteral("Chuyển tiếp")}, {Zone::More, QStringLiteral("Thêm")}};
        for (const auto& [zone, label] : labels) {
            QTest::mouseMove(window, at(zone));
            QTRY_COMPARE(bar->hoveredZone(), zone);
            QCOMPARE(tips.text(), label);
            QCOMPARE(tips.delay(), 400);
            QVERIFY(tips.target() != nullptr);
            QCOMPARE(tips.target()->mapRectToScene(tips.target()->boundingRect()), bar->mapRectToScene(bar->zoneArea(zone)));
            QCOMPARE(tips.target()->cursor().shape(), Qt::PointingHandCursor);
            QVERIFY(window->property("rowHovered").toBool());
        }
        QCOMPARE(shownTips, (QStringList{QStringLiteral("Trả lời"), QString(), QStringLiteral("Chuyển tiếp"), QString(), QStringLiteral("Thêm")}));
        QCOMPARE(picture(Zone::Reply), idleReply);
        QVERIFY(picture(Zone::More) != idleMore);
        language.setEnglish(true);
        QCOMPARE(tips.text(), QStringLiteral("More"));
        QTest::mouseMove(window, away);
        QTRY_COMPARE(bar->hoveredZone(), Zone::None);
        QVERIFY(tips.target() == nullptr && tips.text().isEmpty());
        QCOMPARE(picture(Zone::More), idleMore);

        QSignalSpy replied(bar, &MessageActionBarItem::replyRequested);
        QSignalSpy forwarded(bar, &MessageActionBarItem::forwardRequested);
        QSignalSpy menus(bar, &MessageActionBarItem::menuRequested);
        const auto counts = [&]() { return QList<qsizetype>{replied.count(), forwarded.count(), menus.count()}; };
        QTest::mouseClick(window, Qt::LeftButton, {}, at(Zone::Reply));
        QCOMPARE(counts(), (QList<qsizetype>{1, 0, 0}));
        QTest::mouseClick(window, Qt::LeftButton, {}, at(Zone::Forward));
        QCOMPARE(counts(), (QList<qsizetype>{1, 1, 0}));
        const QPoint corner = bar->mapToScene(bar->zoneArea(Zone::More).topLeft() + QPointF(5, 6)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, {}, corner);
        QCOMPARE(counts(), (QList<qsizetype>{1, 1, 1}));
        const auto* anchor = menus.at(0).at(0).value<QQuickItem*>();
        QVERIFY(anchor != nullptr);
        QCOMPARE(anchor->mapToScene(QPointF(menus.at(0).at(1).toReal(), menus.at(0).at(2).toReal())).toPoint(), corner);
        QCOMPARE(QPointF(menus.at(0).at(1).toReal(), menus.at(0).at(2).toReal()), QPointF(5, 6));
        QCOMPARE(window->property("rowTaps").toInt(), 0);

        QTest::mousePress(window, Qt::LeftButton, {}, at(Zone::Reply));
        QTest::mouseMove(window, at(Zone::Forward));
        QTRY_COMPARE(bar->hoveredZone(), Zone::None);
        QTest::mouseRelease(window, Qt::LeftButton, {}, at(Zone::Forward));
        QTest::mousePress(window, Qt::LeftButton, {}, at(Zone::More));
        QTest::mouseMove(window, away);
        QTest::mouseRelease(window, Qt::LeftButton, {}, away);
        QCOMPARE(counts(), (QList<qsizetype>{1, 1, 1}));
        QCOMPARE(window->property("rowTaps").toInt(), 0);
        QTest::mouseClick(window, Qt::RightButton, {}, at(Zone::Reply));
        QCOMPARE(counts(), (QList<qsizetype>{1, 1, 1}));
        QCOMPARE(window->property("rowTaps").toInt(), 1);

        QTest::mouseMove(window, at(Zone::Reply));
        QTRY_COMPARE(bar->hoveredZone(), Zone::Reply);
        bar->setCanReply(false);
        QCOMPARE(bar->hoveredZone(), Zone::None);
        QVERIFY(tips.target() == nullptr);

        QAccessible::setActive(true);
        QStringList names;
        for (QQuickItem* zone : bar->childItems()) {
            if (!zone->isVisible()) continue;
            QAccessibleInterface* face = QAccessible::queryAccessibleInterface(zone);
            QVERIFY(face != nullptr);
            QCOMPARE(face->role(), QAccessible::Button);
            names.append(face->text(QAccessible::Name));
        }
        QCOMPARE(names, (QStringList{QStringLiteral("Forward"), QStringLiteral("More")}));
        QAccessible::queryAccessibleInterface(bar->childItems().constLast())->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
        QCOMPARE(counts(), (QList<qsizetype>{1, 1, 2}));

        QTest::mouseMove(window, at(Zone::More));
        QTRY_COMPARE(tips.text(), QStringLiteral("More"));
        delete bar;
        QVERIFY(tips.target() == nullptr && tips.text().isEmpty());
    }

    void testZaloApiClientEndpoints() {
        ZaloApiClient client;
        client.generateQrToken();

        bool called = false;
        client.session()->fetchFriends([&](bool ok, const QJsonValue&, const QString&, int) {
            called = true;
            QCOMPARE(ok, false);
        });
        QVERIFY(called);
    }

    void testZaloClientWrappersIntegration() {
        ZaloClient client;
        QVERIFY(client.offlineStore() != nullptr);
        QVERIFY(client.apiClient() != nullptr);

        client.syncOfflineData();
    }

    void testGlobalIdDecryptRequestAndReply() {
        const QJsonObject params = ZaloSession::globalIdDecryptParams({"g-a", "g-b"});
        QCOMPARE(params.size(), 1);
        QVERIFY(params.value("globalUids").isString());
        QCOMPARE(params.value("globalUids").toString(), QStringLiteral("[\"g-a\",\"g-b\"]"));

        const QHash<QString, QString> nested =
            ZaloSession::globalIdMapOf(QJsonObject{{"data", QJsonObject{{"g-a", "111"}, {"g-b", ""}, {"g-c", "0"}}}});
        QCOMPARE(nested.size(), 1);
        QCOMPARE(nested.value("g-a"), QStringLiteral("111"));
        const QHash<QString, QString> flat = ZaloSession::globalIdMapOf(QJsonObject{{"g-d", "222"}});
        QCOMPARE(flat.value("g-d"), QStringLiteral("222"));
        QVERIFY(ZaloSession::globalIdMapOf(QJsonValue(QStringLiteral("x"))).isEmpty());
    }

    void testMessagingRegressions() {
        ZaloClient client;
        client.selectConversation("u-peer", "Fixture Peer", "");

        client.sendMessage("one");
        client.sendMessage("two");
        QCOMPARE(client.messageModel()->rowCount(), 2);

        auto* session = client.apiClient()->session();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        QJsonObject msg{{"msgId", "9001"}, {"cliMsgId", "1"}, {"uidFrom", "u-peer"}, {"idTo", "0"},
                        {"msgType", "webchat"}, {"content", "hello"}, {"ts", ts}};
        emit session->messagesReceived(QJsonArray{msg}, false, false);
        QCOMPARE(client.messageModel()->rowCount(), 3);
        QJsonObject undo{{"msgId", "9002"}, {"uidFrom", "u-peer"}, {"idTo", "0"}, {"msgType", "chat.undo"}, {"ts", ts},
                         {"content", QJsonObject{{"globalMsgId", 9001}, {"cliMsgId", 1}, {"deleteMsg", 1}}}};
        emit session->messagesReceived(QJsonArray{undo}, false, false);
        bool recalled = false;
        for (int r = 0; r < client.messageModel()->rowCount(); ++r) {
            const QModelIndex i = client.messageModel()->index(r);
            if (client.messageModel()->data(i, MessageModel::IdRole).toString() == "9001")
                recalled = client.messageModel()->data(i, MessageModel::IsRecalledRole).toBool();
        }
        QVERIFY(recalled);

        auto* calls = client.calls();
        QByteArray stream = QByteArray(R"({"type":"video","key":true,"bin":5})") + "\n" + QByteArray("\x00\n{\x01\x02", 5)
                            + QByteArray(R"({"type":"state","phase":"connected","name":"Fixture","since":1})") + "\n";
        calls->injectUiBytesForTesting(stream.left(20));
        calls->injectUiBytesForTesting(stream.mid(20));
        QCOMPARE(calls->phase(), QString("connected"));
        calls->injectUiLineForTesting(R"({"type":"close"})");
        calls->hangup();
    }

    void remoteAddressPolicy() {
        for (const char* publicAddress : {"8.8.8.8", "203.113.1.9", "2606:4700:4700::1111"}) {
            QVERIFY2(UrlPolicy::isPublicAddress(QHostAddress(QString::fromLatin1(publicAddress))), publicAddress);
        }
        for (const char* privateAddress : {"10.0.0.5", "172.20.0.1", "192.168.1.1", "127.0.0.1", "169.254.10.10",
                                           "100.100.1.1", "0.0.0.0", "::1", "fe80::1", "fd00::1", "::ffff:192.168.1.1",
                                           "64:ff9b::c0a8:101"}) {
            QVERIFY2(!UrlPolicy::isPublicAddress(QHostAddress(QString::fromLatin1(privateAddress))), privateAddress);
        }
        QVERIFY(!UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("http://192.168.1.1/a.jpg"))));
        QVERIFY(!UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("http://localhost:8080/a.jpg"))));
        QVERIFY(!UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("https://nas/a.jpg"))));
        QVERIFY(!UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("https://printer.local/a.jpg"))));
        QVERIFY(UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("https://zadn.vn/a.jpg"))));
        QVERIFY(UrlPolicy::isAllowedRemoteLiteral(QUrl(QStringLiteral("https://8.8.8.8/a.jpg"))));
    }

    void remoteRequestsToLoopbackAreBlocked() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        int hits = 0;
        connect(&server, &QTcpServer::newConnection, &server, [&server, &hits]() {
            ++hits;
            if (QTcpSocket* socket = server.nextPendingConnection()) socket->deleteLater();
        });
        GuardedNetworkAccessManager nam;
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/a.jpg").arg(server.serverPort()));
        QNetworkReply* reply = nam.get(QNetworkRequest(url));
        QSignalSpy finished(reply, &QNetworkReply::finished);
        QVERIFY(finished.wait(5000));
        QCOMPARE(reply->error(), QNetworkReply::ContentAccessDenied);
        QCOMPARE(hits, 0);
        reply->deleteLater();
    }

    void testIdleCurlConnectionsAreReleased() {
        using Zalos::Core::Network::SafeNetworkAccessManager;
        namespace Curl = Zalos::Core::Network::Curl;
        QVERIFY2(Curl::available(), qPrintable(Curl::unavailableReason()));
        RawHttpServer server([](const QByteArray&, const QByteArray&) -> QByteArray {
            return httpResponse(200, "OK", "fixture-body");
        });
        QVERIFY(server.listening());
        SafeNetworkAccessManager nam;
        const auto fetch = [&]() {
            QNetworkReply* reply = nam.get(QNetworkRequest(server.url(QStringLiteral("/ok"))));
            QSignalSpy finished(reply, &QNetworkReply::finished);
            const bool done = reply->isFinished() || finished.wait(10000);
            const QByteArray body = reply->readAll();
            reply->deleteLater();
            return done ? body : QByteArray();
        };
        const auto restore = qScopeGuard([]() { Curl::setIdleReleaseMsForTesting(0); });
        Curl::setIdleReleaseMsForTesting(100);
        const int before = Curl::idleReleasesForTesting();
        QCOMPARE(fetch(), QByteArray("fixture-body"));
        QTRY_VERIFY(Curl::idleReleasesForTesting() > before);
        const int released = Curl::idleReleasesForTesting();
        QTest::qWait(400);
        QCOMPARE(Curl::idleReleasesForTesting(), released);
        QCOMPARE(fetch(), QByteArray("fixture-body"));
        QTRY_VERIFY(Curl::idleReleasesForTesting() > released);
    }

    void testSafeManagerFetchesThroughCurl() {
        using Zalos::Core::Network::CurlReply;
        using Zalos::Core::Network::SafeNetworkAccessManager;
        namespace Curl = Zalos::Core::Network::Curl;
        QVERIFY2(Curl::available(), qPrintable(Curl::unavailableReason()));
        RawHttpServer server([](const QByteArray& path, const QByteArray& head) -> QByteArray {
            if (path == "/ok") return httpResponse(200, "OK", "fixture-body", "X-Fixture: yes\r\nSet-Cookie: fx=1; Path=/\r\n");
            if (path == "/hop") return httpResponse(302, "Found", {}, "Location: /ok\r\n");
            if (path == "/cookie") return httpResponse(200, "OK", head.toLower().contains("cookie: fx=1") ? "with-cookie" : "no-cookie");
            return httpResponse(404, "Not Found", "missing");
        });
        QVERIFY(server.listening());
        SafeNetworkAccessManager nam;
        auto finish = [](QNetworkReply* reply) {
            QSignalSpy finished(reply, &QNetworkReply::finished);
            return reply->isFinished() || finished.wait(10000);
        };

        QNetworkReply* ok = nam.get(QNetworkRequest(server.url(QStringLiteral("/ok"))));
        QVERIFY(dynamic_cast<CurlReply*>(ok));
        QSignalSpy progress(ok, &QNetworkReply::downloadProgress);
        QVERIFY(finish(ok));
        QCOMPARE(ok->error(), QNetworkReply::NoError);
        QCOMPARE(ok->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        QCOMPARE(ok->rawHeader("X-Fixture"), QByteArray("yes"));
        QCOMPARE(ok->readAll(), QByteArray("fixture-body"));
        QVERIFY(progress.count() >= 1);
        ok->deleteLater();

        QNetworkReply* cookie = nam.get(QNetworkRequest(server.url(QStringLiteral("/cookie"))));
        QVERIFY(finish(cookie));
        QCOMPARE(cookie->readAll(), QByteArray("with-cookie"));
        cookie->deleteLater();

        QNetworkReply* followed = nam.get(QNetworkRequest(server.url(QStringLiteral("/hop"))));
        QSignalSpy redirected(followed, &QNetworkReply::redirected);
        QVERIFY(finish(followed));
        QCOMPARE(followed->error(), QNetworkReply::NoError);
        QCOMPARE(followed->url().path(), QStringLiteral("/ok"));
        QCOMPARE(followed->readAll(), QByteArray("fixture-body"));
        QCOMPARE(redirected.count(), 1);
        followed->deleteLater();

        QNetworkRequest manualRequest(server.url(QStringLiteral("/hop")));
        manualRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        QNetworkReply* manual = nam.get(manualRequest);
        QVERIFY(finish(manual));
        QCOMPARE(manual->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 302);
        QCOMPARE(manual->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl(), QUrl(QStringLiteral("/ok")));
        manual->deleteLater();

        QNetworkReply* missing = nam.get(QNetworkRequest(server.url(QStringLiteral("/missing"))));
        QVERIFY(finish(missing));
        QCOMPARE(missing->error(), QNetworkReply::ContentNotFoundError);
        QCOMPARE(missing->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 404);
        missing->deleteLater();

        QNetworkReply* head = nam.head(QNetworkRequest(server.url(QStringLiteral("/ok"))));
        QVERIFY(finish(head));
        QCOMPARE(head->error(), QNetworkReply::NoError);
        QCOMPARE(head->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
        QVERIFY(head->readAll().isEmpty());
        head->deleteLater();
    }

    void testCurlTlsFailureIsAnOrdinaryError() {
        using Zalos::Core::Network::SafeNetworkAccessManager;
        QVERIFY(Zalos::Core::Network::Curl::available());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        connect(&server, &QTcpServer::newConnection, &server, [&server]() {
            while (QTcpSocket* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, socket, [socket]() {
                    socket->readAll();
                    socket->write("HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n");
                    socket->disconnectFromHost();
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        SafeNetworkAccessManager nam;
        const QUrl url(QStringLiteral("https://127.0.0.1:%1/legacy.jpg").arg(server.serverPort()));
        QNetworkReply* reply = nam.get(QNetworkRequest(url));
        QSignalSpy finished(reply, &QNetworkReply::finished);
        QVERIFY(finished.wait(10000));
        QCOMPARE(reply->error(), QNetworkReply::SslHandshakeFailedError);
        reply->deleteLater();
    }

    void testCurlAbortAndRouting() {
        using Zalos::Core::Network::CurlReply;
        using Zalos::Core::Network::SafeNetworkAccessManager;
        namespace Curl = Zalos::Core::Network::Curl;
        QVERIFY(Curl::available());
        RawHttpServer server([](const QByteArray&, const QByteArray&) { return QByteArray(); });
        QVERIFY(server.listening());
        SafeNetworkAccessManager nam;
        QNetworkReply* held = nam.get(QNetworkRequest(server.url(QStringLiteral("/held"))));
        QSignalSpy finished(held, &QNetworkReply::finished);
        QTest::qWait(100);
        held->abort();
        QCOMPARE(finished.count(), 1);
        QCOMPARE(held->error(), QNetworkReply::OperationCanceledError);
        QTest::qWait(300);
        QCOMPARE(finished.count(), 1);
        held->deleteLater();

        const QNetworkRequest cdn(QUrl(QStringLiteral("https://f1.photo.talk.zdn.vn/a.jpg")));
        QVERIFY(SafeNetworkAccessManager::routesThroughCurl(QNetworkAccessManager::GetOperation, cdn, nullptr));
        QVERIFY(SafeNetworkAccessManager::routesThroughCurl(QNetworkAccessManager::HeadOperation, cdn, nullptr));
        QVERIFY(!SafeNetworkAccessManager::routesThroughCurl(QNetworkAccessManager::PostOperation, cdn, nullptr));
        QVERIFY(!SafeNetworkAccessManager::routesThroughCurl(
            QNetworkAccessManager::GetOperation, QNetworkRequest(QUrl(QStringLiteral("https://chat.zalo.me/api"))), nullptr));
        QVERIFY(!SafeNetworkAccessManager::routesThroughCurl(
            QNetworkAccessManager::GetOperation, QNetworkRequest(QUrl(QStringLiteral("qrc:/a.png"))), nullptr));

        Curl::setDisabledForTesting(true);
        QVERIFY(!SafeNetworkAccessManager::routesThroughCurl(QNetworkAccessManager::GetOperation, cdn, nullptr));
        QNetworkReply* fallback = nam.get(QNetworkRequest(server.url(QStringLiteral("/fallback"))));
        QVERIFY(!dynamic_cast<CurlReply*>(fallback));
        fallback->abort();
        fallback->deleteLater();
        Curl::setDisabledForTesting(false);

        QCOMPARE(CurlReply::errorForCurl(Curl::PeerFailedVerification), QNetworkReply::SslHandshakeFailedError);
        QCOMPARE(CurlReply::errorForCurl(Curl::OperationTimedOut), QNetworkReply::TimeoutError);
        QCOMPARE(CurlReply::errorForHttp(410), QNetworkReply::ContentGoneError);
        QCOMPARE(CurlReply::errorForHttp(502), QNetworkReply::UnknownServerError);
    }

    void testProxyResolverPicksTunnelingProxy() {
        using Zalos::Core::Network::ProxyResolver;
        struct StubFactory : QNetworkProxyFactory {
            QList<QNetworkProxy> answer;
            QUrl lastUrl;
            QList<QNetworkProxy> queryProxy(const QNetworkProxyQuery& query) override {
                lastUrl = query.url();
                return answer;
            }
        };
        struct FactoryReset {
            ~FactoryReset() { QNetworkProxyFactory::setApplicationProxyFactory(nullptr); }
        } reset;
        auto* stub = new StubFactory;
        QNetworkProxyFactory::setApplicationProxyFactory(stub);

        QNetworkProxy tunnel(QNetworkProxy::HttpProxy, QStringLiteral("proxy.example.invalid"), 3128);
        tunnel.setCapabilities(QNetworkProxy::TunnelingCapability);
        QNetworkProxy caching(QNetworkProxy::HttpCachingProxy, QStringLiteral("cache.example.invalid"), 3129);
        caching.setCapabilities(QNetworkProxy::CachingCapability);
        QNetworkProxy ftp(QNetworkProxy::FtpCachingProxy, QStringLiteral("ftp.example.invalid"), 2121);
        ftp.setCapabilities(QNetworkProxy::TunnelingCapability);

        stub->answer = {caching, ftp, tunnel};
        const QNetworkProxy picked = ProxyResolver::forUrl(QUrl(QStringLiteral("wss://chat.example.invalid/ws")));
        QCOMPARE(stub->lastUrl.scheme(), QStringLiteral("https"));
        QCOMPARE(int(picked.type()), int(QNetworkProxy::HttpProxy));
        QCOMPARE(picked.hostName(), QStringLiteral("proxy.example.invalid"));
        QCOMPARE(picked.port(), quint16(3128));

        stub->answer = {caching, ftp};
        QCOMPARE(int(ProxyResolver::forUrl(QUrl(QStringLiteral("https://chat.example.invalid/"))).type()),
                 int(QNetworkProxy::NoProxy));

        stub->answer.clear();
        QCOMPARE(int(ProxyResolver::forUrl(QUrl(QStringLiteral("https://chat.example.invalid/"))).type()),
                 int(QNetworkProxy::NoProxy));

        stub->answer = {QNetworkProxy(QNetworkProxy::NoProxy)};
        QCOMPARE(int(ProxyResolver::forUrl(QUrl(QStringLiteral("https://chat.example.invalid/"))).type()),
                 int(QNetworkProxy::NoProxy));
    }

    void testCurlMultiConcurrentGetsAndCancellation() {
        using Zalos::Core::Network::CurlReply;
        using Zalos::Core::Network::SafeNetworkAccessManager;
        namespace Curl = Zalos::Core::Network::Curl;
        QVERIFY2(Curl::available(), qPrintable(Curl::unavailableReason()));

        struct PendingSocket {
            QTcpSocket* socket{nullptr};
            QByteArray body;
        };

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const quint16 port = server.serverPort();

        QHash<QTcpSocket*, QByteArray> buffers;
        QList<PendingSocket> heldBatch;
        bool releasedBatch = false;
        bool sawFourConcurrent = false;

        connect(&server, &QTcpServer::newConnection, &server, [&]() {
            while (QTcpSocket* socket = server.nextPendingConnection()) {
                socket->setParent(&server);
                connect(socket, &QTcpSocket::readyRead, socket, [&, socket]() {
                    QByteArray& buffer = buffers[socket];
                    buffer += socket->readAll();
                    const qsizetype end = buffer.indexOf("\r\n\r\n");
                    if (end < 0) return;
                    const QByteArray head = buffer.left(end);
                    buffers.remove(socket);
                    const qsizetype lineEnd = head.indexOf("\r\n");
                    const QList<QByteArray> first = (lineEnd < 0 ? head : head.left(lineEnd)).split(' ');
                    const QByteArray path = first.value(1);

                    if (path == "/stream") {
                        socket->write("HTTP/1.1 200 OK\r\nContent-Length: 4096\r\nConnection: close\r\n\r\nfirst-part");
                        socket->flush();
                        return;
                    }
                    if (path.startsWith("/batch/")) {
                        const QByteArray body = "payload-" + path.mid(7);
                        if (!releasedBatch) {
                            heldBatch.append({socket, body});
                            if (heldBatch.size() == 4) {
                                sawFourConcurrent = true;
                                releasedBatch = true;
                                for (const PendingSocket& pending : std::as_const(heldBatch)) {
                                    pending.socket->write(httpResponse(200, "OK", pending.body));
                                    pending.socket->disconnectFromHost();
                                }
                                heldBatch.clear();
                            }
                            return;
                        }
                        socket->write(httpResponse(200, "OK", body));
                        socket->disconnectFromHost();
                        return;
                    }
                    if (path.startsWith("/direct/")) {
                        const QByteArray body = "direct-" + path.mid(8);
                        socket->write(httpResponse(200, "OK", body));
                        socket->disconnectFromHost();
                    }
                });
                connect(socket, &QTcpSocket::disconnected, socket, [&, socket]() {
                    buffers.remove(socket);
                    for (qsizetype i = 0; i < heldBatch.size(); ++i) {
                        if (heldBatch[i].socket == socket) {
                            heldBatch.removeAt(i);
                            break;
                        }
                    }
                    socket->deleteLater();
                });
            }
        });

        SafeNetworkAccessManager nam;
        QList<QNetworkReply*> replies;
        QNetworkReply* streamReply = nullptr;
        auto cleanupServer = qScopeGuard([&]() {
            for (QNetworkReply* r : std::as_const(replies)) {
                if (r) {
                    if (!r->isFinished()) r->abort();
                    r->deleteLater();
                }
            }
            if (streamReply) {
                if (!streamReply->isFinished()) streamReply->abort();
                streamReply->deleteLater();
            }
            heldBatch.clear();
            for (QTcpSocket* s : server.findChildren<QTcpSocket*>()) {
                s->disconnect();
                s->close();
            }
        });

        constexpr int kConcurrent = 8;
        int finishedCount = 0;
        for (int i = 0; i < kConcurrent; ++i) {
            const QUrl url(QStringLiteral("http://127.0.0.1:%1/batch/%2").arg(port).arg(i));
            QNetworkReply* reply = nam.get(QNetworkRequest(url));
            replies.append(reply);
            QVERIFY(dynamic_cast<CurlReply*>(reply) != nullptr);
            connect(reply, &QNetworkReply::finished, &server, [&finishedCount]() { ++finishedCount; });
        }

        QTRY_VERIFY_WITH_TIMEOUT(sawFourConcurrent, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(finishedCount, kConcurrent, 10000);
        for (int i = 0; i < kConcurrent; ++i) {
            QCOMPARE(replies[i]->error(), QNetworkReply::NoError);
            QCOMPARE(replies[i]->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
            QCOMPARE(replies[i]->readAll(), QByteArray("payload-" + QByteArray::number(i)));
            replies[i]->deleteLater();
        }
        replies.clear();

        constexpr int kDirectCount = 4;
        std::vector<Curl::Result> directResults(kDirectCount);
        std::vector<QByteArray> directBodies(kDirectCount);
        std::atomic<int> directDone{0};
        std::atomic<bool> cancelDirectBatch{false};
        std::vector<std::thread> directThreads;
        auto joinDirect = qScopeGuard([&]() {
            cancelDirectBatch.store(true);
            for (std::thread& t : directThreads) {
                if (t.joinable()) t.join();
            }
        });
        for (int i = 0; i < kDirectCount; ++i) {
            directThreads.emplace_back([&, i]() {
                Curl::Transfer transfer;
                transfer.url = QStringLiteral("http://127.0.0.1:%1/direct/%2").arg(port).arg(i).toUtf8();
                Curl::Callbacks callbacks;
                callbacks.data = [&directBodies, i](const char* data, qsizetype size) {
                    directBodies[i].append(data, size);
                    return true;
                };
                callbacks.cancelled = [&cancelDirectBatch]() { return cancelDirectBatch.load(); };
                directResults[i] = Curl::perform(transfer, callbacks);
                directDone.fetch_add(1);
            });
        }
        QTRY_COMPARE_WITH_TIMEOUT(directDone.load(), kDirectCount, 10000);
        for (std::thread& t : directThreads) t.join();
        for (int i = 0; i < kDirectCount; ++i) {
            QCOMPARE(directResults[i].code, int(Curl::Ok));
            QCOMPARE(directResults[i].httpStatus, 200);
            QCOMPARE(directBodies[i], QByteArray("direct-" + QByteArray::number(i)));
        }

        streamReply = nam.get(QNetworkRequest(QUrl(QStringLiteral("http://127.0.0.1:%1/stream").arg(port))));
        QVERIFY(dynamic_cast<CurlReply*>(streamReply) != nullptr);
        QSignalSpy streamFinished(streamReply, &QNetworkReply::finished);
        QTRY_VERIFY_WITH_TIMEOUT(streamReply->bytesAvailable() >= 10, 5000);
        QCOMPARE(streamReply->readAll(), QByteArrayLiteral("first-part"));
        streamReply->abort();
        QCOMPARE(streamFinished.count(), 1);
        QCOMPARE(streamReply->error(), QNetworkReply::OperationCanceledError);
        QTest::qWait(150);
        QCOMPARE(streamFinished.count(), 1);
        streamReply->deleteLater();
        streamReply = nullptr;

        std::atomic<bool> gotChunk{false};
        std::atomic<bool> cancelDirect{false};
        std::atomic<bool> directCancelledDone{false};
        QByteArray partialBody;
        Curl::Result cancelledResult;
        std::thread cancelThread;
        auto joinCancel = qScopeGuard([&]() {
            cancelDirect.store(true);
            if (cancelThread.joinable()) cancelThread.join();
        });
        cancelThread = std::thread([&]() {
            Curl::Transfer transfer;
            transfer.url = QStringLiteral("http://127.0.0.1:%1/stream").arg(port).toUtf8();
            Curl::Callbacks callbacks;
            callbacks.data = [&partialBody, &gotChunk](const char* data, qsizetype size) {
                partialBody.append(data, size);
                if (partialBody.size() >= 10) gotChunk.store(true);
                return true;
            };
            callbacks.cancelled = [&cancelDirect]() { return cancelDirect.load(); };
            cancelledResult = Curl::perform(transfer, callbacks);
            directCancelledDone.store(true);
        });
        QTRY_VERIFY_WITH_TIMEOUT(gotChunk.load(), 5000);
        cancelDirect.store(true);
        QTRY_VERIFY_WITH_TIMEOUT(directCancelledDone.load(), 5000);
        cancelThread.join();
        QCOMPARE(cancelledResult.code, int(Curl::AbortedByCallback));
        QCOMPARE(cancelledResult.httpStatus, 200);
        QCOMPARE(partialBody, QByteArrayLiteral("first-part"));
    }

    void testRemoteReferencesNeverPointAtLocalFiles() {
        for (const char* local : {"file:///home/fixture/.ssh/id_rsa", "FILE:///etc/hosts", "/etc/hosts", "//etc/hosts",
                                  ".local/share/Zalos/Zalos/session.json", "~/.ssh/id_rsa", "Downloads/fixture.desktop",
                                  "qrc:/qt/qml/Zalos/Main.qml", "image://media/file%3A%2F%2F%2Fetc%2Fhosts", "C:/fixture.exe"}) {
            QVERIFY2(UrlPolicy::sanitizeRemoteReference(QString::fromLatin1(local)).isEmpty(), local);
            QVERIFY2(UrlPolicy::isLocalReference(QString::fromLatin1(local)), local);
        }
        QCOMPARE(UrlPolicy::sanitizeRemoteReference(QStringLiteral(" https://f.invalid/a.jpg ")), QStringLiteral("https://f.invalid/a.jpg"));
        QCOMPARE(UrlPolicy::sanitizeRemoteReference(QStringLiteral("zalo.me/fixture")), QStringLiteral("http://zalo.me/fixture"));
        QVERIFY(!UrlPolicy::isLocalReference(QString()));
        QVERIFY(UrlPolicy::isWebUrl(QStringLiteral("https://f.invalid/a")));
        QVERIFY(!UrlPolicy::isWebUrl(QStringLiteral("smb://fixture.invalid/share")));
        QVERIFY(!UrlPolicy::isWebUrl(QStringLiteral("https:///nohost")));
        QCOMPARE(UrlPolicy::upgradeToHttps(QUrl("http://f.invalid:80/a")).toString(), QStringLiteral("https://f.invalid/a"));

        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto peerMsg = [](const QString& id, const QString& type, const QJsonObject& content) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-peer"}, {"idTo", "u-me"}, {"msgType", type},
                               {"content", content}, {"ts", "1700000000000"}};
        };
        const MessageItem file = client.toMessageItemForTesting(
            peerMsg("9801", "share.file", QJsonObject{{"title", "fixture.pdf"},
                                                     {"href", "file:///home/fixture/.local/share/Zalos/Zalos/session.json"},
                                                     {"params", "{\"fileExt\":\"pdf\"}"}}), false);
        QCOMPARE(file.messageType(), QStringLiteral("file"));
        QVERIFY(file.mediaUrl().isEmpty());
        QVERIFY(file.href().isEmpty());
        const MessageItem photo = client.toMessageItemForTesting(
            peerMsg("9802", "chat.photo", QJsonObject{{"thumb", ".local/share/Zalos/Zalos/session.json"}, {"href", "/etc/hosts"}}), false);
        QVERIFY(photo.mediaUrl().isEmpty());
        QVERIFY(photo.href().isEmpty());
        const MessageItem gif = client.toMessageItemForTesting(
            peerMsg("9803", "chat.gif", QJsonObject{{"thumb", "file:///tmp/fixture.gif"}, {"href", "file:///tmp/fixture.gif"}}), false);
        QVERIFY(!gif.extra().contains(QStringLiteral("animatedUrl")));
        const MessageItem remote = client.toMessageItemForTesting(
            peerMsg("9804", "chat.photo", QJsonObject{{"thumb", "https://f.invalid/t.jpg"}, {"href", "https://f.invalid/h.jpg"}}), false);
        QCOMPARE(remote.mediaUrl(), QStringLiteral("https://f.invalid/t.jpg"));
        QCOMPARE(remote.href(), QStringLiteral("https://f.invalid/h.jpg"));
        QJsonObject own = peerMsg("9805", "chat.photo", QJsonObject{{"thumb", "file:///tmp/fixture-own.png"},
                                                                    {"href", "file:///tmp/fixture-own.png"}});
        own.insert("uidFrom", "0");
        own.insert("idTo", "u-peer");
        QCOMPARE(client.toMessageItemForTesting(own, false).mediaUrl(), QStringLiteral("file:///tmp/fixture-own.png"));

        QVERIFY(PinBoard::mediaCandidates(QVariantMap{{"msgType", 32}, {"thumb", "file:///etc/hosts"}, {"href", "/etc/hosts"}},
                                          {}, true).isEmpty());
    }

    void testSingleInstanceActivatesPrimary() {
        using Zalos::Core::Platform::SingleInstance;
        QTemporaryDir runtime;
        QVERIFY(runtime.isValid());
        SingleInstance first(QStringLiteral("fixture-data-dir"), runtime.path());
        QVERIFY(first.start());
        QVERIFY(first.isPrimary());
        QSignalSpy activated(&first, &SingleInstance::activationRequested);

        qputenv("XDG_ACTIVATION_TOKEN", "fixture-token");
        SingleInstance second(QStringLiteral("fixture-data-dir"), runtime.path());
        QVERIFY(!second.start());
        qunsetenv("XDG_ACTIVATION_TOKEN");
        QTRY_COMPARE_WITH_TIMEOUT(activated.count(), 1, 5000);
        QCOMPARE(activated.first().first().toString(), QString("fixture-token"));

        SingleInstance other(QStringLiteral("other-data-dir"), runtime.path());
        QVERIFY(other.start());
        other.release();

        first.release();
        SingleInstance third(QStringLiteral("fixture-data-dir"), runtime.path());
        QVERIFY(third.start());
    }

    void testNotificationAvatarIcon() {
        using Zalos::Core::Platform::AvatarImageProvider;
        using Zalos::Core::Platform::DesktopNotifications;
        using Zalos::Core::Platform::NotificationIcon;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        DesktopNotifications n;
        DesktopNotifications::Request r;
        r.title = QStringLiteral("Fixture");
        n.show(QStringLiteral("thread:u-plain"), r);
        QCOMPARE(n.imageHintForTesting(QStringLiteral("thread:u-plain")), QString());

        const QString iconPath = dir.filePath(QStringLiteral("fixture-icon.png"));
        r.imagePath = iconPath;
        n.show(QStringLiteral("thread:u-img"), r);
        QCOMPARE(n.imageHintForTesting(QStringLiteral("thread:u-img")), QUrl::fromLocalFile(iconPath).toString());

        const QString url = QStringLiteral("https://fixtures.invalid/avatar/u-fixture.png");
        QCOMPARE(NotificationIcon::resolve(url, dir.path()), QString());
        const QString key = AvatarImageProvider::cacheKey(QUrl(url));
        QImage source(4, 4, QImage::Format_RGB32);
        source.fill(QColor(200, 80, 40));
        QVERIFY(source.save(dir.filePath(key), "PNG"));

        const QString expected = dir.path() + QStringLiteral("/notify/") + key + QStringLiteral(".png");
        QCOMPARE(NotificationIcon::resolve(url, dir.path()), expected);
        QCOMPARE(QImage(expected).size(), QSize(96, 96));
        QCOMPARE(NotificationIcon::resolve(url, dir.path()), expected);
        QCOMPARE(NotificationIcon::resolve(QStringLiteral("https://fixtures.invalid/avatar/u-other.png"), dir.path()), QString());
    }

    void testDesktopNotificationActions() {
        using Zalos::Core::Platform::DesktopNotifications;
        DesktopNotifications n;
        DesktopNotifications::Request r;
        r.actions = {{"default", "Mở"}, {"mark-read", "Đánh dấu đã đọc"}};
        r.inlineReply = true;
        r.replyPlaceholder = "Trả lời…";
        n.setCapabilitiesForTesting({"body", "actions"});
        QCOMPARE(n.actionList(r), QStringList({"default", "Mở", "mark-read", "Đánh dấu đã đọc"}));
        n.setCapabilitiesForTesting({"body", "actions", "inline-reply"});
        QVERIFY(n.actionList(r).contains("inline-reply"));

        QSignalSpy actions(&n, &DesktopNotifications::actionInvoked);
        QSignalSpy replies(&n, &DesktopNotifications::replied);
        n.registerForTesting("thread:u-a", 41);
        n.tokenForTesting(41, "tok-1");
        n.invokeForTesting(41, "default");
        QCOMPARE(actions.count(), 1);
        QCOMPARE(actions.first().at(0).toString(), QString("thread:u-a"));
        QCOMPARE(actions.first().at(2).toString(), QString("tok-1"));
        n.invokeForTesting(999, "default");
        n.invokeForTesting(41, "inline-reply");
        QCOMPARE(actions.count(), 1);
        n.replyForTesting(41, "  ");
        n.replyForTesting(41, "ok nhé");
        QCOMPARE(replies.count(), 1);
        QCOMPARE(replies.first().at(1).toString(), QString::fromUtf8("ok nhé"));
        n.registerForTesting("thread:u-a", 42);
        n.invokeForTesting(41, "default");
        QCOMPARE(actions.count(), 1);
        n.closedForTesting(42);
        QCOMPARE(n.idForTesting("thread:u-a"), 0u);

        ZaloClient client;
        auto* session = client.apiClient()->session();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "9101"}, {"uidFrom", "u-notif"}, {"idTo", "0"},
            {"msgType", "webchat"}, {"content", "xin chào"}, {"ts", ts}}}, false, false);
        auto* convs = client.conversationModel();
        QVERIFY(convs->contains("u-notif"));
        auto* notifications = client.notificationsForTesting();
        notifications->setCapabilitiesForTesting({"actions", "inline-reply"});
        notifications->registerForTesting("thread:u-notif", 7);
        QSignalSpy raise(&client, &ZaloClient::windowActivationRequested);
        convs->setUnreadCount("u-notif", 3);
        notifications->invokeForTesting(7, "mark-read");
        QCOMPARE(convs->conversation("u-notif").unreadCount, 0);
        QCOMPARE(client.currentConversationId(), QString());
        notifications->registerForTesting("thread:u-notif", 8);
        notifications->invokeForTesting(8, "default");
        QCOMPARE(client.currentConversationId(), QString("u-notif"));
        QCOMPARE(raise.count(), 1);
        notifications->registerForTesting("thread:u-notif", 9);
        const int before = client.messageModel()->threadSize("u-notif");
        notifications->replyForTesting(9, QString::fromUtf8("đã nhận"));
        QCOMPARE(client.messageModel()->threadSize("u-notif"), before + 1);
        QVERIFY(convs->conversation("u-notif").lastMessage.contains(QString::fromUtf8("đã nhận")));

        client.appLock()->setPasscode("", "4321");
        client.appLock()->lock();
        notifications->registerForTesting("thread:u-notif", 10);
        notifications->replyForTesting(10, "blocked");
        QCOMPARE(client.messageModel()->threadSize("u-notif"), before + 1);
        convs->setUnreadCount("u-notif", 2);
        notifications->registerForTesting("thread:u-notif", 11);
        notifications->invokeForTesting(11, "mark-read");
        QCOMPARE(convs->conversation("u-notif").unreadCount, 2);
        QVERIFY(client.appLock()->unlock("4321"));
        QVERIFY(client.appLock()->removePasscode("4321"));
    }

    void loginReplyClassification() {
        using Step = Zalos::Core::Network::ZaloSession::LoginStep;
        using Zalos::Core::Network::ZaloSession;
        QCOMPARE(ZaloSession::classifyLoginHttp(429, false), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginHttp(503, false), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginHttp(0, true), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginHttp(400, true), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginHttp(403, true), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginHttp(200, false), Step::Proceed);

        QCOMPARE(ZaloSession::classifyLoginBody(true, false, -1, false), Step::Unavailable);
        QCOMPARE(ZaloSession::classifyLoginBody(false, false, -1, true), Step::Failed);
        QCOMPARE(ZaloSession::classifyLoginBody(false, true, -102, true), Step::Failed);
        QCOMPARE(ZaloSession::classifyLoginBody(false, true, 600, true), Step::Failed);
        QCOMPARE(ZaloSession::classifyLoginBody(false, true, 0, false), Step::Failed);
        QCOMPARE(ZaloSession::classifyLoginBody(false, true, 0, true), Step::Proceed);
    }

    void credentialsFileLoadRules() {
        using Zalos::Core::Network::ZaloSession;
        using Zalos::Core::Network::SessionCookieJar;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto write = [&dir](const QString& name, const QByteArray& body) {
            QFile f(dir.filePath(name));
            if (f.open(QIODevice::WriteOnly)) f.write(body);
            return f.fileName();
        };
        const QByteArray good = R"({"imei":"fixture-imei","userAgent":"fixture-ua",)"
                                R"("cookies":[{"name":"zpsid","value":"fixture-value","domain":"chat.zalo.me","path":"/"}]})";
        QString imei;
        QString ua;
        {
            SessionCookieJar jar;
            QVERIFY(ZaloSession::loadCredentials(write("good.json", good), &jar, &imei, &ua));
            QCOMPARE(imei, QString("fixture-imei"));
            QCOMPARE(ua, QString("fixture-ua"));
            QCOMPARE(jar.cookiesForUrl(QUrl("https://chat.zalo.me/")).size(), 1);
        }
        {
            SessionCookieJar jar;
            QVERIFY(!ZaloSession::loadCredentials(write("truncated.json", good.left(good.size() - 9)), &jar, &imei, &ua));
        }
        {
            SessionCookieJar jar;
            QVERIFY(!ZaloSession::loadCredentials(write("no-imei.json", R"({"cookies":[{"name":"a","value":"b"}]})"), &jar, &imei, &ua));
        }
        {
            SessionCookieJar jar;
            QVERIFY(!ZaloSession::loadCredentials(write("no-cookies.json", R"({"imei":"fixture-imei","cookies":[]})"), &jar, &imei, &ua));
        }
        {
            SessionCookieJar jar;
            QVERIFY(!ZaloSession::loadCredentials(dir.filePath("missing.json"), &jar, &imei, &ua));
        }
    }

    void syncRowWithoutIdIsCountedAsSkipped() {
        using Zalos::Core::Sync::MobileHistorySync;
        MobileHistorySync::BackupConversation conv;
        conv.plainId = "1001";
        MobileHistorySync::BackupRow row;
        row.globalMsgId = "0";
        row.cliMsgId = "";
        row.msgType = 0;
        row.text = "xin chào";
        row.senderId = "1001";
        row.ts = 1700000000000LL;
        conv.rows.append(row);
        int skipped = 0;
        QHash<QString, int> reasons;
        const QJsonArray out = MobileHistorySync::toMessages(conv, {{"1001", "9001"}}, "1111", "u-me-fixture", &skipped, 0, -1, &reasons);
        QVERIFY(out.isEmpty());
        QCOMPARE(skipped, 1);
        QCOMPARE(reasons.value(QStringLiteral("no_id")), 1);
    }

    void testMediaControlsPropertiesAndDiff() {
        using Zalos::Core::Platform::MediaControls;
        QCOMPARE(MediaControls::statusName(MediaControls::Status::Playing), QStringLiteral("Playing"));
        QCOMPARE(MediaControls::statusName(MediaControls::Status::Paused), QStringLiteral("Paused"));
        QCOMPARE(MediaControls::statusName(MediaControls::Status::Stopped), QStringLiteral("Stopped"));
        const QVariantMap track = MediaControls::metadataFor(QStringLiteral("Fixture track"), 1500);
        QCOMPARE(track.value(QStringLiteral("mpris:length")).toLongLong(), 1500000LL);
        QCOMPARE(track.value(QStringLiteral("xesam:title")).toString(), QStringLiteral("Fixture track"));
        QCOMPARE(track.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
                 QStringLiteral("/org/mpris/MediaPlayer2/Track/current"));
        const QVariantMap none = MediaControls::metadataFor(QString(), 0);
        QVERIFY(!none.contains(QStringLiteral("xesam:title")));
        QCOMPARE(none.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>().path(),
                 QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
        QVariantMap before{{QStringLiteral("PlaybackStatus"), QStringLiteral("Playing")}, {QStringLiteral("Metadata"), track}};
        QVariantMap after{{QStringLiteral("PlaybackStatus"), QStringLiteral("Paused")}, {QStringLiteral("Metadata"), track}};
        const QVariantMap changed = MediaControls::diffProperties(before, after);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.value(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Paused"));
        QVERIFY(MediaControls::diffProperties(after, after).isEmpty());
    }

    void testApiBuildParsingAndBundleOrder() {
        using Zalos::Core::Network::ZaloSession;
        const QString script = QStringLiteral("x,apiVersion:700,apiType:\"embed\"===__ZaBUNDLENAME__?31:30,y");
        const auto web = ZaloSession::parseApiBuild(script, QStringLiteral("WEB"));
        QVERIFY(web.has_value());
        QCOMPARE(web->type, 30);
        QCOMPARE(web->version, 700);
        QCOMPARE(ZaloSession::parseApiBuild(script, QStringLiteral("embed"))->type, 31);
        QCOMPARE(ZaloSession::parseApiBuild(QStringLiteral("apiVersion:701,apiType:33"), QStringLiteral("WEB"))->type, 33);
        QVERIFY(!ZaloSession::parseApiBuild(QStringLiteral("no build here"), QStringLiteral("WEB")).has_value());
        QVERIFY(!ZaloSession::parseApiBuild(QStringLiteral("apiVersion:0,apiType:30"), QStringLiteral("WEB")).has_value());

        const QString html = QStringLiteral(
            "<script src=\"https://zalo-chat-static.example.test/main.1a2b3c.js\"></script>"
            "<script src=\"https://other.example.test/evil.js\"></script>"
            "<script src=\"https://zalo-chat-static.example.test/default-embed-render.9f8e7d.js\"></script>");
        const QStringList urls = ZaloSession::chatBundleUrls(html);
        QCOMPARE(urls.size(), 2);
        QCOMPARE(urls.at(0), QStringLiteral("https://zalo-chat-static.example.test/default-embed-render.9f8e7d.js"));
        QCOMPARE(urls.at(1), QStringLiteral("https://zalo-chat-static.example.test/main.1a2b3c.js"));
        QVERIFY(ZaloSession::chatBundleUrls(QString()).isEmpty());
    }

    void testNetworkChaosAndMalformedJsonFuzzing() {
        ZaloClient client;
        auto* session = client.apiClient()->session();

        session->injectWsBinaryForTesting(QByteArray());
        session->injectWsBinaryForTesting(QByteArray("\x01"));
        session->injectWsBinaryForTesting(QByteArray("\x01\x02\x03"));

        QByteArray malformedFrame("\x01\xf5\x01\x00{invalid-json-payload-broken", 32);
        session->injectWsBinaryForTesting(malformedFrame);

        QJsonArray fuzzedBatch;
        fuzzedBatch.append(QJsonObject{{"msgId", QJsonValue::Null}, {"cliMsgId", QJsonValue::Null}, {"content", QJsonValue::Null}});
        fuzzedBatch.append(QJsonObject{{"msgId", 12345}, {"cliMsgId", 67890}, {"uidFrom", 999}, {"content", QJsonArray{1, 2, 3}}});
        fuzzedBatch.append(QJsonObject{{"randomField", "chaos"}});
        fuzzedBatch.append(QJsonObject{{"msgId", "999999"}, {"cliMsgId", "c-chaos"}, {"ts", "invalid-ts-number"}, {"content", "safe text"}});

        emit session->messagesReceived(fuzzedBatch, false, false);
        QVERIFY(client.conversationModel() != nullptr);

        QJsonArray outOfOrderBatch;
        const qint64 tNow = 1700000000000LL;
        outOfOrderBatch.append(QJsonObject{{"msgId", "801"}, {"cliMsgId", "c-801"}, {"uidFrom", "u-chaos"}, {"idTo", "u-me"},
                                           {"msgType", "webchat"}, {"content", "Message 2 (newer)"}, {"ts", QString::number(tNow + 2000)}});
        outOfOrderBatch.append(QJsonObject{{"msgId", "800"}, {"cliMsgId", "c-800"}, {"uidFrom", "u-chaos"}, {"idTo", "u-me"},
                                           {"msgType", "webchat"}, {"content", "Message 1 (older)"}, {"ts", QString::number(tNow + 1000)}});
        emit session->messagesReceived(outOfOrderBatch, false, false);

        client.selectConversation("u-chaos", "Chaos Peer", "");
        QCOMPARE(client.messageModel()->rowCount(), 2);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(), QString("800"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(1), MessageModel::IdRole).toString(), QString("801"));

        QJsonArray duplicateBatch;
        duplicateBatch.append(QJsonObject{{"msgId", "801"}, {"cliMsgId", "c-801"}, {"uidFrom", "u-chaos"}, {"idTo", "u-me"},
                                          {"msgType", "webchat"}, {"content", "Message 2 (duplicate replay)"}, {"ts", QString::number(tNow + 2000)}});
        emit session->messagesReceived(duplicateBatch, false, false);
        QCOMPARE(client.messageModel()->rowCount(), 2);
    }

    void testUpdateInstallSteps() {
        using UC = Zalos::Core::Network::UpdateController;
        const QByteArray package = QByteArray("fixture update package ").repeated(400);
        const QString sha = QString::fromLatin1(QCryptographicHash::hash(package, QCryptographicHash::Sha256).toHex());
        const QString host = QStringLiteral("https://github.com/fixture/");
        QStringList names;
        for (const char* arch : {"x86_64", "aarch64", "i386", "arm"}) names << QStringLiteral("Zalos-99.0.0-%1.AppImage").arg(QLatin1String(arch));
        for (const char* arch : {"amd64", "arm64", "i386", "arm"}) names << QStringLiteral("zalos_99.0.0_%1.deb").arg(QLatin1String(arch));
        QJsonArray assets{QJsonObject{{"name", "SHA256SUMS"}, {"browser_download_url", host + "SHA256SUMS"}}};
        QByteArray sums;
        for (const QString& name : std::as_const(names)) {
            assets.append(QJsonObject{{"name", name}, {"browser_download_url", host + name}});
            sums += (sha + QStringLiteral("  ") + name + QLatin1Char('\n')).toLatin1();
        }
        CannedNetwork network;
        network.pages.insert(QStringLiteral("latest"),
                             QJsonDocument(QJsonObject{{"tag_name", "v99.0.0"}, {"assets", assets}}).toJson(QJsonDocument::Compact));

        QTemporaryDir dir;
        QTemporaryDir tools;
        QVERIFY(dir.isValid() && tools.isValid());
        const QByteArray pathBefore = qgetenv("PATH");
        const auto restorePath = qScopeGuard([&]() {
            qputenv("PATH", pathBefore);
            qunsetenv("APPIMAGE");
            qunsetenv("APPDIR");
        });
        qputenv("PATH", tools.path().toUtf8());
        const auto put = [](const QString& path, const QByteArray& bytes) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size()
                   && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        };
        const auto contents = [](const QString& path) {
            QFile file(path);
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        const QString target = dir.filePath(QStringLiteral("Zalos.AppImage"));
        const QString staged = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/updates");
        const auto run = [&](Zalos::Core::Platform::PackageKind kind) {
            for (const QString& name : std::as_const(names))
                if (!network.pages.contains(name)) network.pages.insert(name, package);
            UC updates([](const QString&, const QString& en) { return en; });
            updates.useNetworkForTesting(&network, kind);
            updates.checkForUpdates();
            if (!QTest::qWaitFor([&]() { return updates.updateAvailable(); }, 3000)) return QStringLiteral("no update");
            QStringList seen;
            connect(&updates, &UC::updateCheckChanged, &updates, [&]() {
                const QString text = updates.updateStatus().section(QLatin1Char(' '), 0, 1);
                if (seen.isEmpty() || seen.last() != text) seen << text;
            });
            updates.installAvailableUpdate();
            if (!QTest::qWaitFor([&]() { return !updates.updatingApp(); }, 5000)) return QStringLiteral("stuck");
            return seen.join(QLatin1Char('|')) + (updates.updateInstalledRestartRequired() ? QStringLiteral("|restart") : QString())
                   + (updates.updateFailed() ? QStringLiteral("|failed") : QString());
        };
        const auto stagedFiles = [&]() { return QDir(staged).entryList(QDir::Files).size(); };
        using Kind = Zalos::Core::Platform::PackageKind;

        qputenv("APPIMAGE", target.toUtf8());
        qputenv("APPDIR", QCoreApplication::applicationDirPath().toUtf8());
        QVERIFY(put(target, "old build"));
        QStringList story;
        const auto tell = [&](const char* what, Kind kind) {
            const QString steps = run(kind);
            const QDir downloads(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
            const QStringList saved = downloads.entryList({QStringLiteral("*alos*99*")}, QDir::Files);
            story << QStringLiteral("%1: %2; target %3; staged %4; saved %5").arg(QLatin1String(what), steps,
                contents(target) == package ? QStringLiteral("new") : QStringLiteral("old")).arg(stagedFiles()).arg(saved.size());
            for (const QString& name : saved) QFile::remove(downloads.filePath(name));
            put(target, "old build");
        };
        tell("no checksums", Kind::AppImage);
        network.pages.insert(QStringLiteral("SHA256SUMS"), QByteArray(sums).replace(sha.toLatin1(), QByteArray(64, 'a')));
        tell("wrong checksum", Kind::AppImage);
        network.pages.insert(QStringLiteral("SHA256SUMS"), sums);
        network.broken = true;
        tell("broken download", Kind::AppImage);
        network.broken = false;
        tell("app image", Kind::AppImage);
        tell("deb without installer", Kind::Deb);
        QVERIFY(put(tools.filePath(QStringLiteral("pkexec")), "#!/bin/sh\nexit 1\n"));
        tell("deb refused", Kind::Deb);
        QVERIFY(put(tools.filePath(QStringLiteral("pkexec")), "#!/bin/sh\nexit 0\n"));
        tell("deb", Kind::Deb);
        const QStringList expected{
            QStringLiteral("no checksums: Downloading update|Checking the|The update|failed; target old; staged 0; saved 0"),
            QStringLiteral("wrong checksum: Downloading update|Checking the|The update|failed; target old; staged 0; saved 0"),
            QStringLiteral("broken download: Downloading update|Update download|failed; target old; staged 0; saved 0"),
            QStringLiteral("app image: Downloading update|Checking the|Installing update...|Update installed.|restart; target new; staged 0; saved 0"),
            QStringLiteral("deb without installer: Downloading update|Checking the|Installing update...|Could not|failed; target old; staged 0; saved 1"),
            QStringLiteral("deb refused: Downloading update|Checking the|Installing update...|Could not|failed; target old; staged 0; saved 1"),
            QStringLiteral("deb: Downloading update|Checking the|Installing update...|Update installed.|restart; target old; staged 0; saved 0")};
        QCOMPARE(story, expected);
    }

    void testAboutVersionComparison() {
        using UC = Zalos::Core::Network::UpdateController;
        using ZC = Zalos::Core::Network::ZaloClient;
        QVERIFY(UC::compareVersions(QStringLiteral("v1.2.5"), QStringLiteral("1.2.4")) > 0);
        QVERIFY(UC::compareVersions(QStringLiteral("1.2.4"), QStringLiteral("v1.2.4")) == 0);
        QVERIFY(UC::compareVersions(QStringLiteral("1.2.3"), QStringLiteral("1.2.4")) < 0);
        QVERIFY(UC::compareVersions(QStringLiteral("v1.10.0"), QStringLiteral("1.2.9")) > 0);

        ZC client;
        QVERIFY(!client.appVersion().isEmpty());
        QVERIFY(!client.qtRuntimeVersion().isEmpty());
        QVERIFY(!client.rendererBackend().isEmpty());
    }

    void testUpdateNotesOpenFromTheBanner() {
        CannedNetwork network;
        network.pages.insert(QStringLiteral("latest"), QJsonDocument(QJsonObject{
            {"tag_name", "v99.0.0"}, {"body", "- Fixture change one\n- Fixture change two"}, {"assets", QJsonArray{}}}).toJson(QJsonDocument::Compact));
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.updates()->useNetworkForTesting(&network, Zalos::Core::Platform::PackageKind::AppImage);
        client.setAppLanguage(QStringLiteral("en"));
        Zalos::Core::Views::UpdateNotice notice;
        QCOMPARE(notice.shown(), !client.updates()->whatsNewVersion().isEmpty());
        QVERIFY(!notice.failed());
        QQmlApplicationEngine engine;
        prepareEngine(engine);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        client.updates()->checkForUpdates();
        QTRY_VERIFY_WITH_TIMEOUT(client.updates()->updateBannerVisible(), 3000);
        QVERIFY(!client.updates()->updateNotes().isEmpty());
        QVERIFY(notice.shown() && !notice.whatsNew() && !notice.failed());
        QCOMPARE(notice.title(), QStringLiteral("Zalos v99.0.0 is available"));
        QCOMPARE(notice.glyph(), QStringLiteral("download"));
        QCOMPARE(notice.primaryText(), notice.updateText());
        QSignalSpy noticeChanged(&notice, &Zalos::Core::Views::UpdateNotice::changed);
        client.setAppLanguage(QStringLiteral("vi"));
        QVERIFY(noticeChanged.count() >= 1);
        QCOMPARE(notice.title(), QStringLiteral("Đã có Zalos v99.0.0"));
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("updateBannerNotes")) != nullptr);
        QVERIFY(QMetaObject::invokeMethod(window->findChild<QQuickItem*>(QStringLiteral("updateBannerNotes")), "clicked"));
        QTRY_VERIFY(window->findChild<QObject*>(QStringLiteral("updateNotesPopup")) != nullptr);
        QPointer<QObject> notes = window->findChild<QObject*>(QStringLiteral("updateNotesPopup"));
        QTRY_VERIFY(notes->property("opened").toBool());
        QVERIFY(notes->property("title").toString().contains(QStringLiteral("99.0.0")));
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_update_notes.png"));
        QVERIFY(QMetaObject::invokeMethod(notes, "close"));
        QTRY_VERIFY(notes.isNull());
    }

    void testAppUpdaterPolicyAndVerify() {
        using namespace Zalos::Core::Platform;
        QCOMPARE(detectPackageKind(QStringLiteral("/tmp/Zalos.AppImage"), QStringLiteral("/usr/bin/zalos"), true, true), PackageKind::AppImage);
        QCOMPARE(detectPackageKind(QString(), QStringLiteral("/nix/store/abc-zalos/bin/zalos"), true, true), PackageKind::Nix);
        QCOMPARE(detectPackageKind(QString(), QStringLiteral("/usr/bin/zalos"), true, false), PackageKind::Deb);
        QCOMPARE(detectPackageKind(QString(), QStringLiteral("/usr/bin/zalos"), false, true), PackageKind::Rpm);
        QCOMPARE(detectPackageKind(QString(), QStringLiteral("/usr/local/bin/zalos"), false, false), PackageKind::Unknown);

        const QJsonArray assets{
            QJsonObject{{QStringLiteral("name"), QStringLiteral("Zalos-1.2.5-x86_64.AppImage.zsync")},
                        {QStringLiteral("browser_download_url"), QStringLiteral("https://example.invalid/zsync")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("Zalos-1.2.5-x86_64.AppImage")},
                        {QStringLiteral("browser_download_url"), QStringLiteral("https://example.invalid/appimage")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("zalos_1.2.5_amd64.deb")},
                        {QStringLiteral("browser_download_url"), QStringLiteral("https://example.invalid/deb")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("zalos-1.2.5-1.fc43.aarch64.rpm")},
                        {QStringLiteral("browser_download_url"), QStringLiteral("https://example.invalid/rpm")}},
            QJsonObject{{QStringLiteral("name"), QStringLiteral("SHA256SUMS")},
                        {QStringLiteral("browser_download_url"), QStringLiteral("https://example.invalid/sums")}},
        };

        const auto appSel = selectAssetsForKind(PackageKind::AppImage, QStringLiteral("x86_64"), assets);
        QCOMPARE(appSel.package.name, QStringLiteral("Zalos-1.2.5-x86_64.AppImage"));
        QCOMPARE(appSel.sha256Sums.name, QStringLiteral("SHA256SUMS"));

        const auto debSel = selectAssetsForKind(PackageKind::Deb, QStringLiteral("x86_64"), assets);
        QCOMPARE(debSel.package.name, QStringLiteral("zalos_1.2.5_amd64.deb"));

        const auto rpmSel = selectAssetsForKind(PackageKind::Rpm, QStringLiteral("arm64"), assets);
        QCOMPARE(rpmSel.package.name, QStringLiteral("zalos-1.2.5-1.fc43.aarch64.rpm"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString targetPath = dir.filePath(QStringLiteral("Zalos.AppImage"));
        const QString newPath = dir.filePath(QStringLiteral("Zalos-new.AppImage"));
        {
            QFile f(targetPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("old");
        }
        const QByteArray newBytes("new-appimage-payload");
        {
            QFile f(newPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(newBytes);
        }
        const QString expectedHex = QString::fromLatin1(
            QCryptographicHash::hash(newBytes, QCryptographicHash::Sha256).toHex());
        const QByteArray sums = expectedHex.toUtf8() + "  dist/Zalos-1.2.5-x86_64.AppImage\n";
        QCOMPARE(parseSha256ForFile(sums, QStringLiteral("Zalos-1.2.5-x86_64.AppImage")), expectedHex);
        QVERIFY(verifyFileSha256(newPath, expectedHex));
        QVERIFY(!verifyFileSha256(newPath, QString(64, QLatin1Char('0'))));
        QCOMPARE(replaceAppImageFile(targetPath, newPath, expectedHex), AppImageReplaceResult::Replaced);
        {
            QFile f(targetPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), newBytes);
        }
    }

    void testAppImageReplaceRejectsHashMismatch() {
        using namespace Zalos::Core::Platform;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString targetPath = dir.filePath(QStringLiteral("Zalos.AppImage"));
        const QString newPath = dir.filePath(QStringLiteral("Zalos-new.AppImage"));
        const QByteArray oldBytes("old-appimage-payload");
        const QByteArray newBytes("new-appimage-payload");
        {
            QFile f(targetPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(oldBytes);
        }
        {
            QFile f(newPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(newBytes);
        }
        const QString newHex = QString::fromLatin1(
            QCryptographicHash::hash(newBytes, QCryptographicHash::Sha256).toHex());
        const QString wrongHex = QString::fromLatin1(
            QCryptographicHash::hash(oldBytes, QCryptographicHash::Sha256).toHex());

        QCOMPARE(replaceAppImageFile(targetPath, newPath, wrongHex), AppImageReplaceResult::HashMismatch);
        QVERIFY(!QFile::exists(targetPath + QStringLiteral(".new")));
        {
            QFile f(targetPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), oldBytes);
        }

        QCOMPARE(replaceAppImageFile(targetPath, newPath, QString()), AppImageReplaceResult::HashMismatch);
        QCOMPARE(replaceAppImageFile(targetPath, newPath, newHex), AppImageReplaceResult::Replaced);
        {
            QFile f(targetPath);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), newBytes);
        }
    }

    void testUpdaterUrlAllowlist() {
        using namespace Zalos::Core::Platform;
        QVERIFY(isAllowedUpdateUrl(QUrl(QStringLiteral("https://github.com/owner/repo/releases/download/v1/Zalos.AppImage"))));
        QVERIFY(isAllowedUpdateUrl(QUrl(QStringLiteral("https://api.github.com/repos/owner/repo/releases/latest"))));
        QVERIFY(isAllowedUpdateUrl(QUrl(QStringLiteral("https://objects.githubusercontent.com/asset/1"))));
        QVERIFY(isAllowedUpdateUrl(QUrl(QStringLiteral("https://release-assets.githubusercontent.com/asset/1"))));
        QVERIFY(isAllowedUpdateUrl(QUrl(QStringLiteral("https://GitHub.com:443/owner/repo"))));

        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("http://github.com/owner/repo"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("https://example.invalid/asset"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("https://github.com.example.invalid/asset"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("https://objects.githubusercontent.com.example.invalid/asset"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("https://github.com:8443/owner/repo"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("https://user@github.com/owner/repo"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl(QStringLiteral("file:///tmp/Zalos.AppImage"))));
        QVERIFY(!isAllowedUpdateUrl(QUrl()));
    }

    void testDesktopEntryExecQuote() {
        using namespace Zalos::Core::Platform;
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("/opt/zalos/Zalos.AppImage")),
                 QStringLiteral("\"/opt/zalos/Zalos.AppImage\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("/home/u/My Apps/Zalos.AppImage")),
                 QStringLiteral("\"/home/u/My Apps/Zalos.AppImage\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("/tmp/a%b")), QStringLiteral("\"/tmp/a%%b\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("/tmp/a$b")), QStringLiteral("\"/tmp/a\\\\$b\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("/tmp/a`b")), QStringLiteral("\"/tmp/a\\\\`b\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("C:\\x")), QStringLiteral("\"C:\\\\\\\\x\""));
        QCOMPARE(desktopEntryExecQuote(QStringLiteral("a\"b")), QStringLiteral("\"a\\\\\"b\""));
        QCOMPARE(desktopEntryExecQuote(QString()), QStringLiteral("\"\""));
    }

    void testPhase1To3Regressions() {
        {
            QImage tall(600, 5000, QImage::Format_RGB32);
            tall.fill(Qt::blue);
            QByteArray png;
            {
                QBuffer out(&png);
                QVERIFY(out.open(QIODevice::WriteOnly));
                QVERIFY(tall.save(&out, "PNG"));
            }
            {
                QBuffer in(&png);
                QVERIFY(in.open(QIODevice::ReadOnly));
                QString err;
                const QImage bounded = AvatarImageProvider::decodeScaled(&in, QSize(320, 600), false, &err);
                QVERIFY(!bounded.isNull());
                QVERIFY(err.isEmpty());
                QVERIFY(bounded.width() <= 320);
                QVERIFY(bounded.height() <= 600);
            }
            {
                QImage huge(17000, 8, QImage::Format_RGB32);
                huge.fill(Qt::red);
                QByteArray hugePng;
                QBuffer out(&hugePng);
                QVERIFY(out.open(QIODevice::WriteOnly));
                QVERIFY(huge.save(&out, "PNG"));
                QBuffer in(&hugePng);
                QVERIFY(in.open(QIODevice::ReadOnly));
                QString err;
                const QImage rejected = AvatarImageProvider::decodeScaled(&in, QSize(320, 320), false, &err);
                QVERIFY(rejected.isNull());
                QCOMPARE(err, QStringLiteral("image too large"));
            }
            ImageFailures::markTooLarge(QStringLiteral("https://cdn.example/huge.jpg"));
            QVERIFY(ImageFailures::isTooLarge(QStringLiteral("https://cdn.example/huge.jpg")));
            AvatarImageProvider::clearMemCache();
            QVERIFY(!ImageFailures::isTooLarge(QStringLiteral("https://cdn.example/huge.jpg")));
            const QString flaky = QStringLiteral("https://cdn.example/flaky.jpg");
            QVERIFY(!ImageFailures::isTransient(flaky));
            ImageFailures::markTransient(flaky, true);
            QVERIFY(ImageFailures::isTransient(flaky));
            {
                ZaloClient probe;
                QVERIFY(probe.isImageFailureTransient(flaky));
                QVERIFY(!probe.isImageFailureTransient(QString()));
            }
            ImageFailures::markTransient(flaky, false);
            QVERIFY(!ImageFailures::isTransient(flaky));
            ImageFailures::markTransient(flaky, true);
            AvatarImageProvider::clearMemCache();
            QVERIFY(!ImageFailures::isTransient(flaky));
        }

        {
            QSettings s;
            s.setValue(QStringLiteral("window/x"), -50000);
            s.setValue(QStringLiteral("window/y"), -50000);
            s.setValue(QStringLiteral("window/width"), 99999);
            s.setValue(QStringLiteral("window/height"), 99999);

            ZaloClient client;
            using Zalos::Core::Platform::WindowStateKeeper;
            const QRect area(0, 0, 1280, 720);
            const auto fitted = WindowStateKeeper::fitToScreens(WindowStateKeeper::load(), {WindowStateKeeper::ScreenArea{area, area}});
            QVERIFY(fitted.hasPosition);
            QCOMPARE(fitted.rect, area);
            s.remove(QStringLiteral("window/x"));
            s.remove(QStringLiteral("window/y"));
            s.remove(QStringLiteral("window/width"));
            s.remove(QStringLiteral("window/height"));

            ConversationItem c1;
            c1.id = QStringLiteral("u-fwd-1");
            c1.name = QStringLiteral("Alice Read");
            c1.unreadCount = 0;
            c1.lastTs = 2000;
            ConversationItem c2;
            c2.id = QStringLiteral("u-fwd-2");
            c2.name = QStringLiteral("Bob Unread");
            c2.unreadCount = 3;
            c2.lastTs = 1000;
            client.conversationModel()->setConversations({c1, c2});
            client.conversationModel()->setCategoryFilter(QStringLiteral("unread"));
            QCOMPARE(client.conversationModel()->rowCount(), 1);
            QCOMPARE(client.conversationsForForward().size(), 2);
            Zalos::Core::Views::ForwardTargetModel targets;
            targets.setRows(client.conversationsForForward());
            targets.filtered()->setQuery(QStringLiteral("alice"));
            QCOMPARE(targets.filtered()->count(), 1);
        }

        {
            QTcpServer server;
            QVERIFY(server.listen(QHostAddress::LocalHost, 0));
            int reqCount = 0;
            connect(&server, &QTcpServer::newConnection, this, [&]() {
                while (QTcpSocket* sock = server.nextPendingConnection()) {
                    connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                        sock->readAll();
                        ++reqCount;
                        const QByteArray body = R"({"error_code":0,"data":[]})";
                        sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        sock->disconnectFromHost();
                    });
                    connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
                }
            });

            ZaloClient client;
            ZaloSession& session = *client.apiClient()->session();
            const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
            const QString keyB64 = QString::fromLatin1(QByteArray(32, 'S').toBase64());
            session.setLoginInfoForTesting(QJsonObject{
                {"uid", "u-me"},
                {"zpw_sek", keyB64},
                {"zpw_enk", keyB64},
                {"zpw_service_map_v3", QJsonObject{{"sticker", QJsonArray{baseUrl}},
                                                   {"profile", QJsonArray{baseUrl}}}}
            });

            StickerStore::Hooks hooks;
            hooks.session = [&]() { return &session; };
            StickerStore store(hooks);
            store.loadBirthdayStickers();
            QTRY_COMPARE_WITH_TIMEOUT(reqCount, 4, 3000);
            QTest::qWait(80);
            store.loadBirthdayStickers();
            QTest::qWait(80);
            QCOMPARE(reqCount, 4);

            store.reset();
            store.loadBirthdayStickers();
            QTRY_COMPARE_WITH_TIMEOUT(reqCount, 8, 3000);
        }

        {
            QHash<QString, QVariantMap> appliedMap;
            QJsonObject persistedSnapshot;
            LabelManager::Hooks hooks;
            hooks.apply = [&](const QHash<QString, QVariantMap>& map) { appliedMap = map; };
            hooks.persist = [&](const QJsonObject& snap) { persistedSnapshot = snap; };
            LabelManager lm(hooks);

            const QJsonObject cachedPayload{
                {"version", 7},
                {"labelData", QJsonArray{QJsonObject{
                    {"id", 10}, {"text", "Khách hàng"}, {"color", "0068FF"},
                    {"offset", 0}, {"conversations", QJsonArray{"u123"}}
                }}}
            };
            lm.applyCached(cachedPayload);
            QVERIFY(!lm.loaded());
            QCOMPARE(lm.labels().size(), 1);
            QVERIFY(appliedMap.contains("123"));
            QVERIFY(persistedSnapshot.isEmpty());

            const QJsonObject serverPayload{
                {"version", 8},
                {"labelData", QJsonArray{QJsonObject{
                    {"id", 11}, {"text", "VIP"}, {"color", "#D91B1B"},
                    {"offset", 0}, {"conversations", QJsonArray{"g456"}}
                }}}
            };
            lm.applyServer(serverPayload);
            QVERIFY(lm.loaded());
            QCOMPARE(lm.labels().size(), 1);
            QVERIFY(appliedMap.contains("456"));
            QCOMPARE(persistedSnapshot.value("version").toInt(), 8);
            QCOMPARE(persistedSnapshot.value("labelData").toArray().size(), 1);

            QTemporaryDir dir;
            QVERIFY(dir.isValid());
            ZaloOfflineStore offline;
            QVERIFY(offline.initializeDatabase(dir.filePath("labels_cache.sqlite")));
            offline.setMetaValue(QStringLiteral("labels_cache"),
                                 QString::fromUtf8(QJsonDocument(persistedSnapshot).toJson(QJsonDocument::Compact)));
            QVERIFY(!offline.metaValue(QStringLiteral("labels_cache")).isEmpty());
            offline.clearCache();
            QVERIFY(offline.metaValue(QStringLiteral("labels_cache")).isEmpty());
        }

        {
            ThemeManager tm;
            tm.setThemeMode(2);
            QPalette lightPal;
            lightPal.setColor(QPalette::Window, QColor("#FFFFFF"));
            lightPal.setColor(QPalette::WindowText, QColor("#111827"));
            lightPal.setColor(QPalette::Base, QColor("#FFFFFF"));
            lightPal.setColor(QPalette::AlternateBase, QColor("#FFFFFF"));
            tm.setSystemPaletteForTesting(lightPal);
            QVERIFY(!tm.isDarkMode());
            QVERIFY(tm.chatBackgroundColor() != tm.chatBubbleTheir());
            QVERIFY(tm.inputFillColor() != tm.surfaceColor());

            QPalette darkPal;
            darkPal.setColor(QPalette::Window, QColor("#1E2228"));
            darkPal.setColor(QPalette::WindowText, QColor("#E5E7EB"));
            darkPal.setColor(QPalette::Base, QColor("#16191D"));
            darkPal.setColor(QPalette::PlaceholderText, QColor(0, 0, 0, 128));
            tm.setSystemPaletteForTesting(darkPal);
            QVERIFY(tm.isDarkMode());
            QVERIFY(tm.placeholderColor().lightness() >= 95);
            QVERIFY(tm.inactiveSubtleColor().lightness() >= 95);
        }

        {
            ThemeManager tm;
            tm.setThemeMode(ThemeManager::ZaloLight);
            QPalette lightPal;
            lightPal.setColor(QPalette::Window, QColor("#FFFFFF"));
            lightPal.setColor(QPalette::WindowText, QColor("#111827"));
            lightPal.setColor(QPalette::Base, QColor("#FFFFFF"));
            tm.setSystemPaletteForTesting(lightPal);
            QVERIFY(!tm.systemPreview().value("dark").toBool());

            QSignalSpy previewSpy(&tm, &ThemeManager::systemPreviewChanged);
            QPalette darkPal;
            darkPal.setColor(QPalette::Window, QColor("#1E2228"));
            darkPal.setColor(QPalette::WindowText, QColor("#E5E7EB"));
            darkPal.setColor(QPalette::Base, QColor("#16191D"));
            tm.setSystemPaletteForTesting(darkPal);
            QCOMPARE(previewSpy.count(), 1);
            QVERIFY(!tm.isDarkMode());
            QCOMPARE(tm.surfaceColor(), tm.previewColor(ThemeManager::ZaloLight, tm.lightVariant(), "surface"));

            const QVariantMap sample = tm.systemPreview();
            QVERIFY(sample.value("dark").toBool());
            tm.setThemeMode(ThemeManager::SystemTheme);
            QVERIFY(tm.isDarkMode());
            QCOMPARE(sample.value("surface").value<QColor>(), tm.surfaceColor());
            QCOMPARE(sample.value("rail").value<QColor>(), tm.railBackgroundColor());
            QCOMPARE(sample.value("chat").value<QColor>(), tm.chatBackgroundColor());
            QCOMPARE(sample.value("bubbleMine").value<QColor>(), tm.chatBubbleMine());
            QCOMPARE(tm.systemPreview(), sample);
        }

        {
            ZaloClient client;
            const QJsonObject raw{
                {"msgId", "loc-1"},
                {"uidFrom", "u-peer"},
                {"idTo", "u-me"},
                {"msgType", "chat.location.new"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{
                    {"title", "Hồ Hoàn Kiếm"},
                    {"description", "Hoàn Kiếm, Hà Nội"},
                    {"thumb", "https://example.test/map-thumb.png"},
                    {"params", R"({"latitude":21.028511,"longitude":105.854444})"}
                }}
            };
            const auto item = client.toMessageItemForTesting(raw, false);
            QCOMPARE(item.messageType(), QStringLiteral("location"));
            QCOMPARE(item.mediaUrl(), QStringLiteral("https://example.test/map-thumb.png"));
            QVERIFY(item.extra().value("hasCoords").toBool());
            QVERIFY(qAbs(item.extra().value("lat").toDouble() - 21.028511) < 1e-5);
            QVERIFY(qAbs(item.extra().value("lng").toDouble() - 105.854444) < 1e-5);
        }

        {
            QTcpServer server;
            QVERIFY(server.listen(QHostAddress::LocalHost, 0));
            QStringList seenPaths;
            const QByteArray key = QByteArray(32, 'B');
            connect(&server, &QTcpServer::newConnection, this, [&]() {
                while (QTcpSocket* sock = server.nextPendingConnection()) {
                    connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                        const QByteArray req = sock->readAll();
                        const int sp1 = req.indexOf(' ');
                        const int sp2 = req.indexOf(' ', sp1 + 1);
                        if (sp1 > 0 && sp2 > sp1) seenPaths << QString::fromUtf8(req.mid(sp1 + 1, sp2 - sp1 - 1));
                        const QByteArray body = R"({"error_code":0,"data":{"version":1,"items":[],"item":[]}})";
                        sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        sock->disconnectFromHost();
                    });
                    connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
                }
            });

            ZaloClient client;
            ZaloSession& session = *client.apiClient()->session();
            const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
            const QString keyB64 = QString::fromLatin1(key.toBase64());
            session.setLoginInfoForTesting(QJsonObject{
                {"uid", "u-me"},
                {"zpw_sek", keyB64},
                {"zpw_enk", keyB64},
                {"zpw_service_map_v3", QJsonObject{
                    {"profile", QJsonArray{baseUrl}},
                    {"catalog", QJsonArray{baseUrl}},
                    {"auto_reply", QJsonArray{baseUrl}}
                }}
            });

            int doneCount = 0;
            auto bump = [&](bool, const QJsonValue&, const QString&, int) { ++doneCount; };
            session.fetchBizAccount("u-me", bump);
            session.fetchCatalogList(0, 20, bump);
            session.createCatalog("Cat", bump);
            session.fetchProductCatalogList("c1", 0, 50, QString(), bump);
            session.createProductCatalog("c1", "Prod", "1000", "Desc", {}, bump);
            session.deleteProductCatalog("c1", {"p1"}, bump);
            session.fetchAutoReplyList("vi", bump);
            session.createAutoReply("vi", "Hello", true, 0, 0, 0, {}, bump);
            session.updateAutoReply("vi", 1, "Hi", false, 0, 0, 1, {}, bump);
            session.deleteAutoReply("vi", 1, bump);

            QTRY_COMPARE_WITH_TIMEOUT(doneCount, 10, 4000);
            const QString joined = seenPaths.join('\n');
            for (const char* p : {"/api/social/friend/get-bizacc", "/api/prodcatalog/catalog/list",
                                  "/api/prodcatalog/catalog/create", "/api/prodcatalog/product/list",
                                  "/api/prodcatalog/product/create", "/api/prodcatalog/product/mdelete",
                                  "/api/autoreply/list", "/api/autoreply/create",
                                  "/api/autoreply/update", "/api/autoreply/delete"}) {
                QVERIFY2(joined.contains(QLatin1String(p)), p);
            }
        }
    }

    void testRealtimeLoopbackSession() {
        using namespace TestSupport::Ws;
        RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
        QNetworkAccessManager nam;
        SessionCookieJar jar;
        ZaloSession session(&nam, &jar);
        session.setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_sek", QString::fromLatin1(QByteArray(32, 'S').toBase64())},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'E').toBase64())},
            {"zpw_ws", QJsonArray{QStringLiteral("ws://127.0.0.1:%1/").arg(peer.port())}}
        });
        QSignalSpy states(&session, &ZaloSession::realtimeStateChanged);

        session.connectRealtime();
        QTRY_VERIFY_WITH_TIMEOUT(peer.accepted() == 1 && !peer.lastRequest().isEmpty(), 4000);
        const QByteArray request = peer.lastRequest();
        QVERIFY(request.startsWith("GET /?"));
        QVERIFY(request.contains("\r\nuser-agent: "));
        QVERIFY(request.contains("\r\ncookie: "));
        QVERIFY(request.contains("zpw_uin=u-me"));
        QVERIFY(request.contains("zpw_sek="));

        const QByteArray authHeader("\x01\x01\x00\x01", 4);
        const QByteArray authBody = QJsonDocument(QJsonObject{{"key", QStringLiteral("a2V5")}}).toJson(QJsonDocument::Compact);
        peer.write(serverFrame(0x82, authHeader + authBody));
        QTRY_VERIFY_WITH_TIMEOUT(session.isRealtimeConnected(), 4000);
        QCOMPARE(states.count(), 1);
        QCOMPARE(states.first().first().toBool(), true);

        peer.write(serverFrame(0x82, authHeader + QByteArray(64 * 1024, ' ')));
        QTest::qWait(200);
        QVERIFY(session.isRealtimeConnected());

        peer.write(serverFrame(0x88, closePayload(3000)));
        QTRY_COMPARE_WITH_TIMEOUT(states.count(), 2, 4000);
        QCOMPARE(states.last().first().toBool(), false);
        QVERIFY(!session.isRealtimeConnected());
        QTest::qWait(300);
        QCOMPARE(peer.accepted(), 1);
    }

    void testNetworkChangeDetectsDeadRealtime() {
        using namespace TestSupport::Ws;
        RawWsPeer peer([](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request)); });
        ZaloClient client;
        client.setReconnectProbeTimingsForTesting(80, 250);
        client.setLoggedInForTesting(true);
        ZaloSession& session = *client.apiClient()->session();
        session.setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_sek", QString::fromLatin1(QByteArray(32, 'S').toBase64())},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'E').toBase64())},
            {"zpw_ws", QJsonArray{QStringLiteral("ws://127.0.0.1:%1/").arg(peer.port())}}
        });
        const auto notify = [&client](const QString& interface, const QString& key) {
            return QMetaObject::invokeMethod(&client, "onNetworkManagerChanged", Qt::DirectConnection,
                                             Q_ARG(QString, interface), Q_ARG(QVariantMap, (QVariantMap{{key, 1}})),
                                             Q_ARG(QStringList, QStringList()));
        };
        const QString manager = QStringLiteral("org.freedesktop.NetworkManager");

        QVERIFY(notify(manager, QStringLiteral("WirelessEnabled")));
        QVERIFY(notify(QStringLiteral("org.example.Other"), QStringLiteral("ActiveConnections")));
        QTest::qWait(220);
        QCOMPARE(peer.accepted(), 0);

        QVERIFY(notify(manager, QStringLiteral("ActiveConnections")));
        QTRY_VERIFY_WITH_TIMEOUT(peer.accepted() == 1 && !peer.lastRequest().isEmpty(), 5000);
        const QByteArray authHeader("\x01\x01\x00\x01", 4);
        const QByteArray authBody = QJsonDocument(QJsonObject{{"key", QStringLiteral("a2V5")}}).toJson(QJsonDocument::Compact);
        peer.write(serverFrame(0x82, authHeader + authBody));
        QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 4000);

        QVERIFY(notify(manager, QStringLiteral("ActiveConnections")));
        QTRY_VERIFY_WITH_TIMEOUT(!client.isConnected(), 10000);
        QVERIFY(!session.isRealtimeConnected());
        session.disconnectRealtime();
    }

    void testTakenOverConnectionWaitsForResume() {
        using namespace TestSupport::Ws;
        const QByteArray authHeader("\x01\x01\x00\x01", 4);
        const QByteArray replacedHeader("\x01\xB8\x0B\x00", 4);
        const QByteArray authFrame =
            serverFrame(0x82, authHeader + QJsonDocument(QJsonObject{{"key", QStringLiteral("a2V5")}}).toJson(QJsonDocument::Compact));
        const QByteArray replacedFrame =
            serverFrame(0x82, replacedHeader + QJsonDocument(QJsonObject{{"data", QStringLiteral("x")}}).toJson(QJsonDocument::Compact));
        RawWsPeer peer([authFrame](RawWsPeer& p, const QByteArray& request) { p.write(acceptResponse(request) + authFrame); });
        TestSupport::LoopbackApi api;
        QVERIFY(peer.listening() && api.isListening());
        ZaloClient client;
        client.setLoggedInForTesting(true);
        ZaloSession& session = *client.apiClient()->session();
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        info.insert(QStringLiteral("zpw_ws"), QJsonArray{QStringLiteral("ws://127.0.0.1:%1/").arg(peer.port())});
        session.setLoginInfoForTesting(info);
        QSignalSpy paused(&client, &ZaloClient::connectionPausedChanged);
        QSignalSpy takenOver(&session, &ZaloSession::realtimeReplaced);

        client.resumeConnection();
        QTest::qWait(100);
        QCOMPARE(peer.accepted(), 0);

        session.connectRealtime();
        QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 4000);
        QVERIFY(!client.connectionPaused());
        client.resumeConnection();
        QCOMPARE(peer.accepted(), 1);

        peer.write(replacedFrame);
        QTRY_VERIFY_WITH_TIMEOUT(client.connectionPaused(), 4000);
        QCOMPARE(paused.count(), 1);
        QCOMPARE(takenOver.count(), 1);
        session.probeRealtime();
        const int requestsBefore = api.total();
        client.resumeConnection();
        QVERIFY(!client.connectionPaused());
        QVERIFY(!client.isConnected());
        client.resumeConnection();
        QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 4000);
        QTRY_VERIFY_WITH_TIMEOUT(api.total() > requestsBefore, 4000);
        QTest::qWait(300);
        QVERIFY(client.isConnected());
        QVERIFY(!client.connectionPaused());
        QCOMPARE(peer.accepted(), 2);
        QCOMPARE(paused.count(), 2);

        peer.write(serverFrame(0x88, closePayload(3000)));
        QTRY_VERIFY_WITH_TIMEOUT(!client.isConnected(), 4000);
        QVERIFY(client.connectionPaused());
        QCOMPARE(takenOver.count(), 2);
        QCOMPARE(session.wsReconnectRemainingMsForTesting(), -1);
        session.probeRealtime();
        client.syncOfflineData();
        QTest::qWait(300);
        QCOMPARE(peer.accepted(), 2);
        QVERIFY(client.connectionPaused());

        client.resumeConnection();
        QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 4000);
        QCOMPARE(peer.accepted(), 3);

        peer.write(replacedFrame);
        QTRY_VERIFY_WITH_TIMEOUT(client.connectionPaused(), 4000);
        client.logout();
        QVERIFY(!client.connectionPaused());
        client.resumeConnection();
        QTest::qWait(200);
        QCOMPARE(peer.accepted(), 3);
    }

    void testConnectionNoticesReachTheDesktopWhenAway() {
        using Zalos::Core::Network::MessageScheduler;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.settings()->setNotifyNewMessage(true);
        ZaloSession& session = *client.apiClient()->session();
        auto* scheduler = client.findChild<MessageScheduler*>();
        QVERIFY(scheduler != nullptr);
        auto* desktop = client.notificationsForTesting();
        const QString takeover = QStringLiteral("system:takeover");
        const QString expired = QStringLiteral("system:session-expired");
        const QString scheduled = QStringLiteral("system:scheduled-failed");
        QSignalSpy toasts(&client, &ZaloClient::notice);
        const auto raiseAll = [&]() {
            emit session.realtimeReplaced();
            emit session.realtimeAuthRefused(600);
            emit scheduler->sendFailed(QStringLiteral("not_logged_in"));
        };

        client.setWindowViewing(true);
        raiseAll();
        QCOMPARE(toasts.count(), 3);
        for (const QString& key : {takeover, expired, scheduled}) QCOMPARE(desktop->shownForTesting(key), 0);

        client.setWindowViewing(false);
        raiseAll();
        QCOMPARE(toasts.count(), 6);
        for (const QString& key : {takeover, expired, scheduled}) QCOMPARE(desktop->shownForTesting(key), 1);

        client.settings()->setNotifyNewMessage(false);
        raiseAll();
        QCOMPARE(toasts.count(), 9);
        for (const QString& key : {takeover, expired, scheduled}) QCOMPARE(desktop->shownForTesting(key), 1);
        client.settings()->setNotifyNewMessage(true);

        QSignalSpy raise(&client, &ZaloClient::windowActivationRequested);
        desktop->registerForTesting(scheduled, 73);
        desktop->invokeForTesting(73, QStringLiteral("default"));
        QCOMPARE(raise.count(), 1);
        QVERIFY(client.currentConversationId().isEmpty());

        desktop->registerForTesting(takeover, 71);
        desktop->registerForTesting(expired, 72);
        emit session.realtimePausedChanged(false);
        QCOMPARE(desktop->idForTesting(takeover), 0u);
        QCOMPARE(desktop->idForTesting(expired), 72u);
        emit session.realtimeStateChanged(true);
        QCOMPARE(desktop->idForTesting(expired), 0u);
        client.setWindowViewing(true);
    }

    void testLostTrayIconIsReportedOnceWhileHidden() {
        using Zalos::Core::Platform::SystemPowerMonitor;
        const QString key = QStringLiteral("system:tray-lost");
        {
            ZaloClient client;
            client.settings()->setNotifyNewMessage(false);
            client.setTrayLossDelayForTesting(60);
            auto* monitor = client.findChild<SystemPowerMonitor*>();
            QVERIFY(monitor != nullptr);
            monitor->setSessionLockedForTesting(false);
            auto* desktop = client.notificationsForTesting();

            client.setWindowVisible(false);
            client.setTrayAvailableForTesting(0);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);

            client.setWindowVisible(true);
            client.setTrayAvailableForTesting(1);
            client.setTrayAvailableForTesting(0);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);

            client.setTrayAvailableForTesting(1);
            client.setWindowVisible(false);
            client.setTrayAvailableForTesting(0);
            client.setTrayAvailableForTesting(1);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);

            client.setTrayAvailableForTesting(0);
            client.setWindowVisible(true);
            client.setWindowVisible(false);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);

            client.setTrayAvailableForTesting(1);
            monitor->setSessionLockedForTesting(true);
            client.setTrayAvailableForTesting(0);
            QTest::qWait(300);
            QCOMPARE(desktop->shownForTesting(key), 0);
            monitor->setSessionLockedForTesting(false);
            QTRY_COMPARE(desktop->shownForTesting(key), 1);

            desktop->registerForTesting(key, 81);
            QSignalSpy raise(&client, &ZaloClient::windowActivationRequested);
            desktop->invokeForTesting(81, QStringLiteral("default"));
            QCOMPARE(raise.count(), 1);
            client.setTrayAvailableForTesting(1);
            QCOMPARE(desktop->idForTesting(key), 0u);
            QCOMPARE(desktop->shownForTesting(key), 0);
            client.setTrayAvailableForTesting(0);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);
            client.settings()->setNotifyNewMessage(true);
        }
        {
            ZaloClient client;
            client.setTrayLossDelayForTesting(60);
            auto* monitor = client.findChild<SystemPowerMonitor*>();
            QVERIFY(monitor != nullptr);
            monitor->setSessionLockedForTesting(false);
            auto* desktop = client.notificationsForTesting();
            client.setLaunchHidden(true);
            client.setWindowVisible(false);
            client.calls()->injectUiLineForTesting(R"({"type":"state","phase":"incoming","video":false,"name":"Fixture Caller"})");
            client.setTrayAvailableForTesting(0);
            QTest::qWait(200);
            QCOMPARE(desktop->shownForTesting(key), 0);
            client.calls()->injectUiLineForTesting(R"({"type":"state","phase":"ended"})");
            QTRY_COMPARE(desktop->shownForTesting(key), 1);
            desktop->registerForTesting(key, 82);
            client.setWindowVisible(true);
            QCOMPARE(desktop->idForTesting(key), 0u);
        }
    }

    void testBackgroundPermissionIsAskedOnce() {
        using Zalos::Core::Platform::Autostart;
        using Zalos::Core::Platform::BackgroundPortal;
        namespace AppSettings = Zalos::Core::AppSettings;
        const auto forget = []() {
            for (const char* key : {"settings/flatpakAutostart", "settings/flatpakAutostartWanted", "settings/flatpakBackgroundAsked"})
                AppSettings::removeKey(QLatin1String(key));
        };
        forget();
        const auto cleanup = qScopeGuard([&forget]() {
            BackgroundPortal::setInFlatpakForTesting(-1);
            forget();
        });
        struct Sent {
            BackgroundPortal* portal;
            bool autostart;
        };
        QList<Sent> sent;
        QStringList reasons;
        const auto pick = [](const QString& vi, const QString&) { return vi; };
        const auto sender = [&](BackgroundPortal* portal, bool autostart, const QString& reason) {
            sent.append(Sent{portal, autostart});
            reasons.append(reason);
        };
        const auto asked = []() { return AppSettings::readBool(QStringLiteral("settings/flatpakBackgroundAsked")); };

        BackgroundPortal::setInFlatpakForTesting(0);
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            autostart.noteHiddenToTray();
            QVERIFY(sent.isEmpty());
        }
        BackgroundPortal::setInFlatpakForTesting(1);
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 1);
            emit sent.last().portal->finished(BackgroundPortal::Result::Failed, false);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 1);
            QVERIFY(!asked());
        }
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            QSignalSpy notices(&autostart, &Autostart::notice);
            QSignalSpy changes(&autostart, &Autostart::enabledChanged);
            autostart.noteHiddenToTray();
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 2);
            QVERIFY(!sent.last().autostart);
            QVERIFY(!reasons.last().isEmpty());
            emit sent.last().portal->finished(BackgroundPortal::Result::Refused, false);
            QVERIFY(asked());
            QCOMPARE(notices.count(), 0);
            QCOMPARE(changes.count(), 0);
            QVERIFY(!AppSettings::value(QStringLiteral("settings/flatpakAutostart")).isValid());
        }
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 2);
        }
        forget();
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            QSignalSpy notices(&autostart, &Autostart::notice);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 3);
            const Sent background = sent.last();
            autostart.setEnabled(true);
            QCOMPARE(sent.size(), 4);
            QVERIFY(sent.last().autostart);
            emit background.portal->finished(BackgroundPortal::Result::Granted, false);
            QVERIFY(!asked());
            QVERIFY(!autostart.enabled());
            QCOMPARE(notices.count(), 0);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 4);
            emit sent.last().portal->finished(BackgroundPortal::Result::Granted, true);
            QVERIFY(autostart.enabled());
            QVERIFY(asked());
            QCOMPARE(notices.count(), 0);
        }
        AppSettings::removeKey(QStringLiteral("settings/flatpakBackgroundAsked"));
        {
            Autostart autostart(pick);
            autostart.setPortalSenderForTesting(sender);
            autostart.noteHiddenToTray();
            QCOMPARE(sent.size(), 4);
            QVERIFY(autostart.enabled());
        }
    }

    void testUpstreamAdaptations() {
        {
            QNetworkAccessManager nam;
            SessionCookieJar jar;
            ZaloSession session(&nam, &jar);
            session.enqueuePendingWsFrameForTesting(2, 1, QJsonObject{{"eventId", 1}}, QString());
            QCOMPARE(session.pendingWsFrameCountForTesting(), 0);
            for (int i = 0; i < 35; ++i) {
                session.enqueuePendingWsFrameForTesting(590, 0, QJsonObject{{"i", i}});
            }
            QCOMPARE(session.pendingWsFrameCountForTesting(), 32);
            session.disconnectRealtime();
            QCOMPARE(session.pendingWsFrameCountForTesting(), 0);
        }

        {
            QByteArray badPng("\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR\xff\xff\xff\xff", 20);
            QBuffer in(&badPng);
            QVERIFY(in.open(QIODevice::ReadOnly));
            QString err;
            const QImage img = AvatarImageProvider::decodeScaled(&in, QSize(128, 128), false, &err);
            QVERIFY(img.isNull());
            QCOMPARE(err, QStringLiteral("not a decodable image"));
        }

        {
            QTcpServer server;
            QVERIFY(server.listen(QHostAddress::LocalHost, 0));
            QStringList seenPaths;
            QByteArray lastBody;
            const QByteArray key = QByteArray(32, 'F');
            connect(&server, &QTcpServer::newConnection, this, [&]() {
                while (QTcpSocket* sock = server.nextPendingConnection()) {
                    connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                        const QByteArray req = sock->readAll();
                        const int sp1 = req.indexOf(' ');
                        const int sp2 = req.indexOf(' ', sp1 + 1);
                        if (sp1 > 0 && sp2 > sp1) seenPaths << QString::fromUtf8(req.mid(sp1 + 1, sp2 - sp1 - 1));
                        const int hdrEnd = req.indexOf("\r\n\r\n");
                        if (hdrEnd >= 0) lastBody = req.mid(hdrEnd + 4);
                        const QByteArray body = R"({"error_code":0,"data":{"msgId":"9090"}})";
                        sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                        sock->disconnectFromHost();
                    });
                    connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
                }
            });

            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(QStringLiteral("u-me"));
            ZaloSession& session = *client.apiClient()->session();
            const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
            const QString keyB64 = QString::fromLatin1(key.toBase64());
            session.setLoginInfoForTesting(QJsonObject{
                {"uid", "u-me"},
                {"zpw_sek", keyB64},
                {"zpw_enk", keyB64},
                {"zpw_service_map_v3", QJsonObject{{"chat", QJsonArray{baseUrl}}}}
            });

            Zalos::Core::Models::MessageItem linkMsg;
            linkMsg.id = QStringLiteral("m-link-1");
            linkMsg.setMessageType(Zalos::Core::Models::MessageType::Link);
            linkMsg.text = QStringLiteral("Sample article title");
            linkMsg.setHref(QStringLiteral("https://example.test/article"));
            linkMsg.ts = 1700000000000LL;
            client.messageModel()->loadConversation(QStringLiteral("u-src"));
            client.messageModel()->mergeMessages(QStringLiteral("u-src"), {linkMsg});
            client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("m-link-1"));
            QTRY_COMPARE_WITH_TIMEOUT(seenPaths.size(), 1, 3000);
            QTRY_VERIFY_WITH_TIMEOUT(!lastBody.isEmpty(), 3000);
            QVERIFY(seenPaths.first().startsWith(QStringLiteral("/api/message/sms")));
            QCOMPARE(client.messageModel()->threadSize(QStringLiteral("u-target")), 1);
            const QUrlQuery q(QString::fromUtf8(lastBody));
            const QString encParams = QUrl::fromPercentEncoding(
                q.queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
            const QByteArray dec = ZaloCrypto::decodeAES(keyB64, encParams);
            QVERIFY(dec.contains("https://example.test/article"));
        }

        {
            ZaloClient client;
            client.calls()->devices()->refresh();
            QTest::qWait(50);
            QVERIFY(client.calls()->devices()->labels(QStringLiteral("mic"), QString()).size() >= 0);
        }
    }

    void testBusinessProductSendBuildsOneText() {
        ZaloClient client;
        client.selectConversation("u-shop", "Fixture Shop", "");
        QSignalSpy notices(&client, &ZaloClient::notice);
        const int before = client.messageModel()->rowCount();
        client.sendProductToCurrentChat("Fixture item", "1000 ₫", "Fixture description", "https://example.invalid/item.jpg");
        QCOMPARE(client.messageModel()->rowCount(), before + 1);
        const QString text = client.messageModel()
                                 ->data(client.messageModel()->index(client.messageModel()->rowCount() - 1),
                                        MessageModel::TextRole)
                                 .toString();
        QVERIFY(text.contains("Fixture item"));
        QVERIFY(text.contains("1000 ₫"));
        QVERIFY(text.contains("Fixture description"));
        QVERIFY(text.contains("https://example.invalid/item.jpg"));
        for (const QList<QVariant>& args : std::as_const(notices)) {
            const QString n = args.value(0).toString();
            QVERIFY2(!n.contains("Không đọc được") && !n.contains("Couldn't read"), qPrintable(n));
        }

        client.sendProductToCurrentChat("Fixture plain", "2000 ₫", "", "");
        QCOMPARE(client.messageModel()->rowCount(), before + 2);
    }

    void testBusinessToolsPayloads() {
        using Zalos::Core::Network::BusinessTools;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        ZaloSession& session = *client.apiClient()->session();
        QList<QPair<QString, QJsonObject>> posts;
        session.setApiPostObserverForTesting([&](const QString& path, const QJsonObject& params) {
            posts.append({path, params});
        });
        BusinessTools* business = client.business();

        const QString savedLanguage = client.appLanguage();
        client.setAppLanguage(QStringLiteral("vi"));
        QSignalSpy packageSpy(business, &BusinessTools::packageChanged);
        client.setAppLanguage(QStringLiteral("en"));
        QCOMPARE(packageSpy.count(), 1);
        QCOMPARE(business->packageTitle(), QStringLiteral("Standard Zalo Account"));
        client.setAppLanguage(QStringLiteral("vi"));
        QCOMPARE(business->packageTitle(), QStringLiteral("Tài khoản Zalo Cá nhân (Tiêu chuẩn)"));
        if (savedLanguage == QLatin1String("en") || savedLanguage == QLatin1String("vi")) client.setAppLanguage(savedLanguage);

        QCOMPARE(business->autoReplyScopeLabels().size(), 2);
        const QStringList times = business->autoReplyTimeLabels();
        QCOMPARE(times.size(), 48);
        QCOMPARE(times.first(), QStringLiteral("00:00"));
        QCOMPARE(times.last(), QStringLiteral("23:30"));

        business->deleteProducts("cat-a", {"p-1", "p-2", "p-1", "", "p-3"});
        QCOMPARE(posts.size(), 1);
        QCOMPARE(posts.at(0).first, QStringLiteral("/api/prodcatalog/product/mdelete"));
        QCOMPARE(posts.at(0).second.value("catalog_id").toString(), QStringLiteral("cat-a"));
        QCOMPARE(posts.at(0).second.value("product_ids").toArray(), (QJsonArray{"p-1", "p-2", "p-3"}));

        posts.clear();
        business->createAutoReply("Fixture reply", true, 1, false, 8 * 60, 17 * 60 + 30);
        QCOMPARE(posts.size(), 1);
        QCOMPARE(posts.at(0).first, QStringLiteral("/api/autoreply/create"));
        const QJsonObject custom = posts.at(0).second;
        const qint64 start = custom.value("startTime").toVariant().toLongLong();
        const qint64 end = custom.value("endTime").toVariant().toLongLong();
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(start).time(), QTime(8, 0));
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(end).time(), QTime(17, 30));
        QCOMPARE(end - start, qint64(9 * 60 + 30) * 60 * 1000);
        QCOMPARE(custom.value("scope").toInt(), 1);
        QVERIFY(custom.value("uids").toArray().isEmpty());

        posts.clear();
        business->createAutoReply("Fixture reply", true, 0, true, 0, 0);
        QCOMPARE(posts.size(), 1);
        const QJsonObject allDay = posts.at(0).second;
        QCOMPARE(allDay.value("endTime").toVariant().toLongLong() - allDay.value("startTime").toVariant().toLongLong(),
                 qint64(24) * 60 * 60 * 1000);

        posts.clear();
        business->createAutoReply("Fixture reply", true, 0, false, 9 * 60, 9 * 60);
        business->createAutoReply("Fixture reply", true, 2, true, 0, 0);
        QCOMPARE(posts.size(), 0);

        const QDateTime now(QDate(2026, 3, 10), QTime(15, 20));
        const auto day = BusinessTools::autoReplyWindow(false, 8 * 60, 17 * 60, now);
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(day.first), QDateTime(QDate(2026, 3, 9), QTime(8, 0)));
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(day.second), QDateTime(QDate(2026, 3, 9), QTime(17, 0)));
        const auto night = BusinessTools::autoReplyWindow(false, 22 * 60, 6 * 60, now);
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(night.first), QDateTime(QDate(2026, 3, 9), QTime(22, 0)));
        QCOMPARE(QDateTime::fromMSecsSinceEpoch(night.second), QDateTime(QDate(2026, 3, 10), QTime(6, 0)));

        using Zalos::Core::Views::BusinessAutoReplyView;
        BusinessAutoReplyView rule;
        rule.apply(QVariantMap{{"id", 5}, {"scope", 3}, {"startTime", day.first}, {"endTime", day.second}}, false);
        QVERIFY(!rule.scopeEditable());
        QVERIFY(!rule.allDay());
        QCOMPARE(rule.startMinute(), 8 * 60);
        QCOMPARE(rule.endMinute(), 17 * 60);
        rule.apply(QVariantMap{{"id", 6}, {"scope", 0}, {"startTime", 0}, {"endTime", 0}}, false);
        QVERIFY(rule.scopeEditable());
        QVERIFY(rule.allDay());
        QCOMPARE(rule.timeRangeLabel(), QStringLiteral("Cả ngày"));
    }

    void testBusinessCatalogRegistersOnNotRegistered() {
        int listCalls = 0;
        int registerReply = 0;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/prodcatalog/catalog/register"))) {
                return TestSupport::jsonEnvelope(registerReply, QJsonObject{});
            }
            if (r.target.contains(QStringLiteral("/api/prodcatalog/catalog/list"))) {
                if (listCalls++ == 0) return TestSupport::jsonEnvelope(113);
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"has_more", 0},
                    {"items", QJsonArray{QJsonObject{{"id", "c-1"}, {"name", "Fixture catalog"}}}}});
            }
            if (r.target.contains(QStringLiteral("/api/prodcatalog/product/list"))) {
                static int productCalls = 0;
                if (productCalls++ % 2 == 0) {
                    return TestSupport::jsonEnvelope(0, QJsonObject{
                        {"has_more", 1},
                        {"items", QJsonArray{QJsonObject{{"product_id", "p-1"}, {"product_name", "A"}},
                                             QJsonObject{{"product_id", "p-2"}, {"product_name", "B"}}}}});
                }
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"has_more", 0},
                    {"items", QJsonArray{QJsonObject{{"product_id", "p-2"}, {"product_name", "B"}},
                                         QJsonObject{{"product_id", "p-3"}, {"product_name", "C"}}}}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        const QString savedLanguage = client.appLanguage();
        auto restoreLanguage = qScopeGuard([&client, savedLanguage]() {
            if (savedLanguage == QLatin1String("en") || savedLanguage == QLatin1String("vi")) client.setAppLanguage(savedLanguage);
        });
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession& session = *client.apiClient()->session();
        session.setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QList<QPair<QString, QJsonObject>> posts;
        session.setApiPostObserverForTesting([&](const QString& path, const QJsonObject& params) {
            posts.append({path, params});
        });
        QSignalSpy notices(&client, &ZaloClient::notice);
        auto* business = client.business();

        business->loadCatalogs();
        QTRY_COMPARE_WITH_TIMEOUT(business->productCount(), 3, 4000);
        QCOMPARE(business->catalogCount(), 1);
        QVERIFY(!business->catalogUnavailable());
        QStringList paths;
        for (const auto& p : std::as_const(posts)) paths << p.first;
        QCOMPARE(paths, (QStringList{"/api/prodcatalog/catalog/list", "/api/prodcatalog/catalog/register",
                                     "/api/prodcatalog/catalog/list", "/api/prodcatalog/product/list",
                                     "/api/prodcatalog/product/list"}));
        QCOMPARE(posts.at(1).second.value("enable").toInt(), 1);
        QCOMPARE(posts.at(3).second.value("last_product_id").toInt(), -1);
        QCOMPARE(posts.at(4).second.value("page").toInt(), 1);
        QCOMPARE(posts.at(4).second.value("last_product_id").toString(), QStringLiteral("p-1"));
        QCOMPARE(notices.count(), 0);

        posts.clear();
        listCalls = 0;
        registerReply = 825;
        business->loadCatalogs();
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 1, 4000);
        QVERIFY(notices.at(0).value(0).toString().contains(QStringLiteral("không khả dụng")));
        QCOMPARE(posts.size(), 2);
        QVERIFY(!business->loading());

        business->reset();
        posts.clear();
        session.setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
            {"product_catalog", QJsonObject{{"enable_feature", 1}, {"register_catalog", 0}}}}}});
        listCalls = 1;
        registerReply = 0;
        business->loadCatalogs();
        QTRY_VERIFY_WITH_TIMEOUT(posts.size() >= 2, 4000);
        QCOMPARE(posts.at(0).first, QStringLiteral("/api/prodcatalog/catalog/register"));
        QCOMPARE(posts.at(1).first, QStringLiteral("/api/prodcatalog/catalog/list"));
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);

        posts.clear();
        session.setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
            {"product_catalog", QJsonObject{{"enable_feature", 0}}}}}});
        business->loadCatalogs();
        QVERIFY(business->catalogUnavailable());
        QCOMPARE(business->catalogCount(), 0);
        QCOMPARE(posts.size(), 0);

        business->loadAutoReplies();
        business->reset();
        QSignalSpy changes(business, &Zalos::Core::Network::BusinessTools::dataChanged);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/autoreply/list")), 1, 4000);
        QTest::qWait(100);
        QCOMPARE(changes.count(), 0);
        business->loadAutoReplies();
        QVERIFY(business->loading());
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);
        QCOMPARE(changes.count(), 2);
    }

    void testBusinessCatalogLimitsPhotoAndShare() {
        using Zalos::Core::Network::BusinessTools;
        bool singleCatalog = false;
        QStringList uploadTargets;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/product/upload/photo"))) {
                uploadTargets << r.target;
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"photoId", 7},
                    {"normalUrl", "https://photo.example.test/uploaded-normal.jpg"},
                    {"hdUrl", "https://photo.example.test/uploaded-hd.jpg"}});
            }
            if (r.target.contains(QStringLiteral("/api/prodcatalog/catalog/list"))) {
                QJsonArray items{QJsonObject{{"id", "c-1"}, {"name", "Fixture A"}, {"isDefault", true},
                                             {"totalProduct", 2}, {"path", "fixture-path"}}};
                if (!singleCatalog) {
                    items.append(QJsonObject{{"id", "c-2"}, {"name", "Fixture B"}, {"totalProduct", 0}});
                }
                return TestSupport::jsonEnvelope(0, QJsonObject{{"has_more", 0}, {"items", items}});
            }
            if (r.target.contains(QStringLiteral("/api/prodcatalog/product/list"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"has_more", 0},
                    {"items", QJsonArray{
                        QJsonObject{{"product_id", "p-1"}, {"product_name", "A"},
                                    {"product_photos", QJsonArray{"https://photo.example.test/existing.jpg"}}},
                        QJsonObject{{"product_id", "p-2"}, {"product_name", "B"}}}}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });

        ZaloClient client;
        const QString savedLanguage = client.appLanguage();
        auto restoreLanguage = qScopeGuard([&client, savedLanguage]() {
            if (savedLanguage == QLatin1String("en") || savedLanguage == QLatin1String("vi")) client.setAppLanguage(savedLanguage);
        });
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession& session = *client.apiClient()->session();
        session.setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QList<QPair<QString, QJsonObject>> posts;
        session.setApiPostObserverForTesting([&](const QString& path, const QJsonObject& params) {
            posts.append({path, params});
        });
        const auto pathsOf = [&]() {
            QStringList out;
            for (const auto& p : std::as_const(posts)) out << p.first;
            return out;
        };
        const auto applySettings = [&](const QJsonObject& productCatalog, const QJsonObject& pkgCatalog) {
            session.setServerSettingsForTesting(QJsonObject{{"features", QJsonObject{
                {"product_catalog", productCatalog},
                {"ba_config", QJsonObject{{"ba_pkg_config", QJsonObject{{"catalog", pkgCatalog}}}}}}}});
        };
        QSignalSpy notices(&client, &ZaloClient::notice);
        BusinessTools* business = client.business();
        QSignalSpy limits(business, &BusinessTools::limitReached);

        QCOMPARE(business->limitProductName(), 120);
        QCOMPARE(business->limitDescription(), 3000);
        QCOMPARE(business->limitCatalogName(), 36);
        QCOMPARE(business->limitPriceDigits(), 9);
        QCOMPARE(business->priceMaxLength(), 11);
        QCOMPARE(business->limitPhotosPerProduct(), 1);
        QCOMPARE(business->limitProductsPerCatalog(), 100);
        QCOMPARE(business->limitTotalProducts(), 10);
        QCOMPARE(business->limitTotalCatalogs(), 1);
        QCOMPARE(business->limitPhotoSize(), qint64(10485760));

        const QJsonObject pkgCatalog{
            {"enable", QJsonObject{{"3", 1}}},
            {"config", QJsonObject{{"limit_total_catalog_create", QJsonObject{{"3", 5}}},
                                   {"limit_photo_per_product", QJsonObject{{"3", 2}}}}}};
        applySettings(QJsonObject{{"limit_length_name_prod", 50}, {"limit_price_num", 6},
                                  {"limit_num_product_per_catalog", 2}, {"limit_total_product_create", 50},
                                  {"domain_link_h5_catalog", "https://catalog.example.test"}},
                      pkgCatalog);
        QCOMPARE(business->limitProductName(), 50);
        QCOMPARE(business->priceMaxLength(), 7);
        QCOMPARE(business->limitTotalProducts(), 50);
        QCOMPARE(business->limitTotalCatalogs(), 1);
        QCOMPARE(business->limitPhotosPerProduct(), 1);
        business->setPackage(true, QStringLiteral("Fixture package"), 3);
        QCOMPARE(business->limitTotalCatalogs(), 5);
        QCOMPARE(business->limitPhotosPerProduct(), 2);
        business->setPackage(false, QString(), 0);

        business->loadCatalogs();
        QTRY_COMPARE_WITH_TIMEOUT(business->productCount(), 2, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);
        QCOMPARE(business->catalogCount(), 2);

        QCOMPARE(business->catalogShareLink(QStringLiteral("c-1")), QStringLiteral("https://catalog.example.test/fixture-path"));
        QVERIFY(business->catalogShareLink(QStringLiteral("c-2")).isEmpty());

        posts.clear();
        QVERIFY(!business->createProduct(QStringLiteral("c-1"), QStringLiteral("New"), QStringLiteral("1000"), QString()));
        QCOMPARE(limits.count(), 1);
        QCOMPARE(limits.at(0).value(0).toString(), QStringLiteral("Không thể thêm sản phẩm"));
        QVERIFY(limits.at(0).value(1).toString().contains(QStringLiteral("2 sản phẩm mỗi danh mục")));

        business->createCatalog(QStringLiteral("Fixture C"));
        QCOMPARE(limits.count(), 2);
        QCOMPARE(limits.at(1).value(0).toString(), QStringLiteral("Không thể tạo danh mục"));
        QVERIFY(limits.at(1).value(1).toString().contains(QStringLiteral("1 danh mục")));

        QVERIFY(!business->createProduct(QStringLiteral("c-2"), QStringLiteral("New"), QStringLiteral("1234567"), QString()));
        QCOMPARE(posts.size(), 0);

        applySettings(QJsonObject{{"limit_total_product_create", 2}}, QJsonObject{});
        QVERIFY(!business->checkCanCreateProduct(QStringLiteral("c-2")));
        QCOMPARE(limits.count(), 3);
        QVERIFY(limits.at(2).value(1).toString().contains(QStringLiteral("Đã đạt giới hạn 2 sản phẩm.")));
        QCOMPARE(posts.size(), 0);

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photoPath = dir.filePath(QStringLiteral("fixture.png"));
        {
            QFile f(photoPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray(256, 'x'));
        }
        const QString photoUrl = QUrl::fromLocalFile(photoPath).toString();
        applySettings(QJsonObject{{"limit_size_photo", 100}}, QJsonObject{});
        business->beginProductForm(QString());
        notices.clear();
        QVERIFY(!business->addProductPhoto(photoUrl));
        QCOMPARE(business->productFormPhotoCount(), 0);
        QCOMPARE(notices.count(), 1);
        QCOMPARE(notices.at(0).value(0).toString(), QStringLiteral("Ảnh vượt quá dung lượng cho phép (1mb)."));

        applySettings(QJsonObject{}, QJsonObject{});
        QVERIFY(business->addProductPhoto(photoUrl));
        QCOMPARE(business->productFormPhotoCount(), 1);
        QVERIFY(!business->canAddProductPhoto());
        posts.clear();
        QVERIFY(business->createProduct(QStringLiteral("c-2"), QStringLiteral("New"), QStringLiteral("1000"), QStringLiteral("D")));
        QCOMPARE(business->productFormPhotoCount(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(pathsOf().contains(QStringLiteral("/api/prodcatalog/product/create")), 4000);
        QCOMPARE(uploadTargets.size(), 1);
        const QUrlQuery uploadQuery(QUrl(api.baseUrl() + uploadTargets.first()));
        QVERIFY(uploadTargets.first().startsWith(QStringLiteral("/api/product/upload/photo?")));
        QVERIFY(!uploadQuery.hasQueryItem(QStringLiteral("type")));
        bool decoded = false;
        const QByteArray plain = ZaloCrypto::decodeAES(api.loginInfo(QStringLiteral("u-me")).value("zpw_enk").toString(),
                                                       uploadQuery.queryItemValue(QStringLiteral("params"), QUrl::FullyDecoded),
                                                       &decoded);
        QVERIFY(decoded);
        const QJsonObject uploadParams = QJsonDocument::fromJson(plain).object();
        QCOMPARE(uploadParams.value("isE2EE").toInt(), 1);
        QCOMPARE(uploadParams.value("eeType").toString(), QStringLiteral("HD"));
        QCOMPARE(uploadParams.value("featureId").toInt(), 2);
        QCOMPARE(uploadParams.value("chunkId").toInt(), 1);
        QCOMPARE(uploadParams.value("totalChunk").toInt(), 1);
        QCOMPARE(uploadParams.value("totalSize").toInt(), 256);
        QCOMPARE(uploadParams.value("fileName").toString(), QStringLiteral("fixture.png"));
        QVERIFY(!uploadParams.contains("toid"));
        QVERIFY(!uploadParams.contains("grid"));
        QJsonObject created;
        for (const auto& p : std::as_const(posts)) {
            if (p.first == QStringLiteral("/api/prodcatalog/product/create")) created = p.second;
        }
        QCOMPARE(created.value("catalog_id").toString(), QStringLiteral("c-2"));
        QCOMPARE(created.value("product_photos").toArray(), (QJsonArray{"https://photo.example.test/uploaded-normal.jpg"}));
        QTRY_VERIFY_WITH_TIMEOUT(!business->savingProduct(), 4000);
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);

        business->selectCatalog(QStringLiteral("c-1"));
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);
        business->beginProductForm(QStringLiteral("p-1"));
        QCOMPARE(business->productFormPhotos(), (QStringList{"https://photo.example.test/existing.jpg"}));
        posts.clear();
        QVERIFY(business->updateProduct(QStringLiteral("c-1"), QStringLiteral("p-1"), QStringLiteral("A2"),
                                        QStringLiteral("2000"), QString(), 0));
        QTRY_VERIFY_WITH_TIMEOUT(pathsOf().contains(QStringLiteral("/api/prodcatalog/product/update")), 4000);
        QCOMPARE(posts.first().second.value("product_photos").toArray(),
                 (QJsonArray{"https://photo.example.test/existing.jpg"}));
        QCOMPARE(uploadTargets.size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(!business->savingProduct(), 4000);

        singleCatalog = true;
        business->loadCatalogs();
        QTRY_COMPARE_WITH_TIMEOUT(business->catalogCount(), 1, 4000);
        QTRY_VERIFY_WITH_TIMEOUT(!business->loading(), 4000);
        posts.clear();
        notices.clear();
        business->deleteCatalog(QStringLiteral("c-1"));
        QCOMPARE(posts.size(), 0);
        QCOMPARE(notices.count(), 1);
        QCOMPARE(notices.at(0).value(0).toString(), QStringLiteral("Không thể xóa. Vui lòng giữ lại ít nhất 1 danh mục."));
    }

    void testShellCommandsFollowTheState() {
        using Zalos::Core::Views::AppShell;
        ZaloClient client;
        AppShell shell;
        auto* commands = shell.commands();
        const auto rowOf = [commands](const char* command) {
            for (int row = 0; row < commands->rowCount(); ++row)
                if (commands->data(commands->index(row, 0), commands->roleNames().key("command")).toString() == QLatin1String(command)) return row;
            return -1;
        };
        const auto live = [&](const char* command) {
            return commands->data(commands->index(rowOf(command), 0), commands->roleNames().key("live")).toBool();
        };
        for (int row = 0; row < commands->rowCount(); ++row) {
            const QString command = commands->data(commands->index(row, 0), commands->roleNames().key("command")).toString();
            QVERIFY2(!client.shortcuts()->label(command, true).isEmpty(), qPrintable(command));
        }
        QVERIFY(live("app.quit") && live("app.hide") && live("app.zoomIn"));
        QVERIFY(!live("chat.next") && !live("app.shortcuts") && !live("app.lock"));
        client.setLoggedInForTesting(true);
        QVERIFY(live("chat.next") && live("app.shortcuts") && !live("chat.nextPane"));
        client.selectConversation(QStringLiteral("u-shell"), QStringLiteral("Fixture Shell"), QString());
        QVERIFY(live("chat.nextPane") && live("composer.voice"));
        commands->run(rowOf("app.shortcuts"));
        QVERIFY(client.ui()->showShortcutsHelp());
        QVERIFY(!live("chat.next") && live("app.shortcuts"));
        commands->run(rowOf("app.shortcuts"));
        QVERIFY(!client.ui()->showShortcutsHelp() && live("chat.next"));
        QSignalSpy panes(&shell, &AppShell::cyclePaneRequested);
        commands->run(rowOf("chat.previousPane"));
        QCOMPARE(panes.count(), 1);

        QVERIFY(!shell.noticeShown());
        emit client.notice(QStringLiteral("Fixture notice"));
        QVERIFY(shell.noticeShown());
        QCOMPARE(shell.noticeText(), QStringLiteral("Fixture notice"));
        shell.setZoomBlocked(true);
        QVERIFY(!live("app.zoomOut"));
        emit client.interfaceZoomRequested(0);
        QCOMPARE(shell.noticeText(), QStringLiteral("Fixture notice"));
        QTRY_VERIFY_WITH_TIMEOUT(!shell.noticeShown(), 5000);
    }

    void testScreenshotServiceModes() {
        using Zalos::Core::Platform::ScreenshotService;
        ScreenshotService svc;
        QVERIFY(!svc.busy());
        QVERIFY(!svc.previewOpen());

        QQuickWindow win;
        win.resize(480, 320);
        win.setColor(Qt::darkBlue);
        win.show();
        QVERIFY(QTest::qWaitForWindowExposed(&win));

        QQuickItem chatItem(win.contentItem());
        chatItem.setPosition(QPointF(80, 40));
        chatItem.setSize(QSizeF(300, 200));

        svc.registerWindow(&win);
        svc.registerChatItem(&chatItem);

        svc.captureZalosWindow(0);
        QVERIFY(svc.busy());
        svc.captureChatArea(0);
        QTRY_VERIFY_WITH_TIMEOUT(svc.previewOpen(), 3000);
        QVERIFY(!svc.busy());
        QCOMPARE(svc.captureMode(), QStringLiteral("window"));
        QVERIFY(svc.imageWidth() > 0 && svc.imageHeight() > 0);
        QCOMPARE(svc.imageWidth() * 2, svc.imageHeight() * 3);
        const auto shownPreview = []() {
            return Zalos::Core::Platform::ScreenshotPreviewProvider().requestImage(QString(), nullptr, QSize());
        };
        QVERIFY(!svc.previewUrl().isEmpty());

        const QImage beforeMosaic = shownPreview();
        QCOMPARE(beforeMosaic.size(), QSize(svc.imageWidth(), svc.imageHeight()));
        svc.addMosaicRect(0.1, 0.1, 0.3, 0.3);
        QCOMPARE(svc.mosaicCount(), 1);
        QVERIFY(svc.canUndo());

        svc.applyCrop(0.1, 0.1, 0.5, 0.5);
        QVERIFY(svc.hasCrop());
        QCOMPARE(svc.imageWidth(), qRound(beforeMosaic.width() * 0.5));
        QCOMPARE(svc.imageHeight(), qRound(beforeMosaic.height() * 0.5));

        const int preStyledW = svc.imageWidth();
        const int preStyledH = svc.imageHeight();
        svc.setStyledFrame(true);
        QVERIFY(svc.styledFrame());
        QVERIFY(svc.canReset());
        QVERIFY(svc.imageWidth() > preStyledW);
        QVERIFY(svc.imageHeight() > preStyledH);

        const QImage beforeStyledMosaic = shownPreview();
        svc.addMosaicRect(0.25, 0.25, 0.4, 0.4);
        const QImage afterStyledMosaic = shownPreview();
        QCOMPARE(afterStyledMosaic.size(), beforeStyledMosaic.size());

        QTemporaryDir saveDir;
        QVERIFY(saveDir.isValid());
        const QString baseSavePath = saveDir.path() + QStringLiteral("/custom_shot");
        QVERIFY(svc.saveToFile(QUrl::fromLocalFile(baseSavePath).toString()));
        const QString expectedPng = baseSavePath + QStringLiteral(".png");
        QVERIFY(QFile::exists(expectedPng));
        const QImage savedDiskImg(expectedPng);
        QCOMPARE(savedDiskImg.size(), afterStyledMosaic.size());

        svc.undoEdit();
        QCOMPARE(svc.mosaicCount(), 1);
        svc.undoEdit();
        QVERIFY(!svc.hasCrop());
        QCOMPARE(svc.mosaicCount(), 1);

        svc.resetEdits();
        QCOMPARE(svc.mosaicCount(), 0);
        QVERIFY(!svc.canUndo());
        QVERIFY(!svc.styledFrame());
        QVERIFY(!svc.canReset());

        svc.closePreview();
        QVERIFY(!svc.previewOpen());
        QVERIFY(shownPreview().isNull());

        svc.captureChatArea(0);
        QTRY_VERIFY_WITH_TIMEOUT(svc.previewOpen(), 3000);
        QCOMPARE(svc.captureMode(), QStringLiteral("chat"));
        QCOMPARE(svc.imageWidth() * 2, svc.imageHeight() * 3);
        svc.closePreview();

        QImage synthetic(480, 300, QImage::Format_ARGB32_Premultiplied);
        synthetic.fill(QColor(QStringLiteral("#2563EB")));
        {
            QPainter p(&synthetic);
            p.fillRect(40, 40, 200, 120, QColor(QStringLiteral("#FFFFFF")));
            p.fillRect(260, 80, 160, 140, QColor(QStringLiteral("#10B981")));
        }
        svc.captureFromImageForTesting(synthetic, QStringLiteral("region"));
        QVERIFY(svc.previewOpen());
        QCOMPARE(svc.imageWidth(), 480);
        QCOMPARE(svc.imageHeight(), 300);
        QCOMPARE(svc.aspectRatioLabel(), QStringLiteral("8:5"));
        svc.closePreview();

        QImage arbitrary(1920, 1032, QImage::Format_ARGB32_Premultiplied);
        arbitrary.fill(Qt::black);
        svc.captureFromImageForTesting(arbitrary, QStringLiteral("window"));
        QCOMPARE(svc.imageWidth(), 1920);
        QCOMPARE(svc.imageHeight(), 1032);
        QCOMPARE(svc.aspectRatioLabel(), QString());
        svc.closePreview();

        {
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.selectConversation(QStringLiteral("u-shot"), QStringLiteral("Fixture Shot"), QString());
            client.setCurrentNavigationTab(QStringLiteral("contacts"));
            client.screenshot()->captureFromImageForTesting(synthetic, QStringLiteral("window"));
            client.screenshot()->addToDraft();
            QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));
            const QVariantList pending = client.takePendingDraftAttachments();
            QCOMPARE(pending.size(), 1);
            const QVariantMap m1 = pending.first().toMap();
            QVERIFY(m1.value(QStringLiteral("url")).toString().startsWith(QStringLiteral("file://")));
            QCOMPARE(m1.value(QStringLiteral("isImage")).toBool(), true);
            QVERIFY(m1.value(QStringLiteral("size")).toLongLong() > 0);

            QSignalSpy clipSpy(&client, &ZaloClient::clipboardAttachmentsReady);
            client.screenshot()->captureFromImageForTesting(synthetic, QStringLiteral("window"));
            client.screenshot()->addToDraft();
            QCOMPARE(clipSpy.count(), 1);
            const QVariantList emitted = clipSpy.last().at(0).toList();
            QCOMPARE(emitted.size(), 1);
            QVERIFY(emitted.first().toMap().value(QStringLiteral("url")).toString().startsWith(QStringLiteral("file://")));
        }

        {
            Zalos::Core::Platform::ThemeManager theme;
            theme.setThemeMode(0);
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.selectConversation(QStringLiteral("u-shot"), QStringLiteral("Fixture Shot"), QString());
            client.screenshot()->captureFromImageForTesting(synthetic, QStringLiteral("window_region"));

            QQmlEngine engine;
            prepareEngine(engine);
            engine.addImageProvider(QStringLiteral("screenshot"), new Zalos::Core::Platform::ScreenshotPreviewProvider);
            engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);

            QQmlComponent comp(&engine);
            comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ImageViewer"));
            QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));

            QQuickWindow modalWin;
            modalWin.setWidth(960);
            modalWin.setHeight(720);
            std::unique_ptr<QObject> modalObj(comp.create());
            auto* modalItem = qobject_cast<QQuickItem*>(modalObj.get());
            QVERIFY(modalItem != nullptr);
            modalItem->setParentItem(modalWin.contentItem());
            modalItem->setWidth(modalWin.width());
            modalItem->setHeight(modalWin.height());

            modalWin.show();
            QVERIFY(QTest::qWaitForWindowExposed(&modalWin));
            QCoreApplication::processEvents();

            QCOMPARE(modalItem->property("screenshotMode").toBool(), true);
            QCOMPARE(modalItem->property("currentDrawTool").toString(), QStringLiteral("crop"));

            const QRectF winRect(0, 0, modalWin.width(), modalWin.height());
            for (const QString& btnName : {QStringLiteral("screenshotMosaicButton"),
                                           QStringLiteral("screenshotCropButton"),
                                           QStringLiteral("screenshotFrameButton"),
                                           QStringLiteral("screenshotPenButton"),
                                           QStringLiteral("screenshotRectButton"),
                                           QStringLiteral("screenshotArrowButton"),
                                           QStringLiteral("screenshotTextButton"),
                                           QStringLiteral("screenshotUndoButton"),
                                           QStringLiteral("screenshotResetButton"),
                                           QStringLiteral("screenshotCopyButton"),
                                           QStringLiteral("screenshotSaveButton"),
                                           QStringLiteral("screenshotDraftButton"),
                                           QStringLiteral("screenshotSendButton")}) {
                auto* btn = modalItem->findChild<QQuickItem*>(btnName);
                QVERIFY2(btn != nullptr, qPrintable(btnName));
                QVERIFY2(btn->isVisible(), qPrintable(btnName));
                if (btnName == QLatin1String("screenshotDraftButton")
                    || btnName == QLatin1String("screenshotSendButton")) {
                    QVERIFY2(btn->width() >= 72.0 && btn->height() >= 30.0, qPrintable(btnName));
                } else {
                    QVERIFY2(btn->width() >= 30.0 && btn->height() >= 30.0, qPrintable(btnName));
                }
                const QRectF r = btn->mapRectToScene(QRectF(0, 0, btn->width(), btn->height()));
                QVERIFY2(winRect.contains(r.adjusted(1, 1, -1, -1)),
                         qPrintable(QStringLiteral("%1 overflows viewer").arg(btnName)));
            }

            client.screenshot()->annotations()->beginShape(QStringLiteral("rect"), 0.2, 0.2, QStringLiteral("#FFCC00"));
            client.screenshot()->annotations()->extendShape(0.6, 0.6);
            client.screenshot()->annotations()->endShape(QString());
            QVERIFY(client.screenshot()->canUndo());
            QVERIFY(client.screenshot()->canReset());

            const QString outDir = QStringLiteral(ZALOS_BUILD_DIR);
            modalWin.grabWindow().save(outDir + QStringLiteral("/ui_screenshot_preview_light.png"));

            theme.setThemeMode(1);
            client.screenshot()->setStyledFrame(true);
            QCoreApplication::processEvents();
            QTest::qWait(200);
            modalWin.grabWindow().save(outDir + QStringLiteral("/ui_screenshot_preview_dark.png"));

            client.screenshot()->undoEdit();
            QVERIFY(!client.screenshot()->annotations()->hasShapes());
            client.screenshot()->resetEdits();
            QVERIFY(!client.screenshot()->canReset());
        }
    }

    void testScreenshotKeyCapturesFromAnyApp() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QImage picture(64, 48, QImage::Format_ARGB32);
        picture.fill(Qt::darkGreen);
        QVERIFY(picture.save(dir.filePath(QStringLiteral("picture.png"))));
        const auto installTool = [&dir](const QByteArray& body) {
            QFile tool(dir.filePath(QStringLiteral("spectacle")));
            QVERIFY(tool.open(QIODevice::WriteOnly | QIODevice::Truncate));
            tool.write("#!/bin/sh\n" + body + "\n");
            tool.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        };
        const QByteArray savedPath = qgetenv("PATH");
        qputenv("PATH", QFile::encodeName(dir.path()) + ':' + savedPath);
        const auto restorePath = qScopeGuard([&savedPath]() { qputenv("PATH", savedPath); });
        installTool("/bin/cp '" + QFile::encodeName(dir.filePath(QStringLiteral("picture.png"))) + "' \"$5\"");

        ZaloClient client;
        auto* shots = client.screenshot();
        const auto press = [&client](const char* token) { emit client.screenshotKey()->pressed(QString::fromLatin1(token)); };
        QSignalSpy raised(&client, &ZaloClient::windowActivationRequested);
        QSignalSpy notices(&client, &ZaloClient::notice);

        client.setLoggedInForTesting(false);
        press("signed-out");
        QVERIFY(!shots->busy());
        QCOMPARE(raised.count(), 1);
        QCOMPARE(notices.count(), 1);

        client.setLoggedInForTesting(true);
        press("first");
        QVERIFY(shots->busy());
        press("repeat");
        QCOMPARE(raised.count(), 1);
        QTRY_COMPARE(raised.count(), 2);
        QCOMPARE(raised.last().constFirst().toString(), QStringLiteral("first"));
        QVERIFY(shots->previewOpen() && !shots->busy());

        press("preview");
        QVERIFY(shots->previewOpen() && !shots->busy());
        QCOMPARE(raised.count(), 3);

        QVERIFY(client.currentConversationId().isEmpty());
        client.setLoggedInForTesting(false);
        shots->sendToChat();
        QCOMPARE(notices.count(), 2);
        QVERIFY(shots->previewOpen() && !client.ui()->showForwardModal());
        client.setLoggedInForTesting(true);
        shots->sendToChat();
        QVERIFY(client.ui()->showForwardModal());
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("screenshot"));
        QVERIFY(QFile::exists(client.ui()->forwardFilePath()));
        QFile::remove(client.ui()->forwardFilePath());
        client.ui()->closeForwardModal();
        QVERIFY(!shots->previewOpen());

        installTool("exit 1");
        press("cancelled");
        QVERIFY(shots->busy());
        QTRY_VERIFY(!shots->busy());
        QTest::qWait(50);
        QVERIFY(!shots->previewOpen());
        QCOMPARE(raised.count(), 3);

        client.appLock()->setPasscode("", "4321");
        client.appLock()->lock();
        press("locked");
        QVERIFY(!shots->busy());
        QCOMPARE(raised.count(), 4);
        QVERIFY(client.appLock()->unlock("4321"));
        QVERIFY(client.appLock()->removePasscode("4321"));
    }

    void testScreenshotPreviewProvider() {
        using Zalos::Core::Platform::ScreenshotPreviewProvider;
        using Zalos::Core::Platform::ScreenshotService;
        ScreenshotPreviewProvider provider;
        ScreenshotPreviewProvider::clear();
        QSize sz;
        QVERIFY(provider.requestImage(QStringLiteral("1"), &sz, QSize()).isNull());
        QVERIFY(!sz.isValid());

        QImage frame(320, 200, QImage::Format_ARGB32_Premultiplied);
        frame.fill(QColor(QStringLiteral("#3B82F6")));
        ScreenshotService svc;
        svc.captureFromImageForTesting(frame, QStringLiteral("region"));
        QVERIFY(svc.previewUrl().startsWith(QStringLiteral("image://screenshot/")));

        const QString id1 = svc.previewUrl().mid(QStringLiteral("image://screenshot/").size());
        const QImage loaded = provider.requestImage(id1, &sz, QSize());
        QCOMPARE(sz, QSize(320, 200));
        QCOMPARE(loaded.size(), QSize(320, 200));

        const QImage scaled = provider.requestImage(id1, &sz, QSize(160, 160));
        QCOMPARE(scaled.width(), 160);
        QCOMPARE(scaled.height(), 100);
        QCOMPARE(sz, scaled.size());

        const QString url1 = svc.previewUrl();
        svc.setStyledFrame(true);
        QVERIFY(svc.previewUrl() != url1);

        svc.closePreview();
        QVERIFY(svc.previewUrl().isEmpty());
        QVERIFY(provider.requestImage(id1, &sz, QSize()).isNull());
        QVERIFY(!sz.isValid());
    }

    void testPhotoStrokesFollowThePicture() {
        using Zalos::Core::Views::AnnotationCanvasItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString photo = dir.filePath(QStringLiteral("photo.png"));
        QImage base(800, 400, QImage::Format_RGB32);
        base.fill(Qt::white);
        QVERIFY(base.save(photo));

        QQuickWindow window;
        window.resize(900, 700);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const QSizeF full(400, 200);
        const QSizeF half(200, 100);
        const QPoint from(100, 50);
        const QPoint to(300, 150);
        const auto exported = [&](AnnotationCanvasItem& canvas, const QString& name) {
            QSignalSpy done(&canvas, &AnnotationCanvasItem::exportFinished);
            const QString path = dir.filePath(name);
            canvas.exportAnnotatedImage(QStringLiteral("save"), QUrl::fromLocalFile(photo).toString(), path);
            if (done.isEmpty() && !done.wait(5000)) return QImage();
            return done.first().at(3).toBool() ? QImage(path) : QImage();
        };
        const auto prepare = [&](AnnotationCanvasItem& canvas, const QString& tool) {
            canvas.setParentItem(window.contentItem());
            canvas.setSize(full);
            canvas.setStrokeColor(QStringLiteral("#FF0000"));
            canvas.setTool(tool);
            canvas.setAnnotating(true);
        };

        for (const QString& tool : {QStringLiteral("pen"), QStringLiteral("rect"), QStringLiteral("arrow")}) {
            AnnotationCanvasItem canvas;
            prepare(canvas, tool);
            QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(&window, to);
            QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, to);
            QCOMPARE(canvas.strokeCount(), 1);
            const QImage before = exported(canvas, tool + QStringLiteral("-before.png"));
            QCOMPARE(before.size(), base.size());
            QCOMPARE(before.pixelColor(200, 100), QColor(Qt::red));
            QCOMPARE(before.pixelColor(20, 380), QColor(Qt::white));

            canvas.setSize(half);
            QCOMPARE(exported(canvas, tool + QStringLiteral("-after.png")), before);

            canvas.undo();
            QCOMPARE(canvas.strokeCount(), 0);
            canvas.setSize(full);
            QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, from);
            canvas.setSize(half);
            QTest::mouseMove(&window, to / 2);
            QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, to / 2);
            QCOMPARE(canvas.strokeCount(), 1);
            QCOMPARE(exported(canvas, tool + QStringLiteral("-during.png")), before);
        }

        AnnotationCanvasItem canvas;
        prepare(canvas, QStringLiteral("text"));
        QSignalSpy asked(&canvas, &AnnotationCanvasItem::textRequested);
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, from);
        QCOMPARE(asked.count(), 1);
        canvas.addText(QStringLiteral("   "));
        QCOMPARE(canvas.strokeCount(), 0);
        canvas.addText(QStringLiteral("Fixture"));
        QCOMPARE(canvas.strokeCount(), 1);
        const QImage text = exported(canvas, QStringLiteral("text-before.png"));
        QVERIFY(!text.isNull());
        canvas.setSize(half);
        QCOMPARE(exported(canvas, QStringLiteral("text-after.png")), text);
        canvas.clearStrokes();
        QCOMPARE(canvas.strokeCount(), 0);

        canvas.setTool(QStringLiteral("rect"));
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, QPoint(20, 20));
        QTest::mouseMove(&window, QPoint(80, 60));
        canvas.setAnnotating(false);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(80, 60));
        QCOMPARE(canvas.strokeCount(), 0);
        QVERIFY(!canvas.drawing());
        QCOMPARE(canvas.acceptedMouseButtons(), Qt::MouseButtons(Qt::NoButton));
    }

    void testScreenshotRegionIsDraggedOnTheCanvas() {
        using Zalos::Core::Views::AnnotationCanvasItem;
        QImage frame(320, 200, QImage::Format_ARGB32_Premultiplied);
        frame.fill(QColor(QStringLiteral("#3B82F6")));
        Zalos::Core::Platform::ScreenshotService service;
        service.captureFromImageForTesting(frame, QStringLiteral("window"));

        QQuickWindow window;
        window.resize(640, 400);
        window.setColor(Qt::white);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        AnnotationCanvasItem canvas;
        canvas.setParentItem(window.contentItem());
        canvas.setSize(QSizeF(640, 400));
        canvas.setTool(QStringLiteral("none"));
        canvas.setScreenshot(&service);
        QVERIFY(!canvas.drawing());

        const auto drag = [&window](const QPoint& from, const QPoint& to) {
            QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, from);
            QTest::mouseMove(&window, to);
            QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, to);
        };
        canvas.setTool(QStringLiteral("mosaic"));
        QVERIFY(canvas.drawing());
        drag(QPoint(64, 40), QPoint(192, 120));
        QCOMPARE(service.mosaicCount(), 1);
        QCOMPARE(canvas.tool(), QStringLiteral("mosaic"));

        canvas.setTool(QStringLiteral("rect"));
        drag(QPoint(64, 40), QPoint(192, 120));
        QVERIFY(service.annotations()->hasShapes());
        QCOMPARE(canvas.strokeCount(), 0);
        canvas.undo();
        QVERIFY(!service.annotations()->hasShapes());
        QCOMPARE(service.mosaicCount(), 1);

        canvas.setTool(QStringLiteral("crop"));
        drag(QPoint(100, 100), QPoint(104, 104));
        QVERIFY(!service.hasCrop());
        QCOMPARE(canvas.tool(), QStringLiteral("crop"));

        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, QPoint(160, 100));
        QTest::mouseMove(&window, QPoint(480, 300));
        const QImage shown = window.grabWindow();
        QVERIFY(!shown.isNull());
        const auto grayAt = [&shown](double x, double y) {
            return qGray(shown.pixel(int(x * shown.width()), int(y * shown.height())));
        };
        QVERIFY(grayAt(0.05, 0.05) < 140);
        QVERIFY(grayAt(0.95, 0.95) < 140);
        QVERIFY(grayAt(0.5, 0.5) > 200);
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(480, 300));
        QVERIFY(service.hasCrop());
        QVERIFY(qAbs(service.imageWidth() - 160) <= 2);
        QVERIFY(qAbs(service.imageHeight() - 100) <= 2);
        QCOMPARE(canvas.tool(), QStringLiteral("none"));
        QVERIFY(!canvas.drawing());
    }

    void testImageViewerRetryAndLazyParts() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString present = dir.filePath(QStringLiteral("present.png"));
        QImage picture(120, 80, QImage::Format_RGB32);
        picture.fill(Qt::yellow);
        QVERIFY(picture.save(present));
        const auto item = [](const QString& path) {
            const QString url = QUrl::fromLocalFile(path).toString();
            return QVariant(QVariantMap{{QStringLiteral("url"), url}, {QStringLiteral("thumb"), url}});
        };

        Zalos::Core::Platform::ThemeManager theme;
        ZaloClient client;
        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        auto* state = engine.singletonInstance<Zalos::Core::Views::ImageViewerState*>("Zalos", "ImageViewerState");
        QVERIFY(state != nullptr);
        state->show(QVariantList{item(dir.filePath(QStringLiteral("absent.png"))), item(present)}, 0);

        QQmlComponent component(&engine);
        component.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ImageViewer"));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QQuickWindow window;
        window.resize(960, 720);
        std::unique_ptr<QObject> object(component.create());
        auto* viewer = qobject_cast<QQuickItem*>(object.get());
        QVERIFY(viewer != nullptr);
        viewer->setParentItem(window.contentItem());
        viewer->setSize(QSizeF(window.width(), window.height()));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const auto child = [viewer](const char* name) { return viewer->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerRetryButton") != nullptr, 3000);
        QVERIFY(QMetaObject::invokeMethod(viewer, "retryCurrentMedia"));
        state->setIndex(1);
        auto* still = child("viewerStillPhoto");
        QVERIFY(still != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(still->property("paintedWidth").toReal() > 0, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerRetryButton") == nullptr, 2000);

        auto* preview = child("viewerPreviewPhoto");
        auto* notice = child("viewerPreviewNotice");
        QVERIFY(preview != nullptr && notice != nullptr);
        QVERIFY(!preview->isVisible() && !notice->isVisible());
        const QString gone = QUrl::fromLocalFile(dir.filePath(QStringLiteral("gone.png"))).toString();
        const QString small = QUrl::fromLocalFile(present).toString();
        state->show(QVariantList{QVariantMap{{QStringLiteral("url"), gone}, {QStringLiteral("thumb"), small}}, item(present)}, 0);
        QTRY_VERIFY_WITH_TIMEOUT(preview->isVisible() && preview->property("paintedWidth").toReal() > 0, 3000);
        QVERIFY(notice->isVisible());
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerRetryButton") != nullptr, 2000);
        QCOMPARE(state->currentUrl(), gone);
        TestSupport::waitForUiSettled(&window, 200);
        const QRectF shownNotice = notice->mapRectToItem(viewer, QRectF(0, 0, notice->width(), notice->height()));
        QVERIFY(shownNotice.top() > viewer->height() / 2 && shownNotice.bottom() <= viewer->height());
        window.grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_viewer_preview.png"));
        state->setIndex(1);
        QTRY_VERIFY_WITH_TIMEOUT(!preview->isVisible() && !notice->isVisible(), 3000);
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerRetryButton") == nullptr, 2000);

        QVERIFY(child("imageViewerMultiFlick") == nullptr);
        state->toggleSelected(0);
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerMultiFlick") != nullptr, 1000);
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerMultiFlick")->width() > 100, 1000);
        state->clearSelection();
        QTRY_VERIFY_WITH_TIMEOUT(child("imageViewerMultiFlick") == nullptr, 1000);
    }

    void memoryTuningAndViewOwnership() {
        Zalos::Core::configureAllocator();

        const bool hadVar = qEnvironmentVariableIsSet("QV4_GC_MAX_HEAP_SIZE");
        const QByteArray prevVal = qgetenv("QV4_GC_MAX_HEAP_SIZE");

        qunsetenv("QV4_GC_MAX_HEAP_SIZE");
        Zalos::Core::configureJsHeapLimit();
        QCOMPARE(qgetenv("QV4_GC_MAX_HEAP_SIZE"), QByteArrayLiteral("32"));

        qputenv("QV4_GC_MAX_HEAP_SIZE", QByteArrayLiteral("64"));
        Zalos::Core::configureJsHeapLimit();
        QCOMPARE(qgetenv("QV4_GC_MAX_HEAP_SIZE"), QByteArrayLiteral("64"));

        if (hadVar) {
            qputenv("QV4_GC_MAX_HEAP_SIZE", prevVal);
        } else {
            qunsetenv("QV4_GC_MAX_HEAP_SIZE");
        }

        Zalos::Core::decayProcessHeap();
        Zalos::Core::trimProcessHeap();

        Zalos::Core::Views::ImageViewerEntries entries;
        entries.assignDrawing(QStringLiteral("file:///tmp/a.png"));
        auto* entry = entries.at(0);
        QVERIFY(entry != nullptr);
        QCOMPARE(entry->parent(), &entries);
        QCOMPARE(QJSEngine::objectOwnership(entry), QJSEngine::CppOwnership);

        Zalos::Core::Platform::ShortcutMap shortcutMap;
        Zalos::Core::Views::ShortcutLayout shortcutLayout;
        shortcutLayout.setShortcuts(&shortcutMap);
        auto* group = shortcutLayout.groupAt(0);
        QVERIFY(group != nullptr);
        QCOMPARE(group->parent(), &shortcutLayout);
        QCOMPARE(QJSEngine::objectOwnership(group), QJSEngine::CppOwnership);

        Zalos::Core::Views::BankAccountListView bankAccounts;
        bankAccounts.apply({QVariantMap{{QStringLiteral("accountId"), 1}}});
        auto* acct = bankAccounts.at(0);
        QVERIFY(acct != nullptr);
        QCOMPARE(acct->parent(), &bankAccounts);
        QCOMPARE(QJSEngine::objectOwnership(acct), QJSEngine::CppOwnership);
    }

    void testWindowStateFitsTheScreens() {
        using Zalos::Core::Platform::WindowStateKeeper;
        using State = WindowStateKeeper::SavedState;
        const QList<WindowStateKeeper::ScreenArea> screens{{QRect(0, 0, 1920, 1080), QRect(0, 40, 1920, 1040)},
                                                           {QRect(1920, 0, 1280, 720), QRect(1920, 0, 1280, 720)}};
        const auto fit = [&screens](const QRect& rect, bool hasPosition) {
            return WindowStateKeeper::fitToScreens(State{rect, hasPosition, false}, screens);
        };
        QCOMPARE(fit(QRect(100, 100, 900, 700), true).rect, QRect(100, 100, 900, 700));
        QCOMPARE(fit(QRect(100, 0, 900, 700), true).rect, QRect(100, 40, 900, 700));
        QCOMPARE(fit(QRect(2000, 10, 1000, 900), true).rect, QRect(2000, 0, 1000, 720));
        QCOMPARE(fit(QRect(9000, 9000, 900, 700), true).rect, QRect(1020, 380, 900, 700));
        QCOMPARE(fit(QRect(0, 40, 100, 100), true).rect.size(), QSize(480, 440));
        QCOMPARE(fit(QRect(-1, -1, 5000, 5000), false).rect.size(), QSize(1920, 1040));
        QVERIFY(!fit(QRect(-1, -1, 900, 700), false).hasPosition);
        QVERIFY(!WindowStateKeeper::fitToScreens(State{QRect(5, 5, 900, 700), true, true}, {}).hasPosition);
        QVERIFY(WindowStateKeeper::fitToScreens(State{QRect(5, 5, 900, 700), true, true}, screens).maximized);
    }

    void testWindowStateSavesOnlyTheNormalSize() {
        using Zalos::Core::Platform::WindowStateKeeper;
        QSettings().remove(QStringLiteral("window"));
        const auto cleanup = qScopeGuard([]() { QSettings().remove(QStringLiteral("window")); });
        const QRect normal(30, 40, 900, 700);
        WindowStateKeeper::save(normal, QWindow::Windowed);
        QCOMPARE(WindowStateKeeper::load().rect, normal);
        QVERIFY(!WindowStateKeeper::load().maximized);
        WindowStateKeeper::save(QRect(0, 0, 1920, 1080), QWindow::Maximized);
        QCOMPARE(WindowStateKeeper::load().rect, normal);
        QVERIFY(WindowStateKeeper::load().maximized);
        for (const auto skipped : {QWindow::Minimized, QWindow::Hidden, QWindow::FullScreen}) {
            WindowStateKeeper::save(QRect(1, 2, 500, 500), skipped);
            QCOMPARE(WindowStateKeeper::load().rect, normal);
            QVERIFY(WindowStateKeeper::load().maximized);
        }
        WindowStateKeeper::save(QRect(1, 2, 0, 0), QWindow::Windowed);
        QCOMPARE(WindowStateKeeper::load().rect, normal);
        QVERIFY(!WindowStateKeeper::load().maximized);
    }

    void testWindowStateReturnsToTheRightVisibility() {
        using Zalos::Core::Platform::WindowStateKeeper;
        constexpr auto automatic = QWindow::AutomaticVisibility;
        QCOMPARE(WindowStateKeeper::activationTarget(QWindow::Hidden, QWindow::Maximized, QWindow::Windowed), QWindow::Maximized);
        QCOMPARE(WindowStateKeeper::activationTarget(QWindow::Hidden, automatic, QWindow::Maximized), automatic);
        QCOMPARE(WindowStateKeeper::activationTarget(QWindow::Minimized, automatic, QWindow::FullScreen), QWindow::FullScreen);
        QCOMPARE(WindowStateKeeper::activationTarget(QWindow::Minimized, automatic, QWindow::Windowed), QWindow::Windowed);
        QCOMPARE(WindowStateKeeper::activationTarget(QWindow::Maximized, automatic, QWindow::Windowed), QWindow::Maximized);
        QCOMPARE(WindowStateKeeper::screenshotTarget(QWindow::Hidden, QWindow::FullScreen, QWindow::Windowed), QWindow::FullScreen);
        QCOMPARE(WindowStateKeeper::screenshotTarget(QWindow::Maximized, automatic, QWindow::Windowed), QWindow::Maximized);
        QCOMPARE(WindowStateKeeper::screenshotTarget(QWindow::Minimized, automatic, QWindow::Maximized), QWindow::Maximized);
    }

    void testTextUtilsNextHourMs() {
        Zalos::Core::Platform::TextUtils utils;
        const auto at = [](int hour, int minute) { return double(QDateTime(QDate(2026, 5, 4), QTime(hour, minute)).toMSecsSinceEpoch()); };
        QCOMPARE(utils.nextHourLabel(18, at(10, 30), false), QStringLiteral("18:00 hôm nay"));
        QCOMPARE(utils.nextHourLabel(18, at(18, 0), false), QStringLiteral("18:00 ngày mai"));
        QCOMPARE(utils.nextHourLabel(8, at(10, 30), true), QStringLiteral("8:00 AM tomorrow"));
        QCOMPARE(utils.nextHourLabel(18, at(10, 30), true), QStringLiteral("6:00 PM today"));
        QVERIFY(utils.nextHourLabel(24, at(10, 30), true).isEmpty());
        QCOMPARE(utils.schedulePresets(at(10, 30), false),
                 QStringList({QStringLiteral("Sau 15 phút"), QStringLiteral("Sau 1 giờ"), QStringLiteral("18:00 hôm nay"), QStringLiteral("08:00 ngày mai")}));
        QCOMPARE(utils.schedulePresets(at(10, 30), true).first(), QStringLiteral("In 15 minutes"));
        const double quarter = utils.schedulePresetMs(0) - utils.nowMs();
        QVERIFY(quarter > 890000 && quarter <= 900000);
        QCOMPARE(utils.schedulePresetMs(2), utils.nextHourMs(18));
        QCOMPARE(utils.schedulePresetMs(4), -1.0);
        QCOMPARE(utils.nextHourMs(-1), -1.0);
        QCOMPARE(utils.nextHourMs(24), -1.0);
        for (const int hour : {0, 8, 18, 23}) {
            const double before = utils.nowMs();
            const double ms = utils.nextHourMs(hour);
            QVERIFY(ms > before);
            QVERIFY(ms - before <= 25.0 * 3600000.0);
            const QDateTime when = QDateTime::fromMSecsSinceEpoch(qint64(ms));
            QCOMPARE(when.time().minute(), 0);
            QCOMPARE(when.time().second(), 0);
            QCOMPARE(when.time().hour(), hour);
            QVERIFY(when.date() == QDate::currentDate() || when.date() == QDate::currentDate().addDays(1));
        }
    }
};

int runPlatformTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testShellCommandsFollowTheState",
                                         "testExpiredMediaRunKeepsHoverActions",
                                         "testIdleTrimRunsOncePerQuietSpell"};
    return runShardedSuite<TestSystemPlatform>(argc, argv, shard, shards, heavy);
}

#include "test_system_platform.moc"
