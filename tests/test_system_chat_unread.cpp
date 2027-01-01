#include "test_system_chat_support.h"
#include "core/platform/avatar_image_provider.h"
#include "core/views/chat_composer_views.h"
#include "core/platform/desktop_notifications.h"
#include "core/platform/icon_image_provider.h"
#include "core/platform/theme_manager.h"
#include "core/views/chat_controller_views.h"
#include "core/network/label_manager.h"
#include "core/network/conversation_actions.h"
#include "test_support_loopback.h"
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextList>
#include <QGuiApplication>
#include <QScopeGuard>
#include <QWindow>
#include "core/platform/app_lock.h"
#include "core/network/reaction_board.h"
#include "core/network/read_state.h"
#include "core/network/held_notices.h"
#include "core/network/zalo_session.h"
#include "core/models/rich_composer.h"
#include "core/network/zalo_api_client.h"

static QJsonObject incomingWebchat(const char* id, const char* from, int countUnread) {
    QJsonObject m{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"},
                  {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                  {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
    if (countUnread > 0) m.insert(QStringLiteral("paramsExt"), QJsonObject{{"countUnread", countUnread}});
    return m;
}

static QJsonObject ownWebchat(const char* id, const char* to) {
    return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-me"}, {"idTo", to},
                       {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                       {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
}

class TestSystemChatUnread : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testQuietMessageTypesSkipUnreadAndNotifications() {
        ZaloClient client;
        client.setMyUidForTesting("u-quiet-me");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        int n = 0;
        auto msg = [&n, now](const QString& from, const QString& type, const QJsonValue& content) {
            const QString id = QString::number(9900 + ++n);
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-quiet-me"},
                               {"msgType", type}, {"content", content}, {"ts", QString::number(now - 1000 + n)}};
        };
        const QJsonObject web{{"title", "Fixture notice"}, {"href", ""}, {"params", "{}"}};
        const QJsonArray cards{QJsonObject{{"title", "Fixture card"}, {"href", "https://example.com/a"}}};
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            msg("u-quiet-oa", "chat.webcontent", web), msg("u-quiet-oa", "chat.list.action", cards),
            msg("u-quiet-oa", "chat.livelocation", QJsonObject{}), msg("u-quiet-oa", "chat.video.live.msg", QJsonObject{})},
            false, false);
        auto* model = client.conversationModel();
        QCOMPARE(model->totalUnreadCount(), 0);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-quiet-oa"), 0);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("u-quiet-peer", "webchat", "fixture hello")},
                                                            false, false);
        QCOMPARE(model->totalUnreadCount(), 1);
        QCOMPARE(client.notificationsForTesting()->shownForTesting("thread:u-quiet-peer"), 1);
    }

    void testGroupSeenSurvivesRestart() {
        const QString owner = QStringLiteral("u-seen-owner");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
            store.bindOwner(owner);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.applyGroupInfoForTesting(QJsonObject{{"g-seen", QJsonObject{{"name", "Fixture Seen Group"}, {"totalMember", 3}}}});
            Zalos::Core::Models::ConversationItem conv;
            conv.id = "g-seen";
            conv.name = "Fixture Seen Group";
            conv.isGroup = true;
            QVERIFY(client.offlineStore()->saveConversation(conv));
            emit client.apiClient()->session()->messagesReceived(QJsonArray{QJsonObject{
                {"msgId", "9961"}, {"cliMsgId", "9961"}, {"uidFrom", owner}, {"idTo", "g-seen"},
                {"msgType", "webchat"}, {"content", "fixture group seen"},
                {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, true, false);
            QVERIFY(client.offlineStore()->recordGroupSeen("9961", "u-seen-a"));
            QVERIFY(client.offlineStore()->recordGroupSeen("9961", "u-seen-b"));
            QVERIFY(client.offlineStore()->recordGroupSeen("9961", "u-seen-a"));
            Zalos::Core::Models::MessageItem resaved;
            resaved.id = "9961";
            resaved.senderId = owner;
            resaved.isMine = true;
            resaved.setMessageType(u"webchat");
            resaved.text = "fixture group seen";
            resaved.ts = QDateTime::currentMSecsSinceEpoch();
            QVERIFY(client.offlineStore()->saveMessage("g-seen", resaved,
                QJsonObject{{"msgId", "9961"}, {"msgType", "webchat"}, {"content", "fixture group seen"}}, true));
        }

        ZaloClient restarted;
        restarted.setMyUidForTesting(owner);
        QVERIFY(restarted.openOfflineCacheForTesting(owner));
        selectConversationSettled(restarted, "g-seen", "Fixture Seen Group", "");
        auto* m = restarted.messageModel();
        QCOMPARE(m->rowCount(), 1);
        const QStringList seen = m->data(m->index(0), MessageModel::SeenUidsRole).toStringList();
        QCOMPARE(seen.size(), 2);
        QVERIFY(seen.contains("u-seen-a"));
        QVERIFY(seen.contains("u-seen-b"));
        QCOMPARE(m->data(m->index(0), MessageModel::StatusRole).toString(), QString("seen"));
    }

    void testUnreadCountAggregation() {
        ConversationModel model;
        int initialUnread = model.totalUnreadCount();
        QVERIFY(initialUnread >= 0);

        model.clearUnread("conv-1");
        int afterClear = model.totalUnreadCount();
        QVERIFY(afterClear <= initialUnread);

        QSignalSpy unreadSpy(&model, &ConversationModel::unreadCountChanged);
        model.clearUnread("conv-2");
        QVERIFY(unreadSpy.isValid());
    }

    void testColdStartUnreadHintsAndOwnReplies() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QString owner = QStringLiteral("u-cold-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.openOfflineCacheForTesting(owner);
        ZS* session = client.apiClient()->session();
        auto unread = [&client](const char* id) {
            return client.conversationModel()->conversation(QString::fromLatin1(id)).unreadCount;
        };

        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("4101", "u-cold-a", 3)}}});
        QTRY_COMPARE(unread("u-cold-a"), 3);

        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-cold-b"}, {"lastMsgId", "4201"}}});
        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("4201", "u-cold-b", 3)}}});
        QTRY_COMPARE(unread("u-cold-b"), 0);

        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("4301", "u-cold-c", 0),
                                                                        incomingWebchat("4302", "u-cold-c", 0)}}});
        QTRY_COMPARE(unread("u-cold-c"), 0);
        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-cold-c"}, {"lastMsgId", "4300"}}});
        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("4303", "u-cold-c", 0)}}});
        QTRY_COMPARE(unread("u-cold-c"), 3);

        emit session->messagesReceived(QJsonArray{incomingWebchat("4401", "u-cold-d", 0), incomingWebchat("4402", "u-cold-d", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 2);
        emit session->messagesReceived(QJsonArray{ownWebchat("4403", "u-cold-d")}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 0);
        QCOMPARE(client.readState()->pointOf("u-cold-d"), 4403ULL);
        emit session->messagesReceived(QJsonArray{incomingWebchat("4402", "u-cold-d", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 0);

        emit session->messagesReceived(QJsonArray{incomingWebchat("4601", "u-cold-e", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-e"), 1);
        emit session->messagesReceived(QJsonArray{ownWebchat("4600", "u-cold-e")}, false, false);
        QTRY_COMPARE(unread("u-cold-e"), 1);
        QCOMPARE(client.readState()->pointOf("u-cold-e"), 4600ULL);
    }

    void testMarkAllReadAdvancesReadPointOfUnloadedThreads() {
        const QString owner = QStringLiteral("u-markall-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("6101", "u-markall-a", 2),
                                                                            incomingWebchat("6102", "u-markall-a", 2)}}});
            QTRY_COMPARE(client.conversationModel()->conversation("u-markall-a").unreadCount, 2);
        }
        ZaloClient restarted;
        restarted.setMyUidForTesting(QStringLiteral("u-me"));
        QVERIFY(restarted.openOfflineCacheForTesting(owner));
        QTRY_COMPARE(restarted.conversationModel()->conversation("u-markall-a").unreadCount, 2);
        QCOMPARE(restarted.conversationActions()->markAllConversationsRead(), 1);
        QTRY_COMPARE(restarted.readState()->pointOf("u-markall-a"), 6102ULL);
    }

    void testMarkReadSendsSeenReceiptsForUnloadedThreads() {
        const QString owner = QStringLiteral("u-me");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("6201", "u-seenread-a", 2),
                                                                            incomingWebchat("6202", "u-seenread-a", 2),
                                                                            incomingWebchat("6301", "u-seenread-b", 1)}}});
            QTRY_COMPARE(client.conversationModel()->conversation("u-seenread-a").unreadCount, 2);
            QTRY_COMPARE(client.conversationModel()->conversation("u-seenread-b").unreadCount, 1);
        }
        QHash<QString, QStringList> receipts;
        QList<int> commandFlags;
        int requests = 0;
        ZaloClient restarted;
        restarted.setMyUidForTesting(owner);
        QVERIFY(restarted.openOfflineCacheForTesting(owner));
        restarted.setLoggedInForTesting(true);
        restarted.apiClient()->session()->setApiPostObserverForTesting(
            [&receipts, &commandFlags, &requests](const QString& path, const QJsonObject& params) {
                if (path != QLatin1String("/api/message/seenv2")) return;
                ++requests;
                const QJsonObject infos = QJsonDocument::fromJson(params.value("msgInfos").toString().toUtf8()).object();
                QStringList& ids = receipts[infos.value("senderId").toString()];
                for (const QJsonValue& v : infos.value("data").toArray()) {
                    ids.append(v.toObject().value("gmi").toString());
                    commandFlags.append(v.toObject().value("cmd").toInt());
                }
            });
        QTRY_COMPARE(restarted.conversationModel()->conversation("u-seenread-a").unreadCount, 2);
        QCOMPARE(restarted.conversationActions()->markAllConversationsRead(), 2);
        QCOMPARE(restarted.conversationModel()->totalUnreadCount(), 0);
        QTRY_COMPARE(requests, 2);
        QStringList first = receipts.value("u-seenread-a");
        first.sort();
        QCOMPARE(first, QStringList({"6201", "6202"}));
        QCOMPARE(receipts.value("u-seenread-b"), QStringList({"6301"}));
        QCOMPARE(commandFlags, QList<int>({-1, -1, -1}));
        QCOMPARE(restarted.readState()->pointOf("u-seenread-a"), 6202ULL);
        QCOMPARE(restarted.readState()->pointOf("u-seenread-b"), 6301ULL);
        QCOMPARE(restarted.messageModel()->threadSize("u-seenread-a"), 0);
    }

    void testMarkLabelReadOnlyTouchesLabelledThreads() {
        const QString owner = QStringLiteral("u-me");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(owner);
            client.openOfflineCacheForTesting(owner);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("6401", "710001", 1),
                                                                            incomingWebchat("6501", "710002", 1),
                                                                            incomingWebchat("6601", "710003", 1)}}});
            QTRY_COMPARE(client.conversationModel()->totalUnreadCount(), 3);
        }
        ZaloClient restarted;
        restarted.setMyUidForTesting(owner);
        QVERIFY(restarted.openOfflineCacheForTesting(owner));
        auto* model = restarted.conversationModel();
        QTRY_COMPARE(model->totalUnreadCount(), 3);
        restarted.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Fixture label"}, {"color", "#D91B1B"}, {"offset", 0},
                        {"conversations", QJsonArray{"710001", "710002"}}}}}});
        QSignalSpy unreadSpy(model, &ConversationModel::unreadCountChanged);
        restarted.conversationActions()->markLabelConversationsRead(1);
        QCOMPARE(unreadSpy.count(), 1);
        QCOMPARE(model->conversation("710001").unreadCount, 0);
        QCOMPARE(model->conversation("710002").unreadCount, 0);
        QCOMPARE(model->conversation("710003").unreadCount, 1);
        QTRY_COMPARE(restarted.readState()->pointOf("710002"), 6501ULL);
        QCOMPARE(restarted.readState()->pointOf("710001"), 6401ULL);
        QCOMPARE(restarted.readState()->pointOf("710003"), 0ULL);
    }

    void testIncomingBatchRefreshesNotificationSourcesOnlyWhenTheyChange() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto* session = client.apiClient()->session();
        QSignalSpy sources(&client, &ZaloClient::notificationSourcesChanged);

        emit session->messagesReceived(QJsonArray{incomingWebchat("6701", "u-sources", 0)}, false, false);
        QCOMPARE(sources.count(), 0);
        emit session->messagesReceived(QJsonArray{ownWebchat("6702", "u-sources")}, false, false);
        QCOMPARE(sources.count(), 0);

        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", "6703"}, {"cliMsgId", "6703"}, {"uidFrom", "u-sources"}, {"idTo", "u-me"},
            {"msgType", "chat.undo"}, {"content", QJsonObject{{"globalMsgId", "6701"}, {"deleteMsg", 1}}},
            {"ts", QString::number(1700000006703LL)}}}, false, false);
        QCOMPARE(sources.count(), 1);
    }

    void testColdStartClearUnreadsInSameResponseCountsStoredRows() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QString owner = QStringLiteral("u-cs2-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        auto incoming = [](const char* id, const char* from) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                               {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
        };
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.openOfflineCacheForTesting(owner);
        ZS* session = client.apiClient()->session();
        auto unread = [&client](const char* id) {
            return client.conversationModel()->conversation(QString::fromLatin1(id)).unreadCount;
        };
        auto clearAt = [](const char* id, const char* point) {
            return QJsonObject{{"idTo", id}, {"lastMsgId", point}};
        };

        client.ingestPreloadForTesting(QJsonObject{
            {"msgs", QJsonArray{incoming("5101", "u-cs-a"), incoming("5102", "u-cs-a")}},
            {"clearUnreads", QJsonArray{clearAt("u-cs-a", "5000")}}});
        QTRY_COMPARE(unread("u-cs-a"), 2);
        QCOMPARE(client.readState()->pointOf("u-cs-a"), 5000ULL);

        emit session->readPointsReceived(QJsonArray{clearAt("u-cs-b", "5200")});
        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("5199", "u-cs-b"), incoming("5201", "u-cs-b"),
                                                                        incoming("5202", "u-cs-b")}}});
        QTRY_COMPARE(unread("u-cs-b"), 2);

        client.ingestPreloadForTesting(QJsonObject{
            {"msgs", QJsonArray{incoming("5301", "u-cs-c"), incoming("5302", "u-cs-c")}},
            {"clearUnreads", QJsonArray{clearAt("u-cs-c", "5302")}}});
        QTRY_COMPARE(unread("u-cs-c"), 0);

        emit session->messagesReceived(QJsonArray{incoming("5401", "u-cs-d"), incoming("5402", "u-cs-d")}, false, false);
        QTRY_COMPARE(unread("u-cs-d"), 2);
        emit session->messagesReceived(QJsonArray{ownWebchat("5403", "u-cs-d")}, false, false);
        QTRY_COMPARE(unread("u-cs-d"), 0);
        QCOMPARE(client.readState()->pointOf("u-cs-d"), 5403ULL);
        emit session->messagesReceived(QJsonArray{incoming("5402", "u-cs-d")}, false, false);
        QTRY_COMPARE(unread("u-cs-d"), 0);
    }

    void testRestartUnreadStoredRowsAndLiveReplay() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QString owner = QStringLiteral("u-me");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        auto unreadOf = [](ZaloClient& client, const char* id) {
            return client.conversationModel()->conversation(QString::fromLatin1(id)).unreadCount;
        };
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            ZS* session = client.apiClient()->session();
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rs-a"}, {"lastMsgId", "9100"}},
                                                        QJsonObject{{"idTo", "u-rs-b"}, {"lastMsgId", "9200"}}});
            emit session->messagesReceived(QJsonArray{incomingWebchat("9101", "u-rs-a", 0)}, false, false);
            emit session->messagesReceived(QJsonArray{incomingWebchat("9201", "u-rs-b", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 1);
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 1);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 1);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9102", "u-rs-a", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 2);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9202", "u-rs-b", 2)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 2);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9202", "u-rs-b", 2)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 2);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            ZS* session = client.apiClient()->session();
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9302", "u-rs-c", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 0);
            emit session->messagesReceived(QJsonArray{incomingWebchat("9301", "u-rs-c", 0), incomingWebchat("9302", "u-rs-c", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 2);
            emit session->messagesReceived(QJsonArray{incomingWebchat("9302", "u-rs-c", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 2);

            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9402", "u-rs-d", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-d"), 0);
            emit session->messagesReceived(QJsonArray{incomingWebchat("9401", "u-rs-d", 0), incomingWebchat("9402", "u-rs-d", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-d"), 2);

            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incomingWebchat("9502", "u-rs-e", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-e"), 0);
            emit session->messagesReceived(QJsonArray{ownWebchat("9503", "u-rs-e")}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-e"), 0);
            emit session->messagesReceived(QJsonArray{incomingWebchat("9502", "u-rs-e", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-e"), 0);
        }
    }

    void testReadPointsPersistAndCoverLateMessages() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QJsonObject rp{{"idTo", "u-rp"}, {"lastMsgId", "1"}};
        QCOMPARE(ZS::readPointsOf(QJsonObject{{"clearUnreads", QJsonArray{rp}}}).size(), 1);
        QCOMPARE(ZS::readPointsOf(QJsonObject{{"clearUnreadInfo", QJsonArray{rp, rp}}}).size(), 2);
        QCOMPARE(ZS::readPointsOf(QJsonObject{{"statusMap", QJsonObject{{"clearUnreads", QJsonArray{rp}}}}}).size(), 1);
        QCOMPARE(ZS::readPointsOf(QJsonObject{{"data", QJsonObject{{"clearUnreadInfo", QJsonArray{rp}}}}}).size(), 1);
        QVERIFY(ZS::readPointsOf(QJsonObject{{"msgs", QJsonArray{}}}).isEmpty());

        const QString owner = QStringLiteral("u-rp-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        auto msg = [](const char* id, const char* from) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                               {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
        };
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            ZS* session = client.apiClient()->session();

            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-a"}, {"lastMsgId", "8802"}, {"isGroup", 0}}});
            emit session->messagesReceived(QJsonArray{msg("8801", "u-rp-a"), msg("8802", "u-rp-a")}, false, false);
            QCOMPARE(client.conversationModel()->conversation("u-rp-a").unreadCount, 0);
            emit session->messagesReceived(QJsonArray{msg("8803", "u-rp-a")}, false, false);
            QCOMPARE(client.conversationModel()->conversation("u-rp-a").unreadCount, 1);

            emit session->messagesReceived(QJsonArray{msg("8811", "u-rp-b"), msg("8812", "u-rp-b")}, false, false);
            QCOMPARE(client.conversationModel()->conversation("u-rp-b").unreadCount, 2);
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-b"}, {"lastMsgId", "8812"}}});
            QCOMPARE(client.conversationModel()->conversation("u-rp-b").unreadCount, 0);

            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-b"}, {"lastMsgId", "8805"}}});
            QCOMPARE(client.readState()->pointOf("u-rp-b"), 8812ULL);

            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "g-rp-late"}, {"lastMsgId", "9901"}, {"isGroup", 1}}});
            QCOMPARE(client.readState()->pointOf("g-rp-late"), 9901ULL);
            emit session->seenReceived("g-rp-late", "9907", "u-me", true);
            QCOMPARE(client.readState()->pointOf("g-rp-late"), 9907ULL);
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-sub"}, {"lastMsgId", "9"}, {"type", 2}, {"sct", 1}}});
            QCOMPARE(client.readState()->pointOf("u-rp-sub"), 0ULL);

            emit session->messagesReceived(QJsonArray{msg("8821", "u-rp-oa"), msg("8822", "u-rp-oa")}, false, false);
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 2);
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-oa"}, {"lastMsgId", "8821"}}});
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 1);
            client.selectConversation("u-rp-oa", "OA", "");
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
            QCOMPARE(client.readState()->pointOf("u-rp-oa"), 8822ULL);
        }
        {
            ZaloClient reloaded;
            reloaded.setMyUidForTesting(QStringLiteral("u-me"));
            reloaded.openOfflineCacheForTesting(owner);
            QCOMPARE(reloaded.readState()->pointOf("u-rp-oa"), 8822ULL);
            QCOMPARE(reloaded.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
            emit reloaded.apiClient()->session()->readPointsReceived(
                QJsonArray{QJsonObject{{"idTo", "u-rp-oa"}, {"lastMsgId", "8821"}}});
            QCOMPARE(reloaded.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
        }
        {
            ZaloClient reloaded;
            reloaded.setMyUidForTesting(QStringLiteral("u-me"));
            reloaded.openOfflineCacheForTesting(owner);
            QCOMPARE(reloaded.readState()->pointOf("u-rp-b"), 8812ULL);
            QCOMPARE(reloaded.readState()->pointOf("g-rp-late"), 9907ULL);
            QCOMPARE(reloaded.offlineStore()->countIncomingAfter(QStringLiteral("u-nonexistent"), 0), -1);
            QCOMPARE(reloaded.offlineStore()->countIncomingAfter(QStringLiteral("u-rp-a"), 8802), 1);
            QCOMPARE(reloaded.offlineStore()->countIncomingAfter(QStringLiteral("u-rp-a"), 8803), 0);
            QCOMPARE(reloaded.messageModel()->threadSize(QStringLiteral("u-rp-a")), 0);
            QTRY_COMPARE(reloaded.conversationModel()->conversation(QStringLiteral("u-rp-a")).unreadCount, 1);
            emit reloaded.apiClient()->session()->readPointsReceived(
                QJsonArray{QJsonObject{{"idTo", "u-rp-a"}, {"lastMsgId", "8803"}, {"isGroup", 0}}});
            QTRY_COMPARE(reloaded.conversationModel()->conversation(QStringLiteral("u-rp-a")).unreadCount, 0);
            reloaded.offlineStore()->clearCache();
            ZaloClient wiped;
            wiped.openOfflineCacheForTesting(owner);
            QCOMPARE(wiped.readState()->pointOf("u-rp-b"), 0ULL);
        }
    }

    void testReplayedMessagesAlertOnlyWhenStillUnread() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("get-last-seen")) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.heldNoticesForTesting()->setWaitForTesting(10, 20000);
        const auto shown = [&client](const char* id) {
            return client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:") + QLatin1String(id));
        };
        const auto unread = [&client](const char* id) {
            return client.conversationModel()->conversation(QLatin1String(id)).unreadCount;
        };
        const auto inGroup = [](const char* id, const char* group) {
            QJsonObject message = incomingWebchat(id, "u-hn-member", 0);
            message.insert("idTo", group);
            return message;
        };

        emit session->messagesReceived(QJsonArray{incomingWebchat("5101", "u-hn-read", 0), incomingWebchat("5201", "u-hn-new", 0),
                                                  incomingWebchat("5202", "u-hn-new", 0)}, false, false, true);
        emit session->messagesReceived(QJsonArray{inGroup("5301", "g-hn-read"), inGroup("5401", "g-hn-new")}, true, false, true);
        QCOMPARE(client.heldNoticesForTesting()->heldThreadsForTesting(), 4);
        QCOMPARE(unread("u-hn-read"), 1);
        QCOMPARE(unread("u-hn-new"), 2);
        QCOMPARE(unread("g-hn-new"), 1);

        emit session->messagesReceived(QJsonArray{incomingWebchat("5501", "u-hn-live", 0)}, false, false);
        QTRY_COMPARE(shown("u-hn-live"), 1);
        QTRY_COMPARE(api.held(), 1);
        for (const char* id : {"u-hn-read", "u-hn-new", "g-hn-read", "g-hn-new"}) QCOMPARE(shown(id), 0);

        api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"clearUnreads", QJsonArray{
            QJsonObject{{"idTo", "u-hn-read"}, {"lastMsgId", "5101"}, {"isGroup", 0}},
            QJsonObject{{"idTo", "g-hn-read"}, {"lastMsgId", "5301"}, {"isGroup", 1}}}}}));
        QTRY_COMPARE(client.heldNoticesForTesting()->heldThreadsForTesting(), 0);
        QTRY_COMPARE(shown("u-hn-new"), 1);
        QTRY_COMPARE(shown("g-hn-new"), 1);
        QCOMPARE(shown("u-hn-read"), 0);
        QCOMPARE(shown("g-hn-read"), 0);
        QTRY_COMPARE(unread("u-hn-read"), 0);
        QTRY_COMPARE(unread("g-hn-read"), 0);
        QCOMPARE(unread("u-hn-new"), 2);
        QCOMPARE(unread("g-hn-new"), 1);
        QCOMPARE(api.count(QStringLiteral("get-last-seen")), 1);
    }

    void testHeldNoticesAlertWhenReadPointsNeverArrive() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        auto* held = client.heldNoticesForTesting();
        held->setWaitForTesting(10, 1500);
        const auto shown = [&client](const char* id) {
            return client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:") + QLatin1String(id));
        };

        emit session->messagesReceived(QJsonArray{incomingWebchat("5601", "u-hf-fail", 0)}, false, false, true);
        QTRY_VERIFY(api.count(QStringLiteral("get-last-seen")) > 0);
        QCOMPARE(shown("u-hf-fail"), 0);
        QTRY_COMPARE(shown("u-hf-fail"), 1);
        QCOMPARE(held->heldThreadsForTesting(), 0);

        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        emit session->messagesReceived(QJsonArray{incomingWebchat("5701", "u-hf-silent", 0)}, false, false, true);
        QCOMPARE(held->heldThreadsForTesting(), 1);
        QTRY_COMPARE(shown("u-hf-silent"), 1);
        QCOMPARE(held->heldThreadsForTesting(), 0);
        QCOMPARE(client.conversationModel()->conversation(QStringLiteral("u-hf-silent")).unreadCount, 1);
    }

    void testHeldNoticesAskAgainAfterSecondReconnect() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("get-last-seen")) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        auto* held = client.heldNoticesForTesting();
        held->setWaitForTesting(10, 20000);

        emit session->messagesReceived(QJsonArray{incomingWebchat("5801", "u-hr-peer", 0)}, false, false, true);
        QTRY_COMPARE(api.held(), 1);
        emit session->realtimeStateChanged(false);
        QCOMPARE(held->heldThreadsForTesting(), 1);
        emit session->realtimeStateChanged(true);
        QTRY_COMPARE(api.held(), 2);
        api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"clearUnreads", QJsonArray{
            QJsonObject{{"idTo", "u-hr-peer"}, {"lastMsgId", "5801"}, {"isGroup", 0}}}}}));
        QTRY_COMPARE(held->heldThreadsForTesting(), 0);
        QTest::qWait(50);
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:u-hr-peer")), 0);
    }

    void testHeldNoticesFollowRecallsRemovalsAndLiveMessages() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        auto* held = client.heldNoticesForTesting();
        held->setWaitForTesting(10, 500);
        client.setHiddenThreadsForTesting({QStringLiteral("u-hx-hidden")});
        const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
        client.handleSyncControlForTesting("mute", "set", QJsonObject{{"toId", "u-hx-muted"}, {"duration", 3600}, {"muteMode", 1},
                                                                      {"systemTime", nowSec}, {"currentTime", nowSec}});
        const auto shown = [&client](const char* id) {
            return client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:") + QLatin1String(id));
        };

        emit session->messagesReceived(QJsonArray{
            incomingWebchat("5901", "u-hx-undo", 0), incomingWebchat("5911", "u-hx-partial", 0), incomingWebchat("5912", "u-hx-partial", 0),
            incomingWebchat("5921", "u-hx-removed", 0), incomingWebchat("5931", "u-hx-open", 0), incomingWebchat("5941", "u-hx-live", 0),
            incomingWebchat("5951", "u-hx-hidden", 0), incomingWebchat("5961", "u-hx-muted", 0), incomingWebchat("5971", "u-hx-reply", 0)},
            false, false, true);
        QCOMPARE(held->heldThreadsForTesting(), 6);

        const auto undo = [](const char* id, const char* from, const char* target) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"}, {"msgType", "chat.undo"},
                               {"content", QJsonObject{{"globalMsgId", target}, {"deleteMsg", 1}}}, {"ts", "1700000009000"}};
        };
        const QJsonObject removal{{"msgId", "5983"}, {"uidFrom", "u-hx-removed"}, {"idTo", "u-me"}, {"msgType", "chat.delete"},
                                  {"content", QJsonArray{QJsonObject{{"uidFrom", "u-hx-removed"}, {"uidTo", "u-me"},
                                                                     {"globalDelMsgId", "5921"}, {"type", 1}}}}};
        emit session->messagesReceived(QJsonArray{undo("5981", "u-hx-undo", "5901"), undo("5982", "u-hx-partial", "5912"), removal},
                                       false, false);
        QCOMPARE(held->heldThreadsForTesting(), 4);
        emit session->messagesReceived(QJsonArray{incomingWebchat("5942", "u-hx-live", 0), ownWebchat("5972", "u-hx-reply")}, false, false);
        QTRY_COMPARE(shown("u-hx-live"), 1);
        client.selectConversation(QStringLiteral("u-hx-open"), QStringLiteral("Fixture Open"), QString());

        QTRY_COMPARE(held->heldThreadsForTesting(), 0);
        QTRY_COMPARE(shown("u-hx-partial"), 1);
        QTest::qWait(50);
        QCOMPARE(shown("u-hx-live"), 1);
        for (const char* id : {"u-hx-undo", "u-hx-removed", "u-hx-open", "u-hx-hidden", "u-hx-muted", "u-hx-reply"}) {
            QVERIFY2(shown(id) == 0, id);
        }
    }

    void testHeldNoticesEndWithLogout() {
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto* held = client.heldNoticesForTesting();
        held->setWaitForTesting(10, 200);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{incomingWebchat("5991", "u-hl-peer", 0)}, false, false, true);
        QCOMPARE(held->heldThreadsForTesting(), 1);
        client.logout();
        QCOMPARE(held->heldThreadsForTesting(), 0);
        QTest::qWait(300);
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("thread:u-hl-peer")), 0);
    }

    void testReadChatUnreadPersistedForSubChat() {
        const QString owner = QStringLiteral("u-subchat-owner");
        const QString peer = QStringLiteral("u-subchat-oa");
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
            store.bindOwner(owner);
            Zalos::Core::Models::ConversationItem conv;
            conv.id = peer;
            conv.name = QStringLiteral("Z Business Fixture");
            conv.lastMessage = QStringLiteral("Khuyen mai");
            conv.lastTs = 1700000000000LL;
            conv.unreadCount = 2;
            QVERIFY(store.saveConversation(conv));
        }

        ZaloClient client;
        client.setAppLanguage("vi");
        client.openOfflineCacheForTesting(owner);
        QCOMPARE(client.conversationModel()->conversation(peer).unreadCount, 2);

        selectConversationSettled(client, peer, QStringLiteral("Z Business Fixture"), QString());
        QCOMPARE(client.conversationModel()->conversation(peer).unreadCount, 0);

        const auto persisted = client.offlineStore()->loadConversations();
        int reloadedUnread = -1;
        for (const auto& c : persisted) {
            if (c.id == peer) reloadedUnread = c.unreadCount;
        }
        QCOMPARE(reloadedUnread, 0);

        client.offlineStore()->clearCache();
    }

    void testSeenWaitsUntilWindowIsViewed() {
        using ZS = Zalos::Core::Network::ZaloSession;
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZS* session = client.apiClient()->session();
        auto incoming = [](const char* id) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-view"}, {"idTo", "u-me"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                               {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
        };
        auto unread = [&client]() { return client.conversationModel()->conversation(QStringLiteral("u-view")).unreadCount; };

        emit session->messagesReceived(QJsonArray{incoming("5101")}, false, false);
        client.selectConversation(QStringLiteral("u-view"), QStringLiteral("Fixture Viewer"), QString());
        QCOMPARE(client.currentConversationId(), QStringLiteral("u-view"));
        QVERIFY(client.windowViewingForTesting());

        client.setWindowViewing(false);
        emit session->messagesReceived(QJsonArray{incoming("5102")}, false, false);
        QTRY_COMPARE(unread(), 1);
        QVERIFY(client.readState()->pointOf(QStringLiteral("u-view")) < 5102ULL);

        client.setWindowViewing(true);
        QTRY_COMPARE(unread(), 0);
        QCOMPARE(client.readState()->pointOf(QStringLiteral("u-view")), 5102ULL);

        emit session->messagesReceived(QJsonArray{incoming("5103")}, false, false);
        QTRY_COMPARE(unread(), 0);
        QCOMPARE(client.readState()->pointOf(QStringLiteral("u-view")), 5103ULL);
    }

    void testLockedAppIsNotViewing() {
        const QString open = QStringLiteral("u-lock-a");
        const QString tapped = QStringLiteral("u-lock-b");
        const QString openKey = QStringLiteral("thread:") + open;
        const QString reactionKey = QStringLiteral("reaction:") + open + QStringLiteral(":5201");
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        auto* session = client.apiClient()->session();
        auto* lock = client.appLock();
        auto* desktop = client.notificationsForTesting();
        const auto receive = [session](const QString& from, const char* id) {
            emit session->messagesReceived(QJsonArray{QJsonObject{
                {"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"}, {"msgType", "webchat"},
                {"content", QStringLiteral("Fixture text")},
                {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}}}, false, false);
        };
        const auto unread = [&client](const QString& id) { return client.conversationModel()->conversation(id).unreadCount; };
        const auto react = [&]() {
            emit client.reactionBoard()->arrived(open, QStringLiteral("5201"), open, QStringLiteral("/-heart"));
        };

        receive(open, "5201");
        client.selectConversation(open, QStringLiteral("Fixture Open"), QString());
        QTRY_COMPARE(unread(open), 0);

        QWindow window;
        window.show();
        window.requestActivate();
        QTRY_COMPARE(QGuiApplication::focusWindow(), &window);
        QVERIFY(lock->setPasscode(QString(), QStringLiteral("4321")));
        const auto clearPasscode = qScopeGuard([lock]() { lock->removePasscode(QStringLiteral("4321")); });
        const int shownBefore = desktop->shownForTesting(openKey);
        receive(open, "5202");
        react();
        QCOMPARE(unread(open), 0);
        QCOMPARE(client.readState()->pointOf(open), 5202ULL);
        QTest::qWait(50);
        QCOMPARE(desktop->shownForTesting(openKey), shownBefore);
        QCOMPARE(desktop->shownForTesting(reactionKey), 0);

        lock->lock();
        QVERIFY(!client.windowViewingForTesting());
        client.setWindowViewing(true);
        QVERIFY(!client.windowViewingForTesting());
        receive(open, "5203");
        react();
        QCOMPARE(unread(open), 1);
        QCOMPARE(client.readState()->pointOf(open), 5202ULL);
        QTRY_COMPARE(desktop->shownForTesting(openKey), shownBefore + 1);
        QCOMPARE(desktop->shownForTesting(reactionKey), 1);

        QVERIFY(lock->unlock(QStringLiteral("4321")));
        QVERIFY(client.windowViewingForTesting());
        QCOMPARE(unread(open), 0);
        QCOMPARE(client.readState()->pointOf(open), 5203ULL);

        lock->lock();
        receive(open, "5204");
        receive(tapped, "5205");
        QSignalSpy raised(&client, &ZaloClient::windowActivationRequested);
        desktop->registerForTesting(QStringLiteral("thread:") + tapped, 91);
        desktop->invokeForTesting(91, QStringLiteral("default"));
        QCOMPARE(raised.count(), 1);
        QCOMPARE(client.currentConversationId(), open);
        QCOMPARE(unread(tapped), 1);

        QVERIFY(lock->unlock(QStringLiteral("4321")));
        QCOMPARE(client.currentConversationId(), tapped);
        QTRY_COMPARE(unread(tapped), 0);
        QCOMPARE(unread(open), 1);
        QCOMPARE(client.readState()->pointOf(open), 5203ULL);
    }

    void testReadStateEmptiesOnLogoutAndIgnoresLateReplies() {
        const QString peer = QStringLiteral("u-rs-peer");
        const QByteArray marks = TestSupport::jsonEnvelope(0, QJsonObject{{"convsUser", QJsonArray{peer}}});
        TestSupport::LoopbackApi api([&marks](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("getUnreadMark"))) return marks;
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        ConversationItem conv;
        conv.id = peer;
        conv.name = QStringLiteral("Fixture Reader");
        client.conversationModel()->setConversations({conv});
        auto* state = client.readState();
        QSignalSpy marked(state, &Zalos::Core::Network::ReadState::markChanged);

        emit client.apiClient()->session()->readPointsReceived(QJsonArray{QJsonObject{{"idTo", peer}, {"lastMsgId", "7000"}}});
        QCOMPARE(state->pointOf(peer), 7000ULL);
        QVERIFY(!state->advancePoint(peer, QStringLiteral("6999")));
        QCOMPARE(state->pointOf(peer), 7000ULL);

        state->loadMarks();
        QTRY_VERIFY(state->isMarkedUnread(peer));
        QCOMPARE(marked.count(), 1);
        QCOMPARE(client.conversationModel()->conversation(peer).unreadCount, 1);

        api.setResponder([](const TestSupport::LoopbackApi::Request& r) {
            const bool hold = r.target.contains(QStringLiteral("getUnreadMark")) || r.target.contains(QStringLiteral("seenv2"));
            return hold ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        Zalos::Core::Models::MessageItem incoming;
        incoming.id = QStringLiteral("7001");
        incoming.senderId = peer;
        state->sendSeen(peer, false, {incoming}, {});
        state->sendSeen(peer, false, {incoming}, {});
        state->loadMarks();
        QCOMPARE(state->pendingSeenForTesting(), 1);
        QTRY_COMPARE(api.count(QStringLiteral("seenv2")), 1);
        QTRY_COMPARE(api.count(QStringLiteral("getUnreadMark")), 2);

        client.logout();
        const auto isEmpty = [state, &peer]() {
            return !state->isMarkedUnread(peer) && state->pointOf(peer) == 0 && state->pendingSeenForTesting() == 0
                   && state->seenUpToForTesting(peer) == 0;
        };
        QVERIFY(isEmpty());
        api.answerHeld(marks);
        QTest::qWait(200);
        QVERIFY(isEmpty());
        QCOMPARE(marked.count(), 1);
    }

    void testReadChatDoesNotSendItsReceiptsAgain() {
        const QString peer = QStringLiteral("u-again");
        bool accept = true;
        TestSupport::LoopbackApi api([&accept](const TestSupport::LoopbackApi::Request&) {
            return TestSupport::jsonEnvelope(accept ? 0 : 1);
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QList<QStringList> sent;
        client.apiClient()->session()->setApiPostObserverForTesting([&sent](const QString& path, const QJsonObject& params) {
            if (path != QLatin1String("/api/message/seenv2")) return;
            QStringList ids;
            const QJsonObject infos = QJsonDocument::fromJson(params.value("msgInfos").toString().toUtf8()).object();
            for (const QJsonValue& v : infos.value("data").toArray()) ids.append(v.toObject().value("gmi").toString());
            sent.append(ids);
        });
        QVector<Zalos::Core::Models::MessageItem> rows;
        const auto receive = [&rows, &peer](int id) {
            Zalos::Core::Models::MessageItem item;
            item.id = QString::number(id);
            item.senderId = peer;
            rows.append(item);
        };
        for (int i = 0; i < 80; ++i) receive(8000 + i);
        auto* state = client.readState();
        const auto settled = [state] { return state->pendingSeenForTesting() == 0; };

        state->sendSeen(peer, false, rows, {});
        QTRY_VERIFY(settled());
        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.first().size(), 50);
        QCOMPARE(state->seenUpToForTesting(peer), 8079ULL);

        state->sendSeen(peer, false, rows, {});
        QCOMPARE(sent.size(), 1);

        accept = false;
        receive(8080);
        state->sendSeen(peer, false, rows, {});
        QTRY_VERIFY(settled());
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.last(), QStringList{QStringLiteral("8080")});
        QCOMPARE(state->seenUpToForTesting(peer), 8079ULL);

        accept = true;
        receive(8081);
        state->sendSeen(peer, false, rows, {});
        QTRY_VERIFY(settled());
        QCOMPARE(sent.size(), 3);
        QCOMPARE(sent.last().size(), 2);
        QCOMPARE(state->seenUpToForTesting(peer), 8081ULL);
    }

    void testUnreadReactionsOnOwnMessages() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-rx-owner");
            owner.clearCache();
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-rx-owner");
        client.setMyUidForTesting("u-rx-owner");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "9901"}, {"cliMsgId", "9901"}, {"uidFrom", "0"}, {"idTo", "u-rx-peer"},
                        {"msgType", "webchat"}, {"content", "fixture own words"}, {"ts", QString::number(now - 5000)}},
            QJsonObject{{"msgId", "9902"}, {"cliMsgId", "9902"}, {"uidFrom", "u-rx-peer"}, {"idTo", "u-rx-owner"},
                        {"msgType", "webchat"}, {"content", "fixture peer words"}, {"ts", QString::number(now - 4000)}}},
            false, false);
        auto react = [now](const QString& target, const QString& icon, int rType, const QString& eventId) {
            return QJsonObject{{"uidFrom", "u-rx-peer"}, {"idTo", "u-rx-owner"}, {"msgId", eventId},
                               {"ts", QString::number(now)},
                               {"content", QJsonObject{{"rIcon", icon}, {"rType", rType},
                                                       {"rMsg", QJsonArray{QJsonObject{{"gMsgID", target}}}}}}};
        };
        client.selectConversation("u-rx-peer", QString(), QString());
        QCOMPARE(client.reactionBoard()->unreadCount(), 0);

        client.reactionBoard()->receive(QJsonArray{react("9901", "/-heart", 5, "ev-1"),
                                                    react("9902", "/-heart", 5, "ev-2")}, false, true);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);
        QCOMPARE(client.reactionBoard()->nextUnreadId(), QStringLiteral("9901"));
        QVERIFY(!client.reactionBoard()->unreadIcon().isEmpty());

        client.reactionBoard()->receive(QJsonArray{react("9901", "/-heart", 5, "ev-1")}, false, false);
        client.reactionBoard()->receive(QJsonArray{react("9901", "/-strong", 3, "ev-3")}, false, false);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);

        client.reactionBoard()->receive(QJsonArray{react("9901", "", -1, "ev-4")}, false, true);
        QCOMPARE(client.reactionBoard()->unreadCount(), 0);

        client.reactionBoard()->receive(QJsonArray{react("9901", "/-heart", 5, "ev-5")}, false, false);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);
        client.reactionBoard()->markSeen("9901");
        QCOMPARE(client.reactionBoard()->unreadCount(), 0);
        QVERIFY(client.offlineStore()->unreadReactionsOf("u-rx-peer").isEmpty());

        client.reactionBoard()->receive(QJsonArray{react("9901", "/-heart", 5, "ev-6")}, false, false);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);
        QCOMPARE(client.offlineStore()->messageText("9901"), QStringLiteral("fixture own words"));
        client.reactionBoard()->markSeen("9901");

        QJsonObject cliReact{
            {"uidFrom", "u-rx-peer"}, {"idTo", "u-rx-owner"}, {"msgId", "ev-cli-1"}, {"ts", QString::number(now)},
            {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3},
                                    {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "0"}, {"cMsgID", "9901"}}}}}}
        };
        client.reactionBoard()->receive(QJsonArray{cliReact}, false, true);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);
        QCOMPARE(client.reactionBoard()->nextUnreadId(), QStringLiteral("9901"));
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("reaction:u-rx-peer:9901")), 2);
        client.reactionBoard()->markSeen("9901");

        client.reactionBoard()->receive(QJsonArray{react("8456208657318", ":>", 0, "ev-uncached-1")}, false, true);
        QCOMPARE(client.reactionBoard()->unreadCount(), 1);
        QCOMPARE(client.reactionBoard()->nextUnreadId(), QStringLiteral("8456208657318"));
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("reaction:u-rx-peer:8456208657318")), 1);
        client.reactionBoard()->markSeen("8456208657318");

        client.reactionBoard()->receive(QJsonArray{react("9901", "/-heart", 5, "ev-7")}, false, false);
        client.offlineStore()->deleteMessage("9901");
        QVERIFY(client.offlineStore()->unreadReactionsOf("u-rx-peer").isEmpty());
        QVERIFY(client.offlineStore()->messageText("9901").isEmpty());
    }

    void testUnreadMarkerDraftsAndNavigation() {
        MessageModel model;
        model.loadConversation("c-unread");
        QSignalSpy incoming(&model, &MessageModel::incomingAppended);
        QVector<MessageItem> items;
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 100000;
        for (int i = 0; i < 6; ++i) {
            MessageItem m;
            m.id = QStringLiteral("m%1").arg(i);
            m.text = QStringLiteral("t%1").arg(i);
            m.ts = base + i * 1000;
            m.isMine = (i == 2);
            m.senderId = m.isMine ? "me" : "peer";
            items.append(m);
        }
        model.mergeMessages("c-unread", items);
        QCOMPARE(incoming.count(), 1);
        QCOMPARE(incoming.first().first().toInt(), 5);
        model.setUnreadMarker("c-unread", 3);
        QCOMPARE(model.unreadMarkerRow(), 3);
        QVERIFY(model.data(model.index(3), MessageModel::UnreadMarkerRole).toBool());
        QVERIFY(!model.data(model.index(4), MessageModel::UnreadMarkerRole).toBool());
        model.clearUnreadMarker();
        QCOMPARE(model.unreadMarkerRow(), -1);

        model.loadConversation("c-late");
        model.setUnreadMarker("c-late", 1);
        QCOMPARE(model.unreadMarkerRow(), -1);
        MessageItem late;
        late.id = "late-1";
        late.ts = base;
        late.senderId = "peer";
        model.mergeMessages("c-late", {late});
        QCOMPARE(model.unreadMarkerRow(), 0);

        ZaloClient client;
        auto* session = client.apiClient()->session();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        emit session->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "9201"}, {"uidFrom", "u-d1"}, {"idTo", "0"}, {"msgType", "webchat"}, {"content", "a"}, {"ts", ts}},
            QJsonObject{{"msgId", "9202"}, {"uidFrom", "u-d2"}, {"idTo", "0"}, {"msgType", "webchat"}, {"content", "b"}, {"ts", ts}}},
            false, false);
        client.setMyUidForTesting("u-fixture-owner");
        auto* convs = client.conversationModel();
        client.setDraft("u-d1", QString::fromUtf8("viết dở"));
        QCOMPARE(client.draftFor("u-d1"), QString::fromUtf8("viết dở"));
        int row = -1;
        for (int r = 0; r < convs->rowCount(); ++r)
            if (convs->data(convs->index(r), ConversationModel::IdRole).toString() == "u-d1") row = r;
        QVERIFY(row >= 0);
        QCOMPARE(convs->data(convs->index(row), ConversationModel::DraftRole).toString(), QString::fromUtf8("viết dở"));
        convs->clearDrafts();
        client.reloadDraftsForTesting();
        QCOMPARE(client.draftFor("u-d1"), QString::fromUtf8("viết dở"));
        client.selectConversation("u-d1", "D1", "");
        client.sendMessage("lời chào");
        QCOMPARE(client.draftFor("u-d1"), QString::fromUtf8("viết dở"));
        QVERIFY(client.sendComposedMessage("gửi rồi", {}, {}));
        QCOMPARE(client.draftFor("u-d1"), QString());
        client.reloadDraftsForTesting();
        QCOMPARE(client.draftFor("u-d1"), QString());

        const QString first = convs->data(convs->index(0), ConversationModel::IdRole).toString();
        const QString second = convs->data(convs->index(1), ConversationModel::IdRole).toString();
        client.selectConversation(first, "", "");
        client.selectAdjacentConversation(1);
        QCOMPARE(client.currentConversationId(), second);
        client.selectAdjacentConversation(-1);
        QCOMPARE(client.currentConversationId(), first);
        client.selectAdjacentConversation(-1);
        QCOMPARE(client.currentConversationId(), first);

        client.setDraft("u-d2", QString::fromUtf8("nháp mở lần đầu"));
        client.selectConversation("u-d2", "D2", "");
        QQmlEngine engine;
        prepareEngine(engine);
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);
        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("ChatArea"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> chatObj(comp.create());
        QVERIFY(chatObj != nullptr);
        QCOMPARE(chatObj->property("draftConvId").toString(), QStringLiteral("u-d2"));
        auto* inputObj = chatObj->findChild<QObject*>(QStringLiteral("msgInput"));
        QVERIFY(inputObj != nullptr);
        QCOMPARE(inputObj->property("text").toString(), QString::fromUtf8("nháp mở lần đầu"));
    }

    void testDraftKeepsFormatting() {
        const QString owner = QStringLiteral("u-fmt-owner");
        const QString a = QStringLiteral("u-fmt-a");
        const QString b = QStringLiteral("u-fmt-b");
        const QString key = QStringLiteral("draftStyles/%1/%2").arg(owner, a);
        ZaloClient client;
        ThemeManager themeMgr;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(owner);
        ConversationItem first;
        first.id = a;
        first.name = QStringLiteral("Fixture A");
        ConversationItem second;
        second.id = b;
        second.name = QStringLiteral("Fixture B");
        client.conversationModel()->setConversations({first, second});
        client.selectConversation(a, first.name, QString());
        QQmlApplicationEngine engine;
        prepareEngine(engine);
        loadMainWindow(engine);
        QVERIFY(!engine.rootObjects().isEmpty());
        QObject* input = nullptr;
        QTRY_VERIFY((input = engine.rootObjects().first()->findChild<QObject*>(QStringLiteral("msgInput"))) != nullptr);
        RichComposer* composer = client.composer();
        const auto open = [&](const ConversationItem& item) {
            client.selectConversation(item.id, item.name, QString());
            return QTest::qWaitFor([&]() { return input->property("text").toString() == client.draftFor(item.id); }, 3000);
        };

        QVERIFY(input->setProperty("text", QStringLiteral("bold red\none\ntwo")));
        QVERIFY(composer->apply(QStringLiteral("b"), 0, 4));
        QVERIFY(composer->apply(QStringLiteral("c_db342e"), 5, 8));
        composer->toggleList(QStringLiteral("lst_2"), 9, 16);
        const QVariantList styles = composer->styles();
        QCOMPARE(styles.size(), 4);
        QTRY_VERIFY(QSettings().contains(key));

        QVERIFY(open(second));
        QVERIFY(composer->styles().isEmpty());
        QVERIFY(input->setProperty("text", QStringLiteral("plain")));
        QVERIFY(open(first));
        QCOMPARE(composer->styles(), styles);
        auto* quickDocument = input->property("textDocument").value<QQuickTextDocument*>();
        QVERIFY(quickDocument != nullptr);
        const QTextDocument* doc = quickDocument->textDocument();
        QCOMPARE(doc->findBlock(9).textList(), doc->findBlock(13).textList());
        QVERIFY(!doc->isUndoAvailable());
        QVERIFY(open(second));
        QCOMPARE(client.draftFor(b), QStringLiteral("plain"));
        QVERIFY(composer->styles().isEmpty());

        client.conversationModel()->clearDrafts();
        client.reloadDraftsForTesting();
        QVERIFY(open(first));
        QCOMPARE(composer->styles(), styles);
        QVERIFY(client.chatController()->submitComposer(input->property("text").toString(), {}));
        QCOMPARE(client.messageModel()->threadOf(a).last().extra().value(QStringLiteral("styles")).toList().size(), 4);
        QVERIFY(client.draftFor(a).isEmpty());
        QVERIFY(!QSettings().contains(key));

        client.setDraftWithMentions(a, QStringLiteral("bold"), {}, {QVariantMap{{"start", 0}, {"len", 9}, {"st", "b"}},
                                                                    QVariantMap{{"start", 0}, {"len", 2}, {"st", "bogus"}},
                                                                    QVariantMap{{"start", 7}, {"len", 2}, {"st", "i"}}});
        QVERIFY(QSettings().contains(key));
        {
            QSettings settings;
            settings.setValue(QStringLiteral("drafts/%1/%2").arg(owner, a), QStringLiteral("edited elsewhere"));
        }
        client.reloadDraftsForTesting();
        QVERIFY(!QSettings().contains(key));
        client.setDraft(a, QString());
        client.setDraft(b, QString());
    }

    void testDraftKeepsMentions() {
        const QString owner = QStringLiteral("u-tag-owner");
        const QString group = QStringLiteral("g-tag");
        const QString text = QStringLiteral("hi @Fixture An and @Fixture Binh");
        const QVariantMap first{{"uid", "u-tag-a"}, {"pos", 3}, {"len", 11}};
        const QVariantMap second{{"uid", "u-tag-b"}, {"pos", 19}, {"len", 13}};
        const auto roster = [&group](const QJsonArray& members, int total) {
            return QJsonObject{{group, QJsonObject{{"name", "Fixture Group"}, {"totalMember", total},
                                                   {"creatorId", "u-tag-owner"}, {"memVerList", members}}}};
        };
        QTextDocument doc;
        ZaloClient client;
        client.setMyUidForTesting(owner);
        client.composer()->attachDocument(&doc);
        client.applyGroupInfoForTesting(roster({"u-tag-owner_0", "u-tag-a_0", "u-tag-b_0"}, 3));
        const auto restored = [&]() {
            doc.setPlainText(client.draftFor(group));
            client.restoreDraftMarks(group);
            return client.composer()->mentionsFor(client.draftFor(group));
        };

        client.setDraftWithMentions(group, text, {first, second});
        client.conversationModel()->clearDrafts();
        client.reloadDraftsForTesting();
        QCOMPARE(client.draftFor(group), text);
        QCOMPARE(restored(), (QVariantList{first, second}));

        client.setDraftWithMentions(group, text, {second});
        client.reloadDraftsForTesting();
        QCOMPARE(restored(), QVariantList{second});

        client.setDraftWithMentions(group, text, {first, second});
        client.composer()->clearMentions();
        client.restoreDraftMarks(group);
        client.saveComposerDraft(group, text);
        client.reloadDraftsForTesting();
        QCOMPARE(restored(), (QVariantList{first, second}));
        client.saveComposerDraft(group, text + QLatin1Char('!'));
        QVERIFY(restored().isEmpty());

        client.setDraftWithMentions(group, text, {first, second});
        client.applyGroupInfoForTesting(roster({"u-tag-owner_0", "u-tag-b_0"}, 3));
        QCOMPARE(restored(), (QVariantList{first, second}));
        client.applyGroupInfoForTesting(roster({"u-tag-owner_0", "u-tag-b_0"}, 2));
        QCOMPARE(restored(), QVariantList{second});

        const QString tagKey = QStringLiteral("draftMentions/%1/%2").arg(owner, group);
        {
            QSettings settings;
            QVERIFY(settings.contains(tagKey));
            settings.setValue(QStringLiteral("drafts/%1/%2").arg(owner, group), QStringLiteral("hi @Fixture Em and @Fixture Binh"));
            settings.setValue(QStringLiteral("draftMentions/%1/g-tag-orphan").arg(owner), QStringLiteral("[{\"uid\":\"u-tag-a\",\"pos\":0,\"label\":\"@An\"}]"));
        }
        client.reloadDraftsForTesting();
        QCOMPARE(restored(), QVariantList{second});
        {
            QSettings settings;
            QVERIFY(!settings.contains(QStringLiteral("draftMentions/%1/g-tag-orphan").arg(owner)));
            settings.setValue(tagKey, QStringLiteral("not json"));
        }
        client.reloadDraftsForTesting();
        QVERIFY(restored().isEmpty());

        client.setDraftWithMentions(group, text, {second});
        client.selectConversation(group, QStringLiteral("Fixture Group"), QString());
        client.sendMessageWithMentions(QStringLiteral("@Fixture Binh hello"),
                                       {QVariantMap{{"uid", "u-tag-b"}, {"pos", 0}, {"len", 13}}});
        QCOMPARE(client.draftFor(group), text);
        QCOMPARE(restored(), QVariantList{second});
        QVERIFY(client.sendComposedMessage(text, {second}, {}));
        QVERIFY(client.draftFor(group).isEmpty());
        QVERIFY(!QSettings().contains(tagKey));
    }

    void testMentionCandidatesInsertRealNames() {
        using Zalos::Core::Views::ChatComposerView;

        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-real-me"));
        client.setUserForTesting(QStringLiteral("u-real-a"), QStringLiteral("Fixture Alpha"), QString());
        client.applyAliasesForTesting({{QStringLiteral("u-real-a"), QStringLiteral("Private Label")},
                                       {QStringLiteral("u-real-b"), QStringLiteral("Private Unknown")}});
        client.applyGroupInfoForTesting(QJsonObject{{"g-real", QJsonObject{
            {"name", "Fixture Group"}, {"totalMember", 3}, {"creatorId", "u-real-me"},
            {"memVerList", QJsonArray{"u-real-me_0", "u-real-a_0", "u-real-b_0"}}}}});
        ChatComposerView view;
        view.setClient(&client);
        view.setGroupId(QStringLiteral("g-real"));
        for (const QString& query : {QStringLiteral("private"), QStringLiteral("fixture")}) {
            const QVariantList rows = view.mentionCandidates(query, QString());
            QCOMPARE(rows.size(), 1);
            const QVariantMap row = rows.first().toMap();
            QCOMPARE(row.value("uid").toString(), QStringLiteral("u-real-a"));
            QCOMPARE(row.value("name").toString(), QStringLiteral("Private Label"));
            QCOMPARE(row.value("insertName").toString(), QStringLiteral("Fixture Alpha"));
            QCOMPARE(row.value("hint").toString(), QStringLiteral("Fixture Alpha"));
        }
    }
};

int runChatUnreadTests(int argc, char** argv) { return runSuite<TestSystemChatUnread>(argc, argv); }

#include "test_system_chat_unread.moc"
