#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/offline/search_query.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/models/message_search_model.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/network/zalo_api_client.h"
#include "core/views/sidebar_search_views.h"

namespace {

QStringList messageIdsOf(const QVector<ZaloOfflineStore::SearchHit>& hits) {
    QStringList out;
    for (const auto& hit : hits) out << hit.msgId;
    return out;
}

}

class TestSystemChatSearch : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testSearchQueryParsesOperators() {
        using Zalos::Core::Offline::parseSearchQuery;
        const auto plain = parseSearchQuery(QStringLiteral("hen gap"));
        QCOMPARE(plain.text, QStringLiteral("hen gap"));
        QVERIFY(!plain.hasFilters());

        const auto sender = parseSearchQuery(QStringLiteral("from:Lê hẹn gặp"));
        QCOMPARE(sender.sender, QStringLiteral("Lê"));
        QCOMPARE(sender.text, QStringLiteral("hẹn gặp"));

        const auto combined = parseSearchQuery(QStringLiteral("in:\"Nhóm Fixture\" from:An  after:2026-12-01 before:2026-12-31 has:LINK"));
        QCOMPARE(combined.conversation, QStringLiteral("Nhóm Fixture"));
        QCOMPARE(combined.sender, QStringLiteral("An"));
        QCOMPARE(combined.after, QDate(2026, 12, 1));
        QCOMPARE(combined.before, QDate(2026, 12, 31));
        QCOMPARE(combined.kind, QStringLiteral("link"));
        QVERIFY(combined.text.isEmpty());

        const QString literal = QStringLiteral("has:pdf from: after:2026-13-01 from:\"\" in:");
        const auto invalid = parseSearchQuery(literal);
        QVERIFY(!invalid.hasFilters());
        QCOMPARE(invalid.text, literal);

        QCOMPARE(parseSearchQuery(QStringLiteral("from:\"Nguyễn Fixture")).sender, QStringLiteral("Nguyễn Fixture"));
        QCOMPARE(parseSearchQuery(QStringLiteral("from:An from:Bình")).sender, QStringLiteral("Bình"));
        QVERIFY(parseSearchQuery(QStringLiteral("   ")).text.isEmpty());
    }

    void testSearchOperatorsFilterStoreHits() {
        using Zalos::Core::Models::ConversationItem;
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZaloOfflineStore store(dir.filePath(QStringLiteral("offline.db")));
        QVERIFY(store.isDatabaseOpen());
        ConversationItem group;
        group.id = QStringLiteral("c-op-group");
        group.name = QStringLiteral("Nhóm Fixture Bravo");
        QVERIFY(store.saveConversation(group));
        ConversationItem direct;
        direct.id = QStringLiteral("c-op-direct");
        direct.name = QStringLiteral("Fixture Charlie");
        QVERIFY(store.saveConversation(direct));

        auto at = [](int day) { return QDateTime(QDate(2026, 12, day), QTime(9, 0)).toMSecsSinceEpoch(); };
        auto msg = [](const QString& id, const QString& sender, const QString& text, const QString& type, qint64 ts) {
            MessageItem m;
            m.id = id;
            m.text = text;
            m.messageType = type;
            m.senderName = sender;
            m.ts = ts;
            return m;
        };
        QVERIFY(store.saveMessage(QStringLiteral("c-op-group"), msg(QStringLiteral("op-1"), QStringLiteral("Lê Alpha"),
                                                                    QStringLiteral("Fixture phrase đi chơi"), QStringLiteral("text"), at(1))));
        QVERIFY(store.saveMessage(QStringLiteral("c-op-group"), msg(QStringLiteral("op-2"), QStringLiteral("Bravo Beta"),
                                                                    QString(), QStringLiteral("image"), at(2))));
        QVERIFY(store.saveMessage(QStringLiteral("c-op-direct"), msg(QStringLiteral("op-3"), QStringLiteral("Lê Alpha"),
                                                                     QStringLiteral("Fixture phrase see https://fixture.example/page"),
                                                                     QStringLiteral("text"), at(3))));
        QVERIFY(store.saveMessage(QStringLiteral("c-op-group"), msg(QStringLiteral("op-5"), QStringLiteral("Lê Alpha"),
                                                                    QStringLiteral("Fixture phrase recalled"), QStringLiteral("text"), at(3))));
        QVERIFY(store.markRecalled(QStringLiteral("c-op-group"), QStringLiteral("op-5"), QStringLiteral("Tin nhắn đã được thu hồi")));
        QVERIFY(store.saveMessage(QStringLiteral("c-op-direct"), msg(QStringLiteral("op-6"), QStringLiteral("Bravo Beta"),
                                                                     QString(), QStringLiteral("file"), at(4))));

        auto check = [&store]() {
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("from:alpha"))), (QStringList{"op-3", "op-1"}));
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("from:alpha phrase"))), (QStringList{"op-3", "op-1"}));
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("from:lê phrase"))), (QStringList{"op-3", "op-1"}));
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("has:image"))), QStringList{"op-2"});
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("has:link"))), QStringList{"op-3"});
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("in:bravo"))), (QStringList{"op-2", "op-1"}));
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("in:charlie has:file"))), QStringList{"op-6"});
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("after:2026-12-02 before:2026-12-03"))), QStringList{"op-2"});
            QVERIFY(store.searchMessages(QStringLiteral("has:pdf")).isEmpty());
            QVERIFY(store.searchMessages(QStringLiteral("in:\"Không có\"")).isEmpty());
            QCOMPARE(messageIdsOf(store.searchMessages(QStringLiteral("phrase"), QStringLiteral("c-op-group"))), QStringList{"op-1"});
            QCOMPARE(store.searchMessages(QStringLiteral("has:image")).first().messageType, QStringLiteral("image"));
            QVERIFY(store.searchMessages(QStringLiteral("has:image")).first().text.isEmpty());
        };
        check();
        store.setFtsAvailableForTesting(false);
        check();
        store.setFtsAvailableForTesting(true);
    }

    void testDateFiltersKeepTheTextIndexFirst() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZaloOfflineStore store(dir.filePath(QStringLiteral("offline.db")));
        QVERIFY(store.isDatabaseOpen());
        for (int i = 0; i < 40; ++i) {
            MessageItem m;
            m.id = QStringLiteral("81%1").arg(i, 3, 10, QLatin1Char('0'));
            m.messageType = QStringLiteral("text");
            m.text = i % 10 == 0 ? QStringLiteral("Fixture needle") : QStringLiteral("Fixture filler");
            m.ts = QDateTime(QDate(2026, 12, 1 + i % 20), QTime(9, 0)).toMSecsSinceEpoch();
            QVERIFY(store.saveMessage(QStringLiteral("c-plan"), m));
        }
        const QStringList queries{QStringLiteral("needle"), QStringLiteral("needle after:2026-12-05"),
                                  QStringLiteral("needle before:2026-12-15"),
                                  QStringLiteral("needle after:2026-12-05 before:2026-12-15")};
        const QList<int> expected{4, 2, 4, 2};
        const auto check = [&]() {
            for (int i = 0; i < queries.size(); ++i) {
                const QStringList plan = store.searchPlanForTesting(queries.at(i), QStringLiteral("c-plan"));
                QVERIFY2(!plan.isEmpty(), qPrintable(queries.at(i)));
                QVERIFY2(plan.first().contains(QStringLiteral("VIRTUAL TABLE")), qPrintable(queries.at(i) + ": " + plan.join(" / ")));
                QCOMPARE(int(store.searchMessages(queries.at(i), QStringLiteral("c-plan")).size()), expected.at(i));
            }
        };
        check();
        Db::Query analyze(store.databaseForTesting());
        QVERIFY(analyze.exec(QStringLiteral("ANALYZE;")));
        analyze.finish();
        check();
    }

    void testConversationSearchFeature() {
        ConversationModel model;
        model.addConversation({
            .id = "ht-1", .name = "Hỗ trợ khách hàng", .lastMessage = "Xin chào", .timestampStr = "10:00",
            .isOnline = true
        });
        model.addConversation({
            .id = "ht-2", .name = "Nhóm bạn thân", .lastMessage = "Đi ăn nhé", .timestampStr = "11:00",
            .isOnline = true
        });
        QVERIFY(model.rowCount() > 0);

        model.setSearchFilter("Hỗ trợ");
        QVERIFY(model.rowCount() >= 1);

        model.setSearchFilter("hỗ trợ");
        QVERIFY(model.rowCount() >= 1);

        model.setSearchFilter("nonexistent_contact_xyz_123");
        QCOMPARE(model.rowCount(), 0);

        model.setSearchFilter("");
        QCOMPARE(model.rowCount(), 2);

        model.addConversation({
            .id = "g-cl", .name = "Fixture Nhóm Cầu Lông Đầm", .lastMessage = "Mai đánh cầu nhé", .timestampStr = "12:00",
            .isOnline = true
        });
        auto has = [&model](const QString& id) {
            for (int r = 0; r < model.rowCount(); ++r)
                if (model.data(model.index(r), ConversationModel::IdRole).toString() == id) return true;
            return false;
        };
        for (const char* q : {"cau long", "cầu lông", "CAU LONG", "long cau", "dam", "Đầm", "danh cau"}) {
            model.setSearchFilter(QString::fromUtf8(q));
            QVERIFY2(has("g-cl"), q);
        }
        model.addConversation({
            .id = "u-noname", .timestampStr = "12:30"
        });
        for (const char* q : {"nguoi dung zalo", "Người dùng", "zalo user"}) {
            model.setSearchFilter(QString::fromUtf8(q));
            QVERIFY2(has("u-noname"), q);
        }
        model.setSearchFilter("");
        model.setCategoryFilter("unread");
        model.setSearchFilter("cau long");
        QVERIFY(has("g-cl"));
        model.setSearchFilter("");
        QVERIFY(!has("g-cl"));
        model.setCategoryFilter("");
        model.setArchivedThreads({"g-cl"});
        model.setHiddenThreads({"ht-2"});
        model.setSearchFilter("");
        QVERIFY(!has("g-cl"));
        QVERIFY(!has("ht-2"));
        model.setSearchFilter("cau long");
        QVERIFY(has("g-cl"));
        model.setSearchFilter("ban than");
        QVERIFY(has("ht-2"));
        QVERIFY(model.data(model.index(0, 0), ConversationModel::IsHiddenRole).toBool());
        model.setSearchFilter("di an");
        QVERIFY(!has("ht-2"));
        model.setSearchFilter("ban than");
        model.setHiddenPinReveal(true);
        QVERIFY(!has("ht-2"));
        model.setHiddenPinReveal(false);
        model.setSearchFilter("");
        model.setArchivedThreads({});
        model.setHiddenThreads({});
    }

    void testGlobalSearchGroupsAndMessages() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-search-owner");
            owner.clearCache();
            owner.bindOwner("u-search-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-search-owner");
        const qint64 base = 1700000000000LL;
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "7701"}, {"cliMsgId", "7701"}, {"uidFrom", "u-search-a"}, {"idTo", "u-me"},
                        {"msgType", "webchat"}, {"content", QString::fromUtf8("Tối nay đi đánh cầu lông không?")},
                        {"ts", QString::number(base)}},
            QJsonObject{{"msgId", "7702"}, {"cliMsgId", "7702"}, {"uidFrom", "u-search-b"}, {"idTo", "u-me"},
                        {"msgType", "webchat"}, {"content", QString::fromUtf8("Bí mật trong chat đã ẩn: cầu lông")},
                        {"ts", QString::number(base + 1)}}}, false, true);
        client.applyGroupInfoForTesting(QJsonObject{{"g-search", QJsonObject{
            {"name", QString::fromUtf8("Fixture Nhóm Cầu Lông")}, {"totalMember", 9}}}});
        QVERIFY(!client.conversationModel()->contains("g-search"));

        auto* people = client.peopleSearch();
        people->setQuery("cau long");
        people->runNow();
        QCOMPARE(people->count(), 1);
        QCOMPARE(people->data(people->index(0), MessageSearchModel::ConvIdRole).toString(), QString("g-search"));
        QVERIFY(people->data(people->index(0), MessageSearchModel::IsGroupRole).toBool());

        auto* msgs = client.messageSearch();
        for (const char* q : {"cau long", "cầu lông", "CAU LONG", "danh cau"}) {
            msgs->setQuery(QString::fromUtf8(q));
            msgs->runNow();
            QVERIFY2(msgs->count() >= 1, q);
        }
        client.setHiddenThreadsForTesting({"u-search-b"});
        msgs->setQuery("cau long");
        msgs->runNow();
        QCOMPARE(msgs->count(), 1);
        QCOMPARE(msgs->data(msgs->index(0), MessageSearchModel::ConvIdRole).toString(), QString("u-search-a"));

        client.offlineStore()->setFtsAvailableForTesting(false);
        QCOMPARE(client.offlineStore()->searchMessages(QString::fromUtf8("đánh cầu")).size(), 1);
        QCOMPARE(client.offlineStore()->searchMessages("cau long", "u-search-a").size(), 1);
        client.offlineStore()->setFtsAvailableForTesting(true);

        client.openSearchResult("g-search", QString::fromUtf8("Fixture Nhóm Cầu Lông"), "", true);
        QVERIFY(client.conversationModel()->contains("g-search"));
        QCOMPARE(client.currentConversationId(), QString("g-search"));
    }

    void testSidebarSearchControllerPicksTabAndOpensFirstPerson() {
        using Zalos::Core::Views::SidebarSearchController;
        ZaloClient client;
        client.openOfflineCacheForTesting("u-side-search");
        client.applyGroupInfoForTesting(QJsonObject{{"g-side", QJsonObject{
            {"name", "Fixture Sidebar Group"}, {"totalMember", 4}}}});
        SidebarSearchController search;
        search.setClient(&client);
        QSignalSpy cleared(&search, &SidebarSearchController::clearRequested);

        search.setInput(QStringLiteral("fixture sidear"), QStringLiteral("b"), 12);
        QVERIFY(!search.searching());
        QTRY_COMPARE(search.query(), QStringLiteral("fixture sidebar"));
        QVERIFY(search.searching());
        QVERIFY(!search.lookupEligible());
        QTRY_COMPARE(search.peopleCount(), 1);
        QTRY_COMPARE(search.tab(), QStringLiteral("people"));
        QCOMPARE(search.tabHits(), 1);

        search.selectTab(QStringLiteral("messages"));
        search.setListCount(2);
        QTest::qWait(20);
        QCOMPARE(search.tab(), QStringLiteral("messages"));
        QCOMPARE(search.chatCount(), 2);

        search.selectTab(QStringLiteral("people"));
        search.openFirstPersonHit();
        QCOMPARE(cleared.count(), 1);
        QCOMPARE(client.currentConversationId(), QString("g-side"));

        search.setInput(QString(), QString(), 0);
        QVERIFY(!search.searching());
        QCOMPARE(search.peopleCount(), 0);
        QTRY_COMPARE(search.tab(), QStringLiteral("chats"));
    }

    void testSearchFieldsClearButton() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        TestSupport::waitForUiSettled(window, 300);

        std::function<QQuickItem*(QQuickItem*, const QString&)> findVisible = [&](QQuickItem* node, const QString& name) -> QQuickItem* {
            if (!node) return nullptr;
            if (node->objectName() == name && node->isVisible()) return node;
            for (QQuickItem* child : node->childItems()) {
                if (QQuickItem* hit = findVisible(child, name)) return hit;
            }
            return nullptr;
        };

        client.viewProfile(QStringLiteral("u-fixture-friend"));
        TestSupport::waitForUiSettled(window, 300);
        QQuickItem* addButton = findVisible(window->contentItem(), QStringLiteral("profileAddToGroups"));
        QVERIFY(addButton != nullptr);
        QVERIFY(QMetaObject::invokeMethod(addButton, "clicked"));
        TestSupport::waitForUiSettled(window, 300);

        QQuickItem* search = findVisible(window->contentItem(), QStringLiteral("groupPickerSearch"));
        QVERIFY(search != nullptr);
        QVERIFY(!findVisible(window->contentItem(), QStringLiteral("groupPickerSearchClear")));
        search->setProperty("text", QStringLiteral("Fixture Group"));
        QTest::qWait(50);
        QQuickItem* clear = findVisible(window->contentItem(), QStringLiteral("groupPickerSearchClear"));
        QVERIFY(clear != nullptr);
        QVERIFY(QMetaObject::invokeMethod(clear, "clicked"));
        QTest::qWait(50);
        QCOMPARE(search->property("text").toString(), QString());

        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 300);

        client.viewProfile(QStringLiteral("u-fixture-stranger"));
        TestSupport::waitForUiSettled(window, 300);
        QQuickItem* addFriendBtn = findVisible(window->contentItem(), QStringLiteral("profileAddFriend"));
        QQuickItem* chatBtn = findVisible(window->contentItem(), QStringLiteral("profileChatButton"));
        QQuickItem* shareBtn = findVisible(window->contentItem(), QStringLiteral("profileShareContact"));
        QQuickItem* groupBtn = findVisible(window->contentItem(), QStringLiteral("profileAddToGroups"));
        QQuickItem* reportBtn = findVisible(window->contentItem(), QStringLiteral("profileReportAbuse"));
        QQuickItem* blockBtn = findVisible(window->contentItem(), QStringLiteral("profileBlockUser"));
        QVERIFY(addFriendBtn && chatBtn && shareBtn && groupBtn && reportBtn && blockBtn);
        const qreal chatY = chatBtn->mapToScene(QPointF(0, 0)).y();
        QVERIFY(qAbs(addFriendBtn->mapToScene(QPointF(0, 0)).y() - chatY) <= 1.0);
        QVERIFY(qAbs(shareBtn->mapToScene(QPointF(0, 0)).y() - chatY) <= 1.0);
        QVERIFY(qAbs(groupBtn->mapToScene(QPointF(0, 0)).y() - chatY) <= 1.0);
        QVERIFY(qAbs(reportBtn->mapToScene(QPointF(0, 0)).y() - blockBtn->mapToScene(QPointF(0, 0)).y()) <= 1.0);
        const int savedMode = themeMgr.themeMode();
        for (const int mode : {0, 1}) {
            themeMgr.setThemeMode(mode);
            QTest::qWait(150);
            window->grabWindow().save(mode == 0 ? QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_stranger_light.png")
                                                : QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_stranger_dark.png"));
        }
        client.viewProfile(QStringLiteral("u-fixture-friend"));
        themeMgr.setThemeMode(1);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_profile_friend_dark.png"));
        themeMgr.setThemeMode(savedMode);
        client.ui()->setShowUserProfileModal(false);
        TestSupport::waitForUiSettled(window, 250);

        QQuickItem* sidebarSearch = findVisible(window->contentItem(), QStringLiteral("sidebarSearchInput"));
        QVERIFY(sidebarSearch != nullptr);
        QVERIFY(!findVisible(window->contentItem(), QStringLiteral("sidebarSearchClear")));
        sidebarSearch->forceActiveFocus();
        sidebarSearch->setProperty("text", QStringLiteral("Fixture"));
        QTest::qWait(50);
        QQuickItem* sidebarClear = findVisible(window->contentItem(), QStringLiteral("sidebarSearchClear"));
        QVERIFY(sidebarClear != nullptr);
        QVERIFY(QMetaObject::invokeMethod(sidebarClear, "clicked"));
        QTest::qWait(50);
        QCOMPARE(sidebarSearch->property("text").toString(), QString());
        QVERIFY(!sidebarSearch->hasActiveFocus());
        QVERIFY(!findVisible(window->contentItem(), QStringLiteral("sidebarSearchClear")));
    }
};

int runChatSearchTests(int argc, char** argv) { return runSuite<TestSystemChatSearch>(argc, argv); }

#include "test_system_chat_search.moc"
