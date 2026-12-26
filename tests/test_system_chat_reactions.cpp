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
