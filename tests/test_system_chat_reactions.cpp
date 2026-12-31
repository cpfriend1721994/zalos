#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include <QPainter>
#include "core/views/chat_reaction_views.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "test_support_loopback.h"
#include "test_support_ws.h"
#include "core/sync/mobile_history_sync.h"
#include "core/network/pin_board.h"
#include <QGlyphRun>
#include <QTextLayout>
#include "core/network/reaction_board.h"
#include "core/network/user_profile.h"
#include "core/platform/ui_state.h"
#include "core/platform/theme_manager.h"
#include "core/paint/scene_paint.h"
#include "core/network/zalo_api_client.h"

class TestSystemChatReactions : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testWheelMovesTheReactionBar() {
        ZaloClient client;
        ThemeManager themeMgr;
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    width: 320; height: 240; visible: true
    Flickable {
        objectName: "chatBehind"
        width: 320; height: 240; contentHeight: 2000; contentY: 500
        ChatReactionStrip { objectName: "strip"; y: 600; x: 20; msgId: "m-fixture" }
    }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(!root.isNull(), qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("reactionStripList"));
        auto* strip = window->findChild<QQuickItem*>(QStringLiteral("strip"));
        auto* behind = window->findChild<QQuickItem*>(QStringLiteral("chatBehind"));
        QVERIFY(list != nullptr && strip != nullptr && behind != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_VERIFY(list->property("contentWidth").toDouble() > list->width() + 40);
        const auto x = [list]() { return list->property("contentX").toDouble(); };
        const double end = list->property("contentWidth").toDouble() - list->width();
        ulong stamp = 5000;
        const auto turn = [&](const QQuickItem* over, QPoint pixels, QPoint angle) {
            const QPointF at = over->mapToScene(QPointF(over->width() / 2, over->height() / 2));
            QWheelEvent wheel(at, window->mapToGlobal(at), pixels, angle, Qt::NoButton, Qt::NoModifier,
                              pixels.isNull() ? Qt::NoScrollPhase : Qt::ScrollUpdate, false);
            wheel.setTimestamp(stamp += 200);
            QCoreApplication::sendEvent(window, &wheel);
        };

        QCOMPARE(x(), 0.0);
        turn(list, {}, {0, -120});
        QTRY_COMPARE(x(), qMin(72.0, end));
        turn(list, {}, {0, 120});
        QTRY_COMPARE(x(), 0.0);
        for (int i = 0; i < qCeil(end / 72.0) + 1; ++i) turn(list, {}, {0, -120});
        QTRY_COMPARE(x(), end);
        turn(list, {}, {0, -120});
        QTest::qWait(250);
        QCOMPARE(x(), end);
        turn(list, {0, 30}, {0, 60});
        QCOMPARE(x(), end - 30.0);
        const QQuickItem* arrow = strip->childItems().constFirst();
        turn(arrow, {}, {0, 120});
        QTRY_VERIFY(x() < end - 60.0);
        QCOMPARE(behind->property("contentY").toDouble(), 500.0);
    }

    void testPeopleMenuStretchesToTheLongestName() {
        const QString peer = QStringLiteral("u-wide-peer");
        const QString name = QStringLiteral("Fixture Person With A Rather Long Display Name Number One");
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-wide-me"));
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());
        MessageItem item;
        item.id = QStringLiteral("64101");
        item.cliMsgId = item.id;
        item.isMine = true;
        item.text = QStringLiteral("Fixture wide menu");
        item.ts = QDateTime::currentMSecsSinceEpoch() - 60000;
        client.messageModel()->mergeMessages(peer, {item});
        const auto reactAs = [&](const QString& uid) {
            client.reactionBoard()->receive(QJsonArray{
                QJsonObject{{"uidFrom", uid}, {"idTo", peer}, {"content", QJsonObject{{"rIcon", "/-heart"}, {"rType", 5},
                    {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "64101"}}}}}}}}, false);
        };
        client.setUserForTesting(QStringLiteral("u-wide-short"), QStringLiteral("Fixture"), QString());
        reactAs(QStringLiteral("0"));
        reactAs(QStringLiteral("u-wide-short"));

        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    id: host
    width: 900; height: 460; visible: true
    ReactionDetailsPopup {
        id: reactions
        messageId: "64101"; view: ZaloClient.reactionBoard.detailView("64101"); tab: ""; areaWidth: host.width; areaHeight: 440
    }
    function show(): void { ZaloClient.reactionBoard.detailView("64101"); reactions.openAt(null, host.width / 2, 300, 330); }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(!root.isNull(), qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr && QTest::qWaitForWindowExposed(window));
        auto* menu = window->findChild<QObject*>(QStringLiteral("reactionDetailsPopup"));
        QVERIFY(menu != nullptr);
        const auto width = [menu]() { return menu->property("width").toDouble(); };
        for (const int percent : {100, 150}) {
            themeMgr.setInterfaceScalePercent(percent);
            const auto dp = [&](int px) { return qRound(px * themeMgr.uiScale()); };
            client.setUserForTesting(peer, QStringLiteral("Fixture"), QString());
            reactAs(peer);
            QMetaObject::invokeMethod(window, "show");
            QTRY_VERIFY(menu->property("opened").toBool());
            const double narrow = width();
            QVERIFY2(narrow >= dp(240) && narrow < dp(400), qPrintable(QString::number(narrow)));

            client.setUserForTesting(peer, name, QString());
            QMetaObject::invokeMethod(window, "show");
            QTRY_VERIFY2(width() > narrow + dp(60), qPrintable(QString::number(width())));
            QVERIFY(width() < window->width() - dp(16));
            TestSupport::waitForUiSettled(window, 200);
            auto* list = menu->property("contentItem").value<QQuickItem*>()->findChild<QQuickItem*>(QStringLiteral("reactionPeopleList"));
            QVERIFY(list != nullptr);
            int seen = 0;
            for (QQuickItem* row : list->property("contentItem").value<QQuickItem*>()->childItems()) {
                const QString title = row->property("title").toString();
                if (title.isEmpty() || !row->isVisible()) continue;
                ++seen;
                namespace Paint = Zalos::Core::Paint;
                const Paint::ScenePaint::TextLine text(title, Paint::ScenePaint::uiFont(Paint::ScenePaint::fontPx(13, 10)));
                const Paint::ScenePaint::TextLine note(row->property("note").toString(),
                                                       Paint::ScenePaint::uiFont(row->property("notePixelSize").toInt()));
                const double trailing = row->property("trailingWidth").toDouble();
                const double room = row->width() - 2 * dp(6) - dp(34) - dp(10) - (trailing > 0 ? trailing + dp(10) : note.width() + 5);
                QVERIFY2(text.naturalWidth() <= room, qPrintable(QStringLiteral("%1: %2 > %3").arg(title).arg(text.naturalWidth()).arg(room)));
            }
            QCOMPARE(seen, 3);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/reaction_people_wide_%1.png").arg(percent));

            const int full = window->width();
            window->resize(dp(260), 460);
            QTRY_COMPARE(width(), double(dp(260) - dp(16)));
            window->resize(full, 460);
            QTRY_VERIFY(width() > narrow + dp(60));
            QMetaObject::invokeMethod(menu, "close");
            QTRY_VERIFY(!menu->property("opened").toBool());
        }
        themeMgr.setInterfaceScalePercent(100);
    }

    void testReactionJumpKeepsMessageBelowPinBar() {
        const QString owner = QStringLiteral("u-reaction-jump-owner");
        const QString peer = QStringLiteral("u-reaction-jump-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.selectConversation(peer, QStringLiteral("Fixture Reaction Peer"), QString());

        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 300000;
        QVector<MessageItem> items;
        for (int i = 0; i < 100; ++i) {
            MessageItem item;
            item.id = QString::number(62000 + i);
            item.cliMsgId = item.id;
            item.isMine = true;
            item.text = QStringLiteral("Fixture reaction target %1").arg(i);
            item.ts = base + qint64(i) * 1000;
            items.append(item);
        }
        client.messageModel()->mergeMessages(peer, items);
        const int targetRow = client.messageModel()->rowOfMessage(QStringLiteral("62050"));
        QVERIFY(targetRow >= 0);

        const QJsonObject pinParams{{"global_msg_id", "62099"}, {"senderName", "Me"}, {"title", "Fixture pinned note"}};
        const QJsonObject pin{{"id", 1}, {"type", 2},
                              {"params", QString::fromUtf8(QJsonDocument(pinParams).toJson(QJsonDocument::Compact))}};
        client.pins()->applyListForTesting(peer, QJsonObject{{"data", QJsonArray{pin}}}, false);

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        auto* pinBar = window->findChild<QQuickItem*>(QStringLiteral("pinBar"));
        auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
        QVERIFY(list != nullptr && pinBar != nullptr && chatArea != nullptr);
        QVERIFY(pinBar->isVisible());

        const QJsonObject content{{"rIcon", "/-heart"}, {"rType", 5},
                                  {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "62050"}}}}};
        client.reactionBoard()->receive(QJsonArray{QJsonObject{{"uidFrom", peer}, {"idTo", owner},
                                                                {"msgId", "reaction-jump-event"},
                                                                {"content", content}}},
                                         false, false);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);

        QVERIFY(QMetaObject::invokeMethod(chatArea, "goToNextUnreadReaction"));
        QTRY_COMPARE(client.reactionBoard()->unreadCount(), 0);
        QTest::qWait(150);

        QQuickItem* target = nullptr;
        QVERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem*, target), Q_ARG(int, targetRow)));
        QVERIFY(target != nullptr);
        QVERIFY2(!list->property("stickToBottom").toBool(), "jumping to a reaction must stop following the end");
        const qreal targetTop = target->mapToScene(QPointF(0, 0)).y();
        const qreal targetBottom = target->mapToScene(QPointF(0, target->height())).y();
        const qreal pinBottom = pinBar->mapToScene(QPointF(0, pinBar->height())).y();
        const qreal listBottom = list->mapToScene(QPointF(0, list->height())).y();
        QVERIFY2(targetTop >= pinBottom + 8,
                 qPrintable(QStringLiteral("target top %1 is under the pin bar ending at %2").arg(targetTop).arg(pinBottom)));
        QVERIFY2(targetBottom <= listBottom,
                 qPrintable(QStringLiteral("target bottom %1 is below the list end %2").arg(targetBottom).arg(listBottom)));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_reaction_jump.png"));

        std::function<QQuickItem*(QQuickItem*, const char*)> byType = [&](QQuickItem* node, const char* type) -> QQuickItem* {
            if (QByteArray(node->metaObject()->className()).startsWith(QByteArray(type) + "_QMLTYPE_")) return node;
            for (QQuickItem* child : node->childItems())
                if (QQuickItem* hit = byType(child, type)) return hit;
            return nullptr;
        };
        QQuickItem* const content0 = window->contentItem();
        QTRY_VERIFY(byType(content0, "ChatJumpDownButton") != nullptr);
        QTRY_COMPARE(byType(content0, "ChatJumpDownButton")->opacity(), 1.0);
        {
            QQuickItem* jump = byType(content0, "ChatJumpDownButton");
            QTRY_COMPARE(jump->scale(), 1.0);
            QQuickItem* glow = findVisible(jump, QStringLiteral("jumpDownGlow"));
            QVERIFY(glow != nullptr);
            QCOMPARE(glow->opacity(), 0.0);
            QTest::mouseMove(window, jump->mapToScene(QPointF(jump->width() / 2, jump->height() / 2)).toPoint());
            QTRY_VERIFY(glow->opacity() > 0.1);
            QTest::qWait(200);
            QCOMPARE(jump->scale(), 1.0);
        }
        QVERIFY(QMetaObject::invokeMethod(chatArea, "jumpToBottom"));
        QTRY_VERIFY(byType(content0, "ChatJumpDownButton") == nullptr);

        QVERIFY(byType(content0, "ChatPinOverlay") == nullptr);
        pinBar->setProperty("expanded", true);
        QTRY_VERIFY(byType(content0, "ChatPinOverlay") != nullptr);
        window->requestActivate();
        QTRY_VERIFY(byType(content0, "ChatPinOverlay")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Escape);
        QCOMPARE(pinBar->property("expanded").toBool(), false);
        QTRY_VERIFY(byType(content0, "ChatPinOverlay") == nullptr);

        for (const char* idle : {"ChatEmptyState", "ChatSelectionBar", "ChatPhoneCardSuggest", "ComposerBankChips",
                                 "ComposerRecordingBar", "UpdateBanner", "ChatNoticeBar"})
            QVERIFY2(byType(content0, idle) == nullptr, idle);
    }

    void testReactionRemovalNotRevivedByReplay() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto frame = [now](const QString& from, const QString& icon, int rType, const QString& eventId, qint64 ts) {
            return QJsonObject{{"uidFrom", from}, {"idTo", "g-rr"}, {"msgId", eventId}, {"ts", QString::number(ts)},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "m-rr"}}}}}}};
        };
        const QJsonObject addOld = frame("u-a", "/-heart", 5, "ev-old", now - 3000);
        client.reactionBoard()->receive(QJsonArray{addOld}, true);
        QCOMPARE(client.reactionBoard()->details("m-rr").value("total").toInt(), 1);

        client.reactionBoard()->receive(QJsonArray{frame("u-a", "", -1, "ev-undo", now - 2000)}, true);
        QCOMPARE(client.reactionBoard()->details("m-rr").value("total").toInt(), 0);

        client.reactionBoard()->receive(QJsonArray{addOld}, true);
        QCOMPARE(client.reactionBoard()->details("m-rr").value("total").toInt(), 0);

        client.reactionBoard()->receive(QJsonArray{frame("u-a", "/-strong", 3, "ev-new", now - 1000)}, true);
        QCOMPARE(client.reactionBoard()->details("m-rr").value("total").toInt(), 1);
    }

    void testReactionBeforeItsMessageAttachesByClientId_data() {
        QTest::addColumn<bool>("cached");
        QTest::addColumn<bool>("chatOpen");
        QTest::newRow("saved, chat open") << true << true;
        QTest::newRow("saved, chat opened later") << true << false;
        QTest::newRow("memory only") << false << true;
    }

    void testReactionBeforeItsMessageAttachesByClientId() {
        QFETCH(bool, cached);
        QFETCH(bool, chatOpen);
        const QString owner = QStringLiteral("u-park-owner");
        const QString peer = QStringLiteral("u-park-peer");
        const QString other = QStringLiteral("u-park-other");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        ZaloClient client;
        if (cached) client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto* session = client.apiClient()->session();
        auto* board = client.reactionBoard();
        auto reaction = [&](const QString& icon, int rType, const QString& eventId, const QString& cliMsgId, qint64 ts) {
            return QJsonObject{{"uidFrom", peer}, {"idTo", owner}, {"msgId", eventId}, {"ts", QString::number(ts)},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "0"}, {"cMsgID", cliMsgId}}}}}}};
        };
        auto message = [&](const QString& id, const QString& cliMsgId, const QString& from, const QString& to) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cliMsgId}, {"uidFrom", from}, {"idTo", to}, {"msgType", "webchat"},
                               {"content", "fixture old words"}, {"ts", QString::number(now - 60000)}};
        };
        if (chatOpen) client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());

        const QJsonArray early{reaction("/-heart", 5, "ev-park-1", "55001", now - 50000),
                               reaction("/-strong", 3, "ev-park-2", "55002", now - 50000),
                               reaction("", -1, "ev-park-3", "55002", now - 40000)};
        emit session->reactionsReceived(early, false, false);
        emit session->messagesReceived(QJsonArray{message("9101", "55001", other, owner)}, false, true);
        emit session->messagesReceived(QJsonArray{message("9001", "55001", "0", peer), message("9002", "55002", "0", peer)},
                                       false, true);
        if (!chatOpen) client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());

        QTRY_COMPARE(client.messageModel()->message(peer, "9001").reaction, QString::fromUtf8("❤️"));
        QCOMPARE(client.messageModel()->message(peer, "9002").reaction, QString());
        QCOMPARE(board->details("9101").value("total").toInt(), 0);

        emit session->reactionsReceived(early, false, false);
        QCOMPARE(board->details("9001").value("total").toInt(), 1);
        QCOMPARE(board->details("9002").value("total").toInt(), 0);
        if (!cached) return;
        QCOMPARE(board->unreadCount(), 1);
        QVERIFY(board->hasUnread(QStringLiteral("9001")));
        Db::Query q(client.offlineStore()->databaseForTesting());
        QVERIFY(q.exec(QStringLiteral("SELECT COUNT(*) FROM reaction_events WHERE msg_id <> '9001'")) && q.next());
        QCOMPARE(q.value(0).toInt(), 0);
        q.finish();
        client.offlineStore()->clearCache();
    }

    void testPhoneSyncAsksForOldReactionsAgain() {
        using Sync = Zalos::Core::Sync::MobileHistorySync;
        const QString owner = QStringLiteral("u-resync-owner");
        TestSupport::Ws::RawWsPeer peer([](TestSupport::Ws::RawWsPeer& p, const QByteArray& request) {
            p.write(TestSupport::Ws::acceptResponse(request));
        });
        QVERIFY(peer.listening());
        ZaloClient client;
        client.setMyUidForTesting(owner);
        auto* session = client.apiClient()->session();
        session->setLoginInfoForTesting(QJsonObject{{"uid", owner}, {"zpw_ws", QJsonArray{peer.url(QStringLiteral("/")).toString()}}});
        session->connectRealtime();
        QTRY_VERIFY(peer.clientConnected());
        QTRY_VERIFY(!peer.lastRequest().isEmpty());
        QTest::qWait(30);
        const auto frame = [](int cmd, int subCmd, const QJsonObject& outer) {
            QByteArray header(4, '\0');
            header[0] = 1;
            qToLittleEndian<quint16>(quint16(cmd), header.data() + 1);
            header[3] = char(subCmd);
            return header + QJsonDocument(outer).toJson(QJsonDocument::Compact);
        };
        const QJsonObject queues{{"data", QJsonObject{{"qCmds", QJsonArray{QJsonObject{{"cmd", 610}, {"subCmd", 1}},
                                                                           QJsonObject{{"cmd", 611}, {"subCmd", 1}}}}}}};
        session->injectWsBinaryForTesting(frame(1, 1, {{"key", "fixture-key"}, {"encrypt", 0},
            {"data", QString::fromUtf8(QJsonDocument(queues).toJson(QJsonDocument::Compact))}}));
        const auto asked = [&peer](int cmd) {
            int count = 0;
            for (const auto& f : peer.frames()) {
                if (f.payload.size() < 4 || qFromLittleEndian<quint16>(f.payload.constData() + 1) != cmd) continue;
                if (QJsonDocument::fromJson(f.payload.mid(4)).object().value("first").toBool()) ++count;
            }
            return count;
        };
        QTRY_COMPARE(asked(610), 1);
        QTRY_COMPARE(asked(611), 1);

        auto* sync = client.historySyncForTesting();
        emit sync->stateChanged(Sync::Failed, QStringLiteral("fixture"), 0);
        emit sync->messagesImported(QJsonArray{QJsonObject{{"msgId", "9201"}, {"cliMsgId", "56001"}, {"uidFrom", "u-resync-peer"},
            {"idTo", owner}, {"msgType", "webchat"}, {"content", "fixture"}, {"ts", "1700000000000"}}}, false);
        emit sync->stateChanged(Sync::Done, QStringLiteral("fixture"), 100);
        emit sync->stateChanged(Sync::Idle, QString(), 0);
        QTRY_COMPARE(asked(610), 2);
        QTRY_COMPARE(asked(611), 2);
        QTest::qWait(50);
        QCOMPARE(asked(610), 2);
        QCOMPARE(asked(611), 2);
    }

    void testReactionBoardForgetsTheAccountOnLogout() {
        const QString owner = QStringLiteral("u-rb-owner");
        const QString peer = QStringLiteral("u-rb-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        bool hold = false;
        TestSupport::LoopbackApi api([&hold](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/message/reaction"))) return TestSupport::jsonEnvelope(1);
            return hold ? QByteArray() : TestSupport::jsonEnvelope(0);
        });
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(owner));
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "9951"}, {"cliMsgId", "9951"}, {"uidFrom", "0"}, {"idTo", peer},
                        {"msgType", "webchat"}, {"content", "fixture own words"}, {"ts", QString::number(now - 5000)}}},
            false, false);
        client.selectConversation(peer, QString(), QString());
        auto* board = client.reactionBoard();
        emit client.apiClient()->session()->reactionsReceived(QJsonArray{
            QJsonObject{{"uidFrom", peer}, {"idTo", owner}, {"msgId", "ev-rb-1"}, {"ts", QString::number(now)},
                        {"content", QJsonObject{{"rIcon", "/-heart"}, {"rType", 5},
                                                {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "9951"}}}}}}}},
            false, false);
        QCOMPARE(board->unreadCount(), 1);
        QVERIFY(board->hasUnread(QStringLiteral("9951")));
        board->react(QStringLiteral("9951"), QStringLiteral("like"));
        QTRY_COMPARE(board->details(QStringLiteral("9951")).value("total").toInt(), 2);
        auto* detail = board->detailView(QStringLiteral("9951"));
        QVERIFY(detail->property("known").toBool());

        hold = true;
        board->react(QStringLiteral("9951"), QStringLiteral("haha"));
        QTRY_COMPARE(api.held(), 1);
        QSignalSpy unread(board, &Zalos::Core::Network::ReactionBoard::unreadChanged);
        QSignalSpy notices(&client, &ZaloClient::notice);
        client.logout();
        QCOMPARE(unread.count(), 1);
        QCOMPARE(board->unreadCount(), 0);
        QVERIFY(board->unreadIcon().isEmpty());
        QVERIFY(board->nextUnreadId().isEmpty());
        QCOMPARE(board->cacheCountForTesting(), 0);
        QCOMPARE(board->clearMarkCountForTesting(), 0);
        QVERIFY(!detail->property("known").toBool());

        api.answerHeld(TestSupport::jsonEnvelope(0));
        QTest::qWait(200);
        QCOMPARE(board->cacheCountForTesting(), 0);
        QVERIFY(!board->details(QStringLiteral("9951")).value("known").toBool());
        for (const auto& shown : std::as_const(notices))
            QVERIFY(!shown.value(0).toString().contains(QString::fromUtf8("cảm xúc")));
    }

    void testReactionDetails() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        auto react = [](const QString& from, const QString& icon, int rType) {
            return QJsonObject{{"uidFrom", from}, {"idTo", "g-r"},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "m-r1"}}}}}}};
        };
        QVERIFY(!client.reactionBoard()->details("m-r1").value("known").toBool());
        client.reactionBoard()->receive(QJsonArray{react("u-a", "/-heart", 5), react("u-b", "/-strong", 3),
                                                    react("u-c", "/-strong", 3), react("0", "/-heart", 5)}, true);
        QVariantMap d = client.reactionBoard()->details("m-r1");
        QVERIFY(d.value("known").toBool());
        QCOMPARE(d.value("total").toInt(), 4);
        const QVariantList groups = d.value("groups").toList();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups.at(0).toMap().value("count").toInt(), 2);
        const QVariantList people = d.value("people").toList();
        QCOMPARE(people.size(), 4);
        QVERIFY(people.first().toMap().value("isMe").toBool());
        QCOMPARE(people.first().toMap().value("emoji").toString(), QString::fromUtf8("❤️"));
        client.reactionBoard()->receive(QJsonArray{react("u-b", "", -1)}, true);
        d = client.reactionBoard()->details("m-r1");
        QCOMPARE(d.value("total").toInt(), 3);
        QCOMPARE(d.value("groups").toList().size(), 2);
    }

    void testPeopleListsPickTheRowUnderThePointer() {
        const QString peer = QStringLiteral("u-people-peer");
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-people-me"));
        client.setUserForTesting(peer, QStringLiteral("Fixture Peer With A Rather Long Name"), QString());
        client.selectConversation(peer, QStringLiteral("Fixture Peer"), QString());
        MessageItem item;
        item.id = QStringLiteral("64001");
        item.cliMsgId = item.id;
        item.isMine = true;
        item.text = QStringLiteral("Fixture people");
        item.ts = QDateTime::currentMSecsSinceEpoch() - 60000;
        client.messageModel()->mergeMessages(peer, {item});
        const auto reactAs = [&](const QString& uid, const char* icon, int type) {
            client.reactionBoard()->receive(QJsonArray{
                QJsonObject{{"uidFrom", uid}, {"idTo", peer}, {"content", QJsonObject{{"rIcon", icon}, {"rType", type},
                    {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "64001"}}}}}}}}, false);
        };
        reactAs(peer, "/-heart", 5);
        reactAs(QStringLiteral("0"), "/-strong", 3);
        QVariantList groups;
        for (int i = 0; i < 3; ++i)
            groups.append(QVariantMap{{"id", QStringLiteral("g-people%1").arg(i)}, {"name", QStringLiteral("Fixture Group %1").arg(i)},
                                      {"avatar", QString()}, {"memberCount", 10}});
        client.viewProfile(peer);
        client.profile()->setRelatedGroupsForTesting(groups);
        client.ui()->setShowUserProfileModal(false);

        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QQmlComponent component(&engine);
        component.setData(R"(import QtQuick
import Zalos
Window {
    id: host
    width: 420; height: 460; visible: true
    color: ThemeManager.chatBackgroundColor
    property string shown: ""
    property int chosen: -1
    property string owner: leave.selectedNewOwnerId
    property var people: [{ uid: "-1", name: "All", hint: "Notify everyone" }, { uid: "a", name: "Fixture One" },
                          { uid: "b", name: "Fixture Two With A Name That Is Much Too Long For One Single Row", hint: "Nickname" }]
    property var quick: [{ keyword: "hello", preview: "Fixture quick message" }, { keyword: "bye", preview: "" }]
    MemberRoster { id: roster; Component.onCompleted: { setAll([{ id: "m1", name: "Fixture Member" }, { id: "m2", name: "Fixture Other" }, { id: "m3", name: "Fixture Third" }]); showAll(); } }
    component Suggest: ChatSuggestPopup {
        composerFocused: host.shown === mode; composerY: 0; hostWidth: 400; areaHeight: 440; y: 10; index: 1
        onChosen: function(row: int): void { host.chosen = row; }
    }
    Suggest { mode: "mention"; items: host.people; count: 3 }
    Suggest { mode: "quick"; items: host.quick; count: 2 }
    ReactionDetailsPopup {
        id: reactions
        messageId: "64001"; view: ZaloClient.reactionBoard.detailView("64001"); tab: ""; areaWidth: 420; areaHeight: 440
    }
    ConversationLeaveConfirmDialog {
        id: leave
        confirmAction: "leave"; confirmTarget: ""; confirmName: ""; myRole: "owner"; leaveOwnerRoster: roster
    }
    UserProfileMutualGroups { visible: host.shown === "mutual"; x: 20; y: 20; width: 340 }
    function show(what: string): void {
        leave.close(); reactions.close();
        host.shown = what;
        if (what === "reactions") reactions.openAt(null, 210, 300, 330);
        else if (what === "leave") leave.open();
    }
})", QUrl());
        QScopedPointer<QObject> root(component.create());
        QVERIFY2(root, qPrintable(component.errorString()));
        auto* window = qobject_cast<QQuickWindow*>(root.data());
        QVERIFY(window != nullptr);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto show = [&](const char* what, const QPoint& pointer) {
            QTest::mouseMove(window, QPoint(2, 2));
            QMetaObject::invokeMethod(window, "show", Q_ARG(QString, QString::fromLatin1(what)));
            QTest::qWait(350);
            QTest::mouseMove(window, pointer);
            TestSupport::waitForUiSettled(window, 200);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/people_%1.png").arg(QLatin1String(what)));
        };
        show("mention", QPoint(200, 124));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(200, 124));
        QCOMPARE(window->property("chosen").toInt(), 2);
        show("quick", QPoint(200, 36));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(200, 36));
        QCOMPARE(window->property("chosen").toInt(), 0);
        show("reactions", QPoint(200, 280));
        show("mutual", QPoint(200, 65));
        show("leave", QPoint(2, 2));
        QQuickItem* section = nullptr;
        QTRY_VERIFY((section = window->findChild<QQuickItem*>(QStringLiteral("leaveOwnerPickerSection"))) != nullptr);
        const QPoint second = section->mapToScene(QPointF(section->width() / 2, 4 + 42 + 20)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, second);
        QCOMPARE(window->property("owner").toString(), QStringLiteral("m2"));
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/people_leave_picked.png"));
    }

    void testReactionMenuOpensAbovePillOnHoverAndClick() {
        const QString owner = QStringLiteral("u-reaction-menu-owner");
        const QString peer = QStringLiteral("u-reaction-menu-peer");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.openOfflineCacheForTesting(owner);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        client.setUserForTesting(peer, QStringLiteral("Fixture Reaction Peer"), QString());
        client.selectConversation(peer, QStringLiteral("Fixture Reaction Peer"), QString());
        QVector<MessageItem> items;
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 300000;
        for (int i = 0; i < 40; ++i) {
            MessageItem item;
            item.id = QString::number(63000 + i);
            item.cliMsgId = item.id;
            item.isMine = true;
            item.text = QStringLiteral("Fixture reaction menu %1").arg(i);
            item.ts = base + qint64(i) * 1000;
            items.append(item);
        }
        client.messageModel()->mergeMessages(peer, items);
        client.reactionBoard()->receive(QJsonArray{
            QJsonObject{{"uidFrom", peer}, {"idTo", owner}, {"content", QJsonObject{{"rIcon", "/-heart"}, {"rType", 5},
                {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "63039"}}}}}}}}, false);

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 600);
        auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
        auto* list = window->findChild<QQuickItem*>(QStringLiteral("messageList"));
        QVERIFY(chatArea != nullptr && list != nullptr);
        QQuickItem* pill = nullptr;
        QTRY_VERIFY((pill = findVisible(window->contentItem(), QStringLiteral("reactionPill"))) != nullptr);
        TestSupport::waitForUiSettled(window, 400);
        const auto pillRect = [&pill] { return pill->mapRectToScene(QRectF(0, 0, pill->width(), pill->height())); };
        const auto hoverPill = [window, &pillRect] {
            QTest::mouseMove(window, QPoint(2, 2));
            QTest::qWait(50);
            QTest::mouseMove(window, QPoint(qRound(pillRect().center().x()), qRound(pillRect().top()) - 6));
            QTest::qWait(150);
            QTest::mouseMove(window, pillRect().center().toPoint());
        };
        const auto menu = [chatArea] { return chatArea->findChild<QObject*>(QStringLiteral("reactionDetailsPopup")); };
        const auto opened = [&menu] { return menu() != nullptr && menu()->property("opened").toBool(); };

        hoverPill();
        QTRY_VERIFY_WITH_TIMEOUT(opened(), 3000);
        TestSupport::waitForUiSettled(window, 300);
        auto* content = menu()->property("contentItem").value<QQuickItem*>();
        QVERIFY(content != nullptr);
        const auto frame = [&content] {
            const QQuickItem* item = content->parentItem();
            return item->mapRectToScene(QRectF(0, 0, item->width(), item->height()));
        };
        QVERIFY2(frame().height() > 70, qPrintable(QString::number(frame().height())));
        QVERIFY2(frame().bottom() <= pillRect().top(), qPrintable(QStringLiteral("%1 > %2").arg(frame().bottom()).arg(pillRect().top())));
        const double wantedCentre = qMin(pillRect().center().x(), chatArea->mapToScene(QPointF(chatArea->width(), 0)).x() - 8 - frame().width() / 2);
        QVERIFY2(qAbs(frame().center().x() - wantedCentre) <= 2, qPrintable(QStringLiteral("%1 vs %2").arg(frame().center().x()).arg(wantedCentre)));
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/test_reaction_menu.png"));

        QTest::mouseMove(window, frame().center().toPoint());
        QTest::qWait(600);
        QVERIFY(opened());
        QTest::mouseMove(window, QPoint(2, 2));
        QTRY_VERIFY_WITH_TIMEOUT(!opened(), 3000);

        hoverPill();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pillRect().center().toPoint());
        QVERIFY(opened());
        list->setProperty("contentY", list->property("contentY").toDouble() - 40);
        QTRY_VERIFY_WITH_TIMEOUT(!opened(), 300);

        hoverPill();
        QTRY_VERIFY_WITH_TIMEOUT(opened(), 3000);
        client.openWelcomeScreen();
        QTRY_VERIFY_WITH_TIMEOUT(!opened(), 3000);
    }

    void testReactionMultipleTapsPerPerson() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        auto tap = [](const QString& from, const QString& icon, int rType, const QString& eventId) {
            return QJsonObject{{"msgId", eventId}, {"uidFrom", from}, {"idTo", "g-r"}, {"ts", "1700000000000"},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "m-multi"}}}}}}};
        };
        QJsonArray taps;
        for (int i = 0; i < 6; ++i) taps.append(tap("u-tu", "/-heart", 5, QString("h%1").arg(i)));
        for (int i = 0; i < 3; ++i) taps.append(tap("u-tu", "/-strong", 3, QString("s%1").arg(i)));
        for (int i = 0; i < 4; ++i) taps.append(tap("u-harvey", "/-heart", 5, QString("x%1").arg(i)));
        taps.append(tap("u-tu", "/-heart", 5, "h0"));
        client.reactionBoard()->receive(taps, true);
        QVariantMap d = client.reactionBoard()->details("m-multi");
        QCOMPARE(d.value("total").toInt(), 13);
        QCOMPARE(d.value("groups").toList().first().toMap().value("count").toInt(), 10);
        const QVariantMap tu = d.value("people").toList().first().toMap();
        QCOMPARE(tu.value("uid").toString(), QString("u-tu"));
        QCOMPARE(tu.value("count").toInt(), 9);
        QCOMPARE(tu.value("emojis").toString(), QString::fromUtf8("❤️👍"));
        QCOMPARE(tu.value("perEmoji").toMap().value(QString::fromUtf8("👍")).toInt(), 3);
        client.reactionBoard()->receive(QJsonArray{tap("u-tu", "", -1, "r1")}, true);
        d = client.reactionBoard()->details("m-multi");
        QCOMPARE(d.value("total").toInt(), 4);
        QCOMPARE(d.value("people").toList().size(), 1);
    }

    void testEmojiFallbackRendersColorAndAscii() {
        const QString emojiFamily = Zalos::Core::Platform::ThemeManager::registerEmojiFallbackFont();
        QVERIFY(!emojiFamily.isEmpty());

        QImage canvas(320, 72, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::white);
        {
            QPainter p(&canvas);
            QFont f(QStringLiteral("Sans Serif"), 24);
            p.setFont(f);
            p.setPen(Qt::black);
            p.drawText(QRect(0, 0, 150, 72), Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("Hello 123 #*"));
            p.drawText(QRect(150, 0, 170, 72), Qt::AlignVCenter | Qt::AlignLeft,
                       QStringLiteral("\U0001F600\u2764\uFE0F\U0001F44D\U0001F389"));
        }

        int asciiInkPixels = 0;
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 0; x < 150; ++x) {
                const QColor c = canvas.pixelColor(x, y);
                if (c.red() < 200 || c.green() < 200 || c.blue() < 200) ++asciiInkPixels;
            }
        }
        QVERIFY2(asciiInkPixels > 40, "ASCII text/digits should render visibly with emoji fallback active");

        int colorEmojiPixels = 0;
        for (int y = 0; y < canvas.height(); ++y) {
            for (int x = 150; x < canvas.width(); ++x) {
                const QColor c = canvas.pixelColor(x, y);
                const int spread = std::max({c.red(), c.green(), c.blue()}) - std::min({c.red(), c.green(), c.blue()});
                if (spread > 40) ++colorEmojiPixels;
            }
        }
        QVERIFY2(colorEmojiPixels > 40, "Twemoji fallback should draw colored emoji pixels");
    }

    void testJoinedEmojiDrawAsOnePicture() {
        QVERIFY(!ThemeManager::registerEmojiFallbackFont().isEmpty());
        const auto glyphs = [](const QString& text) {
            QFont font(QStringLiteral("Noto Sans"));
            font.setPixelSize(19);
            QTextLayout layout(text, font);
            layout.beginLayout();
            layout.createLine().setLineWidth(600);
            layout.endLayout();
            int count = 0;
            for (const QGlyphRun& run : layout.glyphRuns()) count += int(run.glyphIndexes().size());
            return count;
        };
        const QString kneeling = QStringLiteral("\U0001F9CE\u200D\u2640\uFE0F\u200D\u27A1\uFE0F");
        const QStringList joined{
            kneeling,
            QStringLiteral("\U0001F9CE\u200D\u2640\uFE0F"),
            QStringLiteral("\U0001F937\u200D\u2640\uFE0F"),
            QStringLiteral("\U0001F937\U0001F3FD\u200D\u2642\uFE0F"),
            QStringLiteral("\u2764\uFE0F\u200D\U0001F525"),
            QStringLiteral("\U0001F3F3\uFE0F\u200D\U0001F308"),
            QStringLiteral("\U0001F468\u200D\U0001F469\u200D\U0001F467"),
            QStringLiteral("1\uFE0F\u20E3"),
            QStringLiteral("\U0001F1FB\U0001F1F3"),
        };
        for (const QString& emoji : joined) {
            QVERIFY2(glyphs(emoji) == 1, qPrintable(QStringLiteral("%1 drew %2 pictures").arg(emoji).arg(glyphs(emoji))));
        }
        QCOMPARE(glyphs(kneeling + kneeling + kneeling), 3);

        const QString html = Zalos::Core::Models::MessageModel::linkify(kneeling + QStringLiteral(" oke"), 1.0);
        QVERIFY2(html.contains(kneeling), qPrintable(html));
    }

    void testDefaultReactionAndInterfaceScale() {
        QSettings settings;
        settings.remove(QStringLiteral("settings/defaultReaction"));
        settings.remove(QStringLiteral("appearance/interfaceScale"));

        ZaloClient client;
        QCOMPARE(client.settings()->defaultReaction(), QStringLiteral("like"));
        QCOMPARE(client.settings()->defaultReactionEmoji(), QStringLiteral("👍"));
        QStringList quickEmoji;
        for (const QVariant& option : client.settings()->defaultReactionOptions())
            quickEmoji << option.toMap().value(QStringLiteral("emoji")).toString();
        QCOMPARE(quickEmoji, QStringList({QStringLiteral("👍"), QStringLiteral("❤️"), QStringLiteral("😆"), QStringLiteral("😄"),
                                          QStringLiteral("😂"), QStringLiteral("🤣"), QStringLiteral("😉"), QStringLiteral("👏")}));

        QSignalSpy spy(client.settings(), &AppPreferences::defaultReactionChanged);
        client.settings()->setDefaultReaction(QStringLiteral("heart"));
        QCOMPARE(client.settings()->defaultReaction(), QStringLiteral("heart"));
        QCOMPARE(client.settings()->defaultReactionEmoji(), QStringLiteral("❤️"));
        QCOMPARE(spy.count(), 1);

        client.settings()->setDefaultReaction(QStringLiteral("not_a_real_key"));
        QCOMPARE(client.settings()->defaultReaction(), QStringLiteral("heart"));
        QCOMPARE(spy.count(), 1);

        QCOMPARE(client.settings()->interfaceScale(), 100);
        client.settings()->setInterfaceScale(0);
        QCOMPARE(client.settings()->interfaceScale(), 100);
        client.settings()->setInterfaceScale(150);
        QCOMPARE(client.settings()->interfaceScale(), 150);
        QCOMPARE(settings.value(QStringLiteral("appearance/interfaceScale")).toInt(), 150);

        client.settings()->setInterfaceScale(110);
        QCOMPARE(client.settings()->interfaceScale(), 110);

        client.settings()->setInterfaceScale(115);
        QCOMPARE(client.settings()->interfaceScale(), 115);

        QCOMPARE(AppPreferences::normalizeInterfaceScale(0), 100);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(50), 100);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(80), 80);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(85), 85);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(90), 90);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(100), 100);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(110), 110);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(113), 115);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(115), 115);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(125), 125);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(150), 150);
        QCOMPARE(AppPreferences::normalizeInterfaceScale(200), 100);

        settings.remove(QStringLiteral("settings/defaultReaction"));
        settings.remove(QStringLiteral("appearance/interfaceScale"));
    }
};

int runChatReactionsTests(int argc, char** argv) { return runSuite<TestSystemChatReactions>(argc, argv); }

#include "test_system_chat_reactions.moc"
