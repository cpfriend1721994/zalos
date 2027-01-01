#include "test_system_chat_support.h"
#include "core/network/sticker_store.h"
#include "core/sync/mobile_history_sync.h"
#include "core/base/app_settings.h"
#include "core/platform/avatar_image_provider.h"
#include "core/call/camera_sender.h"
#include "core/network/message_scheduler.h"
#include "core/network/presence.h"
#include "core/call/h264_codec.h"
#include "core/media/z_video_frame.h"
#include "core/media/voice_recorder.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_session.h"
#include "core/network/group_admin.h"
#include "core/network/quick_messages.h"
#include "core/network/user_profile.h"
#include "core/views/bank_views.h"
#include "test_support_loopback.h"

#include <QNetworkReply>

namespace {

class ToLoopback : public QNetworkAccessManager {
public:
    QString base;

protected:
    QNetworkReply* createRequest(Operation op, const QNetworkRequest& request, QIODevice* body) override {
        QNetworkRequest local(request);
        local.setUrl(QUrl(base + request.url().path()));
        return QNetworkAccessManager::createRequest(op, local, body);
    }
};

bool settled(const QNetworkAccessManager& network) { return network.findChildren<QNetworkReply*>().isEmpty(); }

QByteArray pngOf(const QColor& color) {
    QImage image(300, 300, QImage::Format_ARGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes;
}

QByteArray redirectTo(const QByteArray& url) {
    return "HTTP/1.1 302 Found\r\nLocation: " + url + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
}

struct ServiceRig {
    explicit ServiceRig(TestSupport::LoopbackApi& api) : session(&network, &cookies) {
        session.setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
    }
    void fill(ServiceHooks& hooks) {
        hooks.session = [this]() { return &session; };
        hooks.notice = [this](const QString& text) { notices << text; };
        hooks.friendlyError = [](const QString&, int code) { return QString::number(code); };
        hooks.tr = [](const QString&, const QString& en) { return en; };
    }

    QNetworkAccessManager network;
    SessionCookieJar cookies;
    ZaloSession session;
    QStringList notices;
};

struct MyQrRig {
    MyQrRig() : api([this](const TestSupport::LoopbackApi::Request& r) { return answer(r.target); }), service(api), profile(hooks()) {
        pictures.base = api.baseUrl();
        profile.useQrNetworkForTesting(&pictures);
    }
    UserProfile::Hooks hooks() {
        UserProfile::Hooks out;
        service.fill(out);
        out.account = [this]() { return UserProfile::Account{QStringLiteral("u-me"), {}, QStringLiteral("Fixture User"), avatarUrl, {}}; };
        return out;
    }
    QByteArray answer(const QString& target) const {
        if (target.contains(QLatin1String("mget-qr")))
            return TestSupport::jsonEnvelope(0, QJsonObject{{"u-me", "https://203.0.113.7/qr.png"}});
        return files.value(target);
    }
    bool load() {
        const int asked = api.count(QStringLiteral("/qr.png"));
        profile.loadMyQr();
        return QTest::qWaitFor([&]() { return api.count(QStringLiteral("/qr.png")) > asked && settled(pictures); }, 5000);
    }
    QColor center() {
        const QImage image = profile.myQrImage();
        return image.isNull() ? QColor() : image.pixelColor(image.width() / 2, image.height() / 2);
    }

    QHash<QString, QByteArray> files;
    QString avatarUrl{QStringLiteral("https://203.0.113.7/avatar.png")};
    TestSupport::LoopbackApi api;
    ServiceRig service;
    ToLoopback pictures;
    UserProfile profile;
};

}

class TestSystemChatNetwork : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testWsPushParsersAndForwardPayloads() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QJsonObject buckets{
            {"msgs", QJsonArray{QJsonObject{{"msgId", "m-1"}}}},
            {"pageMsgs", QJsonArray{QJsonObject{{"msgId", "p-1"}}}},
            {"oaMsgs", QJsonArray{QJsonObject{{"msgId", "o-1"}}, QJsonObject{{"msgId", "o-2"}}}},
            {"znsMsgs", QJsonArray{QJsonObject{{"msgId", "z-1"}}}},
            {"officialMsgs", QJsonArray{QJsonObject{{"msgId", "f-1"}}}},
        };
        QCOMPARE(ZS::officialMessagesOf(buckets).size(), 5);
        QVERIFY(ZS::officialMessagesOf(QJsonObject{{"msgs", QJsonArray{}}}).isEmpty());

        const auto online = ZS::presenceOfAction(QJsonObject{
            {"act_type", "online_status"},
            {"data", QJsonObject{{"uid", "u-presence"}, {"lastOnline", "1765500000000"}, {"online", true}}}});
        QVERIFY(online.has_value());
        QCOMPARE(online->userId, QStringLiteral("u-presence"));
        QCOMPARE(online->lastOnline, qint64(1765500000000));
        QCOMPARE(online->online, 1);
        const auto fromString = ZS::presenceOfAction(QJsonObject{
            {"act_type", "online_status"},
            {"data", QStringLiteral("{\"userId\":\"u-presence\",\"lastActionTime\":1765500001000}")}});
        QVERIFY(fromString.has_value());
        QCOMPARE(fromString->lastOnline, qint64(1765500001000));
        QCOMPARE(fromString->online, -1);
        QVERIFY(!ZS::presenceOfAction(QJsonObject{{"act_type", "typing"}, {"data", "{}"}}).has_value());
        QVERIFY(!ZS::presenceOfAction(QJsonObject{{"act_type", "online_status"}, {"data", QJsonObject{}}}).has_value());

        const QJsonValue groupStatus(QJsonDocument::fromJson(
            R"({"statusInfos":[{"tId":"g-status","ids":[{"id":"u-peer","seen":"1005","deliver":"1008"},{"id":"u-me","seen":"1009","deliver":"1009"}]}]})")
            .object());
        const auto group = ZS::msgStatusEntriesOf(groupStatus, QStringLiteral("u-me"));
        QCOMPARE(group.size(), 1);
        QCOMPARE(group.at(0).uid, QStringLiteral("u-peer"));
        QCOMPARE(group.at(0).seenMsgId, QStringLiteral("1005"));
        QCOMPARE(group.at(0).deliveredMsgId, QStringLiteral("1008"));
        const QJsonValue flatStatus(QJsonDocument::fromJson(
            R"({"statusInfos":[{"tId":"u-flat","seen":"2001","deliver":2002}]})").object());
        const auto flat = ZS::msgStatusEntriesOf(flatStatus, QStringLiteral("u-me"));
        QCOMPARE(flat.size(), 1);
        QCOMPARE(flat.at(0).uid, QStringLiteral("u-flat"));
        QCOMPARE(flat.at(0).seenMsgId, QStringLiteral("2001"));
        QCOMPARE(flat.at(0).deliveredMsgId, QStringLiteral("2002"));
        const QJsonValue arrayStatus(QJsonDocument::fromJson(R"([{"tId":"u-arr","seen":"3001"}])").array());
        QCOMPARE(ZS::msgStatusEntriesOf(arrayStatus, QStringLiteral("u-me")).size(), 1);
        QVERIFY(ZS::msgStatusEntriesOf(QJsonValue(QJsonObject{{"statusInfos", QJsonArray{}}}), QStringLiteral("u-me")).isEmpty());
    }

    void testNoiseLookupsRunOneAtATime() {
        QList<int> started;
        std::function<void()> pendingNext;
        Zalos::Core::Sync::MobileHistorySync::runInSequence(3, [&](int k, std::function<void()> next) {
            started.append(k);
            pendingNext = next;
        });
        QCOMPARE(started, QList<int>({0}));
        pendingNext();
        QCOMPARE(started, QList<int>({0, 1}));
        pendingNext();
        pendingNext();
        QCOMPARE(started, QList<int>({0, 1, 2}));
        started.clear();
        Zalos::Core::Sync::MobileHistorySync::runInSequence(0, [&](int k, std::function<void()>) { started.append(k); });
        QVERIFY(started.isEmpty());
    }

    void testMessageSchedulerSplit() {
        using Zalos::Core::Network::MessageScheduler;
        MessageScheduler scheduler;
        bool ready = false;
        QStringList sent;
        MessageScheduler::Done pendingDone;
        scheduler.setReadyCheck([&ready]() { return ready; });
        scheduler.setSender([&](const QString& convId, bool, const QString& text, const QJsonArray&, int, MessageScheduler::Done done) {
            sent << convId + ":" + text;
            pendingDone = done;
        });
        QString error;
        QVERIFY(!scheduler.schedule("c1", false, "x", QDateTime::currentMSecsSinceEpoch() + 1000, &error));
        QCOMPARE(error, QString("past"));
        const qint64 at = QDateTime::currentMSecsSinceEpoch() + 3600000;
        QVERIFY(scheduler.schedule("c1", false, "hẹn", at));
        QCOMPARE(scheduler.entriesFor("c1").size(), 1);
        scheduler.runDue(at + 1);
        QVERIFY(sent.isEmpty());
        ready = true;
        scheduler.runDue(at - 1000);
        QVERIFY(sent.isEmpty());
        scheduler.runDue(at + 1);
        QCOMPARE(sent, QStringList({QString::fromUtf8("c1:hẹn")}));
        QSignalSpy failed(&scheduler, &MessageScheduler::sendFailed);
        pendingDone(false, "mạng lỗi", 0);
        QCOMPARE(failed.count(), 1);
        QCOMPARE(scheduler.entriesFor("c1").first().toMap().value("state").toString(), QString("failed"));
        scheduler.cancel(scheduler.entriesFor("c1").first().toMap().value("id").toString());
        QCOMPARE(scheduler.entriesFor("c1").size(), 0);

        QSettings().remove(QStringLiteral("scheduler/u-sched-crash"));
        {
            MessageScheduler s1;
            s1.setAccount(QStringLiteral("u-sched-crash"));
            s1.setReadyCheck([]() { return true; });
            s1.setSender([](const QString&, bool, const QString&, const QJsonArray&, int, MessageScheduler::Done) {});
            QVERIFY(s1.schedule("c1", false, "in-flight", at));
            s1.runDue(at + 1);
        }
        {
            MessageScheduler s2;
            s2.setAccount(QStringLiteral("u-sched-crash"));
            int resent = 0;
            s2.setReadyCheck([]() { return true; });
            s2.setSender([&](const QString&, bool, const QString&, const QJsonArray&, int, MessageScheduler::Done) { ++resent; });
            const QVariantList recovered = s2.entriesFor("c1");
            QCOMPARE(recovered.size(), 1);
            QCOMPARE(recovered.first().toMap().value("state").toString(), QString("failed"));
            s2.runDue(at + 60000);
            QCOMPARE(resent, 0);
            s2.cancel(recovered.first().toMap().value("id").toString());
            QCOMPARE(s2.entriesFor("c1").size(), 0);
        }
        QSettings().remove(QStringLiteral("scheduler/u-sched-crash"));

        QSettings().remove(QStringLiteral("scheduler/u-sched-logout"));
        {
            MessageScheduler s3;
            s3.setAccount(QStringLiteral("u-sched-logout"));
            MessageScheduler::Done inFlight;
            s3.setReadyCheck([]() { return true; });
            s3.setSender([&](const QString&, bool, const QString&, const QJsonArray&, int, MessageScheduler::Done done) { inFlight = done; });
            QVERIFY(s3.schedule("c1", false, "dang-gui", at));
            QVERIFY(s3.schedule("c2", false, "cho-sau", at + 7200000));
            s3.runDue(at + 1);
            QVERIFY(inFlight);
            s3.clear();
            inFlight(false, QStringLiteral("not_logged_in"), 0);
            QCOMPARE(s3.entriesFor("c2").size(), 0);
        }
        {
            MessageScheduler s4;
            s4.setAccount(QStringLiteral("u-sched-logout"));
            QCOMPARE(s4.entriesFor("c2").size(), 1);
            QCOMPARE(s4.entriesFor("c1").size(), 1);
        }
        QSettings().remove(QStringLiteral("scheduler/u-sched-logout"));
    }

    void testFailedScheduledMessageCanBeResent() {
        using Zalos::Core::Network::MessageScheduler;
        const QString uid = QStringLiteral("u-sched-retry");
        QSettings().remove(QStringLiteral("scheduler/") + uid);
        const qint64 at = QDateTime::currentMSecsSinceEpoch() + 3600000;
        const auto stateOf = [](const MessageScheduler& scheduler) {
            return scheduler.entriesFor(QStringLiteral("c1")).value(0).toMap().value(QStringLiteral("state")).toString();
        };
        QString id;
        {
            MessageScheduler scheduler;
            scheduler.setAccount(uid);
            bool online = false;
            QList<int> skipped;
            MessageScheduler::Done done;
            scheduler.setReadyCheck([&online]() { return online; });
            scheduler.setSender([&](const QString&, bool, const QString&, const QJsonArray&, int skipParts, MessageScheduler::Done next) {
                skipped << skipParts;
                done = std::move(next);
            });
            QVERIFY(scheduler.schedule("c1", false, "Fixture later", at));
            QCOMPARE(stateOf(scheduler), QStringLiteral("pending"));
            scheduler.runDue(at + 1);
            QVERIFY(skipped.isEmpty());
            QCOMPARE(stateOf(scheduler), QStringLiteral("waiting"));
            online = true;
            scheduler.runDue(at + 2);
            QCOMPARE(skipped, QList<int>({0}));
            QCOMPARE(stateOf(scheduler), QStringLiteral("sending"));
            id = scheduler.entriesFor("c1").first().toMap().value("id").toString();
            scheduler.retry(id);
            QCOMPARE(skipped.size(), 1);
            done(false, QStringLiteral("Fixture error"), 2);
            QCOMPARE(stateOf(scheduler), QStringLiteral("failed"));
        }
        MessageScheduler restarted;
        restarted.setAccount(uid);
        QList<int> skipped;
        MessageScheduler::Done done;
        restarted.setSender([&](const QString&, bool, const QString&, const QJsonArray&, int skipParts, MessageScheduler::Done next) {
            skipped << skipParts;
            done = std::move(next);
        });
        restarted.runDue(at + 3);
        QVERIFY(skipped.isEmpty());
        restarted.retry(id);
        QCOMPARE(skipped, QList<int>({2}));
        done(true, QString(), 3);
        QVERIFY(restarted.entriesFor("c1").isEmpty());
        QSettings().remove(QStringLiteral("scheduler/") + uid);
    }

    void testScheduledMessagesKeepMentions() {
        using Zalos::Core::Network::MessageScheduler;
        const QString uid = QStringLiteral("u-sched-mention");
        const QString key = QStringLiteral("scheduler/") + uid;
        const qint64 at = QDateTime::currentMSecsSinceEpoch() + 3600000;
        const QJsonArray mentions{QJsonObject{{"uid", "u-peer"}, {"pos", 0}, {"len", 8}}};
        QSettings().remove(key);
        {
            MessageScheduler scheduler;
            scheduler.setAccount(uid);
            QVERIFY(scheduler.schedule("g1", true, "@Fixture hi", at, nullptr, mentions));
            QVERIFY(scheduler.schedule("c1", false, "@Fixture hi", at, nullptr, mentions));
        }
        MessageScheduler loaded;
        loaded.setAccount(uid);
        QHash<QString, QJsonArray> sent;
        loaded.setSender([&sent](const QString& convId, bool, const QString&, const QJsonArray& tags,
                                 int, MessageScheduler::Done) { sent.insert(convId, tags); });
        loaded.runDue(at + 1);
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.value(QStringLiteral("g1")), mentions);
        QVERIFY(sent.value(QStringLiteral("c1")).isEmpty());

        const QJsonArray old{QJsonObject{{"id", "sched-old"}, {"convId", "g1"}, {"isGroup", true},
                                         {"text", "@Fixture hi"}, {"sendAt", at}, {"state", "pending"}}};
        Zalos::Core::AppSettings::writeString(key, QString::fromUtf8(QJsonDocument(old).toJson(QJsonDocument::Compact)));
        loaded.setAccount(uid);
        sent.clear();
        QCOMPARE(loaded.entriesFor(QStringLiteral("g1")).size(), 1);
        loaded.runDue(at + 1);
        QVERIFY(sent.contains(QStringLiteral("g1")));
        QVERIFY(sent.value(QStringLiteral("g1")).isEmpty());
        QSettings().remove(key);
    }

    void testQuoteMentionPayloadMatchesMention() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        QHash<QString, QJsonObject> sent;
        session->setApiPostObserverForTesting([&sent](const QString& path, const QJsonObject& params) {
            sent.insert(path, params);
        });
        const QJsonObject quoted{{"msgId", "7001"}, {"cliMsgId", "11"}, {"uidFrom", "u-peer"},
                                 {"msgType", "webchat"}, {"content", "Fixture"}, {"ts", "1700000000000"}};
        const QJsonArray mentions{QJsonObject{{"uid", "-1"}, {"pos", 0}, {"len", 4}},
                                  QJsonObject{{"uid", "u-peer"}, {"pos", 5}, {"len", 8}},
                                  QJsonObject{{"uid", "u-out"}, {"pos", 12}, {"len", 20}}};
        const auto ignore = [](bool, const QJsonValue&, const QString&, int) {};
        const auto wireOf = [&sent](const QString& path) {
            return QJsonDocument::fromJson(sent.value(path).value("mentionInfo").toString().toUtf8()).array();
        };
        const QString quotePath = QStringLiteral("/api/group/quote");
        const QString mentionPath = QStringLiteral("/api/group/mention");
        session->sendQuote(QStringLiteral("g-quote"), true, QStringLiteral("@All @Fixture"), quoted, ignore,
                           QStringLiteral("21"), {}, mentions);
        const QJsonArray wire = wireOf(quotePath);
        QCOMPARE(wire.size(), 2);
        QCOMPARE(wire.at(0).toObject().value("type").toInt(-1), 1);
        QCOMPARE(wire.at(1).toObject().value("type").toInt(-1), 0);
        QCOMPARE(wire.at(1).toObject().value("uid").toString(), QStringLiteral("u-peer"));
        session->sendMention(QStringLiteral("g-quote"), QStringLiteral("@All @Fixture"), mentions, ignore, QStringLiteral("22"));
        QCOMPARE(wireOf(mentionPath), wire);
        session->sendQuote(QStringLiteral("g-quote"), true, QStringLiteral("hi"), quoted, ignore, QStringLiteral("23"), {}, mentions);
        QVERIFY(!sent.value(quotePath).contains("mentionInfo"));
    }

    void testHistoryRetriedAfterReconnect() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        const QString convId = QStringLiteral("u-history-fixture");
        client.selectConversation(convId, QStringLiteral("Fixture"), QString());
        QVERIFY(!client.historyRequestedForTesting(convId));
        ZaloSession* session = client.apiClient()->session();
        QVERIFY(session != nullptr);
        emit session->realtimeStateChanged(true);
        QVERIFY(client.historyRequestedForTesting(convId));
    }

    void testGroupAOptimizationsLockIn() {
        AvatarImageProvider::clearMemCache();
        QImage avatarImg(48, 48, QImage::Format_ARGB32);
        avatarImg.fill(Qt::red);
        AvatarImageProvider::insertMemCache(QStringLiteral("https://zadn.vn/ava.jpg@48c"), avatarImg);

        QImage hugeMedia(1200, 1200, QImage::Format_ARGB32);
        hugeMedia.fill(Qt::green);
        AvatarImageProvider::insertMemCache(QStringLiteral("https://zadn.vn/huge.jpg#1200n"), hugeMedia);
        QImage probeOut;
        QVERIFY(!AvatarImageProvider::lookupMemCache(QStringLiteral("https://zadn.vn/huge.jpg#1200n"), &probeOut));

        QImage chunkMedia(880, 880, QImage::Format_ARGB32);
        chunkMedia.fill(Qt::blue);
        for (int i = 0; i < 6; ++i) {
            AvatarImageProvider::insertMemCache(QStringLiteral("https://zadn.vn/m%1.jpg#880n").arg(i), chunkMedia);
        }
        QVERIFY(AvatarImageProvider::lookupMemCache(QStringLiteral("https://zadn.vn/ava.jpg@48c"), &probeOut));
        QCOMPARE(probeOut.size(), QSize(48, 48));
        AvatarImageProvider::clearMemCache();

        ZaloClient client;
        const QJsonObject staticWebp{
            {"msgId", "7101"}, {"uidFrom", "u-p1"}, {"idTo", "u-me"},
            {"msgType", "chat.photo"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"href", "https://example.invalid/static.webp"},
                                    {"thumb", "https://example.invalid/static.webp"}}}
        };
        const MessageItem webpItem = client.toMessageItemForTesting(staticWebp, false);
        QCOMPARE(webpItem.messageType(), QStringLiteral("image"));
        QVERIFY(webpItem.extra().value("animatedUrl").toString().isEmpty());

        const QJsonObject animGif{
            {"msgId", "7102"}, {"uidFrom", "u-p1"}, {"idTo", "u-me"},
            {"msgType", "chat.photo"}, {"ts", "1700000000001"},
            {"content", QJsonObject{{"href", "https://example.invalid/anim.gif"},
                                    {"thumb", "https://example.invalid/anim.jpg"}}}
        };
        const MessageItem gifItem = client.toMessageItemForTesting(animGif, false);
        QCOMPARE(gifItem.messageType(), QStringLiteral("image"));
        QCOMPARE(gifItem.extra().value("animatedUrl").toString(), QStringLiteral("https://example.invalid/anim.gif"));

        const QJsonObject zgifMsg{
            {"msgId", "7103"}, {"uidFrom", "u-p1"}, {"idTo", "g-gif"},
            {"msgType", "chat.gif"}, {"ts", "1700000000002"},
            {"content", QJsonObject{{"href", "https://zchat-search.zadn.vn/8884179135713762630_gif"},
                                    {"thumb", "https://zchat-search.zadn.vn/8884179135713762630_png"}}}
        };
        const MessageItem zgifItem = client.toMessageItemForTesting(zgifMsg, true);
        QCOMPARE(zgifItem.messageType(), QStringLiteral("image"));
        QCOMPARE(zgifItem.extra().value("animatedUrl").toString(),
                 QStringLiteral("https://zchat-search.zadn.vn/8884179135713762630_gif"));

        {
            ZaloOfflineStore store;
            store.bindOwner(QStringLiteral("u-ts-owner"));
            store.clearCache();
            store.bindOwner(QStringLiteral("u-ts-owner"));
            QCOMPARE(store.ownerUid(), QStringLiteral("u-ts-owner"));

            MessageItem item;
            item.id = QStringLiteral("msg-ts-901");
            item.cliMsgId = QStringLiteral("cli-ts-901");
            item.senderId = QStringLiteral("u-ts-peer");
            item.text = QStringLiteral("indexed ts check");
            item.ts = 1700000123456LL;
            QVERIFY(store.saveMessage(QStringLiteral("u-ts-peer"), item));

            MessageItem cachedGif;
            cachedGif.id = QStringLiteral("msg-gif-902");
            cachedGif.senderId = QStringLiteral("u-ts-peer");
            cachedGif.setMessageType(MessageType::Image);
            cachedGif.setMediaUrl(QStringLiteral("https://zgif-v2.zdn.vn/thumb.png"));
            cachedGif.setHref(QStringLiteral("https://zgif-v2.zdn.vn/anim.gif"));
            cachedGif.ts = 1700000123457LL;
            QVERIFY(store.saveMessage(QStringLiteral("u-ts-peer"), cachedGif, zgifMsg, true));

            MessageItem cachedStaticWebp = webpItem;
            cachedStaticWebp.id = QStringLiteral("msg-webp-903");
            cachedStaticWebp.ts = 1700000123458LL;
            QVERIFY(store.saveMessage(QStringLiteral("u-ts-peer"), cachedStaticWebp, staticWebp, false));

            const QVector<MessageItem> reloaded = store.loadMessages(QStringLiteral("u-ts-peer"));
            bool foundGif = false;
            bool foundWebp = false;
            for (const MessageItem& r : reloaded) {
                if (r.id == QStringLiteral("msg-gif-902")) {
                    foundGif = true;
                    QCOMPARE(r.extra().value("animatedUrl").toString(), cachedGif.href());
                } else if (r.id == QStringLiteral("msg-webp-903")) {
                    foundWebp = true;
                    QVERIFY(r.extra().value("animatedUrl").toString().isEmpty());
                }
            }
            QVERIFY(foundGif);
            QVERIFY(foundWebp);

            MessageModel gifModel;
            gifModel.loadConversation(QStringLiteral("u-ts-peer"));
            MessageItem staleGif = gifItem;
            staleGif.removeExtra(QStringLiteral("animatedUrl"));
            gifModel.mergeMessages(QStringLiteral("u-ts-peer"), {staleGif});
            QVERIFY(gifModel.data(gifModel.index(0), MessageModel::ExtraRole).toMap().value("animatedUrl").toString().isEmpty());
            QSignalSpy backfillSpy(&gifModel, &MessageModel::dataChanged);
            gifModel.mergeMessages(QStringLiteral("u-ts-peer"), {gifItem});
            QVERIFY(!backfillSpy.isEmpty());
            QCOMPARE(gifModel.data(gifModel.index(0), MessageModel::ExtraRole).toMap().value("animatedUrl").toString(),
                     QStringLiteral("https://example.invalid/anim.gif"));
            const QVariantList media = gifModel.mediaItems();
            QCOMPARE(media.size(), 1);
            QCOMPARE(media.at(0).toMap().value("animated").toBool(), true);
            QCOMPARE(media.at(0).toMap().value("url").toString(), QStringLiteral("https://example.invalid/anim.gif"));

            QString convOut;
            QCOMPARE(store.messageTs(QStringLiteral("msg-ts-901"), &convOut), 1700000123456LL);
            QCOMPARE(convOut, QStringLiteral("u-ts-peer"));
            convOut.clear();
            QCOMPARE(store.messageTs(QStringLiteral("cli-ts-901"), &convOut), 1700000123456LL);
            QCOMPARE(convOut, QStringLiteral("u-ts-peer"));
            store.clearCache();
        }

        {
            Zalos::Core::Call::CameraSender sender;
            Zalos::Core::Media::ZVideoSink previewSink;
            QSignalSpy previewSpy(&previewSink, &Zalos::Core::Media::ZVideoSink::videoFrameChanged);
            QSignalSpy encodeSpy(&sender, &Zalos::Core::Call::CameraSender::frameEncoded);
            sender.setPreviewSink(&previewSink);
            sender.setEncodingEnabled(false);
            QCOMPARE(sender.encodingEnabled(), false);

            Zalos::Core::Media::ZVideoFrame frame(QSize(640, 360), Zalos::Core::Media::ZVideoFrame::PixelFormat::YUV420P);
            for (int p = 0; p < 3; ++p) {
                const int rows = p == 0 ? 360 : 180;
                memset(frame.writableBits(p), 128, size_t(frame.bytesPerLine(p) * rows));
            }

            sender.processFrame(frame);
            QCOMPARE(previewSpy.count(), 1);
            QCOMPARE(encodeSpy.count(), 0);

            sender.setEncodingEnabled(true);
            QCOMPARE(sender.encodingEnabled(), true);
            if (Zalos::Core::Call::OpenH264::instance().available()) {
                sender.processFrame(frame);
                QCOMPARE(encodeSpy.count(), 1);
                QCOMPARE(encodeSpy.first().at(0).toBool(), true);
            }
        }

        {
            Zalos::Core::Media::VoiceRecorder recorder;
            const bool hasHwMic = !QDir(QStringLiteral("/dev/snd")).entryList({QStringLiteral("pcm*c")}, QDir::System).isEmpty();
            if (!hasHwMic) {
                QCOMPARE(recorder.available(), false);
                QCOMPARE(recorder.unavailableReason(), QStringLiteral("no_microphone"));
            }
        }
    }

    void testVoiceClipActionDiscardsOnlyAtLimitAfterSwitch() {
        using Zalos::Core::Media::VoiceClipAction;
        using Zalos::Core::Media::VoiceRecorder;
        using Zalos::Core::Media::voiceClipAction;
        const QString chatA = QStringLiteral("u-a");
        const QString chatB = QStringLiteral("u-b");
        QCOMPARE(int(voiceClipAction(VoiceRecorder::kMaxDurationMs, chatA, chatB)), int(VoiceClipAction::Discard));
        QCOMPARE(int(voiceClipAction(VoiceRecorder::kMaxDurationMs, chatA, chatA)), int(VoiceClipAction::Send));
        QCOMPARE(int(voiceClipAction(VoiceRecorder::kMaxDurationMs - 1, chatA, chatB)), int(VoiceClipAction::Send));
        QCOMPARE(int(voiceClipAction(3200, chatA, chatB)), int(VoiceClipAction::Send));
    }

    void testVoiceRecordingCancelsOnConversationSwitch() {
        QTemporaryDir takes;
        QVERIFY(takes.isValid());
        const QString take = takes.path() + QStringLiteral("/take.aac");
        QFile f(take);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(2048, '\0'));
        f.close();

        ZaloClient client;
        client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Voice"), QString());
        Zalos::Core::Media::VoiceRecorder* recorder = client.voiceRecorder();
        QSignalSpy finished(recorder, &Zalos::Core::Media::VoiceRecorder::finished);
        recorder->beginForTesting(take);
        QVERIFY(recorder->recording());

        client.selectConversation(QStringLiteral("u-other"), QStringLiteral("Fixture Other"), QString());
        QTRY_VERIFY_WITH_TIMEOUT(!recorder->recording(), 3000);
        QCOMPARE(finished.count(), 0);
        QVERIFY(!QFile::exists(take));
    }

    void testVoiceRecordingCancelsOnLogout() {
        QTemporaryDir takes;
        QVERIFY(takes.isValid());
        const QString take = takes.path() + QStringLiteral("/take.aac");
        QFile f(take);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(2048, '\0'));
        f.close();

        ZaloClient client;
        client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Voice"), QString());
        client.setLoggedInForTesting(true);
        Zalos::Core::Media::VoiceRecorder* recorder = client.voiceRecorder();
        QSignalSpy finished(recorder, &Zalos::Core::Media::VoiceRecorder::finished);
        recorder->beginForTesting(take);
        QVERIFY(recorder->recording());

        client.setLoggedInForTesting(false);
        QVERIFY(!recorder->recording());
        QCOMPARE(finished.count(), 0);
        QVERIFY(!QFile::exists(take));
    }

    void testVoiceRecordingAtLimitSendsWhileInSameConversation() {
        QTemporaryDir takes;
        QVERIFY(takes.isValid());
        const QString take = takes.path() + QStringLiteral("/take.aac");
        QFile f(take);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(2048, '\0'));
        f.close();

        ZaloClient client;
        client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Voice"), QString());
        Zalos::Core::Media::VoiceRecorder* recorder = client.voiceRecorder();
        recorder->beginForTesting(take, Zalos::Core::Media::VoiceRecorder::kMaxDurationMs);
        recorder->stop();
        QCOMPARE(client.messageModel()->rowCount(), 1);
        const QModelIndex i = client.messageModel()->index(0);
        QCOMPARE(client.messageModel()->data(i, MessageModel::MessageTypeRole).toString(), QString("voice"));
        QVERIFY(client.messageModel()->data(i, MessageModel::ExtraRole).toMap().value("durationMs").toInt()
                >= Zalos::Core::Media::VoiceRecorder::kMaxDurationMs);
    }

    void testStickerApplyCategoryEmitsOnUrl() {
        Zalos::Core::Network::StickerStore store({});
        store.applyCatalogForTesting(QJsonArray{QJsonObject{{"id", 42}, {"name", "Fixture Pack"}}});
        QSignalSpy spy(&store, &Zalos::Core::Network::StickerStore::categoriesChanged);
        store.applyCategoryForTesting(42, QJsonArray{QJsonObject{{"id", 1001}, {"cateId", 42}, {"stickerUrl", ""}}});
        QCOMPARE(spy.count(), 0);
        store.applyCategoryForTesting(
            42, QJsonArray{QJsonObject{{"id", 1001}, {"cateId", 42}, {"stickerUrl", "https://example.invalid/s.png"}}});
        QCOMPARE(spy.count(), 1);
    }

    void testTrimMessageCachesKeepsResidentThreadRawMessages() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        const QString residentConv = QStringLiteral("u-resident");
        const QString residentMsg = QStringLiteral("m-resident-1");
        Zalos::Core::Models::MessageItem item;
        item.id = residentMsg;
        item.senderId = residentConv;
        item.text = QStringLiteral("hello");
        item.ts = 1765500000000;
        client.messageModel()->mergeMessages(residentConv, {item});
        client.insertRawMessageForTesting(residentConv, residentMsg, QJsonObject{{"msgId", residentMsg}});

        client.selectConversation(QStringLiteral("u-other"), QStringLiteral("Fixture Other"), QString());
        for (int i = 0; i < 4050; ++i) {
            const QString id = QStringLiteral("m-evict-%1").arg(i);
            client.insertRawMessageForTesting(QStringLiteral("u-evict"), id, QJsonObject{{"msgId", id}});
        }
        client.trimMessageCachesForTesting();
        QVERIFY(client.hasRawMessageForTesting(residentMsg));
        QVERIFY(client.rawMessageCountForTesting() <= 3001);
    }

    void testPresencePushEmitsStatusOnlyForCurrentConversation() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.selectConversation(QStringLiteral("u-current"), QStringLiteral("Fixture Current"), QString());
        QSignalSpy statusSpy(&client, &ZaloClient::conversationStatusChanged);
        client.presence()->handlePush(QStringLiteral("u-other"), 0, 1);
        QCOMPARE(statusSpy.count(), 0);
        client.presence()->handlePush(QStringLiteral("u-current"), 0, 1);
        QCOMPARE(statusSpy.count(), 1);
    }

    void testMyQrShowsTheDownloadedPictures() {
        MyQrRig rig;
        rig.files = {{"/avatar.png", pngOf(Qt::red)}, {"/qr.png", redirectTo("https://203.0.113.7/moved.png")}, {"/moved.png", pngOf(Qt::white)}};
        QVERIFY(rig.load());
        QCOMPARE(rig.api.count(QStringLiteral("/moved.png")), 1);
        QVERIFY(!rig.profile.myQr()->imageUrl().isEmpty());
        QCOMPARE(rig.center(), QColor(Qt::red));
        QCOMPARE(rig.service.notices, QStringList());
    }

    void testMyQrFailuresAreSilentForTheAvatarOnly() {
        const QStringList failed{QStringLiteral("Couldn't load the QR code")};
        const QByteArray tooBig = pngOf(Qt::red) + QByteArray(2 * 1024 * 1024, '\0');
        const QByteArray missing("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        const QList<QByteArray> broken{tooBig, missing, QByteArray("words"), redirectTo("http://127.0.0.1/inside.png")};
        for (const QByteArray& bad : broken) {
            MyQrRig rig;
            rig.files = {{"/avatar.png", bad}, {"/qr.png", pngOf(Qt::white)}};
            QVERIFY(rig.load());
            QVERIFY(!rig.profile.myQr()->imageUrl().isEmpty());
            QVERIFY(rig.center() != QColor(Qt::red));
            QCOMPARE(rig.service.notices, QStringList());

            MyQrRig other;
            other.files = {{"/avatar.png", pngOf(Qt::red)}, {"/qr.png", bad}};
            QVERIFY(other.load());
            QVERIFY(other.profile.myQr()->imageUrl().isEmpty());
            QCOMPARE(other.service.notices, failed);
            QCOMPARE(other.api.count(QStringLiteral("/inside.png")), 0);
        }
    }

    void testMyQrAnswersAfterLogoutAreDroppedAndReleased() {
        MyQrRig rig;
        rig.profile.loadMyQr();
        QTRY_COMPARE(rig.api.held(), 2);
        rig.profile.reset();
        rig.api.answerHeld(pngOf(Qt::red));
        QTRY_VERIFY(settled(rig.pictures));
        QVERIFY(rig.profile.myQr()->imageUrl().isEmpty());
        QCOMPARE(rig.service.notices, QStringList());
    }

    void testMyQrKeepsTheNewestAvatar() {
        MyQrRig rig;
        rig.files = {{"/newer.png", pngOf(Qt::green)}, {"/qr.png", pngOf(Qt::white)}};
        rig.profile.loadMyQr();
        QTRY_COMPARE(rig.api.held(), 1);
        rig.avatarUrl = QStringLiteral("https://203.0.113.7/newer.png");
        rig.profile.loadMyQr();
        QTRY_COMPARE(rig.center(), QColor(Qt::green));
        rig.api.answerHeld(pngOf(Qt::red));
        QTRY_VERIFY(settled(rig.pictures));
        QCOMPARE(rig.center(), QColor(Qt::green));
    }

    void testQuickMessagesReloadOrReportTheFailure() {
        bool failing = false;
        TestSupport::LoopbackApi api([&failing](const TestSupport::LoopbackApi::Request&) {
            return failing ? TestSupport::jsonEnvelope(114) : TestSupport::jsonEnvelope(0, QJsonObject{});
        });
        ServiceRig rig(api);
        ServiceHooks hooks;
        rig.fill(hooks);
        QuickMessages quick(hooks);
        const QString list = QStringLiteral("/api/quickmessage/list");
        quick.create(QStringLiteral("hi"), QStringLiteral("fixture words"));
        QTRY_COMPARE(api.count(list), 1);
        quick.update(7, QStringLiteral("hi"), QStringLiteral("fixture words"));
        QTRY_COMPARE(api.count(list), 2);
        quick.remove(7);
        QTRY_COMPARE(api.count(list), 3);
        QTRY_VERIFY(settled(rig.network));
        QCOMPARE(rig.notices, QStringList());

        failing = true;
        quick.create(QStringLiteral("hi"), QStringLiteral("fixture words"));
        QTRY_COMPARE(rig.notices, QStringList{QStringLiteral("Couldn't create quick message: 114")});
        quick.update(7, QStringLiteral("hi"), QStringLiteral("fixture words"));
        QTRY_COMPARE(rig.notices.value(1), QStringLiteral("Couldn't update quick message: 114"));
        quick.remove(7);
        QTRY_COMPARE(rig.notices.value(2), QStringLiteral("Couldn't delete quick message: 114"));
        QCOMPARE(api.count(list), 3);

        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        for (const int code : {0, 114}) {
            quick.remove(7);
            QTRY_COMPARE(api.held(), 1);
            quick.reset();
            api.answerHeld(TestSupport::jsonEnvelope(code));
            QTRY_VERIFY(settled(rig.network));
        }
        QCOMPARE(rig.notices.size(), 3);
        QCOMPARE(api.count(list), 3);
    }

    void testGroupAdminEditsReportEachFailure() {
        bool failing = false;
        TestSupport::LoopbackApi api([&failing](const TestSupport::LoopbackApi::Request&) {
            if (failing) return TestSupport::jsonEnvelope(114);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"link", "https://zalo.me/g/fixture01"}, {"enabled", 0},
                                                            {"grid_message_map", QJsonObject{{"g-1", QJsonObject{{"error_code", 0}}}}}});
        });
        ServiceRig rig(api);
        GroupAdmin::Hooks hooks;
        rig.fill(hooks);
        QStringList changed;
        hooks.groupChanged = [&changed](const QString& id) { changed << id; };
        GroupAdmin admin(hooks);
        const QString group = QStringLiteral("g-1");
        const QString member = QStringLiteral("u-peer");
        const QList<std::function<void()>> edits{
            [&]() { admin.copyLinkFor(group); },
            [&]() { admin.inviteToGroups(member, {group}); },
            [&]() { admin.setBlocked(group, member, true); },
            [&]() { admin.setBlocked(group, member, false); },
            [&]() { admin.setGroupDeputy(group, member, true); },
            [&]() { admin.setGroupDeputy(group, member, false); },
        };
        const auto run = [&]() {
            rig.notices.clear();
            for (const auto& edit : edits) {
                const qsizetype before = rig.notices.size();
                edit();
                if (!QTest::qWaitFor([&]() { return rig.notices.size() > before; }, 3000)) rig.notices << QStringLiteral("silent");
            }
            return rig.notices;
        };
        QCOMPARE(run(), QStringList({QStringLiteral("The group link is off"), QStringLiteral("Added to 1 group(s)"),
                                     QStringLiteral("Blocked from the group"), QStringLiteral("Unblocked"),
                                     QStringLiteral("Deputy added"), QStringLiteral("Deputy removed")}));
        QCOMPARE(changed, QStringList({group, group, group}));
        failing = true;
        QCOMPARE(run(), QStringList({QStringLiteral("Could not get the group link: 114"), QStringLiteral("Could not add to the groups: 114"),
                                     QStringLiteral("Could not block the member: 114"), QStringLiteral("Could not unblock: 114"),
                                     QStringLiteral("Could not add deputy: 114"), QStringLiteral("Could not remove deputy: 114")}));
        QCOMPARE(changed.size(), 3);
    }
};

int runChatNetworkTests(int argc, char** argv) { return runSuite<TestSystemChatNetwork>(argc, argv); }

#include "test_system_chat_network.moc"
