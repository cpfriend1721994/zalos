#include "test_system_chat_support.h"

class TestSystemChatReactions : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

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
        client.handleReactionsForTesting(QJsonArray{QJsonObject{{"uidFrom", peer}, {"idTo", owner},
                                                                {"msgId", "reaction-jump-event"},
                                                                {"content", content}}},
                                         false, false);
        QCOMPARE(client.currentUnreadReactionCount(), 1);

        QVERIFY(QMetaObject::invokeMethod(chatArea, "goToNextUnreadReaction"));
        QTRY_COMPARE(client.currentUnreadReactionCount(), 0);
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
        client.handleReactionsForTesting(QJsonArray{addOld}, true);
        QCOMPARE(client.reactionDetails("m-rr").value("total").toInt(), 1);

        client.handleReactionsForTesting(QJsonArray{frame("u-a", "", -1, "ev-undo", now - 2000)}, true);
        QCOMPARE(client.reactionDetails("m-rr").value("total").toInt(), 0);

        client.handleReactionsForTesting(QJsonArray{addOld}, true);
        QCOMPARE(client.reactionDetails("m-rr").value("total").toInt(), 0);

        client.handleReactionsForTesting(QJsonArray{frame("u-a", "/-strong", 3, "ev-new", now - 1000)}, true);
        QCOMPARE(client.reactionDetails("m-rr").value("total").toInt(), 1);
    }

    void testReactionDetails() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        auto react = [](const QString& from, const QString& icon, int rType) {
            return QJsonObject{{"uidFrom", from}, {"idTo", "g-r"},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "m-r1"}}}}}}};
        };
        QVERIFY(!client.reactionDetails("m-r1").value("known").toBool());
        client.handleReactionsForTesting(QJsonArray{react("u-a", "/-heart", 5), react("u-b", "/-strong", 3),
                                                    react("u-c", "/-strong", 3), react("0", "/-heart", 5)}, true);
        QVariantMap d = client.reactionDetails("m-r1");
        QVERIFY(d.value("known").toBool());
        QCOMPARE(d.value("total").toInt(), 4);
        const QVariantList groups = d.value("groups").toList();
        QCOMPARE(groups.size(), 2);
        QCOMPARE(groups.at(0).toMap().value("count").toInt(), 2);
        const QVariantList people = d.value("people").toList();
        QCOMPARE(people.size(), 4);
        QVERIFY(people.first().toMap().value("isMe").toBool());
        QCOMPARE(people.first().toMap().value("emoji").toString(), QString::fromUtf8("❤️"));
        client.handleReactionsForTesting(QJsonArray{react("u-b", "", -1)}, true);
        d = client.reactionDetails("m-r1");
        QCOMPARE(d.value("total").toInt(), 3);
        QCOMPARE(d.value("groups").toList().size(), 2);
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
        client.handleReactionsForTesting(taps, true);
        QVariantMap d = client.reactionDetails("m-multi");
        QCOMPARE(d.value("total").toInt(), 13);
        QCOMPARE(d.value("groups").toList().first().toMap().value("count").toInt(), 10);
        const QVariantMap tu = d.value("people").toList().first().toMap();
        QCOMPARE(tu.value("uid").toString(), QString("u-tu"));
        QCOMPARE(tu.value("count").toInt(), 9);
        QCOMPARE(tu.value("emojis").toString(), QString::fromUtf8("❤️👍"));
        QCOMPARE(tu.value("perEmoji").toMap().value(QString::fromUtf8("👍")).toInt(), 3);
        client.handleReactionsForTesting(QJsonArray{tap("u-tu", "", -1, "r1")}, true);
        d = client.reactionDetails("m-multi");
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
        QVERIFY2(colorEmojiPixels > 40, "CBDT emoji fallback should draw colored emoji pixels");
    }

    void testDefaultReactionAndInterfaceScale() {
        QSettings settings;
        settings.remove(QStringLiteral("settings/defaultReaction"));
        settings.remove(QStringLiteral("appearance/interfaceScale"));

        ZaloClient client;
        QCOMPARE(client.defaultReaction(), QStringLiteral("like"));
        QCOMPARE(client.defaultReactionEmoji(), QStringLiteral("👍"));
        QCOMPARE(client.defaultReactionOptions().size(), 12);

        QSignalSpy spy(&client, &ZaloClient::settingsChanged);
        client.setDefaultReaction(QStringLiteral("heart"));
        QCOMPARE(client.defaultReaction(), QStringLiteral("heart"));
        QCOMPARE(client.defaultReactionEmoji(), QStringLiteral("❤️"));
        QCOMPARE(spy.count(), 1);

        client.setDefaultReaction(QStringLiteral("not_a_real_key"));
        QCOMPARE(client.defaultReaction(), QStringLiteral("heart"));
        QCOMPARE(spy.count(), 1);

        QCOMPARE(client.interfaceScale(), 100);
        QCOMPARE(client.interfaceScaleRestartRequired(), false);
        client.setInterfaceScale(0);
        QCOMPARE(client.interfaceScale(), 100);
        QCOMPARE(client.interfaceScaleRestartRequired(), false);
        client.setInterfaceScale(150);
        QCOMPARE(client.interfaceScale(), 150);
        QCOMPARE(client.interfaceScaleRestartRequired(), false);
        QCOMPARE(settings.value(QStringLiteral("appearance/interfaceScale")).toInt(), 150);

        client.setInterfaceScale(110);
        QCOMPARE(client.interfaceScale(), 110);
        QCOMPARE(client.interfaceScaleRestartRequired(), false);

        client.setInterfaceScale(115);
        QCOMPARE(client.interfaceScale(), 115);
        QCOMPARE(client.interfaceScaleRestartRequired(), false);

        QCOMPARE(ZaloClient::normalizeInterfaceScale(0), 100);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(50), 100);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(80), 80);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(85), 85);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(90), 90);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(100), 100);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(110), 110);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(113), 115);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(115), 115);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(125), 125);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(150), 150);
        QCOMPARE(ZaloClient::normalizeInterfaceScale(200), 100);

        settings.remove(QStringLiteral("settings/defaultReaction"));
        settings.remove(QStringLiteral("appearance/interfaceScale"));
    }
};

int runChatReactionsTests(int argc, char** argv) {
    TestSystemChatReactions test;
    if (!systemClassSelected(test.metaObject(), argc, argv)) return 0;
    return QTest::qExec(&test, argc, argv);
}

#include "test_system_chat_reactions.moc"
