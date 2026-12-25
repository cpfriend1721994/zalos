#include "test_system_chat_support.h"
#include "core/views/conversation_selection.h"
#include "platform/conversation_row_item.h"

namespace AppSettings = Zalos::Core::Platform::AppSettings;

class TestSystemChatSidebar : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testConversationSelectionRangeExtendAndLimit() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        QVector<ConversationItem> items;
        for (int i = 0; i < 8; ++i) {
            ConversationItem item;
            item.id = QStringLiteral("pick-%1").arg(i);
            item.name = QStringLiteral("Fixture %1").arg(i);
            items.append(item);
        }
        client.conversationModel()->setConversations(items);
        QCOMPARE(client.conversationModel()->rowCount(), 8);
        const auto id = [&client](int row) { return client.conversationModel()->idAtRow(row); };
        QSignalSpy notices(&client, &ZaloClient::notice);
        Zalos::Core::Views::ConversationSelection picks;
        QCOMPARE(picks.limit(), 5);

        picks.selectRangeTo(id(1));
        QVERIFY(picks.selectionMode());
        QCOMPARE(picks.count(), 1);
        QCOMPARE(picks.anchorId(), id(1));
        picks.selectRangeTo(id(3));
        QCOMPARE(picks.count(), 3);
        QCOMPARE(picks.anchorId(), id(1));
        QCOMPARE(picks.cursorId(), id(3));

        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 4);
        QCOMPARE(picks.cursorId(), id(4));
        picks.extendBy(-1, 8);
        QCOMPARE(picks.count(), 3);
        QVERIFY(!picks.contains(id(4)));
        QCOMPARE(picks.cursorId(), id(3));
        QCOMPARE(notices.count(), 0);

        picks.selectRangeTo(id(7));
        QCOMPARE(picks.count(), 5);
        QVERIFY(picks.contains(id(5)));
        QVERIFY(!picks.contains(id(6)));
        QCOMPARE(notices.count(), 1);

        picks.enter(id(0));
        for (int i = 0; i < 4; ++i) picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 5);
        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 5);
        QCOMPARE(picks.cursorId(), id(4));
        QCOMPARE(notices.count(), 2);
        picks.toggle(id(6));
        QCOMPARE(picks.count(), 5);
        QCOMPARE(picks.anchorId(), id(6));
        QCOMPARE(notices.count(), 3);
        picks.toggle(id(0));
        QCOMPARE(picks.count(), 4);

        picks.enter(id(7));
        picks.extendBy(1, 8);
        QCOMPARE(picks.count(), 1);
        QCOMPARE(picks.cursorId(), id(7));

        const QString first = id(0);
        const QString second = id(1);
        const QString third = id(2);
        picks.enter(first);
        picks.toggle(second);
        picks.toggle(third);
        client.conversationModel()->removeConversation(second);
        QTRY_COMPARE(picks.count(), 2);
        client.hiddenChats()->setThreads({third});
        QTRY_COMPARE(picks.count(), 1);
        QCOMPARE(picks.selectedIds(), QStringList{first});

        QSignalSpy changes(&picks, &Zalos::Core::Views::ConversationSelection::changed);
        client.setLoggedInForTesting(false);
        QVERIFY(!picks.selectionMode());
        QCOMPARE(picks.count(), 0);
        QVERIFY(picks.anchorId().isEmpty());
        QVERIFY(changes.count() > 0);
    }

    void testHiddenBlocksLoadOnDemand() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-lazy"), QStringLiteral("Fixture Lazy"), QString());
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "99810"}, {"cliMsgId", "99810"}, {"uidFrom", "u-lazy"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "Fixture line"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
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
        const auto find = [window](const QString& name) -> QQuickItem* {
            QList<QQuickItem*> queue{window->contentItem()};
            while (!queue.isEmpty()) {
                QQuickItem* item = queue.takeFirst();
                if (item->objectName() == name) return item;
                queue.append(item->childItems());
            }
            return nullptr;
        };

        QQuickItem* sidebar = find(QStringLiteral("sidebar"));
        QVERIFY(sidebar != nullptr);
        QVERIFY(find(QStringLiteral("notificationCenterPane")) == nullptr);
        sidebar->setProperty("notificationCenterOpen", true);
        QQuickItem* pane = find(QStringLiteral("notificationCenterPane"));
        QVERIFY(pane != nullptr);
        QVERIFY(pane->isVisible());
        QCOMPARE(pane->size(), sidebar->size());
        QMetaObject::invokeMethod(pane, "closeRequested");
        QVERIFY(!sidebar->property("notificationCenterOpen").toBool());
        QTRY_VERIFY(find(QStringLiteral("notificationCenterPane")) == nullptr);

        QQuickItem* row = nullptr;
        QList<QQuickItem*> queue{window->contentItem()};
        while (!queue.isEmpty() && !row) {
            QQuickItem* item = queue.takeFirst();
            if (item->property("swipeRevealWidth").isValid()) row = item;
            queue.append(item->childItems());
        }
        QVERIFY(row != nullptr);
        QVERIFY(find(QStringLiteral("swipePinAction")) == nullptr);
        const double reveal = row->property("swipeRevealWidth").toDouble();
        row->setProperty("swipeX", -reveal);
        QTRY_COMPARE(row->property("swipeX").toDouble(), -reveal);
        QQuickItem* actions = find(QStringLiteral("conversationSwipeActions"));
        QVERIFY(actions != nullptr);
        QVERIFY(find(QStringLiteral("swipePinAction"))->isVisible());
        QCOMPARE(actions->mapToItem(row, QPointF(actions->width(), 0)).x(), row->width());
        QCOMPARE(actions->width(), reveal);
        row->setProperty("swipeX", 0);
        QTRY_VERIFY(find(QStringLiteral("swipePinAction")) == nullptr);
    }

    void testHiddenPinAttemptsAreThrottled() {
        const auto clearPersisted = []() {
            AppSettings::Scope settings;
            settings.remove(QStringLiteral("security/hiddenPinFailures"));
            settings.remove(QStringLiteral("security/hiddenPinBlockedUntil"));
        };
        clearPersisted();
        HiddenChats chats(nullptr);
        chats.applyRemotePin(HiddenChats::pinDigest("2468"));
        for (const char* partial : {"1", "12", "123"}) QVERIFY(!chats.revealForQuery(partial));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        for (int i = 0; i < 10; ++i) QVERIFY(!chats.revealForQuery(QStringLiteral("0000")));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        for (const char* wrong : {"0001", "0002", "0003"}) QVERIFY(!chats.attemptPin(wrong));
        QCOMPARE(chats.retryAfterSeconds(), 0);
        QVERIFY(!chats.attemptPin("0004"));
        QVERIFY(chats.retryAfterSeconds() > 0 && chats.retryAfterSeconds() <= 30);
        QVERIFY(!chats.attemptPin("2468"));
        QVERIFY(!chats.revealForQuery(QStringLiteral("2468")));

        HiddenChats restarted(nullptr);
        restarted.applyRemotePin(HiddenChats::pinDigest("2468"));
        QVERIFY(restarted.retryAfterSeconds() > 0);
        QVERIFY(!restarted.attemptPin("2468"));

        {
            AppSettings::Scope settings;
            settings.setValue(QStringLiteral("security/hiddenPinBlockedUntil"), QDateTime::currentMSecsSinceEpoch() - 1);
        }
        HiddenChats expired(nullptr);
        expired.applyRemotePin(HiddenChats::pinDigest("2468"));
        QCOMPARE(expired.retryAfterSeconds(), 0);
        QVERIFY(expired.revealForQuery(QStringLiteral("2468")));
        AppSettings::Scope settings;
        QVERIFY(!settings.contains(QStringLiteral("security/hiddenPinFailures")));
        clearPersisted();
    }

    void testHiddenConversationsZaloStyle() {
        QCOMPARE(HiddenChats::pinDigest("1234"), QString("81dc9bdb52d04dc20036dbd8313ed055"));
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        QVERIFY(!client.hiddenChats()->hasHiddenPin());
        QVERIFY(!client.hiddenChats()->attemptPin("1234"));
        client.setHiddenPinHashForTesting(HiddenChats::pinDigest("2468"));
        QVERIFY(client.hiddenChats()->hasHiddenPin());
        QVERIFY(client.hiddenChats()->attemptPin("2468"));
        for (const char* bad : {"2469", "24680", "246", "abcd", ""}) QVERIFY2(!client.hiddenChats()->attemptPin(bad), bad);

        auto* model = client.conversationModel();
        model->addConversation({.id = "u-hide-a", .name = "Fixture Hidden Friend", .lastMessage = "fixture secret words", .timestampStr = "10:00"});
        model->addConversation({.id = "u-hide-b", .name = "Fixture Visible Friend", .lastMessage = "fixture hello", .timestampStr = "10:01"});
        model->setUnreadCount("u-hide-a", 3);
        model->setUnreadCount("u-hide-b", 2);
        QCOMPARE(model->totalUnreadCount(), 5);
        auto has = [model](const QString& id) {
            for (int r = 0; r < model->rowCount(); ++r)
                if (model->data(model->index(r, 0), ConversationModel::IdRole).toString() == id) return true;
            return false;
        };

        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-a"}, {"is_group", "0"}}}},
            {"del_items", QJsonArray{}}});
        QVERIFY(client.isConversationHidden("u-hide-a"));
        QVERIFY(!has("u-hide-a"));
        QCOMPARE(model->totalUnreadCount(), 2);
        QVERIFY(!client.canHideConversation("u-hide-a"));
        QVERIFY(client.canHideConversation("u-hide-b"));
        QVERIFY(client.needsHiddenPin("u-hide-a"));
        QVERIFY(!client.needsHiddenPin("u-hide-b"));

        model->setSearchFilter("hidden friend");
        QVERIFY(has("u-hide-a"));
        model->setSearchFilter("secret words");
        QVERIFY(!has("u-hide-a"));
        model->setSearchFilter("2468");
        QVERIFY(model->hiddenPinReveal());
        auto* hidden = client.hiddenSearch();
        hidden->setQuery("2468");
        hidden->runNow();
        QCOMPARE(hidden->count(), 1);
        QCOMPARE(hidden->data(hidden->index(0), MessageSearchModel::ConvIdRole).toString(), QString("u-hide-a"));
        hidden->setQuery("2469");
        hidden->runNow();
        QCOMPARE(hidden->count(), 0);
        model->setSearchFilter("");
        QVERIFY(!model->hiddenPinReveal());

        QSignalSpy hiddenUnreadSpy(client.hiddenChats(), &HiddenChats::unreadChanged);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9701"}, {"cliMsgId", "9701"}, {"uidFrom", "u-hide-a"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "fixture hidden ping"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        QVERIFY(client.hiddenChats()->hiddenUnread());
        QCOMPARE(hiddenUnreadSpy.count(), 1);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-hide-a"), 0);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "9702"}, {"cliMsgId", "9702"}, {"uidFrom", "u-hide-b"}, {"idTo", "u-me"}, {"msgType", "webchat"},
            {"content", "fixture visible ping"}, {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}},
            false, false);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-hide-b"), 1);
        model->setUnreadCount("u-hide-b", 2);
        QCOMPARE(model->totalUnreadCount(), 2);
        client.hiddenChats()->dismissUnread();
        QVERIFY(!client.hiddenChats()->hiddenUnread());

        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{}}, {"del_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-a"}, {"is_group", 0}}}}});
        QVERIFY(!client.isConversationHidden("u-hide-a"));
        QVERIFY(has("u-hide-a"));
        client.handleSyncControlForTesting("hidden_chat", "change_pin",
                                           QJsonObject{{"pin", HiddenChats::pinDigest("1357").toUpper()}});
        QVERIFY(client.hiddenChats()->attemptPin("1357"));
        QVERIFY(!client.hiddenChats()->attemptPin("2468"));
        client.handleSyncControlForTesting("hidden_chat", "add_remove", QJsonObject{
            {"add_items", QJsonArray{QJsonObject{{"thread_id", "u-hide-b"}, {"is_group", 0}}}}, {"del_items", QJsonArray{}}});
        client.handleSyncControlForTesting("hidden_chat", "reset", QJsonObject{});
        QVERIFY(!client.hiddenChats()->hasHiddenPin());
        QVERIFY(!client.isConversationHidden("u-hide-b"));
        QVERIFY(!model->contains("u-hide-b"));
        QVERIFY(model->contains("u-hide-a"));
    }

    void testMyDocumentsIsNotTheLastChat() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{{"uid", "u-me"}, {"send2me_id", "u-docs"}});
        QCOMPARE(client.myCloudId(), QStringLiteral("u-docs"));
        client.setUserForTesting("u-peer", "Fixture Peer", "");
        Zalos::Core::Models::ConversationItem peer;
        peer.id = "u-peer";
        peer.name = "Fixture Peer";
        client.conversationModel()->upsertConversation(peer);

        client.openMessagesTab();
        QVERIFY(client.currentConversationId().isEmpty());

        client.openMyCloud();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-docs"));
        client.openMessagesTab();
        QVERIFY2(client.currentConversationId().isEmpty(), "no regular chat yet: Messages shows the welcome screen");

        client.selectConversation("u-peer", "Fixture Peer", "");
        client.openMyCloud();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-docs"));
        QCOMPARE(client.lastChatId(), QStringLiteral("u-peer"));
        client.openMessagesTab();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-peer"));
        QCOMPARE(client.currentNavigationTab(), QStringLiteral("messages"));

        client.openMessagesTab();
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-peer"));
    }

    void testAntiPeekingQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::antiPeekingToggled, client.settings(), &AppPreferences::setAntiPeeking);
        QObject::connect(client.settings(), &AppPreferences::antiPeekingChanged, &tray, [&]() { tray.setAntiPeeking(client.settings()->antiPeeking()); });
        client.settings()->setAntiPeeking(false);
        emit tray.antiPeekingToggled(true);
        QCOMPARE(client.settings()->antiPeeking(), true);
        client.settings()->setAntiPeeking(false);
        QCOMPARE(client.settings()->antiPeeking(), false);
    }

    void testHideStrangersQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::hideStrangersToggled, client.settings(), &AppPreferences::setHideStrangers);
        QObject::connect(client.settings(), &AppPreferences::hideStrangersChanged, &tray, [&]() { tray.setHideStrangers(client.settings()->hideStrangers()); });
        QCOMPARE(client.settings()->hideStrangers(), false);
        emit tray.hideStrangersToggled(true);
        QCOMPARE(client.settings()->hideStrangers(), true);
        client.settings()->setHideStrangers(false);
        QCOMPARE(client.settings()->hideStrangers(), false);
    }

    void testScrollAnchorsBoundedAndToggle() {
        ZaloClient client;
        client.settings()->setRememberScrollPosition(true);
        for (int i = 0; i <= ZaloClient::kMaxScrollAnchors; ++i)
            client.setScrollAnchor(QStringLiteral("c%1").arg(i), QStringLiteral("m%1").arg(i));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c0")), QString());
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QStringLiteral("m1"));
        client.setScrollAnchor(QStringLiteral("c1"), QStringLiteral("m1b"));
        client.setScrollAnchor(QStringLiteral("cx"), QStringLiteral("mx"));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QStringLiteral("m1b"));
        QCOMPARE(client.scrollAnchor(QStringLiteral("c2")), QString());
        client.settings()->setRememberScrollPosition(false);
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QString());
        client.setScrollAnchor(QStringLiteral("c1"), QStringLiteral("m1c"));
        client.settings()->setRememberScrollPosition(true);
        QCOMPARE(client.scrollAnchor(QStringLiteral("c1")), QString());
        QCOMPARE(client.scrollAnchor(QStringLiteral("cx")), QString());
    }

    void testConversationBarSettingsOrderAndStrangers() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.settings()->setHideStrangers(false);
        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("SettingsConversationTab"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.create());
        auto* tab = qobject_cast<QQuickItem*>(obj.get());
        QVERIFY(tab != nullptr);
        tab->setWidth(520);
        auto* labels = tab->findChild<QQuickItem*>(QStringLiteral("convLabelStyleRow"));
        auto* split = tab->findChild<QQuickItem*>(QStringLiteral("splitPriorityInboxToggle"));
        auto* strangers = tab->findChild<QQuickItem*>(QStringLiteral("hideStrangersToggle"));
        QVERIFY(labels && split && strangers);
        QTRY_VERIFY(labels->y() < split->y() && split->y() < strangers->y());
        QVERIFY(QMetaObject::invokeMethod(strangers, "toggled", Q_ARG(bool, true)));
        QCOMPARE(client.settings()->hideStrangers(), true);
        QTRY_COMPARE(strangers->property("checked").toBool(), true);
        QVERIFY(QMetaObject::invokeMethod(strangers, "toggled", Q_ARG(bool, false)));
        QCOMPARE(client.settings()->hideStrangers(), false);
        auto* remember = tab->findChild<QQuickItem*>(QStringLiteral("rememberScrollToggle"));
        QVERIFY(remember);
        QTRY_VERIFY(strangers->y() < remember->y());
        client.settings()->setRememberScrollPosition(true);
        QVERIFY(QMetaObject::invokeMethod(remember, "toggled", Q_ARG(bool, false)));
        QCOMPARE(client.settings()->rememberScrollPosition(), false);
        QTRY_COMPARE(remember->property("checked").toBool(), false);
        client.settings()->setRememberScrollPosition(true);
        auto* openLast = tab->findChild<QQuickItem*>(QStringLiteral("openLastChatToggle"));
        QVERIFY(openLast);
        QTRY_VERIFY(strangers->y() < openLast->y() && openLast->y() < remember->y());
        QCOMPARE(client.settings()->openLastChat(), false);
        QVERIFY(QMetaObject::invokeMethod(openLast, "toggled", Q_ARG(bool, true)));
        QCOMPARE(client.settings()->openLastChat(), true);
        QTRY_COMPARE(openLast->property("checked").toBool(), true);
        client.settings()->setOpenLastChat(false);
    }

    void testOpenLastChatAtStartup() {
        const QString owner = QStringLiteral("u-last-owner");
        const QString first = QStringLiteral("u-last-a");
        const QString second = QStringLiteral("u-last-b");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
            for (const QString& id : {first, second}) {
                ConversationItem conv;
                conv.id = id;
                conv.name = id;
                store.saveConversation(conv);
            }
        }
        {
            ZaloClient client;
            client.setLoggedInForTesting(true);
            client.setMyUidForTesting(owner);
            QVERIFY(client.openOfflineCacheForTesting(owner));
            client.selectConversation(first, first, QString());
            client.selectConversation(second, second, QString());
            client.openWelcomeScreen();
        }
        const auto startup = [&owner](ZaloClient& client) {
            client.setWindowViewing(false);
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.setLoggedInForTesting(true);
            QCoreApplication::processEvents();
        };
        {
            ZaloClient client;
            startup(client);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
            client.settings()->setOpenLastChat(true);
            client.setWindowViewing(false);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
        }
        {
            ZaloClient client;
            startup(client);
            QCOMPARE(client.currentConversationId(), QString());
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), second);
            client.openWelcomeScreen();
            client.setWindowViewing(false);
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
        }
        {
            ZaloClient client;
            startup(client);
            client.selectConversation(first, first, QString());
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), first);
        }
        {
            ZaloClient client;
            startup(client);
            client.setHiddenThreadsForTesting({first});
            client.setWindowViewing(true);
            QCOMPARE(client.currentConversationId(), QString());
            client.setHiddenThreadsForTesting({});
            client.settings()->setOpenLastChat(false);
            client.offlineStore()->clearCache();
        }
    }

    void testSidebarTypeFilterStranger() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");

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
        TestSupport::waitForUiSettled(window, 300);

        ConversationItem friendConv;
        friendConv.id = QStringLiteral("u-friend");
        friendConv.name = QStringLiteral("Friend A");
        friendConv.isGroup = false;
        ConversationItem strangerConv;
        strangerConv.id = QStringLiteral("u-stranger");
        strangerConv.name = QStringLiteral("Stranger B");
        strangerConv.isGroup = false;
        ConversationItem myDocs;
        myDocs.id = QStringLiteral("u-docs");
        myDocs.name = QStringLiteral("My Documents");
        myDocs.isGroup = false;
        client.conversationModel()->setFriendContext({QStringLiteral("u-friend")}, {}, QStringLiteral("u-me"), true);
        client.conversationModel()->setConversations({friendConv, strangerConv, myDocs});
        QCOMPARE(client.conversationModel()->rowCount(), 3);

        auto* btn = window->findChild<QQuickItem*>(QStringLiteral("typeFilterButton"));
        QVERIFY(btn != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          btn->mapToScene(QPointF(btn->width() / 2, btn->height() / 2)).toPoint());
        QTest::qWait(100);

        auto* menu = window->findChild<QObject*>(QStringLiteral("typeFilterMenu"));
        QVERIFY(menu != nullptr);
        QVERIFY(menu->property("opened").toBool());

        auto* groupRow = window->findChild<QQuickItem*>(QStringLiteral("typeFilterGroup"));
        QVERIFY(groupRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          groupRow->mapToScene(QPointF(groupRow->width() / 2, groupRow->height() / 2)).toPoint());
        QTest::qWait(100);
        QCOMPARE(client.conversationModel()->typeFilter(), QStringLiteral("group"));

        QMetaObject::invokeMethod(menu, "open");
        QTest::qWait(100);
        auto* strangerRow = window->findChild<QQuickItem*>(QStringLiteral("typeFilterStranger"));
        QVERIFY(strangerRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          strangerRow->mapToScene(QPointF(strangerRow->width() / 2, strangerRow->height() / 2)).toPoint());
        QTest::qWait(100);

        QCOMPARE(client.conversationModel()->typeFilter(), QStringLiteral("stranger"));
        QCOMPARE(client.conversationModel()->rowCount(), 1);
        QCOMPARE(client.conversationModel()->data(client.conversationModel()->index(0, 0), ConversationModel::IdRole).toString(),
                 QStringLiteral("u-stranger"));
    }

    void testGroupSidebarSenderPrefix() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setUserForTesting(QStringLiteral("u-friend"), QStringLiteral("Minh Anh"), QString());
        client.setGroupForTesting(QStringLiteral("g-team"), QStringLiteral("Project Team"), QString());

        auto* session = client.apiClient()->session();
        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70001"},
            {"cliMsgId", "70001"},
            {"uidFrom", "u-friend"},
            {"idTo", "g-team"},
            {"dName", "Minh Anh"},
            {"msgType", "webchat"},
            {"content", "Chao moi nguoi"},
            {"ts", QString::number(1700000100000LL)}
        }}, true, false);

        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                 QStringLiteral("Minh Anh: "));

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QTcpServer::newConnection, this, [&server]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [sock]() {
                    sock->readAll();
                    const QJsonObject payload{
                        {"changed_profiles", QJsonObject{
                            {"u-unknown_0", QJsonObject{{"userId", "u-unknown"}, {"displayName", "Hai Dang"}, {"avatar", ""}}}
                        }}
                    };
                    const QByteArray body = QJsonDocument(QJsonObject{{"error_code", 0}, {"data", payload}})
                                                .toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        session->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", QString::fromLatin1(QByteArray(32, 'A').toBase64())},
            {"zpw_service_map_v3", QJsonObject{{"profile", QJsonArray{baseUrl}}}}
        });

        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70002"},
            {"cliMsgId", "70002"},
            {"uidFrom", "u-unknown"},
            {"idTo", "g-team"},
            {"msgType", "webchat"},
            {"content", "Cap nhat tien do"},
            {"ts", QString::number(1700000200000LL)}
        }}, true, false);

        QVERIFY(client.isUserLookupPendingForTesting(QStringLiteral("u-unknown")));
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix, QString());

        client.resolveUnknownUsersForTesting();
        QTRY_COMPARE_WITH_TIMEOUT(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                                  QStringLiteral("Hai Dang: "), 3000);

        client.applyAliasesForTesting(QHash<QString, QString>{{QStringLiteral("u-unknown"), QStringLiteral("Anh Dang")}});
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix,
                 QStringLiteral("Anh Dang: "));

        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "70003"},
            {"cliMsgId", "70003"},
            {"uidFrom", "u-friend"},
            {"idTo", "g-team"},
            {"msgType", "chat.list.action"},
            {"content", QJsonObject{{"title", "Minh Anh joined the group"}}},
            {"ts", QString::number(1700000300000LL)}
        }}, true, false);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("g-team")).senderPrefix, QString());

        {
            ZaloOfflineStore store;
            store.bindOwner(QStringLiteral("u-prefix-backfill"));
            store.clearCache();
            store.bindOwner(QStringLiteral("u-prefix-backfill"));
            store.saveProfile({QStringLiteral("u-friend"), QStringLiteral("Minh Anh"), QString(), false, 0, true, false});
            store.saveProfile({QStringLiteral("g-backfill"), QStringLiteral("Backfill Group"), QString(), true, 5, false, false});
            ConversationItem conv;
            conv.id = QStringLiteral("g-backfill");
            conv.name = QStringLiteral("Backfill Group");
            conv.isGroup = true;
            conv.lastMessage = QStringLiteral("Tin cuoi trong nhom");
            conv.senderPrefix = QString();
            conv.lastTs = 1700000400000LL;
            store.saveConversation(conv);
            MessageItem msg;
            msg.id = QStringLiteral("70004");
            msg.senderId = QStringLiteral("u-friend");
            msg.senderName = QString();
            msg.text = QStringLiteral("Tin cuoi trong nhom");
            msg.messageType = QStringLiteral("text");
            msg.ts = 1700000400000LL;
            store.saveMessage(QStringLiteral("g-backfill"), msg, QJsonObject(), true);
        }

        ZaloClient client2;
        QVERIFY(client2.openOfflineCacheForTesting(QStringLiteral("u-prefix-backfill")));
        QCOMPARE(client2.conversationModel()->conversation(QStringLiteral("g-backfill")).senderPrefix,
                 QStringLiteral("Minh Anh: "));
        client2.offlineStore()->clearCache();
    }

    void testSidebarTagPillAndBadgesKeepTheirSize() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.settings()->setConversationLabelStyle(QStringLiteral("pill"));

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
        TestSupport::waitForUiSettled(window, 300);

        ConversationItem shortTag;
        shortTag.id = QStringLiteral("u-tag-short");
        shortTag.name = QStringLiteral("Fixture Tagged");
        shortTag.lastMessage = QString(QStringLiteral("Fixture preview ")).repeated(12);
        shortTag.timestampStr = QStringLiteral("1 gio");
        shortTag.tag = QStringLiteral("Fixture Label");
        shortTag.tagColor = QStringLiteral("#2E7D32");
        shortTag.isMuted = true;
        shortTag.isPinned = true;
        shortTag.unreadCount = 120;
        shortTag.hasUnreadMention = true;

        ConversationItem longTag;
        longTag.id = QStringLiteral("u-tag-long");
        longTag.name = QStringLiteral("Fixture Long Label");
        longTag.lastMessage = QStringLiteral("Fixture preview");
        longTag.timestampStr = QStringLiteral("2 gio");
        longTag.tag = QString(QStringLiteral("<b>Fixture</b> Label ")).repeated(6);

        client.conversationModel()->setConversations({shortTag, longTag});
        TestSupport::waitForUiSettled(window, 200);

        using Zalos::Core::Platform::ConversationRowItem;
        const auto rowOf = [window](const QString& id) {
            ConversationRowItem* found = nullptr;
            const std::function<void(QQuickItem*)> walk = [&](QQuickItem* node) {
                auto* row = qobject_cast<ConversationRowItem*>(node);
                if (row && row->isVisible() && row->property("id").toString() == id) found = row;
                for (QQuickItem* child : node->childItems()) walk(child);
            };
            walk(window->contentItem());
            return found;
        };
        ConversationRowItem* shortRow = rowOf(shortTag.id);
        ConversationRowItem* longRow = rowOf(longTag.id);
        QVERIFY(shortRow != nullptr && longRow != nullptr);

        for (const ConversationRowItem* row : {shortRow, longRow}) {
            const auto parts = row->layoutParts();
            QVERIFY(!parts.tagPill.isEmpty() && parts.labelIcon.isEmpty());
            QVERIFY(parts.tagPill.width() <= 96.0);
            QCOMPARE(parts.tagElided, parts.tagNaturalWidth + 8.0 > 96.0);
            QCOMPARE(parts.tagPill.width(), qMin(parts.tagNaturalWidth + 8.0, 96.0));
        }
        QVERIFY(!shortRow->layoutParts().tagElided);
        QVERIFY(longRow->layoutParts().tagElided);

        const auto crowded = shortRow->layoutParts();
        QCOMPARE(crowded.mentionBadge.size(), QSizeF(20.0, 20.0));
        QVERIFY(crowded.unreadBadge.width() > 20.0);
        QCOMPARE(crowded.unreadBadge.height(), 20.0);
        const QList<QRectF> inOrder{crowded.avatar, crowded.subtitle, crowded.tagPill, crowded.mutedIcon,
                                    crowded.pinnedIcon, crowded.mentionBadge, crowded.unreadBadge};
        for (qsizetype i = 0; i < inOrder.size(); ++i) {
            QVERIFY2(!inOrder.at(i).isEmpty(), qPrintable(QString::number(i)));
            QVERIFY2(i == 0 || inOrder.at(i - 1).right() <= inOrder.at(i).left(), qPrintable(QString::number(i)));
        }
        QVERIFY(crowded.unreadBadge.right() <= shortRow->width());
        QVERIFY(crowded.title.right() <= crowded.time.left());
        QVERIFY(longRow->layoutParts().mentionBadge.isEmpty());
        QVERIFY(longRow->layoutParts().unreadBadge.isEmpty());

        client.settings()->setConversationLabelStyle(QStringLiteral("icon"));
        for (const ConversationRowItem* row : {shortRow, longRow}) {
            QTRY_VERIFY(!row->layoutParts().labelIcon.isEmpty());
            QVERIFY(row->layoutParts().tagPill.isEmpty());
        }
        client.settings()->setConversationLabelStyle(QStringLiteral("pill"));

        shortTag.unreadCount = 0;
        shortTag.hasUnreadMention = false;
        longTag.unreadCount = 1;
        client.conversationModel()->setConversations({shortTag, longTag});
        QTRY_VERIFY(rowOf(longTag.id) && rowOf(longTag.id)->unreadCount() == 1);
        QTRY_COMPARE(rowOf(longTag.id)->badgeScale(), 1.0);
        QCOMPARE(rowOf(longTag.id)->layoutParts().unreadBadge.size(), QSizeF(20.0, 20.0));
        QVERIFY(rowOf(shortTag.id) != nullptr);
        QVERIFY(rowOf(shortTag.id)->layoutParts().unreadBadge.isEmpty());
        QVERIFY(rowOf(shortTag.id)->layoutParts().mentionBadge.isEmpty());
    }
};

int runChatSidebarTests(int argc, char** argv) { return runSuite<TestSystemChatSidebar>(argc, argv); }

#include "test_system_chat_sidebar.moc"
