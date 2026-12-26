#include "test_system_chat_support.h"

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
        std::function<void(bool, const QString&)> pendingDone;
        scheduler.setReadyCheck([&ready]() { return ready; });
        scheduler.setSender([&](const QString& convId, bool, const QString& text, const QJsonArray&, std::function<void(bool, const QString&)> done) {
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
        pendingDone(false, "mạng lỗi");
        QCOMPARE(failed.count(), 1);
        QCOMPARE(scheduler.entriesFor("c1").first().toMap().value("state").toString(), QString("failed"));
        scheduler.cancel(scheduler.entriesFor("c1").first().toMap().value("id").toString());
        QCOMPARE(scheduler.entriesFor("c1").size(), 0);

        QSettings().remove(QStringLiteral("scheduler/u-sched-crash"));
        {
            MessageScheduler s1;
            s1.setAccount(QStringLiteral("u-sched-crash"));
            s1.setReadyCheck([]() { return true; });
            s1.setSender([](const QString&, bool, const QString&, const QJsonArray&, std::function<void(bool, const QString&)>) {});
            QVERIFY(s1.schedule("c1", false, "in-flight", at));
            s1.runDue(at + 1);
        }
        {
            MessageScheduler s2;
            s2.setAccount(QStringLiteral("u-sched-crash"));
            int resent = 0;
            s2.setReadyCheck([]() { return true; });
            s2.setSender([&](const QString&, bool, const QString&, const QJsonArray&, std::function<void(bool, const QString&)>) { ++resent; });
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
            std::function<void(bool, const QString&)> inFlight;
            s3.setReadyCheck([]() { return true; });
            s3.setSender([&](const QString&, bool, const QString&, const QJsonArray&, std::function<void(bool, const QString&)> done) { inFlight = done; });
            QVERIFY(s3.schedule("c1", false, "dang-gui", at));
            QVERIFY(s3.schedule("c2", false, "cho-sau", at + 7200000));
            s3.runDue(at + 1);
            QVERIFY(inFlight);
            s3.clear();
            inFlight(false, QStringLiteral("not_logged_in"));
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
                                 std::function<void(bool, const QString&)>) { sent.insert(convId, tags); });
        loaded.runDue(at + 1);
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.value(QStringLiteral("g1")), mentions);
        QVERIFY(sent.value(QStringLiteral("c1")).isEmpty());

        const QJsonArray old{QJsonObject{{"id", "sched-old"}, {"convId", "g1"}, {"isGroup", true},
                                         {"text", "@Fixture hi"}, {"sendAt", at}, {"state", "pending"}}};
        Zalos::Core::Platform::AppSettings::writeString(key, QString::fromUtf8(QJsonDocument(old).toJson(QJsonDocument::Compact)));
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
        QCOMPARE(webpItem.messageType, QStringLiteral("image"));
        QVERIFY(webpItem.extra.value("animatedUrl").toString().isEmpty());

        const QJsonObject animGif{
            {"msgId", "7102"}, {"uidFrom", "u-p1"}, {"idTo", "u-me"},
            {"msgType", "chat.photo"}, {"ts", "1700000000001"},
            {"content", QJsonObject{{"href", "https://example.invalid/anim.gif"},
                                    {"thumb", "https://example.invalid/anim.jpg"}}}
        };
        const MessageItem gifItem = client.toMessageItemForTesting(animGif, false);
        QCOMPARE(gifItem.messageType, QStringLiteral("image"));
        QCOMPARE(gifItem.extra.value("animatedUrl").toString(), QStringLiteral("https://example.invalid/anim.gif"));

        const QJsonObject zgifMsg{
            {"msgId", "7103"}, {"uidFrom", "u-p1"}, {"idTo", "g-gif"},
            {"msgType", "chat.gif"}, {"ts", "1700000000002"},
            {"content", QJsonObject{{"href", "https://zchat-search.zadn.vn/8884179135713762630_gif"},
                                    {"thumb", "https://zchat-search.zadn.vn/8884179135713762630_png"}}}
        };
        const MessageItem zgifItem = client.toMessageItemForTesting(zgifMsg, true);
        QCOMPARE(zgifItem.messageType, QStringLiteral("image"));
        QCOMPARE(zgifItem.extra.value("animatedUrl").toString(),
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
            cachedGif.messageType = QStringLiteral("image");
            cachedGif.mediaUrl = QStringLiteral("https://zgif-v2.zdn.vn/thumb.png");
            cachedGif.href = QStringLiteral("https://zgif-v2.zdn.vn/anim.gif");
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
                    QCOMPARE(r.extra.value("animatedUrl").toString(), cachedGif.href);
                } else if (r.id == QStringLiteral("msg-webp-903")) {
                    foundWebp = true;
                    QVERIFY(r.extra.value("animatedUrl").toString().isEmpty());
                }
            }
            QVERIFY(foundGif);
            QVERIFY(foundWebp);

            MessageModel gifModel;
            gifModel.loadConversation(QStringLiteral("u-ts-peer"));
            MessageItem staleGif = gifItem;
            staleGif.extra.remove(QStringLiteral("animatedUrl"));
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
            QVideoSink previewSink;
            QSignalSpy previewSpy(&previewSink, &QVideoSink::videoFrameChanged);
            QSignalSpy encodeSpy(&sender, &Zalos::Core::Call::CameraSender::frameEncoded);
            sender.setPreviewSink(&previewSink);
            sender.setEncodingEnabled(false);
            QCOMPARE(sender.encodingEnabled(), false);

            QVideoFrame frame(QVideoFrameFormat(QSize(640, 360), QVideoFrameFormat::Format_YUV420P));
            QVERIFY(frame.map(QVideoFrame::WriteOnly));
            for (int p = 0; p < frame.planeCount(); ++p) {
                memset(frame.bits(p), 128, size_t(frame.mappedBytes(p)));
            }
            frame.unmap();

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
};

int runChatNetworkTests(int argc, char** argv) { return runSuite<TestSystemChatNetwork>(argc, argv); }

#include "test_system_chat_network.moc"
