#include "test_system_support.h"
#include "core/network/link_opener.h"
#include "core/views/social_views.h"
#include "core/offline/offline_store.h"
#include "core/platform/system_tray.h"
#include "core/call/call_wire.h"
#include "multimedia_support.h"
#include "core/network/zalo_crypto.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/network/bank_accounts.h"
#include "core/network/bank_catalog.h"
#include "core/call/call_bridge.h"
#include "core/call/call_capture.h"
#include "core/call/camera_sender.h"
#include "core/platform/desktop_notifications.h"
#include "core/call/group_call_tiles.h"
#include "core/call/h264_codec.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/language.h"
#include "core/call/portal_screen_cast.h"
#include "core/media/z_video_frame.h"
#include <QProcess>
#include <QProcessEnvironment>
#include "core/network/reaction_board.h"
#include "core/platform/render_profile.h"
#include "core/network/zalo_session.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/network/zalo_api_client.h"
#include "core/paint/drawn_item.h"
#include "test_settle.h"
#include "core/call/call_texts.h"
#include "core/call/call_video_feed.h"
#include "core/base/app_settings.h"
#include "core/platform/text_utils.h"
#include "core/platform/vulkan_probe.h"
#include "network/error_catalog.h"
#include "test_support_loopback.h"
#include "test_support_ws.h"
#include <QRandomGenerator>

namespace {

QByteArray imageToI420(const QImage& source, QSize size) {
    QByteArray out;
    return imageToI420Into(source, size, out) ? out : QByteArray();
}

QByteArray frameToI420(const Zalos::Core::Media::ZVideoFrame& source, QSize size) {
    QByteArray out;
    return frameToI420Into(source, size, out) ? out : QByteArray();
}

}

class TestSystemCall : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testSystemAccountThreadsHideCallAndGroupActions() {
        ZaloClient client;
        client.setMyUidForTesting("u-sys-me");
        const QStringList systemNames{"Zalo", "Zalo Video", "Zalo Bảo Mật", "ZaloPay", "Thời Tiết", "zBusiness"};
        for (int i = 0; i < systemNames.size(); ++i) {
            const QString id = QStringLiteral("u-sys-%1").arg(i);
            client.selectConversation(id, systemNames.at(i), "");
            QVERIFY2(client.currentConversationIsOfficial(), qPrintable(systemNames.at(i)));
            QVERIFY2(!client.currentConversationCanCall(), qPrintable(systemNames.at(i)));
            QVERIFY2(!client.currentConversationCanCreateGroup(), qPrintable(systemNames.at(i)));
        }
        client.selectConversation("u-sys-friend", "Fixture Friend", "");
        QVERIFY(!client.currentConversationIsOfficial());
        QVERIFY(client.currentConversationCanCall());
        QVERIFY(client.currentConversationCanCreateGroup());
        client.applyGroupInfoForTesting(QJsonObject{{"g-sys-group", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 3}}}});
        client.selectConversation("g-sys-group", "Fixture Group", "");
        QVERIFY(client.currentConversationIsGroup());
        QVERIFY(!client.currentConversationIsOfficial());
        QVERIFY(client.currentConversationCanCall());
        client.selectConversation("u-sys-docs", "My Documents", "");
        QVERIFY(client.currentConversationIsCloud());
        QVERIFY(!client.currentConversationCanCall());
        QVERIFY(!client.currentConversationCanCreateGroup());
    }

    void testVulkanCrashOrAbsenceFallsBackToSoftware() {
        namespace RG = Zalos::Core::Platform::RenderGuard;
        using RP = Zalos::Core::Platform::RenderProfile;
        QSettings s;
        for (const char* k : {"render/hardwareAcceleration", "render/hardwareFailed", "render/vulkanBroken",
                              "render/vulkanNotice", "render/pending", "render/backend"}) s.remove(k);
        s.sync();
        RG::setHardwareAccelerationEnabled(true);
        RG::setBackendChoice(QStringLiteral("vulkan"));
        QCOMPARE(RG::backendChoice(), QStringLiteral("vulkan"));
        const QString marker = RG::crashMarkerPath();
        QVERIFY(!marker.isEmpty());
        QDir().mkpath(QFileInfo(marker).absolutePath());
        {
            QFile f(marker);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("vulkan\n");
        }
        QVERIFY(RG::vulkanFailedBefore());
        QVERIFY(!QFile::exists(marker));
        QVERIFY(!RG::hardwareAccelerationEnabled());
        QCOMPARE(RG::lastFailure(), QStringLiteral("vulkan"));
        QCOMPARE(RG::backendChoice(), QStringLiteral("opengl"));
        RP::Inputs in = RP::probeSystem();
        in.hasRenderNode = true;
        in.qtHasVulkan = true;
        QCOMPARE(RP::decide(in).backend, RP::Backend::Software);
        QCOMPARE(RG::takeVulkanNotice(), QStringLiteral("crash"));
        QVERIFY(RG::takeVulkanNotice().isEmpty());

        RG::setHardwareAccelerationEnabled(true);
        s.remove("render/vulkanBroken");
        s.sync();
        {
            QFile f(marker);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("opengl\n");
        }
        QVERIFY(!RG::vulkanFailedBefore());
        QVERIFY(!QFile::exists(marker));
        QVERIFY(!RG::hardwareAccelerationEnabled());
        QCOMPARE(RG::lastFailure(), QStringLiteral("opengl"));
        QCOMPARE(RG::takeVulkanNotice(), QStringLiteral("crash"));
        QVERIFY(!RP::probeSystem().hardwareAcceleration);

        RG::setHardwareAccelerationEnabled(true);
        RG::setBackendChoice(QStringLiteral("vulkan"));
        QVERIFY(!RG::vulkanFailedBefore());
        RG::recordVulkanUnavailable();
        QVERIFY(!RG::hardwareAccelerationEnabled());
        QCOMPARE(RG::backendChoice(), QStringLiteral("opengl"));
        QCOMPARE(RG::takeVulkanNotice(), QStringLiteral("unavailable"));
        RG::setHardwareAccelerationEnabled(true);
        RG::setBackendChoice(QStringLiteral("vulkan"));
        QVERIFY(!RG::vulkanFailedBefore());
        {
            Zalos::Core::Network::ZaloClient client;
            QCOMPARE(client.render()->backendChoice(), QStringLiteral("vulkan"));
            QVERIFY(!client.render()->restartRequired());
            client.render()->setBackendChoice(QStringLiteral("bogus"));
            QCOMPARE(client.render()->backendChoice(), QStringLiteral("opengl"));
            QVERIFY(client.render()->restartRequired());
            QCOMPARE(client.render()->vulkanSupport(), 0);
            client.render()->probeVulkanSupport();
            QCOMPARE(client.render()->vulkanSupport(), -1);
            QCOMPARE(client.render()->vulkanIssue(), 4);
            client.render()->setBackendChoice(QStringLiteral("vulkan"));
            client.render()->finishVulkanProbeForTesting(4);
            QCOMPARE(client.render()->backendChoice(), QStringLiteral("vulkan"));
            client.render()->finishVulkanProbeForTesting(1);
            QCOMPARE(client.render()->vulkanIssue(), 1);
            QCOMPARE(client.render()->backendChoice(), QStringLiteral("opengl"));
            client.render()->finishVulkanProbeForTesting(0);
            QCOMPARE(client.render()->vulkanSupport(), 1);
            using Zalos::Core::Platform::VulkanProbe::Issue;
            for (const Issue issue : {Issue::None, Issue::LoaderMissing, Issue::DriverMissing, Issue::NoCapableGpu}) {
                QCOMPARE(Zalos::Core::Platform::VulkanProbe::issueFromExitCode(Zalos::Core::Platform::VulkanProbe::exitCodeFor(issue)), issue);
            }
            QCOMPARE(Zalos::Core::Platform::VulkanProbe::issueFromExitCode(139), Issue::CheckFailed);
        }
        for (const char* k : {"render/hardwareAcceleration", "render/hardwareFailed", "render/vulkanBroken",
                              "render/vulkanNotice", "render/pending", "render/backend"}) s.remove(k);
        s.sync();
    }

    void testRenderGuardRemembersVulkanFailure() {
        namespace RG = Zalos::Core::Platform::RenderGuard;
        using RP = Zalos::Core::Platform::RenderProfile;
        QSettings s;
        s.remove("render/vulkanBroken");
        RG::markAttempt(RP::Backend::Vulkan);
        RG::markFirstFrame();
        QVERIFY(!RG::vulkanFailedBefore());
        RG::markAttempt(RP::Backend::Vulkan);
        QVERIFY(RG::vulkanFailedBefore());
        QVERIFY(RG::vulkanFailedBefore());
        s.setValue("render/guardVersion", 1);
        s.setValue("render/vulkanBroken", true);
        s.sync();
        QVERIFY(!RG::vulkanFailedBefore());
        s.sync();
        QCOMPARE(s.value("render/guardVersion").toInt(), 3);
        s.remove("render/vulkanBroken");
        s.remove("render/pending");
        s.remove("render/guardVersion");
        s.remove("render/hardwareFailed");
    }

    void testGroupCallTilesKeepTheirRoles() {
        const Zalos::Core::Call::GroupCallTileModel tiles;
        const QHash<int, QByteArray> names = tiles.roleNames();
        QByteArrayList ordered;
        for (int role = Qt::UserRole + 1; names.contains(role); ++role) ordered.append(names.value(role));
        QCOMPARE(ordered.size(), names.size());
        QCOMPARE(ordered.join(' '), QByteArray("sid name avatar hasVideo camOff shared memberState muted stripIndex speaking"));
    }

    void testCallBridgeDefersMediaDevices() {
        using Zalos::Core::Call::CallBridge;
        CallBridge bridge(nullptr);
        QCOMPARE(bridge.devices()->revision(), 0);
        bridge.devices()->refresh();
        QCOMPARE(bridge.devices()->revision(), 0);
    }

    void testCameraPresenceFollowsDeviceScan() {
        using Zalos::Core::Call::CallBridge;
        using Zalos::Core::Call::CallCapture;
        using Zalos::Core::Call::CallDevices;
        using Zalos::Core::Call::CameraSender;
        CallBridge bridge(nullptr);
        CallCapture* capture = bridge.capture();
        const bool plugged = CameraSender::cameraAvailable();
        const bool encoder = CameraSender::encoderAvailable();
        QCOMPARE(capture->cameraAvailable(), encoder && plugged);

        emit bridge.devices()->camerasScanned(false);
        QVERIFY(!capture->cameraAvailable());
        QSignalSpy changed(capture, &CallCapture::stateChanged);
        emit bridge.devices()->camerasScanned(true);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(capture->cameraAvailable(), encoder);
        emit bridge.devices()->camerasScanned(true);
        QCOMPARE(changed.count(), 1);

        emit bridge.devices()->camerasScanned(!plugged);
        capture->setCamera(false);
        QCOMPARE(capture->cameraAvailable(), encoder && plugged);
        emit bridge.devices()->camerasScanned(!plugged);
        capture->prepareCall(true);
        QCOMPARE(capture->cameraAvailable(), encoder && plugged);
        QCOMPARE(capture->cameraOn(), encoder && plugged);
        emit bridge.devices()->camerasScanned(!plugged);
        QSignalSpy scanned(bridge.devices(), &CallDevices::camerasScanned);
        bridge.devices()->refresh();
        QTRY_COMPARE_WITH_TIMEOUT(scanned.count(), 1, 5000);
        QCOMPARE(scanned.first().first().toBool(), plugged);
        QCOMPARE(capture->cameraAvailable(), encoder && plugged);
    }

    void testCallDeviceHelpersMapSelection() {
        using Zalos::Core::Call::CallBridge;
        CallBridge bridge(nullptr);
        bridge.devices()->setForTesting(
            QVariantList{QVariantMap{{"id", "mic-a"}, {"name", "Mic A"}}, QVariantMap{{"id", "mic-b"}, {"name", "Mic B"}}},
            QVariantList{QVariantMap{{"id", "spk-a"}, {"name", "Speaker A"}}}, QVariantList{});
        const QStringList mics = bridge.devices()->labels(QStringLiteral("mic"), QStringLiteral("Default"));
        QCOMPARE(mics.size(), qsizetype(3));
        QCOMPARE(mics.at(0), QStringLiteral("Default"));
        QCOMPARE(mics.at(2), QStringLiteral("Mic B"));
        QCOMPARE(bridge.devices()->labels(QStringLiteral("camera"), QStringLiteral("Auto")).size(), qsizetype(1));
        QCOMPARE(bridge.devices()->indexOf(QStringLiteral("mic"), QStringLiteral("mic-b")), 2);
        QCOMPARE(bridge.devices()->indexOf(QStringLiteral("mic"), QStringLiteral("missing")), 0);
        QCOMPARE(bridge.devices()->indexOf(QStringLiteral("mic"), QString()), 0);
        QCOMPARE(bridge.devices()->idAt(QStringLiteral("mic"), 1), QStringLiteral("mic-a"));
        QCOMPARE(bridge.devices()->idAt(QStringLiteral("mic"), 0), QString());
        QCOMPARE(bridge.devices()->idAt(QStringLiteral("mic"), 3), QString());
        QCOMPARE(bridge.devices()->idAt(QStringLiteral("speaker"), 1), QStringLiteral("spk-a"));
        QVERIFY(bridge.devices()->revision() > 0);
    }

    void testCallNoiseSuppressionPersistsAndReachesEngine() {
        using Zalos::Core::Call::CallBridge;
        const QString key = QStringLiteral("call/noiseSuppression");
        Zalos::Core::AppSettings::removeKey(key);
        qunsetenv("ZCALL_NOISE_SUPPRESSION");
        const auto action = [](bool on) { return QJsonObject{{"action", "noiseSuppression"}, {"on", on}}; };
        CallBridge bridge(nullptr);
        bridge.recordUiActionsForTesting();
        auto* devices = bridge.devices();
        QVERIFY(!devices->noiseSuppression());
        devices->sendSelection();
        QCOMPARE(bridge.sentUiActionsForTesting().last(), action(false));
        devices->setNoiseSuppression(true);
        QCOMPARE(bridge.sentUiActionsForTesting().last(), action(true));
        CallBridge reopened(nullptr);
        QVERIFY(reopened.devices()->noiseSuppression());

        bridge.injectUiLineForTesting(R"({"type":"state","phase":"connected","noiseSuppressionAvailable":false})");
        QVERIFY(!devices->noiseSuppressionAvailable());
        const qsizetype sent = bridge.sentUiActionsForTesting().size();
        devices->setNoiseSuppression(false);
        QCOMPARE(bridge.sentUiActionsForTesting().size(), sent);
        QVERIFY(devices->noiseSuppression());
        devices->resetMic();
        QVERIFY(devices->noiseSuppressionAvailable());
        devices->setNoiseSuppression(false);
        QCOMPARE(bridge.sentUiActionsForTesting().last(), action(false));
        QVERIFY(!Zalos::Core::AppSettings::readBool(key, true));
        Zalos::Core::AppSettings::removeKey(key);
    }

    void testCallBridgeFraming() {
        using Zalos::Core::Call::CallBridge;
        const QByteArray key(16, char(0x11));
        const QByteArray expected =
            "3acf70e766113e07d5ea0729112dd8b1f8d784fb418d278748b21eea249ada7d8f07b224bc8af36337b7e2710aa78da49a"
            "d9e6546bc743083349e9f8ad291c38$";
        QJsonObject frame{{"type", "update"}, {"command", "native-ready"}, {"data", QJsonObject()}};
        QByteArray jsFrame = expected;
        Zalos::Core::Call::CallWire::FrameChunks none;
        const QList<QJsonObject> fromJs = CallWire::decodeFrames(jsFrame, key, &none);
        QCOMPARE(fromJs.size(), 1);
        QCOMPARE(fromJs.first(), frame);
        QByteArray ours = CallWire::encodeFrame(frame, key);
        QCOMPARE(CallWire::decodeFrames(ours, key, &none).value(0), frame);

        QJsonObject big{{"type", "control"}, {"data", QJsonObject{{"blob", QString(6000, QChar('x'))}}}};
        QByteArray buffer = CallWire::encodeFrame(big, key) + expected.left(20);
        Zalos::Core::Call::CallWire::FrameChunks chunks;
        QList<QJsonObject> frames = CallWire::decodeFrames(buffer, key, &chunks);
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.first().value("data").toObject().value("blob").toString().size(), 6000);
        buffer += expected.mid(20);
        frames = CallWire::decodeFrames(buffer, key, &chunks);
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.first().value("command").toString(), QString("native-ready"));
    }

    void testQueuePagingFallbacksAndSeenTargets() {
        QJsonValue requested;
        int chained = 0;
        for (int page = 0; page < 30; ++page) {
            const QJsonObject data{{"more", 1}, {"lastActionId", QString::number(300 + page)}};
            const QJsonObject next = ZaloSession::nextPullPage(data, 603, 1, requested);
            QVERIFY(!next.isEmpty());
            requested = next.value("lastId");
            ++chained;
        }
        QCOMPARE(chained, 30);
        QCOMPARE(requested.toString(), QString("329"));
        QVERIFY(ZaloSession::nextPullPage({{"more", 1}, {"lastActionId", "329"}}, 603, 1, QJsonValue("329")).isEmpty());
        QVERIFY(!ZaloSession::nextPullPage({{"more", 1}, {"lastActionId", "329"}}, 603, 1, QJsonValue("328")).isEmpty());

        QVERIFY(!ZaloSession::nextPullPage({{"more", true}, {"lastActionId", "400"}}, 603, 1).isEmpty());
        QVERIFY(!ZaloSession::nextPullPage({{"more", "1"}, {"lastActionId", "401"}}, 603, 1).isEmpty());
        QVERIFY(!ZaloSession::nextPullPage({{"more", "true"}, {"lastActionId", "402"}}, 603, 1).isEmpty());
        QVERIFY(ZaloSession::nextPullPage({{"more", "0"}, {"lastActionId", "403"}}, 603, 1).isEmpty());
        QVERIFY(ZaloSession::nextPullPage({{"more", false}, {"lastActionId", "404"}}, 603, 1).isEmpty());

        const QJsonObject history{{"more", 1}, {"msgs", QJsonArray{QJsonObject{{"msgId", "5001"}}, QJsonObject{{"msgId", "5002"}}}}};
        QCOMPARE(ZaloSession::nextPullPage(history, 510, 1).value("lastId").toString(), QString("5002"));
        QCOMPARE(ZaloSession::nextPullPage({{"more", 1}, {"msgs", QJsonArray{QJsonObject{{"msgId", 5003}}}}}, 510, 1)
                     .value("lastId").toString(), QString("5003"));
        QVERIFY(ZaloSession::nextPullPage({{"more", 1}}, 510, 1).isEmpty());

        const auto direct = ZaloSession::seenTargetOf({{"idTo", "u-seen-me"}, {"uidFrom", "u-seen-peer"},
                                                       {"msgId", "0"}, {"realMsgId", "7701"}}, "u-seen-me");
        QCOMPARE(direct.first, QStringLiteral("u-seen-peer"));
        QCOMPARE(direct.second, QStringLiteral("7701"));
        const auto plain = ZaloSession::seenTargetOf({{"idTo", "u-seen-peer"}, {"msgId", "7702"}}, "u-seen-me");
        QCOMPARE(plain.first, QStringLiteral("u-seen-peer"));
        QCOMPARE(plain.second, QStringLiteral("7702"));
    }

    void testSocketQueuesAndFailoverRules() {
        const QJsonObject auth{{"error_code", 0},
            {"data", QJsonObject{
                {"ctrl_qCmds", QJsonArray{QJsonObject{{"cmd", 603}, {"subCmd", 1}}, QJsonObject{{"cmd", 610}, {"subCmd", 1}}}},
                {"qCmds", QJsonArray{QJsonObject{{"cmd", 510}, {"subCmd", 1}}, QJsonObject{{"cmd", 603}, {"subCmd", 1}}}}}}};
        const auto queues = ZaloSession::queuesFromAuth(auth);
        QCOMPARE(queues.size(), 3);
        QCOMPARE(queues.at(0), qMakePair(603, 1));
        QCOMPARE(queues.at(2), qMakePair(510, 1));
        QVERIFY(ZaloSession::queuesFromAuth(QJsonObject()).isEmpty());

        const QJsonObject status{{"603_1", QJsonObject{{"lastId", "70"}, {"ids", QJsonArray{"a", "b"}}}}};
        QJsonObject next = ZaloSession::nextPullPage({{"more", 1}, {"lastActionId", "77"}, {"queueStatus", status}}, 603, 1);
        QCOMPARE(next.value("first").toBool(true), false);
        QCOMPARE(next.value("lastId").toString(), QString("77"));
        QCOMPARE(next.value("preIds").toArray().size(), 2);
        next = ZaloSession::nextPullPage({{"more", 1}, {"queueStatus", status}}, 603, 1);
        QCOMPARE(next.value("lastId").toString(), QString("70"));
        QVERIFY(ZaloSession::nextPullPage({{"more", 0}, {"queueStatus", status}}, 603, 1).isEmpty());
        QVERIFY(ZaloSession::nextPullPage({{"more", 1}}, 603, 1).isEmpty());

        QVERIFY(ZaloSession::isFailoverError(QNetworkReply::HostNotFoundError, 0));
        QVERIFY(ZaloSession::isFailoverError(QNetworkReply::ContentNotFoundError, 404));
        QVERIFY(!ZaloSession::isFailoverError(QNetworkReply::NoError, 200));
        QVERIFY(!ZaloSession::isFailoverError(QNetworkReply::ContentAccessDenied, 403));

        const QJsonArray ctrls{
            QJsonObject{{"actionId", "8400"}},
            QJsonObject{{"actionId", "9001"}},
            QJsonObject{{"actionId", 8900}}
        };
        QCOMPARE(ZaloSession::extractQueueCursor({{"lastActionId", "9500"}, {"queueStatus", status}, {"controls", ctrls}}, 603, 1).toString(),
                 QString("9500"));
        QCOMPARE(ZaloSession::extractQueueCursor({{"queueStatus", status}, {"controls", ctrls}}, 603, 1).toString(),
                 QString("70"));
        QCOMPARE(ZaloSession::extractQueueCursor({{"controls", ctrls}}, 603, 1).toString(),
                 QString("9001"));
        QVERIFY(ZaloSession::extractQueueCursor({{"lastActionId", "1"}}, 603, 1).isNull());
        QVERIFY(ZaloSession::extractQueueCursor({{"lastActionId", 0}}, 603, 1).isNull());
        QVERIFY(ZaloSession::extractQueueCursor({{"lastActionId", ""}}, 603, 1).isNull());

        const QJsonObject initEmpty = ZaloSession::initialPullPayload(QJsonValue());
        QCOMPARE(initEmpty.value("first").toBool(false), true);
        QCOMPARE(initEmpty.value("lastId").toInt(), 1);
        const QJsonObject initResumed = ZaloSession::initialPullPayload(QStringLiteral("9001"));
        QCOMPARE(initResumed.value("first").toBool(true), false);
        QCOMPARE(initResumed.value("lastId").toString(), QString("9001"));

        ZaloClient client;
        auto* sess = client.apiClient()->session();
        auto makeWsFrame = [](int cmd, int subCmd, const QJsonObject& innerData) {
            QByteArray hdr(4, '\0');
            hdr[0] = 1;
            hdr[1] = static_cast<char>(cmd & 0xFF);
            hdr[2] = static_cast<char>((cmd >> 8) & 0xFF);
            hdr[3] = static_cast<char>(subCmd);
            const QByteArray inner = QJsonDocument(QJsonObject{{"data", innerData}}).toJson(QJsonDocument::Compact);
            const QByteArray outer = QJsonDocument(QJsonObject{{"encrypt", 0}, {"data", QString::fromUtf8(inner)}}).toJson(QJsonDocument::Compact);
            return hdr + outer;
        };
        sess->injectWsBinaryForTesting(makeWsFrame(603, 1, {{"lastActionId", "9001"}}));
        QCOMPARE(sess->queueCursorForTesting(603, 1).toString(), QString("9001"));
        sess->injectWsBinaryForTesting(makeWsFrame(603, 1, {{"lastActionId", "8500"}}));
        QCOMPARE(sess->queueCursorForTesting(603, 1).toString(), QString("9001"));
        client.logout();
        QVERIFY(sess->queueCursorForTesting(603, 1).isNull());
    }

    void testReplayedMessagesAreMarked() {
        TestSupport::Ws::RawWsPeer peer([](TestSupport::Ws::RawWsPeer& p, const QByteArray& request) {
            p.write(TestSupport::Ws::acceptResponse(request));
        });
        QVERIFY(peer.listening());
        QNetworkAccessManager nam;
        SessionCookieJar jar;
        ZaloSession session(&nam, &jar);
        session.setLoginInfoForTesting(QJsonObject{{"uid", "u-replay-me"}, {"zpw_ws", QJsonArray{peer.url(QStringLiteral("/")).toString()}}});
        QStringList seen;
        connect(&session, &ZaloSession::messagesReceived, &session, [&seen](const QJsonArray& m, bool isGroup, bool, bool replayed) {
            seen << m.first().toObject().value("msgId").toString() + (isGroup ? "g" : "u") + (replayed ? "1" : "0");
        });
        const auto frame = [](int cmd, int subCmd, const QJsonObject& outer) {
            QByteArray header(4, '\0');
            header[0] = 1;
            qToLittleEndian<quint16>(quint16(cmd), header.data() + 1);
            header[3] = char(subCmd);
            return header + QJsonDocument(outer).toJson(QJsonDocument::Compact);
        };
        const auto text = [](const QJsonObject& data) { return QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)); };
        const auto put = [&](int cmd, const char* key, const char* id, bool more = false) {
            QJsonObject data{{key, QJsonArray{QJsonObject{{"msgId", id}, {"msgType", "webchat"}}}}};
            if (more) {
                data.insert("more", 1);
                data.insert("lastActionId", "800");
            }
            session.injectWsBinaryForTesting(frame(cmd, 0, {{"encrypt", 0}, {"data", text({{"data", data}})}}));
        };

        AppSettings::setQueueCursorsJson(QStringLiteral("u-replay-me"), QStringLiteral("{\"501_0\":\"700\",\"521_0\":\"700\"}"));
        session.connectRealtime();
        QTRY_VERIFY(peer.clientConnected());
        QTRY_VERIFY(!peer.lastRequest().isEmpty());
        QTest::qWait(30);
        const QJsonObject queues{{"data", QJsonObject{{"qCmds", QJsonArray{QJsonObject{{"cmd", 501}, {"subCmd", 0}},
                                                                          QJsonObject{{"cmd", 521}, {"subCmd", 0}}}}}}};
        session.injectWsBinaryForTesting(frame(1, 1, {{"key", "fixture-key"}, {"encrypt", 0}, {"data", text(queues)}}));

        put(501, "msgs", "1", true);
        put(501, "msgs", "2");
        put(501, "msgs", "3");
        put(521, "groupMsgs", "4");
        put(521, "groupMsgs", "5");
        put(513, "msgs", "6");
        put(570, "msgs", "7");
        QTRY_COMPARE(seen.size(), 7);
        QCOMPARE(seen, (QStringList{"1u1", "2u1", "3u0", "4g1", "5g0", "6u1", "7u0"}));
    }

    void testRealtimeFramesReachTheRightListeners() {
        QStringList log;
        auto json = [](const QJsonValue& v) {
            const QJsonDocument doc = v.isArray() ? QJsonDocument(v.toArray()) : QJsonDocument(v.toObject());
            return v.isArray() || v.isObject() ? QString::fromUtf8(doc.toJson(QJsonDocument::Compact)) : v.toVariant().toString();
        };
        auto flag = [](bool on) { return on ? QStringLiteral("1") : QStringLiteral("0"); };
        TestSupport::Ws::RawWsPeer peer([](TestSupport::Ws::RawWsPeer& p, const QByteArray& request) {
            p.write(TestSupport::Ws::acceptResponse(request));
        });
        QVERIFY(peer.listening());
        QNetworkAccessManager nam;
        SessionCookieJar jar;
        ZaloSession session(&nam, &jar);
        session.setLoginInfoForTesting(QJsonObject{{"uid", "u-frame-me"}, {"zpw_ws", QJsonArray{peer.url(QStringLiteral("/")).toString()}}});
        auto on = [&](auto signal, auto line) {
            connect(&session, signal, &session, [&log, line](auto&&... args) { log << line(args...); });
        };
        on(&ZaloSession::realtimeStateChanged, [&](bool up) { return "state " + flag(up); });
        on(&ZaloSession::realtimeReplaced, [] { return QStringLiteral("replaced"); });
        on(&ZaloSession::messagesReceived, [&](const QJsonArray& m, bool g, bool old, bool) { return "messages " + flag(g) + flag(old) + " " + json(m); });
        on(&ZaloSession::reactionsReceived, [&](const QJsonArray& r, bool g, bool live) { return "reactions " + flag(g) + flag(live) + " " + json(r); });
        on(&ZaloSession::typingReceived, [&](const QString& t, const QString& u, bool g) { return "typing " + t + " " + u + " " + flag(g); });
        on(&ZaloSession::seenReceived, [&](const QString& t, const QString& m, const QString& u, bool g) { return "seen " + t + " " + m + " " + u + " " + flag(g); });
        on(&ZaloSession::deliveredReceived, [&](const QString& t, const QString& m, bool g) { return "delivered " + t + " " + m + " " + flag(g); });
        on(&ZaloSession::deliveredTsReceived, [&](const QString& t, qint64 ts, bool g) { return "deliveredTs " + t + " " + QString::number(ts) + " " + flag(g); });
        on(&ZaloSession::readPointsReceived, [&](const QJsonArray& p) { return "readPoints " + json(p); });
        on(&ZaloSession::friendEventReceived, [&](const QString& a, const QJsonValue& d) { return "friend " + a + " " + json(d); });
        on(&ZaloSession::syncV2RequestAcked, [&](int err) { return "syncAck " + QString::number(err); });
        on(&ZaloSession::syncV2ReleaseAcked, [&](const QString& id) { return "syncRelease " + id; });
        on(&ZaloSession::controlReceived, [&](const QString& t, const QString& a, const QJsonValue& d, bool replayed) { return "control " + t + " " + a + " " + json(d) + " " + flag(replayed); });
        on(&ZaloSession::friendListChanged, [] { return QStringLiteral("friendList"); });
        on(&ZaloSession::cloudPushReceived, [] { return QStringLiteral("cloudPush"); });
        on(&ZaloSession::presenceReceived, [&](const QString& u, qint64 last, int online) { return "presence " + u + " " + QString::number(last) + " " + QString::number(online); });

        auto rawFrame = [](int cmd, int subCmd, const QJsonObject& outer, char version = 1) {
            QByteArray header(4, '\0');
            header[0] = version;
            qToLittleEndian<quint16>(quint16(cmd), header.data() + 1);
            header[3] = char(subCmd);
            return header + QJsonDocument(outer).toJson(QJsonDocument::Compact);
        };
        auto put = [&](int cmd, int subCmd, const QJsonObject& data) {
            log << QStringLiteral("> %1_%2").arg(cmd).arg(subCmd);
            const QByteArray inner = QJsonDocument(QJsonObject{{"data", data}}).toJson(QJsonDocument::Compact);
            session.injectWsBinaryForTesting(rawFrame(cmd, subCmd, {{"encrypt", 0}, {"data", QString::fromUtf8(inner)}}));
        };
        const QJsonObject text{{"msgId", "11"}, {"msgType", "webchat"}};
        const QJsonObject reaction{{"msgId", "12"}, {"msgType", "chat.reaction"}, {"content", QJsonObject{{"rMsg", QJsonArray{1}}}}};
        const QJsonArray points{QJsonObject{{"id", "t1"}}};

        AppSettings::setQueueCursorsJson(QStringLiteral("u-frame-me"), QStringLiteral("{\"603_1\":\"700\"}"));
        session.connectRealtime();
        QTRY_VERIFY(peer.clientConnected());
        QTRY_VERIFY(!peer.lastRequest().isEmpty());
        QTest::qWait(30);
        session.requestOldMessages(false, QStringLiteral("5"));
        const QJsonObject queues{{"data", QJsonObject{{"qCmds", QJsonArray{QJsonObject{{"cmd", 603}, {"subCmd", 1}}, QJsonObject{{"cmd", 510}, {"subCmd", 1}}}}}}};
        session.injectWsBinaryForTesting(rawFrame(1, 1, {{"key", "fixture-key"}, {"encrypt", 0}, {"data", QString::fromUtf8(QJsonDocument(queues).toJson(QJsonDocument::Compact))}}));
        session.injectWsBinaryForTesting(rawFrame(501, 0, {{"encrypt", 0}, {"data", "{}"}}, 2));
        session.injectWsBinaryForTesting(rawFrame(501, 0, {{"encrypt", 9}, {"data", "not json"}}));

        put(501, 0, {{"msgs", QJsonArray{text, reaction}}, {"oaMsgs", QJsonArray{QJsonObject{{"msgId", "13"}}}}, {"clearUnreads", points}});
        put(551, 0, {{"msgs", QJsonArray{text}}});
        put(501, 3, {{"msgs", QJsonArray{text}}, {"clearUnreads", points}});
        put(501, 0, {{"msgs", QJsonArray{}}});
        put(521, 0, {{"groupMsgs", QJsonArray{text, reaction}}, {"oaMsgs", QJsonArray{QJsonObject{{"msgId", "13"}}}}});
        put(510, 1, {{"msgs", QJsonArray{text}}, {"more", 1}, {"lastActionId", "44"}});
        put(510, 1, {{"msgs", QJsonArray{}}});
        put(511, 1, {{"groupMsgs", QJsonArray{text, reaction}}});
        for (const int cmd : {513, 514, 515, 517, 518, 534, 570})
            put(cmd, 0, {{"msgs", QJsonArray{text, reaction}}, {"groupMsgs", QJsonArray{text}}, {"reacts", QJsonArray{QJsonObject{{"msgId", "1"}, {"content", "{\"a\":1}"}}}}});
        for (const int cmd : {610, 611, 612})
            put(cmd, 1, {{"reacts", QJsonArray{QJsonObject{{"msgId", "1"}}}}, {"reactGroups", QJsonArray{QJsonObject{{"msgId", "2"}}}}, {"clearUnreadInfo", points}});
        put(602, 0, {{"actions", QJsonArray{
            QJsonObject{{"act_type", "typing"}, {"act", "typing"}, {"data", "\"uid\":\"u7\""}},
            QJsonObject{{"act_type", "typing"}, {"act", "gtyping"}, {"data", "{\"uid\":\"u7\",\"gid\":\"g7\"}"}},
            QJsonObject{{"act_type", "online_status"}, {"data", QJsonObject{{"uid", "u8"}, {"lastOnline", 99}, {"online", true}}}},
            QJsonObject{{"act_type", "online_status"}},
            QJsonObject{{"act_type", "other"}}}}});
        const QJsonArray deliveries{QJsonObject{{"idTo", "u1"}, {"groupId", "g1"}, {"msgId", "21"}}, QJsonObject{{"idTo", "u2"}, {"groupId", "g2"}, {"dTs", "777"}},
                                    QJsonObject{{"msgId", "22"}}};
        put(502, 0, {{"delivereds", deliveries}, {"seens", QJsonArray{QJsonObject{{"idTo", "u-frame-me"}, {"uidFrom", "u3"}, {"msgId", "0"}, {"realMsgId", "31"}}, QJsonObject{{"idTo", "u3"}}}},
                     {"groupSeens", QJsonArray{QJsonObject{{"groupId", "g1"}, {"msgId", "32"}, {"seenUids", QJsonArray{"u1"}}}}}});
        put(522, 0, {{"delivereds", deliveries}, {"seens", QJsonArray{QJsonObject{{"idTo", "u3"}, {"msgId", "31"}}}},
                     {"groupSeens", QJsonArray{QJsonObject{{"groupId", "g1"}, {"msgId", "32"}, {"seenUids", QJsonArray{"u1", "", 5}}}, QJsonObject{{"groupId", "g2"}, {"seenUids", QJsonArray{"u1"}}}}}});
        const QJsonArray controls{QJsonObject{{"content", QJsonObject{{"act_type", "fr"}, {"act", "add"}, {"data", "{\"id\":1}"}}}}, QJsonObject{{"content", "{\"act_type\":\"setting\",\"act\":\"set\",\"data\":\"[1]\"}"}}};
        const QJsonArray groupEvents{QJsonObject{{"act_type", "update_avatar"}, {"groupId", "g5"}, {"data", QJsonObject{{"avt", "x"}}}}};
        const QJsonObject everything{{"controls", controls}, {"groupEvents", groupEvents}, {"reacts", QJsonArray{QJsonObject{{"msgId", "1"}}}}};
        for (const int cmd : {601, 603, 604}) put(cmd, 0, everything);
        QJsonObject page = everything;
        page.insert("lastActionId", "900");
        put(603, 1, page);
        page.insert("more", true);
        put(603, 1, page);
        put(603, 1, page);
        page.insert("lastActionId", "850");
        put(603, 1, page);
        put(533, 0, {{"queueId", "q1"}, {"ids", QJsonArray{1, 2}}});
        put(533, 0, {{"queueId", "q1"}});
        put(617, 0, {{"clearUnreads", points}});
        put(620, 0, {});
        put(9100, 0, {{"data", QJsonObject{{"clearUnreads", points}}}});

        QVERIFY(session.sendSyncV2Request(QStringLiteral("s1"), {{"k", 1}}));
        QTRY_VERIFY(!peer.frames().isEmpty() && peer.frames().last().payload.mid(1, 2) == QByteArray("\x4e\x02", 2));
        const QString reqId = QJsonDocument::fromJson(peer.frames().last().payload.mid(4)).object().value("reqId").toString();
        QVERIFY(!reqId.isEmpty());
        for (const QString& id : {QStringLiteral("req_other"), reqId, reqId}) {
            log << QStringLiteral("> 590");
            session.injectWsBinaryForTesting(rawFrame(590, 0, {{"data", QJsonObject{{"reqId", id}, {"err", 4}}}}));
        }
        put(591, 0, {{"reqId", "req_r"}});
        put(592, 0, {{"reqId", "req_r"}});

        log << QStringLiteral("> large");
        const QByteArray large = QJsonDocument(QJsonObject{{"data", QJsonObject{{"msgs", QJsonArray{text}}, {"clearUnreads", points}, {"pad", QString(40000, QLatin1Char('x'))}}}}).toJson(QJsonDocument::Compact);
        for (const int cmd : {501, 9100}) session.injectWsBinaryForTesting(rawFrame(cmd, 0, {{"encrypt", 0}, {"data", QString::fromUtf8(large)}}));
        put(551, 0, {{"msgs", QJsonArray{QJsonObject{{"msgId", "last"}}}}});
        QTRY_VERIFY(!log.isEmpty() && log.last().contains(QLatin1String("last")));

        log << QStringLiteral("sent");
        for (const auto& frame : peer.frames()) {
            const QByteArray body = frame.payload;
            log << QStringLiteral("%1_%2 %3").arg(qFromLittleEndian<quint16>(body.constData() + 1)).arg(int(quint8(body.at(3)))).arg(QString::fromUtf8(body.mid(4)));
        }
        session.injectWsBinaryForTesting(rawFrame(3000, 0, {{"data", "x"}}));
        QTRY_COMPARE(log.last(), QStringLiteral("state 0"));

        QFile expected(QStringLiteral(ZALOS_SOURCE_DIR "/tests/data/realtime_frames.txt"));
        QVERIFY(expected.open(QIODevice::ReadOnly));
        const QStringList want = QString::fromUtf8(expected.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (qsizetype i = 0; i < qMin(want.size(), log.size()); ++i) QCOMPARE(log.at(i), want.at(i));
        QCOMPARE(log.size(), want.size());
    }

    void testChatStaysPutAfterAVideoCall() {
        const QString owner = QStringLiteral("u-cs-owner");
        const QString peer = QStringLiteral("u-cs-peer");
        const qint64 t0 = QDateTime::currentMSecsSinceEpoch() - 3600000;
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
            store.beginBatch();
            for (int i = 0; i < 1000; ++i) {
                MessageItem m;
                m.id = QString::number(500000 + i);
                m.cliMsgId = m.id;
                m.ts = t0 - qint64(1000 - i) * 60000;
                m.timeStr = QStringLiteral("10:00");
                m.setMessageType(MessageType::Text);
                m.text = QStringLiteral("Fixture line ").repeated(1 + (i * 7) % 23);
                m.isMine = i % 3 == 0;
                m.senderId = m.isMine ? owner : peer;
                store.saveMessage(peer, m);
            }
            store.endBatch();
        }
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.setUserForTesting(peer, QStringLiteral("Call Friend"), QString());
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 600);
        selectConversationSettled(client, peer, QStringLiteral("Call Friend"), QString());
        QTest::qWait(400);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rows = [&]() { return client.messageModel()->rowCount(); };
        const auto stuck = [&]() { return list->property("stickToBottom").toBool(); };
        const auto topId = [&]() {
            int row = -1;
            QMetaObject::invokeMethod(list, "indexAt", Q_RETURN_ARG(int, row), Q_ARG(qreal, 20.0),
                                      Q_ARG(qreal, list->property("contentY").toReal() + 30));
            return client.messageModel()->messageIdAt(row);
        };
        const auto wheel = [&](int angle) {
            const QPointF at = list->mapToScene(QPointF(list->width() / 2, list->height() / 2));
            QWheelEvent e(at, window->mapToGlobal(at), QPoint(), QPoint(0, angle), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &e);
        };
        QVERIFY2(stuck(), qPrintable(QString::number(rows())));
        QCOMPARE(rows(), 200);

        auto* calls = client.calls();
        const auto startCall = [&]() {
            calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Call Friend","since":1000})");
            QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot")) != nullptr);
            QTest::qWait(100);
        };
        int batch = 0;
        const auto endCall = [&]() {
            calls->injectUiLineForTesting(R"({"type":"state","phase":"ended","video":true,"name":"Call Friend"})");
            emit calls->callFinished(peer, true, 42, true, false);
            QTest::qWait(100);
            QJsonArray old;
            for (int i = 0; i < 20; ++i) {
                const QString id = QString::number(700000 + batch * 100 + i);
                old.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", peer}, {"idTo", owner}, {"msgType", "webchat"},
                                       {"content", "fixture old line"}, {"ts", QString::number(t0 - qint64(batch * 20 + i) * 60000 - 30000)}});
            }
            ++batch;
            emit client.apiClient()->session()->messagesReceived(old, false, true);
            QTest::qWait(700);
        };

        startCall();
        for (int i = 0; i < 10; ++i) wheel(120);
        QTest::qWait(300);
        QVERIFY(stuck());
        endCall();
        QVERIFY(stuck());
        QCOMPARE(rows(), 221);
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot")) == nullptr
                    || !window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot"))->isVisible());

        for (int i = 0; i < 20; ++i) wheel(120);
        QTest::qWait(500);
        QVERIFY(!stuck());
        const QString seen = topId();
        QVERIFY(!seen.isEmpty());
        startCall();
        endCall();
        QCOMPARE(rows(), 242);
        QCOMPARE(topId(), seen);

        list->setProperty("contentY", list->property("originY").toReal() - 16);
        const QString oldest = client.messageModel()->messageIdAt(0);
        QTRY_COMPARE(rows(), 442);
        QTest::qWait(700);
        QCOMPARE(rows(), 442);
        QVERIFY(client.messageModel()->rowOfMessage(topId()) >= client.messageModel()->rowOfMessage(oldest) - 1);
    }

    void testCallRowsLandInTheRightChat() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-row-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-row", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 3}}}});
        ConversationItem group;
        group.id = QStringLiteral("g-row");
        group.name = QStringLiteral("Fixture Group");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});
        client.selectConversation(QStringLiteral("g-row"), QStringLiteral("Fixture Group"), QString());
        auto lastRow = [&]() {
            const auto* model = client.messageModel();
            return model->message(client.currentConversationId(), model->messageIdAt(model->rowCount() - 1));
        };
        auto preview = [&](const QString& id) { return client.conversationModel()->conversation(id).lastMessage; };

        emit client.calls()->groupCallStarted(QString(), true);
        QCOMPARE(client.messageModel()->rowCount(), 0);
        emit client.calls()->groupCallStarted(QStringLiteral("g-row"), true);
        MessageItem row = lastRow();
        QVERIFY(row.id.startsWith(QLatin1String("gcall-start-")));
        QCOMPARE(row.messageType(), QStringLiteral("call"));
        QCOMPARE(row.senderId, QStringLiteral("u-row-me"));
        QVERIFY(row.isMine);
        QCOMPARE(row.text, client.appLanguage() == QLatin1String("en") ? QStringLiteral("Outgoing group call") : QStringLiteral("Cuộc gọi nhóm đi"));
        QCOMPARE(row.extra(), (QVariantMap{{"video", true}, {"missed", false}, {"outgoing", true}, {"seconds", 0}, {"duration", QString()}, {"group", true}}));
        QVERIFY(preview(QStringLiteral("g-row")).contains(row.text));

        emit client.calls()->groupCallIncoming(QStringLiteral("g-row"), QStringLiteral("77"), QString());
        row = lastRow();
        QCOMPARE(row.id, QStringLiteral("gcall-in-77"));
        QVERIFY(!row.isMine);
        QCOMPARE(row.extra().value("outgoing").toBool(), false);
        QCOMPARE(row.extra().value("group").toBool(), true);

        emit client.calls()->callFinished(QStringLiteral("g-row"), true, 5, false, true);
        row = lastRow();
        QVERIFY(row.id.startsWith(QLatin1String("gcall-")));
        QCOMPARE(row.messageType(), QStringLiteral("system"));
        QCOMPARE(row.senderId, QStringLiteral("system"));
        QVERIFY(row.extra().isEmpty());

        client.selectConversation(QStringLiteral("u-row-peer"), QStringLiteral("Fixture Peer"), QString());
        QStringList texts;
        for (const bool video : {false, true}) {
            for (const bool outgoing : {false, true}) {
                for (const int seconds : {0, 75}) {
                    emit client.calls()->callFinished(QStringLiteral("u-row-peer"), outgoing, seconds, video, false);
                    row = lastRow();
                    QVERIFY(row.id.startsWith(QLatin1String("local-call-")));
                    QCOMPARE(row.messageType(), QStringLiteral("call"));
                    QCOMPARE(row.isMine, outgoing);
                    QCOMPARE(row.senderId, outgoing ? QStringLiteral("u-row-me") : QStringLiteral("u-row-peer"));
                    QCOMPARE(row.extra().value("missed").toBool(), seconds == 0);
                    QCOMPARE(row.extra().value("video").toBool(), video);
                    QCOMPARE(row.extra().value("group").toBool(), false);
                    QCOMPARE(row.extra().value("duration").toString().isEmpty(), seconds == 0);
                    texts << row.text;
                    QTest::qWait(2);
                }
            }
        }
        QCOMPARE(QSet<QString>(texts.cbegin(), texts.cend()).size(), 8);
    }

    void testIncomingGroupCallRowSurvivesAReconnect() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QLatin1String("/api/znoise")) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-row-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-row", QJsonObject{{"name", "Fixture Group"}, {"totalMember", 3}}}});
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-row-me")));
        client.setLoggedInForTesting(true);
        client.selectConversation(QStringLiteral("g-row"), QStringLiteral("Fixture Group"), QString());
        auto hasRow = [&client] { return client.messageModel()->rowOfMessage(QStringLiteral("gcall-in-77")) >= 0; };

        emit client.calls()->groupCallIncoming(QStringLiteral("g-row"), QStringLiteral("77"), QStringLiteral("noised-caller"));
        QTRY_COMPARE(api.held(), 1);
        client.resyncAfterReconnectForTesting();
        QVERIFY(!hasRow());
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTRY_VERIFY(hasRow());
    }

    void testCallSignalsBecomeTheRightRequests() {
        const QString key = QString::fromLatin1(QByteArray(32, 'B').toBase64());
        QStringList got;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            const QUrl url(r.target);
            bool ok = false;
            const QByteArray params = ZaloCrypto::decodeAES(key, QUrl::fromPercentEncoding(QUrlQuery(url.query(QUrl::FullyDecoded)).queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8()), &ok);
            QJsonObject body = QJsonDocument::fromJson(params).object();
            if (body.contains("imei")) body.insert("imei", "device");
            got << url.path() + " " + QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
            return TestSupport::jsonEnvelope(0, QJsonObject{});
        });
        ZaloClient client;
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"}, {"zpw_enk", key}, {"zpw_service_map_v3", QJsonObject{{"voice_call", QJsonArray{api.baseUrl()}}}}});
        QJsonObject full;
        for (const char* name : {"calleeId", "callerId", "callId", "codec", "rtcpAddress", "rtpAddress", "session", "toId", "callType", "partnerId",
                                 "data", "duration", "role", "isOnCam", "isOnMic", "uidTo", "groupId", "typeRequest", "partners", "hostCall",
                                 "joinTime", "userId", "params", "extendData", "srcJoinCall"}) {
            full.insert(QLatin1String(name), QStringLiteral("v-") + QLatin1String(name));
        }
        full.insert("status", 2);
        full.insert("type", 3);
        full.insert("callState", "4");
        full.insert("audioState", 5);
        full.insert("videoState", 6);
        QStringList lines;
        for (const int command : {401, 402, 405, 406, 407, 408, 409, 411, 412, 413, 414, 416, 12006, 12043, 12044, 12056, 12064, 12065, 12097, 12098,
                                  12433, 12434, 12435, 12436, 12437, 12438, 12439, 12445, 12446, 12447, 77777}) {
            for (const QJsonObject& data : {full, QJsonObject{{"callId", 9}, {"codec", QJsonValue::Null}}}) {
                const qsizetype before = got.size();
                client.calls()->callSendSignalForTesting(command, data);
                if (command == 77777) {
                    QTest::qWait(50);
                    QCOMPARE(got.size(), before);
                    continue;
                }
                QTRY_COMPARE(got.size(), before + 1);
                lines << QStringLiteral("%1 %2").arg(command).arg(got.last());
            }
        }
        QFile expected(QStringLiteral(ZALOS_SOURCE_DIR "/tests/data/call_signals.txt"));
        QVERIFY(expected.open(QIODevice::ReadOnly));
        const QStringList want = QString::fromUtf8(expected.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (qsizetype i = 0; i < qMin(want.size(), lines.size()); ++i) QCOMPARE(lines.at(i), want.at(i));
        QCOMPARE(lines.size(), want.size());
    }

    void testWsReconnectJitterStaysInEqualHalfRange() {
        const int bases[] = {5000, 10000, 20000, 30000, 30000, 30000};
        QRandomGenerator* rng = QRandomGenerator::global();
        for (int attempt = 0; attempt < 6; ++attempt) {
            const int base = bases[attempt];
            QCOMPARE(ZaloSession::wsReconnectBaseMs(attempt), base);
            QCOMPARE(ZaloSession::wsReconnectDelayMs(attempt, 0), base / 2);
            QCOMPARE(ZaloSession::wsReconnectDelayMs(attempt, base / 2), base);
            QCOMPARE(ZaloSession::wsReconnectDelayMs(attempt, base * 4), base);
            QCOMPARE(ZaloSession::wsReconnectDelayMs(attempt, -1), base / 2);
            for (int i = 0; i < 500; ++i) {
                const int jitter = int(rng->bounded(quint32(base / 2) + 1U));
                const int delay = ZaloSession::wsReconnectDelayMs(attempt, jitter);
                QVERIFY2(delay >= base / 2 && delay <= base, qPrintable(QString::number(delay)));
            }
        }
        QCOMPARE(ZaloSession::wsReconnectBaseMs(-2), 5000);
        QCOMPARE(ZaloSession::wsReconnectBaseMs(40), 30000);
    }

    void testWsAuthRefusalCoolsDownWithoutReconnectLoop() {
        QVERIFY(ZaloSession::isWsAuthRefusalCode(600));
        QVERIFY(ZaloSession::isWsAuthRefusalCode(-102));
        QVERIFY(!ZaloSession::isWsAuthRefusalCode(601));
        QVERIFY(!ZaloSession::isWsAuthRefusalCode(0));
        QCOMPARE(ZaloSession::wsFrameErrorCode(QJsonObject{{"error_code", 600}}), 600);
        QCOMPARE(ZaloSession::wsFrameErrorCode(QJsonObject{{"error_code", "-102"}}), -102);
        QCOMPARE(ZaloSession::wsFrameErrorCode(QJsonObject{{"error_code", "x"}}), 0);
        QCOMPARE(ZaloSession::wsFrameErrorCode(QJsonObject()), 0);
        const int cooldowns[] = {30000, 60000, 120000, 240000, 300000, 300000};
        for (int refusals = 1; refusals <= 6; ++refusals) {
            QCOMPARE(ZaloSession::wsAuthCooldownMs(refusals), cooldowns[refusals - 1]);
        }

        ZaloClient client;
        auto* sess = client.apiClient()->session();
        QSignalSpy refused(sess, &ZaloSession::realtimeAuthRefused);
        auto refusalFrame = [](int code) {
            QByteArray hdr(4, '\0');
            hdr[0] = 1;
            hdr[1] = 1;
            hdr[2] = 0;
            hdr[3] = 1;
            return hdr + QJsonDocument(QJsonObject{{"error_code", code}}).toJson(QJsonDocument::Compact);
        };
        sess->injectWsBinaryForTesting(refusalFrame(600));
        QCOMPARE(refused.count(), qsizetype(1));
        QCOMPARE(sess->wsAuthRefusalsForTesting(), 1);
        QVERIFY(sess->wsReconnectRemainingMsForTesting() > 29000);
        QVERIFY(sess->wsReconnectRemainingMsForTesting() <= 31500);
        sess->injectWsBinaryForTesting(refusalFrame(-102));
        QCOMPARE(refused.count(), qsizetype(1));
        QCOMPARE(sess->wsAuthRefusalsForTesting(), 2);
        QVERIFY(sess->wsReconnectRemainingMsForTesting() > 59000);
        QVERIFY(sess->wsReconnectRemainingMsForTesting() <= 63000);
        sess->injectWsBinaryForTesting(refusalFrame(601));
        QCOMPARE(sess->wsAuthRefusalsForTesting(), 2);
        client.logout();
        QCOMPARE(sess->wsAuthRefusalsForTesting(), 0);
        QCOMPARE(sess->wsReconnectRemainingMsForTesting(), -1);
    }

    void testCallTransportKeyFile() {
        const QByteArray key = QByteArray::fromHex("00112233445566778899aabbccddeeff");
        QTemporaryFile file(QDir::tempPath() + "/zalos-test-XXXXXX.key");
        QVERIFY(CallWire::writeKeyFile(&file, key));
        QCOMPARE(file.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther), QFileDevice::Permissions());
        file.close();
        QFile readBack(file.fileName());
        QVERIFY(readBack.open(QIODevice::ReadOnly));
        QCOMPARE(QByteArray::fromBase64(readBack.readAll().trimmed()), key);
    }

    void testCallStartLaunchesEngine() {
        CallBridge bridge(nullptr);
        QVERIFY(bridge.isAvailable());
        bridge.startVoiceCall(QStringLiteral("u-engine-test"), QStringLiteral("Peer"), QString());
        auto* process = bridge.findChild<QProcess*>();
        QVERIFY(process != nullptr);
        QVERIFY(process->waitForStarted(5000));
        QCOMPARE(QFileInfo(process->program()).fileName(), QStringLiteral("zalos-call"));
    }

    void testCallEngineDiscovery() {
        const QString engine = CallWire::findEngine();
        QVERIFY(!engine.isEmpty());
        QCOMPARE(QFileInfo(engine).fileName(), QStringLiteral("zalos-call"));
        const QString audio = CallWire::audioEngineFor(engine);
        QVERIFY(!audio.isEmpty());
        QCOMPARE(QFileInfo(audio).fileName(), QStringLiteral("zalos-call-audio"));
        QVERIFY(CallWire::audioEngineFor(QString()).isEmpty());
        QVERIFY(CallWire::audioEngineFor(QStringLiteral("/nonexistent/zalos-call")).isEmpty());
    }

    void testCameraFormatPrefersFullFrameRate() {
        using Zalos::Core::Call::CameraFormatChoice;
        using Zalos::Core::Call::CameraSender;
        const QList<CameraFormatChoice> formats{
            {QSize(1920, 1080), 10, 30.0f}, {QSize(1280, 720), 10, 30.0f}, {QSize(640, 360), 10, 30.0f},
            {QSize(1920, 1080), 2, 5.0f},   {QSize(1280, 720), 2, 10.0f},  {QSize(960, 540), 2, 15.0f},
            {QSize(848, 480), 2, 20.0f},    {QSize(640, 360), 2, 30.0f},   {QSize(320, 180), 2, 30.0f}};
        QCOMPARE(CameraSender::pickCameraFormat(formats, true), 6);
        QCOMPARE(CameraSender::pickCameraFormat(formats, false), 7);

        const QList<CameraFormatChoice> mjpegOnlyFast{{QSize(1280, 720), 2, 10.0f}, {QSize(1280, 720), 10, 30.0f}};
        QCOMPARE(CameraSender::pickCameraFormat(mjpegOnlyFast, true), 1);
        const QList<CameraFormatChoice> unknownRate{{QSize(1280, 720), 2, 0.0f}, {QSize(640, 360), 2, 30.0f}};
        QCOMPARE(CameraSender::pickCameraFormat(unknownRate, true), 0);
        const QList<CameraFormatChoice> onlySlow{{QSize(1280, 720), 2, 10.0f}};
        QCOMPARE(CameraSender::pickCameraFormat(onlySlow, false), 0);
        const QList<CameraFormatChoice> tooBig{{QSize(1920, 1080), 0, 30.0f}};
        QCOMPARE(CameraSender::pickCameraFormat(tooBig, true), -1);
        QCOMPARE(CameraSender::pickCameraFormat({}, true), -1);
    }

    void testCameraPacingKeepsSourceRate() {
        using Zalos::Core::Call::CameraSender;
        const auto accepted = [](const QList<int>& gaps, int fps, int frames) {
            qint64 now = 0;
            qint64 due = -1;
            int count = 0;
            for (int i = 0; i < frames; ++i) {
                now += gaps.at(i % gaps.size());
                if (!CameraSender::frameDue(now, due, fps)) continue;
                due = CameraSender::nextFrameDue(now, due, fps);
                ++count;
            }
            return count;
        };
        QCOMPARE(accepted({45, 55}, 20, 100), 100);
        QCOMPARE(accepted({50}, 20, 100), 100);
        QCOMPARE(accepted({33, 33, 34}, 30, 90), 90);
        QCOMPARE(accepted({100}, 20, 50), 50);
        const int decimated = accepted({33, 33, 34}, 20, 150);
        QVERIFY2(decimated >= 95 && decimated <= 105, qPrintable(QString::number(decimated)));
        const int capped = accepted({16, 17}, 15, 300);
        QVERIFY2(capped >= 70 && capped <= 80, qPrintable(QString::number(capped)));
    }

    void testPortalShareDropsSurplusFrames() {
        using Zalos::Core::Call::PortalScreenCast;
        const auto taken = [](const QList<int>& gaps) {
            PortalScreenCast cast;
            cast.setMaxFrameRate(10);
            int count = 0;
            int index = 0;
            for (qint64 now = 1000; now < 11000; now += gaps.at(index++ % gaps.size())) {
                if (cast.admitFrame(now)) ++count;
            }
            return count;
        };
        for (const QList<int>& gaps : {QList<int>{16, 17, 17}, QList<int>{5, 40, 11, 28, 16}, QList<int>{20, 47},
                                       QList<int>{66, 67, 67}, QList<int>{70, 130}}) {
            const int count = taken(gaps);
            qInfo() << "portal frames taken in 10 s" << gaps << count;
            QVERIFY2(count >= 100 && count <= 102, qPrintable(QString::number(count)));
        }
    }

    void testEncoderRetuneAcrossRungs() {
        using namespace Zalos::Core::Call;
        if (!OpenH264::instance().available())
            QSKIP(qPrintable("OpenH264 unavailable: " + OpenH264::instance().unavailableReason()));
        H264Encoder encoder;
        QVERIFY(encoder.open(QSize(640, 360), 15, 300000));
        QVERIFY(encoder.retune(20, 500000));
        QVERIFY(encoder.retune(24, 1100000));
        QVERIFY(encoder.retune(15, 300000));
        QVERIFY(encoder.retune(10, 100000));
        QVERIFY(encoder.retune(24, 700000));
        QVERIFY(encoder.isOpen());
    }

    void testCameraSenderEncodesFrames() {
        using Zalos::Core::Media::ZVideoFrame;
        if (!OpenH264::instance().available())
            QSKIP(qPrintable("OpenH264 unavailable: " + OpenH264::instance().unavailableReason()));
        auto makeFrame = [](int w, int h, int shade) {
            QImage img(w, h, QImage::Format_ARGB32);
            for (int y = 0; y < h; ++y) {
                uchar* row = img.scanLine(y);
                for (int x = 0; x < w; ++x) {
                    row[x * 4 + 0] = uchar((x + shade) & 0xff);
                    row[x * 4 + 1] = uchar((y * 2) & 0xff);
                    row[x * 4 + 2] = uchar(shade & 0xff);
                    row[x * 4 + 3] = 0xff;
                }
            }
            return ZVideoFrame::fromImage(img);
        };
        const QByteArray i420 = frameToI420(makeFrame(640, 480, 10), QSize(320, 180));
        QCOMPARE(i420.size(), 320 * 180 * 3 / 2);

        auto nonZeroBytes = [](const QByteArray& buf) {
            for (char ch : buf) {
                if (ch != 0) return true;
            }
            return false;
        };
        auto makeYuvFrame = [](int w, int h, ZVideoFrame::PixelFormat fmt) {
            ZVideoFrame frame(QSize(w, h), fmt);
            for (int r = 0; r < h; ++r) {
                uchar* line = frame.writableBits(0) + r * frame.bytesPerLine(0);
                if (fmt == ZVideoFrame::PixelFormat::YUYV) {
                    for (int c = 0; c < w; c += 2) {
                        line[c * 2 + 0] = uchar((r + c + 16) & 0xff);
                        line[c * 2 + 1] = 90;
                        line[c * 2 + 2] = uchar((r + c + 17) & 0xff);
                        line[c * 2 + 3] = 160;
                    }
                } else {
                    std::memset(line, uchar(64 + (r & 0x3f)), size_t(w));
                }
            }
            if (fmt == ZVideoFrame::PixelFormat::YUV420P) {
                for (int r = 0; r < h / 2; ++r) {
                    std::memset(frame.writableBits(1) + r * frame.bytesPerLine(1), 96, size_t(w / 2));
                    std::memset(frame.writableBits(2) + r * frame.bytesPerLine(2), 144, size_t(w / 2));
                }
            } else if (fmt == ZVideoFrame::PixelFormat::NV12) {
                for (int r = 0; r < h / 2; ++r) {
                    uchar* uv = frame.writableBits(1) + r * frame.bytesPerLine(1);
                    for (int c = 0; c < w / 2; ++c) {
                        uv[c * 2] = 96;
                        uv[c * 2 + 1] = 144;
                    }
                }
            }
            return frame;
        };
        for (const auto fmt : {ZVideoFrame::PixelFormat::YUV420P, ZVideoFrame::PixelFormat::NV12,
                                ZVideoFrame::PixelFormat::YUYV}) {
            const QByteArray exact = frameToI420(makeYuvFrame(320, 180, fmt), QSize(320, 180));
            QCOMPARE(exact.size(), 320 * 180 * 3 / 2);
            QVERIFY(nonZeroBytes(exact));
            const QByteArray cropped = frameToI420(makeYuvFrame(640, 480, fmt), QSize(320, 180));
            QCOMPARE(cropped.size(), 320 * 180 * 3 / 2);
            QVERIFY(nonZeroBytes(cropped));
        }

        CameraSender sender;
        sender.setProfile(QSize(321, 181), 4, 200000);
        QCOMPARE(sender.size(), QSize(320, 180));
        QList<bool> keys;
        QList<QByteArray> units;
        QList<QSize> sizes;
        connect(&sender, &CameraSender::frameEncoded, this, [&](bool key, const QByteArray& au, int w, int h) {
            keys << key;
            units << au;
            sizes << QSize(w, h);
        });
        sender.processFrame(makeFrame(640, 480, 0));
        QCOMPARE(keys.size(), 1);
        QVERIFY(keys.first());
        QVERIFY(units.first().startsWith(QByteArray("\x00\x00\x00\x01", 4)) || units.first().startsWith(QByteArray("\x00\x00\x01", 3)));
        sender.processFrame(makeFrame(640, 480, 5));
        QCOMPARE(keys.size(), 1);
        QTest::qWait(260);
        sender.processFrame(makeFrame(640, 480, 9));
        QCOMPARE(keys.size(), 2);
        QVERIFY(!keys.last());
        sender.requestKeyFrame();
        QTest::qWait(260);
        sender.processFrame(makeFrame(640, 480, 13));
        QVERIFY(keys.last());
        sender.setProfile(QSize(640, 360), 15, 300000);
        QTest::qWait(260);
        sender.processFrame(makeFrame(640, 480, 17));
        QVERIFY(keys.last());
        QCOMPARE(sizes.first(), QSize(320, 180));
        QCOMPARE(sizes.last(), QSize(640, 360));

        H264Decoder decoder;
        QVERIFY(decoder.isOpen());
        bool damaged = false;
        const ZVideoFrame decoded = decoder.decode(units.first(), &damaged);
        QVERIFY(!damaged);
        QVERIFY(decoded.isValid());
        QCOMPARE(decoded.size(), QSize(320, 180));

        CallBridge bridge(nullptr);
        if (!CameraSender::cameraAvailable()) {
            QVERIFY(!bridge.capture()->cameraAvailable());
            bridge.capture()->setCamera(true);
            QVERIFY(!bridge.capture()->cameraOn());
            QCOMPARE(bridge.capture()->cameraError(), QString("no_camera"));
        }
    }

    void testReactionEventsFromSocketShapes() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        ZaloSession* session = client.apiClient()->session();
        QSignalSpy spy(session, &ZaloSession::reactionsReceived);
        const QJsonArray mixed{
            QJsonObject{{"msgId", "8001"}, {"uidFrom", "u-peer"}, {"idTo", "0"}, {"msgType", "webchat"}, {"content", "hi"}},
            QJsonObject{{"msgId", "8002"}, {"uidFrom", "u-peer"}, {"idTo", "0"}, {"msgType", "chat.reaction"},
                        {"content", QString::fromUtf8(QJsonDocument(QJsonObject{{"rType", 3},
                            {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "7999"}}}}}).toJson(QJsonDocument::Compact))}}};
        const QJsonArray kept = session->splitReactionMessages(mixed, false, false);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(kept.first().toObject().value("msgId").toString(), QString("8001"));
        QCOMPARE(spy.count(), 1);
        const QVariantMap d = client.reactionBoard()->details("7999");
        QVERIFY(d.value("known").toBool());
        QCOMPARE(d.value("people").toList().first().toMap().value("emoji").toString(), QString::fromUtf8("👍"));
    }

    void testGroupTileWidthReportsToEngine() {
        ZaloClient client;
        auto* calls = client.calls();
        calls->recordUiActionsForTesting();
        const auto tiles = [calls]() {
            QList<QPair<int, int>> out;
            for (const QJsonObject& a : calls->sentUiActionsForTesting())
                if (a.value("action").toString() == QLatin1String("tile"))
                    out.append({a.value("src").toInt(), a.value("width").toInt()});
            return out;
        };
        calls->injectUiLineForTesting(R"({"type":"state","phase":"outgoing","video":true,"group":true,"name":"Fixture Group","since":1})");
        calls->reportTileWidth(-1, 640);
        calls->reportTileWidth(0, 640);
        calls->reportTileWidth(7001, 0);
        QVERIFY(tiles().isEmpty());

        calls->reportTileWidth(7001, 640);
        calls->reportTileWidth(7001, 640);
        QCOMPARE(tiles(), (QList<QPair<int, int>>{{7001, 640}}));
        calls->reportTileWidth(7001, 1280);
        calls->reportTileWidth(7002, 320);
        QCOMPARE(tiles().size(), 3);

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"group":true,"name":"Fixture Group","since":1})");
        const QList<QPair<int, int>> flushed = tiles().mid(3);
        QCOMPARE(flushed.size(), 2);
        QVERIFY(flushed.contains(qMakePair(7001, 1280)));
        QVERIFY(flushed.contains(qMakePair(7002, 320)));
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"group":true,"name":"Fixture Group","since":1})");
        QCOMPARE(tiles().size(), 5);

        calls->injectEngineFrameForTesting(QJsonObject{{"type", "update"}, {"command", "callState"},
                                                       {"data", QJsonObject{{"state", "free"}}}});
        calls->reportTileWidth(7001, 1280);
        QCOMPARE(tiles().size(), 6);
        QCOMPARE(tiles().last(), qMakePair(7001, 1280));
    }

    void testVideoFeedHandsTheSourceOverInAnyOrder() {
        CallBridge bridge(nullptr);
        Zalos::Core::Media::ZVideoSink stageSink;
        Zalos::Core::Media::ZVideoSink miniSink;
        for (const int source : {int(CallVideoFeed::Peer), int(CallVideoFeed::Local), 7001}) {
            CallVideoFeed stage;
            stage.setCalls(&bridge);
            stage.setSource(source);
            QVERIFY(!stage.feeding());
            stage.setSink(&stageSink);
            QVERIFY(stage.feeding());

            auto mini = std::make_unique<CallVideoFeed>();
            mini->setCalls(&bridge);
            mini->setSink(&miniSink);
            mini->setSource(source);
            QVERIFY(mini->feeding());
            QVERIFY(!stage.feeding());
            stage.setSink(nullptr);
            QVERIFY2(mini->feeding(), "a late detach of the old view must leave the new one alone");

            stage.setSink(&stageSink);
            QVERIFY(stage.feeding());
            mini.reset();
            QVERIFY(stage.feeding());

            mini = std::make_unique<CallVideoFeed>();
            mini->setCalls(&bridge);
            mini->setSource(source);
            mini->setSink(&miniSink);
            QVERIFY(mini->feeding());
            mini.reset();
            QVERIFY2(stage.feeding(), "closing the newer view must hand the source back");

            stage.setSource(CallVideoFeed::None);
            QVERIFY(!stage.feeding());
        }
    }

    void testVideoFeedSwapsSourcesBetweenTwoTiles() {
        CallBridge bridge(nullptr);
        Zalos::Core::Media::ZVideoSink firstSink;
        Zalos::Core::Media::ZVideoSink secondSink;
        CallVideoFeed first;
        CallVideoFeed second;
        first.setCalls(&bridge);
        second.setCalls(&bridge);
        first.setSource(7001);
        second.setSource(7002);
        first.setSink(&firstSink);
        second.setSink(&secondSink);
        first.setSource(7002);
        second.setSource(7001);
        QVERIFY(first.feeding());
        QVERIFY(second.feeding());
    }

    void testVideoFeedDebouncesTheTileWidth() {
        CallBridge bridge(nullptr);
        bridge.recordUiActionsForTesting();
        const auto widths = [&bridge]() {
            QList<QPair<int, int>> out;
            for (const QJsonObject& action : bridge.sentUiActionsForTesting())
                if (action.value("action").toString() == QLatin1String("tile"))
                    out.append({action.value("src").toInt(), action.value("width").toInt()});
            return out;
        };
        Zalos::Core::Media::ZVideoSink sink;
        Zalos::Core::Media::ZVideoSink peerSink;
        CallVideoFeed peer;
        peer.setCalls(&bridge);
        peer.setSource(CallVideoFeed::Peer);
        peer.setSink(&peerSink);
        peer.setPixelWidth(900);
        CallVideoFeed feed;
        feed.setCalls(&bridge);
        feed.setSource(7001);
        feed.setSink(&sink);
        for (int width = 300; width <= 640; width += 20) feed.setPixelWidth(width);
        QVERIFY(widths().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(widths(), (QList<QPair<int, int>>{{7001, 640}}), 3000);
        feed.setSink(nullptr);
        feed.setPixelWidth(320);
        QTest::qWait(400);
        QCOMPARE(widths().size(), 1);
    }

    void testPeerVideoDecodeToSink() {
        using namespace Zalos::Core::Call;
        if (!CallBridge::videoSupported())
            QSKIP(qPrintable("OpenH264 unavailable: " + OpenH264::instance().unavailableReason()));
        qInfo() << "OpenH264" << OpenH264::instance().version();

        const QSize size(320, 240);
        H264Encoder encoder;
        QVERIFY(encoder.open(size, 15, 400000));
        QList<QPair<bool, QByteArray>> units;
        for (int i = 0; i < 4; ++i) {
            QByteArray i420(size.width() * size.height() * 3 / 2, '\x80');
            for (int y = 0; y < size.height(); ++y)
                for (int x = 0; x < size.width(); ++x) i420[y * size.width() + x] = char((x + y + i * 8) & 0xFF);
            bool key = false;
            const QByteArray au = encoder.encodeI420(i420, i * 66, i == 0, &key);
            if (!au.isEmpty()) units.append({key, au});
        }
        QVERIFY(!units.isEmpty());
        QVERIFY(units.first().first);
        QVERIFY(units.first().second.startsWith(QByteArray("\x00\x00\x00\x01", 4)));

        {
            H264Decoder decoder;
            QVERIFY(decoder.isOpen());
            bool damaged = true;
            const Zalos::Core::Media::ZVideoFrame frame = decoder.decode(units.first().second, &damaged);
            QVERIFY(!damaged);
            QVERIFY(frame.isValid());
            QCOMPARE(frame.size(), size);
            QCOMPARE(frame.pixelFormat(), Zalos::Core::Media::ZVideoFrame::PixelFormat::YUV420P);
        }

        ZaloClient client;
        auto* calls = client.calls();
        Zalos::Core::Media::ZVideoSink sink;
        calls->setPeerVideoSink(&sink);
        QSignalSpy sinkSpy(&sink, &Zalos::Core::Media::ZVideoSink::videoFrameChanged);
        QSignalSpy activeSpy(calls, &CallBridge::peerVideoChanged);
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Fixture","since":1})");

        QByteArray stream;
        auto appendUnit = [&stream](bool key, const QByteArray& au) {
            stream += QByteArray(R"({"type":"video","key":)") + (key ? "true" : "false")
                      + R"(,"codec":"avc1.42E01E","bin":)" + QByteArray::number(au.size()) + "}\n" + au;
        };
        if (units.size() > 1) appendUnit(false, units.at(1).second);
        for (const auto& u : units) appendUnit(u.first, u.second);
        calls->injectUiBytesForTesting(stream.left(7));
        calls->injectUiBytesForTesting(stream.mid(7));

        QTRY_VERIFY_WITH_TIMEOUT(sinkSpy.count() >= 1, 5000);
        QCOMPARE(sink.videoFrame().size(), size);
        QVERIFY(calls->peerVideoActive());
        QVERIFY(activeSpy.count() >= 1);

        Zalos::Core::Media::ZVideoSink overlaySink;
        Zalos::Core::Media::ZVideoSink nextSink;
        CallVideoFeed overlayFeed;
        overlayFeed.setCalls(calls);
        overlayFeed.setSource(CallVideoFeed::Peer);
        overlayFeed.setSink(&overlaySink);
        CallVideoFeed nextFeed;
        nextFeed.setCalls(calls);
        nextFeed.setSource(CallVideoFeed::Peer);
        nextFeed.setSink(&nextSink);
        overlayFeed.setSink(nullptr);
        QByteArray again;
        for (const auto& u : units)
            again += QByteArray(R"({"type":"video","key":)") + (u.first ? "true" : "false")
                     + R"(,"codec":"avc1.42E01E","bin":)" + QByteArray::number(u.second.size()) + "}\n" + u.second;
        calls->injectUiBytesForTesting(again);
        QTRY_VERIFY_WITH_TIMEOUT(nextSink.videoFrame().isValid(), 5000);
        QVERIFY(!overlaySink.videoFrame().isValid());
        calls->setPeerVideoSink(&sink);

        calls->injectUiLineForTesting(R"({"type":"close"})");
        calls->hangup();
        QVERIFY(!calls->peerVideoActive());
        QVERIFY(!sink.videoFrame().isValid());
    }

    void testForwardNeverUploadsPeerLocalFiles() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString secretPath = dir.filePath(QStringLiteral("fixture-secret.json"));
        {
            QFile f(secretPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("{}");
        }
        QCOMPARE(LinkOpener::forwardableLocalPath(QUrl::fromLocalFile(secretPath).toString()), QFileInfo(secretPath).absoluteFilePath());
        QCOMPARE(LinkOpener::forwardableLocalPath(secretPath), QFileInfo(secretPath).absoluteFilePath());
        QVERIFY(LinkOpener::forwardableLocalPath(QStringLiteral("fixture-secret.json")).isEmpty());
        QVERIFY(LinkOpener::forwardableLocalPath(dir.path()).isEmpty());
        QVERIFY(LinkOpener::forwardableLocalPath(dir.filePath(QStringLiteral("missing.json"))).isEmpty());
        QVERIFY(LinkOpener::forwardableLocalPath(QStringLiteral("https://f.invalid/a.png")).isEmpty());

        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) {
            return TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", "9901"}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        MessageItem peer;
        peer.id = QStringLiteral("m-peer-file");
        peer.setMessageType(MessageType::File);
        peer.senderId = QStringLiteral("u-peer");
        peer.text = QStringLiteral("fixture.pdf");
        const QString secretUrl = QUrl::fromLocalFile(secretPath).toString();
        peer.setMediaUrl(secretUrl);
        peer.setHref(secretUrl);
        peer.ts = 1700000000000LL;
        client.messageModel()->mergeMessages(QStringLiteral("u-peer"), {peer});
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("m-peer-file"));
        QTRY_VERIFY_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sms")) >= 1, 5000);
        QCOMPARE(api.count(QStringLiteral("upload")), 0);
        QCOMPARE(api.count(QStringLiteral("asyncfile")), 0);
    }

    void testCallUiOversizeFrameKeepsFraming() {
        ZaloClient client;
        auto* calls = client.calls();
        const qint64 bin = 4LL * 1024 * 1024 + 1;
        QByteArray body(bin, 'x');
        const QByteArray injected = QByteArray("\n") + R"({"type":"state","phase":"connected","name":"Injected","since":1})" + "\n";
        body.replace(1024 * 1024, injected.size(), injected);
        const QByteArray header = QByteArray(R"({"type":"video","key":true,"bin":)") + QByteArray::number(bin) + "}\n";
        calls->injectUiBytesForTesting(header + body.left(2048));
        calls->injectUiBytesForTesting(body.mid(2048));
        QVERIFY(calls->phase() != QStringLiteral("connected"));
        calls->injectUiBytesForTesting(QByteArray(R"({"type":"state","phase":"connected","name":"Fixture","since":1})") + "\n");
        QCOMPARE(calls->phase(), QStringLiteral("connected"));
        calls->injectUiLineForTesting(R"({"type":"close"})");
        calls->hangup();

        QVERIFY(CallWire::tokenMatches("zcall-abc", "zcall-abc"));
        QVERIFY(!CallWire::tokenMatches("zcall-abd", "zcall-abc"));
        QVERIFY(!CallWire::tokenMatches("zcall-ab", "zcall-abc"));
        QVERIFY(!CallWire::tokenMatches(QByteArray(), QByteArray()));
        const QStringList args = CallWire::engineArguments(1, 2, 3, QStringLiteral("/run/fixture.key"));
        QVERIFY(!args.contains(QStringLiteral("--token")));
        QVERIFY(!args.contains(QStringLiteral("--ui-token")));
        QVERIFY(args.contains(QStringLiteral("--key-file")));
        const QProcessEnvironment env = CallWire::engineEnvironment(QProcessEnvironment(), QStringLiteral("zcall-a"),
                                                                      QStringLiteral("zcall-b"));
        QCOMPARE(env.value(QStringLiteral("ZCALL_TOKEN")), QStringLiteral("zcall-a"));
        QCOMPARE(env.value(QStringLiteral("ZCALL_UI_TOKEN")), QStringLiteral("zcall-b"));
    }

    void testCameraProfileRejectsOversizedDimensions() {
        CameraSender sender;
        sender.setProfile(QSize(640, 360), 15, 300000);
        QCOMPARE(sender.size(), QSize(640, 360));
        sender.setProfile(QSize(65536, 65538), 15, 300000);
        QCOMPARE(sender.size(), QSize(640, 360));
        sender.setProfile(QSize(1920, 1080), 15, 300000);
        QCOMPARE(sender.size(), QSize(1920, 1080));
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::gray);
        QByteArray out;
        QVERIFY(!imageToI420Into(image, QSize(65536, 65538), out));
        QVERIFY(out.isEmpty());
        QVERIFY(imageToI420Into(image, QSize(64, 64), out));
        QCOMPARE(out.size(), 64 * 64 * 3 / 2);
    }

    void testVideoCallAndMobileSync() {
        ZaloClient client;
        auto* calls = client.calls();
        QSignalSpy videoFrameSpy(calls, &Zalos::Core::Call::CallBridge::videoFrameReceived);

        QByteArray videoStream = QByteArray(R"({"type":"video","key":true,"codec":"h264","bin":4})") + "\n"
                                 + QByteArray("\x00\x00\x00\x01", 4)
                                 + QByteArray(R"({"type":"state","phase":"connected","video":true,"name":"Peer","since":100})") + "\n";
        calls->injectUiBytesForTesting(videoStream);
        QCOMPARE(videoFrameSpy.count(), 1);
        QCOMPARE(calls->isVideo(), true);

        client.selectConversation("conv-1", "Conv 1", "");
        client.sendMessage("Tin nhắn gốc");
        const QString localId = client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString();
        QVERIFY(localId.startsWith("local-"));
        client.openForwardModal(localId, "Tin nhắn gốc");
        QCOMPARE(client.ui()->showForwardModal(), false);
        MessageItem source;
        source.id = "fwd-src-1";
        source.setMessageType(MessageType::Text);
        source.text = "Tin nhắn gốc";
        source.ts = QDateTime::currentMSecsSinceEpoch();
        client.messageModel()->mergeMessages("conv-1", {source});
        const QString msgId = source.id;

        client.openForwardModal(msgId, "Tin nhắn gốc");
        QCOMPARE(client.ui()->showForwardModal(), true);
        QCOMPARE(client.ui()->forwardSourceMsgId(), msgId);

        client.forwardMessage("conv-2", msgId);
        QCOMPARE(client.ui()->showForwardModal(), false);
        QCOMPARE(client.messageModel()->threadSize("conv-2"), 1);

        auto* session = client.apiClient()->session();
        QCOMPARE(client.mobileSyncState(), 0);

        QJsonObject confirmCtrl{
            {"act_type", "syncmsgmb"},
            {"act", "user_confirm"},
            {"data", QJsonObject{{"user_action", 1}}}
        };
        emit session->mobileSyncControlReceived(confirmCtrl);
        QCOMPARE(client.mobileSyncState(), 0);

        QJsonObject infoCtrl{
            {"act_type", "syncmsgmb"},
            {"act", "syncmsg_info"},
            {"data", QJsonObject{{"sync_session", "session-123"}}}
        };
        emit session->mobileSyncControlReceived(infoCtrl);
        QCOMPARE(client.mobileSyncState(), 0);

        calls->hangup();
    }

    void testBankCardAndScreenShare() {
        QCOMPARE(BankCatalog::shortNameForBin(970436), QStringLiteral("Vietcombank"));

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        if (client.offlineStore()) client.offlineStore()->bindOwner(QStringLiteral("u-me"));
        client.selectConversation(QStringLiteral("u-bank-peer"), QStringLiteral("Bank Peer"), QString());

        const QJsonObject bankParams{
            {"action", "zinstant.bankcard"},
            {"binBank", 970422},
            {"numAccBank", "0987654321"},
            {"nameAccBank", "TRAN THI B"}
        };
        const QJsonObject bankRaw{
            {"msgId", "77001"},
            {"cliMsgId", "77001"},
            {"uidFrom", "u-bank-peer"},
            {"idTo", "u-me"},
            {"msgType", "chat.webcontent"},
            {"ts", QDateTime::currentMSecsSinceEpoch()},
            {"content", QJsonObject{
                {"title", "MB Bank · 0987654321"},
                {"action", "zinstant.bankcard"},
                {"params", QString::fromUtf8(QJsonDocument(bankParams).toJson(QJsonDocument::Compact))}
            }}
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{bankRaw}, false, false);
        QCOMPARE(client.messageModel()->rowCount(), 1);
        const auto idx = client.messageModel()->index(0, 0);
        QCOMPARE(client.messageModel()->data(idx, MessageModel::MessageTypeRole).toString(), QStringLiteral("bankcard"));
        const QVariantMap extra = client.messageModel()->data(idx, MessageModel::ExtraRole).toMap();
        QCOMPARE(extra.value("bankName").toString(), QStringLiteral("MB Bank"));
        QCOMPARE(extra.value("accountNumber").toString(), QStringLiteral("0987654321"));
        QCOMPARE(extra.value("accountHolder").toString(), QStringLiteral("TRAN THI B"));

        const QJsonObject holderNamePayload{
            {"action", "zinstant.bankcard"},
            {"bin", 970436},
            {"accountNumber", "1122334455"},
            {"holderName", "NGUYEN VAN C"}
        };
        const QJsonObject holderRaw{
            {"msgId", "77002"},
            {"cliMsgId", "77002"},
            {"uidFrom", "u-bank-peer"},
            {"idTo", "u-me"},
            {"msgType", "chat.webcontent"},
            {"ts", QDateTime::currentMSecsSinceEpoch() + 1},
            {"content", QJsonObject{
                {"title", "Vietcombank · 1122334455"},
                {"action", "zinstant.bankcard"},
                {"zalosBankCard", holderNamePayload}
            }}
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{holderRaw}, false, false);
        QCOMPARE(client.messageModel()->rowCount(), 2);
        const QVariantMap holderExtra = client.messageModel()->data(
            client.messageModel()->index(1, 0), MessageModel::ExtraRole).toMap();
        QCOMPARE(holderExtra.value("accountHolder").toString(), QStringLiteral("NGUYEN VAN C"));

        {
            Zalos::Core::Models::MessageItem localOutgoing;
            localOutgoing.id = QStringLiteral("local-bank-99001");
            localOutgoing.cliMsgId = QStringLiteral("99001");
            localOutgoing.ts = QDateTime::currentMSecsSinceEpoch() + 2;
            localOutgoing.isMine = true;
            localOutgoing.setMessageType(MessageType::Bankcard);
            localOutgoing.text = QStringLiteral("Vietcombank · 5566778899");
            localOutgoing.setExtra({{"binBank", 970436},
                                   {"bankName", QStringLiteral("Vietcombank")},
                                   {"accountNumber", QStringLiteral("5566778899")},
                                   {"accountHolder", QStringLiteral("LE VAN D")},
                                   {"desc", QStringLiteral("LE VAN D")}});
            client.messageModel()->mergeMessages(QStringLiteral("u-bank-peer"), {localOutgoing});

            const QJsonObject echoRaw{
                {"msgId", "77003"},
                {"cliMsgId", "99001"},
                {"uidFrom", "u-me"},
                {"idTo", "u-bank-peer"},
                {"msgType", "chat.webcontent"},
                {"ts", localOutgoing.ts},
                {"content", QJsonObject{
                    {"title", "Vietcombank · 5566778899"},
                    {"action", "zinstant.bankcard"}
                }}
            };
            emit client.apiClient()->session()->messagesReceived(QJsonArray{echoRaw}, false, false);
            const auto confirmed = client.messageModel()->message(QStringLiteral("u-bank-peer"), QStringLiteral("77003"));
            QCOMPARE(confirmed.extra().value(QStringLiteral("accountHolder")).toString(), QStringLiteral("LE VAN D"));

            QHash<QString, QJsonObject> reloadedRaws;
            const auto reloaded = client.offlineStore()->loadMessages(QStringLiteral("u-bank-peer"), &reloadedRaws, 50);
            bool foundPersisted = false;
            for (const auto& m : reloaded) {
                if (m.id == QLatin1String("77003")) {
                    foundPersisted = reloadedRaws.value(m.id).value(QStringLiteral("content"))
                        .toObject().value(QStringLiteral("zalosBankCard"))
                        .toObject().value(QStringLiteral("accountHolder")).toString() == QLatin1String("LE VAN D");
                    break;
                }
            }
            QVERIFY(foundPersisted);

            const QJsonObject noHolderParams{
                {"action", "zinstant.bankcard"},
                {"binBank", 970422},
                {"numAccBank", "1234567890"}
            };
            const QJsonObject noHolderRaw{
                {"msgId", "77004"},
                {"cliMsgId", "77004"},
                {"uidFrom", "u-bank-peer"},
                {"idTo", "u-me"},
                {"msgType", "chat.webcontent"},
                {"ts", localOutgoing.ts + 1},
                {"content", QJsonObject{
                    {"title", "MB Bank · 1234567890"},
                    {"action", "zinstant.bankcard"},
                    {"params", QString::fromUtf8(QJsonDocument(noHolderParams).toJson(QJsonDocument::Compact))}
                }}
            };
            emit client.apiClient()->session()->messagesReceived(QJsonArray{noHolderRaw}, false, false);
            QCOMPARE(client.messageModel()->message(QStringLiteral("u-bank-peer"), QStringLiteral("77004"))
                         .extra().value(QStringLiteral("accountHolder")).toString(), QString());

            client.bankAccounts()->setAccountsForTesting({QVariantMap{
                {QStringLiteral("accountId"), 11},
                {QStringLiteral("bin"), 970422},
                {QStringLiteral("bankName"), QStringLiteral("MB Bank")},
                {QStringLiteral("numAccBank"), QStringLiteral("1234567890")},
                {QStringLiteral("nameAccBank"), QStringLiteral("PHAM VAN E")},
                {QStringLiteral("isDefault"), true}
            }});
            const auto backfilled = client.messageModel()->message(QStringLiteral("u-bank-peer"), QStringLiteral("77004"));
            QCOMPARE(backfilled.extra().value(QStringLiteral("accountHolder")).toString(), QStringLiteral("PHAM VAN E"));

            QHash<QString, QJsonObject> backfilledRaws;
            client.offlineStore()->loadMessages(QStringLiteral("u-bank-peer"), &backfilledRaws, 50);
            QCOMPARE(backfilledRaws.value(QStringLiteral("77004")).value(QStringLiteral("content"))
                         .toObject().value(QStringLiteral("zalosBankCard"))
                         .toObject().value(QStringLiteral("accountHolder")).toString(),
                     QStringLiteral("PHAM VAN E"));

            QVERIFY(client.bankAccounts()->contains(970422, QStringLiteral("1234 5678 90")));
            QVERIFY(!client.bankAccounts()->contains(970422, QStringLiteral("1234567890"), 11));
            QSignalSpy bankNoticeSpy(&client, &ZaloClient::notice);
            client.bankAccounts()->create(970422, QStringLiteral("1234567890"), QStringLiteral("PHAM VAN E"));
            QCOMPARE(bankNoticeSpy.count(), 1);
            QVERIFY(!client.bankAccounts()->loading());
            QVERIFY(!Zalos::Core::Network::ErrorCatalog::apiError(-263).vi.isEmpty());
            QVERIFY(!Zalos::Core::Network::ErrorCatalog::apiError(-263).en.isEmpty());
        }

        QImage shot(64, 36, QImage::Format_RGB32);
        shot.fill(Qt::darkBlue);
        const QByteArray i420 = imageToI420(shot, QSize(32, 18));
        QCOMPARE(i420.size(), 32 * 18 * 3 / 2);

        if (Zalos::Core::Call::OpenH264::instance().available()) {
            Zalos::Core::Call::CameraSender sender;
            QList<QSize> encodedSizes;
            QList<bool> encodedKeys;
            connect(&sender, &Zalos::Core::Call::CameraSender::frameEncoded, this,
                    [&](bool key, const QByteArray&, int w, int h) {
                encodedKeys << key;
                encodedSizes << QSize(w, h);
            });

            QImage fhd(1920, 1080, QImage::Format_RGB32);
            fhd.fill(Qt::darkGreen);
            sender.processScreenImage(fhd);
            QCOMPARE(encodedSizes.size(), 1);
            QCOMPARE(encodedKeys.first(), true);
            QCOMPARE(encodedSizes.first(), QSize(1280, 720));

            QTest::qWait(110);
            QImage ratio1610(1920, 1200, QImage::Format_RGB32);
            ratio1610.fill(Qt::darkCyan);
            sender.processScreenImage(ratio1610);
            QCOMPARE(encodedSizes.size(), 2);
            QCOMPARE(encodedSizes.last(), QSize(1152, 720));

            if (Zalos::Core::Call::CameraSender::screenAvailable()) {
                QQuickWindow win;
                win.resize(320, 180);
                win.show();
                QVERIFY(QTest::qWaitForWindowExposed(&win));

                Zalos::Core::Call::CameraSender liveSender;
                Zalos::Core::Media::ZVideoSink previewSink;
                QSignalSpy previewSpy(&previewSink, &Zalos::Core::Media::ZVideoSink::videoFrameChanged);
                QSignalSpy liveEncSpy(&liveSender, &Zalos::Core::Call::CameraSender::frameEncoded);
                liveSender.setPreviewSink(&previewSink);
                liveSender.setEncodingEnabled(true);
                QVERIFY(liveSender.startScreen());
                QTRY_VERIFY_WITH_TIMEOUT(previewSpy.count() >= 1 && liveEncSpy.count() >= 1, 2000);
                QCOMPARE(liveEncSpy.first().at(0).toBool(), true);
                liveSender.stop();
                QCOMPARE(previewSpy.last().at(0).value<Zalos::Core::Media::ZVideoFrame>().isValid(), false);
                const auto framesAfterStop = previewSpy.count();
                QVERIFY(liveSender.startScreen());
                liveSender.stop();
                QTest::qWait(150);
                for (auto i = framesAfterStop; i < previewSpy.count(); ++i)
                    QVERIFY(!previewSpy.at(i).at(0).value<Zalos::Core::Media::ZVideoFrame>().isValid());
            }
        }

        auto* calls = client.calls();
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"peerSharing":true,"name":"Peer","since":10})");
        QCOMPARE(calls->peerSharing(), true);
        if (Zalos::Core::Call::CameraSender::encoderAvailable() && Zalos::Core::Call::CameraSender::screenAvailable()) {
            calls->capture()->setScreenShare(true);
            QCOMPARE(calls->capture()->screenShareOn(), true);
            QCOMPARE(calls->capture()->cameraOn(), false);
            calls->capture()->setScreenShare(false);
            QCOMPARE(calls->capture()->screenShareOn(), false);
        }
        calls->injectUiLineForTesting(R"({"type":"close"})");
        calls->hangup();
        QCOMPARE(calls->peerSharing(), false);
    }

    void testCallMinimizeAndNetworkRetry() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        ConversationItem conv;
        conv.id = QStringLiteral("u-call-chat");
        conv.name = QStringLiteral("Call Friend");
        client.conversationModel()->setConversations({conv});
        client.selectConversation(conv.id, conv.name, QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        QObject::connect(&client, &ZaloClient::windowActivationRequested, window, [window]() {
            QMetaObject::invokeMethod(window, "showAndActivate");
        });
        window->resize(1280, 800);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(150);

        auto* calls = client.calls();
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Call Friend","since":1000})");
        QTRY_VERIFY_WITH_TIMEOUT(window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot")) != nullptr, 2000);
        auto* overlay = window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot"));
        auto* callCard = window->findChild<QQuickItem*>(QStringLiteral("callCard"));
        auto* minBtn = window->findChild<QQuickItem*>(QStringLiteral("callMinimizeBtn"));
        QVERIFY(overlay && callCard && minBtn);
        QCOMPARE(overlay->property("minimized").toBool(), false);

        const QPoint minCenter = minBtn->mapToScene(QPointF(minBtn->width() / 2.0, minBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, minCenter);
        QTRY_VERIFY_WITH_TIMEOUT(overlay->property("minimized").toBool(), 1000);
        QCOMPARE(callCard->width(), qRound(300.0 * themeMgr.uiScale()));

        auto* msgInput = window->findChild<QQuickItem*>(QStringLiteral("msgInput"));
        QVERIFY(msgInput != nullptr);
        const QPoint inputCenter = msgInput->mapToScene(QPointF(msgInput->width() / 2.0, msgInput->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, inputCenter);
        QTRY_VERIFY_WITH_TIMEOUT(msgInput->hasActiveFocus(), 1000);
        QSignalSpy sentSpy(&client, &ZaloClient::messageSent);
        for (const QChar ch : QStringLiteral("dang goi")) {
            if (ch == QLatin1Char(' ')) QTest::keyClick(window, Qt::Key_Space);
            else QTest::keyClick(window, Qt::Key(Qt::Key_A + ch.toUpper().unicode() - 'A'));
        }
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE_WITH_TIMEOUT(sentSpy.count(), 1, 1000);
        QCOMPARE(sentSpy.at(0).at(0).toString(), QStringLiteral("dang goi"));

        QQuickItem* expandBtn = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((expandBtn = window->findChild<QQuickItem*>(QStringLiteral("callExpandBtn"))) != nullptr, 1000);
        const QPoint expCenter = expandBtn->mapToScene(QPointF(expandBtn->width() / 2.0, expandBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, expCenter);
        QTRY_VERIFY_WITH_TIMEOUT(!overlay->property("minimized").toBool(), 1000);

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Call Friend","since":1000,"network":{"weak":true}})");
        for (const int scalePercent : {100, 150, 100}) {
            themeMgr.setInterfaceScalePercent(scalePercent);
            QTRY_VERIFY_WITH_TIMEOUT(window->findChild<QQuickItem*>(QStringLiteral("weakNetworkPill")) != nullptr
                                         && window->findChild<QQuickItem*>(QStringLiteral("weakNetworkPill"))->isVisible(), 1000);
            auto* timerPill = window->findChild<QQuickItem*>(QStringLiteral("callTimerPill"));
            auto* weakPill = window->findChild<QQuickItem*>(QStringLiteral("weakNetworkPill"));
            QVERIFY(timerPill && weakPill);
            QVERIFY(timerPill->width() > 0 && timerPill->height() > 0);
            QVERIFY(weakPill->width() > 0 && weakPill->height() > 0);
            QTRY_VERIFY2_WITH_TIMEOUT(weakPill->mapToScene(QPointF(0, 0)).y()
                                          >= timerPill->mapToScene(QPointF(0, timerPill->height())).y(),
                                      "weak connection badge overlaps the call timer", 1000);
        }

        if (Zalos::Core::Call::CameraSender::encoderAvailable() && Zalos::Core::Call::CameraSender::screenAvailable()) {
            calls->capture()->setScreenShare(true);
            QTRY_VERIFY_WITH_TIMEOUT(calls->capture()->screenShareOn(), 1000);
            QTest::qWait(100);
            QVERIFY(!overlay->property("minimized").toBool());
            calls->capture()->setScreenShare(false);
            QTRY_VERIFY_WITH_TIMEOUT(!calls->capture()->screenShareOn(), 1000);
            QVERIFY(!overlay->property("minimized").toBool());
        }

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Call Friend","since":1000,"micVolume":82})");
        calls->injectUiLineForTesting(R"({"type":"micLevel","level":6})");
        QTRY_COMPARE_WITH_TIMEOUT(trayCtrl.callPhase(), QStringLiteral("connected"), 1000);
        QVERIFY(trayCtrl.toolTip().contains(QStringLiteral("Call Friend")));
        QVERIFY(trayCtrl.callStatusAction()->isVisible());
        QVERIFY(trayCtrl.callMuteAction()->isVisible());
        QVERIFY(trayCtrl.callSpeakerAction()->isVisible());
        QVERIFY(trayCtrl.callCameraAction()->isVisible());
        QVERIFY(trayCtrl.callHangupAction()->isVisible());

        trayCtrl.callMuteAction()->trigger();
        QCOMPARE(calls->muted(), true);
        QCOMPARE(trayCtrl.callMuteAction()->isChecked(), true);
        trayCtrl.callMuteAction()->trigger();
        QCOMPARE(calls->muted(), false);
        trayCtrl.callSpeakerAction()->trigger();
        QCOMPARE(calls->speakerOff(), true);

        QCOMPARE(calls->devices()->micVolume(), 82);
        QCOMPARE(calls->devices()->micLevel(), 6);
        auto* settingsBtn = window->findChild<QQuickItem*>(QStringLiteral("callSettingsBtn"));
        QVERIFY(settingsBtn != nullptr);
        QVERIFY(window->findChild<QQuickItem*>(QStringLiteral("callDeviceMenu")) == nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(settingsBtn->isVisible(), 1000);
        const QPoint settingsCenter = settingsBtn->mapToScene(QPointF(settingsBtn->width() / 2.0, settingsBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, settingsCenter);
        QQuickItem* deviceMenu = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((deviceMenu = window->findChild<QQuickItem*>(QStringLiteral("callDeviceMenu"))) != nullptr && deviceMenu->isVisible(), 1000);
        calls->devices()->setMicVolume(65);
        QCOMPARE(calls->devices()->micVolume(), 65);
        calls->devices()->selectAudioDevice(QStringLiteral("mic"), QStringLiteral("test_mic_id"));
        calls->devices()->selectAudioDevice(QStringLiteral("speaker"), QStringLiteral("test_spk_id"));
        QCOMPARE(calls->devices()->selectedMicId(), QStringLiteral("test_mic_id"));
        QCOMPARE(calls->devices()->selectedSpeakerId(), QStringLiteral("test_spk_id"));

        const bool prevCloseToTray = client.settings()->closeToTray();
        client.setTrayAvailableForTesting(1);
        client.settings()->setCloseToTray(false);
        window->close();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        QCOMPARE(calls->phase(), QStringLiteral("connected"));
        QCOMPARE(trayCtrl.callPhase(), QStringLiteral("connected"));

        trayCtrl.callStatusAction()->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);

        client.setTrayAvailableForTesting(0);
        overlay->setProperty("minimized", false);
        window->close();
        QTRY_VERIFY_WITH_TIMEOUT(overlay->property("minimized").toBool(), 1000);
        QVERIFY(window->isVisible());
        QCOMPARE(calls->phase(), QStringLiteral("connected"));
        window->showNormal();
        overlay->setProperty("minimized", false);

        trayCtrl.callHangupAction()->trigger();
        QTRY_COMPARE_WITH_TIMEOUT(calls->phase(), QString(), 1000);
        QCOMPARE(trayCtrl.callPhase(), QString());
        QVERIFY(!trayCtrl.callStatusAction()->isVisible());
        QVERIFY(!trayCtrl.callHangupAction()->isVisible());

        client.setTrayAvailableForTesting(1);
        window->hide();
        QTRY_VERIFY_WITH_TIMEOUT(!window->isVisible(), 1000);
        QCoreApplication::processEvents();
        calls->injectUiLineForTesting(R"({"type":"state","phase":"incoming","video":false,"name":"Incoming Friend"})");
        QTRY_VERIFY_WITH_TIMEOUT(window->isVisible(), 1000);
        QCOMPARE(trayCtrl.callPhase(), QStringLiteral("incoming"));
        QVERIFY(trayCtrl.callAcceptAction()->isVisible());
        trayCtrl.callRejectAction()->trigger();
        calls->hangup();
        client.setTrayAvailableForTesting(-1);
        client.settings()->setCloseToTray(prevCloseToTray);
        QSettings().remove(QStringLiteral("settings/closeToTray"));
        calls->devices()->selectAudioDevice(QStringLiteral("mic"), QString());
        calls->devices()->selectAudioDevice(QStringLiteral("speaker"), QString());

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        int hits = 0;
        connect(&server, &QTcpServer::newConnection, this, [&server, &hits]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                const int attempt = ++hits;
                connect(sock, &QTcpSocket::readyRead, sock, [sock, attempt]() {
                    sock->readAll();
                    if (attempt == 1) {
                        sock->write("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    } else {
                        const QByteArray body = R"({"error_code":0,"data":{"ok":true}})";
                        sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    }
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        auto* session = client.apiClient()->session();
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        session->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'A').toBase64())},
            {"zpw_service_map_v3", QJsonObject{{"chat", QJsonArray{baseUrl}}}}
        });
        bool apiDone = false;
        bool apiOk = false;
        QJsonValue apiData;
        session->apiGet(QStringLiteral("chat"), QStringLiteral("/api/test/retry"), QJsonObject{},
                        [&](bool ok, const QJsonValue& data, const QString&, int) {
            apiDone = true;
            apiOk = ok;
            apiData = data;
        });
        QTRY_VERIFY_WITH_TIMEOUT(apiDone, 3000);
        QCOMPARE(apiOk, true);
        QCOMPARE(hits, 2);
        QCOMPARE(apiData.toObject().value("ok").toBool(), true);
    }

    void testPeerSignalRequestsAndHoldState() {
        using namespace Zalos::Core::Call;
        QString path;
        QJsonObject params;
        auto ask = [&](int command, const QJsonObject& data) {
            const std::optional<CallWire::SignalRequest> request = CallWire::signalRequest(command, data, QStringLiteral("imei-1"));
            path = request ? request->path : QString();
            params = request ? request->params : QJsonObject();
            return request.has_value();
        };
        QVERIFY(ask(411, QJsonObject{{"toId", "peer-1"}, {"callId", 42}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/holdreq"));
        QCOMPARE(params.value("toId").toString(), QStringLiteral("peer-1"));
        QCOMPARE(params.value("callId").toInt(), 42);
        QVERIFY(!params.contains(QStringLiteral("imei")));
        QVERIFY(ask(413, QJsonObject{{"toId", "peer-1"}, {"callId", 42}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/unholdreq"));
        QVERIFY(ask(412, QJsonObject{{"toId", "peer-1"}, {"callId", 42}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/holdresp"));
        QCOMPARE(params.value("toId").toString(), QStringLiteral("peer-1"));
        QCOMPARE(params.value("callId").toInt(), 42);
        QCOMPARE(params.value("status").toInt(-1), 0);
        QVERIFY(!params.contains(QStringLiteral("imei")));
        QVERIFY(ask(414, QJsonObject{{"toId", "peer-1"}, {"callId", 42}, {"status", 1}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/unholdresp"));
        QCOMPARE(params.value("toId").toString(), QStringLiteral("peer-1"));
        QCOMPARE(params.value("callId").toInt(), 42);
        QCOMPARE(params.value("status").toInt(-1), 1);
        QVERIFY(!params.contains(QStringLiteral("imei")));
        QVERIFY(ask(12056,
                    QJsonObject{{"callId", 42}, {"calleeId", "peer-1"}, {"toId", "peer-1"},
                                {"uidTo", "peer-1"}, {"status", 1}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/requestaudio2video"));
        QCOMPARE(params.value("imei").toString(), QStringLiteral("imei-1"));
        QCOMPARE(params.value("status").toInt(), 1);
        QVERIFY(ask(12065,
                    QJsonObject{{"callId", 42}, {"calleeId", "peer-1"}, {"toId", "peer-1"},
                                {"uidTo", "peer-1"}, {"status", 0}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/sharescreen"));
        QCOMPARE(params.value("status").toInt(), 0);
        QVERIFY(ask(12043,
                    QJsonObject{{"userId", 7}, {"callId", 42}, {"hostCall", 9}, {"status", 1},
                                {"srcJoinCall", 1}, {"audioState", 0}, {"videoState", 1},
                                {"data", ""}}));
        QCOMPARE(path, QStringLiteral("/api/voicecall/group/join"));
        QCOMPARE(params.value("hostCall").toInt(), 9);
        QCOMPARE(params.value("srcJoinCall").toInt(), 1);
        QVERIFY(!params.contains(QStringLiteral("imei")));
        QVERIFY(!ask(77777, QJsonObject()));

        ZaloClient client;
        auto* calls = client.calls();
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":false,"name":"Fixture","since":1,"held":true,"peerHeld":true,"upgradeRequest":true})");
        QVERIFY(calls->held());
        QVERIFY(calls->peerHeld());
        QVERIFY(calls->upgradeRequest());
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":false,"name":"Fixture","since":1})");
        QVERIFY(!calls->held());
        QVERIFY(!calls->peerHeld());
        QVERIFY(!calls->upgradeRequest());
    }

    void testCallHangupPreUiSocketAndGroupSignalParams() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QByteArray capturedUrl;
        bool requestDone = false;
        connect(&server, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                    const QByteArray raw = sock->readAll();
                    const int sp1 = raw.indexOf(' ');
                    const int sp2 = raw.indexOf(' ', sp1 + 1);
                    if (sp1 >= 0 && sp2 > sp1) capturedUrl = raw.mid(sp1 + 1, sp2 - sp1 - 1);
                    const QByteArray body = R"({"error_code":0,"data":{"ok":true}})";
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                    requestDone = true;
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        const QString keyB64 = QString::fromLatin1(QByteArray(32, 'B').toBase64());
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", keyB64},
            {"zpw_service_map_v3", QJsonObject{{"voice_call", QJsonArray{baseUrl}}}}
        });

        auto* calls = client.calls();
        calls->callSendSignalForTesting(12438, QJsonObject{
            {"callId", 1456789012},
            {"hostCall", 777001},
            {"data", "{}"}
        });
        QTRY_VERIFY_WITH_TIMEOUT(requestDone, 3000);
        const QUrlQuery q(QUrl(QString::fromUtf8(capturedUrl)).query(QUrl::FullyDecoded));
        const QString encParams = QUrl::fromPercentEncoding(q.queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
        bool decOk = false;
        const QByteArray dec = Zalos::Core::Network::ZaloCrypto::decodeAES(keyB64, encParams, &decOk);
        QVERIFY(decOk);
        const QJsonObject obj = QJsonDocument::fromJson(dec).object();
        QCOMPARE(obj.value("callId").toInt(), 1456789012);
        QCOMPARE(obj.value("hostCall").toInt(), 777001);
        QVERIFY(!obj.contains(QStringLiteral("calleeId")));
        QVERIFY(!obj.contains(QStringLiteral("callType")));
        QVERIFY(!obj.contains(QStringLiteral("partners")));
        QVERIFY(!obj.contains(QStringLiteral("groupId")));

        if (calls->isAvailable()) {
            calls->startVoiceCall(QStringLiteral("u-cancel"), QStringLiteral("Cancel Target"), QString());
            QCOMPARE(calls->phase(), QStringLiteral("outgoing"));
            calls->hangup();
            QCOMPARE(calls->phase(), QString());
            QCOMPARE(calls->pendingEngineFrameCountForTesting(), 0);
        } else {
            calls->injectUiLineForTesting(R"({"type":"state","phase":"outgoing","video":false,"name":"Cancel Target"})");
            QCOMPARE(calls->phase(), QStringLiteral("outgoing"));
            calls->hangup();
            QCOMPARE(calls->phase(), QString());
        }
    }

    void testCallsPlacedByThisAccountDoNotRing() {
        using Zalos::Core::Call::CallWire::placedByOwnAccount;
        const QString request = QStringLiteral("request");
        const QString group = QStringLiteral("group_request");
        const QString me = QStringLiteral("u-me");
        QVERIFY(placedByOwnAccount(request, QJsonObject{{"uidN", "u-me"}}, me));
        QVERIFY(!placedByOwnAccount(request, QJsonObject{{"uidN", "u-peer"}}, me));
        QVERIFY(!placedByOwnAccount(request, QJsonObject{}, me));
        QVERIFY(!placedByOwnAccount(request, QJsonObject{{"uidN", ""}}, QString()));
        QVERIFY(!placedByOwnAccount(QStringLiteral("answer"), QJsonObject{{"uidN", "u-me"}}, me));
        QVERIFY(placedByOwnAccount(group, QJsonObject{{"fromId", 501}, {"receiverId", 501}}, me));
        QVERIFY(placedByOwnAccount(group, QJsonObject{{"fromId", 0}, {"hostCall", "501"}, {"receiverId", 501}}, me));
        QVERIFY(!placedByOwnAccount(group, QJsonObject{{"fromId", 502}, {"hostCall", 502}, {"receiverId", 501}}, me));
        QVERIFY(!placedByOwnAccount(group, QJsonObject{{"fromId", 0}, {"receiverId", 0}}, me));
        QVERIFY(!placedByOwnAccount(group, QJsonObject{}, me));

        CallBridge bridge(nullptr);
        bridge.setLocalUser(me, QStringLiteral("Fixture Me"), QString());
        QSignalSpy groupCalls(&bridge, &CallBridge::groupCallIncoming);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bridge.handleVoipControl(QJsonObject{{"act", "request"}, {"data", QJsonObject{{"callId", "7001"}, {"uidN", "u-me"}, {"ts", now}}}});
        bridge.handleVoipControl(QJsonObject{{"act", "group_request"}, {"data", QJsonObject{
            {"id", "7002"}, {"groupId", "601"}, {"fromId", 501}, {"receiverId", 501}, {"ts", now}}}});
        QVERIFY(bridge.findChild<QProcess*>() == nullptr);
        QCOMPARE(groupCalls.count(), 0);
        QCOMPARE(bridge.phase(), QString());
    }

    void testCallEndAndNotificationRecovery() {
        {
            ZaloClient client;
            ZaloSession* session = client.apiClient()->session();
            QSignalSpy voipSpy(session, &ZaloSession::voipControlReceived);
            const QJsonObject inner{
                {"act_type", "voip"},
                {"act", "end_call"},
                {"data", QJsonObject{{"callId", QJsonValue::Null}, {"ts", QDateTime::currentMSecsSinceEpoch() - 180000}}}
            };
            session->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QString::fromUtf8(QJsonDocument(inner).toJson(QJsonDocument::Compact))}}});
            QCOMPARE(voipSpy.count(), 1);
            QCOMPARE(voipSpy.at(0).at(0).toJsonObject().value(QStringLiteral("act")).toString(), QStringLiteral("end_call"));
        }

        {
            CallBridge bridge(nullptr);
            bridge.handleVoipControl(QJsonObject{
                {"act", "request"},
                {"data", QJsonObject{{"callId", "999"}, {"ts", QDateTime::currentMSecsSinceEpoch() - 120000}}}
            });
            QVERIFY(bridge.findChild<QProcess*>() == nullptr);

            bridge.startVoiceCall(QStringLiteral("u-call-end"), QStringLiteral("Peer"), QString());
            QVERIFY(bridge.findChild<QProcess*>() != nullptr);
            const int before = bridge.pendingEngineFrameCountForTesting();
            const qint64 staleTs = QDateTime::currentMSecsSinceEpoch() - 180000;
            bridge.handleVoipControl(QJsonObject{
                {"act", "end_call"},
                {"data", QJsonObject{{"callId", "999"}, {"ts", staleTs}}}
            });
            QCOMPARE(bridge.pendingEngineFrameCountForTesting(), before + 1);
            bridge.shutdown();
        }

        {
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.settings()->setNotifyNewMessage(true);
            auto* calls = client.calls();
            calls->injectUiLineForTesting(R"({"type":"state","phase":"outgoing","name":"Peer","avatar":"","since":0})");
            calls->injectUiLineForTesting(R"({"type":"close","statusCode":"ended"})");
            QCOMPARE(calls->phase(), QStringLiteral("ended"));

            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const QJsonObject msg{
                {"msgId", "m-after-call-1"},
                {"cliMsgId", "m-after-call-1"},
                {"uidFrom", "u-peer-after"},
                {"idTo", "u-me"},
                {"dName", "Peer After"},
                {"msgType", "webchat"},
                {"content", "Message after call ended"},
                {"ts", QString::number(now)}
            };
            emit client.apiClient()->session()->messagesReceived(QJsonArray{msg}, false, false);
            QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:u-peer-after")), 1);
        }
    }

    void testCallStatusTextsInBothLanguages() {
        struct Row {
            const char* code;
            const char* vi;
            const char* en;
        };
        const Row plain[] = {
            {"ringing", "Đang đổ chuông...", "Ringing..."},
            {"groupRinging", "Đang đổ chuông...", "Ringing..."},
            {"disconnected", "Mất kết nối với bộ gọi điện", "Lost connection to the call engine"},
            {"recipientUnreachable", "Người nhận không liên lạc được", "The recipient can't be reached"},
            {"recipientNoAnswer", "Người nhận không trả lời", "No answer"},
            {"recipientDeclined", "Người nhận đã từ chối cuộc gọi", "The recipient declined the call"},
            {"callFailed", "Không gọi được", "Couldn't place the call"},
            {"serverUnreachable", "Không kết nối được máy chủ cuộc gọi", "Couldn't reach the call server"},
            {"groupUnsupported", "Gọi nhóm chưa được hỗ trợ trên Linux", "Group calls aren't supported on Linux yet"},
            {"groupCallIgnored", "Đã bỏ qua cuộc gọi nhóm", "Group call ignored"},
            {"groupCallFailed", "Không gọi được nhóm", "Couldn't start the group call"},
            {"groupCallFailedReason", "Không gọi được nhóm. Kiểm tra kết nối mạng rồi thử lại.",
             "Couldn't start the group call. Check your connection and try again."},
            {"groupJoinRejected", "Không vào được cuộc gọi nhóm (máy chủ từ chối)",
             "Couldn't join the group call (refused by the server)"},
            {"groupJoinFailed", "Không vào được cuộc gọi nhóm. Kiểm tra kết nối mạng rồi thử lại.",
             "Couldn't join the group call. Check your connection and try again."},
            {"groupJoinBusy", "Bạn đang trong một cuộc gọi khác", "You're already in another call"},
            {"holdFailed", "Không giữ máy được. Thử lại sau.", "Couldn't put the call on hold. Try again later."},
            {"resumeFailed", "Không tiếp tục được cuộc gọi. Thử lại sau.", "Couldn't resume the call. Try again later."},
            {"videoUpgradeFailed", "Không chuyển được sang video", "Couldn't switch the call to video"},
            {"groupDeclined", "Đã từ chối cuộc gọi nhóm", "Group call declined"},
            {"groupKicked", "Bạn đã bị mời ra khỏi cuộc gọi", "You were removed from the call"},
            {"groupNoAnswer", "Không ai trả lời", "Nobody answered"},
            {"groupCancelled", "Đã hủy cuộc gọi nhóm", "Group call cancelled"},
            {"groupWaitingOthers", "Đang chờ người khác...", "Waiting for others..."},
            {"audioMicSpeakerFailed", "Không mở được micro và loa. Hãy kiểm tra thiết bị âm thanh trong cài đặt hệ thống.",
             "Couldn't open the microphone and speaker. Check the sound devices in your system settings."},
            {"audioMicFailed", "Không mở được micro, người kia không nghe thấy bạn. Hãy kiểm tra micro trong cài đặt hệ thống.",
             "Couldn't open the microphone, so the other person can't hear you. Check the microphone in your system settings."},
            {"audioSpeakerFailed", "Không phát được âm thanh ra loa. Hãy kiểm tra loa trong cài đặt hệ thống.",
             "Couldn't play sound on the speaker. Check the speaker in your system settings."},
            {"screen_capture_unavailable", "Máy này chưa chia sẻ được màn hình, nên không có gì được chia sẻ.",
             "Screen sharing isn't available on this computer, so nothing is shared."},
        };
        for (const Row& row : plain) {
            const CallNotice notice{QString::fromLatin1(row.code), QStringLiteral("An"), 3, 65, {QStringLiteral("Bình")}};
            QCOMPARE(callStatusText(notice, false), QString::fromUtf8(row.vi));
            QCOMPARE(callStatusText(notice, true), QString::fromUtf8(row.en));
        }

        struct ParamRow {
            CallNotice notice;
            const char* vi;
            const char* en;
        };
        const QString an = QStringLiteral("An");
        const ParamRow withParams[] = {
            {{"endedWithDuration", {}, 0, 65.9, {}}, "Cuộc gọi đã kết thúc · 01:05", "Call ended · 01:05"},
            {{"endedWithDuration", {}, 0, 6000, {}}, "Cuộc gọi đã kết thúc · 100:00", "Call ended · 100:00"},
            {{"endedWithDuration", {}, 0, -5, {}}, "Cuộc gọi đã kết thúc · 00:00", "Call ended · 00:00"},
            {{"memberNoAnswer", an, 0, 0, {}}, "An không trả lời", "An did not answer"},
            {{"memberNoAnswer", {}, 0, 0, {}}, "Một thành viên không trả lời", "A member did not answer"},
            {{"memberDeclined", an, 0, 0, {}}, "An đã từ chối", "An declined"},
            {{"memberDeclined", {}, 0, 0, {}}, "Một thành viên đã từ chối", "A member declined"},
            {{"memberBusy", an, 0, 0, {}}, "An đang bận", "An is busy"},
            {{"memberNotJoined", an, 0, 0, {}}, "An không tham gia cuộc gọi", "An did not join the call"},
            {{"groupInviteFailed", an, 0, 0, {}}, "Chưa mời được An. Thử lại sau.", "Couldn't invite An. Try again later."},
            {{"groupInviteFailed", {}, 0, 0, {}}, "Chưa mời được thành viên này. Thử lại sau.", "Couldn't invite this member. Try again later."},
            {{"groupFull", {}, 0, 0, {}}, "Cuộc gọi đã đủ người", "The call is full"},
            {{"incomingGroupInvite", an, 0, 0, {}}, "An mời bạn vào cuộc gọi nhóm", "An invited you to a group call"},
            {{"incomingGroupInvite", {}, 0, 0, {}}, "Ai đó mời bạn vào cuộc gọi nhóm", "Someone invited you to a group call"},
            {{"incomingGroupUnsupported", an, 0, 0, {}}, "An đang gọi nhóm. Zalos không vào được cuộc gọi này, hãy nghe trên điện thoại.",
             "An is calling the group. Zalos can't join this call, so please answer on your phone."},
            {{"incomingGroupUnsupported", {}, 0, 0, {}}, "Ai đó đang gọi nhóm. Zalos không vào được cuộc gọi này, hãy nghe trên điện thoại.",
             "Someone is calling the group. Zalos can't join this call, so please answer on your phone."},
            {{"groupParticipants", {}, 3, 0, {an, QString()}}, "3 người: Bạn, An, Thành viên", "3 people: You, An, Participant"},
            {{"groupParticipants", {}, 0, 0, {}}, "0 người: Bạn, ", "0 people: You, "},
            {{"", an, 3, 65, {an}}, "", ""},
            {{"calling", an, 3, 65, {an}}, "", ""},
        };
        for (const ParamRow& row : withParams) {
            QCOMPARE(callStatusText(row.notice, false), QString::fromUtf8(row.vi));
            QCOMPARE(callStatusText(row.notice, true), QString::fromUtf8(row.en));
        }

        const Zalos::Core::Platform::TextUtils utils;
        for (const double seconds : {0.0, 9.999, 59.0, 3600.0, qQNaN(), qInf()}) {
            const CallNotice ended{QStringLiteral("endedWithDuration"), {}, 0, seconds, {}};
            QCOMPARE(callStatusText(ended, true), QStringLiteral("Call ended · ") + utils.clockText(seconds));
        }
    }

    void testCallPhaseTextsInBothLanguages() {
        struct Row {
            const char* phase;
            bool video;
            bool group;
            const char* vi;
            const char* en;
        };
        const Row rows[] = {
            {"outgoing", false, false, "Đang gọi...", "Calling..."},
            {"outgoing", true, false, "Đang gọi video...", "Calling video..."},
            {"outgoing", false, true, "Đang gọi nhóm...", "Calling group..."},
            {"outgoing", true, true, "Đang gọi video nhóm...", "Calling group video..."},
            {"incoming", false, false, "Cuộc gọi thoại đến", "Incoming audio call"},
            {"incoming", true, false, "Cuộc gọi video đến", "Incoming video call"},
            {"incoming", false, true, "Cuộc gọi nhóm đến", "Incoming group call"},
            {"incoming", true, true, "Cuộc gọi video nhóm đến", "Incoming group video call"},
            {"connecting", false, false, "Đang kết nối...", "Connecting..."},
            {"connecting", true, false, "Đang kết nối video...", "Connecting video..."},
            {"connecting", false, true, "Đang kết nối...", "Connecting..."},
            {"connecting", true, true, "Đang kết nối video...", "Connecting video..."},
            {"ended", false, false, "Cuộc gọi đã kết thúc", "Call ended"},
            {"ended", true, false, "Cuộc gọi video đã kết thúc", "Video call ended"},
            {"ended", false, true, "Cuộc gọi nhóm đã kết thúc", "Group call ended"},
            {"ended", true, true, "Cuộc gọi nhóm đã kết thúc", "Group call ended"},
            {"connected", false, false, "", ""},
            {"connected", false, true, "", ""},
            {"", false, false, "", ""},
        };
        const CallNotice ringing{QStringLiteral("ringing"), {}, 0, 0, {}};
        for (const Row& row : rows) {
            const QString phase = QString::fromLatin1(row.phase);
            for (const char* code : {"", "calling"}) {
                const CallNotice unknown{QString::fromLatin1(code), {}, 0, 0, {}};
                QCOMPARE(callPhaseText(phase, row.video, row.group, unknown, false), QString::fromUtf8(row.vi));
                QCOMPARE(callPhaseText(phase, row.video, row.group, unknown, true), QString::fromUtf8(row.en));
            }
            const bool silent = phase == QLatin1String("connected") && !row.group;
            QCOMPARE(callPhaseText(phase, row.video, row.group, ringing, true), silent ? QString() : QStringLiteral("Ringing..."));
        }
        const CallNotice mic{QStringLiteral("holdFailed"), {}, 0, 0, {}};
        QCOMPARE(callNoticeText(QStringLiteral("connected"), mic, false), QStringLiteral("Không giữ máy được. Thử lại sau."));
        QCOMPARE(callNoticeText(QStringLiteral("ended"), mic, false), QString());
        QCOMPARE(callNoticeText(QStringLiteral("connected"), {}, false), QString());
    }

    void testRingingStopsOnceTheCallHasFailed() {
        CallBridge bridge(nullptr);
        QCOMPARE(bridge.ringKind(), QString());
        bridge.injectUiLineForTesting(R"({"type":"state","phase":"incoming","name":"Peer"})");
        QCOMPARE(bridge.ringKind(), QStringLiteral("ringtone"));
        for (const char* ringing : {"", "ringing", "groupRinging"}) {
            bridge.injectUiLineForTesting(QByteArray(R"({"type":"state","phase":"outgoing","group":true,"statusCode":")") + ringing + "\"}");
            QCOMPARE(bridge.ringKind(), QStringLiteral("ringback"));
        }
        for (const char* failed : {"groupCallFailed", "groupCallFailedReason", "groupJoinRejected", "callFailed", "serverUnreachable"}) {
            bridge.injectUiLineForTesting(QByteArray(R"({"type":"state","phase":"outgoing","group":true,"statusCode":")") + failed + "\"}");
            QVERIFY2(bridge.ringKind().isEmpty(), failed);
        }
        bridge.injectUiLineForTesting(R"({"type":"state","phase":"connected","name":"Peer"})");
        QCOMPARE(bridge.ringKind(), QString());
    }

    void testCallTextsFollowStateAndLanguage() {
        CallBridge bridge(nullptr);
        bridge.injectUiLineForTesting(R"({"type":"state","phase":"outgoing","name":"Peer"})");
        CallTexts texts;
        QCOMPARE(texts.phaseText(), QString());
        texts.setCalls(&bridge);
        QCOMPARE(texts.phaseText(), QStringLiteral("Calling..."));
        QSignalSpy phaseSpy(&texts, &CallTexts::phaseTextChanged);
        QSignalSpy noticeSpy(&texts, &CallTexts::noticeTextChanged);

        texts.setEnglish(false);
        QCOMPARE(phaseSpy.count(), 1);
        QCOMPARE(noticeSpy.count(), 0);
        QCOMPARE(texts.phaseText(), QStringLiteral("Đang gọi..."));

        bridge.injectUiLineForTesting(R"({"type":"state","phase":"outgoing","name":"Peer","muted":true})");
        QCOMPARE(phaseSpy.count(), 1);
        bridge.injectUiLineForTesting(R"({"type":"state","phase":"outgoing","name":"Peer","video":true})");
        QCOMPARE(texts.phaseText(), QStringLiteral("Đang gọi video..."));
        bridge.injectUiLineForTesting(R"({"type":"state","phase":"outgoing","name":"Peer","video":true,"statusCode":"ringing"})");
        QCOMPARE(texts.phaseText(), QStringLiteral("Đang đổ chuông..."));

        bridge.injectUiLineForTesting(
            R"({"type":"state","phase":"connected","group":true,"statusCode":"groupParticipants","statusParams":{"count":3,"names":["An",""]},"noticeCode":"memberNoAnswer","noticeParams":{"inviter":"An"}})");
        QCOMPARE(texts.phaseText(), QStringLiteral("3 người: Bạn, An, Thành viên"));
        QCOMPARE(texts.noticeText(), QStringLiteral("An không trả lời"));
        QCOMPARE(noticeSpy.count(), 1);
        texts.setEnglish(true);
        QCOMPARE(texts.phaseText(), QStringLiteral("3 people: You, An, Participant"));
        QCOMPARE(texts.noticeText(), QStringLiteral("An did not answer"));
        bridge.injectUiLineForTesting(
            R"({"type":"state","phase":"connected","group":true,"statusCode":"groupParticipants","statusParams":{"count":2,"names":["An"]}})");
        QCOMPARE(texts.phaseText(), QStringLiteral("2 people: You, An"));
        QCOMPARE(texts.noticeText(), QString());

        bridge.injectUiLineForTesting(R"({"type":"close","statusCode":"endedWithDuration","statusParams":{"duration":65}})");
        QCOMPARE(texts.phaseText(), QStringLiteral("Call ended · 01:05"));
        texts.setCalls(nullptr);
        QCOMPARE(texts.phaseText(), QString());
    }

    void testCallVideoNoteNamesTheFirstTrouble() {
        const auto note = [](const char* error, bool codecMissing, bool video, bool noCamera, bool sharing) {
            return callVideoNoteText({QString::fromLatin1(error), codecMissing, video, noCamera, sharing}, true);
        };
        QCOMPARE(note("", false, true, false, false), QString());
        QCOMPARE(note("", true, false, false, false), QString());
        QVERIFY(note("", true, true, true, false).startsWith(QStringLiteral("OpenH264 is not installed")));
        QVERIFY(note("", true, false, false, true).startsWith(QStringLiteral("OpenH264 is not installed")));
        QCOMPARE(note("no_screen", false, true, true, false), QStringLiteral("No screen found to share."));
        const QString noCamera = QStringLiteral("No camera found: the other person only hears you.");
        QCOMPARE(note("", false, true, true, false), noCamera);
        QCOMPARE(note("no_camera", false, true, false, false), noCamera);
        QCOMPARE(note("no_camera", false, false, false, false), QString());
        QCOMPARE(note("screen_capture_unavailable", false, false, false, false),
                 QStringLiteral("Screen sharing isn't available on this computer, so nothing is shared."));
        QCOMPARE(note("no_encoder", false, true, false, false), QString());
        QCOMPARE(note("camera_busy", false, true, false, false), QStringLiteral("Couldn't open the camera. Another app may be using it."));
        QCOMPARE(callVideoNoteText({QStringLiteral("no_screen"), false, true, false, false}, false),
                 QStringLiteral("Không tìm thấy màn hình để chia sẻ."));
    }

    void testCallDurationRunsOnlyWhileConnected() {
        CallBridge bridge(nullptr);
        CallTexts texts;
        texts.setCalls(&bridge);
        const auto state = [&bridge](const char* phase, qint64 since) {
            const QJsonObject line{{"type", "state"}, {"name", "Peer"}, {"phase", phase}, {"since", since}};
            bridge.injectUiLineForTesting(QJsonDocument(line).toJson(QJsonDocument::Compact));
        };
        state("outgoing", 0);
        QCOMPARE(texts.durationText(), QString());
        state("connected", QDateTime::currentMSecsSinceEpoch() - 65200);
        QCOMPARE(texts.durationText(), QStringLiteral("01:05"));
        QTRY_COMPARE_WITH_TIMEOUT(texts.durationText(), QStringLiteral("01:06"), 3000);

        texts.setTicking(false);
        const QString paused = texts.durationText();
        QTest::qWait(1200);
        QCOMPARE(texts.durationText(), paused);
        texts.setTicking(true);
        QVERIFY(texts.durationText() != paused);
        bridge.injectUiLineForTesting(R"({"type":"close"})");
        QCOMPARE(texts.durationText(), QString());
    }

    void testCallAndShortcutTextsSwitchLanguageAtOnce() {
        ZaloClient client;
        const QString savedLanguage = client.appLanguage();
        const auto restoreLanguage = qScopeGuard([&]() { client.setAppLanguage(savedLanguage); });
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setAppLanguage(QStringLiteral("vi"));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        const std::function<bool(QQuickItem*, const QString&)> shows = [&](QQuickItem* item, const QString& text) {
            if (!item) return false;
            if (item->property("text").toString() == text) return true;
            const QList<QQuickItem*> children = item->childItems();
            return std::any_of(children.cbegin(), children.cend(), [&](QQuickItem* child) { return shows(child, text); });
        };

        client.ui()->setShowShortcutsHelp(true);
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("shortcutsDialogCard")) != nullptr);
        auto* card = window->findChild<QQuickItem*>(QStringLiteral("shortcutsDialogCard"));
        QTRY_VERIFY(shows(card, QStringLiteral("Khóa Zalos")));
        QVERIFY(shows(card, QStringLiteral("Soạn tin")));
        client.setAppLanguage(QStringLiteral("en"));
        QVERIFY(shows(card, QStringLiteral("Lock Zalos")));
        QVERIFY(shows(card, QStringLiteral("Composer")));
        QVERIFY(!shows(card, QStringLiteral("Khóa Zalos")));
        client.ui()->setShowShortcutsHelp(false);

        client.calls()->injectUiLineForTesting(
            R"({"type":"state","phase":"outgoing","name":"Fixture Friend","noticeCode":"holdFailed"})");
        QTRY_VERIFY(window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot")) != nullptr);
        auto* overlay = window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot"));
        QTRY_VERIFY(shows(overlay, QStringLiteral("Calling...")));
        QVERIFY(shows(overlay, QStringLiteral("Couldn't put the call on hold. Try again later.")));
        client.setAppLanguage(QStringLiteral("vi"));
        QVERIFY(shows(overlay, QStringLiteral("Đang gọi...")));
        QVERIFY(shows(overlay, QStringLiteral("Không giữ máy được. Thử lại sau.")));
        QVERIFY(!shows(overlay, QStringLiteral("Calling...")));
        client.calls()->injectUiLineForTesting(R"({"type":"close","statusCode":"ended"})");
        client.calls()->hangup();
    }

    void testCallEndedStageIsUniform() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(960, 680));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* calls = client.calls();
        QTemporaryDir dir;
        QImage flat(64, 64, QImage::Format_RGB32);
        flat.fill(QColor(90, 120, 150));
        const QString flatPath = dir.filePath(QStringLiteral("flat.png"));
        QVERIFY(flat.save(flatPath));
        QStringList bad;
        for (const bool custom : {false, true}) {
            if (custom) client.settings()->setChatBackgroundImage(flatPath);
            client.settings()->setChatBackgroundMode(custom ? QStringLiteral("custom") : QStringLiteral("none"));
            for (int theme = 0; theme < 9; ++theme) {
                const int mode = theme < 4 ? 0 : (theme < 8 ? 1 : 2);
                themeMgr.setThemeMode(mode);
                if (mode == 0) themeMgr.setLightVariant(theme);
                if (mode == 1) themeMgr.setDarkVariant(theme - 4);
                for (const char* phase : {"incoming", "outgoing", "connected"}) {
                    const QJsonObject state{{"type", "state"}, {"phase", phase}, {"name", "Fixture Caller"}, {"avatar", ""}, {"since", 0}};
                    calls->injectUiLineForTesting(QJsonDocument(state).toJson(QJsonDocument::Compact));
                    TestSupport::waitForUiSettled(window, 120);
                    window->grabWindow();
                    const QJsonObject close{{"type", "close"}, {"statusCode", "ended"}};
                    calls->injectUiLineForTesting(QJsonDocument(close).toJson(QJsonDocument::Compact));
                    QCOMPARE(calls->phase(), QStringLiteral("ended"));
                    TestSupport::waitForUiSettled(window, 120);
                    const QImage shot = window->grabWindow();
                    const qreal dpr = shot.devicePixelRatio();
                    const int x = qRound(24 * dpr);
                    const QColor ref = shot.pixelColor(x, shot.height() / 2);
                    int worst = 0;
                    for (int y = shot.height() / 2; y < shot.height() - 1; ++y) {
                        const QColor c = shot.pixelColor(x, y);
                        worst = qMax(worst, qAbs(c.red() - ref.red()) + qAbs(c.green() - ref.green()) + qAbs(c.blue() - ref.blue()));
                    }
                    if (worst > 6) {
                        const QString name = QStringLiteral("call_ended_%1_%2_%3").arg(custom ? 1 : 0).arg(theme).arg(QLatin1String(phase));
                        bad << QStringLiteral("%1:%2").arg(name).arg(worst);
                        if (bad.size() <= 4) shot.save(QStringLiteral(ZALOS_BUILD_DIR "/") + name + QStringLiteral(".png"));
                    }
                    calls->hangup();
                }
            }
        }
        QVERIFY2(bad.isEmpty(), qPrintable(bad.join(QLatin1Char(' '))));
    }

    void testVideoFramesConvertTheSameWay() {
        using Zalos::Core::Media::ZVideoFrame;
        const auto frameOf = [](QSize size, ZVideoFrame::PixelFormat format) {
            ZVideoFrame frame(size, format);
            const int planes = format == ZVideoFrame::PixelFormat::YUV420P ? 3
                             : format == ZVideoFrame::PixelFormat::NV12 ? 2 : 1;
            for (int plane = 0; plane < planes; ++plane) {
                uchar* bits = frame.writableBits(plane);
                const int rows = (plane == 0 || (format != ZVideoFrame::PixelFormat::YUV420P && format != ZVideoFrame::PixelFormat::NV12))
                                     ? size.height() : (size.height() + 1) / 2;
                const int bytes = frame.bytesPerLine(plane) * rows;
                for (int i = 0; i < bytes; ++i) bits[i] = uchar((i * 31 + (i >> 7) * 17 + plane * 53) & 0xff);
            }
            return frame;
        };
        const auto fmtName = [](ZVideoFrame::PixelFormat format) {
            switch (format) {
            case ZVideoFrame::PixelFormat::YUV420P: return QStringLiteral("YUV420P");
            case ZVideoFrame::PixelFormat::NV12: return QStringLiteral("NV12");
            case ZVideoFrame::PixelFormat::YUYV: return QStringLiteral("YUYV");
            case ZVideoFrame::PixelFormat::UYVY: return QStringLiteral("UYVY");
            default: return QStringLiteral("Invalid");
            }
        };
        QStringList lines;
        const auto note = [&lines](const QString& name, QSize from, const QByteArray& out) {
            lines << QStringLiteral("%1 %2x%3 %4").arg(name).arg(from.width()).arg(from.height())
                         .arg(QString::fromLatin1(QCryptographicHash::hash(out, QCryptographicHash::Sha1).toHex()));
        };
        for (const QSize& from : {QSize(320, 180), QSize(640, 480), QSize(480, 640), QSize(800, 200)}) {
            QImage image(from, QImage::Format_RGB32);
            for (int row = 0; row < from.height(); ++row)
                for (int col = 0; col < from.width(); ++col) image.setPixel(col, row, qRgb((col * 7 + row) & 255, (row * 5) & 255, (col ^ row) & 255));
            note(QStringLiteral("rgb"), from, imageToI420(image, QSize(320, 180)));
            for (const auto format : {ZVideoFrame::PixelFormat::YUV420P, ZVideoFrame::PixelFormat::NV12,
                                      ZVideoFrame::PixelFormat::YUYV, ZVideoFrame::PixelFormat::UYVY})
                note(fmtName(format), from, frameToI420(frameOf(from, format), QSize(320, 180)));
        }
        QVERIFY(frameToI420(ZVideoFrame(), QSize(320, 180)).isEmpty());
        QVERIFY(frameToI420(frameOf(QSize(320, 180), ZVideoFrame::PixelFormat::NV12), QSize(0, 180)).isEmpty());
        QFile expected(QStringLiteral(ZALOS_SOURCE_DIR "/tests/data/video_frames.txt"));
        QVERIFY(expected.open(QIODevice::ReadOnly));
        const QStringList recorded = QString::fromUtf8(expected.readAll()).trimmed().split(QLatin1Char('\n'));
        QCOMPARE(recorded.size(), lines.size());
        for (int i = 0; i < lines.size(); ++i) QCOMPARE(lines.at(i), recorded.at(i));
    }

    void testScreenShareStitchAndPicker() {
        using Zalos::Core::Call::CallBridge;
        using Zalos::Core::Call::CameraSender;
        using Zalos::Core::Call::PortalScreenCast;

        QImage leftImg(160, 120, QImage::Format_RGB32);
        leftImg.fill(Qt::red);
        QImage rightImg(160, 80, QImage::Format_RGB32);
        rightImg.fill(Qt::blue);

        const QImage stitched = CameraSender::stitchScreenCaptures({
            qMakePair(QRect(-160, 0, 160, 120), leftImg),
            qMakePair(QRect(0, 0, 160, 80), rightImg),
        });
        QCOMPARE(stitched.size(), QSize(320, 120));
        QCOMPARE(stitched.pixelColor(80, 60), QColor(Qt::red));
        QCOMPARE(stitched.pixelColor(240, 40), QColor(Qt::blue));
        QCOMPARE(stitched.pixelColor(240, 100), QColor(Qt::black));

        const QImage halved = CameraSender::stitchScreenCaptures({qMakePair(QRect(-160, 0, 160, 120), leftImg),
                                                                  qMakePair(QRect(0, 0, 160, 80), rightImg)}, 160, 60);
        QCOMPARE(halved.size(), QSize(160, 60));
        QCOMPARE(halved.pixelColor(120, 20), QColor(Qt::blue));
        QVERIFY(CameraSender::previewOf({}).isEmpty());
        QVERIFY(CameraSender::previewOf({qMakePair(QRect(0, 0, 10, 10), QImage())}).isEmpty());

        const QString previewUrl = CameraSender::previewOf({qMakePair(QRect(0, 0, 320, 120), stitched)});
        QVERIFY(previewUrl.startsWith(QStringLiteral("data:image/jpeg;base64,")));
        const QByteArray jpgBytes = QByteArray::fromBase64(previewUrl.mid(23).toLatin1());
        const QImage decodedThumb = QImage::fromData(jpgBytes, "JPEG");
        QVERIFY(!decodedThumb.isNull());
        QVERIFY(decodedThumb.width() <= 320 && decodedThumb.height() <= 180);

        const QVariantList single = CallCapture::buildScreenSourcesFromDescriptors(
            {CallCapture::ScreenSourceDesc{QStringLiteral("HDMI-1"), QRect(0, 0, 1920, 1080), true, previewUrl}},
            QString());
        QCOMPARE(single.size(), 1);
        QCOMPARE(single.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("screen:0"));

        const QVariantList multi = CallCapture::buildScreenSourcesFromDescriptors(
            {
                CallCapture::ScreenSourceDesc{QStringLiteral("DP-1"), QRect(-1920, 0, 1920, 1080), true, previewUrl},
                CallCapture::ScreenSourceDesc{QStringLiteral("HDMI-1"), QRect(0, 0, 1920, 1200), false, previewUrl},
            },
            previewUrl);
        QCOMPARE(multi.size(), 3);
        QCOMPARE(multi.at(0).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("screen:0"));
        QCOMPARE(multi.at(0).toMap().value(QStringLiteral("isPrimary")).toBool(), true);
        QCOMPARE(multi.at(1).toMap().value(QStringLiteral("id")).toString(), QStringLiteral("screen:1"));
        const QVariantMap allMap = multi.at(2).toMap();
        QCOMPARE(allMap.value(QStringLiteral("id")).toString(), QStringLiteral("all"));
        QCOMPARE(allMap.value(QStringLiteral("isAll")).toBool(), true);
        QCOMPARE(allMap.value(QStringLiteral("width")).toInt(), 3840);
        QCOMPARE(allMap.value(QStringLiteral("height")).toInt(), 1200);
        QCOMPARE(allMap.value(QStringLiteral("screenCount")).toInt(), 2);

        const QByteArray fmtPod = PortalScreenCast::buildVideoFormatPod();
        QVERIFY(!fmtPod.isEmpty());
        QCOMPARE(fmtPod.size() % 8, 0);
        quint32 parsedFmt = 0;
        int parsedW = 0;
        int parsedH = 0;
        QVERIFY(PortalScreenCast::parseVideoFormatPod(fmtPod.constData(), &parsedFmt, &parsedW, &parsedH));
        QCOMPARE(parsedFmt, PortalScreenCast::kSpaVideoFormatBGRx);
        QCOMPARE(parsedW, 1280);
        QCOMPARE(parsedH, 720);

        const QByteArray bufPod = PortalScreenCast::buildBuffersParamPod();
        QVERIFY(!bufPod.isEmpty());
        QCOMPARE(bufPod.size() % 8, 0);

        for (const quint32 fmt : {PortalScreenCast::kSpaVideoFormatBGRx,
                                  PortalScreenCast::kSpaVideoFormatBGRA,
                                  PortalScreenCast::kSpaVideoFormatRGBx,
                                  PortalScreenCast::kSpaVideoFormatRGBA}) {
            const int stride = 24;
            QByteArray raw(stride * 4, '\0');
            for (int row = 0; row < 4; ++row) {
                uchar* line = reinterpret_cast<uchar*>(raw.data()) + row * stride;
                for (int col = 0; col < 4; ++col) {
                    const bool bgFirst = (fmt == PortalScreenCast::kSpaVideoFormatBGRx
                                          || fmt == PortalScreenCast::kSpaVideoFormatBGRA);
                    line[col * 4 + 0] = bgFirst ? 10 : 200;
                    line[col * 4 + 1] = 120;
                    line[col * 4 + 2] = bgFirst ? 200 : 10;
                    line[col * 4 + 3] = 255;
                }
            }
            const QImage converted = PortalScreenCast::convertVideoBuffer(
                fmt, 4, 4, reinterpret_cast<const uchar*>(raw.constData()), stride, raw.size());
            QVERIFY(!converted.isNull());
            QCOMPARE(converted.size(), QSize(4, 4));
            const QColor c = converted.pixelColor(2, 2);
            QCOMPARE(c.red(), 200);
            QCOMPARE(c.green(), 120);
            QCOMPARE(c.blue(), 10);
        }

        const QByteArray tiny(12, '\0');
        QVERIFY(PortalScreenCast::convertVideoBuffer(
                    PortalScreenCast::kSpaVideoFormatBGRx, 4, 4,
                    reinterpret_cast<const uchar*>(tiny.constData()), 16, tiny.size())
                    .isNull());
        QVERIFY(PortalScreenCast::convertVideoBuffer(999, 4, 4,
                    reinterpret_cast<const uchar*>(tiny.constData()), 16, tiny.size())
                    .isNull());

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(960, 680));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto* calls = client.calls();
        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","video":true,"name":"Call Friend","since":1000})");
        QTRY_VERIFY_WITH_TIMEOUT(window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot")) != nullptr, 2000);
        auto* overlay = window->findChild<QQuickItem*>(QStringLiteral("callOverlayRoot"));
        QVERIFY(overlay != nullptr);

        calls->capture()->openScreenPickerForTesting(multi);
        auto* picker = window->findChild<QQuickItem*>(QStringLiteral("callScreenPicker"));
        QVERIFY(picker != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(picker->isVisible(), 1000);
        QCOMPARE(overlay->property("selectedScreenId").toString(), QStringLiteral("screen:0"));

        std::function<QQuickItem*(QQuickItem*, const QString&)> findVisual = [&](QQuickItem* root, const QString& name) -> QQuickItem* {
            if (!root) return nullptr;
            if (root->objectName() == name) return root;
            for (QQuickItem* child : root->childItems()) {
                if (QQuickItem* found = findVisual(child, name)) return found;
            }
            return nullptr;
        };
        QQuickItem* secondCard = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((secondCard = findVisual(picker, QStringLiteral("screenSourceCard_screen:1"))) != nullptr
                                     && secondCard->x() > 100.0 && secondCard->width() > 0.0,
                                 1000);
        QCOMPARE(calls->capture()->findChildren<CallScreenSourceView*>().size(), multi.size());
        auto* shareBtn = window->findChild<QQuickItem*>(QStringLiteral("callScreenPickerShareBtn"));
        QVERIFY(secondCard && shareBtn);
        const QPoint cardCenter = secondCard->mapToScene(QPointF(secondCard->width() / 2.0, secondCard->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cardCenter);
        QTRY_COMPARE_WITH_TIMEOUT(overlay->property("selectedScreenId").toString(), QStringLiteral("screen:1"), 1000);

        const QPoint shareCenter = shareBtn->mapToScene(QPointF(shareBtn->width() / 2.0, shareBtn->height() / 2.0)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, shareCenter);
        QTRY_VERIFY_WITH_TIMEOUT(!calls->capture()->screenPickerOpen(), 1000);
        QTRY_VERIFY2(calls->capture()->findChildren<CallScreenSourceView*>().isEmpty(), "closing the picker must free its previews");
        calls->hangup();
    }

    void testGroupCallInvitePicksOnlyFreeMembers() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-invite", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 4}, {"creatorId", "u-me"},
            {"memVerList", QJsonArray{"u-me_0", "u-1_0", "u-2_0", "u-3_0"}}}}});
        auto* calls = client.calls();
        QVERIFY(calls->isAvailable());
        calls->recordUiActionsForTesting();
        const auto invites = [calls]() {
            QList<QJsonArray> out;
            for (const QJsonObject& action : calls->sentUiActionsForTesting())
                if (action.value("action").toString() == QLatin1String("invite")) out.append(action.value("people").toArray());
            return out;
        };
        const auto candidates = [&client]() {
            QStringList ids;
            for (const QVariant& row : client.groupCallCandidates(QStringLiteral("g-invite"))) ids << row.toMap().value("id").toString();
            ids.sort();
            return ids;
        };

        calls->startGroupCall(QStringLiteral("g-invite"), QStringLiteral("Fixture Group"), QString(),
                              {QVariantMap{{QStringLiteral("id"), QStringLiteral("u-1")}, {QStringLiteral("name"), QStringLiteral("Alice")}}}, false);
        QCOMPARE(calls->inviteRoom(), -1);
        client.openGroupCallInvite();
        QVERIFY(client.ui()->groupCallPickerId().isEmpty());

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","group":true,"since":1,"invite":{"busy":["u-1"],"room":0}})");
        client.openGroupCallInvite();
        QVERIFY(client.ui()->groupCallPickerId().isEmpty());

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","group":true,"since":1,"invite":{"busy":["u-1"],"room":2}})");
        QCOMPARE(calls->inviteRoom(), 2);
        client.openGroupCallInvite();
        QCOMPARE(client.ui()->groupCallPickerId(), QStringLiteral("g-invite"));
        QVERIFY(client.ui()->groupCallInviting());
        QVERIFY(client.groupRosterLoaded(QStringLiteral("g-invite")));
        QCOMPARE(candidates(), (QStringList{"u-2", "u-3"}));

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.submitGroupCallPicker({QStringLiteral("u-1")});
        QCOMPARE(notices.count(), 1);
        QCOMPARE(client.ui()->groupCallPickerId(), QStringLiteral("g-invite"));
        Zalos::Core::Views::MemberRoster roster;
        roster.setAll(client.groupCallCandidates(QStringLiteral("g-invite")));
        QCOMPARE(roster.present({QStringLiteral("u-1"), QStringLiteral("u-3")}), QStringList{QStringLiteral("u-3")});

        client.submitGroupCallPicker({QStringLiteral("u-1"), QStringLiteral("u-2")});
        client.submitGroupCallPicker({QStringLiteral("u-1"), QStringLiteral("u-2")});
        QCOMPARE(invites().size(), 1);
        QCOMPARE(invites().first().size(), 1);
        QCOMPARE(invites().first().at(0).toObject().value("id").toString(), QStringLiteral("u-2"));
        QVERIFY(client.ui()->groupCallPickerId().isEmpty());

        client.openGroupCallInvite();
        QVERIFY(client.ui()->groupCallInviting());
        calls->injectUiLineForTesting(R"({"type":"close","statusCode":"groupEnded"})");
        QCOMPARE(calls->inviteRoom(), -1);
        QVERIFY(client.ui()->groupCallPickerId().isEmpty());
        QVERIFY(!client.ui()->groupCallInviting());

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","name":"Alice","since":1,"group":false})");
        QCOMPARE(calls->inviteRoom(), -1);
    }

    void testGroupCallInviteButtonAndNotice() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.applyGroupInfoForTesting(QJsonObject{{"g-invite", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 3}, {"creatorId", "u-me"},
            {"memVerList", QJsonArray{"u-me_0", "u-1_0", "u-2_0"}}}}});
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* calls = client.calls();
        const auto item = [window](const char* name) { return window->findChild<QQuickItem*>(QLatin1String(name)); };

        calls->injectUiLineForTesting(R"({"type":"state","phase":"connected","name":"Alice","since":1})");
        QTRY_VERIFY_WITH_TIMEOUT(item("callInviteBtn") != nullptr, 2000);
        QVERIFY(!item("callInviteBtn")->isVisible());

        calls->injectUiLineForTesting(
            R"({"type":"state","phase":"connected","group":true,"name":"Fixture Group","since":1,"members":[{"src":7001,"name":"An","state":"incall"}],"invite":{"busy":["u-1"],"room":0},"noticeCode":"memberDeclined","noticeParams":{"inviter":"An"}})");
        QTRY_VERIFY_WITH_TIMEOUT(item("callInviteBtn")->isVisible(), 1000);
        QVERIFY(!item("callInviteBtn")->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(item("callGroupNotice") != nullptr && item("callGroupNotice")->isVisible(), 1000);

        calls->injectUiLineForTesting(
            R"({"type":"state","phase":"connected","group":true,"name":"Fixture Group","since":1,"members":[{"src":7001,"name":"An","state":"incall"}],"invite":{"busy":["u-1"],"room":6}})");
        QTRY_VERIFY_WITH_TIMEOUT(item("callInviteBtn")->isEnabled(), 1000);
        QVERIFY(!item("callGroupNotice")->isVisible());
        client.ui()->openGroupCallPicker(QStringLiteral("g-invite"), true);
        QTRY_VERIFY_WITH_TIMEOUT(item("groupCallPickerSubmit") != nullptr, 2000);
        QVERIFY(!item("groupCallPickerSubmit")->isEnabled());
        calls->injectUiLineForTesting(R"({"type":"close","statusCode":"groupEnded"})");
        QTRY_VERIFY_WITH_TIMEOUT(item("groupCallPickerSubmit") == nullptr, 2000);
    }

    void testGroupCallEndedUiAndBubble() {
        CallBridge bridge(nullptr);
        QVERIFY(bridge.isAvailable());
        QSignalSpy finishedSpy(&bridge, &CallBridge::callFinished);
        const QVariantList members{
            QVariantMap{{QStringLiteral("id"), QStringLiteral("u-1")}, {QStringLiteral("name"), QStringLiteral("Alice")}, {QStringLiteral("avatar"), QString()}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("u-2")}, {QStringLiteral("name"), QStringLiteral("Bob")}, {QStringLiteral("avatar"), QString()}}
        };
        bridge.startGroupCall(QStringLiteral("g-call-end"), QStringLiteral("Group Fixture"), QString(), members, false);
        QCOMPARE(bridge.isGroup(), true);
        QCOMPARE(bridge.peerMemberCount(), 2);
        QCOMPARE(bridge.peerMemberAvatars().size(), 2);
        QVERIFY(bridge.groupTiles()->rowCount() > 0);

        const QJsonObject freeFrame{
            {QStringLiteral("type"), QStringLiteral("update")},
            {QStringLiteral("command"), QStringLiteral("callState")},
            {QStringLiteral("data"), QJsonObject{{QStringLiteral("state"), QStringLiteral("free")}}}
        };
        bridge.injectEngineFrameForTesting(freeFrame);
        QCOMPARE(bridge.phase(), QStringLiteral("ended"));
        QCOMPARE(bridge.groupTiles()->rowCount(), 0);

        const QJsonObject bubbleFrame{
            {QStringLiteral("type"), QStringLiteral("update")},
            {QStringLiteral("command"), QStringLiteral("bubble")},
            {QStringLiteral("data"), QJsonObject{{QStringLiteral("duration"), 0},
                                                 {QStringLiteral("partnerId"), QString()},
                                                 {QStringLiteral("role"), true},
                                                 {QStringLiteral("group"), true}}}
        };
        bridge.injectEngineFrameForTesting(bubbleFrame);
        QCOMPARE(finishedSpy.count(), 1);
        const QList<QVariant> args = finishedSpy.takeFirst();
        QCOMPARE(args.at(0).toString(), QStringLiteral("g-call-end"));
        QCOMPARE(args.at(1).toBool(), true);
        QCOMPARE(args.at(2).toInt(), 0);
        QCOMPARE(args.at(4).toBool(), true);
    }

    void testUnnamedGroupCallTitleFollowsLanguage() {
        auto& language = Zalos::Core::Platform::Language::instance();
        const bool savedEnglish = language.english();
        const auto restoreLanguage = qScopeGuard([&]() { language.setEnglish(savedEnglish); });
        const QVariantList members{QVariantMap{{QStringLiteral("id"), QStringLiteral("u-1")}, {QStringLiteral("name"), QStringLiteral("Alice")}}};
        for (const bool english : {false, true}) {
            language.setEnglish(english);
            const QString title = english ? QStringLiteral("Group call") : QStringLiteral("Cuộc gọi nhóm");
            CallBridge bridge(nullptr);
            QVERIFY(bridge.isAvailable());
            bridge.startGroupCall(QStringLiteral("g-unnamed"), QString(), QString(), members, false);
            QCOMPARE(bridge.peerName(), title);
            bridge.injectUiLineForTesting(R"({"type":"close","statusCode":"groupEnded","text":"","statusParams":{"count":2}})");
            QCOMPARE(bridge.phase(), QStringLiteral("ended"));
            QCOMPARE(bridge.peerName(), title);
            QVERIFY(bridge.isGroup());
            QCOMPARE(bridge.statusNotice().code, QStringLiteral("groupEnded"));
            QCOMPARE(bridge.statusNotice().count, 2.0);
        }
    }

    void testCallBridgeShutdownCleansVideoThread() {
        CallBridge bridge(nullptr);
        QVERIFY(bridge.findChild<QThread*>() == nullptr);
        if (!CallBridge::videoSupported()) {
            bridge.shutdown();
            QVERIFY(!bridge.peerVideoActive());
            return;
        }
        QByteArray frame(R"({"type":"video","key":true,"codec":"avc1.42E01E","bin":4})");
        frame.append("\n\x00\x00\x00\x01", 5);
        bridge.injectUiBytesForTesting(frame);
        QVERIFY(bridge.findChild<QThread*>() != nullptr);
        bridge.shutdown();
        QVERIFY(bridge.findChild<QThread*>() == nullptr);
        QVERIFY(!bridge.peerVideoActive());
    }

};

int runCallTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testChatStaysPutAfterAVideoCall",
                                         "testCallSignalsBecomeTheRightRequests",
                                         "testCallEndedStageIsUniform"};
    return runShardedSuite<TestSystemCall>(argc, argv, shard, shards, heavy);
}

#include "test_system_call.moc"
