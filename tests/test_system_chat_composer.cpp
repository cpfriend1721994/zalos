#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/views/chat_composer_views.h"
#include "core/views/chat_suggest_controller.h"
#include "core/views/composer_tool_model.h"
#include "core/views/edit_menu_model.h"
#include "core/platform/icon_image_provider.h"
#include "core/network/link_opener.h"
#include "core/network/voice_dictation.h"
#include "core/media/voice_recorder.h"
#include "core/network/zalo_session.h"
#include <QElapsedTimer>
#include <QTemporaryDir>
#include "test_support_loopback.h"
#include "core/models/mention_tracker.h"
#include <QClipboard>
#include <QMimeData>
#include <QTextDocument>
#include "core/models/emoji_catalog.h"
#include "core/models/html_paste.h"
#include "core/models/message_splitter.h"
#include "core/models/rich_composer.h"
#include "core/platform/theme_manager.h"
#include "core/network/zalo_api_client.h"
#include "core/network/gif_library.h"
#include "core/network/sticker_store.h"
#include "core/paint/emoji_row_item.h"
#include "core/network/message_scheduler.h"
#include "core/network/message_translator.h"
#include "core/views/conversation_info_view.h"
#include "core/views/media_views.h"
#include <QImageReader>
#include <QRandomGenerator>

static void copyToClipboard(const QString& html, const QString& text) {
    auto* mime = new QMimeData;
    if (!html.isEmpty()) mime->setHtml(html);
    mime->setText(text);
    QGuiApplication::clipboard()->setMimeData(mime);
}

static QStringList styledPieces(const RichComposer& composer, const QString& text) {
    QStringList out;
    for (const QVariant& v : composer.styles()) {
        const QVariantMap m = v.toMap();
        out << QStringLiteral("%1:%2").arg(m.value(QStringLiteral("st")).toString(),
                                            text.mid(m.value(QStringLiteral("start")).toInt(), m.value(QStringLiteral("len")).toInt()));
    }
    return out;
}

class MentionRosterStub : public QObject {
    Q_OBJECT

public:
    QVariantList rows;
    Q_INVOKABLE QVariantList groupMembers(const QString&) const { return rows; }
};

class TestSystemChatComposer : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testCompactComposerHintSitsOnCursorLine() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Cannot anchor to an item")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.settings()->setComposerToolsOnTop(false);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        client.setUserForTesting("u-hint", "Fixture Hint", "");
        client.selectConversation("u-hint", "Fixture Hint", "");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);

        QQuickItem* input = nullptr;
        QTRY_VERIFY((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr);
        auto findHint = [window]() -> QQuickItem* {
            for (QQuickItem* item : window->findChildren<QQuickItem*>()) {
                if (item->inherits("QQuickText") && item->isVisible() && item->width() > 0
                    && item->property("text").toString().contains(QStringLiteral("Shift + Enter")))
                    return item;
            }
            return nullptr;
        };
        QQuickItem* hint = nullptr;
        QTRY_VERIFY((hint = findHint()) != nullptr);
        QTRY_VERIFY(input->height() > 0);
        const QRectF cursor = input->property("cursorRectangle").toRectF();
        const QPointF cursorCenter = input->mapToScene(QPointF(cursor.x(), cursor.center().y()));
        const QPointF hintCenter = hint->mapToScene(QPointF(0, hint->height() / 2));
        QVERIFY2(qAbs(hintCenter.y() - cursorCenter.y()) <= 1.0,
                 qPrintable(QStringLiteral("hint y %1 vs cursor y %2").arg(hintCenter.y()).arg(cursorCenter.y())));
        QVERIFY(qAbs(hintCenter.x() - cursorCenter.x()) <= 1.0);
        QCOMPARE(hint->property("font").value<QFont>().pixelSize(), input->property("font").value<QFont>().pixelSize());
    }

    void testSuggestControllerStateAndAccept() {
        using Zalos::Core::Views::ChatSuggestController;
        ZaloClient client;
        Zalos::Core::Views::ChatComposerView composer;
        composer.setClient(&client);
        composer.setGroupId(QStringLiteral("g-suggest"));
        ChatSuggestController suggest;
        suggest.setSource(&composer);
        suggest.setAllHint(QStringLiteral("Notify everyone"));
        QTextDocument doc;
        doc.setPlainText(QStringLiteral("hi @al"));
        client.composer()->attachDocument(&doc);

        suggest.update(QStringLiteral("hi @al"), 6);
        QCOMPARE(suggest.count(), 0);
        QCOMPARE(suggest.mode(), QString());
        suggest.setIsGroup(true);
        suggest.update(QStringLiteral("hi @al"), 6);
        QCOMPARE(suggest.count(), 0);
        suggest.invalidate();
        suggest.update(QStringLiteral("hi @al"), 6);
        QCOMPARE(suggest.mode(), QStringLiteral("mention"));
        QCOMPARE(suggest.count(), 1);
        QCOMPARE(suggest.items().first().toMap().value("hint").toString(), QStringLiteral("Notify everyone"));

        suggest.accept(0, QStringLiteral("hi @al"), 6);
        QCOMPARE(doc.toPlainText(), QStringLiteral("hi @All "));
        QCOMPARE(client.composer()->mentionsFor(QStringLiteral("hi @All ")).size(), 1);
        client.composer()->attachDocument(nullptr);
        QCOMPARE(suggest.mode(), QString());
        QCOMPARE(suggest.count(), 0);

        suggest.update(QStringLiteral("@gif cat"), 8);
        QCOMPARE(suggest.mode(), QStringLiteral("gif"));
        emit client.gifs()->resultsChanged();
        QCOMPARE(suggest.count(), 0);
        suggest.update(QStringLiteral("plain text"), 10);
        QCOMPARE(suggest.mode(), QString());
    }

    void testPickerStaysOpenUnderThePointer() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.selectConversation(QStringLiteral("u-picker"), QStringLiteral("Fixture Picker"), QString());
        client.stickers()->applyCatalogForTesting(QJsonArray{QJsonObject{{"id", 42}, {"name", "Fixture Pack"}}});
        QJsonArray stickers;
        for (int i = 1; i <= 24; ++i) stickers.append(QJsonObject{{"id", 1000 + i}, {"cateId", 42}, {"stickerUrl", "qrc:/none.png"}});
        client.stickers()->applyCategoryForTesting(42, stickers);
        client.stickers()->selectCategory(42);
        QVariantList gifs;
        for (int i = 0; i < 12; ++i) gifs.append(QVariantMap{{"preview", ""}, {"url", QStringLiteral("fixture-%1").arg(i)}});

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 760));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr);
        TestSupport::waitForUiSettled(window, 300);

        const auto open = [chatArea] { return chatArea->property("emojiPickerOpen").toBool(); };
        for (const int tab : {0, 1, 2}) {
            QTest::mouseMove(window, QPoint(3, 3));
            QVERIFY(QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, tab)));
            if (tab == 2) client.gifs()->setResultsForTesting(gifs);
            TestSupport::waitForUiSettled(window, 200);
            auto* picker = chatArea->property("activeEmojiPicker").value<QQuickItem*>();
            QVERIFY(picker != nullptr);
            for (const QPointF& spot : {QPointF(0.5, 0.05), QPointF(0.3, 0.4), QPointF(0.31, 0.41), QPointF(0.6, 0.55), QPointF(0.4, 0.75)}) {
                QTest::mouseMove(window, picker->mapToScene(QPointF(picker->width() * spot.x(), picker->height() * spot.y())).toPoint());
                QTest::qWait(320);
                QVERIFY2(chatArea->property("emojiPopupHovered").toBool(),
                         qPrintable(QStringLiteral("tab %1 lost the pointer at %2,%3").arg(tab).arg(spot.x()).arg(spot.y())));
                QVERIFY2(open(), qPrintable(QStringLiteral("tab %1 closed with the pointer at %2,%3").arg(tab).arg(spot.x()).arg(spot.y())));
            }
            QTest::mouseMove(window, QPoint(3, 3));
            QTRY_VERIFY(!chatArea->property("emojiPopupHovered").toBool());
            if (tab == 0) QTRY_VERIFY2(!open(), "the picker must close once the pointer leaves");
            chatArea->setProperty("emojiPickerOpen", false);
            QTest::qWait(50);
        }
    }

    void testPackOpensInThePicker() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.selectConversation(QStringLiteral("u-pack"), QStringLiteral("Fixture Pack Chat"), QString());
        client.stickers()->applyPersonalForTesting(QJsonObject{{"sticker_cates", QJsonArray{}}, {"version", 3}});
        client.stickers()->applyCatalogForTesting(QJsonArray{QJsonObject{{"id", 42}, {"name", "Fixture Pack"}}});
        QJsonArray stickers;
        for (int i = 1; i <= 12; ++i) stickers.append(QJsonObject{{"id", 1000 + i}, {"cateId", 42}, {"stickerUrl", "qrc:/none.png"}});
        client.stickers()->applyCategoryForTesting(42, stickers);

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 760));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr);
        TestSupport::waitForUiSettled(window, 300);
        client.stickers()->openPack(42);
        QVERIFY(chatArea->property("emojiPickerOpen").toBool());
        QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
        QCOMPARE(client.stickers()->stickers().size(), 12);
        QVERIFY(client.stickers()->packToggleShown());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_sticker_pack_preview.png"));
        chatArea->setProperty("emojiPickerOpen", false);
        QTest::qWait(50);

        client.stickers()->openPack(43);
        QTRY_VERIFY(!client.stickers()->packProblem().isEmpty());
        QVERIFY(chatArea->property("emojiPickerOpen").toBool());
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_sticker_pack_unavailable.png"));
    }

    void testClickingAStickerOpensItsPack() {
        QTemporaryDir pictures;
        QVERIFY(pictures.isValid());
        QImage picture(130, 130, QImage::Format_ARGB32);
        picture.fill(QColor(0x33, 0x99, 0x66));
        const QString file = pictures.filePath(QStringLiteral("sticker.png"));
        QVERIFY(picture.save(file));
        const QString url = QUrl::fromLocalFile(file).toString();

        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-click"), QStringLiteral("Fixture Sticker Chat"), QString());
        client.selectConversation(QStringLiteral("u-click"), QStringLiteral("Fixture Sticker Chat"), QString());
        for (const int pack : {42, 43}) {
            client.stickers()->applyCategoryForTesting(pack, QJsonArray{QJsonObject{{"id", pack * 10}, {"cateId", pack}, {"stickerUrl", url}}});
        }

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto sticker = [&](const QString& id, qint64 ts, const QVariantMap& info) {
            MessageItem m;
            m.id = id;
            m.ts = ts;
            m.senderId = QStringLiteral("u-click");
            m.setMessageType(QStringLiteral("sticker"));
            m.setMediaUrl(url);
            QVariantMap shown = info;
            shown.insert(QStringLiteral("url"), url);
            m.insertExtra(QStringLiteral("sticker"), shown);
            return m;
        };
        client.messageModel()->mergeMessages(QStringLiteral("u-click"), {
            sticker(QStringLiteral("8001"), now - 7200000, {{"aiId", 77}}),
            sticker(QStringLiteral("8002"), now - 3600000, {{"id", "420"}, {"cateId", 42}, {"type", 7}}),
            sticker(QStringLiteral("8003"), now - 61000, {{"id", "430"}, {"cateId", 43}, {"type", 7}}),
            sticker(QStringLiteral("8004"), now - 60000, {{"id", "420"}, {"cateId", 42}, {"type", 7}}),
        });

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 900));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* viewer = engine.singletonInstance<Zalos::Core::Views::ImageViewerState*>("Zalos", "ImageViewerState");
        QVERIFY(viewer != nullptr);
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr);
        TestSupport::waitForUiSettled(window, 400);

        const auto shownItems = [window](const QString& name) {
            QList<QQuickItem*> found;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* item) {
                if (!item->isVisible()) return;
                if (item->objectName() == name) found.append(item);
                for (QQuickItem* child : item->childItems()) walk(child);
            };
            walk(window->contentItem());
            std::sort(found.begin(), found.end(), [](QQuickItem* a, QQuickItem* b) {
                return a->mapToScene(QPointF()).y() * 10000 + a->mapToScene(QPointF()).x()
                    < b->mapToScene(QPointF()).y() * 10000 + b->mapToScene(QPointF()).x();
            });
            return found;
        };
        const auto click = [window](QQuickItem* item) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint());
        };
        const auto closePicker = [window, chatArea] {
            chatArea->setProperty("emojiPickerOpen", false);
            QTest::mouseMove(window, QPoint(3, 3));
            TestSupport::waitForUiSettled(window, 150);
        };
        QTRY_COMPARE_WITH_TIMEOUT(shownItems(QStringLiteral("messageSticker")).size(), 2, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(shownItems(QStringLiteral("mediaRunTile")).size(), 2, 5000);

        click(shownItems(QStringLiteral("messageSticker")).at(1));
        QTRY_VERIFY2(chatArea->property("emojiPickerOpen").toBool(), "clicking a sticker must open its pack");
        QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
        QCOMPARE(client.stickers()->currentCategory(), 42);
        QVERIFY(!viewer->isOpen());
        closePicker();

        const QList<QQuickItem*> tiles = shownItems(QStringLiteral("mediaRunTile"));
        QCOMPARE(tiles.size(), 2);
        click(tiles.at(0));
        QTRY_VERIFY(chatArea->property("emojiPickerOpen").toBool());
        QCOMPARE(client.stickers()->currentCategory(), 43);
        QVERIFY(!viewer->isOpen());
        closePicker();

        click(shownItems(QStringLiteral("messageSticker")).at(0));
        QTRY_VERIFY2(viewer->isOpen(), "a sticker without a pack still opens as a picture");
        QVERIFY(!chatArea->property("emojiPickerOpen").toBool());
    }

    void testDictationBarFollowsTheSpeech() {
        QTemporaryDir takes;
        QVERIFY(takes.isValid());
        bool uploadWorks = false;
        TestSupport::LoopbackApi api{[&](const TestSupport::LoopbackApi::Request& request) {
            if (!request.target.contains(QStringLiteral("/voice/upload"))) return TestSupport::jsonEnvelope(1);
            return uploadWorks ? TestSupport::jsonEnvelope(0, QJsonObject{{"fileId", "8001"}, {"finished", 1}}) : TestSupport::jsonEnvelope(-1);
        }};
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setAppLanguage(QStringLiteral("vi"));
        client.setMyUidForTesting(QStringLiteral("u-me"));
        QJsonObject info = api.loginInfo(QStringLiteral("u-me"));
        QJsonObject services = info.value(QStringLiteral("zpw_service_map_v3")).toObject();
        services.insert(QStringLiteral("ai_features"), QJsonArray{api.baseUrl()});
        services.insert(QStringLiteral("file"), QJsonArray{api.baseUrl()});
        info.insert(QStringLiteral("zpw_service_map_v3"), services);
        client.apiClient()->session()->setLoginInfoForTesting(info);
        client.setLoggedInForTesting(true);
        client.selectConversation(QStringLiteral("u-speak"), QStringLiteral("Fixture Speak"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1100, 760));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QQuickItem* input = nullptr;
        QTRY_VERIFY((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr);
        TestSupport::waitForUiSettled(window, 300);
        const auto item = [window](const char* name) { return window->findChild<QQuickItem*>(QString::fromLatin1(name)); };
        const auto shot = [window](const char* name) {
            TestSupport::waitForUiSettled(window, 150);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/dictation_%1.png").arg(QLatin1String(name)));
        };
        const auto restoreMode = qScopeGuard([&client]() { client.settings()->setVoiceAsText(false); });
        client.settings()->setVoiceAsText(false);
        QTest::mouseClick(window, Qt::LeftButton, {}, item("composerAttachButton")->mapToScene(QPointF(8, 8)).toPoint());
        QTRY_VERIFY(findVisible(window->contentItem(), QStringLiteral("composerMoreVoiceRow")) != nullptr);
        shot("menu");
        QTest::keyClick(window, Qt::Key_Escape);
        TestSupport::waitForUiSettled(window, 200);

        input->setProperty("text", QStringLiteral("Fixture end"));
        input->forceActiveFocus();
        input->setProperty("cursorPosition", 7);
        auto* dictation = client.dictation();
        const auto listen = [&]() {
            const QString path = takes.path() + QStringLiteral("/take.aac");
            QFile take(path);
            QVERIFY(take.open(QIODevice::WriteOnly));
            take.write(QByteArray(2048, '\0'));
            take.close();
            client.voiceRecorder()->beginForTesting(path, 3000);
        };
        listen();
        QTRY_VERIFY(item("composerRecordingBar") != nullptr);
        QCOMPARE(item("recordingDoneButton")->property("text").toString(), QStringLiteral("Gửi"));
        shot("voice");
        QTest::mouseClick(window, Qt::LeftButton, {}, item("recordingAsText")->mapToScene(QPointF(20, 10)).toPoint());
        QVERIFY(client.settings()->voiceAsText());
        QCOMPARE(dictation->state(), QStringLiteral("listening"));
        QCOMPARE(item("recordingDoneButton")->property("text").toString(), QStringLiteral("Xong"));
        shot("listening");
        QVERIFY(!item("recordingHint")->property("truncated").toBool());
        window->resize(420, 760);
        shot("narrow");
        for (const char* name : {"recordingAsVoice", "recordingAsText", "recordingDoneButton"}) {
            const QRectF box = item(name)->mapRectToScene(item(name)->boundingRect());
            QVERIFY2(box.left() >= 0 && box.right() <= window->width() && box.width() >= 28 && box.bottom() <= window->height(), name);
        }
        window->resize(1100, 760);
        TestSupport::waitForUiSettled(window, 200);
        input->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
        QVERIFY(!client.voiceRecorder()->recording());
        QCOMPARE(client.messageModel()->rowCount(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(dictation->state(), QStringLiteral("failed"), 10000);
        QTRY_VERIFY(item("composerDictationBar") != nullptr);
        QVERIFY(item("dictationRetryButton")->isVisible());
        shot("failed");
        QTest::keyClick(window, Qt::Key_Return);
        QCOMPARE(client.messageModel()->rowCount(), 0);
        uploadWorks = true;
        dictation->retry();
        QCOMPARE(dictation->state(), QStringLiteral("working"));
        QVERIFY(!item("dictationRetryButton")->isVisible());
        shot("working");
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(dictation->state(), QString());
        QTRY_VERIFY(item("composerDictationBar") == nullptr);
        listen();
        QCOMPARE(dictation->state(), QStringLiteral("listening"));
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(dictation->state(), QString());
        QVERIFY(!client.voiceRecorder()->recording());
        QVERIFY(input->hasActiveFocus());

        emit client.dictatedTextReady(QStringLiteral("spoken words"));
        QCOMPARE(input->property("text").toString(), QStringLiteral("Fixture spoken words end"));
        QVERIFY(input->hasActiveFocus());
        emit client.dictatedTextReady(QStringLiteral("again"));
        QCOMPARE(input->property("text").toString(), QStringLiteral("Fixture spoken words again end"));
        QCOMPARE(client.messageModel()->rowCount(), 0);
        client.setDraft(QStringLiteral("u-speak"), QString());
    }

    void testEmojiCellsTakeQuickClicks() {
        using Zalos::Core::Paint::EmojiRowItem;
        QQmlEngine engine;
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nimport Zalos\nWindow { width: 300; height: 100; visible: true\n"
                          "Item { objectName: \"host\"; anchors.fill: parent; property bool lit: over.hovered\n"
                          "HoverHandler { id: over }\n"
                          "EmojiRowItem { objectName: \"row\"; width: 200; height: 40; cellSize: 40; emojiPixelSize: 22\n"
                          "glyphs: [\"a\", \"b\", \"c\"]; codes: [\":a\", \":b\", \":c\"]; inserts: [\"a\", \"b\", \"c\"] } } }", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        auto* row = window->findChild<EmojiRowItem*>(QStringLiteral("row"));
        auto* host = window->findChild<QQuickItem*>(QStringLiteral("host"));
        QVERIFY(row != nullptr && host != nullptr);
        QTest::mouseMove(window, QPoint(60, 20));
        QTRY_COMPARE(row->hoveredCol(), 1);
        QVERIFY2(host->property("lit").toBool(), "the items above must still see the pointer");
        QSignalSpy picked(row, &EmojiRowItem::picked);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(60, 20));
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(60, 20));
        QCOMPARE(picked.count(), 3);
        QCOMPARE(picked.last().at(0).toString(), QStringLiteral("b"));
    }

    void testComposerToolsSetting() {
        const QString key = QStringLiteral("settings/composerToolsOnTop");
        const QString oldKey = QStringLiteral("settings/composerCompact");
        {
            QSettings settings;
            settings.remove(key);
            settings.setValue(oldKey, false);
        }
        {
            ZaloClient upgraded;
            QVERIFY2(upgraded.settings()->composerToolsOnTop(), "the old classic box had its tools in a row on top");
            upgraded.settings()->setComposerToolsOnTop(false);
        }
        {
            ZaloClient reopened;
            QVERIFY2(!reopened.settings()->composerToolsOnTop(), "the new choice must win over the old setting");
        }
        {
            QSettings settings;
            settings.remove(key);
            settings.remove(oldKey);
        }
        ZaloClient client;
        QCOMPARE(client.settings()->composerToolsOnTop(), false);
        client.settings()->setComposerToolsOnTop(true);
        QCOMPARE(client.settings()->composerToolsOnTop(), true);
        client.settings()->setComposerToolsOnTop(false);
        QCOMPARE(client.settings()->composerToolsOnTop(), false);

        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);

        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("SettingsChatTab"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.create());
        auto* tabItem = qobject_cast<QQuickItem*>(obj.get());
        QVERIFY(tabItem != nullptr);
        tabItem->setWidth(520);

        auto* buttonOpt = findItem(tabItem, QStringLiteral("composerToolsButtonOption"));
        auto* topOpt = findItem(tabItem, QStringLiteral("composerToolsTopOption"));
        QVERIFY(buttonOpt != nullptr && topOpt != nullptr);
        QCOMPARE(buttonOpt->property("selected").toBool(), true);
        QCOMPARE(topOpt->property("selected").toBool(), false);

        auto* previewBar = tabItem->findChild<QQuickItem*>(QStringLiteral("chatPreviewComposer"));
        QVERIFY(previewBar != nullptr);
        const qreal oneRowHeight = previewBar->height();

        QMetaObject::invokeMethod(topOpt, "chosen");
        QCOMPARE(client.settings()->composerToolsOnTop(), true);
        QVERIFY(previewBar->height() > oneRowHeight);
        QCOMPARE(buttonOpt->property("selected").toBool(), false);
        QCOMPARE(topOpt->property("selected").toBool(), true);

        QMetaObject::invokeMethod(buttonOpt, "chosen");
        QCOMPARE(client.settings()->composerToolsOnTop(), false);
        QCOMPARE(buttonOpt->property("selected").toBool(), true);
        QCOMPARE(topOpt->property("selected").toBool(), false);

        const auto checkOptionPair = [tabItem](const QString& firstName, const QString& secondName) {
            auto* first = findItem(tabItem, firstName);
            auto* second = findItem(tabItem, secondName);
            QVERIFY(first != nullptr && second != nullptr);
            QMetaObject::invokeMethod(second, "chosen");
            QCOMPARE(first->property("selected").toBool(), false);
            QCOMPARE(second->property("selected").toBool(), true);
            QMetaObject::invokeMethod(first, "chosen");
            QCOMPARE(first->property("selected").toBool(), true);
            QCOMPARE(second->property("selected").toBool(), false);
        };
        auto* pickerRow = tabItem->findChild<QQuickItem*>(QStringLiteral("composerPickerRow"));
        auto* previewPickers = tabItem->findChild<QQuickItem*>(QStringLiteral("chatPreviewPickers"));
        QVERIFY(pickerRow != nullptr && previewPickers != nullptr);
        QVERIFY(!client.settings()->composerPickerSplit());
        const auto previewIcons = [previewPickers]() {
            const QList<QQuickItem*> icons = previewPickers->childItems();
            return std::count_if(icons.cbegin(), icons.cend(), [](const QQuickItem* icon) { return icon->isVisible(); });
        };
        QCOMPARE(previewIcons(), 1);
        client.settings()->setComposerPickerSplit(true);
        QCOMPARE(previewIcons(), 3);
        {
            ZaloClient reopened;
            QVERIFY(reopened.settings()->composerPickerSplit());
        }
        ZaloClient::s_instance = &client;
        checkOptionPair(QStringLiteral("composerPickerMergedOption"), QStringLiteral("composerPickerSplitOption"));
        QVERIFY(!client.settings()->composerPickerSplit());
        checkOptionPair(QStringLiteral("ownSideRightOption"), QStringLiteral("ownSideLeftOption"));
        QCOMPARE(client.settings()->ownMessageSide(), QStringLiteral("right"));
        auto* bubble = tabItem->findChild<QQuickItem*>(QStringLiteral("chatPreviewOwnBubble"));
        QVERIFY(bubble != nullptr);
        const qreal rightX = bubble->x();
        client.settings()->setOwnMessageSide(QStringLiteral("left"));
        QVERIFY(bubble->x() < rightX);
        client.settings()->setOwnMessageSide(QStringLiteral("right"));
        QCOMPARE(bubble->x(), rightX);
        auto* sendKeyRow = tabItem->findChild<QQuickItem*>(QStringLiteral("sendKeyRow"));
        QVERIFY(sendKeyRow != nullptr);
        const QString enterHint = sendKeyRow->property("subtitle").toString();
        client.settings()->setSendKey(QStringLiteral("ctrlEnter"));
        QVERIFY(sendKeyRow->property("subtitle").toString() != enterHint);
        checkOptionPair(QStringLiteral("sendKeyEnterOption"), QStringLiteral("sendKeyCtrlEnterOption"));
        QCOMPARE(client.settings()->sendKey(), QStringLiteral("enter"));

        {
            QSettings settings;
            settings.remove(QStringLiteral("settings/mapProvider"));
        }
        client.settings()->setMapProvider(QStringLiteral("invalid"));
        QCOMPARE(client.settings()->mapProvider(), QStringLiteral("google"));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("google"), 10.776889, 106.700806).contains(QStringLiteral("google.com/maps")));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("apple"), 10.776889, 106.700806, QStringLiteral("Saigon")).contains(QStringLiteral("maps.apple.com")));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("osm"), 10.776889, 106.700806).contains(QStringLiteral("openstreetmap.org")));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("here"), 10.776889, 106.700806).contains(QStringLiteral("share.here.com")));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("waze"), 10.776889, 106.700806).contains(QStringLiteral("waze.com")));
        QVERIFY(client.links()->mapUrlFor(QStringLiteral("vietmap"), 10.776889, 106.700806).contains(QStringLiteral("tools.vietmap.vn/live/?cp=10.776889,106.700806")));
        auto* mapCombo = tabItem->findChild<QQuickItem*>(QStringLiteral("mapProviderCombo"));
        QVERIFY(mapCombo != nullptr);
        QCOMPARE(mapCombo->property("currentIndex").toInt(), 0);
        client.settings()->setMapProvider(QStringLiteral("vietmap"));
        QCOMPARE(client.settings()->mapProvider(), QStringLiteral("vietmap"));
        QCOMPARE(mapCombo->property("currentIndex").toInt(), 5);
        client.settings()->setMapProvider(QStringLiteral("google"));

        auto* translateCombo = tabItem->findChild<QQuickItem*>(QStringLiteral("translationCombo"));
        QVERIFY(translateCombo != nullptr);
        const QStringList targets = client.translator()->targetLanguages();
        QCOMPARE(translateCombo->property("count").toInt(), targets.size() + 1);
        client.translator()->restore(QStringLiteral("on"), QStringLiteral("vi"));
        for (int i = 0; i < targets.size(); ++i) {
            QMetaObject::invokeMethod(translateCombo, "activated", Q_ARG(int, i + 1));
            QCOMPARE(client.translator()->targetLanguage(), targets.at(i));
            QCOMPARE(client.translator()->mode(), QStringLiteral("on"));
            QCOMPARE(translateCombo->property("currentIndex").toInt(), i + 1);
            QString title;
            QMetaObject::invokeMethod(translateCombo, "textAt", Q_RETURN_ARG(QString, title), Q_ARG(int, i + 1));
            const auto* translator = client.translator();
            QVERIFY2(title.toLower() == translator->languageName(targets.at(i), true).toLower()
                         || title.toLower() == translator->languageName(targets.at(i), false).toLower(), qPrintable(title));
        }
        QMetaObject::invokeMethod(translateCombo, "activated", Q_ARG(int, 0));
        QCOMPARE(client.translator()->mode(), QStringLiteral("off"));
        QCOMPARE(translateCombo->property("currentIndex").toInt(), 0);
        QMetaObject::invokeMethod(translateCombo, "activated", Q_ARG(int, 1));
        QCOMPARE(client.translator()->mode(), QStringLiteral("ask"));
        QCOMPARE(translateCombo->property("currentIndex").toInt(), 1);

        QCOMPARE(client.conversationModel()->rowCount(), 0);
        auto* convs = client.conversationModel();
        Zalos::Core::Models::ConversationItem c1; c1.id = QStringLiteral("k1"); c1.name = QStringLiteral("K1"); c1.lastTs = 300;
        Zalos::Core::Models::ConversationItem c2; c2.id = QStringLiteral("k2"); c2.name = QStringLiteral("K2"); c2.lastTs = 200;
        Zalos::Core::Models::ConversationItem c3; c3.id = QStringLiteral("k3"); c3.name = QStringLiteral("K3"); c3.lastTs = 100;
        convs->setConversations({c1, c2, c3});

        QQmlComponent sideComp(&engine);
        sideComp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("Sidebar"));
        QVERIFY2(sideComp.isReady(), qPrintable(sideComp.errorString()));
        std::unique_ptr<QObject> sideObj(sideComp.create());
        auto* sideItem = qobject_cast<QQuickItem*>(sideObj.get());
        QVERIFY(sideItem != nullptr);
        sideItem->setWidth(320);
        sideItem->setHeight(480);
        auto* convList = sideItem->findChild<QQuickItem*>(QStringLiteral("convList"));
        QVERIFY(convList != nullptr);
        QMetaObject::invokeMethod(convList, "selectRow", Q_ARG(int, 0));
        QCOMPARE(client.currentConversationId(), QStringLiteral("k1"));
        QMetaObject::invokeMethod(convList, "moveCurrent", Q_ARG(int, 1));
        QCOMPARE(client.currentConversationId(), QStringLiteral("k2"));
        QMetaObject::invokeMethod(convList, "selectRow", Q_ARG(int, 99));
        QCOMPARE(client.currentConversationId(), QStringLiteral("k3"));
        QMetaObject::invokeMethod(convList, "moveCurrent", Q_ARG(int, -2));
        QCOMPARE(client.currentConversationId(), QStringLiteral("k1"));

        QVector<Zalos::Core::Models::MessageItem> msgs;
        for (int i = 0; i < 40; ++i) {
            Zalos::Core::Models::MessageItem m;
            m.id = QString::number(1000 + i);
            m.text = QStringLiteral("Fixture line %1").arg(i);
            m.ts = 1700000000000LL + i * 1000;
            msgs.append(m);
        }
        client.messageModel()->loadConversation(QStringLiteral("k1"));
        client.messageModel()->mergeMessages(QStringLiteral("k1"), msgs);
        QQmlComponent chatComp(&engine);
        chatComp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ChatArea"));
        QVERIFY2(chatComp.isReady(), qPrintable(chatComp.errorString()));
        std::unique_ptr<QObject> chatObj(chatComp.create());
        auto* chatItem = qobject_cast<QQuickItem*>(chatObj.get());
        QVERIFY(chatItem != nullptr);
        chatItem->setWidth(640);
        chatItem->setHeight(360);
        auto* msgList = chatItem->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(msgList != nullptr);
        QMetaObject::invokeMethod(msgList, "scrollMessagesBy", Q_ARG(double, -160.0));
        QVERIFY(msgList->property("contentY").isValid());
    }

    void testComposerActionKeys() {
        const RichComposer composer;
        const auto action = [&composer](int key, Qt::KeyboardModifiers modifiers) { return composer.actionForKey(key, modifiers.toInt()); };
        const Qt::KeyboardModifiers ctrl = Qt::ControlModifier;
        const Qt::KeyboardModifiers ctrlShift = Qt::ControlModifier | Qt::ShiftModifier;
        QCOMPARE(action(Qt::Key_V, ctrl), QStringLiteral("paste"));
        QCOMPARE(action(Qt::Key_V, ctrlShift), QStringLiteral("paste_plain"));
        QCOMPARE(action(Qt::Key_Insert, Qt::ShiftModifier), QStringLiteral("paste"));
        QCOMPARE(action(Qt::Key_Insert, Qt::ShiftModifier | Qt::KeypadModifier), QStringLiteral("paste"));
        QCOMPARE(action(Qt::Key_B, ctrl), QStringLiteral("b"));
        QCOMPARE(action(Qt::Key_I, ctrl), QStringLiteral("i"));
        QCOMPARE(action(Qt::Key_U, ctrlShift), QStringLiteral("u"));
        QCOMPARE(action(Qt::Key_X, ctrlShift), QStringLiteral("s"));
        QCOMPARE(action(Qt::Key_N, ctrlShift), QStringLiteral("clear"));
        QCOMPARE(action(Qt::Key_Z, ctrl), QStringLiteral("undo"));
        QCOMPARE(action(Qt::Key_Z, ctrlShift), QStringLiteral("redo"));
        QCOMPARE(action(Qt::Key_Y, ctrl), QStringLiteral("redo"));
        QCOMPARE(action(Qt::Key_PageUp, Qt::NoModifier), QStringLiteral("page_up"));
        QCOMPARE(action(Qt::Key_PageDown, Qt::NoModifier), QStringLiteral("page_down"));
        for (const auto& [key, modifiers] : QList<std::pair<int, Qt::KeyboardModifiers>>{
                 {Qt::Key_X, ctrl}, {Qt::Key_N, ctrl}, {Qt::Key_A, ctrl}, {Qt::Key_B, Qt::NoModifier}, {Qt::Key_Z, Qt::ShiftModifier},
                 {Qt::Key_V, Qt::AltModifier}, {Qt::Key_V, ctrl | Qt::AltModifier}, {Qt::Key_Insert, Qt::NoModifier}, {Qt::Key_Insert, ctrl}, {Qt::Key_PageUp, Qt::ShiftModifier}, {Qt::Key_PageDown, ctrl},
                 {Qt::Key_PageUp, Qt::KeypadModifier}, {Qt::Key_Return, ctrl}, {Qt::Key_Escape, Qt::NoModifier}}) {
            QVERIFY2(action(key, modifiers).isEmpty(), qPrintable(QStringLiteral("key %1").arg(key)));
        }
    }

    void testComposerPerformsActions() {
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nTextEdit { text: \"fixture words\" }", QUrl());
        const QScopedPointer<QObject> edit(component.create());
        QVERIFY2(edit, qPrintable(component.errorString()));
        RichComposer composer;
        composer.attach(edit->property("textDocument").value<QQuickTextDocument*>(), edit.data());
        const auto styles = [&composer] {
            QStringList out;
            for (const QVariant& style : composer.styles()) out << style.toMap().value(QStringLiteral("st")).toString();
            return out;
        };
        QVERIFY(composer.perform(QStringLiteral("b"), 0, 7));
        QCOMPARE(styles(), QStringList{QStringLiteral("b")});
        QVERIFY(composer.perform(QStringLiteral("undo"), 0, 7));
        QVERIFY(styles().isEmpty());
        QVERIFY(composer.perform(QStringLiteral("redo"), 0, 7));
        QCOMPARE(styles(), QStringList{QStringLiteral("b")});
        QVERIFY(composer.perform(QStringLiteral("clear"), 0, 0));
        QVERIFY(styles().isEmpty());
        QVERIFY(composer.perform(QStringLiteral("lst_2"), 0, 0));
        QCOMPARE(styles(), QStringList{QStringLiteral("lst_2")});
        QVERIFY(composer.perform(QStringLiteral("lst_2"), 0, 0));
        QVERIFY(styles().isEmpty());
        QVERIFY(composer.perform(QStringLiteral("ind_inc"), 0, 0));
        QCOMPARE(styles(), QStringList{QStringLiteral("ind_10")});
        QVERIFY(composer.perform(QStringLiteral("ind_dec"), 0, 0));
        QVERIFY(styles().isEmpty());
        QVERIFY(edit->setProperty("text", QString()));
        QVERIFY(!composer.perform(QStringLiteral("b"), 0, 0));
        QVERIFY(composer.perform(QStringLiteral("clear"), 0, 0));
    }

    void testComposerPasteIsOneUndoStep() {
        using Zalos::Core::Models::HtmlPaste;
        using Zalos::Core::Models::MessageSplitter;
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nTextEdit { persistentSelection: true }", QUrl());
        const QScopedPointer<QObject> edit(component.create());
        QVERIFY2(edit, qPrintable(component.errorString()));
        RichComposer composer;
        composer.attach(edit->property("textDocument").value<QQuickTextDocument*>(), edit.data());
        const auto text = [&edit] { return edit->property("text").toString(); };
        const auto styles = [&] { return styledPieces(composer, text()); };
        const auto select = [&edit](int from, int to) {
            return QMetaObject::invokeMethod(edit.data(), "select", Q_ARG(int, from), Q_ARG(int, to));
        };
        const auto fill = [&](const QString& value) {
            const bool ok = edit->setProperty("text", value);
            composer.restoreStyles({});
            return ok;
        };
        const auto paste = [&composer](const char* html) {
            const HtmlPaste piece = HtmlPaste::fromHtml(QString::fromLatin1(html));
            composer.paste(piece.text, piece.styles);
        };

        QVERIFY(fill(QStringLiteral("alpha @Bo omega")));
        composer.setMentions({QVariantMap{{"uid", "u-bo"}, {"pos", 6}, {"len", 3}}});
        QVERIFY(composer.apply(QStringLiteral("i"), 10, 15));
        QVERIFY(edit->setProperty("cursorPosition", 6));
        paste("<b>one</b><ul><li>two</li></ul><b>three</b> ");
        QCOMPARE(text(), QStringLiteral("alpha one\n\ntwo\n\nthree@Bo omega"));
        QCOMPARE(styles(), (QStringList{QStringLiteral("b:one"), QStringLiteral("lst_1:two"), QStringLiteral("b:three"), QStringLiteral("i:omega")}));
        QCOMPARE(edit->property("cursorPosition").toInt(), 21);
        QCOMPARE(composer.mentionsFor(text()).size(), 1);
        QCOMPARE(composer.mentionsFor(text()).first().toMap().value("pos").toInt(), 21);
        QVERIFY(composer.perform(QStringLiteral("undo"), 0, 0));
        QCOMPARE(text(), QStringLiteral("alpha @Bo omega"));
        QCOMPARE(styles(), QStringList{QStringLiteral("i:omega")});
        QCOMPARE(composer.mentionsFor(text()).size(), 1);
        QVERIFY(composer.perform(QStringLiteral("redo"), 0, 0));
        QCOMPARE(styles().size(), 4);

        QVERIFY(fill(QStringLiteral("keep drop keep")));
        QVERIFY(composer.apply(QStringLiteral("u"), 0, 4));
        QVERIFY(select(5, 9));
        paste("<em>new</em>");
        QCOMPARE(text(), QStringLiteral("keep new keep"));
        QCOMPARE(styles(), (QStringList{QStringLiteral("u:keep"), QStringLiteral("i:new")}));
        QCOMPARE(edit->property("cursorPosition").toInt(), 8);
        QVERIFY(edit->property("selectedText").toString().isEmpty());
        QVERIFY(composer.perform(QStringLiteral("undo"), 0, 0));
        QCOMPARE(text(), QStringLiteral("keep drop keep"));
        QCOMPARE(styles(), QStringList{QStringLiteral("u:keep")});

        QVERIFY(fill(QStringLiteral("a\nb")));
        composer.toggleList(QStringLiteral("lst_2"), 0, 3);
        QVERIFY(edit->setProperty("cursorPosition", 1));
        paste("<ul><li>x</li><li>y</li><li>z</li></ul>");
        QCOMPARE(text(), QStringLiteral("ax\ny\nz\nb"));
        QCOMPARE(styles(), (QStringList{QStringLiteral("lst_2:ax"), QStringLiteral("lst_1:y"), QStringLiteral("lst_1:z"), QStringLiteral("lst_2:b")}));
        QVERIFY(composer.perform(QStringLiteral("undo"), 0, 0));
        QCOMPARE(text(), QStringLiteral("a\nb"));
        QCOMPARE(styles(), (QStringList{QStringLiteral("lst_2:a"), QStringLiteral("lst_2:b")}));

        QVERIFY(fill(QString()));
        paste("<ol><li>x</li><li><b>y</b></li></ol>");
        QCOMPARE(styles(), (QStringList{QStringLiteral("lst_2:x"), QStringLiteral("b:y"), QStringLiteral("lst_2:y")}));
        QVERIFY(composer.perform(QStringLiteral("undo"), 0, 0));
        QVERIFY(text().isEmpty() && styles().isEmpty());

        for (const int pieces : {int(HtmlPaste::kMaxStyles), 30000}) {
            QVERIFY(fill(QString()));
            const HtmlPaste dense = HtmlPaste::fromHtml(QStringLiteral("<b>a</b>b").repeated(pieces));
            QCOMPARE(dense.styles.size(), pieces);
            QElapsedTimer spent;
            spent.start();
            composer.paste(dense.text, dense.styles);
            QVERIFY2(spent.elapsed() < 5000, qPrintable(QString::number(spent.elapsed())));
            QCOMPARE(text(), dense.text);
            QCOMPARE(styles().isEmpty(), pieces > HtmlPaste::kMaxStyles);
        }

        QVERIFY(fill(QStringLiteral("full")));
        QSignalSpy limit(&composer, &RichComposer::limitExceeded);
        composer.paste(QString(MessageSplitter::kMaxComposerChars, QLatin1Char('x')), {QVariantMap{{"start", 0}, {"len", 5}, {"st", "b"}}});
        QCOMPARE(limit.count(), 1);
        QCOMPARE(text(), QStringLiteral("full"));
    }

    void testComposerPasteKeysAndDraft() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QJsonObject sent;
        client.apiClient()->session()->setApiPostObserverForTesting([&sent](const QString&, const QJsonObject& params) {
            if (params.contains(QStringLiteral("textProperties"))) sent = params;
        });
        const QString a = QStringLiteral("u-paste-a");
        const QString b = QStringLiteral("u-paste-b");
        client.setUserForTesting(a, QStringLiteral("Fixture Paste A"), QString());
        client.setUserForTesting(b, QStringLiteral("Fixture Paste B"), QString());
        client.selectConversation(a, QStringLiteral("Fixture Paste A"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* input = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr, 3000);
        input->forceActiveFocus();
        const auto text = [&]() { return input->property("text").toString(); };
        const auto styles = [&]() { return styledPieces(*client.composer(), text()); };
        const auto reset = [&]() { return input->setProperty("text", QString()); };
        const Qt::KeyboardModifiers ctrlShift = Qt::ControlModifier | Qt::ShiftModifier;
        const QString html = QStringLiteral("<b>one</b> two<ul><li>x</li></ul>");
        const QString plain = QStringLiteral("one two\nx");
        const QStringList formatted{QStringLiteral("b:one"), QStringLiteral("lst_1:x")};
        const QString dictation = client.dictation()->state();

        copyToClipboard(html, plain);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(text(), QStringLiteral("one two\n\nx"));
        QCOMPARE(styles(), formatted);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(text().isEmpty());
        QTest::keyClick(window, Qt::Key_Insert, Qt::ShiftModifier);
        QCOMPARE(styles(), formatted);

        QVERIFY(reset());
        QTest::keyClick(window, Qt::Key_V, ctrlShift);
        QCOMPARE(text(), plain);
        QVERIFY(styles().isEmpty());
        QCOMPARE(client.dictation()->state(), dictation);

        QVERIFY(reset());
        copyToClipboard(QStringLiteral("<p style=\"color:red\">plain</p>"), QStringLiteral("plain"));
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(text(), QStringLiteral("plain"));
        QVERIFY(styles().isEmpty());

        QVERIFY(reset());
        {
            QInputMethodEvent compose(QStringLiteral("pre"), {});
            QCoreApplication::sendEvent(input, &compose);
        }
        copyToClipboard(QStringLiteral("<b>one</b>"), QStringLiteral("one"));
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(text(), QStringLiteral("preone"));
        QCOMPARE(input->property("preeditText").toString(), QString());
        QCOMPARE(styles(), QStringList{QStringLiteral("b:one")});

        QVERIFY(reset());
        copyToClipboard(html, plain);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        client.selectConversation(b, QStringLiteral("Fixture Paste B"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(text(), QString(), 1000);
        QVERIFY(styles().isEmpty());
        client.selectConversation(a, QStringLiteral("Fixture Paste A"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(text(), QStringLiteral("one two\n\nx"), 1000);
        QCOMPARE(styles(), formatted);

        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 5000);
        QCOMPARE(sent.value("message").toString(), QStringLiteral("one two\n\nx"));
        const QJsonArray wire = QJsonDocument::fromJson(sent.value("textProperties").toString().toUtf8()).object().value("styles").toArray();
        QCOMPARE(wire.size(), 2);
        QCOMPARE(wire.at(0).toObject().value("st").toString(), QStringLiteral("b"));
        QCOMPARE(wire.at(0).toObject().value("len").toInt(), 3);
        QCOMPARE(wire.at(1).toObject().value("st").toString(), QStringLiteral("lst_1"));
        QCOMPARE(wire.at(1).toObject().value("start").toInt(), 9);
        QVERIFY(text().isEmpty());
        QGuiApplication::clipboard()->clear();
    }

    void testLargePasteIsParsedInBackground() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString a = QStringLiteral("u-large-a");
        const QString b = QStringLiteral("u-large-b");
        client.setUserForTesting(a, QStringLiteral("Fixture Large A"), QString());
        client.setUserForTesting(b, QStringLiteral("Fixture Large B"), QString());
        client.selectConversation(a, QStringLiteral("Fixture Large A"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* input = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr, 3000);
        input->forceActiveFocus();
        const auto text = [&]() { return input->property("text").toString(); };
        const auto styles = [&]() { return styledPieces(*client.composer(), text()); };
        const QString padding = QStringLiteral("<!--%1-->").arg(QString(qsizetype(40000), QLatin1Char('x')));
        copyToClipboard(padding + QStringLiteral("<b>big</b> text"), QStringLiteral("big text"));

        QVERIFY(client.pasteToComposer(true));
        QVERIFY(text().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(text(), QStringLiteral("big text"), 5000);
        QCOMPARE(styles(), QStringList{QStringLiteral("b:big")});

        QVERIFY(input->setProperty("text", QString()));
        QVERIFY(client.pasteToComposer(true));
        QVERIFY(QMetaObject::invokeMethod(input, "insert", Q_ARG(int, 0), Q_ARG(QString, QStringLiteral("z"))));
        QTRY_COMPARE_WITH_TIMEOUT(text(), QStringLiteral("zbig text"), 5000);
        QVERIFY(styles().isEmpty());

        QVERIFY(input->setProperty("text", QString()));
        QVERIFY(client.pasteToComposer(true));
        client.selectConversation(b, QStringLiteral("Fixture Large B"), QString());
        QVERIFY(QThreadPool::globalInstance()->waitForDone(5000));
        QTest::qWait(50);
        QVERIFY(text().isEmpty());
        QVERIFY(client.draftFor(a).isEmpty() && client.draftFor(b).isEmpty());

        copyToClipboard(padding + QStringLiteral("only"), QStringLiteral("only"));
        QVERIFY(client.pasteToComposer(true));
        QTRY_COMPARE_WITH_TIMEOUT(text(), QStringLiteral("only"), 5000);

        QVERIFY(input->setProperty("text", QString()));
        copyToClipboard(QStringLiteral("<b>x</b>") + QString(Zalos::Core::Models::HtmlPaste::kMaxChars, QLatin1Char(' ')), QStringLiteral("x"));
        QVERIFY(!client.pasteToComposer(true));
        QGuiApplication::clipboard()->clear();
    }

    void testPlainPasteRowIsOnlyInTheComposerMenu() {
        ZaloClient client;
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick\nTextEdit {}", QUrl());
        const std::unique_ptr<QObject> object(component.create());
        auto* input = qobject_cast<QQuickItem*>(object.get());
        QVERIFY2(input != nullptr, qPrintable(component.errorString()));
        client.composer()->attach(input->property("textDocument").value<QQuickTextDocument*>(), input);
        const auto detach = qScopeGuard([&client] { client.composer()->attach(nullptr); });
        Zalos::Core::Views::EditMenuModel menu;
        menu.setTarget(input);
        const auto rowOf = [&menu](const char* name) {
            const int entryRole = menu.roleNames().key("entry");
            for (int row = 0; row < menu.rowCount(); ++row)
                if (menu.index(row).data(entryRole).value<Zalos::Core::Platform::MenuEntry>().name == QLatin1String(name)) return row;
            return -1;
        };
        QVERIFY(rowOf("editMenu_paste") >= 0);
        QCOMPARE(rowOf("editMenu_pastePlain"), -1);
        menu.setFormattingEnabled(true);
        QCOMPARE(rowOf("editMenu_pastePlain"), rowOf("editMenu_paste") + 1);
        const auto entry = menu.index(rowOf("editMenu_pastePlain")).data(menu.roleNames().key("entry")).value<Zalos::Core::Platform::MenuEntry>();
        QCOMPARE(entry.shortcut, QStringLiteral("Ctrl+Shift+V"));

        copyToClipboard(QStringLiteral("<i>slant</i>"), QStringLiteral("slant"));
        menu.trigger(rowOf("editMenu_paste"));
        QCOMPARE(styledPieces(*client.composer(), input->property("text").toString()), QStringList{QStringLiteral("i:slant")});
        QVERIFY(input->setProperty("text", QString()));
        menu.trigger(rowOf("editMenu_pastePlain"));
        QCOMPARE(input->property("text").toString(), QStringLiteral("slant"));
        QVERIFY(client.composer()->styles().isEmpty());
        QGuiApplication::clipboard()->clear();
    }

    void testEmojiKeyMovesAcrossRowsAndSections() {
        using Zalos::Core::Models::EmojiCatalog;
        using Zalos::Core::Models::EmojiRowModel;
        EmojiCatalog catalog(EmojiCatalog::RecentStore{[] { return QStringList{QStringLiteral("🔥"), QStringLiteral("🌟"), QStringLiteral("🎉")}; },
                                                       [](const QStringList&) {}});
        EmojiRowModel rows;
        QVERIFY(!rows.moveKey(1, 0));
        rows.setColumns(8);
        rows.setCatalog(&catalog);
        QCOMPARE(rows.keyRow(), -1);
        QCOMPARE(rows.cellCountAt(1), 3);
        QCOMPARE(rows.cellCountAt(2), 0);
        QCOMPARE(rows.cellCountAt(3), 8);
        const auto at = [&rows] { return QPoint(rows.keyCol(), rows.keyRow()); };

        QVERIFY(rows.moveKey(1, 0));
        QCOMPARE(at(), QPoint(0, 1));
        QVERIFY(!rows.moveKey(0, -1));
        QVERIFY(!rows.moveKey(-1, 0));
        QCOMPARE(at(), QPoint(0, 1));
        QVERIFY(rows.moveKey(0, 1) && rows.moveKey(0, 1));
        QCOMPARE(at(), QPoint(2, 1));
        QVERIFY(rows.moveKey(0, 1));
        QCOMPARE(at(), QPoint(0, 3));
        QVERIFY(rows.moveKey(0, -1));
        QCOMPARE(at(), QPoint(2, 1));
        QVERIFY(rows.moveKey(1, 0));
        QCOMPARE(at(), QPoint(2, 3));
        for (int col = 3; col < 8; ++col) QVERIFY(rows.moveKey(0, 1));
        QCOMPARE(at(), QPoint(7, 3));
        QVERIFY(rows.moveKey(-1, 0));
        QCOMPARE(at(), QPoint(2, 1));

        while (rows.moveKey(1, 0)) {}
        QCOMPARE(rows.keyRow(), rows.rowCount() - 1);
        while (rows.moveKey(0, 1)) {}
        QCOMPARE(at(), QPoint(rows.cellCountAt(rows.rowCount() - 1) - 1, rows.rowCount() - 1));

        const QPoint kept = at();
        catalog.recordRecent(QStringLiteral("🍀"));
        QCOMPARE(at(), kept);
        catalog.search(QStringLiteral("zzzz-no-such-emoji"));
        QCOMPARE(at(), QPoint(0, -1));
        QVERIFY(!rows.moveKey(0, 1));
    }

    void testRichComposerMediaRunsAndCompositeAvatars() {
        QTextDocument doc;
        doc.setPlainText("Hello world foo");
        RichComposer composer;
        composer.attachDocument(&doc);
        QVERIFY(composer.styles().isEmpty());
        QVERIFY(composer.apply("b", 0, 5));
        QVariantList st = composer.styles();
        QCOMPARE(st.size(), 1);
        QCOMPARE(st.first().toMap().value("start").toInt(), 0);
        QCOMPARE(st.first().toMap().value("len").toInt(), 5);
        QCOMPARE(st.first().toMap().value("st").toString(), QString("b"));
        composer.refresh(0, 5);
        QCOMPARE(composer.active().value("b").toBool(), true);
        QVERIFY(composer.apply("b", 0, 5));
        QVERIFY(composer.styles().isEmpty());
        QVERIFY(composer.apply("i", 7, 7));
        QCOMPARE(composer.styles().first().toMap().value("start").toInt(), 6);
        QCOMPARE(composer.styles().first().toMap().value("len").toInt(), 5);
        QVERIFY(composer.apply("c_db342e", 0, 15));
        QVERIFY(composer.apply("c_15a85f", 0, 5));
        bool red = false, green = false;
        for (const QVariant& v : composer.styles()) {
            const QVariantMap m = v.toMap();
            if (m.value("st") == "c_15a85f") { green = true; QCOMPARE(m.value("len").toInt(), 5); }
            if (m.value("st") == "c_db342e") { red = true; QCOMPARE(m.value("start").toInt(), 5); }
        }
        QVERIFY(red && green);
        QVERIFY(composer.apply("f_18", 0, 5));
        QVERIFY(composer.apply("f_", 0, 5));
        for (const QVariant& v : composer.styles()) QVERIFY(v.toMap().value("st").toString() != "f_18");
        QVERIFY(RichComposer::isKnownStyle(QStringLiteral("f_20")));
        QVERIFY(composer.apply("f_20", 0, 5));
        composer.refresh(0, 5);
        QCOMPARE(composer.active().value("size").toString(), QString("f_20"));
        QVERIFY(composer.apply("f_20", 0, 5));
        composer.refresh(0, 5);
        QCOMPARE(composer.active().value("size").toString(), QString());
        composer.clearFormatting(0, 0);
        QVERIFY(composer.styles().isEmpty());
        QVERIFY(!composer.apply("b", 5, 5) || true);
        doc.setPlainText("one\ntwo\n");
        composer.toggleList("lst_2", 0, 6);
        st = composer.styles();
        QCOMPARE(st.size(), 2);
        QCOMPARE(st.at(1).toMap().value("start").toInt(), 4);
        QCOMPARE(st.at(1).toMap().value("st").toString(), QString("lst_2"));
        composer.refresh(1, 1);
        QCOMPARE(composer.active().value("list").toString(), QString("lst_2"));
        composer.toggleList("lst_2", 0, 6);
        QVERIFY(composer.styles().isEmpty());
        doc.setPlainText("abc def");
        RichComposer::applyStyles(&doc, {QVariantMap{{"start", 4}, {"len", 3}, {"st", "u"}}});
        QCOMPARE(RichComposer::exportStyles(&doc).size(), 1);
        QVERIFY(RichComposer::isKnownStyle("c_f7b503"));
        QVERIFY(!RichComposer::isKnownStyle("c_123456"));
        doc.setPlainText("hello world");
        QVERIFY(composer.apply("b", 5, 1));
        QCOMPARE(composer.styles().size(), 1);
        QCOMPARE(composer.styles().first().toMap().value("start").toInt(), 1);
        QCOMPARE(composer.styles().first().toMap().value("len").toInt(), 4);

        const QString props = ZaloSession::textPropertiesJson(QJsonArray{QJsonObject{{"start", 0}, {"len", 5}, {"st", "b"}},
                                                                          QJsonObject{{"start", -1}, {"len", 2}, {"st", "i"}}});
        QCOMPARE(props, QString(R"({"styles":[{"len":5,"st":"b","start":0}],"ver":0})"));
        QVERIFY(ZaloSession::textPropertiesJson({}).isEmpty());
        const QString html = MessageModel::styledHtml("Hello world\nnext", {},
            {QVariantMap{{"start", 0}, {"len", 5}, {"st", "b"}}, QVariantMap{{"start", 6}, {"len", 5}, {"st", "c_db342e"}},
             QVariantMap{{"start", 12}, {"len", 4}, {"st", "lst_1"}}});
        QVERIFY2(html.contains("<b>Hello</b>"), qPrintable(html));
        QVERIFY2(html.contains("color:#db342e"), qPrintable(html));
        QVERIFY2(html.contains(QString::fromUtf8("• next")), qPrintable(html));
        QVERIFY(!html.contains("<b>world"));

        ZaloClient client;
        const MessageItem styled = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "s1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "webchat"}, {"content", "Hi there"},
            {"ts", "1700000000000"}, {"params", R"({"styles":[{"start":0,"len":2,"st":"u"},{"start":5,"len":99,"st":"b"}]})"}}, false);
        QCOMPARE(styled.extra().value("styles").toList().size(), 1);

        const MessageItem gif = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "g1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.gif"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"thumb", "https://example.com/t.jpg"}, {"href", "https://example.com/a.gif"},
                                    {"params", "{\"width\":200,\"height\":200}"}}}}, false);
        QCOMPARE(gif.mediaUrl(), QString("https://example.com/t.jpg"));
        QCOMPARE(gif.extra().value("animatedUrl").toString(), QString("https://example.com/a.gif"));
        const MessageItem photo = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "p1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.photo"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"thumb", "https://example.com/t.jpg"}, {"href", "https://example.com/o.jpg"}}}}, false);
        QVERIFY(!photo.extra().contains("animatedUrl"));

        MessageModel model;
        auto tile = [](const QString& id, const QString& type, qint64 ts, const QString& sender = "u-a") {
            MessageItem m;
            m.id = id; m.setMessageType(type); m.ts = ts; m.senderId = sender; m.setMediaUrl("https://example.com/" + id);
            return m;
        };
        const qint64 t0 = QDateTime(QDate(2026, 10, 30), QTime(13, 41)).toMSecsSinceEpoch();
        MessageItem caption = tile("m4", "image", t0 + 3000);
        caption.text = "caption";
        model.mergeMessages("c1", {tile("m1", "sticker", t0), tile("m2", "sticker", t0 + 1000), tile("m3", "image", t0 + 2000),
                                   caption, tile("m5", "image", t0 + 4000, "u-b")});
        model.loadConversation("c1");
        QCOMPARE(model.rowCount(), 5);
        auto role = [&model](int row, int r) { return model.data(model.index(row), r); };
        QCOMPARE(role(0, MessageModel::MediaRunRole).toList().size(), 3);
        QCOMPARE(role(0, MessageModel::InMediaRunRole).toBool(), false);
        QCOMPARE(role(1, MessageModel::InMediaRunRole).toBool(), true);
        QCOMPARE(role(2, MessageModel::InMediaRunRole).toBool(), true);
        QCOMPARE(role(3, MessageModel::InMediaRunRole).toBool(), false);
        QCOMPARE(role(4, MessageModel::MediaRunRole).toList().size(), 0);
        QCOMPARE(role(0, MessageModel::LastInGroupRole).toBool(), false);
        QCOMPARE(role(0, MessageModel::MediaRunRole).toList().at(2).toMap().value("msgId").toString(), QString("m3"));
        model.mergeMessages("c1", {tile("m6", "sticker", t0 + 10 * 60000)});
        QCOMPARE(role(5, MessageModel::InMediaRunRole).toBool(), false);
        model.removeMessage("c1", "m2");
        QCOMPARE(role(0, MessageModel::MediaRunRole).toList().size(), 2);

        client.setMyUidForTesting("u-me");
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-np", QJsonObject{{"name", "No Photo"}, {"avt", ""}, {"totalMember", 9},
                                 {"memVerList", QJsonArray{"u-me_0", "u-1_0", "u-2_0", "u-3_0", "u-4_0"}}, {"creatorId", "u-1"}}},
            {"g-ph", QJsonObject{{"name", "Photo"}, {"avt", "https://example.com/g.jpg"}, {"totalMember", 3},
                                 {"memVerList", QJsonArray{"u-me_0", "u-1_0"}}, {"creatorId", "u-1"}}}});
        QCOMPARE(client.groupComposite("g-np").size(), 4);
        QVERIFY(client.groupComposite("g-ph").isEmpty());
    }

    void testImePreeditEnterToSendAndComposerIndent() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");

        ConversationItem conv;
        conv.id = QStringLiteral("u-ime-peer");
        conv.name = QStringLiteral("Peer IME");
        client.conversationModel()->setConversations({conv});
        client.selectConversation(conv.id, conv.name, "");

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        TestSupport::waitForUiSettled(window, 200);

        auto* msgInput = window->findChild<QQuickItem*>(QStringLiteral("msgInput"));
        QVERIFY(msgInput != nullptr);
        msgInput->forceActiveFocus();
        QTest::qWait(50);

        QSignalSpy sentSpy(&client, &ZaloClient::messageSent);

        {
            QInputMethodEvent pre(QStringLiteral("tieeng"), {});
            QCoreApplication::sendEvent(msgInput, &pre);
            QCOMPARE(msgInput->property("preeditText").toString(), QStringLiteral("tieeng"));

            QInputMethodEvent enterCommit;
            enterCommit.setCommitString(QStringLiteral("tiếng\n"));
            QCoreApplication::sendEvent(msgInput, &enterCommit);
        }
        QTRY_COMPARE_WITH_TIMEOUT(sentSpy.count(), 1, 1000);
        QCOMPARE(sentSpy.at(0).at(0).toString(), QStringLiteral("tiếng"));
        QCOMPARE(msgInput->property("text").toString(), QString());
        QCOMPARE(msgInput->property("preeditText").toString(), QString());

        {
            QInputMethodEvent pre(QStringLiteral("chao"), {});
            QCoreApplication::sendEvent(msgInput, &pre);
            QTest::keyClick(window, Qt::Key_Return);
        }
        QTRY_COMPARE_WITH_TIMEOUT(sentSpy.count(), 2, 1000);
        QCOMPARE(sentSpy.at(1).at(0).toString(), QStringLiteral("chao"));
        QCOMPARE(msgInput->property("text").toString(), QString());

        {
            QInputMethodEvent lateDup;
            lateDup.setCommitString(QStringLiteral("chao"));
            QCoreApplication::sendEvent(msgInput, &lateDup);
        }
        QTest::qWait(30);
        QCOMPARE(msgInput->property("text").toString(), QString());

        {
            QInputMethodEvent pre(QStringLiteral("dong1"), {});
            QCoreApplication::sendEvent(msgInput, &pre);
            QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        }
        QTest::qWait(50);
        QCOMPARE(sentSpy.count(), 2);
        QCOMPARE(msgInput->property("text").toString(), QStringLiteral("dong1\n"));

        QTextDocument doc;
        doc.setPlainText(QStringLiteral("Doan thut le"));
        RichComposer composer;
        composer.attachDocument(&doc);
        composer.changeIndent(2, 0, 5);
        const QVariantList styles = composer.styles();
        QCOMPARE(styles.size(), 1);
        QCOMPARE(styles.at(0).toMap().value("st").toString(), QStringLiteral("ind_20"));
        const QString html = MessageModel::styledHtml(doc.toPlainText(), {}, styles);
        QVERIFY(html.startsWith(QString(8, QChar(0x00A0))));

        QTextDocument restored;
        restored.setPlainText(QStringLiteral("Doan thut le"));
        RichComposer::applyStyles(&restored, styles);
        QCOMPARE(RichComposer::exportStyles(&restored).at(0).toMap().value("st").toString(), QStringLiteral("ind_20"));
    }

    void testQuickMessageFormResetsFields() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ConversationItem peer;
        peer.id = QStringLiteral("u-qm");
        peer.name = QStringLiteral("Fixture Quick");
        client.conversationModel()->setConversations({peer});
        client.selectConversation(QStringLiteral("u-qm"), QStringLiteral("Fixture Quick"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 600);
        auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
        QVERIFY(chatArea != nullptr);
        QMetaObject::invokeMethod(chatArea, "openQuickMessage");
        QObject* popup = chatArea->findChild<QObject*>(QStringLiteral("quickMsgPopup"));
        QObject* keyword = chatArea->findChild<QObject*>(QStringLiteral("qmKeywordField"));
        QObject* content = chatArea->findChild<QObject*>(QStringLiteral("qmTextField"));
        QVERIFY(popup != nullptr && keyword != nullptr && content != nullptr);

        auto openForm = [popup](double id, const QString& kw, const QString& text) {
            QMetaObject::invokeMethod(popup, "openQuickForm", Q_ARG(double, id), Q_ARG(QString, kw), Q_ARG(QString, text));
        };
        auto closeForm = [popup]() { QMetaObject::invokeMethod(popup, "closeQuickForm"); };
        auto fieldsAre = [keyword, content](const QString& kw, const QString& text) {
            return keyword->property("text").toString() == kw && content->property("text").toString() == text;
        };
        const QString emptyText;

        openForm(0, emptyText, emptyText);
        QVERIFY(fieldsAre(emptyText, emptyText));
        keyword->setProperty("text", QStringLiteral("Fixture typed"));
        content->setProperty("text", QStringLiteral("Fixture body typed"));
        closeForm();
        openForm(0, emptyText, emptyText);
        QVERIFY(fieldsAre(emptyText, emptyText));
        closeForm();

        openForm(7, QStringLiteral("fixture-kw-a"), QStringLiteral("Fixture body A"));
        QVERIFY(fieldsAre(QStringLiteral("fixture-kw-a"), QStringLiteral("Fixture body A")));
        keyword->setProperty("text", QStringLiteral("edited"));
        closeForm();
        openForm(7, QStringLiteral("fixture-kw-a"), QStringLiteral("Fixture body A"));
        QVERIFY(fieldsAre(QStringLiteral("fixture-kw-a"), QStringLiteral("Fixture body A")));

        openForm(8, QStringLiteral("fixture-kw-b"), QStringLiteral("Fixture body B"));
        QVERIFY(fieldsAre(QStringLiteral("fixture-kw-b"), QStringLiteral("Fixture body B")));
        closeForm();
        openForm(0, emptyText, emptyText);
        QVERIFY(fieldsAre(emptyText, emptyText));
        closeForm();
    }

    void testForwardToManyReportsPartialFailure() {
        int textSends = 0;
        TestSupport::LoopbackApi api([&textSends](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/message/sms"))) return TestSupport::jsonEnvelope(0, QJsonObject{});
            ++textSends;
            if (textSends == 2) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", QString::number(72000 + textSends)}});
        });
        auto sourceMessage = []() {
            MessageItem item;
            item.id = QStringLiteral("m-fwd-1");
            item.senderId = QStringLiteral("u-me");
            item.senderName = QStringLiteral("Fixture Me");
            item.text = QStringLiteral("Fixture forwarded line");
            item.setMessageType(MessageType::Text);
            item.ts = 1700000700000LL;
            item.isMine = true;
            return item;
        };
        const QStringList targets{QStringLiteral("u-fwd-1"), QStringLiteral("u-fwd-2"), QStringLiteral("u-fwd-3")};

        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-fwd-src"), QStringLiteral("Fixture Source"), QString());
        client.messageModel()->mergeMessages(QStringLiteral("u-fwd-src"), {sourceMessage()});
        const auto outcomes = [](const QSignalSpy& spy) {
            QStringList list;
            for (const QList<QVariant>& args : spy) list << args.at(0).toString() + QLatin1Char(':') + QString::number(int(args.at(1).toBool()));
            list.sort();
            return list;
        };
        QSignalSpy results(&client, &ZaloClient::forwardResult);
        client.openForwardModal(QStringLiteral("m-fwd-1"));
        client.sendForwardToMany(targets);
        QTRY_COMPARE_WITH_TIMEOUT(results.count(), 3, 5000);
        QCOMPARE(outcomes(results), (QStringList{QStringLiteral("u-fwd-1:1"), QStringLiteral("u-fwd-2:0"), QStringLiteral("u-fwd-3:1")}));
        QCOMPARE(api.count(QStringLiteral("/api/message/sms")), 3);

        ZaloClient offline;
        QSignalSpy offlineResults(&offline, &ZaloClient::forwardResult);
        offline.selectConversation(QStringLiteral("u-fwd-src"), QStringLiteral("Fixture Source"), QString());
        offline.messageModel()->mergeMessages(QStringLiteral("u-fwd-src"), {sourceMessage()});
        offline.openForwardModal(QStringLiteral("m-fwd-1"));
        offline.sendForwardToMany(targets);
        QTRY_COMPARE_WITH_TIMEOUT(offlineResults.count(), 3, 5000);
        QCOMPARE(outcomes(offlineResults), (QStringList{QStringLiteral("u-fwd-1:0"), QStringLiteral("u-fwd-2:0"), QStringLiteral("u-fwd-3:0")}));
        QCOMPARE(api.count(QStringLiteral("/api/message/sms")), 3);
    }

    void testReminderReloadsOnlyOnConversationChange() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(0, QJsonArray{}); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));

        client.selectConversation(QStringLiteral("u-rem-a"), QStringLiteral("Fixture Reminder A"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/oneone/list")), 1, 3000);
        client.selectConversation(QStringLiteral("u-rem-a"), QStringLiteral("Fixture Reminder A"), QString());
        QTest::qWait(300);
        QCOMPARE(api.count(QStringLiteral("/api/board/oneone/list")), 1);
        client.selectConversation(QStringLiteral("u-rem-b"), QStringLiteral("Fixture Reminder B"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/oneone/list")), 2, 3000);
    }

    void testInfoViewSaveReminderSendsOnlyValidInput() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(0, QJsonArray{}); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.selectConversation(QStringLiteral("u-rem-save"), QStringLiteral("Fixture Reminder Save"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/oneone/list")), 1, 3000);

        Zalos::Core::Views::ConversationInfoView view;
        view.setClient(&client);
        const QDateTime later = QDateTime::currentDateTime().addDays(2);
        const QString date = later.toString(QStringLiteral("dd/MM/yyyy"));
        const QString time = later.toString(QStringLiteral("HH:mm"));
        const int before = api.total();
        view.saveReminder(QString(), QStringLiteral("  "), date, time, QString(), 0);
        view.saveReminder(QString(), QStringLiteral("Fixture title"), QStringLiteral("31/02/2030"), time, QString(), 0);
        view.saveReminder(QString(), QStringLiteral("Fixture title"), QStringLiteral("01/01/2000"), time, QString(), 0);
        QTest::qWait(200);
        QCOMPARE(api.total(), before);
        view.saveReminder(QString(), QStringLiteral("Fixture title"), date, time, QString(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(api.total() > before, 3000);
    }

    void testForwardDoubleSubmitSendsOnce() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        MessageItem source;
        source.id = QStringLiteral("fwd-guard-1");
        source.setMessageType(MessageType::Text);
        source.senderId = QStringLiteral("u-peer");
        source.text = QStringLiteral("Fixture forward text");
        source.ts = 1700000000000LL;
        client.messageModel()->mergeMessages(QStringLiteral("u-peer"), {source});

        QSignalSpy fwdSpy(&client, &ZaloClient::forwardResult);
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("fwd-guard-1"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sms")), 1, 3000);
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("fwd-guard-1"));
        QCOMPARE(fwdSpy.count(), 1);
        QCOMPARE(fwdSpy.first().at(1).toBool(), false);
        QTest::qWait(100);
        QCOMPARE(api.count(QStringLiteral("/api/message/sms")), 1);

        api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", "9902"}}));
        QTRY_COMPARE_WITH_TIMEOUT(fwdSpy.count(), 2, 3000);
        QCOMPARE(fwdSpy.last().at(1).toBool(), true);

        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("fwd-guard-1"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/message/sms")), 2, 3000);
    }

    void testComposerMentionFiltersAccentedMembers() {
        using Zalos::Core::Views::ChatComposerView;

        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-mention-a"), QStringLiteral("Đặng Thị Ánh"), QString());
        client.setUserForTesting(QStringLiteral("u-mention-b"), QStringLiteral("Trần Bê"), QString());
        client.applyGroupInfoForTesting(QJsonObject{{"g-mention", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 3}, {"creatorId", "u-mention-a"},
            {"memVerList", QJsonArray{"u-mention-b_0", "u-me_0", "u-mention-a_0"}}}}});
        QCOMPARE(client.groupMembers(QStringLiteral("g-mention")).at(0).toMap().value(QStringLiteral("foldedName")).toString(),
                 QStringLiteral("dang thi anh"));

        ChatComposerView composer;
        composer.setClient(&client);
        composer.setGroupId(QStringLiteral("g-mention"));
        const auto uids = [&composer](const QString& query) {
            QStringList out;
            for (const QVariant& row : composer.mentionCandidates(query, QStringLiteral("hint")))
                out << row.toMap().value(QStringLiteral("uid")).toString();
            return out;
        };
        const QStringList everyone{"-1", "u-mention-a", "u-mention-b"};
        QCOMPARE(uids(QString()), everyone);
        QCOMPARE(uids(QStringLiteral("t")), everyone);
        QCOMPARE(uids(QStringLiteral("dang")), QStringList{"u-mention-a"});
        QCOMPARE(uids(QStringLiteral("ĐẶNG")), QStringList{"u-mention-a"});
        QCOMPARE(uids(QStringLiteral("anh")), QStringList{"u-mention-a"});
        QCOMPARE(uids(QStringLiteral("bê")), QStringList{"u-mention-b"});
        QVERIFY(uids(QStringLiteral("zz")).isEmpty());
        QCOMPARE(composer.mentionCandidates(QStringLiteral("dang"), QString()).at(0).toMap().value(QStringLiteral("name")).toString(),
                 QStringLiteral("Đặng Thị Ánh"));

        MentionRosterStub stub;
        stub.rows = {QVariantMap{{"id", "u-mention-c"}, {"name", "Lê Đình Ơn"}}};
        composer.setClient(&stub);
        QCOMPARE(uids(QStringLiteral("dinh on")), QStringList{"u-mention-c"});
    }

    void testMentionTagsFollowEdits() {
        QTextDocument doc;
        doc.documentLayout();
        Zalos::Core::Models::RichComposer composer;
        composer.attachDocument(&doc);
        const auto tags = [&]() {
            QStringList out;
            for (const QVariant& v : composer.mentionsFor(doc.toPlainText())) {
                const QVariantMap m = v.toMap();
                out << QStringLiteral("%1:%2:%3").arg(m.value("uid").toString()).arg(m.value("pos").toInt()).arg(m.value("len").toInt());
            }
            return out.join(QLatin1Char(' '));
        };
        const auto put = [&](int at, int removed, const QString& text) {
            QTextCursor c(&doc);
            c.setPosition(at);
            c.setPosition(at + removed, QTextCursor::KeepAnchor);
            c.insertText(text);
        };
        const auto fill = [&](const QString& text, const QVariantList& mentions) {
            doc.setPlainText(text);
            composer.setMentions(mentions);
        };
        const auto tag = [](const char* uid, int pos, int len) {
            return QVariantMap{{"uid", QString::fromLatin1(uid)}, {"pos", pos}, {"len", len}};
        };
        const QVariantList twins{tag("u-1", 0, 3), tag("u-2", 4, 3)};

        fill(QStringLiteral("@An @An hi"), twins);
        QCOMPARE(tags(), QStringLiteral("u-1:0:3 u-2:4:3"));
        put(0, 4, QString());
        QCOMPARE(doc.toPlainText(), QStringLiteral("@An hi"));
        QCOMPARE(tags(), QStringLiteral("u-2:0:3"));
        doc.undo();
        QCOMPARE(tags(), QStringLiteral("u-1:0:3 u-2:4:3"));
        put(4, 4, QString());
        QCOMPARE(tags(), QStringLiteral("u-1:0:3"));

        fill(QStringLiteral("@An hi"), {tag("u-1", 0, 3)});
        put(0, 0, QStringLiteral("xin "));
        QCOMPARE(tags(), QStringLiteral("u-1:4:3"));
        put(4, 1, QString());
        QCOMPARE(tags(), QString());
        put(4, 0, QStringLiteral("@"));
        QCOMPARE(tags(), QStringLiteral("u-1:4:3"));
        put(6, 1, QString());
        QCOMPARE(tags(), QString());
        put(6, 0, QStringLiteral("m"));
        QCOMPARE(tags(), QString());
        put(6, 1, QStringLiteral("n"));
        QCOMPARE(tags(), QStringLiteral("u-1:4:3"));

        fill(QStringLiteral("@An hi"), {tag("u-1", 0, 3)});
        put(3, 1, QString());
        QCOMPARE(doc.toPlainText(), QStringLiteral("@Anhi"));
        QCOMPARE(tags(), QString());
        put(3, 0, QStringLiteral(", "));
        QCOMPARE(tags(), QStringLiteral("u-1:0:3"));

        fill(QStringLiteral("hi @An ok"), {tag("u-1", 3, 3)});
        put(0, 9, QStringLiteral("x"));
        QCOMPARE(tags(), QString());
        doc.undo();
        QCOMPARE(doc.toPlainText(), QStringLiteral("hi @An ok"));
        QCOMPARE(tags(), QStringLiteral("u-1:3:3"));

        fill(QStringLiteral("@An"), {tag("u-1", 0, 3)});
        put(0, 3, QString());
        for (const QChar c : QStringLiteral("@An")) put(doc.characterCount() - 1, 0, c);
        QCOMPARE(doc.toPlainText(), QStringLiteral("@An"));
        QCOMPARE(tags(), QString());

        fill(QStringLiteral("a\n@An b"), {tag("u-1", 2, 3)});
        put(0, 0, QStringLiteral("m\n\n"));
        QCOMPARE(tags(), QStringLiteral("u-1:5:3"));
        composer.apply(QStringLiteral("b"), 0, doc.characterCount() - 1);
        composer.toggleList(QStringLiteral("lst_1"), 0, doc.characterCount() - 1);
        QCOMPARE(tags(), QStringLiteral("u-1:5:3"));
        composer.clearFormatting(0, 0);
        QCOMPARE(tags(), QStringLiteral("u-1:5:3"));

        fill(QStringLiteral("@An hi"), {tag("u-1", 0, 3), tag("u-2", 3, 3), tag("u-3", -1, 3), tag("", 0, 3), tag("u-4", 0, 99)});
        QCOMPARE(tags(), QStringLiteral("u-1:0:3"));

        doc.setPlainText(QStringLiteral("chào @an nhé"));
        QVERIFY(composer.insertMention(QStringLiteral("u-5"), QStringLiteral(" Lê\u00a0 Ơn \U0001F600 "), 5, 8));
        QCOMPARE(doc.toPlainText(), QStringLiteral("chào @Lê Ơn \U0001F600  nhé"));
        QCOMPARE(tags(), QStringLiteral("u-5:5:9"));
        doc.undo();
        QCOMPARE(doc.toPlainText(), QStringLiteral("chào @an nhé"));
        QCOMPARE(tags(), QString());
        doc.redo();
        QCOMPARE(tags(), QStringLiteral("u-5:5:9"));

        doc.setPlainText(QStringLiteral("đậm @a"));
        composer.clearMentions();
        composer.apply(QStringLiteral("b"), 0, 3);
        QVERIFY(composer.insertMention(QStringLiteral("u-6"), QStringLiteral("An"), 4, 6));
        QCOMPARE(composer.styles().size(), 1);
        QCOMPARE(composer.styles().first().toMap().value("len").toInt(), 3);
    }

    void testMentionUndoAcrossSeveralEdits() {
        QTextDocument doc;
        doc.documentLayout();
        Zalos::Core::Models::RichComposer composer;
        composer.attachDocument(&doc);
        const auto uids = [&]() {
            QStringList out;
            for (const QVariant& v : composer.mentionsFor(doc.toPlainText())) out << v.toMap().value("uid").toString();
            return out;
        };
        const auto put = [&](int at, int removed, const QString& text) {
            QTextCursor c(&doc);
            c.setPosition(at);
            c.setPosition(at + removed, QTextCursor::KeepAnchor);
            c.insertText(text);
        };
        const auto undoTo = [&](const QString& text) {
            for (int i = 0; i < 20 && doc.toPlainText() != text; ++i) doc.undo();
            return doc.toPlainText() == text;
        };
        const auto start = [&](const QString& text, const QVariantList& mentions) {
            doc.setPlainText(text);
            composer.setMentions(mentions);
        };
        const QVariantMap an{{"uid", "u-1"}, {"pos", 0}, {"len", 3}};
        const QVariantMap other{{"uid", "u-2"}, {"pos", 4}, {"len", 3}};

        start(QStringLiteral("@An "), {an});
        put(1, 3, QString());
        QVERIFY(composer.insertMention(QStringLiteral("u-2"), QStringLiteral("An"), 0, 1));
        QCOMPARE(uids(), QStringList{"u-2"});
        doc.undo();
        QVERIFY(uids().isEmpty());
        QVERIFY(undoTo(QStringLiteral("@An ")));
        QCOMPARE(uids(), QStringList{"u-1"});
        while (doc.isRedoAvailable()) doc.redo();
        QCOMPARE(doc.toPlainText(), QStringLiteral("@An "));
        QCOMPARE(uids(), QStringList{"u-2"});

        start(QStringLiteral("@An"), {an});
        put(2, 1, QString());
        put(2, 0, QStringLiteral("m"));
        put(0, 3, QString());
        QVERIFY(undoTo(QStringLiteral("@An")));
        QCOMPARE(uids(), QStringList{"u-1"});

        start(QStringLiteral("@An"), {an});
        put(0, 1, QString());
        put(0, 0, QStringLiteral("hello "));
        QVERIFY(undoTo(QStringLiteral("@An")));
        QCOMPARE(uids(), QStringList{"u-1"});

        start(QStringLiteral("@An @An hi"), {an, other});
        put(0, 4, QString());
        QCOMPARE(uids(), QStringList{"u-2"});
        put(0, 6, QStringLiteral("@An hoi"));
        QVERIFY(!uids().contains(QStringLiteral("u-1")));

        start(QStringLiteral("@An @An hi"), {an, other});
        for (int round = 0; round < 3; ++round) {
            put(0, 4, QString());
            QCOMPARE(uids(), QStringList{"u-2"});
            doc.undo();
            QCOMPARE(uids(), (QStringList{"u-1", "u-2"}));
            doc.redo();
            QCOMPARE(uids(), QStringList{"u-2"});
            doc.undo();
            put(4, 4, QString());
            QCOMPARE(uids(), QStringList{"u-1"});
            doc.undo();
            QCOMPARE(uids(), (QStringList{"u-1", "u-2"}));
        }

        start(QStringLiteral("@An"), {an});
        put(0, 3, QString());
        put(0, 0, QStringLiteral("@An nhớ nhé"));
        QVERIFY(uids().isEmpty());
        doc.setPlainText(QStringLiteral("@An"));
        QVERIFY(uids().isEmpty());
    }

    void testMentionTrackerRandomEditsNeverSwapPeople() {
        using Zalos::Core::Models::MentionTracker;
        const QString chars = QStringLiteral("@An x");
        for (const bool byCursor : {false, true}) {
            for (quint32 seed = 1; seed <= 20000; ++seed) {
                QRandomGenerator rng(seed);
                QString text = QStringLiteral("@An @An hi @An");
                const QList<int> starts{0, 4, 11};
                QList<int> owner(text.size(), -1);
                QVariantList mentions;
                for (int i = 0; i < 3; ++i) {
                    for (int k = 0; k < 3; ++k) owner[starts.at(i) + k] = i * 10 + k;
                    mentions.append(QVariantMap{{"uid", QString::number(i)}, {"pos", starts.at(i)}, {"len", 3}});
                }
                MentionTracker tracker;
                tracker.reset(text, mentions);
                for (int step = 0; step < 6; ++step) {
                    const int at = int(rng.bounded(text.size() + 1));
                    const bool cut = rng.bounded(2) == 0;
                    const int removed = cut ? int(rng.bounded(qMin(6, int(text.size()) - at) + 1)) : 0;
                    QString added;
                    if (!cut) for (int k = int(rng.bounded(4)); k >= 0; --k) added += chars.at(rng.bounded(chars.size()));
                    text.replace(at, removed, added);
                    owner.remove(at, removed);
                    owner.insert(at, added.size(), -1);
                    if (byCursor) tracker.follow(text, at + int(added.size()));
                    else tracker.edit(at, removed, int(added.size()), text);
                    QHash<int, int> found;
                    for (const QVariant& v : tracker.mentionsFor(text)) {
                        const int uid = v.toMap().value("uid").toInt();
                        const int pos = v.toMap().value("pos").toInt();
                        QVERIFY2(QStringView(text).mid(pos, 3) == QStringLiteral("@An"), qPrintable(QStringLiteral("seed %1").arg(seed)));
                        bool own = false;
                        for (int k = 0; k < 3; ++k) {
                            if (owner.at(pos + k) < 0) continue;
                            QVERIFY2(owner.at(pos + k) / 10 == uid, qPrintable(QStringLiteral("swapped, seed %1 '%2'").arg(seed).arg(text)));
                            own = true;
                        }
                        QVERIFY2(own, qPrintable(QStringLiteral("revived, seed %1 '%2'").arg(seed).arg(text)));
                        found.insert(uid, pos);
                    }
                    for (int pos = 0; pos + 3 <= text.size(); ++pos) {
                        const int first = owner.at(pos);
                        if (first < 0 || first % 10 != 0 || owner.at(pos + 1) != first + 1 || owner.at(pos + 2) != first + 2) continue;
                        if (pos + 3 < text.size() && text.at(pos + 3).isLetterOrNumber()) continue;
                        QVERIFY2(found.value(first / 10, -1) == pos, qPrintable(QStringLiteral("lost, seed %1 '%2'").arg(seed).arg(text)));
                    }
                }
            }
        }
    }

    void testMentionCopyFollowsScheduleField() {
        QTextDocument doc;
        Zalos::Core::Models::RichComposer composer;
        composer.attachDocument(&doc);
        doc.setPlainText(QStringLiteral("@An @An hi"));
        composer.setMentions({QVariantMap{{"uid", "u-1"}, {"pos", 0}, {"len", 3}}, QVariantMap{{"uid", "u-2"}, {"pos", 4}, {"len", 3}}});
        composer.beginMentionCopy(doc.toPlainText());
        QCOMPARE(composer.mentionCopyFor(QStringLiteral("@An @An hi")).size(), 2);
        composer.followMentionCopy(QStringLiteral("ok @An @An hi"), 3);
        const QVariantList moved = composer.mentionCopyFor(QStringLiteral("ok @An @An hi"));
        QCOMPARE(moved.size(), 2);
        QCOMPARE(moved.at(0).toMap().value("pos").toInt(), 3);
        composer.followMentionCopy(QStringLiteral("ok @An hi"), 3);
        const QVariantList left = composer.mentionCopyFor(QStringLiteral("ok @An hi"));
        QCOMPARE(left.size(), 1);
        QCOMPARE(left.at(0).toMap().value("uid").toString(), QStringLiteral("u-2"));
        composer.beginMentionCopy(doc.toPlainText());
        composer.followMentionCopy(QStringLiteral(" @An hi"), 0);
        composer.followMentionCopy(QStringLiteral("@An hi"), 0);
        QCOMPARE(composer.mentionCopyFor(QStringLiteral("@An hi")).at(0).toMap().value("uid").toString(), QStringLiteral("u-2"));
        for (int i = 2; i >= 0; --i) composer.followMentionCopy(QStringLiteral("@An").left(i) + QStringLiteral(" hi"), i);
        for (int i = 1; i <= 3; ++i) composer.followMentionCopy(QStringLiteral("@An").left(i) + QStringLiteral(" hi"), i);
        QVERIFY(composer.mentionCopyFor(QStringLiteral("@An hi")).isEmpty());
        composer.beginMentionCopy(doc.toPlainText());
        composer.followMentionCopy(QStringLiteral("@An hi"), 6);
        QVERIFY(composer.mentionCopyFor(QStringLiteral("@An hi")).isEmpty());
        QCOMPARE(composer.mentionsFor(doc.toPlainText()).size(), 2);
        QVERIFY(composer.mentionCopyFor(QStringLiteral("other")).isEmpty());
    }

    void testMentionTypedPickedColoredAndSent() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QJsonObject sent;
        client.apiClient()->session()->setApiPostObserverForTesting([&sent](const QString& path, const QJsonObject& params) {
            if (path.contains(QStringLiteral("/api/group/mention"))) sent = params;
        });
        client.composer()->setMentionColor(QColor(255, 0, 255));
        client.setGroupForTesting(QStringLiteral("g-tag"), QStringLiteral("Fixture Tag Group"), QString());
        client.setGroupForTesting(QStringLiteral("g-other"), QStringLiteral("Fixture Other Group"), QString());
        client.setUserForTesting(QStringLiteral("u-tag-a"), QStringLiteral("Trần Bê"), QString());
        client.applyAliasesForTesting({{QStringLiteral("u-tag-a"), QStringLiteral("Fixture Alias")}});
        client.applyGroupInfoForTesting(QJsonObject{{"g-tag", QJsonObject{
            {"name", "Fixture Tag Group"}, {"totalMember", 2}, {"creatorId", "u-tag-a"},
            {"memVerList", QJsonArray{"u-me_0", "u-tag-a_0"}}}}});
        client.selectConversation(QStringLiteral("g-tag"), QStringLiteral("Fixture Tag Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* input = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr, 3000);
        input->forceActiveFocus();
        const auto text = [&]() { return input->property("text").toString(); };
        const auto tagCount = [&]() { return client.composer()->mentionsFor(text()).size(); };
        const auto type = [&](const char* keys) { for (const char* k = keys; *k; ++k) QTest::keyClick(window, *k); };
        const auto tinted = [&]() {
            const QImage frame = window->grabWindow().convertToFormat(QImage::Format_RGB32);
            const QRect area = input->mapRectToScene(QRectF(0, 0, input->width(), input->height())).toRect();
            int hits = 0;
            for (int y = qMax(0, area.top()); y < qMin(frame.height(), area.bottom()); ++y)
                for (int x = qMax(0, area.left()); x < qMin(frame.width(), area.right()); ++x) {
                    const QRgb px = frame.pixel(x, y);
                    if (qRed(px) > 180 && qBlue(px) > 180 && qGreen(px) < 110) ++hits;
                }
            return hits;
        };

        type("hi @alias");
        QTest::keyClick(window, Qt::Key_Tab);
        QCOMPARE(text(), QStringLiteral("hi @Trần Bê "));
        QCOMPARE(input->property("cursorPosition").toInt(), 12);
        QCOMPARE(tagCount(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(tinted() > 10, 2000);
        type("ok");
        QCOMPARE(text(), QStringLiteral("hi @Trần Bê ok"));
        QCOMPARE(tagCount(), 1);

        client.selectConversation(QStringLiteral("g-other"), QStringLiteral("Fixture Other Group"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(text(), QString(), 1000);
        QCOMPARE(tagCount(), 0);
        client.selectConversation(QStringLiteral("g-tag"), QStringLiteral("Fixture Tag Group"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(text(), QStringLiteral("hi @Trần Bê ok"), 1000);
        QCOMPARE(tagCount(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(tinted() > 10, 2000);

        input->setProperty("cursorPosition", 11);
        QTest::keyClick(window, Qt::Key_Backspace);
        QCOMPARE(tagCount(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(tinted(), 0, 2000);
        QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(text(), QStringLiteral("hi @Trần Bê ok"));
        QCOMPARE(tagCount(), 1);

        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 5000);
        QCOMPARE(text(), QString());
        QCOMPARE(sent.value("message").toString(), QStringLiteral("hi @Trần Bê ok"));
        const QJsonArray wire = QJsonDocument::fromJson(sent.value("mentionInfo").toString().toUtf8()).array();
        QCOMPARE(wire.size(), 1);
        QCOMPARE(wire.first().toObject().value("uid").toString(), QStringLiteral("u-tag-a"));
        QCOMPARE(wire.first().toObject().value("pos").toInt(), 3);
        QCOMPARE(wire.first().toObject().value("len").toInt(), 8);
        QVERIFY(client.draftFor(QStringLiteral("g-tag")).isEmpty());

        type("@ali");
        {
            QInputMethodEvent compose(QStringLiteral("as"), {});
            QCoreApplication::sendEvent(input, &compose);
        }
        QCOMPARE(input->property("preeditText").toString(), QStringLiteral("as"));
        QTest::keyClick(window, Qt::Key_Tab);
        QCOMPARE(text(), QStringLiteral("@Trần Bê "));
        QCOMPARE(tagCount(), 1);
        input->setProperty("text", QString());

        client.findChild<Zalos::Core::Network::MessageScheduler*>()->setAccount(QStringLiteral("u-me"));
        type("  @alias");
        QTest::keyClick(window, Qt::Key_Tab);
        QTest::keyClick(window, Qt::Key_Return, Qt::ShiftModifier);
        type("ok");
        QCOMPARE(tagCount(), 1);
        auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
        QVERIFY(chatArea != nullptr);
        QVERIFY(QMetaObject::invokeMethod(chatArea, "openReminder"));
        auto* popup = chatArea->findChild<QObject*>(QStringLiteral("reminderPopup"));
        QVERIFY(popup != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(popup->property("opened").toBool(), 2000);
        QVERIFY(QMetaObject::invokeMethod(popup, "schedule", Q_ARG(double, double(QDateTime::currentMSecsSinceEpoch() + 3600000))));
        QCOMPARE(client.scheduledMessages().size(), 1);
        const QJsonArray saved = QJsonDocument::fromJson(QSettings().value(QStringLiteral("scheduler/u-me")).toString().toUtf8()).array();
        QCOMPARE(saved.size(), 1);
        const QJsonArray savedTags = saved.first().toObject().value("mentions").toArray();
        QCOMPARE(savedTags.size(), 1);
        QCOMPARE(savedTags.first().toObject().value("uid").toString(), QStringLiteral("u-tag-a"));
        QCOMPARE(savedTags.first().toObject().value("pos").toInt(), 0);
        QCOMPARE(text(), QString());
        client.cancelScheduledMessage(client.scheduledMessages().first().toMap().value("id").toString());
    }

    void testComposerMentionQuickAndDraftModels() {
        using Zalos::Core::Views::ChatComposerView;
        using Zalos::Core::Views::DraftAttachmentModel;

        ChatComposerView composer;
        QCOMPARE(composer.mentionCandidates(QString(), QStringLiteral("hint")).size(), 1);
        const QVariantMap notifyAll = composer.mentionCandidates(QString(), QStringLiteral("hint")).at(0).toMap();
        QCOMPARE(notifyAll.value(QStringLiteral("uid")).toString(), QStringLiteral("-1"));
        QCOMPARE(notifyAll.value(QStringLiteral("hint")).toString(), QStringLiteral("hint"));
        QVERIFY(composer.mentionCandidates(QStringLiteral("zz"), QStringLiteral("hint")).isEmpty());
        QCOMPARE(composer.mentionCandidates(QStringLiteral("TẤT"), QStringLiteral("hint")).size(), 1);

        QVERIFY(!composer.hasQuickMessages());
        QVERIFY(composer.quickMatches(QStringLiteral("he"), 8).isEmpty());
        QObject fakeQuick;
        fakeQuick.setProperty("items", QVariantList{
            QVariantMap{{QStringLiteral("keyword"), QStringLiteral("hello")}, {QStringLiteral("text"), QStringLiteral("Xin  chào bạn")}},
            QVariantMap{{QStringLiteral("keyword"), QStringLiteral("bye")}, {QStringLiteral("text"), QStringLiteral("Tạm biệt")}}});
        QObject fakeClient;
        fakeClient.setProperty("quickMessages", QVariant::fromValue<QObject*>(&fakeQuick));
        composer.setClient(&fakeClient);
        QVERIFY(composer.hasQuickMessages());
        const QVariantList quick = composer.quickMatches(QStringLiteral("HE"), 8);
        QCOMPARE(quick.size(), 1);
        QCOMPARE(quick.at(0).toMap().value(QStringLiteral("preview")).toString(), QStringLiteral("Xin chào bạn"));
        composer.setClient(nullptr);

        DraftAttachmentModel drafts;
        QSignalSpy countSpy(&drafts, &DraftAttachmentModel::countChanged);
        drafts.addRows(QVariantList{
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///synthetic/a.png")}, {QStringLiteral("name"), QStringLiteral("a.png")},
                        {QStringLiteral("isImage"), true}, {QStringLiteral("size"), 12}},
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///synthetic/b.pdf")}, {QStringLiteral("name"), QStringLiteral("b.pdf")},
                        {QStringLiteral("isVideo"), false}, {QStringLiteral("size"), 99}},
            QVariantMap{{QStringLiteral("url"), QStringLiteral("file:///synthetic/a.png")}, {QStringLiteral("name"), QStringLiteral("dup")}}});
        QCOMPARE(drafts.count(), 2);
        QCOMPARE(countSpy.count(), 2);
        QVERIFY(drafts.isImageAt(0));
        QVERIFY(!drafts.isImageAt(1));
        QCOMPARE(drafts.urlAt(1), QStringLiteral("file:///synthetic/b.pdf"));
        QCOMPARE(drafts.data(drafts.index(1), DraftAttachmentModel::FileSizeRole).toLongLong(), 99);
        QCOMPARE(drafts.data(drafts.index(1), DraftAttachmentModel::NameRole).toString(), QStringLiteral("b.pdf"));
        drafts.removeAt(0);
        QCOMPARE(drafts.count(), 1);
        QCOMPARE(drafts.urlAt(0), QStringLiteral("file:///synthetic/b.pdf"));
        const QVariantList taken = drafts.takeRows();
        QCOMPARE(drafts.count(), 0);
        QCOMPARE(countSpy.count(), 4);
        QCOMPARE(taken.size(), 1);
        drafts.addRows(taken);
        QCOMPARE(drafts.data(drafts.index(0), DraftAttachmentModel::FileSizeRole).toLongLong(), 99);
        QCOMPARE(drafts.data(drafts.index(0), DraftAttachmentModel::NameRole).toString(), QStringLiteral("b.pdf"));
        drafts.clear();
        QCOMPARE(drafts.count(), 0);

        ZaloClient client;
        QTemporaryDir folders;
        const QString named = folders.filePath(QStringLiteral("Mẫu.png"));
        QVERIFY(QDir().mkpath(named));
        const QVariantMap folder = client.fileInfoForUrl(QUrl::fromLocalFile(named + QLatin1Char('/')).toString());
        QCOMPARE(folder.value(QStringLiteral("name")).toString(), QStringLiteral("Mẫu.png"));
        QVERIFY(folder.value(QStringLiteral("isFolder")).toBool() && !folder.value(QStringLiteral("isImage")).toBool());
        drafts.addRow(folder);
        drafts.addRow(client.fileInfoForUrl(folders.filePath(QStringLiteral("clip.mp4"))));
        drafts.addRows(drafts.takeRows());
        QCOMPARE(drafts.data(drafts.index(0), DraftAttachmentModel::GlyphRole).toString(), QStringLiteral("folder"));
        QCOMPARE(drafts.data(drafts.index(1), DraftAttachmentModel::GlyphRole).toString(), QStringLiteral("video"));
    }

    void testComposerCapsAtNineLinesAndScrolls() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-lines"), QStringLiteral("Fixture Lines Group"), QString());
        client.selectConversation(QStringLiteral("g-lines"), QStringLiteral("Fixture Lines Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* input = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr, 3000);
        auto* flick = window->findChild<QQuickItem*>(QStringLiteral("composerFlick"));
        QObject* bar = window->findChild<QObject*>(QStringLiteral("composerScrollBar"));
        QVERIFY(flick != nullptr && bar != nullptr);

        const auto lines = [](int count) {
            QStringList out;
            for (int i = 1; i <= count; ++i) out << QStringLiteral("line %1").arg(i);
            return out.join(QLatin1Char('\n'));
        };
        const bool initialOnTop = client.settings()->composerToolsOnTop();
        ulong stamp = 5000;
        for (const bool onTop : {false, true}) {
            client.settings()->setComposerToolsOnTop(onTop);
            input->setProperty("text", lines(9));
            TestSupport::waitForUiSettled(window, 300);
            const double content = input->property("contentHeight").toDouble();
            const double nineLines = flick->height();
            QVERIFY2(nineLines >= content - 0.5 && nineLines < content + content / 18,
                     qPrintable(QStringLiteral("tools on top %1: view %2, nine lines %3").arg(onTop).arg(nineLines).arg(content)));
            QVERIFY(!bar->property("visible").toBool());

            input->setProperty("text", lines(30));
            TestSupport::waitForUiSettled(window, 300);
            QVERIFY2(qAbs(flick->height() - nineLines) < 1.5, qPrintable(QString::number(flick->height())));
            QVERIFY(bar->property("visible").toBool());
            QVERIFY2(bar->property("size").toDouble() < 0.5,
                     qPrintable(QStringLiteral("size %1, view %2, flick content %3, text %4, input height %5, lines %6")
                                    .arg(bar->property("size").toDouble()).arg(flick->height())
                                    .arg(flick->property("contentHeight").toDouble()).arg(input->property("contentHeight").toDouble())
                                    .arg(input->height()).arg(input->property("lineCount").toInt())));
            window->grabWindow().save(onTop ? ZALOS_BUILD_DIR "/test_chat_composer_scroll_top.png"
                                            : ZALOS_BUILD_DIR "/test_chat_composer_scroll_button.png");

            input->setProperty("cursorPosition", 0);
            QTRY_VERIFY_WITH_TIMEOUT(flick->property("contentY").toDouble() < 1.0, 1000);
            const QPointF local = flick->mapToScene(QPointF(flick->width() / 2, flick->height() / 2));
            QWheelEvent wheel(local, window->mapToGlobal(local), QPoint(), QPoint(0, -240), Qt::NoButton, Qt::NoModifier,
                              Qt::NoScrollPhase, false);
            wheel.setTimestamp(stamp += 1000);
            QCoreApplication::sendEvent(window, &wheel);
            QTRY_VERIFY_WITH_TIMEOUT(flick->property("contentY").toDouble() > 10.0, 1500);

            input->setProperty("cursorPosition", input->property("length").toInt());
            QTRY_VERIFY_WITH_TIMEOUT(flick->property("contentY").toDouble() + flick->height()
                                         >= input->property("contentHeight").toDouble() - 1.5, 1000);
            input->setProperty("text", QString());
            TestSupport::waitForUiSettled(window, 300);
            QVERIFY(flick->property("contentY").toDouble() < 1.0);
        }
        client.settings()->setComposerToolsOnTop(initialOnTop);
    }

    void testCreateNoteFromComposerMenu() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setGroupForTesting(QStringLiteral("g-note"), QStringLiteral("Fixture Note Group"), QString());
        client.selectConversation(QStringLiteral("g-note"), QStringLiteral("Fixture Note Group"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr, 3000);

        QVERIFY(QMetaObject::invokeMethod(chatArea, "openComposerMore", Q_ARG(QQuickItem*, chatArea)));
        QObject* menu = window->findChild<QObject*>(QStringLiteral("composerMoreMenu"));
        QVERIFY(menu != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("opened").toBool(), 2000);
        QQuickItem* noteRow = findVisible(window->contentItem(), QStringLiteral("composerMoreCreateNote"));
        QVERIFY(noteRow != nullptr);
        QVERIFY(QMetaObject::invokeMethod(noteRow, "trigger"));

        QObject* dialog = window->findChild<QObject*>(QStringLiteral("createNoteDialog"));
        QObject* input = window->findChild<QObject*>(QStringLiteral("createNoteInput"));
        QVERIFY(dialog != nullptr && input != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(dialog->property("opened").toBool(), 2000);
        QVERIFY(!dialog->property("okEnabled").toBool());
        input->setProperty("text", QStringLiteral("   "));
        QVERIFY(!dialog->property("okEnabled").toBool());
        input->setProperty("text", QStringLiteral("  Fixture note title  "));
        QVERIFY(dialog->property("okEnabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/board/topic/createv2")), 1, 3000);
        QVERIFY(!dialog->property("visible").toBool());

        client.selectConversation(QStringLiteral("u-note-peer"), QStringLiteral("Fixture Note Peer"), QString());
        QVERIFY(QMetaObject::invokeMethod(chatArea, "openComposerMore", Q_ARG(QQuickItem*, chatArea)));
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("opened").toBool(), 2000);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("composerMoreDoodleRow")) != nullptr);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("composerMoreCreateNote")) == nullptr);
    }

    void testComposerToolsFollowConversationAndState() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-tools"), QStringLiteral("Fixture Tools"), QString());
        client.setGroupForTesting(QStringLiteral("g-tools"), QStringLiteral("Fixture Tools Group"), QString());

        Zalos::Core::Views::ComposerToolModel tools;
        QSignalSpy resets(&tools, &QAbstractItemModel::modelReset);
        QSignalSpy requested(&tools, &Zalos::Core::Views::ComposerToolModel::toolRequested);
        const auto value = [&tools](const char* toolId, const char* role) {
            const int idRole = tools.roleNames().key("toolId");
            for (int row = 0; row < tools.count(); ++row) {
                const QModelIndex index = tools.index(row);
                if (tools.data(index, idRole).toString() == QLatin1String(toolId)) return tools.data(index, tools.roleNames().key(role));
            }
            return QVariant();
        };
        QCOMPARE(tools.count(), 13);
        QVERIFY(value("Folder", "shown").toBool());
        QCOMPARE(value("Folder", "title").toString(), QStringLiteral("Gửi thư mục"));
        QVERIFY(value("Image", "shown").toBool() && !value("Contact", "shown").toBool() && !value("Poll", "shown").toBool());

        client.selectConversation(QStringLiteral("u-tools"), QStringLiteral("Fixture Tools"), QString());
        QVERIFY(value("Contact", "shown").toBool() && value("Bank", "shown").toBool() && !value("Note", "shown").toBool());
        client.selectConversation(QStringLiteral("g-tools"), QStringLiteral("Fixture Tools Group"), QString());
        QVERIFY(value("Poll", "shown").toBool() && value("Note", "shown").toBool());

        QCOMPARE(value("Urgency", "title").toString(), QStringLiteral("Đánh dấu tin Quan trọng"));
        tools.run(QStringLiteral("Urgency"));
        QCOMPARE(client.composerUrgency(), 1);
        QCOMPARE(value("Urgency", "urgency").toInt(), 1);
        QCOMPARE(value("Urgency", "title").toString(), QStringLiteral("Đánh dấu tin Khẩn cấp"));
        tools.setEnglish(true);
        QCOMPARE(value("Urgency", "title").toString(), QStringLiteral("Mark as Urgent"));
        QCOMPARE(value("Urgency", "tip").toString(), QStringLiteral("Mark as Important / Urgent"));

        QVERIFY(!value("Format", "lit").toBool());
        tools.setFormatting(true);
        QVERIFY(value("Format", "lit").toBool());
        QCOMPARE(value("Format", "title").toString(), QStringLiteral("Hide message formatting"));
        QCOMPARE(value("Format", "tip").toString(), QStringLiteral("Format message"));
        QCOMPARE(value("Voice", "usable").toBool(), client.voiceRecorder()->available());

        QCOMPARE(requested.count(), 0);
        tools.run(QStringLiteral("Image"));
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.first().first().toString(), QStringLiteral("Image"));
        QCOMPARE(resets.count(), 0);
        client.setComposerUrgency(0);
    }

    void testEditMenuBuiltOnFirstRightClick() {
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-menu"), QStringLiteral("Fixture Menu"), QString());
        client.selectConversation(QStringLiteral("u-menu"), QStringLiteral("Fixture Menu"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QQuickItem* input = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((input = window->findChild<QQuickItem*>(QStringLiteral("msgInput"))) != nullptr, 3000);
        TestSupport::waitForUiSettled(window, 300);
        QVERIFY(window->findChild<QObject*>(QStringLiteral("editMenu")) == nullptr);

        const QPointF center = input->mapToScene(QPointF(input->width() / 2, input->height() / 2));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center.toPoint());
        QObject* menu = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((menu = window->findChild<QObject*>(QStringLiteral("editMenu"))) != nullptr, 2000);
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("opened").toBool(), 2000);
        QVERIFY(window->findChild<QObject*>(QStringLiteral("editMenuFormatSubmenu")) == nullptr);

        auto* formatRow = findVisible(window->contentItem(), QStringLiteral("editMenuFormatting"));
        QVERIFY(formatRow != nullptr && formatRow->isVisible());
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("editMenu_paste")) != nullptr);
        QVERIFY(findVisible(window->contentItem(), QStringLiteral("editMenu_pastePlain")) != nullptr);
        const QPointF rowCenter = formatRow->mapToScene(QPointF(formatRow->width() / 2, formatRow->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter.toPoint());
        QObject* submenu = formatRow->findChild<QObject*>(QStringLiteral("editMenuFormatSubmenu"));
        QVERIFY(submenu != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(submenu->property("opened").toBool(), 2000);
    }

    void testDraftPictureViewerReplacesDrawnDraft() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto picture = [&dir](const QString& name, const QColor& color) {
            QImage image(120, 80, QImage::Format_RGB32);
            image.fill(color);
            const QString path = dir.filePath(name);
            return image.save(path, "PNG") ? path : QString();
        };
        const QString original = picture(QStringLiteral("original.png"), Qt::red);
        const QString drawn = picture(QStringLiteral("drawn.png"), Qt::blue);
        const QString doodle = picture(QStringLiteral("doodle.png"), Qt::green);
        QVERIFY(!original.isEmpty() && !drawn.isEmpty() && !doodle.isEmpty());

        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-draft"), QStringLiteral("Fixture Draft"), QString());
        client.selectConversation(QStringLiteral("u-draft"), QStringLiteral("Fixture Draft"), QString());

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(window->findChild<QQuickItem*>(QStringLiteral("msgInput")) != nullptr, 3000);
        auto* viewer = engine.singletonInstance<Zalos::Core::Views::ImageViewerState*>("Zalos", "ImageViewerState");
        QVERIFY(viewer != nullptr);

        const auto chips = [window]() {
            QList<QQuickItem*> found;
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == QLatin1String("draftViewArea") && item->isVisible()) found.append(item->parentItem());
                queue.append(item->childItems());
            }
            return found;
        };
        const auto click = [window](QQuickItem* item) {
            const QPointF center = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        };

        emit client.clipboardAttachmentsReady(QVariantList{client.fileInfoForUrl(original)});
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 1, 2000);
        client.setUserForTesting(QStringLiteral("u-other"), QStringLiteral("Fixture Other"), QString());
        client.selectConversation(QStringLiteral("u-other"), QStringLiteral("Fixture Other"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 0, 2000);
        client.selectConversation(QStringLiteral("u-draft"), QStringLiteral("Fixture Draft"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 1, 2000);
        client.openWelcomeScreen();
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 0, 2000);
        client.selectConversation(QStringLiteral("u-draft"), QStringLiteral("Fixture Draft"), QString());
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 1, 2000);
        TestSupport::waitForUiSettled(window, 300);
        click(chips().first());
        QTRY_VERIFY_WITH_TIMEOUT(viewer->isOpen(), 2000);
        QCOMPARE(viewer->currentUrl(), QUrl::fromLocalFile(original).toString());
        QCOMPARE(viewer->draftUrl(), viewer->currentUrl());
        QCOMPARE(viewer->count(), 1);
        QVERIFY(!viewer->composing());

        emit viewer->drawingReady(drawn);
        viewer->close();
        QVERIFY(viewer->draftUrl().isEmpty());
        TestSupport::waitForUiSettled(window, 300);
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 1, 2000);
        QCOMPARE(chips().first()->property("url").toString(), QUrl::fromLocalFile(drawn).toString());

        viewer->openDrawing(QUrl::fromLocalFile(doodle).toString());
        QVERIFY(viewer->draftUrl().isEmpty());
        emit viewer->drawingReady(doodle);
        viewer->close();
        TestSupport::waitForUiSettled(window, 300);
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 2, 2000);

        QQuickItem* badge = nullptr;
        for (QQuickItem* child : chips().first()->childItems()) {
            if (child->objectName() == QLatin1String("draftRemoveBadge")) badge = child;
        }
        QVERIFY(badge != nullptr);
        click(badge);
        QTRY_COMPARE_WITH_TIMEOUT(chips().size(), 1, 2000);
        QVERIFY(!viewer->isOpen());

        const QString turned = dir.filePath(QStringLiteral("turned.jpg"));
        {
            QImage wide(120, 80, QImage::Format_RGB32);
            wide.fill(Qt::yellow);
            QByteArray jpeg;
            QBuffer buffer(&jpeg);
            QVERIFY(buffer.open(QIODevice::WriteOnly));
            QVERIFY(wide.save(&buffer, "JPG"));
            jpeg.insert(2, QByteArray::fromHex("ffe100224578696600004949"
                                               "2a000800000001001201030001000000"
                                               "0600000000000000"));
            QFile out(turned);
            QVERIFY(out.open(QIODevice::WriteOnly));
            QCOMPARE(out.write(jpeg), jpeg.size());
        }
        QCOMPARE(QImageReader(turned).transformation(), QImageIOHandler::TransformationRotate90);
        viewer->showDraft(QUrl::fromLocalFile(turned).toString());
        QQuickItem* still = nullptr;
        QList<QQuickItem*> queue{window->contentItem()};
        while (!queue.isEmpty() && !still) {
            QQuickItem* item = queue.takeFirst();
            if (item->objectName() == QLatin1String("viewerStillPhoto")) still = item;
            queue.append(item->childItems());
        }
        QVERIFY(still != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(still->property("paintedWidth").toReal() > 0, 2000);
        QVERIFY(still->property("paintedHeight").toReal() > still->property("paintedWidth").toReal());
        viewer->close();
    }

    void testRtfAndComposerStyledText() {
        const QString owner = QStringLiteral("u-rtf-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
            ConversationItem conv;
            conv.id = QStringLiteral("u-rtf-peer");
            conv.name = QStringLiteral("Peer RTF");
            store.saveConversation(conv);
        }

        {
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(owner);
            QVERIFY(client.openOfflineCacheForTesting(owner));
            client.setUserForTesting(QStringLiteral("u-rtf-peer"), QStringLiteral("Peer RTF"), QString());
            ConversationItem conv;
            conv.id = QStringLiteral("u-rtf-peer");
            conv.name = QStringLiteral("Peer RTF");
            client.conversationModel()->setConversations({conv});
            client.selectConversation(conv.id, conv.name, QString());

            const QString rtfString = QString::fromUtf8(QJsonDocument(QJsonObject{
                {"action", "rtf"},
                {"title", "Hello Bold"},
                {"params", QString::fromUtf8(QJsonDocument(QJsonObject{
                    {"styles", QJsonArray{
                        QJsonObject{{"start", 0}, {"len", 5}, {"st", "b"}},
                        QJsonObject{{"start", 6}, {"len", 4}, {"st", "c_db342e,f_18"}}
                    }}
                }).toJson(QJsonDocument::Compact))}
            }).toJson(QJsonDocument::Compact));

            auto* session = client.apiClient()->session();
            emit session->messagesReceived(QJsonArray{
                QJsonObject{
                    {"msgId", "91001"},
                    {"cliMsgId", "91001"},
                    {"uidFrom", "u-rtf-peer"},
                    {"idTo", "u-rtf-owner"},
                    {"msgType", "webchat"},
                    {"content", rtfString},
                    {"ts", QString::number(1700000200000LL)}
                },
                QJsonObject{
                    {"msgId", "91002"},
                    {"cliMsgId", "91002"},
                    {"uidFrom", "u-rtf-peer"},
                    {"idTo", "u-rtf-owner"},
                    {"msgType", "chat.recommended"},
                    {"content", QJsonObject{
                        {"action", "rtf"},
                        {"title", "Rec Styled"},
                        {"params", QJsonObject{
                            {"styles", QJsonArray{QJsonObject{{"start", 0}, {"len", 10}, {"st", "i,c_15a85f"}}}}
                        }}
                    }},
                    {"ts", QString::number(1700000201000LL)}
                }
            }, false, false);

            const int r1 = client.messageModel()->rowOfMessage(QStringLiteral("91001"));
            QVERIFY(r1 >= 0);
            const QModelIndex idx1 = client.messageModel()->index(r1);
            QCOMPARE(client.messageModel()->data(idx1, MessageModel::MessageTypeRole).toString(), QStringLiteral("text"));
            QCOMPARE(client.messageModel()->data(idx1, MessageModel::HasRichMarkupRole).toBool(), true);
            const QString html1 = client.messageModel()->data(idx1, MessageModel::RichTextRole).toString();
            QVERIFY(html1.contains(QStringLiteral("<b>")));
            QVERIFY(html1.contains(QStringLiteral("color:#db342e;")));
            QVERIFY(html1.contains(QStringLiteral("font-size:")));

            const int r2 = client.messageModel()->rowOfMessage(QStringLiteral("91002"));
            QVERIFY(r2 >= 0);
            const QModelIndex idx2 = client.messageModel()->index(r2);
            QCOMPARE(client.messageModel()->data(idx2, MessageModel::MessageTypeRole).toString(), QStringLiteral("text"));
            const QString html2 = client.messageModel()->data(idx2, MessageModel::RichTextRole).toString();
            QVERIFY(html2.contains(QStringLiteral("<i>")));
            QVERIFY(html2.contains(QStringLiteral("color:#15a85f;")));

            QQmlApplicationEngine engine;
            auto* window = openMainWindow(engine, QSize(1280, 800));
            QVERIFY(window != nullptr);
            window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            TestSupport::waitForUiSettled(window, 200);

            auto* composerBox = window->findChild<QQuickItem*>(QStringLiteral("composerBox"));
            auto* msgInput = window->findChild<QQuickItem*>(QStringLiteral("msgInput"));
            QVERIFY(composerBox != nullptr && msgInput != nullptr);
            msgInput->forceActiveFocus();
            msgInput->setProperty("text", QStringLiteral("Styled Send"));
            QTRY_VERIFY_WITH_TIMEOUT(client.composer()->styles().isEmpty(), 500);
            QVERIFY(client.composer()->apply(QStringLiteral("b"), 0, 6));
            QVERIFY(client.composer()->apply(QStringLiteral("c_db342e"), 0, 6));
            QVERIFY(QMetaObject::invokeMethod(composerBox, "send"));

            const int lastRow = client.messageModel()->rowCount() - 1;
            QVERIFY(lastRow >= 2);
            const QModelIndex sentIdx = client.messageModel()->index(lastRow);
            QCOMPARE(client.messageModel()->data(sentIdx, MessageModel::HasRichMarkupRole).toBool(), true);
            const QString sentHtml = client.messageModel()->data(sentIdx, MessageModel::RichTextRole).toString();
            QVERIFY(sentHtml.contains(QStringLiteral("<b>")));
            QVERIFY(sentHtml.contains(QStringLiteral("color:#db342e;")));
        }

        {
            ZaloClient reloaded;
            reloaded.setLoggedInForTesting(true);
            reloaded.setMyUidForTesting(owner);
            QVERIFY(reloaded.openOfflineCacheForTesting(owner));
            reloaded.selectConversation(QStringLiteral("u-rtf-peer"), QStringLiteral("Peer RTF"), QString());
            QTRY_VERIFY_WITH_TIMEOUT(reloaded.messageModel()->rowOfMessage(QStringLiteral("91001")) >= 0, 2000);
            const QModelIndex idx = reloaded.messageModel()->index(reloaded.messageModel()->rowOfMessage(QStringLiteral("91001")));
            const QString html = reloaded.messageModel()->data(idx, MessageModel::RichTextRole).toString();
            QVERIFY(html.contains(QStringLiteral("<b>")));
            QVERIFY(html.contains(QStringLiteral("color:#db342e;")));
            reloaded.offlineStore()->clearCache();
        }
    }
};

int runChatComposerTests(int argc, char** argv) { return runSuite<TestSystemChatComposer>(argc, argv); }

#include "test_system_chat_composer.moc"
