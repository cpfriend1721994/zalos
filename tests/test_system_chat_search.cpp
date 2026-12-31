#include "test_system_chat_support.h"
#include "core/platform/system_tray.h"
#include "core/offline/search_query.h"
#include "core/platform/avatar_image_provider.h"
#include "core/platform/icon_image_provider.h"
#include "core/models/message_search_model.h"
#include "core/models/recent_search_model.h"
#include "core/network/hidden_chats.h"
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

QStringList recentNames(const ZaloClient& client) {
    QStringList names;
    const auto* recent = client.recentSearches();
    for (int row = 0; row < recent->count(); ++row) names << recent->row(row).convName;
    return names;
}

QString savedRecent(const ZaloClient& client) {
    return client.offlineStore()->metaValue(ZaloOfflineStore::kRecentSearchesKey);
}

void addRecentPeople(ZaloClient& client) {
    for (int i = 0; i < 7; ++i)
        client.setUserForTesting(QStringLiteral("u-recent-%1").arg(i), QStringLiteral("Fixture Person %1").arg(i), QString());
    client.setGroupForTesting(QStringLiteral("g-recent"), QStringLiteral("Fixture Team"), QString());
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
            m.setMessageType(type);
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
            m.setMessageType(MessageType::Text);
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

    void testRecentSearchesOrderAndSecrets() {
        const QString owner = QStringLiteral("u-recent-owner");
        const QString person = QStringLiteral("u-recent-2");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
        }
        {
            ZaloClient client;
            client.openOfflineCacheForTesting(owner);
            addRecentPeople(client);
            auto* recent = client.recentSearches();
            QCOMPARE(recent->count(), 0);
            for (int i = 0; i < 6; ++i) recent->addChat(QStringLiteral("u-recent-%1").arg(i));
            QCOMPARE(recentNames(client), (QStringList{"Fixture Person 5", "Fixture Person 4", "Fixture Person 3",
                                                       "Fixture Person 2", "Fixture Person 1"}));
            recent->addChat(person);
            QCOMPARE(recent->count(), 5);
            QCOMPARE(recentNames(client).constFirst(), QStringLiteral("Fixture Person 2"));

            recent->addKeyword(QStringLiteral(" lunch  plan "), QStringLiteral("u-recent-1"));
            QCOMPARE(recentNames(client).constFirst(), QStringLiteral("lunch plan"));
            QCOMPARE(recent->row(0).avatarIcon, QStringLiteral("search"));
            recent->addKeyword(QStringLiteral("LUNCH plan"), QStringLiteral("g-recent"));
            QCOMPARE(recent->count(), 6);
            QCOMPARE(recentNames(client).constFirst(), QStringLiteral("LUNCH plan"));
            recent->addKeyword(QStringLiteral("4821"), QStringLiteral("u-recent-1"));
            QCOMPARE(recent->count(), 6);

            client.setUserForTesting(person, QStringLiteral("Fixture Renamed"), QString());
            recent->setWatched(&client, true);
            QVERIFY(recentNames(client).contains(QStringLiteral("Fixture Renamed")));
            QVERIFY(!recentNames(client).contains(QStringLiteral("Fixture Person 2")));

            client.setHiddenThreadsForTesting({person, QStringLiteral("g-recent")});
            QCOMPARE(recentNames(client), (QStringList{"Fixture Person 5", "Fixture Person 4", "Fixture Person 3", "Fixture Person 1"}));
            recent->addChat(person);
            recent->addKeyword(QStringLiteral("renamed"), QStringLiteral("u-recent-1"));
            QCOMPARE(recent->count(), 4);
            client.setHiddenThreadsForTesting({});
            recent->addKeyword(QStringLiteral("renamed"), QStringLiteral("u-recent-1"));
            client.setHiddenThreadsForTesting({person, QStringLiteral("g-recent")});
            client.setUserForTesting(person, QStringLiteral("Fixture Again"), QString());
            client.setHiddenThreadsForTesting({person});
            QVERIFY(!recentNames(client).contains(QStringLiteral("renamed")));
            client.setHiddenThreadsForTesting({});
            QCOMPARE(recentNames(client).constFirst(), QStringLiteral("renamed"));
            recent->removeRow(0);
            client.setHiddenThreadsForTesting({person, QStringLiteral("g-recent")});
            QCOMPARE(recent->count(), 4);
            QVERIFY(!savedRecent(client).contains(QStringLiteral("renamed"), Qt::CaseInsensitive));
            QVERIFY(!savedRecent(client).contains(QStringLiteral("4821")));
            QVERIFY(!savedRecent(client).contains(QStringLiteral("Fixture")));
        }
        {
            ZaloClient client;
            client.openOfflineCacheForTesting(owner);
            addRecentPeople(client);
            auto* recent = client.recentSearches();
            recent->setWatched(&client, true);
            QCOMPARE(recentNames(client), (QStringList{"Fixture Person 5", "Fixture Person 4", "Fixture Person 3", "Fixture Person 1"}));
            client.setHiddenThreadsForTesting({});
            QCOMPARE(recentNames(client), (QStringList{"LUNCH plan", "Fixture Person 2", "Fixture Person 5",
                                                       "Fixture Person 4", "Fixture Person 3", "Fixture Person 1"}));

            QTemporaryDir dir;
            const QString copy = dir.filePath(QStringLiteral("copy.db"));
            QVERIFY(ZaloOfflineStore::snapshotAt(client.offlineStore()->databasePath(), copy, owner));
            QVERIFY(!savedRecent(client).isEmpty());
            QVERIFY(ZaloOfflineStore(copy).metaValue(ZaloOfflineStore::kRecentSearchesKey).isEmpty());

            recent->removeRow(1);
            QVERIFY(!recentNames(client).contains(QStringLiteral("Fixture Person 2")));
            client.setHiddenThreadsForTesting({QStringLiteral("u-recent-5")});
            client.hiddenChats()->applyRemoteReset();
            QVERIFY(!recentNames(client).contains(QStringLiteral("Fixture Person 5")));
            recent->clearAll();
            QCOMPARE(recent->count(), 0);
            recent->addChat(person);
            QCOMPARE(recent->count(), 1);
            client.logout(false);
            QCOMPARE(recent->count(), 0);
            QVERIFY(savedRecent(client).isEmpty());
        }
    }

    void testRecentSearchesStayWithTheirAccount() {
        {
            ZaloOfflineStore store;
            store.bindOwner(QStringLiteral("u-recent-a"));
        }
        {
            ZaloClient client;
            client.openOfflineCacheForTesting(QStringLiteral("u-recent-a"));
            addRecentPeople(client);
            client.recentSearches()->addChat(QStringLiteral("u-recent-1"));
            QCOMPARE(client.recentSearches()->count(), 1);
        }
        {
            ZaloOfflineStore store;
            store.bindOwner(QStringLiteral("u-recent-b"));
        }
        ZaloClient client;
        client.openOfflineCacheForTesting(QStringLiteral("u-recent-b"));
        addRecentPeople(client);
        client.recentSearches()->setWatched(&client, true);
        QCOMPARE(client.recentSearches()->count(), 0);
    }

    void testSidebarSearchRecordsOnlyWhatWasOpened() {
        using Zalos::Core::Network::HiddenChats;
        using Zalos::Core::Views::SidebarSearchController;
        const QString hidden = QStringLiteral("u-recent-3");
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        addRecentPeople(client);
        SidebarSearchController search;
        search.setClient(&client);
        QSignalSpy cleared(&search, &SidebarSearchController::clearRequested);
        QSignalSpy typed(&search, &SidebarSearchController::inputRequested);
        const auto type = [&search](const QString& text) { search.setInput(text, QString(), int(text.size())); };

        search.setEngaged(true);
        QVERIFY(!search.recentShown());
        search.noteOpened(QStringLiteral("u-recent-1"));
        QCOMPARE(client.recentSearches()->count(), 0);

        type(QStringLiteral("person"));
        QTRY_VERIFY(search.searching());
        QCOMPARE(client.recentSearches()->count(), 0);
        search.openPerson(QStringLiteral("u-recent-1"), QStringLiteral("Fixture Person 1"), QString(), false);
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-recent-1"));
        QCOMPARE(cleared.count(), 1);
        search.openMessage(QStringLiteral("u-recent-1"), QStringLiteral("9001"));
        QCOMPARE(recentNames(client), (QStringList{"person", "Fixture Person 1"}));
        QVERIFY(!search.recentShown());
        type(QString());
        QVERIFY(search.recentShown());

        client.setHiddenPinHashForTesting(HiddenChats::pinDigest(QStringLiteral("4821")));
        client.setHiddenThreadsForTesting({hidden});
        type(QStringLiteral("4821"));
        QTRY_COMPARE(client.hiddenSearch()->count(), 1);
        client.openHiddenConversation(hidden);
        search.noteOpened(hidden);
        search.openMessage(QStringLiteral("u-recent-1"), QStringLiteral("9001"));
        type(QStringLiteral("person 3"));
        QTRY_COMPARE(search.query(), QStringLiteral("person 3"));
        search.openMessage(QStringLiteral("u-recent-1"), QStringLiteral("9001"));
        type(QString());
        QCOMPARE(recentNames(client), (QStringList{"Fixture Person 1"}));

        client.setHiddenThreadsForTesting({});
        QCOMPARE(recentNames(client), (QStringList{"person", "Fixture Person 1"}));
        search.openRecent(0);
        QCOMPARE(typed.count(), 1);
        QCOMPARE(typed.constFirst().constFirst().toString(), QStringLiteral("person"));
        cleared.clear();
        search.openRecent(1);
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-recent-1"));
        QCOMPARE(cleared.count(), 1);
        search.openRecent(7);
        search.removeRecent(7);
        QCOMPARE(client.recentSearches()->count(), 2);
        search.clearRecent();
        QVERIFY(!search.recentShown());
        QCOMPARE(cleared.count(), 2);
    }

    void testRecentSearchPanelKeyboardAndButtons() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("[Bb]inding loop|TypeError|ReferenceError")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        addRecentPeople(client);
        QQmlApplicationEngine engine;
        auto* window = openMainWindow(engine, QSize(1280, 800));
        QVERIFY(window != nullptr);
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        TestSupport::waitForUiSettled(window, 300);
        const auto visible = [window](const char* name) { return findVisible(window->contentItem(), QLatin1String(name)); };
        const auto pressFirst = [window](const char* name) {
            auto* button = findVisible(window->contentItem(), QLatin1String(name));
            return button && QMetaObject::invokeMethod(button, "clicked");
        };
        const auto clickFirst = [window](const char* name) {
            auto* target = findVisible(window->contentItem(), QLatin1String(name));
            if (!target) return false;
            const QPoint at = target->mapToScene(QPointF(target->width() / 2.0, target->height() / 2.0)).toPoint();
            QTest::mouseMove(window, at);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, at);
            return true;
        };

        QQuickItem* field = visible("sidebarSearchInput");
        QVERIFY(field != nullptr);
        QVERIFY(visible("conversationsEmptyState") != nullptr);
        field->forceActiveFocus();
        QTRY_VERIFY(field->hasActiveFocus());
        TestSupport::waitForUiSettled(window, 200);
        QVERIFY(visible("recentSearchList") == nullptr);
        QVERIFY(visible("sidebarSearchClear") == nullptr);
        QVERIFY(visible("conversationsEmptyState") != nullptr);

        auto* recent = client.recentSearches();
        recent->addChat(QStringLiteral("g-recent"));
        recent->addChat(QStringLiteral("u-recent-1"));
        recent->addChat(QStringLiteral("u-recent-2"));
        recent->addKeyword(QStringLiteral("lunch"), QStringLiteral("u-recent-1"));
        QTRY_VERIFY(visible("recentSearchList") != nullptr);
        QVERIFY(visible("conversationsEmptyState") == nullptr);
        QVERIFY(visible("sidebarSearchClear") != nullptr);
        const int savedMode = themeMgr.themeMode();
        for (const int mode : {0, 1}) {
            themeMgr.setThemeMode(mode);
            TestSupport::waitForUiSettled(window, 300);
            window->grabWindow().save(mode == 0 ? QStringLiteral(ZALOS_BUILD_DIR "/ui_recent_search_light.png")
                                                : QStringLiteral(ZALOS_BUILD_DIR "/ui_recent_search_dark.png"));
        }
        themeMgr.setThemeMode(savedMode);

        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(visible("recentSearchList") && visible("recentSearchList")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Delete);
        QCOMPARE(recentNames(client), (QStringList{"Fixture Person 2", "Fixture Person 1", "Fixture Team"}));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(field->hasActiveFocus());
        QVERIFY(visible("recentSearchList") != nullptr);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(visible("recentSearchList") == nullptr);
        QVERIFY(!field->hasActiveFocus());

        field->forceActiveFocus();
        QTRY_VERIFY(visible("recentSearchList") != nullptr);
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(visible("recentSearchList") && visible("recentSearchList")->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(client.currentConversationId(), QStringLiteral("u-recent-1"));
        QTRY_VERIFY(visible("recentSearchList") == nullptr);
        QCOMPARE(recentNames(client).constFirst(), QStringLiteral("Fixture Person 1"));

        field->forceActiveFocus();
        QTRY_VERIFY(visible("recentSearchList") != nullptr);
        QVERIFY(pressFirst("sidebarSearchClear"));
        QTRY_VERIFY(visible("recentSearchList") == nullptr);
        field->forceActiveFocus();
        QTRY_VERIFY(visible("recentSearchRemove") != nullptr);
        QVERIFY(clickFirst("recentSearchRemove"));
        QTRY_COMPARE(recent->count(), 2);
        QVERIFY(visible("recentSearchList") != nullptr);
        QVERIFY(pressFirst("recentSearchClearAll"));
        QTRY_VERIFY(visible("recentSearchList") == nullptr);
        QCOMPARE(recent->count(), 0);

        recent->addKeyword(QStringLiteral("lunch"), QStringLiteral("u-recent-1"));
        field->forceActiveFocus();
        QTRY_VERIFY(visible("recentSearchRow") != nullptr);
        QVERIFY(clickFirst("recentSearchRow"));
        QTRY_COMPARE(client.conversationModel()->searchQuery(), QStringLiteral("lunch"));
        QCOMPARE(field->property("text").toString(), QStringLiteral("lunch"));
        QVERIFY(field->hasActiveFocus());
        QTRY_VERIFY(visible("recentSearchList") == nullptr);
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
