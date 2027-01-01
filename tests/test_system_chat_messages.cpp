#include "test_system_chat_support.h"
#include "core/network/file_transfers.h"
#include "core/platform/system_tray.h"
#include "core/base/media_caption.h"
#include "core/network/app_preferences.h"
#include "core/base/app_settings.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/qr_image_provider.h"
#include "core/network/link_opener.h"
#include "core/network/message_removal.h"
#include "core/paint/avatar_item.h"
#include "core/paint/message_row_item.h"
#include "core/network/poll_board.h"
#include "core/network/reminder_board.h"
#include <QClipboard>
#include <QQuickImageProvider>
#include <algorithm>
#include <atomic>
#include "core/network/shared_media.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_session.h"
#include "core/network/message_translator.h"
#include "core/network/voice_transcriber.h"
#include "core/network/voice_dictation.h"
#include "core/media/voice_recorder.h"
#include "core/views/chat_composer_views.h"
#include <QTemporaryDir>
#include "test_support_loopback.h"
#include "core/models/message_search_model.h"
#include "core/paint/menu_row_item.h"
#include "core/platform/confirm_service.h"
#include "core/views/confirm_actions.h"
#include "core/views/message_selection.h"
#include "core/views/message_extra_views.h"

namespace {

class MapTileFixture : public QQuickImageProvider {
public:
    MapTileFixture() : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading) {}
    QImage requestImage(const QString&, QSize* size, const QSize&) override {
        ++requests;
        if (!online) return {};
        QImage tile(256, 256, QImage::Format_RGB32);
        tile.fill(Qt::darkGreen);
        *size = tile.size();
        return tile;
    }
    std::atomic<bool> online{false};
    std::atomic<int> requests{0};
};

struct VoiceTranscriptFixture {
    QByteArray reply;
    TestSupport::LoopbackApi api{[this](const TestSupport::LoopbackApi::Request& request) {
        return request.target.contains(path) ? reply : TestSupport::jsonEnvelope(1);
    }};
    ZaloClient client;
    QStringList sentPaths;
    QList<QJsonObject> sentParams;

    static inline const QString path = QStringLiteral("/api/aifeatures/voice2text");
    static inline const QString voiceUrl = QStringLiteral("https://voice.example.invalid/fixture.aac");

    VoiceTranscriptFixture() {
        client.setAppLanguage(QStringLiteral("vi"));
        client.setMyUidForTesting(QStringLiteral("u-me"));
        session()->setApiPostObserverForTesting([this](const QString& target, const QJsonObject& params) {
            if (!target.contains(path)) return;
            sentPaths.append(target);
            sentParams.append(params);
        });
    }
    ~VoiceTranscriptFixture() { session()->setApiPostObserverForTesting({}); }

    Zalos::Core::Network::ZaloSession* session() const { return client.apiClient()->session(); }
    Zalos::Core::Network::VoiceTranscriber* voices() const { return client.voiceTranscriber(); }
    QString state(const char* msgId) const { return voices()->stateOf(QString::fromLatin1(msgId)); }

    void login(bool offersService) {
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        if (offersService) {
            QJsonObject services = info.value(QStringLiteral("zpw_service_map_v3")).toObject();
            services.insert(QStringLiteral("ai_features"), QJsonArray{api.baseUrl()});
            info.insert(QStringLiteral("zpw_service_map_v3"), services);
        }
        session()->setLoginInfoForTesting(info);
        client.setLoggedInForTesting(true);
    }
    void accept(const char* requestId) {
        reply = TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", QString::fromLatin1(requestId)}});
    }
    void press(const char* msgId) { voices()->transcribe(QString::fromLatin1(msgId), voiceUrl); }
    void finish(const QJsonObject& data) {
        session()->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "voice2text"}, {"act", "convert_finish"}, {"data", data}}}}});
    }
    void receiveVoice(const char* msgId, const char* sender) {
        const QJsonObject params{{"duration", 12000}, {"m4a", voiceUrl}};
        emit session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", QString::fromLatin1(msgId)}, {"cliMsgId", QString::fromLatin1(msgId)}, {"uidFrom", QString::fromLatin1(sender)},
            {"idTo", "u-me"}, {"msgType", "chat.voice"},
            {"content", QJsonObject{{"href", voiceUrl}, {"title", ""}, {"description", ""}, {"thumb", ""}, {"action", ""},
                                    {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}},
            {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
    }
};

QJsonObject voiceResult(const char* requestId, const QString& text, int error = 0, int hasMore = 0) {
    return QJsonObject{{"req_id", QString::fromLatin1(requestId)}, {"err", error}, {"text", text},
                       {"url", VoiceTranscriptFixture::voiceUrl}, {"has_more", hasMore}};
}

}

class TestSystemChatMessages : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testPropertyExtSizeAndColorStyles() {
        ZaloClient client;
        client.setMyUidForTesting("u-pe-me");
        auto styleOf = [&client](const QJsonObject& propertyExt, const QJsonObject& props) {
            QJsonObject msg{{"msgId", "pe1"}, {"uidFrom", "u-pe-peer"}, {"idTo", "u-pe-me"}, {"msgType", "chat.text"},
                            {"ts", "1700000000000"}, {"content", "Fixture"}, {"propertyExt", propertyExt}};
            for (auto it = props.constBegin(); it != props.constEnd(); ++it) msg.insert(it.key(), it.value());
            QStringList out;
            for (const QVariant& v : client.toMessageItemForTesting(msg, false).extra().value("styles").toList()) {
                const QVariantMap m = v.toMap();
                out << QStringLiteral("%1+%2 %3").arg(m.value("start").toInt()).arg(m.value("len").toInt()).arg(m.value("st").toString());
            }
            return out.join(QStringLiteral(" | "));
        };
        const QJsonObject none;
        QCOMPARE(styleOf(QJsonObject{{"size", 256}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 181}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 180}}, none), QStringLiteral("0+7 f_18"));
        QCOMPARE(styleOf(QJsonObject{{"size", 120}}, none), QStringLiteral("0+7 f_18"));
        QCOMPARE(styleOf(QJsonObject{{"size", 119}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 86}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 85}}, none), QStringLiteral("0+7 f_13"));
        QCOMPARE(styleOf(QJsonObject{{"size", 1}}, none), QStringLiteral("0+7 f_13"));
        QCOMPARE(styleOf(QJsonObject{{"size", 50}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 0}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", 0xf7b503}}, none), QStringLiteral("0+7 c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"color", 0}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"color", 0x050a19}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 256}, {"color", 0xf7b503}}, none), QStringLiteral("0+7 f_20,c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"size", 100}, {"color", 0xf7b503}}, none), QStringLiteral("0+7 c_f7b503"));
        QCOMPARE(styleOf(QJsonObject{{"size", 256}, {"color", 0x050a19}}, none), QStringLiteral("0+7 f_20"));
        QCOMPARE(styleOf(QJsonObject{{"size", 50}, {"color", -1}}, none), QString());
        QCOMPARE(styleOf(QJsonObject{{"size", 256}},
                         QJsonObject{{"textProperties", QJsonObject{{"styles", QJsonArray{QJsonObject{{"start", 0}, {"len", 3}, {"st", "b"}}}}}}}),
                 QStringLiteral("0+3 b"));
    }

    void testDictationTypesTheSpokenText() {
        QTemporaryDir takes;
        QVERIFY(takes.isValid());
        VoiceTranscriptFixture f;
        const QString path = takes.path() + QStringLiteral("/take.aac");
        int uploads = 0;
        int forwards = 0;
        bool uploadWorks = true;
        TestSupport::LoopbackApi files{[&](const TestSupport::LoopbackApi::Request& request) {
            if (request.target.contains(QStringLiteral("/forward"))) ++forwards;
            if (!request.target.contains(QStringLiteral("/voice/upload"))) return TestSupport::jsonEnvelope(1);
            ++uploads;
            if (!uploadWorks) return TestSupport::jsonEnvelope(-1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"fileId", QString::number(7000 + uploads)}, {"finished", 1}});
        }};
        const auto login = [&]() {
            QJsonObject info = f.api.loginInfo(QStringLiteral("u-me"));
            QJsonObject services = info.value(QStringLiteral("zpw_service_map_v3")).toObject();
            services.insert(QStringLiteral("ai_features"), QJsonArray{f.api.baseUrl()});
            services.insert(QStringLiteral("file"), QJsonArray{files.baseUrl()});
            info.insert(QStringLiteral("zpw_service_map_v3"), services);
            f.session()->setLoginInfoForTesting(info);
            f.client.setLoggedInForTesting(true);
        };
        auto* dictation = f.client.dictation();
        auto* recorder = f.client.voiceRecorder();
        const auto speak = [&]() {
            QFile take(path);
            QVERIFY(take.open(QIODevice::WriteOnly));
            take.write(QByteArray(2048, '\0'));
            take.close();
            recorder->beginForTesting(path, 3000);
            QCOMPARE(dictation->state(), QStringLiteral("listening"));
            dictation->finish();
        };
        const auto uploaded = [&]() {
            f.session()->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
                {"act_type", "voice_aac_success"}, {"fileId", QString::number(7000 + uploads)},
                {"data", QJsonObject{{"5", "https://voice.example.invalid/fixture.amr"}, {"6", f.voiceUrl}}}}}}});
        };
        const auto spokenIs = [&](const char* requestId, const QString& text, int error = 0) {
            f.finish(voiceResult(requestId, text, error));
        };
        f.client.selectConversation(QStringLiteral("u-a"), QStringLiteral("Fixture A"), QString());
        QSignalSpy notices(&f.client, &ZaloClient::notice);
        const auto restoreMode = qScopeGuard([&f]() { f.client.settings()->setVoiceAsText(false); });
        f.client.settings()->setVoiceAsText(true);
        QVERIFY2(!dictation->asText(), "without the service a recording stays a voice message");

        login();
        QVERIFY(f.voices()->available());
        QVERIFY(dictation->asText());
        recorder->beginForTesting(path, 3000);
        QCOMPARE(dictation->state(), QStringLiteral("listening"));
        f.client.settings()->setVoiceAsText(false);
        QCOMPARE(dictation->state(), QString());
        f.client.settings()->setVoiceAsText(true);
        QCOMPARE(dictation->state(), QStringLiteral("listening"));
        dictation->cancel();
        QVERIFY(!recorder->recording());
        QCOMPARE(dictation->state(), QString());
        QSignalSpy ready(&f.client, &ZaloClient::dictatedTextReady);
        f.accept("d-1");
        speak();
        QCOMPARE(dictation->state(), QStringLiteral("working"));
        QCOMPARE(dictation->conversationId(), QStringLiteral("u-a"));
        QTRY_COMPARE(uploads, 1);
        QTest::qWait(50);
        uploaded();
        QTRY_COMPARE(f.sentParams.size(), 1);
        QCOMPARE(f.sentParams.last().value("url").toString(), f.voiceUrl);
        QTest::qWait(100);
        spokenIs("d-1", QStringLiteral("Fixture spoken"));
        QTRY_COMPARE(ready.count(), 1);
        QCOMPARE(ready.last().at(0).toString(), QStringLiteral("Fixture spoken"));
        QCOMPARE(dictation->state(), QString());
        QVERIFY(!QFile::exists(path));
        QCOMPARE(forwards, 0);
        QCOMPARE(f.client.messageModel()->rowCount(), 0);

        f.client.setDraft(QStringLiteral("u-a"), QStringLiteral("Fixture draft"));
        f.accept("d-2");
        speak();
        QTRY_COMPARE(uploads, 2);
        QTest::qWait(50);
        uploaded();
        QTRY_COMPARE(f.sentParams.size(), 2);
        QTest::qWait(100);
        f.client.selectConversation(QStringLiteral("u-b"), QStringLiteral("Fixture B"), QString());
        spokenIs("d-2", QStringLiteral("more words"));
        QTRY_COMPARE(f.client.draftFor(QStringLiteral("u-a")), QStringLiteral("Fixture draft more words"));
        QCOMPARE(ready.count(), 1);

        uploadWorks = false;
        speak();
        QTRY_COMPARE_WITH_TIMEOUT(dictation->state(), QStringLiteral("failed"), 10000);
        QVERIFY(!dictation->message().isEmpty());
        QVERIFY(QFile::exists(path));
        uploadWorks = true;
        f.accept("d-3");
        const int before = uploads;
        dictation->retry();
        QCOMPARE(dictation->state(), QStringLiteral("working"));
        QTRY_VERIFY(uploads > before);
        QTest::qWait(50);
        uploaded();
        QTRY_COMPARE(f.sentParams.size(), 3);
        QTest::qWait(100);
        spokenIs("d-3", QString(), 500);
        QTRY_COMPARE(dictation->state(), QStringLiteral("failed"));
        const int kept = uploads;
        f.accept("d-4");
        dictation->retry();
        QTRY_COMPARE(f.sentParams.size(), 4);
        QCOMPARE(uploads, kept);
        dictation->cancel();
        QCOMPARE(dictation->state(), QString());
        QVERIFY(!QFile::exists(path));
        QTest::qWait(100);
        spokenIs("d-4", QStringLiteral("late"));
        QTest::qWait(100);
        QCOMPARE(ready.count(), 1);

        speak();
        QCOMPARE(dictation->state(), QStringLiteral("working"));
        f.client.setLoggedInForTesting(false);
        f.client.logout();
        QCOMPARE(dictation->state(), QString());
        QVERIFY(!QFile::exists(path));

        using Zalos::Core::Views::ChatComposerView;
        QCOMPARE(ChatComposerView::joinedSpeech(QStringLiteral("a"), QStringLiteral(" b "), QStringLiteral("c")), QStringLiteral(" b "));
        QCOMPARE(ChatComposerView::joinedSpeech(QString(), QStringLiteral("b"), QString()), QStringLiteral("b"));
        QCOMPARE(ChatComposerView::joinedSpeech(QStringLiteral("a\n"), QStringLiteral("b"), QStringLiteral(".")), QStringLiteral("b "));
    }

    void testRowsBuildOnlyTheirParts() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-parts"), QStringLiteral("Fixture Parts"), QString());
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QVector<MessageItem> items;
        auto add = [&](const QString& id, const QString& type, const QString& text) -> MessageItem& {
            MessageItem m;
            m.id = id;
            m.cliMsgId = id;
            m.ts = now - 60000 + items.size() * 1000;
            m.setMessageType(type);
            m.text = text;
            m.senderId = QStringLiteral("u-parts");
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("99801"), QStringLiteral("text"), QStringLiteral("Fixture first"));
        add(QStringLiteral("99802"), QStringLiteral("text"), QStringLiteral("Fixture second"));
        add(QStringLiteral("99803"), QStringLiteral("system"), QStringLiteral("Fixture notice"));
        for (int i = 0; i < 3; ++i) {
            MessageItem& photo = add(QString::number(99804 + i), QStringLiteral("image"), QString());
            photo.setMediaUrl(QStringLiteral("https://example.invalid/%1.jpg").arg(i));
            photo.insertExtra(QStringLiteral("groupLayoutId"), QStringLiteral("L1"));
        }
        MessageItem& sending = add(QStringLiteral("99809"), QStringLiteral("text"), QStringLiteral("Fixture sending"));
        sending.isMine = true;
        sending.senderId = QStringLiteral("u-me");
        sending.setStatus(MessageStatus::Sending);
        client.messageModel()->mergeMessages(QStringLiteral("u-parts"), items);
        client.selectConversation(QStringLiteral("u-parts"), QStringLiteral("Fixture Parts"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 900));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        auto rowOf = [list](const QString& id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->objectName() == QLatin1String("messageRow") && row->property("msgId").toString() == id) return row;
            return nullptr;
        };
        auto objectsIn = [&](const QString& id) {
            QQuickItem* row = rowOf(id);
            return row ? int(row->findChildren<QObject*>().size()) : -1;
        };
        std::function<QQuickItem*(QQuickItem*, const QString&)> shown = [&](QQuickItem* item, const QString& name) -> QQuickItem* {
            if (item->objectName() == name && item->isVisible()) return item;
            for (QQuickItem* child : item->childItems())
                if (QQuickItem* hit = shown(child, name)) return hit;
            return nullptr;
        };
        QTRY_VERIFY(rowOf(QStringLiteral("99801")) != nullptr && rowOf(QStringLiteral("99806")) != nullptr);
        QVERIFY2(objectsIn(QStringLiteral("99802")) < 110, qPrintable(QString::number(objectsIn(QStringLiteral("99802")))));
        QVERIFY(objectsIn(QStringLiteral("99803")) > 0);
        QVERIFY2(objectsIn(QStringLiteral("99803")) <= objectsIn(QStringLiteral("99802")) + 4, qPrintable(QString::number(objectsIn(QStringLiteral("99803")))));
        QCOMPARE(rowOf(QStringLiteral("99805"))->height(), 0.0);
        QVERIFY2(objectsIn(QStringLiteral("99805")) < 40, qPrintable(QString::number(objectsIn(QStringLiteral("99805")))));

        client.messageModel()->removeMessage(QStringLiteral("u-parts"), QStringLiteral("99804"));
        QTRY_VERIFY(rowOf(QStringLiteral("99805")) != nullptr && rowOf(QStringLiteral("99805"))->height() > 60);

        QQuickItem* sent = rowOf(QStringLiteral("99809"));
        QVERIFY(sent != nullptr);
        QTRY_COMPARE(sent->property("sendOpacity").toDouble(), 1.0);
        QTRY_COMPARE(sent->property("sendRise").toDouble(), 0.0);

        QQuickItem* row = rowOf(QStringLiteral("99802"));
        auto* scope = row->property("scope").value<QObject*>();
        QVERIFY(scope != nullptr);
        QVERIFY(!row->property("selectionMode").toBool());
        row->setProperty("swipeOffset", 40.0);
        row->setProperty("swipeReturning", true);
        QTRY_COMPARE(row->property("swipeOffset").toDouble(), 0.0);
        const qreal plainHeight = row->height();
        scope->setProperty("selectionMode", true);
        row->setProperty("selected", true);
        QTRY_VERIFY(row->property("selectionMode").toBool());
        QTRY_VERIFY(row->property("selected").toBool());
        QCOMPARE(row->height(), plainHeight);
        scope->setProperty("selectionMode", false);
        QTRY_VERIFY(!row->property("selectionMode").toBool());

        client.messageModel()->setStatus(QStringLiteral("u-parts"), QStringLiteral("99809"), QStringLiteral("failed"));
        QQuickItem* resend = nullptr;
        QTRY_VERIFY((resend = shown(sent, QStringLiteral("resendStatus"))) != nullptr);
        TestSupport::waitForUiSettled(window, 300);
        const QRectF link = resend->mapRectToScene(resend->boundingRect());
        const QRectF failedRow = sent->mapRectToScene(sent->boundingRect());
        QVERIFY(link.width() > 40);
        QVERIFY(failedRow.contains(link));
        const int before = client.messageModel()->rowCount();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPointF(link.right() - 8, link.center().y()).toPoint());
        QTRY_VERIFY(rowOf(QStringLiteral("99809")) == nullptr);
        QTRY_COMPARE(client.messageModel()->rowCount(), before);
        QVERIFY(client.messageModel()->message(QStringLiteral("u-parts"), QStringLiteral("99809")).id.isEmpty());

        const auto uploadRow = [&](const QString& id, const QString& type, const QString& text, const QString& media) {
            MessageItem upload;
            upload.id = id;
            upload.cliMsgId = id;
            upload.ts = now + id.toLongLong();
            upload.setMessageType(type);
            upload.text = text;
            upload.setMediaUrl(media);
            upload.isMine = true;
            upload.senderId = QStringLiteral("u-me");
            upload.setStatus(MessageStatus::Sending);
            return upload;
        };
        client.messageModel()->mergeMessages(QStringLiteral("u-parts"), {
            uploadRow(QStringLiteral("99810"), QStringLiteral("file"), QStringLiteral("fixture.zip"), QString()),
            uploadRow(QStringLiteral("99811"), QStringLiteral("image"), QString(), QStringLiteral("https://example.invalid/upload.jpg"))});
        const QString fileId = QStringLiteral("99810");
        const QString photoId = QStringLiteral("99811");
        QStringList cancelled;
        for (const QString& id : {fileId, photoId})
            client.files()->beginUpload(id, [&cancelled, id]() { cancelled.append(id); });
        client.files()->setUploadProgress(photoId, 0.42);
        client.files()->setUploadProgress(fileId, 0.42);
        const auto pressAt = [&](QQuickItem* item, bool rightEdge) {
            TestSupport::waitForUiSettled(window, 300);
            const QRectF box = item->mapRectToScene(item->boundingRect());
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              QPointF(rightEdge ? box.right() - 6 : box.center().x(), box.center().y()).toPoint());
        };
        QTRY_VERIFY(rowOf(photoId) != nullptr && rowOf(fileId) != nullptr);
        QTRY_VERIFY(rowOf(photoId)->property("uploading").toBool());
        QVERIFY(rowOf(fileId)->property("uploading").toBool());
        QVERIFY(!rowOf(fileId)->property("cancelShown").toBool());
        QQuickItem* photoCancel = nullptr;
        QTRY_VERIFY((photoCancel = shown(rowOf(photoId), QStringLiteral("resendStatus"))) != nullptr);
        QVERIFY(photoCancel->property("text").toString().contains(QStringLiteral("42%")));
        pressAt(photoCancel, true);
        QTRY_COMPARE(cancelled, QStringList{photoId});
        QVERIFY(shown(rowOf(fileId), QStringLiteral("fileProgressBar")) != nullptr);
        QQuickItem* fileCancel = shown(rowOf(fileId), QStringLiteral("fileDownloadButton"));
        QVERIFY(fileCancel != nullptr);
        pressAt(fileCancel, false);
        QTRY_COMPARE(cancelled.size(), 2);
        client.files()->endUpload(fileId);
        QTRY_VERIFY(shown(rowOf(fileId), QStringLiteral("fileProgressBar")) == nullptr);

        QTemporaryDir pictures;
        QVERIFY(pictures.isValid());
        QImage picture(130, 130, QImage::Format_RGB32);
        picture.fill(Qt::darkGreen);
        QVERIFY(picture.save(pictures.filePath(QStringLiteral("sticker.png"))));
        const QString readySticker = QStringLiteral("99820");
        const QString brokenSticker = QStringLiteral("99821");
        items.clear();
        add(readySticker, QStringLiteral("sticker"), QString())
            .setMediaUrl(QUrl::fromLocalFile(pictures.filePath(QStringLiteral("sticker.png"))).toString());
        add(brokenSticker, QStringLiteral("sticker"), QString())
            .setMediaUrl(QUrl::fromLocalFile(pictures.filePath(QStringLiteral("missing.png"))).toString());
        items.first().ts = now + 3600000;
        items.last().ts = now + 7200000;
        client.messageModel()->mergeMessages(QStringLiteral("u-parts"), items);
        QTRY_VERIFY(rowOf(readySticker) != nullptr && rowOf(brokenSticker) != nullptr);
        QTRY_VERIFY(shown(rowOf(readySticker), QStringLiteral("messageSticker")) != nullptr);
        QTRY_VERIFY(shown(rowOf(brokenSticker), QStringLiteral("messageSticker")) != nullptr);
        const auto waits = [&](const QString& id) {
            const QList<QQuickItem*> parts = shown(rowOf(id), QStringLiteral("messageSticker"))->childItems();
            return std::any_of(parts.cbegin(), parts.cend(), [](const QQuickItem* part) {
                const QList<QQuickItem*> held = part->childItems();
                return std::any_of(held.cbegin(), held.cend(), [](const QQuickItem* item) { return item->objectName() == QLatin1String("stickerPlaceholder"); });
            });
        };
        QTRY_VERIFY(!waits(readySticker));
        QVERIFY(waits(brokenSticker));
    }

    void testGroupSenderNamesResolveAtDisplayTime() {
        ZaloClient client;
        client.setMyUidForTesting("u-gs-me");
        client.applyGroupInfoForTesting(QJsonObject{{"g-gs", QJsonObject{{"name", "Fixture Sender Group"}, {"totalMember", 3}}}});
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9951"}, {"cliMsgId", "9951"}, {"uidFrom", "u-gs-1"}, {"idTo", "g-gs"}, {"msgType", "webchat"},
            {"content", "fixture group hello"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, true, true);
        client.selectConversation("g-gs", "Fixture Sender Group", "");
        auto* m = client.messageModel();
        QCOMPARE(m->rowCount(), 1);
        QVERIFY(m->data(m->index(0), MessageModel::SenderNameRole).toString().isEmpty());
        QVERIFY(client.isUserLookupPendingForTesting("u-gs-1"));
        QSignalSpy changed(m, &QAbstractItemModel::dataChanged);
        client.setUserForTesting("u-gs-1", "Fixture Member", "https://example.com/a.png");
        QVERIFY(changed.count() >= 1);
        QCOMPARE(m->data(m->index(0), MessageModel::SenderNameRole).toString(), QString("Fixture Member"));
        QCOMPARE(m->data(m->index(0), MessageModel::SenderAvatarRole).toString(), QString("https://example.com/a.png"));
    }

    void testReceivedFolderIsNotAPlainFile() {
        ZaloClient client;
        client.setAppLanguage("en");
        const QString details = QString::fromUtf8(R"({"type":1,"cntImg":1,"total":4,"ver":2,"suffix":"[ZaloPC_Folder]"})");
        const auto parse = [&client](const QJsonObject& params, const QString& title) {
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "9971"}, {"uidFrom", "u-dir-1"}, {"idTo", "u-dir-me"}, {"msgType", "share.file"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{{"title", title}, {"href", "https://f9-zpcloud.zdn.vn/fixture/dir.zip"},
                                        {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}}, false);
        };
        const MessageItem folder = parse(QJsonObject{{"fileSize", "2048"}, {"fileExt", "zip"}, {"fType", 2}, {"fileCount", 4},
                                                     {"fdata", details}}, "Fixture trip.zip");
        QCOMPARE(folder.messageType(), QString("file"));
        QCOMPARE(folder.text, QString("Fixture trip.zip"));
        QCOMPARE(folder.fileSize(), 2048);
        QCOMPARE(folder.extra().value("folderFiles", -1).toInt(), 4);
        QCOMPARE(folder.extra().value("folderData").toString(), details);
        const MessageItem bare = parse(QJsonObject{{"fileExt", "zip"}, {"fType", 2}, {"fileCount", 3}}, "Fixture trip.zip");
        QCOMPARE(bare.extra().value("folderFiles", -1).toInt(), 3);
        QVERIFY(!bare.extra().contains("folderData"));
        const MessageItem plain = parse(QJsonObject{{"fileExt", "zip"}, {"fType", 1}, {"fileCount", 0}, {"fdata", "{}"}}, "Fixture trip.zip");
        QVERIFY(!plain.extra().contains("folderFiles"));

        Zalos::Core::Views::MessageExtraView view;
        view.setSource(folder.extra());
        QCOMPARE(view.folderFiles(), 4);
        view.setSource(plain.extra());
        QCOMPARE(view.folderFiles(), -1);
    }

    void testFolderMessageIsStillAFolderAfterReopening() {
        const QString owner = QStringLiteral("u-dir-owner");
        const QString peer = QStringLiteral("u-dir-peer");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        const auto file = [&peer](const char* id, int kind) {
            const QJsonObject params{{"fileSize", "2048"}, {"fileExt", "zip"}, {"fType", kind}, {"fileCount", 4}};
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "share.file"},
                               {"ts", QString::number(QDateTime::currentMSecsSinceEpoch() - 5000)},
                               {"content", QJsonObject{{"title", "Fixture trip.zip"}, {"href", "https://f9-zpcloud.zdn.vn/fixture/dir.zip"},
                                                       {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}};
        };
        const auto filesOf = [&peer](ZaloClient& client, const char* id) {
            return client.messageModel()->message(peer, QLatin1String(id)).extra().value(QStringLiteral("folderFiles"), -1).toInt();
        };
        {
            ZaloClient client;
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.setLoggedInForTesting(true);
            emit client.apiClient()->session()->messagesReceived(QJsonArray{file("9981", 2), file("9982", 1)}, false, false);
            client.selectConversation(peer, QString(), QString());
            QTRY_COMPARE(filesOf(client, "9981"), 4);
        }
        ZaloClient reopened;
        reopened.setMyUidForTesting(owner);
        QVERIFY(reopened.openOfflineCacheForTesting(owner));
        selectConversationSettled(reopened, peer, QStringLiteral("Fixture Peer"), QString());
        QTRY_VERIFY(!reopened.messageModel()->message(peer, QStringLiteral("9982")).id.isEmpty());
        QCOMPARE(filesOf(reopened, "9981"), 4);
        QCOMPARE(filesOf(reopened, "9982"), -1);
    }

    void testLocationMessageCard() {
        ZaloClient client;
        client.setAppLanguage("vi");
        auto parse = [&client](const QJsonObject& params, const QString& title) {
            QJsonObject content{{"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}};
            if (!title.isEmpty()) content.insert("title", title);
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "9961"}, {"uidFrom", "u-loc-1"}, {"idTo", "u-loc-me"}, {"msgType", "chat.location.new"},
                {"ts", "1700000000000"}, {"content", content}}, false);
        };
        const MessageItem a = parse(QJsonObject{{"latitude", "10.762622"}, {"longitude", "106.660172"},
                                                {"description", "Fixture street"}}, "Fixture place");
        QCOMPARE(a.messageType(), QString("location"));
        QCOMPARE(a.text, QString("Fixture place"));
        QCOMPARE(a.href(), QString("https://www.google.com/maps?q=10.762622,106.660172"));
        QCOMPARE(a.extra().value("desc").toString(), QString("Fixture street"));
        const MessageItem b = parse(QJsonObject{{"latitude", 21.0285}, {"longitude", 105.8542}}, "");
        QCOMPARE(b.text, QString::fromUtf8("Vị trí được chia sẻ"));
        QCOMPARE(b.extra().value("coords").toString(), QString("21.028500, 105.854200"));
        const MessageItem c = parse(QJsonObject{{"latitude", "abc"}}, "");
        QVERIFY(c.href().isEmpty());
        QVERIFY(ZaloClient::isReparsedOnLoad("chat.location.new"));
    }

    void testMapPreviewStopsLoadingWhenTilesFail() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        auto* tiles = new MapTileFixture;
        prepareEngine(engine);
        engine.addImageProvider(QStringLiteral("media"), tiles);
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    id: host
    width: 360; height: 280; visible: true
    property var place: ({ hasCoords: true, lat: 10.5, lng: 106.5 })
    MessageExtraView { id: placeView; source: host.place }
    ChatLocationCard { objectName: "card"; width: 320; extra: placeView; isLocation: true; text: "Fixture place" }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(!root.isNull(), qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        auto* busy = window->findChild<QQuickItem*>(QStringLiteral("mapBusyLoader"));
        auto* failed = window->findChild<QQuickItem*>(QStringLiteral("mapFailedText"));
        QVERIFY(busy != nullptr && failed != nullptr);
        QVERIFY(busy->property("active").toBool());

        QTRY_VERIFY(!busy->property("active").toBool());
        QVERIFY(tiles->requests > 0);
        QTRY_VERIFY(failed->isVisible());
        QVERIFY(!failed->property("text").toString().isEmpty());
        TestSupport::waitForUiSettled(window, 100);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_map_preview_failed.png"));

        tiles->online = true;
        client.retryFailedImages();
        QTRY_VERIFY(!busy->property("active").toBool() && !failed->isVisible());
        TestSupport::waitForUiSettled(window, 100);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_map_preview_loaded.png"));

        QVERIFY(root->setProperty("place", QVariantMap{{"hasCoords", true}, {"lat", 21.0}, {"lng", 105.8}}));
        QTest::qWait(200);
        QTRY_VERIFY(!busy->property("active").toBool() && !failed->isVisible());
        tiles->online = false;
        QVERIFY(root->setProperty("place", QVariantMap{{"hasCoords", true}, {"lat", 16.0}, {"lng", 108.2}}));
        QTRY_VERIFY(failed->isVisible() && !busy->property("active").toBool());
        QVERIFY(root->setProperty("place", QVariantMap{{"hasCoords", false}}));
        QTRY_VERIFY(!failed->isVisible());
        tiles->online = true;
        QVERIFY(root->setProperty("place", QVariantMap{{"hasCoords", true}, {"lat", 16.0}, {"lng", 108.2}}));
        QTest::qWait(200);
        QTRY_VERIFY(!busy->property("active").toBool() && !failed->isVisible());
    }

    void testBankNoteUnderIncomingMessage() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-bn"), QStringLiteral("Fixture Sender"), QString());
        const QString text = QStringLiteral("Bank\n19031234567890\nNGUYEN VAN MAU\nTECHCOMBANK");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto message = [now](const QString& id, const QString& body, int offset) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-bn"}, {"idTo", "u-me"}, {"msgType", "webchat"},
                               {"content", body}, {"ts", QString::number(now + offset)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{message(QStringLiteral("99810"), QStringLiteral("Fixture greeting"), 0),
                       message(QStringLiteral("99811"), text, 1)}, false, true);
        client.selectConversation(QStringLiteral("u-bn"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("qr", new Zalos::Core::Platform::QrImageProvider);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 800);
        const auto visibleItems = [window](const QString& name) {
            QList<QQuickItem*> found;
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name && item->isVisible()) found.append(item);
                queue.append(item->childItems());
            }
            return found;
        };
        QCOMPARE(visibleItems(QStringLiteral("messageRow")).size(), 2);
        const QList<QQuickItem*> notes = visibleItems(QStringLiteral("bankNoteText"));
        QCOMPARE(notes.size(), 1);
        QCOMPARE(notes.first()->property("text").toString(),
                 QStringLiteral("Techcombank · 19031234567890 · NGUYEN VAN MAU"));
        window->grabWindow().save(QStringLiteral("test_bank_note.png"));

        QMetaObject::invokeMethod(visibleItems(QStringLiteral("bankNoteCopy")).value(0), "clicked");
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("19031234567890"));

        QVERIFY(visibleItems(QStringLiteral("qrPopupDetail")).isEmpty());
        QMetaObject::invokeMethod(visibleItems(QStringLiteral("bankNoteQr")).value(0), "clicked");
        QTRY_COMPARE(visibleItems(QStringLiteral("qrPopupDetail")).size(), 1);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral("test_bank_note_qr.png"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(visibleItems(QStringLiteral("qrPopupDetail")).isEmpty());

        QMetaObject::invokeMethod(visibleItems(QStringLiteral("bankNoteSave")).value(0), "clicked");
        QVERIFY(client.ui()->property("showBankAccountsModal").toBool());
        QVERIFY(client.ui()->bankPrefillText().contains(QStringLiteral("19031234567890 NGUYEN VAN MAU")));
        client.ui()->closeBankAccounts();
    }

    void testBankCardShowsBinBesideNameAndLogoInsideQr() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        ConversationItem conv;
        conv.id = QStringLiteral("u-bank-ui");
        conv.name = QStringLiteral("Fixture Bank Peer");
        client.conversationModel()->setConversations({conv});
        client.selectConversation(QStringLiteral("u-bank-ui"), QStringLiteral("Fixture Bank Peer"), QString());

        Zalos::Core::Models::MessageItem card;
        card.id = QStringLiteral("99820");
        card.cliMsgId = QStringLiteral("99820");
        card.ts = QDateTime::currentMSecsSinceEpoch();
        card.isMine = false;
        card.setMessageType(MessageType::Bankcard);
        card.text = QStringLiteral("Vietcombank · 0123456789");
        card.setExtra({{"binBank", 970436},
                       {"bankName", QStringLiteral("Vietcombank")},
                       {"accountNumber", QStringLiteral("0123456789")},
                       {"accountHolder", QStringLiteral("NGUYEN VAN A")},
                       {"desc", QStringLiteral("NGUYEN VAN A")}});
        client.messageModel()->mergeMessages(QStringLiteral("u-bank-ui"), {card});

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        engine.addImageProvider("qr", new Zalos::Core::Platform::QrImageProvider);
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1040, 680);
        TestSupport::waitForUiSettled(window, 800);

        QQuickItem* nameItem = nullptr;
        QQuickItem* binItem = nullptr;
        QQuickItem* qrItem = nullptr;
        QTRY_VERIFY((nameItem = findVisible(window->contentItem(), QStringLiteral("bankCardName"))) != nullptr);
        QTRY_VERIFY((binItem = findVisible(window->contentItem(), QStringLiteral("bankCardBin"))) != nullptr);
        QTRY_VERIFY((qrItem = findVisible(window->contentItem(), QStringLiteral("bankCardQr"))) != nullptr);
        TestSupport::waitForUiSettled(window, 400);

        const qreal nameRight = nameItem->mapToScene(QPointF(nameItem->width(), 0)).x();
        const qreal binLeft = binItem->mapToScene(QPointF(0, 0)).x();
        const qreal binRight = binItem->mapToScene(QPointF(binItem->width(), 0)).x();
        const QQuickItem* nameRow = binItem->parentItem();
        QVERIFY(nameRow != nullptr);
        const qreal rowRight = nameRow->mapToScene(QPointF(nameRow->width(), 0)).x();
        const qreal nameCenterY = nameItem->mapToScene(QPointF(0, nameItem->height() / 2.0)).y();
        const qreal binCenterY = binItem->mapToScene(QPointF(0, binItem->height() / 2.0)).y();
        QVERIFY2(binLeft >= nameRight - 1.0,
                 qPrintable(QStringLiteral("nameRight=%1 binLeft=%2").arg(nameRight).arg(binLeft)));
        QVERIFY2(qAbs(rowRight - binRight) <= 2.0,
                 qPrintable(QStringLiteral("rowRight=%1 binRight=%2").arg(rowRight).arg(binRight)));
        QVERIFY2(qAbs(binCenterY - nameCenterY) <= 4.0,
                 qPrintable(QStringLiteral("nameY=%1 binY=%2").arg(nameCenterY).arg(binCenterY)));

        const QString qrUrl = qrItem->property("imageUrl").toString();
        QVERIFY(qrUrl.startsWith(QStringLiteral("image://qr/")));
        Zalos::Core::Platform::QrImageProvider provider;
        QSize qrSize;
        const QImage qrImage = provider.requestImage(qrUrl.mid(QStringLiteral("image://qr/").size()), &qrSize, QSize(300, 300));
        bool foundGreen = false;
        for (int y = 120; y <= 180 && !foundGreen; ++y) {
            for (int x = 100; x <= 200; ++x) {
                const QColor px = qrImage.pixelColor(x, y);
                if (px.green() > px.red() + 15) {
                    foundGreen = true;
                    break;
                }
            }
        }
        QVERIFY2(foundGreen, "Expected Vietcombank green logo pixels inside the centered QR badge");
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_bank_card.png"));

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          qrItem->mapToScene(QPointF(qrItem->width() / 2.0, qrItem->height() / 2.0)).toPoint());
        QTest::qWait(150);
        TestSupport::waitForUiSettled(window, 400);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_bank_card_qr_popup.png"));
        QTest::keyClick(window, Qt::Key_Escape);
    }

    void testMessageTranslationFlow() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatTranslationBlock|ZActionMenu|ChatMessageRow|bound component")));
        TestSupport::LoopbackApi api([](const auto&) {
            return QByteArray(R"({"sentences":[{"trans":"Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."}],"src":"en"})");
        });
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-tr"), QStringLiteral("Fixture Sender"), QString());
        auto* translator = client.translator();
        translator->setEndpointsForTesting(QUrl(api.baseUrl()), QUrl(api.baseUrl()));
        const QString text = QStringLiteral("The fixture meeting starts at nine tomorrow.");
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99710"}, {"cliMsgId", "99710"}, {"uidFrom", "u-tr"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", text}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        client.selectConversation(QStringLiteral("u-tr"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(client.messageModel()->rowCount(), 1);
        auto visibleItem = [window](const QString& name) -> QQuickItem* {
            const auto items = window->findChildren<QQuickItem*>(name);
            for (QQuickItem* item : items) if (item->isVisible()) return item;
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name && item->isVisible()) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        QQuickItem* row = visibleItem(QStringLiteral("messageRow"));
        QVERIFY(row != nullptr);
        const qreal plainHeight = row->height();
        auto openMenu = [&]() {
            QVariant info;
            QMetaObject::invokeMethod(row, "menuInfo", Q_RETURN_ARG(QVariant, info));
            QMetaObject::invokeMethod(row, "openMessageMenuRequested", Q_ARG(QQuickItem*, row), Q_ARG(QVariant, info),
                                      Q_ARG(double, 80.0), Q_ARG(double, 10.0));
            TestSupport::waitForUiSettled(window, 400);
        };

        openMenu();
        QQuickItem* menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QCOMPARE(menuRow->property("label").toString(), QStringLiteral("Dịch"));
        window->grabWindow().save(QStringLiteral("test_translate_menu.png"));
        QMetaObject::invokeMethod(menuRow, "trigger");
        TestSupport::waitForUiSettled(window, 400);
        auto* dialog = window->findChild<QObject*>(QStringLiteral("translateConsentDialog"));
        QVERIFY(dialog != nullptr);
        QVERIFY(dialog->property("opened").toBool());
        QCOMPARE(api.total(), 0);
        window->grabWindow().save(QStringLiteral("test_translate_consent.png"));
        QMetaObject::invokeMethod(dialog, "reject");
        QCOMPARE(translator->mode(), QStringLiteral("ask"));
        TestSupport::waitForUiSettled(window, 400);

        openMenu();
        menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QMetaObject::invokeMethod(menuRow, "trigger");
        dialog = window->findChild<QObject*>(QStringLiteral("translateConsentDialog"));
        QVERIFY(dialog != nullptr);
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99710")), QStringLiteral("done"));
        QCOMPARE(api.total(), 1);
        TestSupport::waitForUiSettled(window, 600);
        QQuickItem* translated = visibleItem(QStringLiteral("translationText"));
        QVERIFY(translated != nullptr);
        QCOMPARE(translated->property("text").toString(), QStringLiteral("Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."));
        QCOMPARE(visibleItem(QStringLiteral("translationNote"))->property("text").toString(),
                 QStringLiteral("Dịch từ tiếng Anh · Google"));
        QVERIFY(row->height() > plainHeight);
        window->grabWindow().save(QStringLiteral("test_translate_done.png"));

        openMenu();
        menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QCOMPARE(menuRow->property("label").toString(), QStringLiteral("Ẩn bản dịch"));
        QMetaObject::invokeMethod(menuRow, "trigger");
        QVERIFY(translator->stateOf(QStringLiteral("99710")).isEmpty());
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(visibleItem(QStringLiteral("translationText")) == nullptr);
        QCOMPARE(row->height(), plainHeight);

        translator->setEndpointsForTesting(QUrl(QStringLiteral("http://127.0.0.1:1")), QUrl(QStringLiteral("http://127.0.0.1:1")));
        translator->translate(QStringLiteral("99710"), text);
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99710")), QStringLiteral("offline"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(visibleItem(QStringLiteral("translationRetry")) != nullptr);
        QVERIFY(visibleItem(QStringLiteral("translationOpenWeb")) != nullptr);
        window->grabWindow().save(QStringLiteral("test_translate_error.png"));

        translator->setEnabled(false);
        openMenu();
        QVERIFY(visibleItem(QStringLiteral("translationNote")) == nullptr);
        QVERIFY(visibleItem(QStringLiteral("menuTranslateRow")) == nullptr);
        QVERIFY(visibleItem(QStringLiteral("menuReplyRow")) != nullptr);
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
    }

    void testMessageTranslationCoversPhotoCaption() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatTranslationBlock|ZActionMenu|ChatMessageRow|bound component")));
        TestSupport::LoopbackApi api([](const auto&) {
            return QByteArray(R"({"sentences":[{"trans":"Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."}],"src":"en"})");
        });
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-cap"), QStringLiteral("Fixture Sender"), QString());
        auto* translator = client.translator();
        translator->setEndpointsForTesting(QUrl(api.baseUrl()), QUrl(api.baseUrl()));
        const QString caption = QStringLiteral("The fixture meeting starts at nine tomorrow.");
        const QString photo = api.baseUrl() + QStringLiteral("/fixture-photo.png");
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99720"}, {"cliMsgId", "99720"}, {"uidFrom", "u-cap"}, {"idTo", "u-me"}, {"msgType", "chat.photo"},
            {"content", QJsonObject{{"thumb", photo}, {"href", photo}, {"title", caption}}},
            {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        client.selectConversation(QStringLiteral("u-cap"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);
        auto visibleItem = [window](const QString& name) -> QQuickItem* {
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name && item->isVisible()) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        QQuickItem* row = visibleItem(QStringLiteral("messageRow"));
        QVERIFY(row != nullptr);
        QVariant info;
        QMetaObject::invokeMethod(row, "menuInfo", Q_RETURN_ARG(QVariant, info));
        QCOMPARE(info.toMap().value(QStringLiteral("messageType")).toString(), QStringLiteral("image"));
        QMetaObject::invokeMethod(row, "openMessageMenuRequested", Q_ARG(QQuickItem*, row), Q_ARG(QVariant, info),
                                  Q_ARG(double, 80.0), Q_ARG(double, 10.0));
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* menuRow = visibleItem(QStringLiteral("menuTranslateRow"));
        QVERIFY(menuRow != nullptr);
        QMetaObject::invokeMethod(menuRow, "trigger");
        TestSupport::waitForUiSettled(window, 400);
        auto* dialog = window->findChild<QObject*>(QStringLiteral("translateConsentDialog"));
        QVERIFY(dialog != nullptr);
        QMetaObject::invokeMethod(dialog, "accept");
        QTRY_COMPARE(translator->stateOf(QStringLiteral("99720")), QStringLiteral("done"));
        TestSupport::waitForUiSettled(window, 600);
        QQuickItem* translated = visibleItem(QStringLiteral("translationText"));
        QVERIFY(translated != nullptr);
        QCOMPARE(translated->property("text").toString(), QStringLiteral("Cuộc họp mẫu bắt đầu lúc chín giờ ngày mai."));
        Zalos::Core::AppSettings::removeKey(QStringLiteral("settings/messageTranslation"));
    }

    void testVoiceTranscriptIsOfferedOnlyWhenPossible() {
        VoiceTranscriptFixture fx;
        auto* voices = fx.voices();
        QSignalSpy availability(voices, &Zalos::Core::Network::VoiceTranscriber::availableChanged);
        fx.accept("r-1");
        fx.login(false);
        QVERIFY(!voices->available());
        fx.press("v-1");
        QCOMPARE(fx.state("v-1"), QStringLiteral("unavailable"));
        QCOMPARE(fx.sentParams.size(), 0);
        voices->hide(QStringLiteral("v-1"));
        QVERIFY(fx.state("v-1").isEmpty());

        fx.login(true);
        QVERIFY(voices->available());
        QCOMPARE(availability.count(), 1);
        QVERIFY(voices->acceptsUrl(VoiceTranscriptFixture::voiceUrl));
        QVERIFY(voices->acceptsUrl(QStringLiteral("https://voice.example.invalid/fixture")));
        for (const char* url : {"", "file:///tmp/fixture.aac", "https://voice.example.invalid/fixture.amr",
                                "https://voice.example.invalid/fixture.mp3?x=1",
                                "https://voice.example.invalid/fixture.aac?e2esession=1"}) {
            QVERIFY2(!voices->acceptsUrl(QString::fromLatin1(url)), url);
            voices->transcribe(QStringLiteral("v-2"), QString::fromLatin1(url));
            QVERIFY2(fx.state("v-2").isEmpty(), url);
        }
        voices->transcribe(QString(), VoiceTranscriptFixture::voiceUrl);
        QCOMPARE(fx.sentParams.size(), 0);
        QCOMPARE(fx.api.count(VoiceTranscriptFixture::path), 0);
    }

    void testVoiceTranscriptMatchesResultByRequest() {
        VoiceTranscriptFixture fx;
        auto* voices = fx.voices();
        fx.login(true);
        fx.receiveVoice("99751", "u-voice");
        QCOMPARE(fx.sentParams.size(), 0);

        fx.press("v-1");
        fx.press("v-1");
        QCOMPARE(fx.state("v-1"), QStringLiteral("loading"));
        QCOMPARE(fx.sentPaths, QStringList{VoiceTranscriptFixture::path});
        QCOMPARE(fx.sentParams.constFirst(), (QJsonObject{{"url", VoiceTranscriptFixture::voiceUrl}}));
        QTRY_COMPARE(fx.api.held(), 1);
        fx.finish(voiceResult("r-1", QStringLiteral("Fixture early text")));
        fx.finish(voiceResult("r-other", QStringLiteral("Fixture foreign text")));
        QCOMPARE(fx.state("v-1"), QStringLiteral("loading"));
        QCOMPARE(voices->earlyResultCountForTesting(), 2);
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-1"}}));
        QTRY_COMPARE(fx.state("v-1"), QStringLiteral("done"));
        QCOMPARE(voices->textOf(QStringLiteral("v-1")), QStringLiteral("Fixture early text"));
        QVERIFY(!voices->isPartial(QStringLiteral("v-1")));
        QCOMPARE(voices->earlyResultCountForTesting(), 0);

        fx.press("v-2");
        QTRY_COMPARE(fx.api.held(), 1);
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-2"}}));
        QTest::qWait(100);
        QCOMPARE(fx.state("v-2"), QStringLiteral("loading"));
        fx.finish(voiceResult("r-unknown", QStringLiteral("Fixture foreign text")));
        fx.finish(QJsonObject{{"text", "Fixture text"}, {"err", 0}, {"url", VoiceTranscriptFixture::voiceUrl}});
        fx.finish(QJsonObject{{"req_id", "r-2"}, {"text", "Fixture text"}});
        fx.session()->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "voice2text"}, {"act", "other"}, {"data", voiceResult("r-2", QStringLiteral("Fixture text"))}}}}});
        QCOMPARE(fx.state("v-2"), QStringLiteral("loading"));
        QCOMPARE(voices->earlyResultCountForTesting(), 0);
        fx.finish(voiceResult("r-2", QStringLiteral("  Fixture first part \n"), 0, 1));
        QCOMPARE(fx.state("v-2"), QStringLiteral("done"));
        QCOMPARE(voices->textOf(QStringLiteral("v-2")), QStringLiteral("Fixture first part"));
        QVERIFY(voices->isPartial(QStringLiteral("v-2")));
        fx.finish(voiceResult("r-2", QStringLiteral("Fixture late text")));
        QCOMPARE(voices->textOf(QStringLiteral("v-2")), QStringLiteral("Fixture first part"));
        QCOMPARE(voices->textOf(QStringLiteral("v-1")), QStringLiteral("Fixture early text"));

        voices->hide(QStringLiteral("v-1"));
        QVERIFY(fx.state("v-1").isEmpty());
        fx.press("v-1");
        QCOMPARE(fx.state("v-1"), QStringLiteral("done"));
        QCOMPARE(fx.sentParams.size(), 2);
    }

    void testVoiceTranscriptFailuresAndRetry() {
        VoiceTranscriptFixture fx;
        auto* voices = fx.voices();
        fx.login(true);

        const auto convert = [&fx](const char* msgId, const char* requestId, const QJsonObject& result) {
            fx.accept(requestId);
            fx.press(msgId);
            fx.finish(result);
            QTRY_VERIFY(fx.state(msgId) != QStringLiteral("loading"));
        };
        convert("v-empty", "r-1", voiceResult("r-1", QStringLiteral(" ")));
        QCOMPARE(fx.state("v-empty"), QStringLiteral("empty"));
        QVERIFY(voices->textOf(QStringLiteral("v-empty")).isEmpty());
        convert("v-missing", "r-2", voiceResult("r-2", QString(), 212));
        QCOMPARE(fx.state("v-missing"), QStringLiteral("missing"));
        convert("v-failed", "r-3", voiceResult("r-3", QStringLiteral("Fixture text"), 810));
        QCOMPARE(fx.state("v-failed"), QStringLiteral("failed"));
        QVERIFY(voices->textOf(QStringLiteral("v-failed")).isEmpty());
        convert("v-failed", "r-4", voiceResult("r-4", QStringLiteral("Fixture text")));
        QCOMPARE(fx.state("v-failed"), QStringLiteral("done"));
        QCOMPARE(fx.sentParams.size(), 4);

        fx.reply = TestSupport::jsonEnvelope(221);
        fx.press("v-limited");
        QTRY_COMPARE(fx.state("v-limited"), QStringLiteral("limited"));
        fx.reply = TestSupport::jsonEnvelope(114);
        fx.press("v-refused");
        QTRY_COMPARE(fx.state("v-refused"), QStringLiteral("failed"));
        QVERIFY(!voices->errorOf(QStringLiteral("v-refused")).isEmpty());
        fx.reply = TestSupport::jsonEnvelope(0, QJsonObject{});
        fx.press("v-no-id");
        QTRY_COMPARE(fx.state("v-no-id"), QStringLiteral("failed"));
        QVERIFY(voices->errorOf(QStringLiteral("v-no-id")).isEmpty());
    }

    void testVoiceTranscriptTimeoutCancelRecallAndLogout() {
        VoiceTranscriptFixture fx;
        auto* voices = fx.voices();
        fx.login(true);
        fx.receiveVoice("99750", "u-voice");
        fx.client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Sender"), QString());
        QTRY_COMPARE(fx.client.messageModel()->rowCount(), 1);

        voices->setTimeoutsForTesting(60000, 100);
        fx.accept("r-1");
        fx.press("v-1");
        QTRY_COMPARE(fx.state("v-1"), QStringLiteral("timeout"));
        fx.finish(voiceResult("r-1", QStringLiteral("Fixture late text")));
        QCOMPARE(fx.state("v-1"), QStringLiteral("timeout"));

        voices->setTimeoutsForTesting(100, 60000);
        fx.reply = QByteArray();
        fx.press("v-1");
        QCOMPARE(fx.state("v-1"), QStringLiteral("loading"));
        QTRY_COMPARE(fx.api.held(), 1);
        QTRY_COMPARE(fx.state("v-1"), QStringLiteral("timeout"));
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-2"}}));
        QTest::qWait(100);
        fx.finish(voiceResult("r-2", QStringLiteral("Fixture late text")));
        QCOMPARE(fx.state("v-1"), QStringLiteral("timeout"));

        voices->setTimeoutsForTesting(60000, 60000);
        fx.press("v-1");
        QTRY_COMPARE(fx.api.held(), 1);
        fx.finish(voiceResult("r-3", QStringLiteral("Fixture text")));
        QCOMPARE(voices->earlyResultCountForTesting(), 1);
        voices->hide(QStringLiteral("v-1"));
        QVERIFY(fx.state("v-1").isEmpty());
        QCOMPARE(voices->earlyResultCountForTesting(), 0);
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-3"}}));
        QTest::qWait(100);
        QVERIFY(fx.state("v-1").isEmpty());

        fx.press("99750");
        QTRY_COMPARE(fx.api.held(), 1);
        fx.finish(voiceResult("r-4", QStringLiteral("Fixture recalled text")));
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-4"}}));
        QTRY_COMPARE(fx.state("99750"), QStringLiteral("done"));
        fx.client.messageModel()->markRecalled(QStringLiteral("u-voice"), QStringLiteral("99750"), QStringLiteral("Fixture recalled"));
        QVERIFY(fx.state("99750").isEmpty());
        QVERIFY(voices->textOf(QStringLiteral("99750")).isEmpty());

        fx.press("v-kept");
        QTRY_COMPARE(fx.api.held(), 1);
        fx.finish(voiceResult("r-5", QStringLiteral("Fixture kept text")));
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-5"}}));
        QTRY_COMPARE(fx.state("v-kept"), QStringLiteral("done"));
        fx.press("v-pending");
        QTRY_COMPARE(fx.api.held(), 1);
        fx.client.logout();
        QVERIFY(fx.state("v-kept").isEmpty());
        QVERIFY(voices->textOf(QStringLiteral("v-kept")).isEmpty());
        QVERIFY(fx.state("v-pending").isEmpty());
        fx.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"req_id", "r-6"}}));
        QTest::qWait(100);
        fx.finish(voiceResult("r-6", QStringLiteral("Fixture late text")));
        QVERIFY(fx.state("v-pending").isEmpty());
        QCOMPARE(voices->earlyResultCountForTesting(), 0);
    }

    void testVoiceTranscriptCardStates() {
        QTest::failOnWarning(QRegularExpression(
            QStringLiteral("ChatTranscriptBlock|ChatVoiceCard|ZActionMenu|ChatMessageRow|bound component")));
        VoiceTranscriptFixture fx;
        auto* voices = fx.voices();
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        fx.login(false);
        fx.client.setUserForTesting(QStringLiteral("u-voice"), QStringLiteral("Fixture Sender"), QString());
        fx.receiveVoice("99730", "u-voice");
        fx.client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(fx.client.messageModel()->rowCount(), 1);
        const auto shown = [window](const char* name) { return findVisible(window->contentItem(), QString::fromLatin1(name)); };
        const auto label = [&shown](const char* name) {
            QQuickItem* item = shown(name);
            return item ? item->property("text").toString() : QString();
        };
        QQuickItem* row = shown("messageRow");
        QVERIFY(row != nullptr);
        const auto openMenu = [&]() {
            QVariant info;
            QMetaObject::invokeMethod(row, "menuInfo", Q_RETURN_ARG(QVariant, info));
            QMetaObject::invokeMethod(row, "openMessageMenuRequested", Q_ARG(QQuickItem*, row), Q_ARG(QVariant, info),
                                      Q_ARG(double, 80.0), Q_ARG(double, 10.0));
            TestSupport::waitForUiSettled(window, 400);
        };
        const auto chooseMenuRow = [&](const QString& expectedLabel) {
            openMenu();
            QQuickItem* menuRow = shown("menuTranscribeRow");
            QVERIFY(menuRow != nullptr);
            QCOMPARE(menuRow->property("label").toString(), expectedLabel);
            QMetaObject::invokeMethod(menuRow, "trigger");
            TestSupport::waitForUiSettled(window, 400);
        };

        QVERIFY(shown("voiceTranscribeButton") == nullptr);
        openMenu();
        QVERIFY(shown("menuReplyRow") != nullptr);
        QVERIFY(shown("menuTranscribeRow") == nullptr);
        QTest::keyClick(window, Qt::Key_Escape);
        TestSupport::waitForUiSettled(window, 400);

        fx.login(true);
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* button = shown("voiceTranscribeButton");
        QVERIFY(button != nullptr);
        QQuickItem* card = button->parentItem();
        QVERIFY(card != nullptr);
        QVERIFY(card->implicitWidth() <= card->property("maxWidth").toReal());
        QVERIFY(shown("transcriptNote") == nullptr);
        QCOMPARE(fx.sentParams.size(), 0);
        const qreal plainHeight = row->height();

        QMetaObject::invokeMethod(button, "click");
        QTRY_COMPARE(fx.api.held(), 1);
        TestSupport::waitForUiSettled(window, 400);
        QCOMPARE(fx.sentParams.size(), 1);
        QCOMPARE(label("transcriptNote"), QStringLiteral("Đang chuyển thành văn bản…"));
        QVERIFY(shown("transcriptText") == nullptr);
        QVERIFY(shown("transcriptRetry") == nullptr);
        QCOMPARE(label("transcriptHide"), QStringLiteral("Hủy"));
        QVERIFY(row->height() > plainHeight);

        fx.api.answerHeld(TestSupport::jsonEnvelope(810));
        QTRY_COMPARE(fx.state("99730"), QStringLiteral("failed"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(label("transcriptNote").startsWith(QStringLiteral("Không thể chuyển tin nhắn thoại thành văn bản")));
        QQuickItem* retry = shown("transcriptRetry");
        QVERIFY(retry != nullptr);

        fx.accept("r-1");
        QMetaObject::invokeMethod(retry, "clicked");
        const QString text = QStringLiteral("Nội dung mẫu <b>dài</b> để kiểm tra xuống dòng trong khung tin nhắn thoại. ").repeated(6).trimmed();
        fx.finish(voiceResult("r-1", text, 0, 1));
        QTRY_COMPARE(fx.state("99730"), QStringLiteral("done"));
        TestSupport::waitForUiSettled(window, 600);
        QCOMPARE(fx.sentParams.size(), 2);
        QCOMPARE(label("transcriptText"), text);
        QCOMPARE(label("transcriptNote"), QStringLiteral("Zalo chỉ trả về một phần nội dung"));
        QVERIFY(shown("transcriptRetry") == nullptr);
        for (const int width : {1100, 760, 480}) {
            window->resize(width, 700);
            TestSupport::waitForUiSettled(window, 800);
            const QByteArray scene = QByteArray::number(width);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/voice_transcript_%1.png").arg(width));
            QQuickItem* block = shown("transcriptBlock");
            QQuickItem* body = shown("transcriptText");
            QVERIFY2(block != nullptr && body != nullptr, scene.constData());
            QVERIFY2(body->width() <= block->property("maxWidth").toReal() + 0.5, scene.constData());
            if (QQuickItem* resized = shown("voiceTranscribeButton")) {
                QQuickItem* resizedCard = resized->parentItem();
                QVERIFY2(resizedCard->implicitWidth() <= resizedCard->property("maxWidth").toReal(), scene.constData());
            }
        }
        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 800);
        row = shown("messageRow");
        QVERIFY(row != nullptr);
        QQuickItem* copy = shown("transcriptCopy");
        QVERIFY(copy != nullptr);
        QMetaObject::invokeMethod(copy, "clicked");
        QCOMPARE(QGuiApplication::clipboard()->text(), text);

        chooseMenuRow(QStringLiteral("Ẩn văn bản"));
        QVERIFY(shown("transcriptText") == nullptr);
        QCOMPARE(row->height(), plainHeight);
        chooseMenuRow(QStringLiteral("Chuyển thành văn bản"));
        QCOMPARE(label("transcriptText"), text);
        QCOMPARE(fx.sentParams.size(), 2);

        fx.client.messageModel()->markRecalled(QStringLiteral("u-voice"), QStringLiteral("99730"), QStringLiteral("Fixture recalled"));
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(shown("transcriptText") == nullptr);
        QVERIFY(shown("voiceTranscribeButton") == nullptr);
        QVERIFY(voices->textOf(QStringLiteral("99730")).isEmpty());
    }

    void testVoiceTranscriptNoSpeechNote() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatTranscriptBlock|ChatVoiceCard|ChatMessageRow|bound component")));
        VoiceTranscriptFixture fx;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        fx.login(true);
        fx.client.setUserForTesting(QStringLiteral("u-voice"), QStringLiteral("Fixture Sender"), QString());
        fx.receiveVoice("99740", "u-voice");
        fx.client.selectConversation(QStringLiteral("u-voice"), QStringLiteral("Fixture Sender"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);

        fx.accept("r-1");
        fx.press("99740");
        fx.finish(voiceResult("r-1", QString()));
        QTRY_COMPARE(fx.state("99740"), QStringLiteral("empty"));
        TestSupport::waitForUiSettled(window, 400);
        QQuickItem* note = findVisible(window->contentItem(), QStringLiteral("transcriptNote"));
        QVERIFY(note != nullptr);
        QCOMPARE(note->property("text").toString(), QStringLiteral("Không nhận ra lời nói trong tin nhắn thoại này"));
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("transcriptText")) == nullptr);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("transcriptRetry")) == nullptr);
        QQuickItem* hide = findVisible(window->contentItem(), QStringLiteral("transcriptHide"));
        QVERIFY(hide != nullptr);
        QMetaObject::invokeMethod(hide, "clicked");
        TestSupport::waitForUiSettled(window, 400);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("transcriptNote")) == nullptr);
    }

    void testPollMessageRendersInChat() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatPollBlock|PollVoteDialog|ZPollOptionRow|bound component")));
        const QJsonObject detail{{"poll_id", 8801}, {"question", "Fixture poll question"}, {"creator", "u-voter"}, {"num_vote", 1},
                                 {"options", QJsonArray{
                                     QJsonObject{{"option_id", 1}, {"content", "Option A"}, {"votes", 1}, {"voted", false}, {"voters", QJsonArray{"u-voter"}}},
                                     QJsonObject{{"option_id", 2}, {"content", "Option B"}, {"votes", 0}, {"voted", false}, {"voters", QJsonArray{}}}}}};
        TestSupport::LoopbackApi api([detail](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/poll/detail"))) return TestSupport::jsonEnvelope(0, detail);
            return TestSupport::jsonEnvelope(0, QJsonArray{});
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-poll-ui"), QStringLiteral("Fixture Poll Group"), QString());
        client.setUserForTesting(QStringLiteral("u-voter"), QStringLiteral("Fixture Voter"), QString());
        auto* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        const QJsonObject params{{"pollId", 8801}, {"question", "Fixture poll question"},
                                 {"msg", QJsonObject{{"vi", QString::fromUtf8("%1$s tham gia cuộc bình chọn %2$s")},
                                                     {"en", "%1$s voted in the poll %2$s"}}}};
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 60000;
        QJsonArray msgs;
        for (int i = 0; i < 2; ++i) {
            const QString id = QString::number(88010 + i);
            msgs.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-voter"}, {"idTo", "g-poll-ui"},
                                    {"msgType", "group.poll"}, {"ts", QString::number(base + i * 1000)},
                                    {"content", QJsonObject{{"action", i == 0 ? "create" : "vote"},
                                                            {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}});
        }
        emit session->messagesReceived(msgs, true, true);
        client.selectConversation(QStringLiteral("g-poll-ui"), QStringLiteral("Fixture Poll Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(client.messageModel()->rowCount(), 2);
        QList<QQuickItem*> options;
        QTRY_COMPARE_WITH_TIMEOUT(([&]() {
            options.clear();
            findVisual(window->contentItem(), QStringLiteral("pollCardOption"), options);
            return options.size();
        }()), 2, 3000);
        TestSupport::waitForUiSettled(window, 300);
        QCOMPARE(options.at(0)->property("text").toString(), QStringLiteral("Option A"));
        QCOMPARE(options.at(0)->height(), qreal(Zalos::Core::Paint::ScenePaint::dp(36)));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          options.at(1)->mapToScene(QPointF(options.at(1)->width() / 2.0, options.at(1)->height() / 2.0)).toPoint());
        QTRY_VERIFY(options.at(1)->property("checked").toBool());
        QVERIFY(!options.at(0)->property("checked").toBool());
        QCOMPARE(client.polls()->dialogId(), 0);
        window->grabWindow().save(QStringLiteral("test_poll_chat.png"));
        client.polls()->openDialog(8801, QStringLiteral("g-poll-ui"));
        TestSupport::waitForUiSettled(window, 300);
        client.polls()->closeDialog();
        QTest::qWait(100);
    }

    void testPollViewAndMessages() {
        using ZC = Zalos::Core::Network::ZaloClient;
        auto person = [](const QString& uid) { return qMakePair(QStringLiteral("Fixture ") + uid, QString()); };
        const QJsonObject detail{
            {"poll_id", 501}, {"question", "Fixture question"}, {"creator", "u-creator"}, {"joined", false},
            {"closed", false}, {"allow_multi_choices", true}, {"allow_add_new_option", true},
            {"is_anonymous", false}, {"is_hide_vote_preview", false}, {"expired_time", 0}, {"num_vote", 0},
            {"options", QJsonArray{
                QJsonObject{{"option_id", 1}, {"content", "A"}, {"votes", 3}, {"voted", false},
                            {"voters", QJsonArray{"u1", "u2", "u3"}}},
                QJsonObject{{"option_id", 2}, {"content", "B"}, {"votes", 1}, {"voted", false},
                            {"voters", QJsonArray{"u1"}}}}}};
        QVariantMap v = PollBoard::buildView(detail, "u-me", false, 1000, person);
        QCOMPARE(v.value("total_votes").toInt(), 4);
        QCOMPARE(v.value("voter_count").toInt(), 3);
        QCOMPARE(v.value("action").toString(), QStringLiteral("vote"));
        QVERIFY(v.value("can_vote").toBool());
        QVERIFY(v.value("can_add_option").toBool());
        QVERIFY(v.value("can_view_voters").toBool());
        QVERIFY(!v.value("can_manage").toBool());
        const QVariantMap a = v.value("options").toList().at(0).toMap();
        QCOMPARE(a.value("percent").toInt(), 75);
        QCOMPARE(a.value("voters").toList().size(), 3);
        QCOMPARE(a.value("preview").toList().size(), 2);
        QCOMPARE(a.value("voters").toList().at(0).toMap().value("name").toString(), QStringLiteral("Fixture u1"));

        QJsonObject joined = detail;
        joined["joined"] = true;
        QCOMPARE(PollBoard::buildView(joined, "u-me", false, 1000, person).value("action").toString(), QStringLiteral("change"));
        joined["is_hide_vote_preview"] = true;
        v = PollBoard::buildView(joined, "u-me", true, 1000, person);
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("after_vote"));
        QVERIFY(!v.value("can_vote").toBool());
        QVERIFY(v.value("can_manage").toBool());

        QJsonObject hidden = detail;
        hidden["is_hide_vote_preview"] = true;
        v = PollBoard::buildView(hidden, "u-me", false, 1000, person);
        QVERIFY(v.value("hide_results").toBool());
        QVERIFY(!v.value("can_view_voters").toBool());
        QVERIFY(v.value("can_vote").toBool());

        QJsonObject anonymous = detail;
        anonymous["is_anonymous"] = true;
        QVERIFY(!PollBoard::buildView(anonymous, "u-me", false, 1000, person).value("can_view_voters").toBool());

        QJsonObject expired = detail;
        expired["expired_time"] = 999;
        v = PollBoard::buildView(expired, "u-me", false, 1000, person);
        QVERIFY(v.value("expired").toBool());
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("expired"));
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QJsonObject closed = detail;
        closed["closed"] = true;
        QCOMPARE(PollBoard::buildView(closed, "u-me", false, 1000, person).value("lock_reason").toString(), QStringLiteral("closed"));

        QCOMPARE(PollBoard::draftCode("", {"A", "B"}), QStringLiteral("question"));
        QCOMPARE(PollBoard::draftCode(QString(201, 'q'), {"A", "B"}), QStringLiteral("question_length"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", ""}), QStringLiteral("min_options"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", " a "}), QStringLiteral("duplicate"));
        QCOMPARE(PollBoard::draftCode("Q", {"A", QString(121, 'x')}), QStringLiteral("option_length"));
        QStringList many;
        for (int i = 0; i < 31; ++i) many << QString::number(i);
        QCOMPARE(PollBoard::draftCode("Q", many), QStringLiteral("max_options"));
        QVERIFY(PollBoard::draftCode("Q", {"A", "B"}).isEmpty());
        QCOMPARE(PollBoard::templateText(QStringLiteral("%1$s tham gia cuộc bình chọn %2$s")),
                 QStringLiteral("tham gia cuộc bình chọn"));

        ZC client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto pollMsg = [](const char* id, const char* action, const QJsonObject& params) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-voter"}, {"idTo", "g-poll"},
                               {"msgType", "group.poll"}, {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())},
                               {"content", QJsonObject{{"action", action},
                                                       {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}};
        };
        const QJsonObject createParams{{"pollId", 77}, {"question", "Fixture Q"}};
        const QJsonObject voteParams{{"pollId", 77}, {"question", "Fixture Q"}, {"isAnonymous", true},
                                     {"msg", QJsonObject{{"vi", QString::fromUtf8("Có thành viên tham gia cuộc bình chọn %2$s")},
                                                         {"en", "A member voted in the poll %2$s"}}}};
        const auto created = client.toMessageItemForTesting(pollMsg("9001", "create", createParams), true);
        QCOMPARE(created.messageType(), QStringLiteral("poll"));
        QCOMPARE(created.pollData().value("poll_id").toLongLong(), 77LL);
        QVERIFY(!created.extra().contains("pollEvent"));
        QCOMPARE(created.extra().value("pollTextVi").toString(), QString::fromUtf8("tạo cuộc bình chọn mới"));
        const auto voted = client.toMessageItemForTesting(pollMsg("9002", "vote", voteParams), true);
        QCOMPARE(voted.messageType(), QStringLiteral("poll"));
        QCOMPARE(voted.extra().value("pollEvent").toString(), QStringLiteral("vote"));
        QVERIFY(voted.extra().value("pollAnonActor").toBool());
        QCOMPARE(voted.extra().value("pollTextVi").toString(), QString::fromUtf8("tham gia cuộc bình chọn"));
        QCOMPARE(voted.extra().value("pollTextEn").toString(), QStringLiteral("voted in the poll"));

        MessageModel model;
        model.mergeMessages("g-poll", {created});
        QVERIFY(model.threadOf("g-poll").at(0).pollCard);
        model.mergeMessages("g-poll", {voted});
        QVERIFY(!model.threadOf("g-poll").at(0).pollCard);
        QVERIFY(model.threadOf("g-poll").at(1).pollCard);
    }

    void testMessageStreamFeatures() {
        MessageModel model;
        MessageItem mine;
        mine.id = "stream-1"; mine.cliMsgId = "cli-stream-1"; mine.senderId = "u-me";
        mine.text = "Thử nghiệm tin nhắn hệ thống tiếng Việt"; mine.isMine = true; mine.ts = 100;
        MessageItem partner;
        partner.id = "stream-2"; partner.cliMsgId = "cli-stream-2"; partner.senderId = "u-partner";
        partner.text = "Tin nhắn phản hồi từ đối tác"; partner.ts = 200;
        MessageItem att;
        att.id = "stream-3"; att.cliMsgId = "cli-stream-3"; att.senderId = "u-me"; att.setMessageType(MessageType::Image);
        att.text = "bang_gia_gpu.png"; att.setMediaUrl("https://cdn.example.com/gpu.png"); att.isMine = true; att.ts = 300;
        model.loadConversation("stream-conv");
        model.mergeMessages("stream-conv", {mine, partner, att});
        QCOMPARE(model.rowCount(), 3);

        QModelIndex idxText = model.index(0);
        QCOMPARE(model.data(idxText, MessageModel::TextRole).toString(), "Thử nghiệm tin nhắn hệ thống tiếng Việt");
        QCOMPARE(model.data(idxText, MessageModel::IsMineRole).toBool(), true);

        QModelIndex idxContact = model.index(1);
        QCOMPARE(model.data(idxContact, MessageModel::IsMineRole).toBool(), false);

        QModelIndex idxAtt = model.index(2);
        QCOMPARE(model.data(idxAtt, MessageModel::MessageTypeRole).toString(), "image");
        QCOMPARE(model.data(idxAtt, MessageModel::TextRole).toString(), "bang_gia_gpu.png");
        QCOMPARE(model.data(idxAtt, MessageModel::MediaUrlRole).toString(), "https://cdn.example.com/gpu.png");
    }

    void testRealMessageInteraction() {
        ZaloClient client;
        client.selectConversation("vp-8t10", "Võ Thị Sáu", "");
        QCOMPARE(client.currentConversationId(), QString("vp-8t10"));

        MessageModel* msgModel = client.messageModel();
        int initialCount = msgModel->rowCount();

        client.sendMessage("Xin chào bạn!");
        QCOMPARE(msgModel->rowCount(), initialCount + 1);

        QModelIndex lastIdx = msgModel->index(msgModel->rowCount() - 1);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::TextRole).toString(), QString("Xin chào bạn!"));
        QCOMPARE(msgModel->data(lastIdx, MessageModel::IsMineRole).toBool(), true);

        QCOMPARE(msgModel->rowCount(), initialCount + 1);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::IsMineRole).toBool(), true);
        QCOMPARE(msgModel->data(lastIdx, MessageModel::TextRole).toString(), QString("Xin chào bạn!"));
    }

    void testOwnMessagesStayLastWhenClockIsBehind() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-order-me"));
        auto* session = client.apiClient()->session();
        auto wire = [](const QString& id, const QString& cliMsgId, const QString& from, const QString& to, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cliMsgId}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", QString(QStringLiteral("fixture ") + id)}, {"ts", QString::number(ts)}};
        };
        const qint64 serverNow = QDateTime::currentMSecsSinceEpoch() + 600000;
        emit session->messagesReceived(QJsonArray{wire("9301", "9301", "u-late", "u-order-me", serverNow),
                                                  wire("9302", "9302", "u-idle", "u-order-me", serverNow)}, false, true);
        client.selectConversation(QStringLiteral("u-late"), QStringLiteral("Fixture Late"), QString());
        auto* model = client.messageModel();
        QCOMPARE(model->threadSize(QStringLiteral("u-late")), 1);

        client.sendMessage(QStringLiteral("fixture one"));
        client.sendMessage(QStringLiteral("fixture two"));
        client.sendContactCard(QStringLiteral("u-late"), QStringLiteral("u-card"), QStringLiteral("Fixture Card"), QString());
        client.sendContactCard(QStringLiteral("u-idle"), QStringLiteral("u-card"), QStringLiteral("Fixture Card"), QString());
        const QVector<MessageItem> sent = model->threadOf(QStringLiteral("u-late"));
        QCOMPARE(sent.size(), 4);
        QCOMPARE(sent.at(0).id, QStringLiteral("9301"));
        QCOMPARE(sent.at(1).text, QStringLiteral("fixture one"));
        QCOMPARE(sent.at(2).text, QStringLiteral("fixture two"));
        QCOMPARE(sent.at(3).messageType(), QStringLiteral("card"));
        QVERIFY(sent.at(1).ts > serverNow);
        QVERIFY(sent.at(1).cliMsgId.toLongLong() < serverNow);
        QCOMPARE(model->threadOf(QStringLiteral("u-idle")).constLast().messageType(), QStringLiteral("card"));
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("u-late")).lastMessage.contains(QStringLiteral("Fixture Card")), true);

        model->confirmMessage(QStringLiteral("u-late"), sent.at(1).id, QStringLiteral("9303"));
        emit session->messagesReceived(QJsonArray{wire("9303", sent.at(1).cliMsgId, "0", "u-late", serverNow + 2000)}, false, false);
        emit session->messagesReceived(QJsonArray{wire("9304", sent.at(2).cliMsgId, "0", "u-late", serverNow + 3000)}, false, false);
        const QVector<MessageItem> settled = model->threadOf(QStringLiteral("u-late"));
        QCOMPARE(settled.size(), 4);
        QCOMPARE(settled.at(1).id, QStringLiteral("9303"));
        QCOMPARE(settled.at(1).ts, serverNow + 2000);
        QCOMPARE(settled.at(2).id, QStringLiteral("9304"));
        QCOMPARE(settled.at(2).ts, serverNow + 3000);
        QCOMPARE(settled.at(3).messageType(), QStringLiteral("card"));
    }

    void testOwnMessageAheadOfServerClockSettles() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-order-me"));
        auto* session = client.apiClient()->session();
        auto wire = [](const QString& id, const QString& cliMsgId, const QString& from, const QString& to, qint64 ts) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cliMsgId}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", QString(QStringLiteral("fixture ") + id)}, {"ts", QString::number(ts)}};
        };
        const qint64 serverNow = QDateTime::currentMSecsSinceEpoch() - 600000;
        const QString conv = QStringLiteral("u-early");
        emit session->messagesReceived(QJsonArray{wire("9401", "9401", conv, "u-order-me", serverNow)}, false, true);
        client.selectConversation(conv, QStringLiteral("Fixture Early"), QString());
        client.sendMessage(QStringLiteral("fixture ahead"));
        auto* model = client.messageModel();
        QCOMPARE(model->threadSize(conv), 2);
        const MessageItem local = model->threadOf(conv).constLast();
        QVERIFY(client.conversationModel()->lastTsOf(conv) > serverNow + 500000);
        model->confirmMessage(conv, local.id, QStringLiteral("9402"));
        emit session->messagesReceived(QJsonArray{wire("9402", local.cliMsgId, "0", conv, serverNow + 1000)}, false, false);
        QCOMPARE(model->message(conv, QStringLiteral("9402")).ts, serverNow + 1000);
        QCOMPARE(client.conversationModel()->lastTsOf(conv), serverNow + 1000);

        emit session->messagesReceived(QJsonArray{wire("9403", "9403", conv, "u-order-me", serverNow + 2000)}, false, false);
        QCOMPARE(model->threadOf(conv).constLast().id, QStringLiteral("9403"));
        QCOMPARE(client.conversationModel()->lastTsOf(conv), serverNow + 2000);
        QCOMPARE(client.conversationModel()->conversation(conv).lastMessage, QStringLiteral("fixture 9403"));
    }

    void testWebcontentSystemMessagesAndAppOnlyLinks() {
        ZaloClient client;
        client.setAppLanguage("vi");
        const QString birthdayParams = QString::fromUtf8(QJsonDocument(QJsonObject{
            {"item", QJsonObject{{"zinstantdata_id", "templateId=14030"}, {"data_type", 2}, {"version", 1}}},
            {"type", 11},
            {"customMsg", QJsonObject{{"msg", QJsonObject{
                {"en", "Celebrate Fixture Friend's birthday today (01/01) with your best wishes!"},
                {"vi", QString::fromUtf8("Hôm nay (01/01) là sinh nhật của Fixture Friend, hãy gửi một lời chúc!")}}},
                {"highLightsV2", QJsonArray{}}}}}).toJson(QJsonDocument::Compact));
        const QString noticeParams = QString::fromUtf8(QJsonDocument(QJsonObject{
            {"item", QJsonObject{{"zinstantdata_id", "templateId=99999"}}},
            {"type", 5},
            {"customMsg", QJsonObject{{"msg", QJsonObject{{"en", "Fixture notice"},
                                                          {"vi", QString::fromUtf8("Fixture thông báo")}}}}}}).toJson(QJsonDocument::Compact));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto msg = [](const QString& id, qint64 ts, const QJsonObject& content) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-sys-fixture"}, {"idTo", "u-me"},
                               {"msgType", "chat.webcontent"}, {"content", content}, {"ts", QString::number(ts)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            msg("7101", now - 2000, QJsonObject{{"title", "Celebrate Fixture Friend's birthday today (01/01) with your best wishes!"},
                                                {"href", ""}, {"params", birthdayParams}}),
            msg("7102", now - 1000, QJsonObject{{"title", "Fixture notice"}, {"href", ""}, {"params", noticeParams}})},
            false, true);
        client.selectConversation("u-sys-fixture", "Fixture Friend", "");
        auto* m = client.messageModel();
        QCOMPARE(m->rowCount(), 2);
        QCOMPARE(m->data(m->index(0), MessageModel::MessageTypeRole).toString(), QString("ecard"));
        QVERIFY(m->data(m->index(0), MessageModel::TextRole).toString().startsWith(QString::fromUtf8("Hôm nay (01/01)")));
        const QVariantMap extra = m->data(m->index(0), MessageModel::ExtraRole).toMap();
        QCOMPARE(extra.value("ecardType").toString(), QString("1"));
        QVERIFY(extra.value("suggestStickers").toBool());
        QCOMPARE(m->data(m->index(1), MessageModel::MessageTypeRole).toString(), QString("link"));
        QCOMPARE(m->data(m->index(1), MessageModel::TextRole).toString(), QString::fromUtf8("Fixture thông báo"));
        QVERIFY(m->data(m->index(1), MessageModel::HrefRole).toString().isEmpty());

        client.setMyUidForTesting("u-me");
        auto parse = [&client](const QJsonObject& params, const QString& title) {
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "7201"}, {"uidFrom", "u-sys-fixture"}, {"idTo", "g-fixture"}, {"msgType", "chat.webcontent"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{{"title", title}, {"href", ""},
                                        {"params", QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact))}}}},
                true);
        };
        const MessageItem reminder = parse(QJsonObject{
            {"type", 2}, {"item", QJsonObject{{"zinstantdata_id", "templateId=11366"}}},
            {"customMsg", QJsonObject{
                {"msg", QJsonObject{{"vi", QString::fromUtf8("%1$s đã tạo nhắc hẹn mới cho %2$s %3$s")}}},
                {"highLightsV2", QJsonArray{QJsonObject{{"dpn", "Fixture Member"}, {"uid", "u-other"}},
                                            QJsonObject{{"dpn", "Fixture Me"}, {"uid", "u-me"}}}}}},
            {"actions", QJsonArray{QJsonObject{{"actionType", "action.open.calendar.event"},
                                               {"actionData", QJsonObject{{"eventId", "8801"}}}}}}}, "Fixture title");
        QCOMPARE(reminder.messageType(), QString("system"));
        QCOMPARE(reminder.text, QString::fromUtf8("Fixture Member đã tạo nhắc hẹn mới cho Bạn"));
        QCOMPARE(reminder.extra().value("reminderEventId").toString(), QString("8801"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You became group member").text,
                 QString::fromUtf8("Bạn đã trở thành thành viên của nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You just created the group").text, QString::fromUtf8("Bạn vừa tạo nhóm"));
        const MessageItem owner = parse(QJsonObject{{"type", 19}}, "You were appointed as new group owner");
        QCOMPARE(owner.messageType(), QString("system"));
        QCOMPARE(owner.text, QString::fromUtf8("Bạn được bổ nhiệm làm trưởng nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 34}}, "Fixture safety").messageType(), QString("system"));
        QCOMPARE(parse(QJsonObject{{"type", 77}}, "").text,
                 QString::fromUtf8("Tin nhắn chưa hỗ trợ hiển thị trên phiên bản hiện tại"));
        QCOMPARE(parse(QJsonObject{{"type", 77}}, "Fixture other").text, QString("Fixture other"));

        auto parseOne = [&client](const QString& msgType, const QJsonValue& content, qint64 ttl) {
            QJsonObject raw{{"msgId", "7301"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "u-me"}, {"msgType", msgType},
                            {"ts", "1700000000000"}, {"content", content}};
            if (ttl > 0) raw.insert("ttl", ttl);
            return client.toMessageItemForTesting(raw, false);
        };
        const MessageItem oaNotice = parseOne("chat.webcontent", QJsonObject{
            {"title", "Fixture OA title"}, {"description", "Fixture OA body"}, {"href", ""},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"type", 2}}).toJson(QJsonDocument::Compact))}}, 17459000);
        QCOMPARE(oaNotice.messageType(), QString("link"));
        QVERIFY(oaNotice.href().isEmpty());
        QCOMPARE(oaNotice.text, QString("Fixture OA title"));
        QCOMPARE(oaNotice.extra().value("desc").toString(), QString("Fixture OA body"));
        QVERIFY(!oaNotice.extra().contains("expireOn"));
        const MessageItem oaList = parseOne("chat.list.action", QJsonObject{
            {"title", "Fixture login notice"}, {"description", "Fixture device line"}, {"href", ""},
            {"action", "action.open.logindevices"}, {"type", "l.a.header.only"}}, 0);
        QCOMPARE(oaList.messageType(), QString("link"));
        QCOMPARE(oaList.extra().value("desc").toString(), QString("Fixture device line"));
        const QJsonObject tmplParams{{"type", 2}, {"customMsg", QJsonObject{{"msg", QJsonObject{
            {"vi", "Fixture headline"}, {"en", "Fixture headline"}}}}}};
        const MessageItem tmpl = parseOne("chat.webcontent", QJsonObject{
            {"title", ""}, {"description", "Fixture template summary"}, {"thumb", "https://example.invalid/tmpl.jpg"},
            {"href", "https://example.invalid/tmpl"},
            {"params", QString::fromUtf8(QJsonDocument(tmplParams).toJson(QJsonDocument::Compact))}}, 0);
        QCOMPARE(tmpl.messageType(), QString("link"));
        QCOMPARE(tmpl.text, QString("Fixture headline"));
        QCOMPARE(tmpl.extra().value("desc").toString(), QString("Fixture template summary"));
        QCOMPARE(tmpl.mediaUrl(), QString("https://example.invalid/tmpl.jpg"));
        const MessageItem plainLink = parseOne("chat.webcontent", QJsonObject{
            {"title", "Fixture article"}, {"description", "Fixture article summary"}, {"thumbUrl", "https://example.invalid/a.jpg"},
            {"href", "https://example.invalid/article"}, {"params", "{}"}}, 0);
        QCOMPARE(plainLink.messageType(), QString("link"));
        QCOMPARE(plainLink.mediaUrl(), QString("https://example.invalid/a.jpg"));
        QCOMPARE(plainLink.extra().value("desc").toString(), QString("Fixture article summary"));
        QCOMPARE(client.toMessageItemForTesting(QJsonObject{
            {"msgId", "7302"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "g-fixture"}, {"msgType", "chat.list.action"},
            {"ts", "1700000000000"}, {"content", QJsonObject{{"title", "Fixture group line"}, {"href", ""}}}}, true).messageType(),
            QString("system"));
        auto customParams = [](int type, const QString& tpl, const QString& vi) {
            return QString::fromUtf8(QJsonDocument(QJsonObject{{"type", type}, {"item", QJsonObject{{"zinstantdata_id", tpl}}},
                {"customMsg", QJsonObject{{"msg", QJsonObject{{"vi", vi}}}}}}).toJson(QJsonDocument::Compact));
        };
        const MessageItem accepted = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(9, "", QString::fromUtf8("Fixture Friend đã đồng ý kết bạn"))}}, 0);
        QCOMPARE(accepted.messageType(), QString("system"));
        const MessageItem order = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(27, "templateId=10904", QString::fromUtf8("Fixture greeting\nFixture order line"))}}, 0);
        QCOMPARE(order.messageType(), QString("link"));
        QCOMPARE(order.text, QString("Fixture greeting"));
        QCOMPARE(order.extra().value("desc").toString(), QString("Fixture order line"));
        QCOMPARE(parseOne("chat.webcontent", QJsonObject{{"title", "Fixture safety"}, {"href", ""},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"type", 34}}).toJson(QJsonDocument::Compact))}}, 0).text,
            QString::fromUtf8("Zalo gửi thông báo về an toàn tài khoản của bạn"));

        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.webcontent"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.list.action"}, {"ttl", 17459000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.ecard"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}, {"ttl", 60000}}, 1000), qint64(61000));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}}, 1000), qint64(0));

        QVERIFY(LinkOpener::isAppOnlyLink("https://zalo.me/v/video/1000000000000000001?source=fixture&type=0"));
        QVERIFY(LinkOpener::isAppOnlyLink("https://zalo.me/s/1000000000000000002?utm_source=fixture"));
        QVERIFY(LinkOpener::isAppOnlyLink("https://zalo.video/s/FIXTURE"));
        QVERIFY(!LinkOpener::isAppOnlyLink("https://zalo.me/g/fixture01"));
        QVERIFY(!LinkOpener::isAppOnlyLink("https://example.com/v/video/1"));
        QSignalSpy appLink(&client, &ZaloClient::appOnlyLinkRequested);
        client.links()->openLink("https://zalo.me/v/video/1000000000000000001", "Fixture video", "");
        QCOMPARE(appLink.count(), 1);
        QCOMPARE(appLink.at(0).at(1).toString(), QString("Fixture video"));
    }

    void testZInstantMainContentCards() {
        ZaloClient client;
        client.setAppLanguage("vi");
        const QString genericVi = QString::fromUtf8("Bạn có một tin nhắn mới");
        const QJsonObject mainContent{
            {"title", QString::fromUtf8("Shop Mẫu - Ưu đãi tháng")},
            {"description", QString::fromUtf8("Giảm 20% cho đơn hàng đầu tiên")},
            {"imgUrl", "https://cdn.example.invalid/banner.jpg"},
            {"buttons", QJsonArray{QJsonObject{{"title", QString::fromUtf8("Xem ưu đãi")},
                                               {"actionUrl", "https://shop.example.invalid/offer"}}}}};
        auto bundleWith = [](const QJsonObject& main) {
            return QJsonObject{{"mainContent", main}};
        };
        auto webParams = [](const QJsonValue& bundleData, const QString& line) {
            QJsonObject item{{"zinstantdata_id", "templateId=16471"}};
            if (!bundleData.isUndefined()) item.insert("bundle_data", bundleData);
            return QString::fromUtf8(QJsonDocument(QJsonObject{
                {"type", 2}, {"item", item},
                {"customMsg", QJsonObject{{"msg", QJsonObject{{"vi", line}, {"en", line}}}}}}).toJson(QJsonDocument::Compact));
        };
        auto parseCard = [&client](const QString& params) {
            return client.toMessageItemForTesting(QJsonObject{
                {"msgId", "7401"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "u-me"}, {"msgType", "chat.webcontent"},
                {"ts", "1700000000000"},
                {"content", QJsonObject{{"title", ""}, {"href", ""}, {"params", params}}}}, false);
        };
        auto expectCard = [](const MessageItem& card) {
            QCOMPARE(card.messageType(), QString("link"));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QCOMPARE(card.extra().value("desc").toString(), QString::fromUtf8("Giảm 20% cho đơn hàng đầu tiên"));
            QCOMPARE(card.mediaUrl(), QString("https://cdn.example.invalid/banner.jpg"));
            QCOMPARE(card.href(), QString("https://shop.example.invalid/offer"));
            QCOMPARE(card.extra().value("actionLabel").toString(), QString::fromUtf8("Xem ưu đãi"));
        };

        const QString bundleText = QString::fromUtf8(QJsonDocument(bundleWith(mainContent)).toJson(QJsonDocument::Compact));
        expectCard(parseCard(webParams(bundleText, genericVi)));
        expectCard(parseCard(webParams(QJsonValue(bundleWith(mainContent)), genericVi)));

        const MessageItem noBundle = parseCard(webParams(QJsonValue(), genericVi));
        QCOMPARE(noBundle.messageType(), QString("link"));
        QCOMPARE(noBundle.text, genericVi);
        QVERIFY(noBundle.mediaUrl().isEmpty());

        const MessageItem realLine = parseCard(webParams(QJsonValue(bundleWith(mainContent)), QString::fromUtf8("Fixture greeting")));
        QCOMPARE(realLine.text, QString("Fixture greeting"));

        for (const char* unsafe : {"javascript:alert(1)", "file:///etc/x"}) {
            QJsonObject unsafeMain = mainContent;
            unsafeMain.insert("imgUrl", unsafe);
            const MessageItem card = parseCard(webParams(QJsonValue(bundleWith(unsafeMain)), genericVi));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QVERIFY(card.mediaUrl().isEmpty());
        }
    }

    void testBatchOneMessageTypesAndRoster() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        const qint64 ts = QDateTime::currentMSecsSinceEpoch();
        auto params = [](const QJsonObject& o) {
            return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
        };
        auto base = [ts](const QString& type, const QJsonValue& content) {
            return QJsonObject{{"msgId", "9101"}, {"cliMsgId", "1"}, {"uidFrom", "u-peer"}, {"idTo", "u-me"},
                               {"msgType", type}, {"content", content}, {"ts", QString::number(ts)}};
        };

        auto link = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.link"}, {"title", "Fixture page"}, {"description", "About the fixture"},
            {"href", "https://example.org/a"}, {"thumb", "https://example.org/t.jpg"}, {"params", "{}"}}), false);
        QCOMPARE(link.messageType(), QString("link"));
        QCOMPARE(link.text, QString("Fixture page"));
        QCOMPARE(link.href(), QString("https://example.org/a"));
        QCOMPARE(link.mediaUrl(), QString("https://example.org/t.jpg"));
        QCOMPARE(link.extra().value("domain").toString(), QString("example.org"));
        QCOMPARE(link.extra().value("desc").toString(), QString("About the fixture"));
        QVERIFY(!link.extra().contains("linkTitle"));

        auto shared = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.link"}, {"title", "https://short.example.org/x1"},
            {"description", "1 Fixture Street, Fixture City"}, {"href", "https://short.example.org/x1"}, {"thumb", ""},
            {"params", params({{"mediaTitle", "Fixture Place · Hotel"}, {"src", "www.example.org"}})}}), false);
        QCOMPARE(shared.messageType(), QString("link"));
        QCOMPARE(shared.text, QString("https://short.example.org/x1"));
        QCOMPARE(shared.extra().value("linkTitle").toString(), QString("Fixture Place · Hotel"));
        QCOMPARE(shared.extra().value("desc").toString(), QString("1 Fixture Street, Fixture City"));
        QCOMPARE(shared.extra().value("domain").toString(), QString("www.example.org"));

        auto call = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calltime"}, {"title", "sendBubbleMessage"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 1}, {"duration", 125}, {"isCaller", 1}})}}), false);
        QCOMPARE(call.messageType(), QString("call"));
        QVERIFY(call.extra().value("video").toBool());
        QVERIFY(call.extra().value("outgoing").toBool());
        QVERIFY(!call.extra().value("missed").toBool());
        QCOMPARE(call.extra().value("seconds").toInt(), 125);
        QVERIFY(!call.text.contains("sendBubbleMessage"));
        auto missed = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.misscall"}, {"title", "Missed call"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 0}, {"duration", 0}, {"isCaller", 0}, {"reason", 2}})}}), false);
        QCOMPARE(missed.messageType(), QString("call"));
        QVERIFY(missed.extra().value("missed").toBool());
        QVERIFY(!missed.extra().value("video").toBool());

        auto calling = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calling"}, {"title", "Cuộc gọi đi"}, {"description", "Cuộc gọi đi"}, {"href", ""},
            {"thumb", ""}, {"duration", 14}, {"params", "{}"}}), false);
        QCOMPARE(calling.messageType(), QString("call"));
        QVERIFY(calling.extra().value("outgoing").toBool());
        QVERIFY(!calling.extra().value("missed").toBool());
        QCOMPARE(calling.extra().value("seconds").toInt(), 14);

        auto receiveCall = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.receivecall"}, {"title", "Cuộc gọi đến"}, {"description", "Cuộc gọi đến"}, {"href", ""},
            {"thumb", ""}, {"params", "{\"isEnableCallback\":1}"}}), false);
        QCOMPARE(receiveCall.messageType(), QString("call"));
        QVERIFY(!receiveCall.extra().value("outgoing").toBool());
        QVERIFY(!receiveCall.extra().value("missed").toBool());

        auto voice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.aac"}, {"thumb", ""},
            {"params", params({{"duration", 12672}, {"fileSize", 1000}, {"m4a", ""}})}}), false);
        QCOMPARE(voice.messageType(), QString("voice"));
        QCOMPARE(voice.href(), QString("https://example.org/v.aac"));
        QCOMPARE(voice.extra().value("durationMs").toLongLong(), 12672);

        auto phoneVoice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.amr"}, {"thumb", ""},
            {"params", params({{"duration", 3000}, {"m4a", "https://example.org/v.aac"}})}}), false);
        QCOMPARE(phoneVoice.href(), QString("https://example.org/v.aac"));

        Zalos::Core::Network::ZaloSession* voiceSession = client.apiClient()->session();
        voiceSession->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "voice_aac_success"}, {"fileId", "9001"},
            {"data", QJsonObject{{"5", "https://example.org/up.amr"}, {"6", "https://example.org/up.aac"}}}}}}});
        const QJsonObject voiceDone = voiceSession->earlyFileDoneForTesting(QStringLiteral("9001"));
        QCOMPARE(voiceDone.value("amr").toString(), QString("https://example.org/up.amr"));
        QCOMPARE(voiceDone.value("aac").toString(), QString("https://example.org/up.aac"));

        QJsonObject pollMsg = base("group.poll", QJsonObject{{"action", "create"}, {"title", "Q"},
                                                              {"params", params({{"pollId", 4242}})}});
        pollMsg["idTo"] = "g-fixture";
        auto poll = client.toMessageItemForTesting(pollMsg, true);
        QCOMPARE(poll.messageType(), QString("poll"));
        QCOMPARE(poll.pollData().value("poll_id").toLongLong(), 4242);
        pollMsg["content"] = QJsonObject{{"action", "vote"}, {"params", params({{"pollId", 4242}})}};
        const auto pollEvent = client.toMessageItemForTesting(pollMsg, true);
        QCOMPARE(pollEvent.messageType(), QString("poll"));
        QCOMPARE(pollEvent.extra().value("pollEvent").toString(), QString("vote"));

        QJsonObject mentionMsg = base("webchat", QString("@Fixture hi"));
        mentionMsg["idTo"] = "g-fixture";
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-peer2"}, {"pos", 0}, {"len", 8}, {"type", 0}}};
        auto mention = client.toMessageItemForTesting(mentionMsg, true);
        QCOMPARE(mention.mentions().size(), 1);
        const QString html = MessageModel::linkify(mention.text, mention.mentions());
        QVERIFY(html.contains("zalos-mention:u-peer2"));
        QVERIFY(html.contains("@Fixture"));
        QVERIFY(html.endsWith(" hi"));
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-x"}, {"pos", 5}, {"len", 99}}};
        QCOMPARE(client.toMessageItemForTesting(mentionMsg, true).mentions().size(), 0);

        QSignalSpy rosterSpy(&client, &ZaloClient::groupMembersChanged);
        client.applyGroupInfoForTesting(QJsonObject{{"g-fixture", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 3}, {"creatorId", "u-owner"},
            {"adminIds", QJsonArray{"u-me"}}, {"memVerList", QJsonArray{"u-peer_0", "u-me_3", "u-owner_1"}}}}});
        QCOMPARE(rosterSpy.count(), 1);
        const QVariantList members = client.groupMembers("g-fixture");
        QCOMPARE(members.size(), 3);
        QCOMPARE(members.at(0).toMap().value("id").toString(), QString("u-owner"));
        QCOMPARE(members.at(0).toMap().value("role").toString(), QString("owner"));
        QCOMPARE(members.at(1).toMap().value("id").toString(), QString("u-me"));
        QCOMPARE(members.at(1).toMap().value("role").toString(), QString("admin"));
        QVERIFY(members.at(1).toMap().value("isMe").toBool());
        QCOMPARE(members.at(2).toMap().value("name").toString(), QString());
        QCOMPARE(client.myGroupRole("g-fixture"), QString("admin"));

        emit client.apiClient()->session()->controlReceived("group", "add_admin", QJsonObject{
            {"groupId", "g-fixture"}, {"sourceId", "u-owner"}, {"updateMembers", QJsonArray{QJsonObject{{"id", "u-peer"}}}}}, false);
        bool peerIsAdmin = false;
        for (const QVariant& m : client.groupMembers("g-fixture")) {
            if (m.toMap().value("id") == "u-peer") peerIsAdmin = m.toMap().value("role") == "admin";
        }
        QVERIFY(peerIsAdmin);

        QJsonObject own = base("webchat", QString("x"));
        own["uidFrom"] = "0";
        QJsonObject deleted = base("chat.delete", QJsonArray{});
        const auto receipts = client.deliveredCandidatesForTesting(QJsonArray{base("webchat", QString("y")), own, deleted}, false);
        QCOMPARE(receipts.size(), 1);
        QCOMPARE(receipts.value("u-peer").size(), 1);
    }

    void testWaitingRecallIsSentWhenTheAppQuits() {
        const QString owner = QStringLiteral("u-rq-owner");
        const QString peer = QStringLiteral("u-rq-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString undoPath = QStringLiteral("/api/message/undo");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(undoPath)) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{own("9971", 5000), own("9972", 4000)}, false, false);
        client.selectConversation(peer, QString(), QString());
        auto* removal = client.removal();

        QElapsedTimer waited;
        waited.start();
        removal->finishPending(5000);
        QVERIFY(waited.elapsed() < 1000);
        QCOMPARE(api.count(undoPath), 0);

        removal->recallMessage(QStringLiteral("9971"));
        removal->finishPending(5000);
        QCOMPARE(api.count(undoPath), 1);
        QVERIFY(client.messageModel()->message(peer, QStringLiteral("9971")).isRecalled);

        hold = true;
        removal->recallMessage(QStringLiteral("9972"));
        waited.restart();
        removal->finishPending(300);
        QVERIFY(waited.elapsed() >= 250);
        QVERIFY(waited.elapsed() < 3000);
        QCOMPARE(api.held(), 1);
        QVERIFY(!client.messageModel()->message(peer, QStringLiteral("9972")).isRecalled);
    }

    void testWaitingConversationDeleteIsSentWhenTheAppQuits() {
        const QString owner = QStringLiteral("u-dq-owner");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString deletePath = QStringLiteral("deleteconver");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(deletePath)) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const QString first = QStringLiteral("u-dq-first");
        const QString second = QStringLiteral("u-dq-second");
        const QString kept = QStringLiteral("u-dq-kept");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto from = [&](const QString& peer, const char* id) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                               {"content", "fixture words"}, {"ts", QString::number(now)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{from(first, "9981"), from(second, "9982"), from(kept, "9983")}, false, false);
        auto* removal = client.removal();
        auto* conversations = client.conversationModel();
        auto* store = client.offlineStore();
        QVERIFY(conversations->contains(first) && conversations->contains(second) && conversations->contains(kept));
        QTRY_COMPARE(int(store->loadMessages(second).size()), 1);

        removal->stageConversationDeletes({first, second});
        QElapsedTimer waited;
        waited.start();
        removal->finishPending(3000);
        QVERIFY(waited.elapsed() >= 1400);
        QVERIFY(waited.elapsed() < 4500);
        QCOMPARE(api.count(deletePath), 2);
        QVERIFY(!conversations->contains(first) && !conversations->contains(second));
        QVERIFY(store->loadMessages(first).isEmpty());
        QVERIFY(store->loadMessages(second).isEmpty());
        QCOMPARE(int(store->loadMessages(kept).size()), 1);

        QTest::qWait(1600);
        hold = true;
        removal->deleteConversationWithUndo(kept);
        waited.restart();
        removal->finishPending(300);
        QVERIFY(waited.elapsed() >= 250);
        QVERIFY(waited.elapsed() < 3000);
        QCOMPARE(api.held(), 1);
        QCOMPARE(int(store->loadMessages(kept).size()), 1);
    }

    void testRecallBarRecallsAtOnceOrUndoes() {
        const QString owner = QStringLiteral("u-rb-owner");
        const QString peer = QStringLiteral("u-rb-peer");
        const QString undoPath = QStringLiteral("/api/message/undo");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(r.target.contains(undoPath) ? 0 : 1);
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{own("9971", 5000), own("9972", 4000)}, false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1000, 760));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        const auto shown = [&](const char* name) -> QQuickItem* {
            auto* item = window->findChild<QQuickItem*>(QLatin1String(name));
            return item && item->isVisible() ? item : nullptr;
        };
        QVERIFY(window->findChild<QQuickItem*>(QStringLiteral("undoRecallBar")) == nullptr);
        const auto press = [&](QQuickItem* button) {
            QTest::mouseClick(window, Qt::LeftButton, {}, button->mapToScene(button->boundingRect().center()).toPoint());
        };

        client.removal()->recallMessage(QStringLiteral("9971"));
        QTRY_VERIFY(shown("undoRecallBar"));
        QTest::qWait(50);
        QVERIFY(shown("undoRecallButton"));
        press(shown("undoRecallButton"));
        QTRY_VERIFY(!shown("undoRecallBar"));
        QCOMPARE(api.count(undoPath), 0);

        window->resize(360, 640);
        TestSupport::waitForUiSettled(window, 300);
        QElapsedTimer clock;
        clock.start();
        client.removal()->recallMessage(QStringLiteral("9972"));
        QTRY_VERIFY(shown("undoRecallBar"));
        QTest::qWait(50);
        auto* bar = shown("undoRecallBar");
        auto* undo = shown("undoRecallButton");
        auto* immediate = shown("recallNowButton");
        QVERIFY(bar && undo && immediate);
        const QRectF frame = bar->mapRectToScene(bar->boundingRect());
        const QRectF first = undo->mapRectToScene(undo->boundingRect());
        const QRectF second = immediate->mapRectToScene(immediate->boundingRect());
        QVERIFY(frame.contains(first) && frame.contains(second) && first.right() <= second.left());
        QVERIFY(frame.width() < window->width() - ScenePaint::dp(32));
        press(immediate);
        QVERIFY(!shown("undoRecallBar"));
        QTRY_COMPARE(api.count(undoPath), 1);
        QVERIFY(clock.elapsed() < 3000);
        QTRY_VERIFY(client.messageModel()->message(peer, QStringLiteral("9972")).isRecalled);
        QVERIFY(!client.messageModel()->message(peer, QStringLiteral("9971")).isRecalled);
        QTest::qWait(3200);
        QCOMPARE(api.count(undoPath), 1);
    }

    void testPickedMessagesAreRecalledTogether() {
        const QString owner = QStringLiteral("u-rt-owner");
        const QString peer = QStringLiteral("u-rt-peer");
        const QString undoPath = QStringLiteral("/api/message/multi_undo");
        int code = 0;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(r.target.contains(undoPath) ? code : 1);
        });
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        auto* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(owner));
        session->setServerSettingsForTesting(QJsonObject{{"chat", QJsonObject{{"time_undomsg", 3600}}}});
        QJsonObject sent;
        session->setApiPostObserverForTesting([&](const QString& path, const QJsonObject& params) {
            if (path == undoPath) sent = params;
        });
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto message = [&](const QString& id, const QString& from, qint64 age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", QStringLiteral("5") + id}, {"uidFrom", from},
                               {"idTo", from == QLatin1String("0") ? peer : QStringLiteral("0")}, {"msgType", "webchat"},
                               {"content", "fixture words"}, {"ts", QString::number(now - age)}};
        };
        QJsonArray batch{message(QStringLiteral("9500"), QStringLiteral("0"), 7200000),
                         message(QStringLiteral("9501"), peer, 900000)};
        for (int i = 0; i < 60; ++i) batch.append(message(QString::number(9600 + i), QStringLiteral("0"), 600000 - i * 1000));
        emit session->messagesReceived(batch, false, false);
        client.selectConversation(peer, QString(), QString());

        Zalos::Core::Views::MessageSelection picks;
        Zalos::Core::Views::ConfirmActions actions;
        const auto* confirm = client.ui()->confirm();
        QSignalSpy asked(confirm, &Zalos::Core::Platform::ConfirmService::requested);
        QSignalSpy notices(&client, &ZaloClient::notice);
        const auto isRecalled = [&](const char* id) { return client.messageModel()->message(peer, QString::fromLatin1(id)).isRecalled; };

        QVERIFY(picks.offersRecall());
        QVERIFY(!picks.canRecall());
        picks.toggle(QStringLiteral("9600"));
        QVERIFY(picks.canRecall());
        for (const char* other : {"9500", "9501"}) {
            picks.toggle(QString::fromLatin1(other));
            QVERIFY2(!picks.canRecall(), other);
            picks.toggle(QString::fromLatin1(other));
            QVERIFY2(picks.canRecall(), other);
        }

        for (int i = 1; i < 51; ++i) picks.toggle(QString::number(9600 + i));
        QCOMPARE(picks.count(), 51);
        actions.recallSelectedMessages(&picks);
        QCOMPARE(asked.count(), 0);
        QCOMPARE(notices.count(), 1);
        QVERIFY(notices.last().value(0).toString().contains(QStringLiteral("50")));
        QVERIFY(!client.removal()->recallMessages(peer, picks.selectedIds()));
        QVERIFY(picks.selectionMode());
        QCOMPARE(api.count(undoPath), 0);

        picks.exit();
        picks.toggle(QStringLiteral("9600"));
        picks.toggle(QStringLiteral("9601"));
        code = 301;
        notices.clear();
        actions.recallSelectedMessages(&picks);
        QCOMPARE(confirm->name(), QStringLiteral("recallSelectedDialog"));
        QCOMPARE(api.count(undoPath), 0);
        client.ui()->confirm()->accept();
        QVERIFY(!picks.selectionMode());
        QVERIFY(!client.removal()->canRecall(QStringLiteral("9600")));
        const auto refused = [&] {
            return std::any_of(notices.cbegin(), notices.cend(), [](const QList<QVariant>& shown) {
                return shown.value(0).toString().contains(QStringLiteral("24 giờ"));
            });
        };
        QTRY_VERIFY(refused());
        QVERIFY(!isRecalled("9600") && !isRecalled("9601"));
        QVERIFY(client.removal()->canRecall(QStringLiteral("9600")));

        code = 0;
        client.removal()->recallMessage(QStringLiteral("9600"));
        picks.toggle(QStringLiteral("9600"));
        picks.toggle(QStringLiteral("9601"));
        actions.recallSelectedMessages(&picks);
        client.ui()->confirm()->accept();
        QVERIFY(client.removal()->pendingRecallMessage().isEmpty());
        QVERIFY(!picks.selectionMode());
        QVERIFY(!isRecalled("9600"));
        QTRY_VERIFY(isRecalled("9600") && isRecalled("9601"));
        QVERIFY(!isRecalled("9602"));
        QCOMPARE(api.count(undoPath), 2);
        QCOMPARE(sent.value("toid").toString(), peer);
        const QJsonArray entries = sent.value("msgs").toArray();
        QCOMPARE(entries.size(), 2);
        QSet<QString> targets;
        QSet<qint64> clientIds;
        for (const QJsonValue& entry : entries) {
            const QString id = entry.toObject().value("globalMsgId").toString();
            QCOMPARE(entry.toObject().value("cliMsgIdUndo").toString(), QStringLiteral("5") + id);
            targets.insert(id);
            clientIds.insert(entry.toObject().value("cliMsgId").toInteger());
        }
        QCOMPARE(targets, (QSet<QString>{QStringLiteral("9600"), QStringLiteral("9601")}));
        QCOMPARE(clientIds.size(), 2);
        QVERIFY(!clientIds.contains(0));

        picks.toggle(QStringLiteral("9602"));
        QVERIFY(picks.canRecall());
        actions.recallSelectedMessages(&picks);
        QSignalSpy pickChanged(&picks, &Zalos::Core::Views::MessageSelection::changed);
        client.messageModel()->markRecalled(peer, QStringLiteral("9602"), QStringLiteral("Fixture recalled"));
        QVERIFY(pickChanged.count() > 0);
        QVERIFY(!picks.canRecall());
        notices.clear();
        client.ui()->confirm()->accept();
        QCOMPARE(notices.count(), 1);
        QVERIFY(picks.selectionMode());
        QCOMPARE(api.count(undoPath), 2);

        picks.exit();
        Zalos::Core::Models::MessageItem bare;
        bare.id = QStringLiteral("9700");
        bare.cliMsgId = QStringLiteral("59700");
        bare.senderId = owner;
        bare.isMine = true;
        bare.text = QStringLiteral("fixture without stored source");
        bare.ts = now;
        client.messageModel()->mergeMessages(peer, {bare});
        picks.toggle(bare.id);
        QVERIFY(picks.canRecall());
        QVERIFY(!client.removal()->canRecall(bare.id));
        notices.clear();
        QVERIFY(!client.removal()->recallMessages(peer, picks.selectedIds()));
        QCOMPARE(notices.count(), 1);
        QCOMPARE(api.count(undoPath), 2);
        session->setApiPostObserverForTesting({});
    }

    void testRecallingTogetherSurvivesLeavingTheChat() {
        const QString owner = QStringLiteral("u-rl-owner");
        const QString group = QStringLiteral("8800");
        const QString undoPath = QStringLiteral("/api/group/multi_undomsg");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(undoPath) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        auto* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", group}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit session->messagesReceived(QJsonArray{own("9701", 5000), own("9702", 4000), own("9703", 3000)}, true, false);
        client.selectConversation(group, QString(), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();
        QSignalSpy recalled(removal, &MessageRemoval::recalled);
        QSignalSpy notices(&client, &ZaloClient::notice);

        const QStringList first{QStringLiteral("9701"), QStringLiteral("9702")};
        QVERIFY(removal->recallMessages(group, first));
        QTRY_COMPARE(api.held(), 1);
        QVERIFY(!removal->canRecallTogether(group, first));
        QVERIFY(!removal->recallMessages(group, first));
        removal->recallMessage(first.constFirst());
        QVERIFY(removal->pendingRecallMessage().isEmpty());
        client.openWelcomeScreen();
        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTRY_COMPARE(recalled.count(), 2);
        for (const auto& call : std::as_const(recalled)) QCOMPARE(call.value(0).toString(), group);
        QVERIFY(messages->message(group, QStringLiteral("9701")).isRecalled);
        QVERIFY(!messages->message(group, QStringLiteral("9703")).isRecalled);

        QVERIFY(removal->recallMessages(group, {QStringLiteral("9703")}));
        QTRY_COMPARE(api.held(), 1);
        notices.clear();
        client.logout();
        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTest::qWait(200);
        QCOMPARE(recalled.count(), 2);
        for (const auto& shown : std::as_const(notices))
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("thu hồi")));
    }

    void testSelectionBarOffersRecallForOwnMessages() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        const QString owner = QStringLiteral("u-rs-owner");
        const QString peer = QStringLiteral("u-rs-peer");
        const QString undoPath = QStringLiteral("/api/message/multi_undo");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            return TestSupport::jsonEnvelope(r.target.contains(undoPath) ? 0 : 1);
        });
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto message = [&](const char* id, const QString& from, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from},
                               {"idTo", from == QLatin1String("0") ? peer : QStringLiteral("0")}, {"msgType", "webchat"},
                               {"content", "fixture words"}, {"ts", QString::number(now - age)}};
        };
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{message("9801", QStringLiteral("0"), 1500000), message("9802", peer, 1000000),
                       message("9803", QStringLiteral("0"), 500000)}, false, true);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 1000));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto press = [&](const QString& id, Qt::KeyboardModifiers modifiers) {
            QQuickItem* row = nullptr;
            for (QQuickItem* child : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (child->property("msgId").toString() == id) row = child;
            QVERIFY(row != nullptr);
            QTest::mouseClick(window, Qt::LeftButton, modifiers, row->mapToScene(QPointF(row->width() / 2, 20)).toPoint());
        };
        const auto button = [&]() { return findVisible(window->contentItem(), QStringLiteral("selectionRecallButton")); };

        QVERIFY(button() == nullptr);
        press(QStringLiteral("9801"), Qt::ControlModifier);
        QTRY_VERIFY(button() != nullptr);
        QVERIFY(button()->isEnabled());
        press(QStringLiteral("9802"), Qt::NoModifier);
        QTRY_VERIFY(!button()->isEnabled());
        press(QStringLiteral("9802"), Qt::NoModifier);
        QTRY_VERIFY(button()->isEnabled());
        press(QStringLiteral("9803"), Qt::NoModifier);
        TestSupport::waitForUiSettled(window, 300);
        QVERIFY(QMetaObject::invokeMethod(button(), "click"));
        QCOMPARE(client.ui()->confirm()->name(), QStringLiteral("recallSelectedDialog"));
        client.ui()->confirm()->accept();
        QTRY_VERIFY(button() == nullptr);
        QTRY_VERIFY(client.messageModel()->message(peer, QStringLiteral("9801")).isRecalled);
        QVERIFY(client.messageModel()->message(peer, QStringLiteral("9803")).isRecalled);
        QVERIFY(!client.messageModel()->message(peer, QStringLiteral("9802")).isRecalled);
        QCOMPARE(api.count(undoPath), 1);
    }

    void testMessageSelectionBarAndMessageHighlight() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        const QString owner = QStringLiteral("u-hl-owner");
        const QString peer = QStringLiteral("u-hl-peer");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        themeMgr.setDarkMode(false);
        const QString prevLang = client.appLanguage();
        const auto restoreLang = qScopeGuard([&] { client.setAppLanguage(prevLang); });
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto message = [&](const char* id, const QString& from, int age, const char* text) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from},
                               {"idTo", from == QLatin1String("0") ? peer : QStringLiteral("0")}, {"msgType", "webchat"},
                               {"content", text}, {"ts", QString::number(now - age)}};
        };
        client.selectConversation(peer, QStringLiteral("Fixture Highlight"), QString());
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{message("9901", peer, 1500000, "Fixture peer message"),
                       message("9902", QStringLiteral("0"), 1000000, "Fixture own message"),
                       message("9903", peer, 500000, "Fixture unselected peer")}, false, true);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 720));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [&](const QString& id) -> Zalos::Core::Paint::MessageRowItem* {
            for (QQuickItem* child : list->property("contentItem").value<QQuickItem*>()->childItems()) {
                if (child->property("msgId").toString() == id)
                    return qobject_cast<Zalos::Core::Paint::MessageRowItem*>(child);
            }
            return nullptr;
        };
        const auto press = [&](const QString& id, Qt::KeyboardModifiers modifiers) {
            auto* row = rowOf(id);
            QVERIFY(row != nullptr);
            QTest::mouseClick(window, Qt::LeftButton, modifiers, row->mapToScene(QPointF(row->width() / 2, 20)).toPoint());
        };
        const auto countLabel = [&]() { return findVisible(window->contentItem(), QStringLiteral("messageSelectionCount")); };
        const auto cancelButton = [&]() { return findVisible(window->contentItem(), QStringLiteral("selectionCancelButton")); };

        auto* initialPeerRow = rowOf(QStringLiteral("9901"));
        QVERIFY(initialPeerRow != nullptr);
        const qreal plainBubbleLeft = initialPeerRow->layoutParts().bubble.left();

        press(QStringLiteral("9901"), Qt::ControlModifier);
        QTRY_VERIFY(countLabel() != nullptr);
        QCOMPARE(countLabel()->property("text").toString(), QString::fromUtf8("Đã chọn 1/100"));
        press(QStringLiteral("9901"), Qt::NoModifier);
        QTRY_COMPARE(countLabel()->property("text").toString(), QString::fromUtf8("Đã chọn 0/100"));
        QQuickItem* copyButton = findVisible(window->contentItem(), QStringLiteral("selectionCopyButton"));
        QVERIFY(copyButton != nullptr && cancelButton() != nullptr);
        TestSupport::waitForUiSettled(window, 400);
        QTRY_VERIFY(cancelButton()->x() >= countLabel()->x() + countLabel()->width());
        QTRY_VERIFY(cancelButton()->x() + cancelButton()->width() <= copyButton->x());
        press(QStringLiteral("9901"), Qt::NoModifier);
        press(QStringLiteral("9902"), Qt::NoModifier);
        QTRY_COMPARE(countLabel()->property("text").toString(), QString::fromUtf8("Đã chọn 2/100"));

        auto* peerRow = rowOf(QStringLiteral("9901"));
        auto* ownRow = rowOf(QStringLiteral("9902"));
        QVERIFY(peerRow != nullptr && ownRow != nullptr);
        QVERIFY(peerRow->avatar() != nullptr);
        QVERIFY2(peerRow->avatar()->x() >= 40.0, qPrintable(QString::number(peerRow->avatar()->x())));
        QVERIFY2(peerRow->layoutParts().bubble.left() >= plainBubbleLeft + 20.0,
                 qPrintable(QString::number(peerRow->layoutParts().bubble.left()) + " vs " + QString::number(plainBubbleLeft)));

        const auto nearColor = [](const QColor& a, const QColor& b, int tol = 8) {
            return qAbs(a.red() - b.red()) <= tol && qAbs(a.green() - b.green()) <= tol && qAbs(a.blue() - b.blue()) <= tol;
        };
        const auto verifyTheme = [&](bool dark, const char* shotName) {
            themeMgr.setThemeMode(dark ? ThemeManager::ZaloDark : ThemeManager::ZaloLight);
            themeMgr.setDarkMode(dark);
            TestSupport::waitForUiSettled(window, 400);
            const QImage frame = window->grabWindow();
            QVERIFY(!frame.isNull());
            if (qEnvironmentVariableIsSet("ZALOS_SAVE_SEL_SHOTS")) {
                const QString dir = qEnvironmentVariable("ZALOS_BUILD_DIR", QStringLiteral("."));
                frame.save(dir + QLatin1Char('/') + QString::fromLatin1(shotName));
            }
            const qreal dpr = frame.devicePixelRatio() > 0.0 ? frame.devicePixelRatio() : 1.0;
            const auto pixelAt = [&](const QQuickItem* item, const QPointF& local) {
                const QPointF scene = item->mapToScene(local);
                return frame.pixelColor(qRound(scene.x() * dpr), qRound(scene.y() * dpr));
            };
            const QColor chatBg = themeMgr.chatBackgroundColor();
            const QRectF peerBubble = peerRow->layoutParts().bubble;
            const QRectF ownBubble = ownRow->layoutParts().bubble;
            const QColor peerOutside = pixelAt(peerRow, QPointF(peerRow->width() - 40.0, peerBubble.center().y()));
            const QColor ownOutside = pixelAt(ownRow, QPointF(ownBubble.left() - 180.0, ownBubble.center().y()));
            QVERIFY2(nearColor(peerOutside, chatBg), qPrintable(peerOutside.name() + " vs " + chatBg.name()));
            QVERIFY2(nearColor(ownOutside, chatBg), qPrintable(ownOutside.name() + " vs " + chatBg.name()));
            const QColor peerInside = pixelAt(peerRow, QPointF(peerBubble.left() + 4.0, peerBubble.top() + 4.0));
            const QColor ownInside = pixelAt(ownRow, QPointF(ownBubble.left() + 4.0, ownBubble.top() + 4.0));
            QVERIFY2(!nearColor(peerInside, themeMgr.chatBubbleTheir(), 4),
                     qPrintable(peerInside.name() + " vs " + themeMgr.chatBubbleTheir().name()));
            QVERIFY2(!nearColor(ownInside, themeMgr.chatBubbleMine(), 4),
                     qPrintable(ownInside.name() + " vs " + themeMgr.chatBubbleMine().name()));
        };
        verifyTheme(false, "sel_light.png");
        verifyTheme(true, "sel_dark.png");

        QVERIFY(cancelButton() != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          cancelButton()->mapToScene(QPointF(cancelButton()->width() / 2.0, cancelButton()->height() / 2.0)).toPoint());
        QTRY_VERIFY(countLabel() == nullptr);
        QVERIFY(!peerRow->property("selectionMode").toBool());
        QCOMPARE(peerRow->layoutParts().bubble.left(), plainBubbleLeft);
        TestSupport::waitForUiSettled(window, 400);
        const QImage afterCancel = window->grabWindow();
        QVERIFY(!afterCancel.isNull());
        const qreal afterDpr = afterCancel.devicePixelRatio() > 0.0 ? afterCancel.devicePixelRatio() : 1.0;
        const auto afterPixel = [&](const QQuickItem* item, const QPointF& local) {
            const QPointF scene = item->mapToScene(local);
            return afterCancel.pixelColor(qRound(scene.x() * afterDpr), qRound(scene.y() * afterDpr));
        };
        const QColor bg = themeMgr.chatBackgroundColor();
        const QColor peerTick = afterPixel(peerRow, QPointF(13.0, peerRow->layoutParts().bubble.center().y()));
        const QColor ownTick = afterPixel(ownRow, QPointF(22.0, ownRow->layoutParts().bubble.center().y()));
        QVERIFY2(nearColor(peerTick, bg), qPrintable(peerTick.name() + " vs " + bg.name()));
        QVERIFY2(nearColor(ownTick, bg), qPrintable(ownTick.name() + " vs " + bg.name()));
    }

    void testSelectionCancelClearsTicksOnNewlyCreatedRows() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        const QString owner = QStringLiteral("u-nt-owner");
        const QString peer = QStringLiteral("u-nt-peer");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setThemeMode(ThemeManager::ZaloLight);
        themeMgr.setDarkMode(false);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonArray batch;
        for (int i = 0; i < 40; ++i) {
            const bool mine = (i % 2) == 1;
            const QString id = QString::number(88000 + i);
            batch.append(QJsonObject{{"msgId", id}, {"cliMsgId", id},
                                     {"uidFrom", mine ? QStringLiteral("0") : peer},
                                     {"idTo", mine ? peer : QStringLiteral("0")}, {"msgType", "webchat"},
                                     {"content", mine ? QStringLiteral("Fixture own %1").arg(i) : QStringLiteral("Fixture peer %1").arg(i)},
                                     {"ts", QString::number(now - qint64(40 - i) * 60000)}});
        }
        client.selectConversation(peer, QStringLiteral("Fixture New Rows"), QString());
        emit client.apiClient()->session()->messagesReceived(batch, false, true);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 720));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [&](const QString& id) -> Zalos::Core::Paint::MessageRowItem* {
            for (QQuickItem* child : list->property("contentItem").value<QQuickItem*>()->childItems()) {
                if (child->property("msgId").toString() == id)
                    return qobject_cast<Zalos::Core::Paint::MessageRowItem*>(child);
            }
            return nullptr;
        };
        const auto press = [&](const QString& id, Qt::KeyboardModifiers modifiers) {
            auto* row = rowOf(id);
            QVERIFY(row != nullptr);
            const QPoint pt = row->mapToScene(QPointF(row->width() / 2.0, row->layoutParts().bubble.center().y())).toPoint();
            QTest::mouseClick(window, Qt::LeftButton, modifiers, pt);
        };
        const auto cancelButton = [&]() { return findVisible(window->contentItem(), QStringLiteral("selectionCancelButton")); };

        QVERIFY(rowOf(QStringLiteral("88002")) == nullptr);
        press(QStringLiteral("88039"), Qt::ControlModifier);
        QTRY_VERIFY(cancelButton() != nullptr);

        list->setProperty("contentY", list->property("originY").toDouble());
        TestSupport::waitForUiSettled(window, 400);
        QTRY_VERIFY(rowOf(QStringLiteral("88002")) != nullptr && rowOf(QStringLiteral("88003")) != nullptr);
        QTRY_VERIFY(rowOf(QStringLiteral("88004")) != nullptr);

        press(QStringLiteral("88002"), Qt::NoModifier);
        press(QStringLiteral("88003"), Qt::NoModifier);
        auto* peerRow = rowOf(QStringLiteral("88002"));
        auto* ownRow = rowOf(QStringLiteral("88003"));
        auto* otherPeerRow = rowOf(QStringLiteral("88004"));
        QTRY_VERIFY(peerRow->property("selected").toBool() && ownRow->property("selected").toBool());
        QVERIFY(!otherPeerRow->property("selected").toBool());
        QVERIFY(peerRow->property("selectionMode").toBool());

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          cancelButton()->mapToScene(QPointF(cancelButton()->width() / 2.0, cancelButton()->height() / 2.0)).toPoint());
        QTRY_VERIFY(cancelButton() == nullptr);
        TestSupport::waitForUiSettled(window, 400);

        const auto nearColor = [](const QColor& a, const QColor& b, int tol = 8) {
            return qAbs(a.red() - b.red()) <= tol && qAbs(a.green() - b.green()) <= tol && qAbs(a.blue() - b.blue()) <= tol;
        };
        const QImage frame = window->grabWindow();
        QVERIFY(!frame.isNull());
        const qreal dpr = frame.devicePixelRatio() > 0.0 ? frame.devicePixelRatio() : 1.0;
        const auto pixelAt = [&](const QQuickItem* item, const QPointF& local) {
            const QPointF scene = item->mapToScene(local);
            return frame.pixelColor(qRound(scene.x() * dpr), qRound(scene.y() * dpr));
        };
        const QColor bg = themeMgr.chatBackgroundColor();
        for (auto* row : {peerRow, ownRow, otherPeerRow}) {
            QVERIFY(!row->property("selectionMode").toBool());
            QVERIFY(!row->property("selected").toBool());
            const qreal probeX = row->isMine() ? 22.0 : 13.0;
            const QColor tick = pixelAt(row, QPointF(probeX, row->layoutParts().bubble.center().y()));
            QVERIFY2(nearColor(tick, bg), qPrintable(row->msgId() + ": " + tick.name() + " vs " + bg.name()));
        }
        if (peerRow->avatar()) QVERIFY2(peerRow->avatar()->x() <= 20.0, qPrintable(QString::number(peerRow->avatar()->x())));
        if (otherPeerRow->avatar()) QVERIFY2(otherPeerRow->avatar()->x() <= 20.0, qPrintable(QString::number(otherPeerRow->avatar()->x())));
    }

    void testMessageRemovalForgetsTheAccountOnLogout() {
        const QString owner = QStringLiteral("u-rm-owner");
        const QString peer = QStringLiteral("u-rm-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        const QString undoPath = QStringLiteral("/api/message/undo");
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(undoPath) && !r.target.contains(QStringLiteral("/api/message/delete")))
                return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto own = [&](const char* id, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", "fixture own words"}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{own("9961", 5000), own("9962", 4000), own("9963", 3000)}, false, false);
        client.selectConversation(peer, QString(), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();
        auto* conversations = client.conversationModel();

        removal->recallMessage(QStringLiteral("9961"));
        QCOMPARE(removal->pendingRecallMessage(), QStringLiteral("9961"));
        removal->undoRecallMessage();
        QVERIFY(removal->pendingRecallMessage().isEmpty());
        QCOMPARE(api.count(undoPath), 0);
        QVERIFY(!messages->message(peer, QStringLiteral("9961")).isRecalled);

        removal->recallMessage(QStringLiteral("9961"));
        removal->commitPendingRecall();
        QTRY_VERIFY(messages->message(peer, QStringLiteral("9961")).isRecalled);
        QCOMPARE(api.count(undoPath), 1);

        hold = true;
        removal->deleteMessageForMe(QStringLiteral("9963"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        QVERIFY(!messages->contains(peer, QStringLiteral("9963")));
        removal->undoDeleteMessages();
        QCOMPARE(removal->pendingMessageDeleteCount(), 0);
        QVERIFY(messages->contains(peer, QStringLiteral("9963")));
        QCOMPARE(api.held(), 0);

        removal->deleteMessageForMe(QStringLiteral("9963"));
        removal->commitPendingMessageDeletes();
        removal->deleteMessageForMe(QStringLiteral("9963"));
        removal->commitPendingMessageDeletes();
        QTRY_COMPARE(api.held(), 1);
        for (const char* id : {"u-rm-a", "u-rm-b"}) {
            ConversationItem item;
            item.id = QString::fromLatin1(id);
            item.name = QStringLiteral("Fixture");
            conversations->upsertConversation(item);
        }
        removal->stageConversationDeletes({QStringLiteral("u-rm-a"), QStringLiteral("u-rm-b")});
        QCOMPARE(removal->pendingDeleteCount(), 2);
        removal->recallMessage(QStringLiteral("9962"));
        QCOMPARE(removal->pendingRecallMessage(), QStringLiteral("9962"));

        QSignalSpy recallChanged(removal, &MessageRemoval::pendingRecallChanged);
        QSignalSpy deleteChanged(removal, &MessageRemoval::pendingDeleteChanged);
        QSignalSpy recalled(removal, &MessageRemoval::recalled);
        QSignalSpy removed(removal, &MessageRemoval::removed);
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.logout();
        QCOMPARE(recallChanged.count(), 1);
        QCOMPARE(deleteChanged.count(), 1);
        QVERIFY(removal->pendingRecallMessage().isEmpty());
        QVERIFY(removal->pendingDeleteConversation().isEmpty());
        QCOMPARE(removal->pendingDeleteCount(), 0);
        QTRY_COMPARE(api.count(undoPath), 2);
        QTRY_COMPARE(api.held(), 2);

        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTest::qWait(200);
        QCOMPARE(recalled.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(api.count(QStringLiteral("deleteconver")), 0);
        removal->undoDeleteConversation();
        QVERIFY(!conversations->contains(QStringLiteral("u-rm-a")));
        for (const auto& shown : std::as_const(notices)) {
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("thu hồi")));
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("xóa được tin nhắn")));
        }
    }

    void testRefusedConversationDeleteComesBack() {
        const QString peer = QStringLiteral("u-rf-peer");
        TestSupport::LoopbackApi api;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-rf-owner"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-rf-owner")));
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "9971"}, {"cliMsgId", "9971"}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                        {"content", "fixture words"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Refused"), QString());
        auto* conversations = client.conversationModel();
        QVERIFY(conversations->contains(peer));

        client.removal()->deleteConversationWithUndo(peer);
        QVERIFY(!conversations->contains(peer));
        QVERIFY(client.currentConversationId().isEmpty());
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.removal()->commitPendingDelete();
        QCOMPARE(client.removal()->pendingDeleteCount(), 0);
        QTRY_VERIFY(conversations->contains(peer));
        QCOMPARE(api.count(QStringLiteral("deleteconver")), 1);
        QVERIFY(notices.count() >= 1);
        QVERIFY(client.messageModel()->contains(peer, QStringLiteral("9971")));
    }

    void testSharedItemsMergeServerMedia() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/mediastore/preview"))) return TestSupport::jsonEnvelope(1);
            auto entry = [](const char* id, const char* url, qint64 ts) {
                return QJsonObject{{"type", "file"}, {"msgId", id}, {"url", url}, {"file_name", id}, {"created_time", ts}};
            };
            return TestSupport::jsonEnvelope(0, QJsonObject{{"items", QJsonArray{
                entry("s-old", "https://example.org/old", 1700000001000LL),
                entry("l-2", "https://example.org/other", 1700000009000LL),
                entry("s-copy", "https://example.org/local-1", 1700000009000LL),
                entry("s-new", "https://example.org/new", 1700000005000LL),
                entry("s-tie", "https://example.org/tie", 1700000004000LL)}}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        QJsonObject services = info.value("zpw_service_map_v3").toObject();
        services.insert("media_store", QJsonArray{api.baseUrl()});
        info.insert("zpw_service_map_v3", services);
        client.apiClient()->session()->setLoginInfoForTesting(info);
        client.selectConversation(QStringLiteral("u-shared"), QStringLiteral("Fixture Shared"), QString());

        QVector<MessageItem> local;
        for (int i = 1; i <= 2; ++i) {
            MessageItem file;
            file.id = QStringLiteral("l-%1").arg(i);
            file.setMessageType(MessageType::File);
            file.setHref(QStringLiteral("https://example.org/local-%1").arg(i));
            file.ts = 1700000000000LL + i * 2000;
            local.append(file);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-shared"), local);

        auto* shared = client.sharedMedia();
        QSignalSpy updated(shared, &SharedMedia::updated);
        shared->fetch(QStringLiteral("u-shared"));
        QTRY_COMPARE_WITH_TIMEOUT(updated.count(), 1, 3000);

        auto ids = [shared](int limit) {
            QStringList out;
            for (const SharedItem& row : shared->items(QStringLiteral("u-shared"), SharedKind::File, limit)) out << row.id;
            return out;
        };
        QCOMPARE(ids(60), (QStringList{"s-new", "l-2", "s-tie", "l-1", "s-old"}));
        QCOMPARE(ids(3), (QStringList{"l-2", "l-1", "s-old"}));
    }

    void testMyDocumentsRowsPerKind() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString savedLanguage = client.appLanguage();
        const auto restoreLanguage = qScopeGuard([&]() { client.setAppLanguage(savedLanguage); });
        client.setAppLanguage(QStringLiteral("en"));
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{{"uid", "u-me"}, {"send2me_id", "u-docs"}});
        const QString cloud = client.myCloudId();
        QCOMPARE(cloud, QStringLiteral("u-docs"));
        client.selectConversation(cloud, QStringLiteral("Fixture Documents"), QString());

        QVector<MessageItem> items;
        const auto add = [&items](const char* id, const char* type, const QString& text, const char* href, const char* media) {
            MessageItem item;
            item.id = QString::fromLatin1(id);
            item.setMessageType(QString::fromLatin1(type));
            item.text = text;
            item.setHref(QString::fromLatin1(href));
            item.setMediaUrl(QString::fromLatin1(media));
            item.senderId = QStringLiteral("u-me");
            item.isMine = true;
            item.ts = 1700000000000LL + items.size() * 1000;
            items.append(item);
        };
        add("k1", "video", QString(), "https://example.org/v.mp4", "https://example.org/v.jpg");
        add("k2", "image", QStringLiteral("see https://example.org/caption."), "", "https://example.org/i.jpg");
        add("k3", "image", QString(), "", "");
        add("k4", "location", QStringLiteral("Fixture Place"), "https://example.org/map", "");
        add("k5", "bankcard", QString(), "", "");
        items.last().insertExtra(QStringLiteral("binBank"), 970400);
        add("k6", "voice", QString(), "https://example.org/a.m4a", "");
        add("k7", "voice", QStringLiteral("Fixture Silent"), "", "");
        add("k8", "link", QString(), "https://example.org/page", "");
        add("k9", "text", QStringLiteral("(http://example.org/y)"), "", "");
        add("k10", "text", QStringLiteral("no address here"), "", "");
        add("k11", "file", QStringLiteral("report.pdf"), "https://example.org/report", "");
        items.last().setFileSize(70);
        client.messageModel()->mergeMessages(cloud, items);

        const auto* shared = client.sharedMedia();
        const auto ids = [shared](const char* kind) {
            QStringList out;
            for (const SharedItem& row : shared->cloudItems(QString::fromLatin1(kind))) out << row.id;
            return out;
        };
        QCOMPARE(ids("media"), QStringList{"k2"});
        QCOMPARE(ids("video"), QStringList{"k1"});
        QCOMPARE(ids("file"), QStringList{"k11"});
        QCOMPARE(ids("link"), (QStringList{"k9", "k8", "k2"}));
        QCOMPARE(ids("voice"), QStringList{"k6"});
        QCOMPARE(ids("map"), QStringList{"k4"});
        QCOMPARE(ids("bank"), QStringList{"k5"});
        QCOMPARE(ids("all"), (QStringList{"k11", "k9", "k8", "k6", "k5", "k4", "k2", "k2", "k1"}));

        const SharedItem video = shared->cloudItems(QStringLiteral("video")).value(0);
        QCOMPARE(video.title, QStringLiteral("Video"));
        QCOMPARE(video.url, QStringLiteral("https://example.org/v.mp4"));
        QCOMPARE(video.thumb, QStringLiteral("https://example.org/v.jpg"));
        QCOMPARE(shared->cloudItems(QStringLiteral("media")).value(0).title, QStringLiteral("Photo"));
        QCOMPARE(shared->cloudItems(QStringLiteral("link")).value(0).url, QStringLiteral("http://example.org/y"));
        QCOMPARE(shared->cloudItems(QStringLiteral("bank")).value(0).binBank, 970400);
        QCOMPARE(shared->cloudSummary().value(QStringLiteral("mediaCount")).toInt(), 2);
        QCOMPARE(shared->cloudSummary().value(QStringLiteral("fileBytes")).toDouble(), 70.0);
    }

    void testSharedMediaForgetsTheAccountOnLogout() {
        const QString peer = QStringLiteral("u-sm-peer");
        const QByteArray listed = TestSupport::jsonEnvelope(0, QJsonObject{{"items", QJsonArray{
            QJsonObject{{"type", "file"}, {"msgId", "s-1"}, {"url", "https://example.org/one"}, {"file_name", "fixture"},
                        {"created_time", 1700000001000LL}}}}});
        bool hold = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/mediastore/preview"))) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : listed;
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-sm-owner"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-sm-owner"));
        QJsonObject services = info.value("zpw_service_map_v3").toObject();
        services.insert("media_store", QJsonArray{api.baseUrl()});
        info.insert("zpw_service_map_v3", services);
        client.apiClient()->session()->setLoginInfoForTesting(info);
        auto* shared = client.sharedMedia();
        QSignalSpy updated(shared, &SharedMedia::updated);
        shared->fetch(peer);
        QTRY_COMPARE(updated.count(), 1);
        QCOMPARE(shared->items(peer, SharedKind::File).size(), 1);
        shared->fetch(peer);
        QTest::qWait(100);
        QCOMPARE(api.count(QStringLiteral("mediastore/preview")), 1);
        shared->forget(peer);
        shared->fetch(peer);
        QTRY_COMPARE(updated.count(), 2);

        hold = true;
        shared->fetch(QStringLiteral("u-sm-other"));
        QTRY_COMPARE(api.held(), 1);
        client.logout();
        QVERIFY(shared->items(peer, SharedKind::File).isEmpty());
        api.answerHeld(listed);
        QTest::qWait(200);
        QCOMPARE(updated.count(), 2);
        QVERIFY(shared->items(QStringLiteral("u-sm-other"), SharedKind::File).isEmpty());
    }

    void testPeopleSearchKeepsCollatedTopHits() {
        using Zalos::Core::Models::MessageSearchModel;
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QSet<QString> friends;
        for (int i = 0; i < 40; ++i) {
            const QString uid = QStringLiteral("u-people-%1").arg(i);
            client.setUserForTesting(uid, QStringLiteral("Fixture Bạn %1").arg((i * 7) % 40, 2, 10, QLatin1Char('0')), QString());
            friends.insert(uid);
        }
        client.setFriendsForTesting(friends);
        client.setGroupForTesting(QStringLiteral("g-people"), QStringLiteral("Fixture Bạn Nhóm"), QString());

        auto* people = client.peopleSearch();
        auto search = [people](const QString& query) {
            people->setQuery(query);
            people->runNow();
            QStringList out;
            for (int row = 0; row < people->count(); ++row)
                out << people->data(people->index(row), MessageSearchModel::ConvNameRole).toString();
            return out;
        };
        QStringList expected{QStringLiteral("Fixture Bạn Nhóm")};
        for (int i = 0; i < 29; ++i) expected << QStringLiteral("Fixture Bạn %1").arg(i, 2, 10, QLatin1Char('0'));
        QCOMPARE(search(QStringLiteral("ban")), expected);
        QCOMPARE(search(QStringLiteral("ban")), expected);

        client.setUserForTesting(QStringLiteral("u-people-0"), QStringLiteral("Fixture Đổi Tên"), QString());
        QCOMPARE(search(QStringLiteral("doi ten")), QStringList{QStringLiteral("Fixture Đổi Tên")});
        QVERIFY(search(QStringLiteral("ban 00")).isEmpty());
    }

    void testSharedItemsAndPollDetail() {
        MessageModel model;
        MessageItem photo; photo.id = "1"; photo.setMessageType(MessageType::Image); photo.setMediaUrl("https://example.org/p.jpg"); photo.ts = 1;
        MessageItem file; file.id = "2"; file.setMessageType(MessageType::File); file.text = "a.pdf"; file.setHref("https://example.org/a.pdf"); file.ts = 2;
        MessageItem text; text.id = "3"; text.text = "see https://example.org/x."; text.ts = 3;
        MessageItem poll; poll.id = "4"; poll.setMessageType(MessageType::Poll); poll.setPollData({{"poll_id", 7}}); poll.ts = 4;
        model.mergeMessages("c", {photo, file, text, poll});
        model.loadConversation("c");
        model.setPollData(7, {{"poll_id", 7}, {"question", "Fixture?"}, {"loaded", true}, {"num_vote", 2}});
        const QModelIndex i = model.index(3);
        QCOMPARE(model.data(i, MessageModel::PollDataRole).toMap().value("num_vote").toInt(), 2);
        QCOMPARE(model.data(i, MessageModel::TextRole).toString(), QString("Fixture?"));
    }

    void testCorrectedSenderShowsOnLoadedMessage() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-cs-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-cs-owner");
        const QJsonObject msg{{"msgId", "8601"}, {"cliMsgId", "8601"}, {"uidFrom", "u-cs-wrong"}, {"idTo", "g-cs"},
                              {"msgType", "webchat"}, {"content", "fixture"}, {"ts", "1700000000000"}};
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg}, true, false);
        selectConversationSettled(client, "g-cs", "Group", "");
        QCOMPARE(client.messageModel()->message("g-cs", "8601").senderId, QStringLiteral("u-cs-wrong"));
        QCOMPARE(client.applyCorrectedSenders({{"8601", "u-cs-right"}}), 1);
        QCOMPARE(client.messageModel()->message("g-cs", "8601").senderId, QStringLiteral("u-cs-right"));
    }

    void testFriendAcceptedSystemMessage() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setAppLanguage(QStringLiteral("vi"));

        const QJsonObject actionListMsg{
            {"msgId", "m-fr-1"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000001000"},
            {"msgType", "webchat"},
            {"content", QJsonObject{
                {"action", "msginfo.actionlist"},
                {"title", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")},
                {"params", QJsonObject{
                    {"msg", QJsonObject{
                        {"vi", QString::fromUtf8("Bạn vừa kết bạn với %1$s")},
                        {"en", "You just became friends with %1$s"}}},
                    {"highLightsV2", QJsonArray{QJsonObject{{"type", 0}, {"uid", "u-andy"}, {"dpn", "Andy Tran"}}}}
                }}
            }}
        };
        const auto item1 = client.toMessageItemForTesting(actionListMsg, false);
        QCOMPARE(item1.messageType(), QStringLiteral("system"));
        QCOMPARE(item1.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        const QJsonObject webContentNoType9{
            {"msgId", "m-fr-2"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000002000"},
            {"msgType", "chat.webcontent"},
            {"content", QJsonObject{
                {"title", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")},
                {"params", QJsonObject{
                    {"type", 1},
                    {"customMsg", QJsonObject{
                        {"msg", QJsonObject{{"vi", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")}}}
                    }}
                }}
            }}
        };
        const auto item2 = client.toMessageItemForTesting(webContentNoType9, false);
        QCOMPARE(item2.messageType(), QStringLiteral("system"));
        QCOMPARE(item2.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        const QJsonObject plainFriendMsg{
            {"msgId", "m-fr-3"},
            {"uidFrom", "u-andy"},
            {"idTo", "u-me"},
            {"ts", "1700000003000"},
            {"msgType", "webchat"},
            {"content", QString::fromUtf8("Bạn vừa kết bạn với Andy Tran")}
        };
        const auto item3 = client.toMessageItemForTesting(plainFriendMsg, false);
        QCOMPARE(item3.messageType(), QStringLiteral("system"));
        QCOMPARE(item3.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        ZaloOfflineStore store;
        store.bindOwner(QStringLiteral("u-me"));
        store.clearCache();
        store.bindOwner(QStringLiteral("u-me"));
        Zalos::Core::Models::MessageItem stale;
        stale.id = QStringLiteral("m-fr-1");
        stale.senderId = QStringLiteral("u-andy");
        stale.setMessageType(MessageType::Text);
        stale.text = QString::fromUtf8("Bạn vừa kết bạn với Andy Tran");
        stale.ts = 1700000001000LL;
        QVERIFY(store.saveMessage(QStringLiteral("u-andy"), stale, actionListMsg));
        store.setMetaValue(QStringLiteral("parse_version"), QStringLiteral("7"));

        qint64 cursor = 0;
        QSet<QString> touched;
        const bool more = store.reparseStoredChunk(
            [&](const QJsonObject& raw, bool isGroup, Zalos::Core::Models::MessageItem* out) {
                *out = client.toMessageItemForTesting(raw, isGroup);
                return true;
            },
            cursor, 50, touched);
        QVERIFY(!more);
        QVERIFY(touched.contains(QStringLiteral("u-andy")));
        const auto reloaded = store.loadMessages(QStringLiteral("u-andy"), nullptr, 10);
        QCOMPARE(reloaded.size(), 1);
        QCOMPARE(reloaded.first().messageType(), QStringLiteral("system"));
    }

    void testPhotoShareNoUrlLeak() {
        using Zalos::Core::sanitizeMediaCaption;
        const QString cdnUrl = QStringLiteral("https://f1-zpg-r.zdn.vn/12345/photo.jpg");
        QCOMPARE(sanitizeMediaCaption(cdnUrl, {cdnUrl}), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("www.example.com/pic.jpg")), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("f2-zpg-r.zdn.vn/abc/img.png")), QString());
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("Chuyến đi vui\n") + cdnUrl, {cdnUrl}),
                 QStringLiteral("Chuyến đi vui"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("[Hình ảnh]")), QString());

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        const QJsonObject pcRec{
            {"msgType", 2},
            {"clientId", 101},
            {"globalMsgId", "555"},
            {"sendTime", 1700000005000LL},
            {"senderUid", "u-peer"},
            {"message", QJsonObject{
                {"title", cdnUrl},
                {"description", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")},
                {"href", cdnUrl},
                {"thumb", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")}
            }}
        };
        const QJsonObject wire = Zalos::Core::Offline::PcBackup::toWire(pcRec);
        QCOMPARE(wire.value(QStringLiteral("msgType")).toString(), QStringLiteral("chat.photo"));
        const auto storedItem = client.toMessageItemForTesting(wire, false);
        QCOMPARE(storedItem.messageType(), QStringLiteral("image"));
        QCOMPARE(storedItem.text, QString());

        const QJsonObject rawPhoto{
            {"msgId", "m-photo-1"},
            {"uidFrom", "u-peer"},
            {"idTo", "u-me"},
            {"ts", "1700000006000"},
            {"msgType", "chat.photo"},
            {"content", QJsonObject{
                {"title", cdnUrl},
                {"description", QStringLiteral("f1-zpg-r.zdn.vn/12345/photo.jpg")},
                {"href", cdnUrl},
                {"thumb", QStringLiteral("https://b1-zpg-r.zdn.vn/12345/thumb.jpg")}
            }}
        };
        const auto parsedPhoto = client.toMessageItemForTesting(rawPhoto, false);
        QCOMPARE(parsedPhoto.messageType(), QStringLiteral("image"));
        QCOMPARE(parsedPhoto.text, QString());

        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Models::MessageModel;
        MessageModel model;
        MessageItem polluted1;
        polluted1.id = QStringLiteral("p-1");
        polluted1.senderId = QStringLiteral("u-peer");
        polluted1.setMessageType(MessageType::Image);
        polluted1.setMediaUrl(cdnUrl);
        polluted1.setHref(cdnUrl);
        polluted1.text = cdnUrl;
        polluted1.ts = 1700000007000LL;
        MessageItem polluted2 = polluted1;
        polluted2.id = QStringLiteral("p-2");
        polluted2.text = QString();
        polluted2.ts = 1700000008000LL;
        model.loadConversation(QStringLiteral("u-peer"));
        model.mergeMessages(QStringLiteral("u-peer"), {polluted1, polluted2});
        QCOMPARE(model.data(model.index(0), MessageModel::TextRole).toString(), QString());
        QCOMPARE(model.data(model.index(0), MessageModel::RichTextRole).toString(), QString());
        QCOMPARE(model.data(model.index(0), MessageModel::MediaRunRole).toList().size(), 2);

        client.selectConversation(QStringLiteral("u-peer"), QStringLiteral("Peer"), QString());
        polluted1.setMediaUrl(QStringLiteral("http://127.0.0.1:9/photo.jpg"));
        polluted1.setHref(polluted1.mediaUrl());
        client.messageModel()->mergeMessages(QStringLiteral("u-peer"), {polluted1});
        QSignalSpy fwdSpy(&client, &ZaloClient::forwardResult);
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("p-1"));
        QTRY_VERIFY_WITH_TIMEOUT(fwdSpy.count() >= 1, 3000);
        QCOMPARE(fwdSpy.last().at(1).toBool(), false);
        client.selectConversation(QStringLiteral("u-target"), QStringLiteral("Target"), QString());
        const int targetRows = client.messageModel()->rowCount();
        if (targetRows > 0) {
            const QModelIndex lastIdx = client.messageModel()->index(targetRows - 1);
            QCOMPARE(client.messageModel()->data(lastIdx, MessageModel::StatusRole).toString(), QStringLiteral("failed"));
            QVERIFY(client.messageModel()->data(lastIdx, MessageModel::MessageTypeRole).toString() != QStringLiteral("text"));
        }

        const QString androidPath = QStringLiteral(
            "/storage/emulated/0/Android/data/com.zing.zalo/files/zalo/semicache/chat_small_file_dl/c793f4eb9608ffcb9ea38390a1305593.jpg");
        const QString iosPath = QStringLiteral(
            "/var/mobile/Containers/Data/Application/1234-ABCD/Library/Caches/zalo/photo.heic");
        const QString contentUri = QStringLiteral("content://media/external/images/media/12345");
        const QString winPath = QStringLiteral("C:\\Users\\Alice\\AppData\\Local\\ZaloPC\\cache\\img.png");

        QCOMPARE(sanitizeMediaCaption(androidPath), QString());
        QCOMPARE(sanitizeMediaCaption(iosPath), QString());
        QCOMPARE(sanitizeMediaCaption(contentUri), QString());
        QCOMPARE(sanitizeMediaCaption(winPath), QString());
        QCOMPARE(sanitizeMediaCaption(androidPath + QStringLiteral("\nBiên lai chuyển khoản")),
                 QStringLiteral("Biên lai chuyển khoản"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("Đi chơi 20/11/2026")),
                 QStringLiteral("Đi chơi 20/11/2026"));
        QCOMPARE(sanitizeMediaCaption(QStringLiteral("/help")), QStringLiteral("/help"));

        const QJsonObject phonePhoto{
            {"msgId", "m-photo-android"},
            {"uidFrom", "u-peer"},
            {"idTo", "u-me"},
            {"ts", "1700000009000"},
            {"msgType", "chat.photo"},
            {"content", QJsonObject{
                {"title", androidPath},
                {"href", cdnUrl},
                {"thumb", cdnUrl}
            }}
        };
        const auto parsedPhonePhoto = client.toMessageItemForTesting(phonePhoto, false);
        QCOMPARE(parsedPhonePhoto.messageType(), QStringLiteral("image"));
        QCOMPARE(parsedPhonePhoto.text, QString());

        MessageItem phoneCached = parsedPhonePhoto;
        phoneCached.text = androidPath;
        model.mergeMessages(QStringLiteral("u-peer"), {phoneCached});
        const int phoneRow = model.rowCount() - 1;
        QCOMPARE(model.data(model.index(phoneRow), MessageModel::TextRole).toString(), QString());
        QCOMPARE(model.data(model.index(phoneRow), MessageModel::RichTextRole).toString(), QString());

        const QJsonObject quotedPhonePhoto{
            {"msgId", "m-quote-android"},
            {"uidFrom", "u-me"},
            {"idTo", "u-peer"},
            {"ts", "1700000010000"},
            {"msgType", "webchat"},
            {"content", "Ok"},
            {"quote", QJsonObject{
                {"cliMsgType", 2},
                {"msg", androidPath},
                {"attach", QJsonObject{{"href", cdnUrl}, {"title", androidPath}}}
            }}
        };
        const auto parsedQuote = client.toMessageItemForTesting(quotedPhonePhoto, false);
        QVERIFY(!parsedQuote.quoteText().contains(QStringLiteral("/storage/emulated")));
        QVERIFY(parsedQuote.quoteText() == QStringLiteral("[Hình ảnh]") || parsedQuote.quoteText() == QStringLiteral("[Photo]"));
    }

    void testForwardAlbumMenuRow() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-fwd-menu"), QStringLiteral("Fixture Album"), QString());
        client.selectConversation(QStringLiteral("u-fwd-menu"), QStringLiteral("Fixture Album"), QString());
        QVector<Zalos::Core::Models::MessageItem> photos;
        for (int i = 0; i < 4; ++i) {
            Zalos::Core::Models::MessageItem photo;
            photo.id = QStringLiteral("99%1").arg(i);
            photo.senderId = QStringLiteral("u-fwd-menu");
            photo.setMessageType(MessageType::Image);
            photo.setMediaUrl(QStringLiteral("http://127.0.0.1:9/fixture-album-%1.png").arg(i));
            photo.setHref(photo.mediaUrl());
            photo.ts = 1700000000000LL + (i < 3 ? i * 1000 : 3600000);
            if (i < 3) photo.insertExtra(QStringLiteral("groupLayoutId"), QStringLiteral("L-menu"));
            photos.append(photo);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-fwd-menu"), photos);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 700));
        QVERIFY(window != nullptr);
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr, 3000);
        TestSupport::waitForUiSettled(window, 500);

        auto openMenu = [&](const QString& id) {
            const QVariant info = QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("text"), QString()},
                                              {QStringLiteral("isMine"), false}, {QStringLiteral("messageType"), QStringLiteral("image")},
                                              {QStringLiteral("url"), QStringLiteral("http://127.0.0.1:9/fixture-album-1.png")}};
            QMetaObject::invokeMethod(chatArea, "openMessageMenu", Q_ARG(QQuickItem*, chatArea), Q_ARG(QVariant, info),
                                      Q_ARG(double, 80.0), Q_ARG(double, 10.0));
            TestSupport::waitForUiSettled(window, 400);
        };
        auto shownItem = [window](const QString& name) -> QQuickItem* {
            return findVisible(window->contentItem(), name);
        };

        openMenu(QStringLiteral("991"));
        QQuickItem* albumRow = shownItem(QStringLiteral("menuForwardAlbumRow"));
        QVERIFY(albumRow != nullptr);
        QVERIFY(shownItem(QStringLiteral("menuForwardRow")) != nullptr);
        QCOMPARE(albumRow->property("label").toString(), QStringLiteral("Chuyển tiếp tất cả 3 ảnh"));
        QVERIFY(QMetaObject::invokeMethod(albumRow, "trigger"));
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("messages"));
        QCOMPARE(client.ui()->forwardSourceMsgIds(),
                 QStringList({QStringLiteral("990"), QStringLiteral("991"), QStringLiteral("992")}));
        client.ui()->closeForwardModal();
        TestSupport::waitForUiSettled(window, 400);

        openMenu(QStringLiteral("993"));
        QVERIFY(shownItem(QStringLiteral("menuForwardRow")) != nullptr);
        QVERIFY(shownItem(QStringLiteral("menuForwardAlbumRow")) == nullptr);
    }

    void testMessagesArePickedWithCtrlAndShift() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-pick"), QStringLiteral("Fixture Pick"), QString());
        QVector<MessageItem> items;
        const auto add = [&items](const QString& type, bool mine = false) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(77000 + items.size());
            m.cliMsgId = m.id;
            m.ts = QDateTime::currentMSecsSinceEpoch() - 6000000 + items.size() * 400000;
            m.timeStr = QStringLiteral("10:00");
            m.setMessageType(type);
            m.text = QStringLiteral("Fixture line");
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-pick");
            m.setStatus(mine ? MessageStatus::Sent : MessageStatus::None);
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("text"));
        add(QStringLiteral("text"), true);
        add(QStringLiteral("system"));
        add(QStringLiteral("text"));
        add(QStringLiteral("text"), true);
        add(QStringLiteral("text"));
        client.messageModel()->mergeMessages(QStringLiteral("u-pick"), items);
        client.selectConversation(QStringLiteral("u-pick"), QStringLiteral("Fixture Pick"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 1000));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [list](int id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->property("msgId").toString() == QString::number(id)) return row;
            return nullptr;
        };
        const auto press = [&](int id, Qt::KeyboardModifiers modifiers) {
            QQuickItem* row = rowOf(id);
            QVERIFY(row != nullptr);
            QTest::mouseClick(window, Qt::LeftButton, modifiers, row->mapToScene(QPointF(row->width() / 2, 20)).toPoint());
        };
        const auto picked = [&]() {
            QList<int> ids;
            for (int id = 77000; id < 77006; ++id)
                if (rowOf(id) && rowOf(id)->property("selected").toBool()) ids.append(id);
            return ids;
        };
        const auto active = [&]() { return rowOf(77000)->property("selectionMode").toBool(); };

        press(77001, Qt::NoModifier);
        QVERIFY(!active());
        press(77002, Qt::ControlModifier);
        QVERIFY(!active());
        press(77001, Qt::ControlModifier);
        QTRY_VERIFY(active());
        QCOMPARE(picked(), (QList<int>{77001}));
        press(77005, Qt::NoModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001, 77005}));
        press(77005, Qt::ControlModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001}));
        press(77001, Qt::ControlModifier);
        press(77001, Qt::ControlModifier);
        press(77004, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77001, 77003, 77004}));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!active());
        QVERIFY(picked().isEmpty());
        press(77003, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77003}));
        press(77000, Qt::ShiftModifier);
        QTRY_COMPARE(picked(), (QList<int>{77000, 77001, 77003}));
    }

    void testMessageRangeKeepsAlbumsWholeAndStopsAtTheLimit() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QVector<MessageItem> items;
        const auto add = [&items](const QString& type) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(66000 + items.size());
            m.cliMsgId = m.id;
            m.ts = 1700000000000 + items.size() * 1000;
            m.setMessageType(type);
            m.senderId = QStringLiteral("u-range");
            m.text = type == QLatin1String("text") ? QStringLiteral("Fixture") : QString();
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("text"));
        for (int i = 0; i < 3; ++i) {
            MessageItem& photo = add(QStringLiteral("image"));
            photo.setMediaUrl(QStringLiteral("https://example.invalid/%1.jpg").arg(i));
            photo.insertExtra(QStringLiteral("groupLayoutId"), QStringLiteral("L1"));
        }
        for (int i = 0; i < 150; ++i) add(QStringLiteral("text"));
        client.messageModel()->mergeMessages(QStringLiteral("u-range"), items);
        client.selectConversation(QStringLiteral("u-range"), QStringLiteral("Fixture Range"), QString());

        Zalos::Core::Views::MessageSelection picks;
        const auto has = [&picks](int id) { return picks.contains(QString::number(id)); };
        QSignalSpy notices(&client, &ZaloClient::notice);
        picks.toggle(QStringLiteral("66001"));
        QVERIFY(picks.selectionMode());
        QCOMPARE(picks.count(), 3);
        picks.toggle(QStringLiteral("66001"));
        QCOMPARE(picks.count(), 0);
        QVERIFY(picks.selectionMode());

        picks.toggle(QStringLiteral("66005"));
        picks.selectRangeTo(QStringLiteral("66001"));
        QCOMPARE(picks.count(), 5);
        QVERIFY(has(66001) && has(66002) && has(66003) && has(66004) && has(66005) && !has(66000));

        picks.exit();
        QVERIFY(!picks.selectionMode());
        QCOMPARE(notices.count(), 0);
        picks.toggle(QStringLiteral("66150"));
        picks.selectRangeTo(QStringLiteral("66000"));
        QCOMPARE(picks.count(), picks.limit());
        QCOMPARE(notices.count(), 1);
        QVERIFY(has(66150) && has(66051) && !has(66050));
        picks.toggle(QStringLiteral("66000"));
        QVERIFY(!has(66000));
        QCOMPARE(picks.count(), picks.limit());
        QCOMPARE(notices.count(), 2);
    }

    void testMenuRowDrawsItsPartsAndReactsToTheMouse() {
        ThemeManager themeMgr;
        themeMgr.setInterfaceScalePercent(90);
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        QQuickWindow window;
        window.resize(400, 200);
        window.setColor(QColor(0x40, 0x60, 0x80));
        Zalos::Core::Paint::MenuRowItem row;
        row.setParentItem(window.contentItem());
        row.setIcon(QStringLiteral("pin"));
        row.setLabel(QStringLiteral("Fixture label"));
        static_cast<QQmlParserStatus&>(row).componentComplete();
        const qreal plain = row.implicitWidth();
        QCOMPARE(row.implicitHeight(), 34.0);
        row.setShortcut(QStringLiteral("Ctrl+K"));
        row.setCheckable(true);
        row.setHasSubmenu(true);
        QVERIFY(row.implicitWidth() > plain + 14.0 + 16.0);
        row.setSize(QSizeF(row.implicitWidth() + 40.0, 34.0));
        const auto parts = row.layoutParts();
        const QList<QRectF> inOrder{parts.icon, parts.label, parts.shortcut, parts.check, parts.arrow};
        for (qsizetype i = 0; i < inOrder.size(); ++i) {
            QVERIFY2(!inOrder.at(i).isEmpty(), qPrintable(QString::number(i)));
            QVERIFY2(i == 0 || inOrder.at(i - 1).right() < inOrder.at(i).left(), qPrintable(QString::number(i)));
        }
        QCOMPARE(parts.arrow.right(), row.width() - 10.0);

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QSignalSpy triggered(&row, &Zalos::Core::Paint::MenuRowItem::triggered);
        QTest::mouseMove(&window, QPoint(30, 100));
        QTest::mouseMove(&window, QPoint(30, 15));
        QTRY_VERIFY(row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QCOMPARE(triggered.count(), 1);
        QTest::mouseClick(&window, Qt::RightButton, Qt::NoModifier, QPoint(30, 15));
        QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 150));
        QCOMPARE(triggered.count(), 1);
        row.setEnabled(false);
        QVERIFY(!row.hovered());
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, QPoint(30, 15));
        QCOMPARE(triggered.count(), 1);
        row.setEnabled(true);
        row.setPosition(QPointF(100.0, 80.0));
        QTest::mouseMove(&window, QPoint(5, 190));
        QTest::qWait(200);
        const auto inked = [&window](const QRect& area) {
            const QImage shot = window.grabWindow().convertToFormat(QImage::Format_RGB32);
            const QRgb empty = shot.pixel(5, 195);
            int count = 0;
            for (int y = area.top(); y <= area.bottom(); ++y)
                for (int x = area.left(); x <= area.right(); ++x) count += shot.pixel(x, y) != empty ? 1 : 0;
            return count;
        };
        const QRect inside(100, 80, 200, 34);
        const QRect corner(0, 0, 95, 75);
        QVERIFY(inked(inside) > 0);
        themeMgr.setDarkMode(!themeMgr.isDarkMode());
        row.setLabel(QStringLiteral("Fixture changed"));
        QTest::mouseMove(&window, QPoint(150, 95));
        QTRY_VERIFY(row.hovered());
        QTest::qWait(200);
        QVERIFY(inked(inside) > 200 * 30);
        QCOMPARE(inked(corner), 0);
    }

    void testDrawnMessagesAnswerTheMouse() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QVector<MessageItem> items;
        const auto add = [&items](const QString& text, bool mine) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(78000 + items.size());
            m.cliMsgId = m.id;
            m.ts = 1760000000000 + items.size() * 400000;
            m.timeStr = QStringLiteral("10:00");
            m.text = text;
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-peer");
            m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
            m.setStatus(mine ? MessageStatus::Sent : MessageStatus::None);
            items.append(m);
            return items.last();
        };
        add(QStringLiteral("Dòng chữ mẫu"), false);
        MessageItem& quoted = add(QStringLiteral("Trả lời"), false);
        quoted.setQuoteMsgId(QStringLiteral("78000"));
        quoted.setQuoteSender(QStringLiteral("Người mẫu"));
        quoted.setQuoteText(QStringLiteral("Dòng chữ mẫu"));
        add(QStringLiteral("https://example.invalid/duong-dan"), false);
        MessageItem& recalled = add(QStringLiteral("Đã gỡ"), true);
        recalled.isRecalled = true;
        recalled.insertExtra(QStringLiteral("recall"), QStringLiteral("undo"));
        add(QStringLiteral("Tin của tôi"), true);
        MessageItem& photo = add(QStringLiteral("Chú thích mẫu"), false);
        photo.setMessageType(MessageType::Image);
        photo.setMediaUrl(QStringLiteral("https://example.invalid/anh.jpg"));
        client.messageModel()->mergeMessages(QStringLiteral("g-mouse"), items);
        ConversationItem group;
        group.id = QStringLiteral("g-mouse");
        group.name = QStringLiteral("Nhóm mẫu");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});
        client.selectConversation(QStringLiteral("g-mouse"), QStringLiteral("Nhóm mẫu"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 1000));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [list](int id) -> QQuickItem* {
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->property("msgId").toString() == QString::number(id)) return row;
            return nullptr;
        };
        const auto findIn = [](QQuickItem* top, const auto& matches) -> QQuickItem* {
            QList<QQuickItem*> queue{top};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (matches(item)) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };
        const auto named = [&](QQuickItem* row, const QString& name) {
            return findIn(row, [&](QQuickItem* item) { return item->objectName() == name; });
        };
        for (int id = 78000; id < 78005; ++id) QVERIFY(rowOf(id) && rowOf(id)->property("drawn").toBool());
        const auto spot = [](QQuickItem* row, const char* box, QPointF inside) {
            return row->mapToScene(row->property(box).toRectF().topLeft() + inside).toPoint();
        };

        QQuickItem* first = rowOf(78000);
        QSignalSpy author(first, SIGNAL(authorClicked()));
        QTest::mouseClick(window, Qt::LeftButton, {}, first->mapToScene(QPointF(32, first->property("bubbleBox").toRectF().y())).toPoint());
        QTRY_COMPARE(author.count(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 300);
        QTest::mouseClick(window, Qt::LeftButton, {}, spot(first, "bubbleBox", QPointF(6, -10)));
        QTRY_COMPARE(author.count(), 2);
        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 300);

        QTest::mouseMove(window, spot(first, "textBox", QPointF(10, 8)));
        QTRY_COMPARE(first->cursor().shape(), Qt::IBeamCursor);
        QTRY_VERIFY(named(first, QStringLiteral("messageActions")) != nullptr);
        QQuickItem* actions = named(first, QStringLiteral("messageActions"));
        const QRectF bubble = first->mapRectToScene(first->property("bubbleBox").toRectF());
        QVERIFY(actions->mapToScene(QPointF()).x() >= bubble.right());
        QVERIFY2(actions->height() <= 24.0, qPrintable(QString::number(actions->height())));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_message_hover_actions.png"));
        QTest::mouseMove(window, spot(rowOf(78004), "textBox", QPointF(10, 8)));
        QTRY_VERIFY(named(first, QStringLiteral("messageActions")) == nullptr);
        QTRY_VERIFY(named(rowOf(78004), QStringLiteral("messageActions")) != nullptr);
        actions = named(rowOf(78004), QStringLiteral("messageActions"));
        QVERIFY(actions->mapToScene(QPointF(actions->width(), 0)).x()
                <= rowOf(78004)->mapRectToScene(rowOf(78004)->property("bubbleBox").toRectF()).left());

        QTest::mouseMove(window, spot(rowOf(78002), "footerBox", QPointF(4, 6)));
        QTRY_VERIFY(rowOf(78002)->property("timeHovered").toBool());

        QTest::mouseDClick(window, Qt::LeftButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_VERIFY(first->property("bodyHidden").toBool());
        QQuickItem* edit = findIn(first, [](QQuickItem* item) { return item->inherits("QQuickTextEdit"); });
        QVERIFY(edit != nullptr);
        QCOMPARE(edit->property("text").toString(), QStringLiteral("Dòng chữ mẫu"));
        QCOMPARE(edit->mapToScene(QPointF()), first->mapToScene(first->property("textBox").toRectF().topLeft()));
        QCOMPARE(edit->property("selectedText").toString(), QStringLiteral("Dòng"));
        auto* composer = window->findChild<QQuickItem*>(QStringLiteral("composerFlick"));
        QVERIFY(composer != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, {}, composer->mapToScene(QPointF(composer->width() / 2, composer->height() / 2)).toPoint());
        QTRY_VERIFY(!first->property("bodyHidden").toBool());

        const auto editIn = [&](QQuickItem* row) {
            return findIn(row, [](QQuickItem* item) { return item->inherits("QQuickTextEdit"); });
        };
        const auto drag = [&](QQuickItem* row, QPointF from, QPointF to) {
            QTest::mousePress(window, Qt::LeftButton, {}, spot(row, "textBox", from));
            for (int step = 1; step <= 4; ++step) QTest::mouseMove(window, spot(row, "textBox", from + (to - from) * step / 4.0));
            QTest::mouseRelease(window, Qt::LeftButton, {}, spot(row, "textBox", to));
        };
        const qreal listY = list->property("contentY").toReal();
        const QRectF firstText = first->property("textBox").toRectF();
        drag(first, QPointF(1, 8), QPointF(firstText.width() / 2, 8));
        QTRY_VERIFY(first->property("bodyHidden").toBool());
        QVERIFY(editIn(first) != nullptr);
        const QString picked = editIn(first)->property("selectedText").toString();
        QVERIFY2(!picked.isEmpty() && picked.size() < 12 && QStringLiteral("Dòng chữ mẫu").startsWith(picked), qPrintable(picked));
        QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
        QCOMPARE(QGuiApplication::clipboard()->text(), picked);

        QSignalSpy pickedMenu(first, SIGNAL(menuClicked(double,double)));
        QTest::mouseClick(window, Qt::RightButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_COMPARE(pickedMenu.count(), 1);
        QObject* copyRow = nullptr;
        QTRY_VERIFY((copyRow = findVisible(window->contentItem(), QStringLiteral("menuCopyRow"))) != nullptr);
        const QStringList copyLabels{QStringLiteral("Sao chép đoạn chọn"), QStringLiteral("Copy selection")};
        QVERIFY(copyLabels.contains(copyRow->property("label").toString()));
        QGuiApplication::clipboard()->clear();
        QVERIFY(QMetaObject::invokeMethod(copyRow, "trigger"));
        QCOMPARE(QGuiApplication::clipboard()->text(), picked);
        TestSupport::waitForUiSettled(window, 300);
        QVERIFY(first->property("bodyHidden").toBool());
        QCOMPARE(editIn(first)->property("selectedText").toString(), picked);

        QQuickItem* own = rowOf(78004);
        drag(own, QPointF(own->property("textBox").toRectF().width() - 1, 8), QPointF(-40, -40));
        QTRY_VERIFY(editIn(own) != nullptr);
        QVERIFY(!editIn(own)->property("selectedText").toString().isEmpty());
        QCOMPARE(list->property("contentY").toReal(), listY);
        QTest::mouseClick(window, Qt::LeftButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_VERIFY(editIn(own) == nullptr);
        QTRY_VERIFY(list->hasActiveFocus());
        QVERIFY(!first->property("bodyHidden").toBool());
        drag(first, QPointF(1, 8), QPointF(firstText.width() / 2, 8));
        QTRY_VERIFY(editIn(first) != nullptr);
        drag(first, QPointF(1, 8), QPointF(firstText.width() - 1, 8));
        TestSupport::waitForUiSettled(window, 200);
        QVERIFY(editIn(first) != nullptr);
        QVERIFY(editIn(first)->property("selectedText").toString().size() > picked.size());
        QTest::mouseClick(window, Qt::LeftButton, {}, list->mapToScene(QPointF(list->width() / 2, list->height() - 3)).toPoint());
        QTRY_VERIFY(editIn(first) == nullptr);
        QTest::mouseDClick(window, Qt::LeftButton, {}, spot(first, "textBox", QPointF(10, 8)));
        TestSupport::waitForUiSettled(window, 200);
        QVERIFY(editIn(first) != nullptr);

        QQuickItem* captioned = rowOf(78005);
        QVERIFY(captioned != nullptr);
        drag(captioned, QPointF(1, 8), QPointF(captioned->property("textBox").toRectF().width() / 2, 8));
        QTRY_VERIFY(editIn(captioned) != nullptr);
        const QString caption = editIn(captioned)->property("selectedText").toString();
        QVERIFY2(!caption.isEmpty() && QStringLiteral("Chú thích mẫu").startsWith(caption), qPrintable(caption));

        QQuickItem* gone = rowOf(78003);
        QSignalSpy goneMenu(gone, SIGNAL(menuClicked(double,double)));
        QTest::mouseClick(window, Qt::RightButton, {}, spot(gone, "textBox", QPointF(10, 8)));
        QTest::mouseDClick(window, Qt::LeftButton, {}, spot(gone, "textBox", QPointF(10, 8)));
        drag(gone, QPointF(1, 8), QPointF(30, 8));
        TestSupport::waitForUiSettled(window, 200);
        QCOMPARE(goneMenu.count(), 0);
        QVERIFY(!gone->property("bodyHidden").toBool());

        QQuickItem* linked = rowOf(78002);
        client.setLoggedInForTesting(true);
        QTest::mouseMove(window, spot(linked, "textBox", QPointF(20, 8)));
        QTRY_COMPARE(linked->cursor().shape(), Qt::PointingHandCursor);
        QSignalSpy link(linked, SIGNAL(linkClicked(QString)));
        QTest::mousePress(window, Qt::LeftButton, {}, spot(linked, "textBox", QPointF(20, 8)));
        QTest::mouseRelease(window, Qt::LeftButton, {}, spot(linked, "bubbleBox", QPointF(2, 2)));
        QCOMPARE(link.count(), 0);
        drag(linked, QPointF(2, 8), QPointF(60, 8));
        QCOMPARE(link.count(), 0);
        QTRY_VERIFY(editIn(linked) != nullptr);
        QVERIFY(QStringLiteral("https://example.invalid/duong-dan").startsWith(editIn(linked)->property("selectedText").toString()));

        QQuickItem* reply = rowOf(78001);
        QSignalSpy quote(reply, SIGNAL(quoteClicked()));
        QTest::mouseClick(window, Qt::LeftButton, {}, spot(reply, "textBox", QPointF(10, -20)));
        QTRY_COMPARE(quote.count(), 1);

        QSignalSpy menu(first, SIGNAL(menuClicked(double,double)));
        QTest::mouseClick(window, Qt::RightButton, {}, spot(first, "textBox", QPointF(10, 8)));
        QTRY_COMPARE(menu.count(), 1);
        QTest::keyClick(window, Qt::Key_Escape);
    }

    void testMessageFramesHoldEveryBody() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatMessageRow|ChatMessageStatusRow|ChatMessageActions|ChatMessageReactions|inding loop detected for property \"(?!atYBeginning)")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString longText = QStringLiteral("Tin dài hơn một chút để chữ phải xuống dòng, vì bong bóng chỉ rộng tới một mức nhất định rồi thôi, nên dòng thứ hai sẽ xuất hiện ở đây.");
        const auto thread = [&](const QString& conv, bool group) {
            QVector<MessageItem> items;
            const auto add = [&](const QString& text, bool mine) -> MessageItem& {
                MessageItem m;
                m.id = conv + QString::number(100 + items.size());
                m.cliMsgId = m.id;
                m.ts = 1760000000000 + items.size() * 20000 + (items.size() / 5) * 3600000LL;
                m.timeStr = QStringLiteral("10:%1").arg(10 + items.size());
                m.text = text;
                m.isMine = mine;
                m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-1");
                m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
                m.setStatus(mine ? MessageStatus::Sent : MessageStatus::None);
                items.append(m);
                return items.last();
            };
            add(QStringLiteral("Chào"), false);
            add(longText, false);
            add(QStringLiteral("Ngắn\ndòng hai dài hơn dòng một\n\ndòng bốn"), false);
            add(longText, true);
            add(QStringLiteral("Ừ"), true);
            add(QStringLiteral("Xem https://example.invalid/duong-dan và ") + longText, false);
            add(QStringLiteral("Vui quá 😀 đi thôi 👍"), false);
            add(QStringLiteral("😀"), false);
            add(QStringLiteral("😀👍"), true);
            MessageItem& bold = add(QStringLiteral("Chữ đậm và chữ đỏ trong cùng một tin"), true);
            bold.insertExtra(QStringLiteral("styles"), QVariantList{QVariantMap{{"start", 0}, {"len", 7}, {"st", "b"}},
                                                                    QVariantMap{{"start", 11}, {"len", 6}, {"st", "c_db342e,i"}}});
            MessageItem& quoted = add(QStringLiteral("Trả lời"), false);
            quoted.setQuoteMsgId(conv + QStringLiteral("100"));
            quoted.setQuoteSender(QStringLiteral("Người mẫu"));
            quoted.setQuoteText(QStringLiteral("Chào"));
            MessageItem& longQuote = add(longText, true);
            longQuote.setQuoteMsgId(conv + QStringLiteral("101"));
            longQuote.setQuoteSender(QStringLiteral("Người mẫu có một cái tên rất dài"));
            longQuote.setQuoteText(longText + longText);
            MessageItem& lines = add(QStringLiteral("Trích nhiều dòng"), true);
            lines.setQuoteMsgId(conv + QStringLiteral("102"));
            lines.setQuoteSender(QStringLiteral("Bạn"));
            lines.setQuoteText(QStringLiteral("một\nhai\nba"));
            MessageItem& recalled = add(QStringLiteral("Đã gỡ"), false);
            recalled.isRecalled = true;
            recalled.insertExtra(QStringLiteral("recall"), QStringLiteral("undo"));
            MessageItem& liked = add(QStringLiteral("Được thả tim"), false);
            liked.reaction = QStringLiteral("❤ 2");
            MessageItem& likedMine = add(QStringLiteral("Tôi cũng được thả tim"), true);
            likedMine.reaction = QStringLiteral("👍 1");
            add(QStringLiteral("Tin bị lỗi"), true).setStatus(MessageStatus::Failed);
            MessageItem& last = add(QStringLiteral("Tin cuối"), true);
            last.setStatus(MessageStatus::Seen);
            if (group) {
                for (int i = 0; i < 7; ++i) {
                    items[items.size() - 3].mutableSeenUids().append(QStringLiteral("u-%1").arg(i + 1));
                    last.mutableSeenUids().append(QStringLiteral("u-%1").arg(i + 1));
                }
            }
            client.messageModel()->mergeMessages(conv, items);
        };
        ConversationItem group;
        group.id = QStringLiteral("g-draw");
        group.name = QStringLiteral("Nhóm mẫu");
        group.isGroup = true;
        client.conversationModel()->setConversations({group});
        thread(QStringLiteral("g-draw"), true);
        thread(QStringLiteral("u-1"), false);

        QTemporaryDir pictures;
        const auto picture = [&](const QString& name, int w, int h, const QColor& color) {
            QImage image(w, h, QImage::Format_RGB32);
            image.fill(color);
            const QString path = pictures.filePath(name);
            image.save(path);
            return QUrl::fromLocalFile(path).toString();
        };
        const QString wide = picture(QStringLiteral("wide.png"), 640, 360, QColor(40, 120, 200));
        const QString tall = picture(QStringLiteral("tall.png"), 300, 500, QColor(200, 120, 40));
        QVector<MessageItem> bodies;
        const auto body = [&](const QString& type, const QString& text, bool mine) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(5000 + bodies.size());
            m.cliMsgId = m.id;
            m.ts = 1760000000000 + bodies.size() * 400000 + (bodies.size() / 9) * 90000000LL;
            m.timeStr = QStringLiteral("11:%1").arg(10 + bodies.size());
            m.setMessageType(type);
            m.text = text;
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-1");
            m.senderName = mine ? QString() : QStringLiteral("Người mẫu");
            m.setStatus(mine ? MessageStatus::Sent : MessageStatus::None);
            bodies.append(m);
            return bodies.last();
        };
        const auto sized = [&](MessageItem& item, bool portrait) {
            item.setMediaUrl(portrait ? tall : wide);
            item.insertExtra(QStringLiteral("mediaW"), portrait ? 300 : 640);
            item.insertExtra(QStringLiteral("mediaH"), portrait ? 500 : 360);
        };
        for (const bool mine : {false, true}) {
            sized(body(QStringLiteral("image"), QString(), mine), false);
            sized(body(QStringLiteral("image"), QStringLiteral("Chú thích ngắn"), mine), true);
            MessageItem& captioned = body(QStringLiteral("image"), longText, mine);
            sized(captioned, false);
            captioned.setQuoteMsgId(QStringLiteral("5000"));
            captioned.setQuoteSender(QStringLiteral("Người mẫu"));
            captioned.setQuoteText(longText);
            captioned.reaction = QStringLiteral("❤ 2");
            body(QStringLiteral("sticker"), QString(), mine).setMediaUrl(tall);
            for (int i = 0; i < 3; ++i) {
                MessageItem& tile = body(QStringLiteral("image"), QString(), mine);
                sized(tile, i == 1);
                tile.ts = bodies.at(bodies.size() - 1 - i).ts + i * 1000;
                tile.insertExtra(QStringLiteral("groupLayoutId"), mine ? QStringLiteral("L1") : QStringLiteral("L2"));
            }
            MessageItem& file = body(QStringLiteral("file"), QStringLiteral("Bao-cao-mau.pdf"), mine);
            file.setHref(QStringLiteral("https://example.invalid/Bao-cao-mau.pdf"));
            file.setFileSize(123456);
            MessageItem& gone = body(QStringLiteral("file"), QStringLiteral("Da-go.pdf"), mine);
            gone.isRecalled = true;
            gone.insertExtra(QStringLiteral("recall"), QStringLiteral("undo"));
            MessageItem& link = body(QStringLiteral("link"), QStringLiteral("Trang mẫu có tên dài"), mine);
            link.setHref(QStringLiteral("https://example.invalid/trang"));
            link.insertExtra(QStringLiteral("desc"), longText);
            MessageItem& voice = body(QStringLiteral("voice"), QStringLiteral("Tin nhắn thoại"), mine);
            voice.setHref(QStringLiteral("https://example.invalid/a.m4a"));
            MessageItem& call = body(QStringLiteral("call"), QStringLiteral("Cuộc gọi thoại"), mine);
            call.insertExtra(QStringLiteral("duration"), QStringLiteral("01:20"));
            body(QStringLiteral("card"), QStringLiteral("Người trong danh thiếp"), mine).insertExtra(QStringLiteral("phone"), QStringLiteral("0900000000"));
            MessageItem& bank = body(QStringLiteral("bankcard"), QStringLiteral("ACB · 19176667"), mine);
            bank.setExtra({{"accountNumber", "19176667"}, {"bankName", "ACB"}, {"binBank", 970416}, {"accountHolder", "FIXTURE HOLDER"}});
            MessageItem& place = body(QStringLiteral("location"), QStringLiteral("Địa điểm mẫu"), mine);
            place.setExtra({{"lat", 10.5}, {"lng", 106.5}});
            place.setQuoteMsgId(QStringLiteral("5000"));
            place.setQuoteSender(QStringLiteral("Người mẫu"));
            place.setQuoteText(QStringLiteral("Ở đâu"));
            body(QStringLiteral("text"), QStringLiteral("Ừ"), mine).insertExtra(QStringLiteral("urgency"), 1);
            body(QStringLiteral("text"), longText, mine).insertExtra(QStringLiteral("urgency"), 2);
            body(QStringLiteral("text"), QStringLiteral("Được chia sẻ"), mine).setExtra(
                {{"sharedMsgId", "5000"}, {"sharedConvId", "u-1"}, {"sharedConvName", "Nhóm mẫu"}, {"sharedName", "Người mẫu"}});
            body(QStringLiteral("system"), QStringLiteral("Người mẫu đã đổi tên nhóm"), false);
            body(QStringLiteral("ecard"), QStringLiteral("Chúc mừng sinh nhật"), false).insertExtra(QStringLiteral("desc"), QStringLiteral("Lời chúc mẫu"));
            MessageItem& poll = body(QStringLiteral("poll"), QStringLiteral("Đi đâu?"), mine);
            poll.setPollData({{"poll_id", 77 + int(mine)}, {"question", "Đi đâu?"},
                             {"options", QVariantList{QVariantMap{{"content", "Biển"}, {"option_id", 1}}, QVariantMap{{"content", "Núi"}, {"option_id", 2}}}}});
        }
        body(QStringLiteral("text"), longText.repeated(62), false);
        body(QStringLiteral("text"), QStringLiteral("Tin mới một"), false);
        body(QStringLiteral("text"), QStringLiteral("Tin mới hai"), false);
        ConversationItem mixed = group;
        mixed.id = QStringLiteral("g-body");
        client.conversationModel()->setConversations({group, mixed});
        client.messageModel()->mergeMessages(QStringLiteral("g-body"), bodies);

        QQmlApplicationEngine engine;
        prepareEngine(engine);
        client.selectConversation(QStringLiteral("g-draw"), QStringLiteral("Nhóm mẫu"), QString());
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1200, 1050);
        TestSupport::waitForUiSettled(window, 600);
        QVERIFY(client.currentConversationIsGroup());
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        QTest::mouseMove(window, QPoint(2, 2));

        QQmlComponent plainText(&engine);
        plainText.setData("import QtQuick\nText { wrapMode: Text.WrapAtWordBoundaryOrAnywhere }", QUrl());
        std::unique_ptr<QQuickItem> reference(qobject_cast<QQuickItem*>(plainText.create()));
        QVERIFY(reference != nullptr);

        QStringList problems;
        int checked = 0;
        const auto checkRow = [&](MessageRowItem* row, const QString& scene) {
            const QString tag = scene + QLatin1Char('_') + row->property("msgId").toString();
            const auto expect = [&](bool ok, const char* what) {
                if (!ok) problems << tag + QLatin1Char(' ') + QLatin1String(what);
            };
            const auto near = [](qreal a, qreal b) { return qAbs(a - b) < 0.51; };
            const MessageRowItem::Parts& parts = row->layoutParts();
            const int kind = row->property("cardKind").toInt();
            const bool photo = row->property("isPhoto").toBool();
            const bool pictures = row->property("hasMedia").toBool();
            const QRectF whole(0.0, 0.0, row->width(), parts.height);
            const auto placed = [&](QQuickItem* item, const QRectF& rect, const char* what) {
                expect(!rect.isEmpty() && whole.contains(rect), what);
                expect(item && item->position() == rect.topLeft() && qAbs(rect.width() - item->width()) < 1.0 && qAbs(rect.height() - item->height()) < 1.0, what);
            };
            ++checked;
            expect(near(row->height(), parts.height + ScenePaint::dp(row->lastInGroup() ? 10 : 2) + ScenePaint::dp(14)), "row height");
            expect(parts.datePill.isEmpty() == row->dateText().isEmpty(), "date");
            if (row->property("unreadMarker").toBool()) placed(row->unreadPart(), parts.unread, "unread bar");
            else expect(parts.unread.isEmpty(), "no unread bar");
            if (row->isSystem()) {
                reference->setProperty("font", ScenePaint::textFont(Zalos::Core::Platform::TextRole::Caption));
                reference->setWidth(row->width() - 80.0);
                reference->setProperty("text", row->text());
                const qreal noticeHeight = reference->implicitHeight();
                reference->setProperty("text", row->time());
                expect(near(parts.text.height(), noticeHeight), "notice text height");
                expect(near(parts.height, parts.text.top() + noticeHeight + 4.0 + reference->implicitHeight()), "notice height");
                expect(!row->plainPart() && parts.plain.isEmpty(), "no hosted notice");
                expect(parts.bubble.isEmpty() && parts.content.isEmpty() && parts.footer.isEmpty() && parts.avatar.isEmpty(), "no frame");
                return;
            }
            if (!row->framed()) {
                placed(row->plainPart(), parts.plain, "plain body");
                expect(parts.bubble.isEmpty() && parts.content.isEmpty() && parts.footer.isEmpty() && parts.avatar.isEmpty(), "no frame");
                return;
            }
            const qreal columnLeft = ScenePaint::dp(16) + ScenePaint::dp(32) + 8;
            expect(whole.contains(parts.content), "content inside the row");
            expect(row->authorRight() ? near(parts.content.right(), row->width() - 24.0) : near(parts.content.left(), columnLeft), "side");
            expect(parts.avatar.isEmpty() == (row->authorRight() || !row->firstInGroup()), "avatar");
            expect(parts.sender.isEmpty() == row->senderLabel().isEmpty(), "sender");
            expect(parts.media.isEmpty() != pictures, "media");
            if (pictures) placed(row->mediaPart(), parts.media, "media place");
            expect(parts.bubble.isEmpty() == row->bubbleHidden(), "bubble");
            expect(parts.body.isEmpty() != (row->property("cardShown").toBool() || row->longBody()), "body");
            if (!parts.body.isEmpty()) placed(row->bodyPart(), parts.body, "body place");
            if (kind == 0 || row->isRecalled()) expect(parts.text.isEmpty() == (row->bubbleHidden() || !row->textShown()), "text");
            if (photo && !row->bubbleHidden()) expect(near(parts.bubble.width(), parts.media.width()) && near(parts.bubble.top(), parts.media.bottom()), "caption");
            const QRectF bubble = parts.bubble.adjusted(-0.5, -0.5, 0.5, 0.5);
            for (const QRectF& inner : {parts.quote, parts.body, parts.text, parts.note}) expect(inner.isEmpty() || bubble.contains(inner), "inside the bubble");
            qreal bottom = 0.0;
            for (const QRectF& part : {parts.datePill, parts.unread, parts.head, parts.sender, parts.media, parts.quote, parts.body, parts.text == parts.body ? QRectF() : parts.text,
                                       parts.note, parts.footer}) {
                if (part.isEmpty()) continue;
                expect(part.top() >= bottom - 0.5, "parts overlap");
                bottom = part.bottom();
            }
            if (!parts.text.isEmpty() && !row->longBody() && !row->hasRichMarkup() && row->jumboEmojiSize() == 0 && !row->isRecalled()) {
                QFont font = ScenePaint::textFont(Zalos::Core::Platform::TextRole::Body);
                reference->setProperty("font", font);
                reference->setProperty("text", row->text());
                reference->setWidth(qCeil(parts.text.width()));
                const int lines = qMax(1, reference->property("lineCount").toInt());
                const qreal refHeight = reference->implicitHeight();
                const qreal lineH = lines > 1 ? refHeight / lines : refHeight;
                const qreal expectedHeight = lines > 1 ? refHeight + (lines - 1) * qRound(lineH * 0.08) : refHeight;
                expect(near(expectedHeight, parts.text.height()), "text height");
            }
        };
        const auto checkAll = [&](const QString& scene, int expected) {
            TestSupport::waitForUiSettled(window, 300);
            int buffer = 40000;
            const auto built = [&] {
                const QList<QQuickItem*> items = list->property("contentItem").value<QQuickItem*>()->childItems();
                return std::count_if(items.cbegin(), items.cend(), [](QQuickItem* item) {
                    const auto* row = qobject_cast<MessageRowItem*>(item);
                    return row && row->drawn();
                });
            };
            if (!QTest::qWaitFor([&] {
                    if (built() != expected) {
                        list->setProperty("cacheBuffer", buffer ^= 1);
                        return false;
                    }
                    return TestSupport::waitForUiSettled(window, 300) && built() == expected;
                }, 10000)) problems << scene + QStringLiteral(" rows not built");
            int rows = 0;
            QRectF previous;
            QList<QQuickItem*> items = list->property("contentItem").value<QQuickItem*>()->childItems();
            std::sort(items.begin(), items.end(), [](const QQuickItem* a, const QQuickItem* b) { return a->y() < b->y(); });
            for (QQuickItem* item : std::as_const(items)) {
                auto* row = qobject_cast<MessageRowItem*>(item);
                if (!row || !row->drawn()) continue;
                ++rows;
                if (previous.isValid() && qAbs(row->y() - previous.bottom()) > 0.01) problems << scene + QStringLiteral(" gap above ") + row->property("msgId").toString();
                previous = QRectF(row->x(), row->y(), row->width(), row->height());
                checkRow(row, scene);
            }
            if (rows != expected) problems << QStringLiteral("%1 has %2 rows, not %3").arg(scene).arg(rows).arg(expected);
        };
        const auto checkScenes = [&](const QString& name, int expected) {
            checkAll(name, expected);
            themeMgr.setInterfaceScalePercent(125);
            window->resize(1037, 1050);
            checkAll(name + QStringLiteral("_large"), expected);
            client.settings()->setOwnMessageSide(QStringLiteral("left"));
            checkAll(name + QStringLiteral("_left"), expected);
            client.settings()->setOwnMessageSide(QStringLiteral("right"));
            themeMgr.setInterfaceScalePercent(100);
            window->resize(1200, 1050);
        };
        checkScenes(QStringLiteral("group"), 18);
        client.selectConversation(QStringLiteral("u-1"), QStringLiteral("Người mẫu"), QString());
        checkScenes(QStringLiteral("direct"), 18);
        client.selectConversation(QStringLiteral("g-body"), QStringLiteral("Nhóm mẫu"), QString());
        TestSupport::waitForUiSettled(window, 600);
        client.messageModel()->setUnreadMarker(QStringLiteral("g-body"), 2);
        checkScenes(QStringLiteral("body"), int(bodies.size()) - 4);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
        QCOMPARE(checked, 3 * (18 + 18 + int(bodies.size()) - 4));

        const auto rowOf = [&](const QString& id) -> MessageRowItem* {
            for (QQuickItem* item : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (auto* row = qobject_cast<MessageRowItem*>(item); row && row->property("msgId").toString() == id) return row;
            return nullptr;
        };
        const auto shownRow = [&](int index) {
            QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 1));
            TestSupport::waitForUiSettled(window, 300);
            return QPointer<MessageRowItem>(rowOf(bodies.at(index).id));
        };
        const QPointer<MessageRowItem> photo = shownRow(1);
        QVERIFY(photo && photo->mediaPart());
        photo->setProperty("swipeOffset", 30.0);
        QCOMPARE(photo->mediaPart()->position(), photo->layoutParts().media.topLeft() + QPointF(30.0, 0.0));
        photo->setProperty("swipeOffset", 0.0);
        QCOMPARE(photo->mediaPart()->position(), photo->layoutParts().media.topLeft());

        const qreal before = photo->contentHeight();
        client.messageModel()->setReaction(QStringLiteral("g-body"), photo->property("msgId").toString(), QStringLiteral("👍 1"));
        QCOMPARE(photo->contentHeight(), before + 12.0);
        client.messageModel()->markRecalled(QStringLiteral("g-body"), photo->property("msgId").toString(), QStringLiteral("Đã thu hồi"));
        QTRY_VERIFY(photo && photo->layoutParts().media.isEmpty());
        QVERIFY(!photo->layoutParts().text.isEmpty());
        QVERIFY(photo->contentHeight() < before);

        const QPointer<MessageRowItem> file = shownRow(7);
        QVERIFY(file && file->bodyPart());
        client.settings()->setAntiPeeking(true);
        QTRY_VERIFY(file && qFuzzyCompare(file->bodyPart()->opacity(), 0.08));
        QCOMPARE(file->partOpacity(), 0.08);
        client.settings()->setAntiPeeking(false);
        QTRY_VERIFY(file && qFuzzyCompare(file->bodyPart()->opacity(), 1.0));

        const QPointer<MessageRowItem> translated = shownRow(15);
        QVERIFY(translated && translated->layoutParts().note.isEmpty());
        const QRectF alone = translated->bubbleBox();
        client.translator()->setEndpointsForTesting(QUrl(QStringLiteral("http://127.0.0.1:9/")), QUrl(QStringLiteral("http://127.0.0.1:9/")));
        client.translator()->restore(QStringLiteral("on"), QStringLiteral("en"));
        client.translator()->translate(translated->property("msgId").toString(), QStringLiteral("Tin cần dịch"));
        QTRY_VERIFY(translated && !translated->layoutParts().note.isEmpty());
        QVERIFY(translated->bubbleBox().height() > alone.height());
        checkRow(translated, QStringLiteral("translated"));
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }

    void testMessageRowFollowsItsScope() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQuickWindow window;
        window.resize(700, 500);
        window.show();
        MessageRowScope scope;
        MessageRowItem row(window.contentItem());
        QSignalSpy seen(&row, &MessageRowItem::reactionSeen);
        QSignalSpy redraws(&row, &MessageRowItem::rowChanged);
        const auto set = [&scope](const char* name, const QVariant& value) { QVERIFY(scope.setProperty(name, value)); };
        row.setWidth(600);
        row.setScope(&scope);
        MessageRowData data;
        data.id = QStringLiteral("99950");
        data.senderId = QStringLiteral("u-1");
        data.text = QStringLiteral("Tin mẫu");
        data.messageType = QStringLiteral("text");
        data.status = QStringLiteral("sent");
        data.firstInGroup = data.lastInGroup = data.showStatus = true;
        data.isMine = data.hasUnreadReaction = data.hasMenu = data.canReact = true;
        row.setRowData(data);
        QVERIFY(row.height() > 20.0);
        QVERIFY(row.authorRight());
        set("ownRight", false);
        QVERIFY(!row.authorRight());

        set("viewportHeight", 500.0);
        set("unreadReactions", 1);
        QCOMPARE(seen.count(), 0);
        set("viewportY", 5000.0);
        QVERIFY(!row.inViewport());
        set("windowActive", true);
        QCOMPARE(seen.count(), 0);
        set("viewportY", 0.0);
        QVERIFY(row.inViewport());
        QCOMPARE(seen.count(), 1);

        set("touchActionMsgId", data.id);
        QVERIFY(row.touchActionsShown() && row.actionBarShown() && !row.quickReactShown());
        row.setSelectingText(true);
        row.setBodyHidden(true);
        set("scrolling", true);
        QVERIFY(row.touchActionsShown() && !row.actionBarShown());
        QVERIFY(!row.selectingText() && !row.bodyHidden());
        set("scrolling", false);
        set("loggedIn", true);
        row.setQuickReactBarOpen(true);
        QVERIFY(row.quickReactShown());

        set("flashMsgId", data.id);
        set("searchFocusId", data.id);
        QVERIFY(row.flashing());
        redraws.clear();
        set("flashMsgId", QStringLiteral("99951"));
        QVERIFY(!row.flashing());
        QCOMPARE(redraws.count(), 1);
        set("flashMsgId", QStringLiteral("99952"));
        QCOMPARE(redraws.count(), 1);

        row.setUploadProgress(0.42);
        QVERIFY(row.statusLabel().contains(QStringLiteral("42%")));
        QVERIFY(row.cancelShown() && row.footerHosted());
        row.setUploadProgress(-1.0);
        QVERIFY(!row.cancelShown() && !row.footerHosted());

        data.inMediaRun = true;
        row.setRowData(data);
        QCOMPARE(row.height(), 0.0);
        QVERIFY(!row.isVisible());
        data.inMediaRun = false;
        row.setRowData(data);
        QVERIFY(row.height() > 20.0 && row.isVisible());
    }

    void testSystemRowsDrawThemselves() {
        ZaloClient client;
        ThemeManager themeMgr;
        const auto restoreScale = qScopeGuard([&themeMgr] { themeMgr.setInterfaceScalePercent(100); });
        themeMgr.setInterfaceScalePercent(100);
        QQuickWindow window;
        window.resize(600, 300);
        MessageRowScope scope;
        MessageRowItem row(window.contentItem());
        row.setWidth(600);
        row.setScope(&scope);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto leave = [&] {
            QTest::mouseMove(&window, QPoint(300, 290));
            return QTest::qWaitFor([&] { return !row.hovered(); });
        };
        const auto enter = [&](const QPointF& point) {
            QTest::mouseMove(&window, point.toPoint());
            return QTest::qWaitFor([&] { return row.hovered(); });
        };
        const auto picture = [&window](const QRectF& area) {
            const QImage shot = window.grabWindow();
            const qreal dpr = qreal(shot.width()) / window.width();
            return shot.copy(QRectF(area.topLeft() * dpr, area.size() * dpr).toRect()).convertToFormat(QImage::Format_RGB32);
        };
        const auto inkOf = [](const QImage& image) {
            QRect ink;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    if (image.pixel(x, y) != image.pixel(0, 0)) ink |= QRect(x, y, 1, 1);
            return ink;
        };
        MessageRowData data;
        data.senderId = QStringLiteral("system");
        data.messageType = QStringLiteral("system");
        data.rowKind = MessageKinds::RowSystem;
        data.time = QStringLiteral("10:00");
        const auto show = [&](const QString& id, const QString& text, const QVariantMap& extra = {}) {
            data.id = id;
            data.text = data.displayText = text;
            data.linkifiedText = MessageModel::linkifyPlain(text);
            data.extra = extra;
            row.setRowData(data);
        };

        for (const QString& text : {QStringLiteral("Người mẫu vào nhóm"), QStringLiteral("margin-left fixture")}) {
            QVERIFY(leave());
            show(QStringLiteral("99970"), text);
            const MessageRowItem::Parts parts = row.layoutParts();
            QCOMPARE(parts.text.left(), 40.0);
            QCOMPARE(parts.text.width(), 520.0);
            QCOMPARE(parts.noticeTime, QRectF(40.0, parts.text.bottom() + 4.0, 520.0, ScenePaint::lineHeight(ScenePaint::textFont(TextRole::Caption))));
            QCOMPARE(parts.height, parts.noticeTime.bottom());
            QCOMPARE(row.height(), parts.height + ScenePaint::dp(2) + ScenePaint::dp(14));
            QVERIFY(!row.hostsParts());
            const QImage label = picture(parts.text);
            const QRect ink = inkOf(label);
            QVERIFY(!ink.isEmpty());
            QVERIFY2(qAbs(ink.left() - (label.width() - 1 - ink.right())) <= 4, qPrintable(QStringLiteral("%1..%2 of %3").arg(ink.left()).arg(ink.right()).arg(label.width())));

            QSignalSpy layouts(&row, &MessageRowItem::layoutChanged);
            QVERIFY(inkOf(picture(parts.noticeTime)).isEmpty());
            QVERIFY(enter(QPointF(300, parts.text.center().y())));
            QVERIFY(!inkOf(picture(parts.noticeTime)).isEmpty());
            QCOMPARE(picture(parts.text), label);
            QCOMPARE(row.cursor().shape(), Qt::ArrowCursor);
            QVERIFY(leave());
            QVERIFY(inkOf(picture(parts.noticeTime)).isEmpty());
            QCOMPARE(layouts.count(), 0);
        }

        const qreal oneLine = row.layoutParts().text.height();
        show(QStringLiteral("99971"), QStringLiteral("Thông báo mẫu dài để phải xuống dòng ").repeated(6));
        const qreal wrapped = row.layoutParts().text.height();
        QVERIFY(wrapped > oneLine * 1.5);
        row.setWidth(360);
        QVERIFY(row.layoutParts().text.height() > wrapped);
        QCOMPARE(row.layoutParts().text.width(), 280.0);
        row.setWidth(600);
        QCOMPARE(row.layoutParts().text.height(), wrapped);
        themeMgr.setInterfaceScalePercent(150);
        QCOMPARE(row.layoutParts().text.left(), 40.0);
        QVERIFY(row.layoutParts().text.height() > wrapped);
        themeMgr.setInterfaceScalePercent(100);
        QCOMPARE(row.layoutParts().text.height(), wrapped);

        QSignalSpy links(&row, &MessageRowItem::linkClicked);
        QSignalSpy reminders(&row, &MessageRowItem::reminderClicked);
        QSignalSpy drags(&row, &MessageRowItem::textDragged);
        show(QStringLiteral("99972"), QStringLiteral("Xem https://example.invalid/trang rồi trả lời"));
        const QRectF text = row.layoutParts().text;
        QPointF onLink;
        QPointF offLink;
        for (qreal x = text.left(); x < text.right(); x += 3.0) {
            const QPointF point(x, text.center().y());
            if (!row.linkAt(point).isEmpty()) onLink = point;
            else if (!onLink.isNull() && offLink.isNull()) offLink = point + QPointF(12.0, 0.0);
        }
        QVERIFY(!onLink.isNull() && !offLink.isNull());
        QCOMPARE(row.zoneAt(offLink), MessageRowItem::Zone::None);
        QVERIFY(enter(offLink));
        QCOMPARE(row.cursor().shape(), Qt::ArrowCursor);
        QTest::mouseMove(&window, onLink.toPoint());
        QTRY_COMPARE(row.cursor().shape(), Qt::PointingHandCursor);
        QTest::mouseClick(&window, Qt::LeftButton, {}, onLink.toPoint());
        QCOMPARE(links.count(), 1);
        QCOMPARE(links.first().first().toString(), QStringLiteral("https://example.invalid/trang"));
        QTest::mouseClick(&window, Qt::LeftButton, {}, offLink.toPoint());
        QTest::mousePress(&window, Qt::LeftButton, {}, onLink.toPoint());
        QTest::mouseMove(&window, offLink.toPoint());
        QTest::mouseRelease(&window, Qt::LeftButton, {}, offLink.toPoint());
        QCOMPARE(links.count(), 1);
        QCOMPARE(drags.count(), 0);

        QVERIFY(leave());
        show(QStringLiteral("99973"), QStringLiteral("Nhắc hẹn mẫu"), {{"reminderEventId", "7001"}});
        QVERIFY(!row.hostsParts());
        const QRectF reminder = row.layoutParts().text;
        const QImage calm = picture(reminder);
        QVERIFY(enter(reminder.topLeft() + QPointF(4.0, 4.0)));
        QTRY_COMPARE(row.cursor().shape(), Qt::PointingHandCursor);
        QVERIFY(picture(reminder) != calm);
        QTest::mouseClick(&window, Qt::LeftButton, {}, (reminder.topLeft() + QPointF(4.0, 4.0)).toPoint());
        QCOMPARE(reminders.count(), 1);
        QCOMPARE(reminders.first().first().toString(), QStringLiteral("7001"));
        QTest::mouseMove(&window, row.layoutParts().noticeTime.center().toPoint());
        QTRY_COMPARE(row.cursor().shape(), Qt::ArrowCursor);
        QVERIFY(row.hovered());
        QCOMPARE(picture(reminder), calm);

        show(QStringLiteral("99974"), QStringLiteral("An vào nhóm"), {{"waveIds", QVariantList{"u-1"}}, {"waveNames", QVariantList{"An"}}});
        QVERIFY(row.plainHosted() && row.hostsParts());
        show(QStringLiteral("99974"), QStringLiteral("An vào nhóm"), {{"waveIds", QVariantList{"u-1", "u-2"}}, {"waveNames", QVariantList{"An"}}});
        QVERIFY(!row.plainHosted() && !row.hostsParts());
    }

    void testSystemRowsActInTheChat() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatMessageRow|[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-notice"), QStringLiteral("Fixture Notice"), QString());
        QVector<MessageItem> items;
        const auto add = [&items](const QString& text, const QVariantMap& extra) {
            MessageItem m;
            m.id = QString::number(76000 + items.size());
            m.cliMsgId = m.id;
            m.ts = QDateTime::currentMSecsSinceEpoch() - 60000 + items.size() * 1000;
            m.timeStr = QStringLiteral("10:00");
            m.setMessageType(MessageType::System);
            m.text = text;
            m.senderId = QStringLiteral("system");
            m.setExtra(extra);
            items.append(m);
        };
        add(QStringLiteral("Xem https://zalo.me/v/fixture"), {});
        add(QStringLiteral("Nhắc hẹn mẫu"), {{"reminderEventId", "7001"}});
        add(QStringLiteral("An, Bình vào nhóm"), {{"waveIds", QVariantList{"u-1", "u-2"}}, {"waveNames", QVariantList{"An", "Bình"}}});
        add(QStringLiteral("An, Bình vào nhóm"), {{"waveIds", QVariantList{"u-1", "u-2"}}, {"waveNames", QVariantList{"An"}}});
        add(QStringLiteral("Thông báo cuối"), {});
        client.messageModel()->mergeMessages(QStringLiteral("u-notice"), items);
        client.selectConversation(QStringLiteral("u-notice"), QStringLiteral("Fixture Notice"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 900));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(list != nullptr);
        const auto rowOf = [list](int id) -> MessageRowItem* {
            for (QQuickItem* item : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (auto* row = qobject_cast<MessageRowItem*>(item); row && row->msgId() == QString::number(id)) return row;
            return nullptr;
        };
        const auto waveOf = [&](int id) { return findVisible(rowOf(id), QStringLiteral("groupWaveButton")); };
        for (int id = 76000; id < 76005; ++id) QVERIFY2(rowOf(id) != nullptr, qPrintable(QString::number(id)));
        QTRY_VERIFY(waveOf(76002) != nullptr);
        for (int id : {76000, 76001, 76003, 76004}) QVERIFY2(waveOf(id) == nullptr, qPrintable(QString::number(id)));

        MessageRowItem* greeting = rowOf(76002);
        const qreal plain = rowOf(76003)->contentHeight();
        QCOMPARE(greeting->contentHeight(), plain + ScenePaint::dp(28) + 12.0);
        QQuickItem* wave = waveOf(76002);
        const QRectF button = greeting->mapRectFromItem(wave, wave->boundingRect());
        QCOMPARE(button.top(), greeting->layoutParts().noticeTime.bottom() + 8.0);
        QCOMPARE(button.height(), qreal(ScenePaint::dp(28)));
        QVERIFY(qAbs(button.center().x() - greeting->width() / 2.0) <= 1.0);
        const int before = client.messageModel()->rowCount();
        QTest::mouseClick(window, Qt::LeftButton, {}, greeting->mapToScene(button.center()).toPoint());
        QTRY_COMPARE(client.messageModel()->rowCount(), before + 1);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(before), MessageModel::TextRole).toString(), QStringLiteral("@An @Bình 👋"));
        QTRY_VERIFY(waveOf(76002) == nullptr);
        QTRY_COMPARE(greeting->contentHeight(), plain);
        TestSupport::waitForUiSettled(window, 300);

        QVERIFY(!client.ui()->showConversationInfo());
        QSignalSpy reminders(rowOf(76001), &MessageRowItem::reminderClicked);
        QTest::mouseClick(window, Qt::LeftButton, {}, rowOf(76001)->mapToScene(rowOf(76001)->textBox().center()).toPoint());
        QCOMPARE(reminders.count(), 1);
        QVERIFY(client.ui()->showConversationInfo());
        client.reminderBoard()->closeDetail();
        client.ui()->setShowConversationInfo(false);
        TestSupport::waitForUiSettled(window, 300);

        MessageRowItem* linked = rowOf(76000);
        QVERIFY(linked != nullptr);
        QPointF onLink = linked->textBox().center();
        while (linked->linkAt(onLink).isEmpty() && onLink.x() < linked->textBox().right()) onLink.rx() += 3.0;
        QVERIFY(!linked->linkAt(onLink).isEmpty());
        QSignalSpy opened(&client, &ZaloClient::appOnlyLinkRequested);
        QTest::mouseClick(window, Qt::LeftButton, {}, linked->mapToScene(onLink).toPoint());
        QCOMPARE(opened.count(), 1);
        QCOMPARE(opened.first().first().toString(), QStringLiteral("https://zalo.me/v/fixture"));
    }

    void testUploadProgressKeepsTheLayout() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQuickWindow window;
        window.resize(700, 300);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        MessageRowScope scope;
        MessageRowItem row(window.contentItem());
        row.setWidth(600);
        row.setScope(&scope);
        MessageRowData data;
        data.senderId = QStringLiteral("u-1");
        data.status = QStringLiteral("sending");
        data.time = QStringLiteral("11:10");
        data.firstInGroup = data.lastInGroup = data.showStatus = data.isMine = true;
        for (const bool file : {false, true}) {
            data.id = file ? QStringLiteral("99961") : QStringLiteral("99960");
            data.text = file ? QStringLiteral("fixture.zip") : QStringLiteral("Tin mẫu");
            data.messageType = file ? QStringLiteral("file") : QStringLiteral("text");
            data.cardKind = file ? MessageKinds::CardFile : MessageKinds::CardNone;
            data.layoutFlags = file ? MessageKinds::FlagHasCard : 0;
            row.setRowData(data);
            QSignalSpy layouts(&row, &MessageRowItem::layoutChanged);
            QSignalSpy rows(&row, &MessageRowItem::rowChanged);
            QSignalSpy labels(&row, &MessageRowItem::statusTextChanged);
            const auto forget = [&] {
                layouts.clear();
                rows.clear();
                labels.clear();
            };

            row.setUploadProgress(0.24);
            QVERIFY(row.uploading());
            QVERIFY(layouts.count() > 0);
            QCOMPARE(rows.count(), 1);
            QCOMPARE(row.footerHosted(), !file);
            const QRectF footer = row.footerBox();
            const QImage before = window.grabWindow();
            forget();

            row.setUploadProgress(0.42);
            QVERIFY(row.statusLabel().contains(QStringLiteral("42%")));
            QVERIFY(row.statusText().contains(QStringLiteral("42%")));
            QCOMPARE(layouts.count(), 0);
            QCOMPARE(rows.count(), 0);
            QCOMPARE(labels.count(), 1);
            QCOMPARE(row.footerBox(), footer);
            QCOMPARE(window.grabWindow() != before, file);
            row.setUploadProgress(0.423);
            QCOMPARE(row.uploadProgress(), 0.423);
            QCOMPARE(layouts.count(), 0);
            QCOMPARE(labels.count(), 2);

            row.setUploadProgress(0.09);
            const qreal narrow = row.footerBox().width();
            QVERIFY(narrow < footer.width());
            forget();
            row.setUploadProgress(0.1);
            QVERIFY(row.statusLabel().contains(QStringLiteral("10%")));
            QVERIFY(layouts.count() > 0);
            QVERIFY(row.footerBox().width() > narrow);
            forget();

            row.setUploadProgress(-1.0);
            QVERIFY(!row.uploading() && !row.cancelShown() && !row.footerHosted());
            QVERIFY(!row.statusLabel().contains(QLatin1Char('%')));
            QVERIFY(layouts.count() > 0);
            QCOMPARE(rows.count(), 1);
        }
    }

    void testChatCardsDrawThemselves() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        const auto restore = qScopeGuard([&themeMgr] { themeMgr.setThemeMode(ThemeManager::ZaloLight); });
        themeMgr.setInterfaceScalePercent(100);
        client.setAppLanguage(QStringLiteral("vi"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-cards"), QStringLiteral("Người mẫu"), QString());
        QVector<MessageItem> items;
        const auto add = [&items](const QString& type, const QString& text, bool mine) -> MessageItem& {
            MessageItem m;
            m.id = QString::number(99900 + items.size());
            m.cliMsgId = m.id;
            m.ts = 1760000000000 + items.size() * 1000;
            m.timeStr = QStringLiteral("11:10");
            m.setMessageType(type);
            m.text = text;
            m.isMine = mine;
            m.senderId = mine ? QStringLiteral("u-me") : QStringLiteral("u-cards");
            items.append(m);
            return items.last();
        };
        MessageItem& file = add(QStringLiteral("file"), QStringLiteral("Bao-cao-mau-co-ten-rat-dai-de-kiem-tra-xuong-dong-trong-the-tep-dinh-kem-cua-hang.pdf"), false);
        file.setHref(QStringLiteral("https://example.invalid/bao-cao.pdf"));
        file.setFileSize(123456);
        MessageItem& clip = add(QStringLiteral("file"), QStringLiteral("clip.mp4"), true);
        clip.setHref(QStringLiteral("https://example.invalid/clip.mp4"));
        clip.setFileSize(5000000);
        MessageItem& voice = add(QStringLiteral("voice"), QStringLiteral("Tin nhắn thoại"), false);
        voice.setHref(QStringLiteral("https://example.invalid/a.m4a"));
        voice.insertExtra(QStringLiteral("durationMs"), 65000);
        MessageItem& call = add(QStringLiteral("call"), QStringLiteral("Cuộc gọi nhỡ"), false);
        call.insertExtra(QStringLiteral("missed"), true);
        add(QStringLiteral("call"), QStringLiteral("Cuộc gọi thoại"), true).insertExtra(QStringLiteral("duration"), QStringLiteral("01:20"));
        MessageItem& contact = add(QStringLiteral("card"), QStringLiteral("Người trong danh thiếp"), false);
        contact.insertExtra(QStringLiteral("phone"), QStringLiteral("0900000000"));
        contact.insertExtra(QStringLiteral("uid"), QStringLiteral("u-contact"));
        client.messageModel()->mergeMessages(QStringLiteral("u-cards"), items);
        client.selectConversation(QStringLiteral("u-cards"), QStringLiteral("Người mẫu"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 900));
        QVERIFY(window != nullptr);
        for (const int mode : {int(ThemeManager::ZaloLight), int(ThemeManager::ZaloDark)}) {
            themeMgr.setThemeMode(mode);
            TestSupport::waitForUiSettled(window, 600);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/chat_cards_%1.png").arg(mode == ThemeManager::ZaloLight ? "light" : "dark"));
        }

        const auto rowOf = [window](int index) -> QQuickItem* {
            auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems())
                if (row->property("msgId").toString() == QString::number(99900 + index)) return row;
            return nullptr;
        };
        const auto cardIn = [&rowOf](int index) { return rowOf(index)->property("bodyPart").value<QQuickItem*>()->childItems().value(0); };
        const auto inside = [](QQuickItem* card, const char* name) {
            QQuickItem* item = findVisible(card, QString::fromLatin1(name));
            return item && QRectF(QPointF(), card->size()).contains(item->mapRectToItem(card, QRectF(QPointF(), item->size())));
        };

        QQuickItem* document = cardIn(0);
        QVERIFY(document != nullptr);
        QVERIFY(document->width() <= document->property("innerMax").toReal());
        QVERIFY(document->height() > ScenePaint::dp(48));
        QVERIFY(inside(document, "fileDownloadButton"));
        QVERIFY(findVisible(document, QStringLiteral("filePlayButton")) == nullptr);
        QVERIFY(findVisible(document, QStringLiteral("fileOpenButton")) == nullptr);
        document->setProperty("saved", true);
        QVERIFY(inside(document, "fileOpenButton") && inside(document, "fileRevealButton"));
        QCOMPARE(findVisible(document, QStringLiteral("fileOpenButton"))->property("tooltip").toString(), QStringLiteral("Mở tệp"));
        document->setProperty("folderFiles", 3);
        QVERIFY(inside(document, "fileOpenButton") && inside(document, "fileDownloadButton"));
        QVERIFY(findVisible(document, QStringLiteral("fileRevealButton")) == nullptr);
        QCOMPARE(findVisible(document, QStringLiteral("fileOpenButton"))->property("tooltip").toString(), QStringLiteral("Mở thư mục"));
        document->setProperty("folderFiles", -1);
        QVERIFY(inside(document, "fileRevealButton"));
        QQuickItem* clipCard = cardIn(1);
        QVERIFY(clipCard->property("isVideo").toBool());
        QVERIFY(inside(clipCard, "filePlayButton") && inside(clipCard, "fileDownloadButton"));

        QQuickItem* voiceCard = cardIn(2);
        QVERIFY(inside(voiceCard, "voicePlayButton") && inside(voiceCard, "voiceSeekBar"));
        QVERIFY(findVisible(voiceCard, QStringLiteral("voiceSpeedChip")) == nullptr);
        const qreal idleWidth = voiceCard->implicitWidth();
        QSignalSpy rates(voiceCard, SIGNAL(rateRequested(qreal)));
        voiceCard->setProperty("playing", true);
        QQuickItem* speed = findVisible(voiceCard, QStringLiteral("voiceSpeedChip"));
        QVERIFY(speed != nullptr && voiceCard->implicitWidth() > idleWidth);
        QMetaObject::invokeMethod(speed, "click");
        QCOMPARE(rates.count(), 1);
        QCOMPARE(rates.first().at(0).toReal(), 1.5);
        voiceCard->setProperty("playing", false);
        QCOMPARE(voiceCard->implicitWidth(), idleWidth);

        QQuickItem* contactCard = cardIn(5);
        QCOMPARE(contactCard->property("phone").toString(), QStringLiteral("0900000000"));
        QVERIFY(inside(contactCard, "contactCardMessageButton") && inside(contactCard, "contactCardProfileButton"));
        QGuiApplication::clipboard()->clear();
        const qreal side = ScenePaint::dp(14);
        QTest::mouseClick(window, Qt::LeftButton, {}, contactCard->mapToScene(QPointF(contactCard->width() - side * 1.5, ScenePaint::dp(72) - ScenePaint::dp(12) - side / 2.0)).toPoint());
        QCOMPARE(QGuiApplication::clipboard()->text(), QStringLiteral("0900000000"));

        client.setAppLanguage(QStringLiteral("en"));
        QCOMPARE(findVisible(contactCard, QStringLiteral("contactCardMessageButton"))->property("text").toString(), QStringLiteral("Message"));
        QCOMPARE(findVisible(document, QStringLiteral("fileOpenButton"))->property("tooltip").toString(), QStringLiteral("Open file"));
    }

    void testStagedDeletesStayHiddenAfterReopeningTheChat() {
        const QString owner = QStringLiteral("u-hid-owner");
        const QString peer = QStringLiteral("u-hid-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
            store.bindOwner(owner);
        }
        ZaloClient client;
        client.setMyUidForTesting(owner);
        client.openOfflineCacheForTesting(owner);
        QCOMPARE(client.offlineStore()->ownerUid(), owner);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonArray batch;
        for (int i = 0; i < 3; ++i) {
            const QString id = QString::number(7701 + i);
            batch.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                                     {"content", QStringLiteral("fixture words %1").arg(i)}, {"ts", QString::number(now - 3000 + i * 1000)}});
        }
        emit client.apiClient()->session()->messagesReceived(batch, false, false);
        selectConversationSettled(client, peer, QStringLiteral("Fixture Hidden"), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();
        QCOMPARE(messages->rowCount(), 3);

        removal->deleteMessageForMe(QStringLiteral("7702"));
        QCOMPARE(messages->rowCount(), 2);
        emit client.apiClient()->session()->messagesReceived(batch, false, true);
        QVERIFY(!messages->contains(peer, QStringLiteral("7702")));

        for (int i = 0; i < 14; ++i) selectConversationSettled(client, QStringLiteral("u-hid-%1").arg(i), QString(), QString());
        QCOMPARE(messages->threadSize(peer), 0);
        selectConversationSettled(client, peer, QStringLiteral("Fixture Hidden"), QString());
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        QCOMPARE(messages->rowCount(), 2);
        QVERIFY(!messages->contains(peer, QStringLiteral("7702")));

        removal->undoDeleteMessages();
        QCOMPARE(messages->rowCount(), 3);
        QVERIFY(messages->contains(peer, QStringLiteral("7702")));
    }

    void testDeleteForMeUndoAndRollback() {
        const QString peer = QStringLiteral("u-del-undo");
        int deleteCalls = 0;
        bool failDelete = false;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("delete"))) return TestSupport::jsonEnvelope(1);
            ++deleteCalls;
            return failDelete ? TestSupport::jsonEnvelope(1) : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        ThemeManager theme;
        SystemTrayController tray;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-del-owner"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-del-owner")));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto msg = [&](const QString& id, qint64 age, const QString& text) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "0"}, {"idTo", peer}, {"msgType", "webchat"},
                               {"content", text}, {"ts", QString::number(now - age)}};
        };
        emit client.apiClient()->session()->messagesReceived(
            QJsonArray{msg(QStringLiteral("8801"), 3000, QStringLiteral("one")),
                       msg(QStringLiteral("8802"), 2000, QStringLiteral("two")),
                       msg(QStringLiteral("8803"), 1000, QStringLiteral("three"))},
            false, false);
        client.selectConversation(peer, QStringLiteral("Fixture Undo"), QString());
        auto* removal = client.removal();
        auto* messages = client.messageModel();

        removal->deleteMessagesForMe({QStringLiteral("8801"), QStringLiteral("8802")});
        QCOMPARE(removal->pendingMessageDeleteCount(), 2);
        QVERIFY(!messages->contains(peer, QStringLiteral("8801")));
        QVERIFY(!messages->contains(peer, QStringLiteral("8802")));
        QVERIFY(messages->contains(peer, QStringLiteral("8803")));
        QCOMPARE(deleteCalls, 0);

        removal->undoDeleteMessages();
        QCOMPARE(removal->pendingMessageDeleteCount(), 0);
        QVERIFY(messages->contains(peer, QStringLiteral("8801")));
        QVERIFY(messages->contains(peer, QStringLiteral("8802")));
        QCOMPARE(messages->rowCount(), 3);
        QCOMPARE(deleteCalls, 0);

        failDelete = true;
        removal->deleteMessageForMe(QStringLiteral("8801"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        removal->deleteMessageForMe(QStringLiteral("8802"));
        QCOMPARE(removal->pendingMessageDeleteCount(), 1);
        QTRY_COMPARE(deleteCalls, 1);
        QTRY_VERIFY(messages->contains(peer, QStringLiteral("8801")));
        removal->undoDeleteMessages();
        QVERIFY(messages->contains(peer, QStringLiteral("8802")));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine);
        QVERIFY(window != nullptr);
        const auto shown = [&](const char* name) -> QQuickItem* {
            const auto items = window->findChildren<QQuickItem*>(QLatin1String(name));
            for (QQuickItem* item : items)
                if (item->isVisible()) return item;
            return nullptr;
        };
        QVERIFY(window->findChild<QQuickItem*>(QStringLiteral("undoMessageDeleteBar")) == nullptr);

        removal->deleteMessageForMe(QStringLiteral("8803"));
        QTRY_VERIFY(shown("undoMessageDeleteBar"));
        QCOMPARE(shown("undoMessageDeleteBar")->property("secondsLeft").toInt(), 5);
        QVERIFY(!messages->contains(peer, QStringLiteral("8803")));
        QVERIFY(shown("undoMessageDeleteButton"));
        QMetaObject::invokeMethod(shown("undoMessageDeleteButton"), "click");
        QTRY_VERIFY(!shown("undoMessageDeleteBar"));
        QVERIFY(messages->contains(peer, QStringLiteral("8803")));

        removal->deleteMessageForMe(QStringLiteral("8801"));
        QTRY_VERIFY(shown("undoMessageDeleteBar"));
        QTRY_VERIFY(shown("undoMessageDeleteBar")->property("secondsLeft").toInt() < 5);
        removal->deleteMessageForMe(QStringLiteral("8802"));
        QVERIFY(shown("undoMessageDeleteBar"));
        QCOMPARE(shown("undoMessageDeleteBar")->property("secondsLeft").toInt(), 5);
        removal->undoDeleteMessages();
        QTRY_VERIFY(!shown("undoMessageDeleteBar"));
    }
};

int runChatMessagesTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testRecallBarRecallsAtOnceOrUndoes",
                                         "testWaitingConversationDeleteIsSentWhenTheAppQuits",
                                         "testMessageFramesHoldEveryBody"};
    return runShardedSuite<TestSystemChatMessages>(argc, argv, shard, shards, heavy);
}

#include "test_system_chat_messages.moc"
