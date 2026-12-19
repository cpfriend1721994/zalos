#include "test_system_support.h"
#include "test_settle.h"
#include "core/network/media_caption.h"
#include "core/offline/offline_backfill.h"
#include "core/offline/search_query.h"
#include "core/offline/pc_backup.h"
#include "core/models/text_fold.h"
#include "core/platform/app_settings.h"
#include "core/views/chat_composer_views.h"
#include <QSqlRecord>

namespace AppSettings = Zalos::Core::Platform::AppSettings;

namespace {

using Zalos::Core::Offline::BackfillOptions;
using Zalos::Core::Offline::BackfillOutcome;
using Zalos::Core::Offline::runOfflineBackfill;
using Zalos::Core::Offline::ZaloOfflineStore;

bool runFixtureSql(const QString& path, const QStringList& statements) {
    const QString connName = QStringLiteral("backfill_fixture_write");
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(path);
        if (db.open()) {
            ok = true;
            for (const QString& sql : statements) {
                QSqlQuery query(db);
                if (!query.exec(sql)) {
                    ok = false;
                    break;
                }
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(connName);
    return ok;
}

QList<QVariantList> fixtureRows(const QString& path, const QString& sql) {
    const QString connName = QStringLiteral("backfill_fixture_read");
    QList<QVariantList> rows;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(sql)) {
                const int columns = query.record().count();
                while (query.next()) {
                    QVariantList row;
                    for (int i = 0; i < columns; ++i) row << query.value(i);
                    rows << row;
                }
            }
        }
        db.close();
    }
    QSqlDatabase::removeDatabase(connName);
    return rows;
}

QStringList actualFtsRows(const QString& path) {
    QStringList out;
    for (const QVariantList& row : fixtureRows(path, QStringLiteral("SELECT rowid, body FROM messages_fts ORDER BY rowid;"))) {
        out << QStringLiteral("%1|%2").arg(row.at(0).toLongLong()).arg(row.at(1).toString());
    }
    return out;
}

QStringList expectedFtsRows(const QString& path) {
    QStringList out;
    const auto rows = fixtureRows(path, QStringLiteral("SELECT rowid, text, is_recalled, message_type FROM messages ORDER BY rowid;"));
    for (const QVariantList& row : rows) {
        const QString text = row.at(1).toString();
        const bool indexed = row.at(2).toInt() == 0 && row.at(3).toString() != QLatin1String("system") && !text.isEmpty();
        if (indexed) {
            out << QStringLiteral("%1|%2").arg(row.at(0).toLongLong()).arg(Zalos::Core::Models::foldForSearch(text));
        }
    }
    return out;
}

void seedFixtureMessages(ZaloOfflineStore& store, int count, const QJsonObject& raw = {}) {
    using Zalos::Core::Models::MessageItem;
    for (int i = 1; i <= count; ++i) {
        const bool isSystem = i % 4 == 0;
        MessageItem m;
        m.id = QStringLiteral("bf-%1").arg(i);
        m.text = isSystem ? QStringLiteral("Fixture system note %1").arg(i) : QStringLiteral("Fixture resume %1").arg(i);
        m.messageType = isSystem ? QStringLiteral("system") : QStringLiteral("text");
        m.senderName = QStringLiteral("Fixture");
        m.ts = 1000 + i;
        store.saveMessage(QStringLiteral("u-bf"), m, raw);
    }
}

const QString kResetFtsSql = QStringLiteral("DELETE FROM messages_fts;");
const QString kResetFtsMetaSql = QStringLiteral("DELETE FROM meta WHERE key IN ('fts_version', 'fts_cursor');");

bool seedLegacyDuplicates(const QString& path) {
    return runFixtureSql(path, {QStringLiteral("DELETE FROM meta WHERE key IN ('dedup_cli_version', 'dedup_cursor', 'raw_codec', 'raw_codec_cursor');"),
                         QStringLiteral("PRAGMA auto_vacuum = NONE;"),
                         QStringLiteral("VACUUM;"),
                         QStringLiteral("INSERT INTO messages (id, conv_id, text, message_type, ts, is_recalled, cli_msg_id, raw) VALUES "
                                        "('local-1', 'u-mig', 'Fixture echo', 'text', 10, 0, 'c-1', '{\"msgId\":\"local-1\"}'), "
                                        "('srv-1', 'u-mig', 'Fixture server copy', 'text', 11, 0, 'c-1', '{\"msgId\":\"srv-1\"}'), "
                                        "('srv-2', 'u-mig', 'Fixture older', 'text', 12, 0, 'c-2', '{\"msgId\":\"srv-2\"}'), "
                                        "('srv-3', 'u-mig', 'Fixture newer', 'text', 13, 0, 'c-2', '{\"msgId\":\"srv-3\"}');")});
}

QStringList messageIdsOf(const QVector<ZaloOfflineStore::SearchHit>& hits) {
    QStringList out;
    for (const auto& hit : hits) out << hit.msgId;
    return out;
}

}

class TestSystemChat : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testMessageSearchFtsAndRawCodec() {
        using Zalos::Core::Models::MessageItem;
        QCOMPARE(ZaloOfflineStore::ftsQuery("Đường  phố\"x"), QString("\"duong\"* \"pho\"* \"x\"*"));
        QCOMPARE(ZaloOfflineStore::ftsQuery("  ** \" "), QString());
        const QJsonObject rawIn{{"msgId", "1"}, {"content", "Fixture payload"}};
        const QByteArray packed = ZaloOfflineStore::encodeRaw(rawIn);
        QVERIFY(!packed.isEmpty() && packed.at(0) != '{');
        QCOMPARE(ZaloOfflineStore::decodeRaw(packed), rawIn);
        QCOMPARE(ZaloOfflineStore::decodeRaw(QString("{\"a\":1}")).value("a").toInt(), 1);
        QVERIFY(ZaloOfflineStore::decodeRaw(QVariant()).isEmpty());
        {
            ZaloOfflineStore store;
            store.clearCache();
            QVERIFY(store.ftsAvailable());
            auto msg = [](const QString& id, const QString& text, qint64 ts) {
                MessageItem m;
                m.id = id;
                m.text = text;
                m.messageType = "text";
                m.senderName = "Fixture";
                m.ts = ts;
                return m;
            };
            QVERIFY(store.saveMessage("u-fts-a", msg("7001", "Hẹn gặp ở đường Fixture lúc 9 giờ", 1000), rawIn));
            QVERIFY(store.saveMessage("u-fts-a", msg("7002", "Không liên quan", 2000)));
            QVERIFY(store.saveMessage("u-fts-b", msg("7003", "Đường mới mở", 3000)));
            QCOMPARE(store.rawMessage("7001"), rawIn);
            auto ids = [](const QVector<ZaloOfflineStore::SearchHit>& hits) {
                QStringList out;
                for (const auto& h : hits) out << h.msgId;
                return out;
            };
            QCOMPARE(ids(store.searchMessages("duong")), (QStringList{"7003", "7001"}));
            QCOMPARE(ids(store.searchMessages("DUONG fixt", "u-fts-a")), QStringList{"7001"});
            QCOMPARE(ids(store.searchMessages("hen gap")), QStringList{"7001"});
            QVERIFY(store.searchMessages("\"").isEmpty());
            QVERIFY(store.markRecalled("u-fts-b", "7003", "Tin nhắn đã được thu hồi"));
            QCOMPARE(ids(store.searchMessages("duong")), QStringList{"7001"});
            QVERIFY(store.deleteMessage("7001"));
            QVERIFY(store.searchMessages("duong").isEmpty());
            QVERIFY(store.saveMessage("u-fts-a", msg("7002", "Giờ thì có đường", 2000)));
            QCOMPARE(ids(store.searchMessages("duong")), QStringList{"7002"});
            QCOMPARE(store.countMessagesBetween("u-fts-a", 0, 5000), 1);
            QVERIFY(store.saveMessage("u-fts-b", msg("7004", "Fixture later", 4000)));
            const auto latest = store.loadLatestMessages({"u-fts-a", "u-fts-b", "u-fts-none"});
            QCOMPARE(latest.size(), 2);
            QCOMPARE(latest.value("u-fts-a").id, QString("7002"));
            QCOMPARE(latest.value("u-fts-b").id, QString("7004"));
            QCOMPARE(latest.value("u-fts-b").id, store.loadMessages("u-fts-b", nullptr, 1, 0).first().id);
            QVERIFY(store.loadLatestMessages({}).isEmpty());
            QString conv;
            QCOMPARE(store.messageTs("7002", &conv), 2000);
            QCOMPARE(conv, QString("u-fts-a"));
        }
        const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("offline.db");
        {
            QSqlDatabase legacy = QSqlDatabase::addDatabase("QSQLITE", "fts_legacy");
            legacy.setDatabaseName(path);
            QVERIFY(legacy.open());
            QSqlQuery q(legacy);
            QVERIFY(q.exec("INSERT INTO messages (id, conv_id, text, message_type, ts, is_recalled, raw) VALUES "
                           "('7100', 'u-fts-c', 'Đường cũ', 'text', 10, 0, '{\"legacy\":true}');"));
            QVERIFY(q.exec("DELETE FROM meta WHERE key IN ('fts_version', 'raw_codec');"));
            QVERIFY(q.exec("DELETE FROM messages_fts;"));
            legacy.close();
        }
        QSqlDatabase::removeDatabase("fts_legacy");
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Complete));
        {
            ZaloOfflineStore upgraded;
            QCOMPARE(upgraded.searchMessages("duong cu").size(), 1);
            QCOMPARE(upgraded.rawMessage("7100").value("legacy").toBool(), true);
            QCOMPARE(upgraded.pragmaForTesting("auto_vacuum"), QString("2"));
            upgraded.clearCache();
        }
    }

    void testChunkedDeleteAndRevealOnWorkerConnection() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            QVERIFY(store.isDatabaseOpen());
            for (int i = 1; i <= 1200; ++i) {
                MessageItem m;
                m.id = QString::number(100000 + i);
                m.text = QStringLiteral("Chunk fixture %1").arg(i);
                m.messageType = QStringLiteral("text");
                m.senderName = QStringLiteral("Fixture");
                m.ts = 2000 + i;
                store.saveMessage(QStringLiteral("u-chunk"), m);
            }
            QCOMPARE(store.loadMessages(QStringLiteral("u-chunk"), nullptr, 5000).size(), 1200);
        }
        const qint64 oldest = 3201;
        const auto near = ZaloOfflineStore::planRevealAt(path, QStringLiteral("u-chunk"), QStringLiteral("100900"), oldest, 5000);
        QCOMPARE(int(near.outcome), int(ZaloOfflineStore::RevealPlan::Outcome::Ready));
        bool found = false;
        for (const auto& row : near.rows) found = found || row.id == QStringLiteral("100900");
        QVERIFY(found);
        const auto far = ZaloOfflineStore::planRevealAt(path, QStringLiteral("u-chunk"), QStringLiteral("100010"), oldest, 100);
        QCOMPARE(int(far.outcome), int(ZaloOfflineStore::RevealPlan::Outcome::TooFar));
        QCOMPARE(ZaloOfflineStore::countIncomingAfterAt(path, QVector<QPair<QString, qulonglong>>{{QStringLiteral("u-chunk"), 100600ULL}})
                     .first(), 600);
        QVERIFY(ZaloOfflineStore::deleteMessagesUpToAt(path, QStringLiteral("u-chunk"), QStringLiteral("100600"), false));
        {
            ZaloOfflineStore store(path);
            const auto rest = store.loadMessages(QStringLiteral("u-chunk"), nullptr, 5000);
            QCOMPARE(rest.size(), 600);
            QCOMPARE(rest.first().id, QStringLiteral("100601"));
        }
        QVERIFY(ZaloOfflineStore::deleteConversationAt(path, QStringLiteral("u-chunk")));
        {
            ZaloOfflineStore store(path);
            QVERIFY(store.loadMessages(QStringLiteral("u-chunk"), nullptr, 5000).isEmpty());
        }
    }

    void testOfflineBackfillResumesAtChunkBoundary() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        ZaloOfflineStore store(path);
        QVERIFY(store.isDatabaseOpen());
        seedFixtureMessages(store, 25);
        QVERIFY(runFixtureSql(path, {kResetFtsSql, kResetFtsMetaSql}));
        BackfillOptions limited;
        limited.chunkRows = 10;
        limited.maxChunks = 1;
        QCOMPARE(int(runOfflineBackfill(path, limited)), int(BackfillOutcome::Pending));
        const auto cursor = fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'fts_cursor';"));
        const auto tenth = fixtureRows(path, QStringLiteral("SELECT rowid FROM messages ORDER BY rowid LIMIT 1 OFFSET 9;"));
        QCOMPARE(cursor.size(), 1);
        QCOMPARE(tenth.size(), 1);
        QCOMPARE(cursor.first().first().toLongLong(), tenth.first().first().toLongLong());
        QVERIFY(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'fts_version';")).isEmpty());
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT COUNT(*) FROM messages_fts;")).first().first().toInt(), 8);

        MessageItem late;
        late.id = QStringLiteral("bf-26");
        late.text = QStringLiteral("Fixture resume late");
        late.messageType = QStringLiteral("text");
        late.senderName = QStringLiteral("Fixture");
        late.ts = 2026;
        QVERIFY(store.saveMessage(QStringLiteral("u-bf"), late));
        MessageItem rewritten = late;
        rewritten.id = QStringLiteral("bf-3");
        rewritten.text = QStringLiteral("Fixture rewritten alpha");
        rewritten.ts = 1003;
        QVERIFY(store.saveMessage(QStringLiteral("u-bf"), rewritten));

        QCOMPARE(int(runOfflineBackfill(path, limited)), int(BackfillOutcome::Pending));
        limited.maxChunks = -1;
        QCOMPARE(int(runOfflineBackfill(path, limited)), int(BackfillOutcome::Complete));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'fts_version';")).first().first().toString(),
                 QStringLiteral("2"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT sql FROM sqlite_master WHERE name = 'messages_fts';")).first().first().toString()
                     .contains(QStringLiteral("prefix = '2 3'")), true);
        QCOMPARE(actualFtsRows(path), expectedFtsRows(path));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'index' "
                                                  "AND name = 'idx_messages_ts';")).size(), 1);
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'ts_index_version';")).first().first().toString(),
                 QStringLiteral("1"));
        QCOMPARE(store.searchMessages(QStringLiteral("resume")).size(), 19);
        QCOMPARE(store.searchMessages(QStringLiteral("rewritten")).size(), 1);
    }

    void testOfflineBackfillReopenFinishesInterruptedRun() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            seedFixtureMessages(store, 25);
        }
        QVERIFY(runFixtureSql(path, {kResetFtsSql, kResetFtsMetaSql}));
        BackfillOptions limited;
        limited.chunkRows = 10;
        limited.maxChunks = 1;
        QCOMPARE(int(runOfflineBackfill(path, limited)), int(BackfillOutcome::Pending));
        {
            ZaloOfflineStore reopened(path);
            QVERIFY(reopened.isDatabaseOpen());
            QCOMPARE(reopened.searchMessages(QStringLiteral("resume")).size(), 19);
        }
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'fts_version';")).first().first().toString(),
                 QStringLiteral("2"));
        QCOMPARE(actualFtsRows(path), expectedFtsRows(path));
    }

    void testOfflineSaveRecoversAfterFailedPrepare() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        ZaloOfflineStore store(path);
        QVERIFY(store.isDatabaseOpen());
        MessageItem m;
        m.id = QStringLiteral("prep-1");
        m.senderId = QStringLiteral("u-prep");
        m.text = QStringLiteral("fixture prepare");
        m.messageType = QStringLiteral("text");
        m.ts = 1796100000000LL;
        QVERIFY(runFixtureSql(path, {QStringLiteral("DROP TABLE messages_fts;")}));
        QVERIFY(!store.saveMessage(QStringLiteral("c-prep"), m, {}, false));
        QVERIFY(runFixtureSql(path, {QString::fromLatin1(ZaloOfflineStore::kSqlCreateMessagesFts)}));
        QVERIFY(store.saveMessage(QStringLiteral("c-prep"), m, {}, false));
        QCOMPARE(store.messageText(QStringLiteral("prep-1")), QStringLiteral("fixture prepare"));
    }

    void testOfflineBackfillFailureKeepsStepPending() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            seedFixtureMessages(store, 12, QJsonObject{{"msgId", "bf-raw"}, {"ttl", 3600000}});
        }
        QVERIFY(runFixtureSql(path, {QStringLiteral("UPDATE messages SET expire_on = 7;"),
                                     QStringLiteral("DELETE FROM meta WHERE key IN ('ttl_version', 'ttl_cursor');"),
                                     QStringLiteral("CREATE TRIGGER fixture_ttl_fail BEFORE UPDATE OF expire_on ON messages "
                                                    "BEGIN SELECT RAISE(ABORT, 'fixture'); END;")}));
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Failed));
        QVERIFY(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'ttl_version';")).isEmpty());
        QVERIFY(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'ttl_cursor';")).isEmpty());
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT COUNT(*) FROM messages WHERE expire_on = 7;")).first().first().toInt(), 12);

        QVERIFY(runFixtureSql(path, {QStringLiteral("DROP TRIGGER fixture_ttl_fail;")}));
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Complete));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'ttl_version';")).first().first().toString(),
                 QStringLiteral("2"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT COUNT(*) FROM messages WHERE expire_on = 7;")).first().first().toInt(), 0);
        QCOMPARE(actualFtsRows(path), expectedFtsRows(path));
    }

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

    void testLegacyDedupAndRawCodecMigrateInChunks() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            QVERIFY(store.isDatabaseOpen());
        }
        QVERIFY(seedLegacyDuplicates(path));
        BackfillOptions options;
        options.chunkRows = 2;
        QCOMPARE(int(runOfflineBackfill(path, options)), int(BackfillOutcome::Complete));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT id FROM messages ORDER BY ts;")).size(), 2);
        const auto ids = fixtureRows(path, QStringLiteral("SELECT id FROM messages ORDER BY ts;"));
        QCOMPARE(ids.first().first().toString(), QStringLiteral("srv-1"));
        QCOMPARE(ids.last().first().toString(), QStringLiteral("srv-3"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'dedup_cli_version';")).first().first().toString(),
                 QStringLiteral("1"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'raw_codec';")).first().first().toString(),
                 QStringLiteral("z1"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT typeof(raw) FROM messages WHERE id = 'srv-3';")).first().first().toString(),
                 QStringLiteral("blob"));
        QCOMPARE(fixtureRows(path, QStringLiteral("PRAGMA auto_vacuum;")).first().first().toInt(), 2);
        ZaloOfflineStore reopened(path);
        QCOMPARE(reopened.rawMessage(QStringLiteral("srv-3")).value(QStringLiteral("msgId")).toString(), QStringLiteral("srv-3"));
    }

    void testLegacyDedupFailureKeepsStepPending() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            QVERIFY(store.isDatabaseOpen());
        }
        QVERIFY(seedLegacyDuplicates(path));
        QVERIFY(runFixtureSql(path, {QStringLiteral("CREATE TRIGGER fixture_dedup_fail BEFORE DELETE ON messages "
                                                    "BEGIN SELECT RAISE(ABORT, 'fixture'); END;")}));
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Failed));
        QVERIFY(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'dedup_cli_version';")).isEmpty());
        QVERIFY(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'raw_codec';")).isEmpty());
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT COUNT(*) FROM messages;")).first().first().toInt(), 4);

        QVERIFY(runFixtureSql(path, {QStringLiteral("DROP TRIGGER fixture_dedup_fail;")}));
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Complete));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT COUNT(*) FROM messages;")).first().first().toInt(), 2);
    }

    void testOfflineBackfillTtlMatchesSynchronousReparse() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore store(path);
            MessageItem timed;
            timed.id = QStringLiteral("bf-ttl-1");
            timed.text = QStringLiteral("Fixture timed");
            timed.messageType = QStringLiteral("text");
            timed.senderName = QStringLiteral("Fixture");
            timed.ts = 5000;
            QVERIFY(store.saveMessage(QStringLiteral("u-bf"), timed, QJsonObject{{"msgId", "bf-ttl-1"}, {"ttl", 60000}}));
            MessageItem broadcast = timed;
            broadcast.id = QStringLiteral("bf-ttl-2");
            QVERIFY(store.saveMessage(QStringLiteral("u-bf"), broadcast,
                                      QJsonObject{{"msgId", "bf-ttl-2"}, {"msgType", "chat.webcontent"}, {"ttl", 60000}}));
            MessageItem untimed = timed;
            untimed.id = QStringLiteral("bf-ttl-3");
            QVERIFY(store.saveMessage(QStringLiteral("u-bf"), untimed));
        }
        QVERIFY(runFixtureSql(path, {QStringLiteral("UPDATE messages SET expire_on = 123456;"),
                                     QStringLiteral("DELETE FROM meta WHERE key IN ('ttl_version', 'ttl_cursor');")}));
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Complete));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT value FROM meta WHERE key = 'ttl_version';")).first().first().toString(),
                 QStringLiteral("2"));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT expire_on FROM messages WHERE id = 'bf-ttl-1';")).first().first().toLongLong(),
                 qint64(65000));
        QCOMPARE(fixtureRows(path, QStringLiteral("SELECT expire_on FROM messages WHERE id = 'bf-ttl-2';")).first().first().toLongLong(),
                 qint64(0));
        const auto rows = fixtureRows(path, QStringLiteral("SELECT id, raw, ts, expire_on FROM messages ORDER BY rowid;"));
        QCOMPARE(rows.size(), 3);
        for (const QVariantList& row : rows) {
            const QJsonObject raw = ZaloOfflineStore::decodeRaw(row.at(1));
            if (raw.isEmpty()) {
                QCOMPARE(row.at(3).toLongLong(), qint64(123456));
                continue;
            }
            const qint64 expected = ZaloOfflineStore::expiryOf(raw, row.at(2).toLongLong());
            QCOMPARE(row.at(3).toLongLong(), expected);
        }
    }

    void testCliMsgIdLookupsUseIndex() {
        ZaloOfflineStore store;
        store.clearCache();
        QSqlDatabase db = QSqlDatabase::database(store.connectionNameForTesting());
        QVERIFY(db.isOpen());
        const struct {
            const char* sql;
            const char* index;
        } cases[] = {
            {ZaloOfflineStore::kSqlFindCliDuplicates, "idx_messages_conv_cli"},
            {ZaloOfflineStore::kSqlIdByConvAndCliId, "idx_messages_conv_cli"},
            {ZaloOfflineStore::kSqlIdByCliId, "idx_messages_cli"},
            {ZaloOfflineStore::kSqlTsByCliId, "idx_messages_cli"},
            {ZaloOfflineStore::kSqlNextExpiry, "idx_messages_expire"},
        };
        for (const auto& c : cases) {
            QSqlQuery q(db);
            QVERIFY2(q.prepare(QStringLiteral("EXPLAIN QUERY PLAN ") + QLatin1String(c.sql)), c.sql);
            for (const char* name : {":conv", ":c", ":cli", ":id", ":now"}) {
                if (QByteArray(c.sql).contains(QByteArray(name) + ' ') || QByteArray(c.sql).contains(QByteArray(name) + ';')) {
                    q.bindValue(QLatin1String(name), QStringLiteral("x"));
                }
            }
            QVERIFY2(q.exec(), c.sql);
            QStringList plan;
            while (q.next()) plan << q.value(3).toString();
            const QString joined = plan.join(QStringLiteral(" | "));
            QVERIFY2(joined.contains(QLatin1String(c.index)), qPrintable(QStringLiteral("%1 -> %2").arg(c.sql, joined)));
        }
    }

    void testFilePickerHelpersWithoutQtQuickDialogs() {
        using Zalos::Core::Platform::FilePicker;
        const auto filters = FilePicker::parseNameFilters({QStringLiteral("Hình ảnh (*.jpg *.png *.jpg)"),
                                                           QStringLiteral("Tất cả các tệp (*.*)"),
                                                           QStringLiteral("Plain")});
        QCOMPARE(filters.size(), 3);
        QCOMPARE(filters.at(0).patterns, QStringList({QStringLiteral("*.jpg"), QStringLiteral("*.png")}));
        QCOMPARE(filters.at(1).patterns, QStringList({QStringLiteral("*")}));
        QCOMPARE(filters.at(2).patterns, QStringList({QStringLiteral("Plain")}));

        const QList<QUrl> urls = FilePicker::urlsFromLines("/tmp/fixture a.png\n\n/tmp/fixture-b.jpg\n");
        QCOMPARE(urls.size(), 2);
        QCOMPARE(urls.at(0), QUrl::fromLocalFile(QStringLiteral("/tmp/fixture a.png")));

        const QStringList zenity = FilePicker::zenityArguments(FilePicker::OpenFiles, QStringLiteral("Fixture"),
                                                               filters.mid(0, 1), QString());
        QVERIFY(zenity.contains(QStringLiteral("--multiple")));
        QVERIFY(zenity.contains(QStringLiteral("--file-filter=Hình ảnh (*.jpg *.png *.jpg) | *.jpg *.png")));
        const QStringList save = FilePicker::zenityArguments(FilePicker::SaveFile, QString(), {}, QStringLiteral("/tmp/x.jpg"));
        const QStringList folderZenity = FilePicker::zenityArguments(FilePicker::SelectFolder, QString(), {}, QString());
        QVERIFY(folderZenity.contains(QStringLiteral("--directory")));
        const QStringList folderKde = FilePicker::kdialogArguments(FilePicker::SelectFolder, QString(), {}, QStringLiteral("/tmp"));
        QCOMPARE(folderKde, QStringList({QStringLiteral("--getexistingdirectory"), QStringLiteral("/tmp")}));
        QVERIFY(save.contains(QStringLiteral("--save")));
        QVERIFY(save.contains(QStringLiteral("--filename=/tmp/x.jpg")));
        const QStringList kde = FilePicker::kdialogArguments(FilePicker::SaveFile, QString(), filters.mid(0, 1),
                                                             QStringLiteral("/tmp/x.jpg"));
        QCOMPARE(kde.first(), QStringLiteral("--getsavefilename"));
        QCOMPARE(kde.at(1), QStringLiteral("/tmp/x.jpg"));
        QCOMPARE(kde.last(), QStringLiteral("*.jpg *.png|Hình ảnh (*.jpg *.png *.jpg)"));

        FilePicker picker;
        QCOMPARE(picker.fileMode(), FilePicker::OpenFile);
        QVERIFY(picker.selectedFile().isEmpty());
        QVERIFY(!picker.busy());
    }

    void testUiFontNeverFallsBackToEmojiFamily() {
        using Zalos::Core::Platform::ThemeManager;
        const QString emojiFamily = ThemeManager::registerEmojiFallbackFont();
        const QString fallback = ThemeManager::fallbackUiFamily();
        QVERIFY(!fallback.isEmpty());
        QVERIFY(ThemeManager::isUsableUiFamily(fallback));
        QVERIFY(ThemeManager::isEmojiOrSymbolFamily(QStringLiteral("Noto Color Emoji")));
        QVERIFY(ThemeManager::isEmojiOrSymbolFamily(QStringLiteral("Symbol")));
        QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(fallback));
        if (!emojiFamily.isEmpty()) {
            QVERIFY(ThemeManager::isEmojiOrSymbolFamily(emojiFamily));
            QVERIFY(!ThemeManager::isUsableUiFamily(emojiFamily));
        }
        QVERIFY(ThemeManager::installedFamilyName(QStringLiteral("Fixture Missing Sans")).isEmpty());
        QVERIFY(!ThemeManager::isUsableUiFamily(QStringLiteral("Fixture Missing Sans")));

        const auto onlyFixture = [](const QString& f) { return f == QLatin1String("Fixture Sans"); };
        QCOMPARE(ThemeManager::chooseUiFont({QString(), QStringLiteral("Fixture Sans Medium 12")}, onlyFixture,
                                            QStringLiteral("Fallback")), QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::chooseUiFont({QStringLiteral("Fixture Mono,10,-1"), QStringLiteral("Fixture Sans")},
                                            onlyFixture, QStringLiteral("Fallback")), QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::chooseUiFont({QStringLiteral("Ubuntu,12,-1,5,500,0,0,0,0,0,0,0,0,0,0,1,Medium")},
                                            onlyFixture, QStringLiteral("Fallback")), QStringLiteral("Fallback"));

        QFont::insertSubstitution(QStringLiteral("Fixture Missing Sans"), emojiFamily.isEmpty() ? fallback : emojiFamily);
        const QString resolved = ThemeManager::resolveFontSpecForTesting(QStringLiteral("Fixture Missing Sans,12,-1,5,500"));
        QCOMPARE(resolved, fallback);
        QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(resolved));

        QSettings settings;
        const QVariant savedDesktop = settings.value("appearance/cachedDesktopFont");
        settings.setValue("appearance/cachedSystemFont", emojiFamily.isEmpty() ? QStringLiteral("Zalos Color Emoji") : emojiFamily);
        settings.setValue("appearance/cachedDesktopFont", emojiFamily.isEmpty() ? QStringLiteral("Zalos Color Emoji") : emojiFamily);
        settings.sync();
        {
            ThemeManager tm;
            QVERIFY(!tm.systemFontFamily().isEmpty());
            QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(tm.systemFontFamily()));
            QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(QGuiApplication::font().family()));
        }
        settings.sync();
        QVERIFY(!settings.contains("appearance/cachedSystemFont"));
        QVERIFY(!ThemeManager::isEmojiOrSymbolFamily(settings.value("appearance/cachedDesktopFont").toString()));
        if (savedDesktop.isValid()) settings.setValue("appearance/cachedDesktopFont", savedDesktop);
        else settings.remove("appearance/cachedDesktopFont");
    }

    void testUserFontChoice() {
        QSettings settings;
        const QVariant saved = settings.value("appearance/fontFamily");
        auto restore = qScopeGuard([&settings, saved]() {
            if (saved.isValid()) settings.setValue("appearance/fontFamily", saved);
            else settings.remove("appearance/fontFamily");
        });
        settings.remove("appearance/fontFamily");
        const QString fallback = ThemeManager::fallbackUiFamily();

        ThemeManager tm;
        QVERIFY(tm.fontChoice().isEmpty());
        QCOMPARE(tm.defaultFontFamily(), fallback);
        QCOMPARE(tm.systemFontFamily(), fallback);

        const QStringList families = tm.availableFontFamilies();
        QVERIFY(!families.isEmpty());
        QVERIFY(!families.contains(fallback, Qt::CaseInsensitive));
        for (const char* alias : {"Sans Serif", "Serif", "Monospace", "Sans", "Mono"})
            QVERIFY2(!families.contains(QString::fromLatin1(alias), Qt::CaseInsensitive), alias);
        for (const QString& family : families) {
            QVERIFY2(ThemeManager::isUsableUiFamily(family), qPrintable(family));
            QVERIFY(!family.startsWith(QLatin1Char('.')));
        }
        for (int i = 1; i < families.size(); ++i)
            QVERIFY(QString::compare(families[i - 1], families[i], Qt::CaseInsensitive) < 0);
        QStringList withDefault = families;
        withDefault << fallback;
        for (const QString& family : families)
            QCOMPARE(ThemeManager::baseFontFamily(family, withDefault), family);
        const QStringList fixtureFamilies{QStringLiteral("Fixture Sans"), QStringLiteral("Fixture Sans Mono"),
                                          QStringLiteral("Fixture Round")};
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Mono Condensed Black"), fixtureFamilies),
                 QStringLiteral("Fixture Sans Mono"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Extra Bold"), fixtureFamilies),
                 QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans SemiCondensed"), fixtureFamilies),
                 QStringLiteral("Fixture Sans"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Sans Display"), fixtureFamilies),
                 QStringLiteral("Fixture Sans Display"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Round Light"), fixtureFamilies),
                 QStringLiteral("Fixture Round"));
        QCOMPARE(ThemeManager::baseFontFamily(QStringLiteral("Fixture Serif Light"), fixtureFamilies),
                 QStringLiteral("Fixture Serif Light"));

        QSignalSpy choiceSpy(&tm, &ThemeManager::fontChoiceChanged);
        const QString custom = families.first();
        tm.setFontChoice(custom);
        QCOMPARE(choiceSpy.count(), 1);
        QCOMPARE(tm.systemFontFamily(), custom);
        QCOMPARE(QGuiApplication::font().family(), custom);
        QCOMPARE(settings.value("appearance/fontFamily").toString(), custom);
        {
            ThemeManager reloaded;
            QCOMPARE(reloaded.fontChoice(), custom);
            QCOMPARE(reloaded.systemFontFamily(), custom);
        }

        tm.setFontChoice(QStringLiteral("Fixture Missing Sans"));
        QCOMPARE(tm.systemFontFamily(), fallback);

        tm.setFontChoice(ThemeManager::desktopFontChoice());
        QVERIFY(!tm.desktopFontFamily().isEmpty());
        QCOMPARE(tm.systemFontFamily(), tm.desktopFontFamily());

        tm.setFontChoice(QString());
        QCOMPARE(tm.systemFontFamily(), fallback);
        QVERIFY(!settings.contains("appearance/fontFamily"));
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

    void testMessageTtlExpiry() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-ttl-owner");
            owner.clearCache();
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-ttl-owner");
        client.setMyUidForTesting("u-ttl-owner");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto msg = [](const QString& id, qint64 ts, qint64 ttl, const QString& text) {
            QJsonObject m{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-ttl-peer"}, {"idTo", "u-ttl-owner"},
                          {"msgType", "webchat"}, {"content", text}, {"ts", QString::number(ts)}};
            if (ttl > 0) m.insert("ttl", ttl);
            return m;
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            msg("9801", now - 2 * 86400000LL, 86400000LL, "fixture expired words"),
            msg("9802", now - 1000, 1800, "fixture short lived words"),
            msg("9803", now - 500, 0, "fixture permanent words")}, false, false);
        auto* store = client.offlineStore();
        QVERIFY(store->rawMessage("9801").isEmpty());
        QVERIFY(!store->rawMessage("9802").isEmpty());
        QVERIFY(store->nextExpiry(QDateTime::currentMSecsSinceEpoch()) > 0);
        QCOMPARE(store->searchMessages("fixture short lived").size(), 1);
        QTRY_VERIFY_WITH_TIMEOUT((client.purgeExpiredForTesting(), store->rawMessage("9802").isEmpty()), 5000);
        QCOMPARE(store->searchMessages("fixture short lived").size(), 0);
        QVERIFY(!store->rawMessage("9803").isEmpty());
        QCOMPARE(store->loadMessages("u-ttl-peer").size(), 1);
        QCOMPARE(store->loadMessages("u-ttl-peer", nullptr, 10, 0).size(), 1);
        const auto exactMsgs = store->loadMessages("u-ttl-peer", nullptr, 10, now - 500);
        QCOMPARE(exactMsgs.size(), 1);
        QCOMPARE(exactMsgs.first().id, QStringLiteral("9803"));
        QCOMPARE(store->nextExpiry(QDateTime::currentMSecsSinceEpoch()), qint64(0));
    }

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
            resaved.messageType = "webchat";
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
        QCOMPARE(a.messageType, QString("location"));
        QCOMPARE(a.text, QString("Fixture place"));
        QCOMPARE(a.href, QString("https://www.google.com/maps?q=10.762622,106.660172"));
        QCOMPARE(a.extra.value("desc").toString(), QString("Fixture street"));
        const MessageItem b = parse(QJsonObject{{"latitude", 21.0285}, {"longitude", 105.8542}}, "");
        QCOMPARE(b.text, QString::fromUtf8("Vị trí được chia sẻ"));
        QCOMPARE(b.extra.value("coords").toString(), QString("21.028500, 105.854200"));
        const MessageItem c = parse(QJsonObject{{"latitude", "abc"}}, "");
        QVERIFY(c.href.isEmpty());
        QVERIFY(ZaloClient::isReparsedOnLoad("chat.location.new"));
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

    void testPollMessageRendersInChat() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("ChatPollBlock|PollVoteDialog|bound component")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-poll-ui"), QStringLiteral("Fixture Poll Group"), QString());
        client.setUserForTesting(QStringLiteral("u-voter"), QStringLiteral("Fixture Voter"), QString());
        auto* session = client.apiClient()->session();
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
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 800);
        QCOMPARE(client.messageModel()->rowCount(), 2);
        window->grabWindow().save(QStringLiteral("test_poll_chat.png"));
        client.openPollDialog(8801, QStringLiteral("g-poll-ui"));
        TestSupport::waitForUiSettled(window, 300);
        client.closePollDialog();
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
        QVariantMap v = ZC::buildPollView(detail, "u-me", false, 1000, person);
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
        QCOMPARE(ZC::buildPollView(joined, "u-me", false, 1000, person).value("action").toString(), QStringLiteral("change"));
        joined["is_hide_vote_preview"] = true;
        v = ZC::buildPollView(joined, "u-me", true, 1000, person);
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("after_vote"));
        QVERIFY(!v.value("can_vote").toBool());
        QVERIFY(v.value("can_manage").toBool());

        QJsonObject hidden = detail;
        hidden["is_hide_vote_preview"] = true;
        v = ZC::buildPollView(hidden, "u-me", false, 1000, person);
        QVERIFY(v.value("hide_results").toBool());
        QVERIFY(!v.value("can_view_voters").toBool());
        QVERIFY(v.value("can_vote").toBool());

        QJsonObject anonymous = detail;
        anonymous["is_anonymous"] = true;
        QVERIFY(!ZC::buildPollView(anonymous, "u-me", false, 1000, person).value("can_view_voters").toBool());

        QJsonObject expired = detail;
        expired["expired_time"] = 999;
        v = ZC::buildPollView(expired, "u-me", false, 1000, person);
        QVERIFY(v.value("expired").toBool());
        QCOMPARE(v.value("lock_reason").toString(), QStringLiteral("expired"));
        QCOMPARE(v.value("action").toString(), QStringLiteral("view"));
        QJsonObject closed = detail;
        closed["closed"] = true;
        QCOMPARE(ZC::buildPollView(closed, "u-me", false, 1000, person).value("lock_reason").toString(), QStringLiteral("closed"));

        QCOMPARE(ZC::pollDraftCode("", {"A", "B"}), QStringLiteral("question"));
        QCOMPARE(ZC::pollDraftCode(QString(201, 'q'), {"A", "B"}), QStringLiteral("question_length"));
        QCOMPARE(ZC::pollDraftCode("Q", {"A", ""}), QStringLiteral("min_options"));
        QCOMPARE(ZC::pollDraftCode("Q", {"A", " a "}), QStringLiteral("duplicate"));
        QCOMPARE(ZC::pollDraftCode("Q", {"A", QString(121, 'x')}), QStringLiteral("option_length"));
        QStringList many;
        for (int i = 0; i < 31; ++i) many << QString::number(i);
        QCOMPARE(ZC::pollDraftCode("Q", many), QStringLiteral("max_options"));
        QVERIFY(ZC::pollDraftCode("Q", {"A", "B"}).isEmpty());
        QCOMPARE(ZC::pollTemplateText(QStringLiteral("%1$s tham gia cuộc bình chọn %2$s")),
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
        QCOMPARE(created.messageType, QStringLiteral("poll"));
        QCOMPARE(created.pollData.value("poll_id").toLongLong(), 77LL);
        QVERIFY(!created.extra.contains("pollEvent"));
        QCOMPARE(created.extra.value("pollTextVi").toString(), QString::fromUtf8("tạo cuộc bình chọn mới"));
        const auto voted = client.toMessageItemForTesting(pollMsg("9002", "vote", voteParams), true);
        QCOMPARE(voted.messageType, QStringLiteral("poll"));
        QCOMPARE(voted.extra.value("pollEvent").toString(), QStringLiteral("vote"));
        QVERIFY(voted.extra.value("pollAnonActor").toBool());
        QCOMPARE(voted.extra.value("pollTextVi").toString(), QString::fromUtf8("tham gia cuộc bình chọn"));
        QCOMPARE(voted.extra.value("pollTextEn").toString(), QStringLiteral("voted in the poll"));

        MessageModel model;
        model.mergeMessages("g-poll", {created});
        QVERIFY(model.threadOf("g-poll").at(0).pollCard);
        model.mergeMessages("g-poll", {voted});
        QVERIFY(!model.threadOf("g-poll").at(0).pollCard);
        QVERIFY(model.threadOf("g-poll").at(1).pollCard);
    }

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

        const QJsonObject toUsers = ZS::mforwardPayload({"u-a", "u-b"}, false, QStringLiteral("hi"), 1700000000123,
                                                         QStringLiteral("imei-x"));
        QCOMPARE(toUsers.value("toIds").toArray().size(), 2);
        QCOMPARE(toUsers.value("toIds").toArray().at(0).toObject().value("toUid").toString(), QStringLiteral("u-a"));
        QCOMPARE(toUsers.value("toIds").toArray().at(0).toObject().value("clientId").toString(), QStringLiteral("1700000000123"));
        QCOMPARE(toUsers.value("totalIds").toInt(), 2);
        QCOMPARE(toUsers.value("msgType").toString(), QStringLiteral("1"));
        QCOMPARE(toUsers.value("msgInfo").toString(), QStringLiteral("{\"message\":\"hi\"}"));
        QCOMPARE(toUsers.value("decorLog").toString(), QStringLiteral("null"));
        QCOMPARE(toUsers.value("imei").toString(), QStringLiteral("imei-x"));
        const QJsonObject toGroups = ZS::mforwardPayload({"g-a"}, true, QStringLiteral("hi"), 1, QStringLiteral("imei-x"));
        QCOMPARE(toGroups.value("grids").toArray().at(0).toObject().value("grid").toString(), QStringLiteral("g-a"));
        QVERIFY(!toGroups.contains(QStringLiteral("imei")));
        QVERIFY(!toGroups.contains(QStringLiteral("toIds")));
    }

    void testColdStartUnreadHintsAndOwnReplies() {
        using ZS = Zalos::Core::Network::ZaloSession;
        const QString owner = QStringLiteral("u-cold-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        auto incoming = [](const char* id, const char* from, int countUnread) {
            QJsonObject m{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"},
                          {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                          {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
            if (countUnread > 0) m.insert(QStringLiteral("paramsExt"), QJsonObject{{"countUnread", countUnread}});
            return m;
        };
        auto mine = [](const char* id, const char* to) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-me"}, {"idTo", to},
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

        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("4101", "u-cold-a", 3)}}});
        QTRY_COMPARE(unread("u-cold-a"), 3);

        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-cold-b"}, {"lastMsgId", "4201"}}});
        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("4201", "u-cold-b", 3)}}});
        QTRY_COMPARE(unread("u-cold-b"), 0);

        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("4301", "u-cold-c", 0),
                                                                        incoming("4302", "u-cold-c", 0)}}});
        QTRY_COMPARE(unread("u-cold-c"), 0);
        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-cold-c"}, {"lastMsgId", "4300"}}});
        client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("4303", "u-cold-c", 0)}}});
        QTRY_COMPARE(unread("u-cold-c"), 3);

        emit session->messagesReceived(QJsonArray{incoming("4401", "u-cold-d", 0), incoming("4402", "u-cold-d", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 2);
        emit session->messagesReceived(QJsonArray{mine("4403", "u-cold-d")}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 0);
        QCOMPARE(client.readPointForTesting("u-cold-d"), 4403ULL);
        emit session->messagesReceived(QJsonArray{incoming("4402", "u-cold-d", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-d"), 0);

        emit session->messagesReceived(QJsonArray{incoming("4601", "u-cold-e", 0)}, false, false);
        QTRY_COMPARE(unread("u-cold-e"), 1);
        emit session->messagesReceived(QJsonArray{mine("4600", "u-cold-e")}, false, false);
        QTRY_COMPARE(unread("u-cold-e"), 1);
        QCOMPARE(client.readPointForTesting("u-cold-e"), 4600ULL);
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
        auto mine = [](const char* id, const char* to) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-me"}, {"idTo", to},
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
        QCOMPARE(client.readPointForTesting("u-cs-a"), 5000ULL);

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
        emit session->messagesReceived(QJsonArray{mine("5403", "u-cs-d")}, false, false);
        QTRY_COMPARE(unread("u-cs-d"), 0);
        QCOMPARE(client.readPointForTesting("u-cs-d"), 5403ULL);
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
        auto incoming = [](const char* id, const char* from, int countUnread) {
            QJsonObject m{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", from}, {"idTo", "u-me"},
                          {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                          {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
            if (countUnread > 0) m.insert(QStringLiteral("paramsExt"), QJsonObject{{"countUnread", countUnread}});
            return m;
        };
        auto mine = [](const char* id, const char* to) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-me"}, {"idTo", to},
                               {"msgType", "webchat"}, {"content", QStringLiteral("Fixture text")},
                               {"ts", QString::number(1700000000000LL + QByteArray(id).toLongLong())}};
        };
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
            emit session->messagesReceived(QJsonArray{incoming("9101", "u-rs-a", 0)}, false, false);
            emit session->messagesReceived(QJsonArray{incoming("9201", "u-rs-b", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 1);
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 1);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 1);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9102", "u-rs-a", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-a"), 2);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9202", "u-rs-b", 2)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 2);
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9202", "u-rs-b", 2)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-b"), 2);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(QStringLiteral("u-me"));
            client.openOfflineCacheForTesting(owner);
            ZS* session = client.apiClient()->session();
            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9302", "u-rs-c", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 0);
            emit session->messagesReceived(QJsonArray{incoming("9301", "u-rs-c", 0), incoming("9302", "u-rs-c", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 2);
            emit session->messagesReceived(QJsonArray{incoming("9302", "u-rs-c", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-c"), 2);

            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9402", "u-rs-d", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-d"), 0);
            emit session->messagesReceived(QJsonArray{incoming("9401", "u-rs-d", 0), incoming("9402", "u-rs-d", 0)}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-d"), 2);

            client.ingestPreloadForTesting(QJsonObject{{"msgs", QJsonArray{incoming("9502", "u-rs-e", 0)}}});
            QTRY_COMPARE(unreadOf(client, "u-rs-e"), 0);
            emit session->messagesReceived(QJsonArray{mine("9503", "u-rs-e")}, false, false);
            QTRY_COMPARE(unreadOf(client, "u-rs-e"), 0);
            emit session->messagesReceived(QJsonArray{incoming("9502", "u-rs-e", 0)}, false, false);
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
            QCOMPARE(client.readPointForTesting("u-rp-b"), 8812ULL);

            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "g-rp-late"}, {"lastMsgId", "9901"}, {"isGroup", 1}}});
            QCOMPARE(client.readPointForTesting("g-rp-late"), 9901ULL);
            emit session->seenReceived("g-rp-late", "9907", "u-me", true);
            QCOMPARE(client.readPointForTesting("g-rp-late"), 9907ULL);
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-sub"}, {"lastMsgId", "9"}, {"type", 2}, {"sct", 1}}});
            QCOMPARE(client.readPointForTesting("u-rp-sub"), 0ULL);

            emit session->messagesReceived(QJsonArray{msg("8821", "u-rp-oa"), msg("8822", "u-rp-oa")}, false, false);
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 2);
            emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-rp-oa"}, {"lastMsgId", "8821"}}});
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 1);
            client.selectConversation("u-rp-oa", "OA", "");
            QCOMPARE(client.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
            QCOMPARE(client.readPointForTesting("u-rp-oa"), 8822ULL);
        }
        {
            ZaloClient reloaded;
            reloaded.setMyUidForTesting(QStringLiteral("u-me"));
            reloaded.openOfflineCacheForTesting(owner);
            QCOMPARE(reloaded.readPointForTesting("u-rp-oa"), 8822ULL);
            QCOMPARE(reloaded.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
            emit reloaded.apiClient()->session()->readPointsReceived(
                QJsonArray{QJsonObject{{"idTo", "u-rp-oa"}, {"lastMsgId", "8821"}}});
            QCOMPARE(reloaded.conversationModel()->conversation("u-rp-oa").unreadCount, 0);
        }
        {
            ZaloClient reloaded;
            reloaded.setMyUidForTesting(QStringLiteral("u-me"));
            reloaded.openOfflineCacheForTesting(owner);
            QCOMPARE(reloaded.readPointForTesting("u-rp-b"), 8812ULL);
            QCOMPARE(reloaded.readPointForTesting("g-rp-late"), 9907ULL);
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
            QCOMPARE(wiped.readPointForTesting("u-rp-b"), 0ULL);
        }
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

    void testMessageStreamFeatures() {
        MessageModel model;
        MessageItem mine;
        mine.id = "stream-1"; mine.cliMsgId = "cli-stream-1"; mine.senderId = "u-me";
        mine.text = "Thử nghiệm tin nhắn hệ thống tiếng Việt"; mine.isMine = true; mine.ts = 100;
        MessageItem partner;
        partner.id = "stream-2"; partner.cliMsgId = "cli-stream-2"; partner.senderId = "u-partner";
        partner.text = "Tin nhắn phản hồi từ đối tác"; partner.ts = 200;
        MessageItem att;
        att.id = "stream-3"; att.cliMsgId = "cli-stream-3"; att.senderId = "u-me"; att.messageType = "image";
        att.text = "bang_gia_gpu.png"; att.mediaUrl = "https://cdn.example.com/gpu.png"; att.isMine = true; att.ts = 300;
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

    void testRenderProfileDecisions() {
        using RP = Zalos::Core::Platform::RenderProfile;
        RP::Inputs fresh;
        fresh.hasRenderNode = true;
        fresh.gpuVendor = "0x1002";
        fresh.mesaVulkanIcd = true;
        fresh.qtHasVulkan = true;
        QCOMPARE(RP::decide(fresh).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(fresh).guarded());

        RP::Inputs vm;
        vm.hardwareAcceleration = true;
        vm.memTotalKb = 8LL * 1024 * 1024;
        vm.cpuCores = 8;
        QCOMPARE(RP::decide(vm).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(vm).basicRenderLoop);

        RP::Inputs amd = vm;
        amd.hasRenderNode = true;
        amd.gpuVendor = "0x1002";
        amd.mesaVulkanIcd = true;
        amd.qtHasVulkan = true;
        QCOMPARE(RP::decide(amd).backend, RP::Backend::Vulkan);
        QVERIFY(RP::decide(amd).guarded());
        amd.vulkanFailedBefore = true;
        QCOMPARE(RP::decide(amd).backend, RP::Backend::Default);

        RP::Inputs nvidia = vm;
        nvidia.hasRenderNode = true;
        nvidia.gpuVendor = "0x10de";
        QCOMPARE(RP::decide(nvidia).backend, RP::Backend::Default);

        RP::Inputs small = amd;
        small.vulkanFailedBefore = false;
        small.memTotalKb = 2LL * 1024 * 1024;
        QVERIFY(RP::decide(small).basicRenderLoop);

        RP::Inputs forced = vm;
        forced.override = "opengl";
        QCOMPARE(RP::decide(forced).backend, RP::Backend::OpenGL);
        QVERIFY(!RP::decide(forced).guarded());

        RP::Inputs sw = amd;
        sw.vulkanFailedBefore = false;
        sw.hardwareAcceleration = false;
        QCOMPARE(RP::decide(sw).backend, RP::Backend::Software);
        sw.hardwareFailed = "opengl";
        QVERIFY(RP::decide(sw).reason.contains("software fallback"));
        sw.override = "vulkan";
        QCOMPARE(RP::decide(sw).backend, RP::Backend::Vulkan);

        RP::Inputs wl = amd;
        wl.vulkanFailedBefore = false;
        wl.wayland = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Default);
        QVERIFY(RP::decide(wl).reason.contains("Wayland"));
        wl.backendChoice = "vulkan";
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Vulkan);
        QVERIFY(RP::decide(wl).guarded());
        wl.vulkanProbeFailed = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        QVERIFY(!RP::decide(wl).guarded());
        wl.vulkanProbeFailed = false;
        wl.vulkanFailedBefore = true;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        wl.vulkanFailedBefore = false;
        wl.qtHasVulkan = false;
        QCOMPARE(RP::decide(wl).backend, RP::Backend::Software);
        RP::Inputs probeFailed = amd;
        probeFailed.vulkanFailedBefore = false;
        probeFailed.vulkanProbeFailed = true;
        QCOMPARE(RP::decide(probeFailed).backend, RP::Backend::Default);
        QVERIFY(RP::decide(probeFailed).reason.contains("check failed"));
        RP::Inputs gl = amd;
        gl.vulkanFailedBefore = false;
        gl.backendChoice = "opengl";
        QCOMPARE(RP::decide(gl).backend, RP::Backend::OpenGL);
        RP::Inputs nv = nvidia;
        nv.qtHasVulkan = true;
        nv.backendChoice = "vulkan";
        QCOMPARE(RP::decide(nv).backend, RP::Backend::Vulkan);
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
        QVERIFY(client.readPointForTesting(QStringLiteral("u-view")) < 5102ULL);

        client.setWindowViewing(true);
        QTRY_COMPARE(unread(), 0);
        QCOMPARE(client.readPointForTesting(QStringLiteral("u-view")), 5102ULL);

        emit session->messagesReceived(QJsonArray{incoming("5103")}, false, false);
        QTRY_COMPARE(unread(), 0);
        QCOMPARE(client.readPointForTesting(QStringLiteral("u-view")), 5103ULL);
    }

    void testCompactComposerHintSitsOnCursorLine() {
        QTest::failOnWarning(QRegularExpression(QStringLiteral("Cannot anchor to an item")));
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setComposerCompact(true);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        client.setUserForTesting("u-hint", "Fixture Hint", "");
        client.selectConversation("u-hint", "Fixture Hint", "");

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

    void testChatScrollbarDragIsNotPulledBack() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setComposerCompact(false);
        client.setLoggedInForTesting(true);
        QImage pic(480, 640, QImage::Format_RGB32);
        pic.fill(qRgb(90, 120, 160));
        const QString picPath = QDir::temp().filePath("zalos-scroll-photo.png");
        pic.save(picPath);
        QFile picFile(picPath);
        QVERIFY(picFile.open(QIODevice::ReadOnly));
        const QByteArray picBytes = picFile.readAll();
        TestSupport::LoopbackApi photoServer([picBytes](const TestSupport::LoopbackApi::Request&) { return picBytes; });
        const QString picUrl = photoServer.baseUrl() + QStringLiteral("/scroll-photo.png");
        auto* session = client.apiClient()->session();
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 200LL * 60000;
        QJsonArray msgs;
        for (int i = 0; i < 160; ++i) {
            const bool mine = i % 3 == 0;
            const QString id = QString::number(50000 + i);
            QJsonValue content = QString::fromUtf8("Fixture line %1 ").arg(i).repeated(1 + (i * 7) % 9);
            QString type = QStringLiteral("webchat");
            if (i % 11 == 5) {
                type = QStringLiteral("chat.photo");
                content = QJsonObject{{"thumb", picUrl}, {"href", picUrl}, {"title", ""}};
            }
            msgs.append(QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", mine ? "0" : "u-scroll"},
                                    {"idTo", mine ? "u-scroll" : "u-me"}, {"msgType", type}, {"content", content},
                                    {"ts", QString::number(base + qint64(i) * 60000)}});
        }
        client.setUserForTesting("u-scroll", "Fixture Scroll", "");
        emit session->messagesReceived(msgs, false, true);
        client.selectConversation("u-scroll", "Fixture Scroll", "");
        client.setMyUidForTesting("u-me");

        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        TestSupport::waitForUiSettled(window, 600);
        auto* list = window->findChild<QQuickItem*>("messageList");
        QVERIFY(list != nullptr);
        QTRY_VERIFY(list->property("atYEnd").toBool());

        auto* bar = window->findChild<QQuickItem*>("messageScrollBar");
        QVERIFY(bar != nullptr);
        const double start = list->property("contentY").toDouble();
        const double size = bar->property("size").toDouble();
        const QPointF barTop = bar->mapToScene(QPointF(bar->width() / 2, 0));
        QPoint grab = (barTop + QPointF(0, bar->height() * (1.0 - size / 2))).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, grab);
        for (int step = 1; step <= 10; ++step) {
            grab.ry() -= 20;
            QTest::mouseMove(window, grab);
            QTest::qWait(40);
        }
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, grab);
        auto* datePill = window->findChild<QQuickItem*>("floatingDatePill");
        QVERIFY(datePill != nullptr);
        QVERIFY(!datePill->property("label").toString().isEmpty());
        QTest::qWait(1200);
        const double afterDrag = list->property("contentY").toDouble();
        QVERIFY2(!list->property("atYEnd").toBool(),
                 qPrintable(QStringLiteral("scrollbar drag pulled back: start %1 now %2").arg(start).arg(afterDrag)));
        QVERIFY(!list->property("stickToBottom").toBool());

        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());
        QVERIFY(list->property("stickToBottom").toBool());
        QTRY_VERIFY(!datePill->property("shown").toBool());

        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());
        list->setProperty("contentY", list->property("contentY").toDouble() - 30);
        QVERIFY2(!list->property("stickToBottom").toBool(), "a 30 px scroll up (one wheel notch) must stop following");
        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());

        QQuickItem* chatArea = window->findChild<QQuickItem*>("chatArea");
        QVERIFY(chatArea != nullptr);
        chatArea->setProperty("searchHits", QStringList{QStringLiteral("50000")});
        chatArea->setProperty("searchCursor", 0);
        QMetaObject::invokeMethod(chatArea, "showSearchHit");
        QVERIFY(!chatArea->property("searchFocusId").toString().isEmpty());
        QTRY_VERIFY(!list->property("stickToBottom").toBool());
        chatArea->setProperty("searchHits", QStringList{});
        chatArea->setProperty("searchCursor", -1);
        QMetaObject::invokeMethod(list, "scrollToEnd");
        QTRY_VERIFY(list->property("atYEnd").toBool());

        const QPointF center = list->mapToScene(QPointF(list->width() / 2, list->height() / 2));
        ulong stamp = 5000;
        for (int n = 0; n < 3; ++n) {
            QWheelEvent notch(center, window->mapToGlobal(center), QPoint(0, 0), QPoint(0, 120), Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            notch.setTimestamp(stamp += 40);
            QCoreApplication::sendEvent(window, &notch);
            QTest::qWait(40);
        }
        QTest::qWait(400);
        QVERIFY2(!list->property("stickToBottom").toBool(), "a wheel scroll up must stop following the bottom");
        const QString lateId = QStringLiteral("59999");
        emit session->messagesReceived(QJsonArray{QJsonObject{
            {"msgId", lateId}, {"cliMsgId", lateId}, {"uidFrom", "u-scroll"}, {"idTo", "u-me"}, {"msgType", "chat.photo"},
            {"content", QJsonObject{{"thumb", picUrl}, {"href", picUrl}, {"title", ""}}},
            {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, true);
        QTest::qWait(1500);
        QVERIFY2(!list->property("atYEnd").toBool(), "a wheel scroll up was pulled back to the end");

        auto dragsPanel = [window](const char* barName, const char* viewName) {
            QQuickItem* bar = nullptr;
            QQuickItem* view = nullptr;
            QTRY_VERIFY_WITH_TIMEOUT((bar = window->findChild<QQuickItem*>(barName)) != nullptr, 3000);
            QTRY_VERIFY_WITH_TIMEOUT((view = window->findChild<QQuickItem*>(viewName)) != nullptr, 3000);
            auto* flick = qvariant_cast<QQuickItem*>(view->property("contentItem"));
            QVERIFY(flick != nullptr);
            QTRY_VERIFY2(bar->property("size").toDouble() < 0.95, barName);
            const double before = flick->property("contentY").toDouble();
            QPoint grab = bar->mapToScene(QPointF(bar->width() / 2, 6)).toPoint();
            QTest::mouseMove(window, grab);
            QTest::qWait(60);
            QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, grab);
            for (int step = 1; step <= 8; ++step) {
                grab.ry() += 15;
                QTest::mouseMove(window, grab);
                QTest::qWait(30);
            }
            QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, grab);
            QTest::qWait(100);
            QVERIFY2(flick->property("contentY").toDouble() > before + 20,
                     qPrintable(QStringLiteral("%1 drag did not scroll").arg(QString::fromLatin1(barName))));
        };
        window->resize(1100, 520);
        TestSupport::waitForUiSettled(window, 200);
        client.ui()->setShowConversationInfo(true);
        TestSupport::waitForUiSettled(window, 400);
        dragsPanel("infoScrollBar", "infoScroll");
        client.ui()->setShowConversationInfo(false);
        QTest::qWait(100);
        window->resize(1100, 440);
        TestSupport::waitForUiSettled(window, 200);
        client.openSettings(QStringLiteral("privacy"));
        TestSupport::waitForUiSettled(window, 400);
        dragsPanel("settingsScrollBar", "settingsScroll");
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        client.openSettings(QStringLiteral("sync:backup"));
        QTRY_VERIFY(window->findChild<QQuickItem*>("backupSectionTitle") != nullptr);
        {
            auto* scroll = window->findChild<QQuickItem*>("settingsScroll");
            QVERIFY(scroll != nullptr);
            QObject* flick = scroll->property("contentItem").value<QObject*>();
            QVERIFY(flick != nullptr);
            QTRY_VERIFY(flick->property("contentY").toDouble() > 0);
        }
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        {
            auto* stickerBtn = window->findChild<QQuickItem*>("composerStickerButton");
            auto* emojiBtn = window->findChild<QQuickItem*>("composerEmojiButton");
            QVERIFY(stickerBtn != nullptr);
            QVERIFY(emojiBtn != nullptr);
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 1));
            QTRY_VERIFY(chatArea->property("emojiPickerOpen").toBool());
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 1);
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 0));
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 0);
            auto* gifBtn = window->findChild<QQuickItem*>("composerGifButton");
            QVERIFY(gifBtn != nullptr);
            QVERIFY(emojiBtn->mapToScene(QPointF(0, 0)).x() < stickerBtn->mapToScene(QPointF(0, 0)).x());
            QVERIFY(stickerBtn->mapToScene(QPointF(0, 0)).x() < gifBtn->mapToScene(QPointF(0, 0)).x());
            QMetaObject::invokeMethod(chatArea, "openEmojiPicker", Q_ARG(int, 2));
            QCOMPARE(chatArea->property("emojiPickerTab").toInt(), 2);
            chatArea->setProperty("emojiPickerOpen", false);
            QTest::qWait(100);
        }

        window->resize(1100, 700);
        TestSupport::waitForUiSettled(window, 200);
        QSignalSpy hitsSpy(&client, &ZaloClient::conversationHitsReady);
        client.requestConversationHits(QStringLiteral("Fixture line 12"));
        QTRY_COMPARE(hitsSpy.count(), 1);
        const QVariantList hits = hitsSpy.takeFirst().at(0).toList();
        QVERIFY(hits.size() >= 2);
        for (int i = 1; i < hits.size(); ++i)
            QVERIFY(hits.at(i - 1).toMap().value("ts").toLongLong() <= hits.at(i).toMap().value("ts").toLongLong());
        for (const QVariant& v : hits) {
            const QVariantMap hit = v.toMap();
            QVERIFY(hit.value("text").toString().contains(QStringLiteral("12")));
            QVERIFY(!hit.value("senderName").toString().isEmpty());
        }
        QMetaObject::invokeMethod(chatArea, "openSearch");
        auto* searchInput = window->findChild<QQuickItem*>("inChatSearchInput");
        QVERIFY(searchInput != nullptr);
        searchInput->setProperty("text", QStringLiteral("Fixture line 12"));
        QTRY_COMPARE(chatArea->property("searchHits").toStringList().size(), int(hits.size()));
        auto* resultsButton = window->findChild<QQuickItem*>("searchResultsButton");
        QVERIFY(resultsButton != nullptr);
        QTRY_VERIFY(resultsButton->isVisible());
        TestSupport::waitForUiSettled(window, 300);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          resultsButton->mapToScene(QPointF(resultsButton->width() / 2, resultsButton->height() / 2)).toPoint());
        auto* resultsList = window->findChild<QQuickItem*>("searchResultsList");
        QTRY_VERIFY(resultsList != nullptr && resultsList->isVisible());
        QTRY_COMPARE(resultsList->property("count").toInt(), int(hits.size()));
        TestSupport::waitForUiSettled(window, 300);
        window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_chat_search_results.png"));
        const int last = int(hits.size()) - 1;
        QVERIFY(QMetaObject::invokeMethod(resultsList, "positionViewAtEnd"));
        QTest::qWait(100);
        QQuickItem* lastRow = nullptr;
        for (QQuickItem* child : resultsList->property("contentItem").value<QQuickItem*>()->childItems()) {
            if (child->property("index").toInt() == last && child->isVisible()) lastRow = child;
        }
        QVERIFY(lastRow != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          lastRow->mapToScene(QPointF(lastRow->width() / 2, lastRow->height() / 2)).toPoint());
        QTRY_VERIFY(!resultsList->isVisible());
        QCOMPARE(chatArea->property("searchCursor").toInt(), 0);
        QCOMPARE(chatArea->property("searchFocusId").toString(), hits.first().toMap().value("msgId").toString());
        QCOMPARE(chatArea->property("flashMsgId").toString(), hits.first().toMap().value("msgId").toString());
        QMetaObject::invokeMethod(chatArea, "closeSearch");
        auto flashOpacity = [window]() {
            qreal top = 0;
            QList<QQuickItem*> pending{window->contentItem()};
            while (!pending.isEmpty()) {
                QQuickItem* item = pending.takeLast();
                if (item->objectName() == QLatin1String("messageFlash") && item->isVisible()) top = qMax(top, item->opacity());
                pending.append(item->childItems());
            }
            return top;
        };
        QTRY_COMPARE_WITH_TIMEOUT(flashOpacity(), qreal(0), 3000);
        const QString globalId = hits.at(hits.size() / 2).toMap().value("msgId").toString();
        client.openMessageFromSearch(QStringLiteral("u-scroll"), globalId);
        QTRY_COMPARE(chatArea->property("foundMsgId").toString(), globalId);
        QCOMPARE(chatArea->property("flashMsgId").toString(), globalId);
        QTRY_VERIFY_WITH_TIMEOUT(flashOpacity() > 0.3, 2000);
        QTRY_COMPARE_WITH_TIMEOUT(flashOpacity(), qreal(0), 3000);
        QTRY_VERIFY(chatArea->property("flashMsgId").toString().isEmpty());
        QCOMPARE(chatArea->property("foundMsgId").toString(), globalId);
        QMetaObject::invokeMethod(chatArea, "openSearch");
        QVERIFY(chatArea->property("foundMsgId").toString().isEmpty());
        QMetaObject::invokeMethod(chatArea, "closeSearch");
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
        QCOMPARE(reminder.messageType, QString("system"));
        QCOMPARE(reminder.text, QString::fromUtf8("Fixture Member đã tạo nhắc hẹn mới cho Bạn"));
        QCOMPARE(reminder.extra.value("reminderEventId").toString(), QString("8801"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You became group member").text,
                 QString::fromUtf8("Bạn đã trở thành thành viên của nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 6}}, "You just created the group").text, QString::fromUtf8("Bạn vừa tạo nhóm"));
        const MessageItem owner = parse(QJsonObject{{"type", 19}}, "You were appointed as new group owner");
        QCOMPARE(owner.messageType, QString("system"));
        QCOMPARE(owner.text, QString::fromUtf8("Bạn được bổ nhiệm làm trưởng nhóm"));
        QCOMPARE(parse(QJsonObject{{"type", 34}}, "Fixture safety").messageType, QString("system"));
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
        QCOMPARE(oaNotice.messageType, QString("link"));
        QVERIFY(oaNotice.href.isEmpty());
        QCOMPARE(oaNotice.text, QString("Fixture OA title"));
        QCOMPARE(oaNotice.extra.value("desc").toString(), QString("Fixture OA body"));
        QVERIFY(!oaNotice.extra.contains("expireOn"));
        const MessageItem oaList = parseOne("chat.list.action", QJsonObject{
            {"title", "Fixture login notice"}, {"description", "Fixture device line"}, {"href", ""},
            {"action", "action.open.logindevices"}, {"type", "l.a.header.only"}}, 0);
        QCOMPARE(oaList.messageType, QString("link"));
        QCOMPARE(oaList.extra.value("desc").toString(), QString("Fixture device line"));
        const QJsonObject tmplParams{{"type", 2}, {"customMsg", QJsonObject{{"msg", QJsonObject{
            {"vi", "Fixture headline"}, {"en", "Fixture headline"}}}}}};
        const MessageItem tmpl = parseOne("chat.webcontent", QJsonObject{
            {"title", ""}, {"description", "Fixture template summary"}, {"thumb", "https://example.invalid/tmpl.jpg"},
            {"href", "https://example.invalid/tmpl"},
            {"params", QString::fromUtf8(QJsonDocument(tmplParams).toJson(QJsonDocument::Compact))}}, 0);
        QCOMPARE(tmpl.messageType, QString("link"));
        QCOMPARE(tmpl.text, QString("Fixture headline"));
        QCOMPARE(tmpl.extra.value("desc").toString(), QString("Fixture template summary"));
        QCOMPARE(tmpl.mediaUrl, QString("https://example.invalid/tmpl.jpg"));
        const MessageItem plainLink = parseOne("chat.webcontent", QJsonObject{
            {"title", "Fixture article"}, {"description", "Fixture article summary"}, {"thumbUrl", "https://example.invalid/a.jpg"},
            {"href", "https://example.invalid/article"}, {"params", "{}"}}, 0);
        QCOMPARE(plainLink.messageType, QString("link"));
        QCOMPARE(plainLink.mediaUrl, QString("https://example.invalid/a.jpg"));
        QCOMPARE(plainLink.extra.value("desc").toString(), QString("Fixture article summary"));
        QCOMPARE(client.toMessageItemForTesting(QJsonObject{
            {"msgId", "7302"}, {"uidFrom", "u-oa-fixture"}, {"idTo", "g-fixture"}, {"msgType", "chat.list.action"},
            {"ts", "1700000000000"}, {"content", QJsonObject{{"title", "Fixture group line"}, {"href", ""}}}}, true).messageType,
            QString("system"));
        auto customParams = [](int type, const QString& tpl, const QString& vi) {
            return QString::fromUtf8(QJsonDocument(QJsonObject{{"type", type}, {"item", QJsonObject{{"zinstantdata_id", tpl}}},
                {"customMsg", QJsonObject{{"msg", QJsonObject{{"vi", vi}}}}}}).toJson(QJsonDocument::Compact));
        };
        const MessageItem accepted = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(9, "", QString::fromUtf8("Fixture Friend đã đồng ý kết bạn"))}}, 0);
        QCOMPARE(accepted.messageType, QString("system"));
        const MessageItem order = parseOne("chat.webcontent", QJsonObject{{"title", "Fixture"}, {"href", ""},
            {"params", customParams(27, "templateId=10904", QString::fromUtf8("Fixture greeting\nFixture order line"))}}, 0);
        QCOMPARE(order.messageType, QString("link"));
        QCOMPARE(order.text, QString("Fixture greeting"));
        QCOMPARE(order.extra.value("desc").toString(), QString("Fixture order line"));
        QCOMPARE(parseOne("chat.webcontent", QJsonObject{{"title", "Fixture safety"}, {"href", ""},
            {"params", QString::fromUtf8(QJsonDocument(QJsonObject{{"type", 34}}).toJson(QJsonDocument::Compact))}}, 0).text,
            QString::fromUtf8("Zalo gửi thông báo về an toàn tài khoản của bạn"));

        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.webcontent"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.list.action"}, {"ttl", 17459000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "chat.ecard"}, {"ttl", 86400000}}, 1000), qint64(0));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}, {"ttl", 60000}}, 1000), qint64(61000));
        QCOMPARE(ZaloOfflineStore::expiryOf(QJsonObject{{"msgType", "webchat"}}, 1000), qint64(0));

        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.me/v/video/1000000000000000001?source=fixture&type=0"));
        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.me/s/1000000000000000002?utm_source=fixture"));
        QVERIFY(ZaloClient::isAppOnlyLink("https://zalo.video/s/FIXTURE"));
        QVERIFY(!ZaloClient::isAppOnlyLink("https://zalo.me/g/fixture01"));
        QVERIFY(!ZaloClient::isAppOnlyLink("https://example.com/v/video/1"));
        QSignalSpy appLink(&client, &ZaloClient::appOnlyLinkRequested);
        client.openLink("https://zalo.me/v/video/1000000000000000001", "Fixture video", "");
        QCOMPARE(appLink.count(), 1);
        QCOMPARE(appLink.at(0).at(1).toString(), QString("Fixture video"));
        const QVariantMap qr = client.qrModules("https://zalo.me/v/video/1000000000000000001");
        const int size = qr.value("size").toInt();
        QVERIFY(size >= 21);
        QCOMPARE(qr.value("modules").toList().size(), size * size);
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
            QCOMPARE(card.messageType, QString("link"));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QCOMPARE(card.extra.value("desc").toString(), QString::fromUtf8("Giảm 20% cho đơn hàng đầu tiên"));
            QCOMPARE(card.mediaUrl, QString("https://cdn.example.invalid/banner.jpg"));
            QCOMPARE(card.href, QString("https://shop.example.invalid/offer"));
            QCOMPARE(card.extra.value("actionLabel").toString(), QString::fromUtf8("Xem ưu đãi"));
        };

        const QString bundleText = QString::fromUtf8(QJsonDocument(bundleWith(mainContent)).toJson(QJsonDocument::Compact));
        expectCard(parseCard(webParams(bundleText, genericVi)));
        expectCard(parseCard(webParams(QJsonValue(bundleWith(mainContent)), genericVi)));

        const MessageItem noBundle = parseCard(webParams(QJsonValue(), genericVi));
        QCOMPARE(noBundle.messageType, QString("link"));
        QCOMPARE(noBundle.text, genericVi);
        QVERIFY(noBundle.mediaUrl.isEmpty());

        const MessageItem realLine = parseCard(webParams(QJsonValue(bundleWith(mainContent)), QString::fromUtf8("Fixture greeting")));
        QCOMPARE(realLine.text, QString("Fixture greeting"));

        for (const char* unsafe : {"javascript:alert(1)", "file:///etc/x"}) {
            QJsonObject unsafeMain = mainContent;
            unsafeMain.insert("imgUrl", unsafe);
            const MessageItem card = parseCard(webParams(QJsonValue(bundleWith(unsafeMain)), genericVi));
            QCOMPARE(card.text, QString::fromUtf8("Shop Mẫu - Ưu đãi tháng"));
            QVERIFY(card.mediaUrl.isEmpty());
        }
    }

    void testAntiPeekingQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::antiPeekingToggled, &client, &ZaloClient::setAntiPeeking);
        QObject::connect(&client, &ZaloClient::settingsChanged, &tray, [&]() { tray.setAntiPeeking(client.antiPeeking()); });
        client.setAntiPeeking(false);
        emit tray.antiPeekingToggled(true);
        QCOMPARE(client.antiPeeking(), true);
        client.setAntiPeeking(false);
        QCOMPARE(client.antiPeeking(), false);
    }

    void testHideStrangersQuickSwitch() {
        ZaloClient client;
        SystemTrayController tray;
        QObject::connect(&tray, &SystemTrayController::hideStrangersToggled, &client, &ZaloClient::setHideStrangers);
        QObject::connect(&client, &ZaloClient::settingsChanged, &tray, [&]() { tray.setHideStrangers(client.hideStrangers()); });
        QCOMPARE(client.hideStrangers(), false);
        emit tray.hideStrangersToggled(true);
        QCOMPARE(client.hideStrangers(), true);
        client.setHideStrangers(false);
        QCOMPARE(client.hideStrangers(), false);
    }

    void testConversationBarSettingsOrderAndStrangers() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setHideStrangers(false);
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
        QCOMPARE(client.hideStrangers(), true);
        QTRY_COMPARE(strangers->property("checked").toBool(), true);
        QVERIFY(QMetaObject::invokeMethod(strangers, "toggled", Q_ARG(bool, false)));
        QCOMPARE(client.hideStrangers(), false);
    }

    void testComposerCompactSetting() {
        {
            QSettings settings;
            settings.remove(QStringLiteral("settings/composerCompact"));
        }
        ZaloClient client;
        QCOMPARE(client.composerCompact(), true);
        client.setComposerCompact(false);
        QCOMPARE(client.composerCompact(), false);
        client.setComposerCompact(true);
        QCOMPARE(client.composerCompact(), true);

        QQmlEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        engine.rootContext()->setContextProperty(QStringLiteral("ZaloClient"), &client);

        QQmlComponent comp(&engine);
        comp.loadFromModule(QStringLiteral("Zalos"), QStringLiteral("SettingsChatTab"));
        QVERIFY2(comp.isReady(), qPrintable(comp.errorString()));
        std::unique_ptr<QObject> obj(comp.create());
        auto* tabItem = qobject_cast<QQuickItem*>(obj.get());
        QVERIFY(tabItem != nullptr);
        tabItem->setWidth(520);

        auto* compactOpt = tabItem->findChild<QQuickItem*>(QStringLiteral("composerCompactOption"));
        auto* classicOpt = tabItem->findChild<QQuickItem*>(QStringLiteral("composerClassicOption"));
        QVERIFY(compactOpt != nullptr && classicOpt != nullptr);
        QCOMPARE(compactOpt->property("selected").toBool(), true);
        QCOMPARE(classicOpt->property("selected").toBool(), false);

        QMetaObject::invokeMethod(classicOpt, "chosen");
        QCOMPARE(client.composerCompact(), false);
        QCOMPARE(compactOpt->property("selected").toBool(), false);
        QCOMPARE(classicOpt->property("selected").toBool(), true);

        QMetaObject::invokeMethod(compactOpt, "chosen");
        QCOMPARE(client.composerCompact(), true);
        QCOMPARE(compactOpt->property("selected").toBool(), true);
        QCOMPARE(classicOpt->property("selected").toBool(), false);

        {
            QSettings settings;
            settings.remove(QStringLiteral("settings/mapProvider"));
        }
        client.setMapProvider(QStringLiteral("invalid"));
        QCOMPARE(client.mapProvider(), QStringLiteral("google"));
        QVERIFY(client.mapUrlFor(QStringLiteral("google"), 10.776889, 106.700806).contains(QStringLiteral("google.com/maps")));
        QVERIFY(client.mapUrlFor(QStringLiteral("apple"), 10.776889, 106.700806, QStringLiteral("Saigon")).contains(QStringLiteral("maps.apple.com")));
        QVERIFY(client.mapUrlFor(QStringLiteral("osm"), 10.776889, 106.700806).contains(QStringLiteral("openstreetmap.org")));
        QVERIFY(client.mapUrlFor(QStringLiteral("here"), 10.776889, 106.700806).contains(QStringLiteral("share.here.com")));
        QVERIFY(client.mapUrlFor(QStringLiteral("waze"), 10.776889, 106.700806).contains(QStringLiteral("waze.com")));
        QVERIFY(client.mapUrlFor(QStringLiteral("vietmap"), 10.776889, 106.700806).contains(QStringLiteral("tools.vietmap.vn/live/?cp=10.776889,106.700806")));
        auto* mapCombo = tabItem->findChild<QQuickItem*>(QStringLiteral("mapProviderCombo"));
        QVERIFY(mapCombo != nullptr);
        QCOMPARE(mapCombo->property("currentIndex").toInt(), 0);
        client.setMapProvider(QStringLiteral("vietmap"));
        QCOMPARE(client.mapProvider(), QStringLiteral("vietmap"));
        QCOMPARE(mapCombo->property("currentIndex").toInt(), 5);
        client.setMapProvider(QStringLiteral("google"));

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
        QCOMPARE(link.messageType, QString("link"));
        QCOMPARE(link.text, QString("Fixture page"));
        QCOMPARE(link.href, QString("https://example.org/a"));
        QCOMPARE(link.mediaUrl, QString("https://example.org/t.jpg"));
        QCOMPARE(link.extra.value("domain").toString(), QString("example.org"));
        QCOMPARE(link.extra.value("desc").toString(), QString("About the fixture"));

        auto call = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calltime"}, {"title", "sendBubbleMessage"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 1}, {"duration", 125}, {"isCaller", 1}})}}), false);
        QCOMPARE(call.messageType, QString("call"));
        QVERIFY(call.extra.value("video").toBool());
        QVERIFY(call.extra.value("outgoing").toBool());
        QVERIFY(!call.extra.value("missed").toBool());
        QCOMPARE(call.extra.value("seconds").toInt(), 125);
        QVERIFY(!call.text.contains("sendBubbleMessage"));
        auto missed = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.misscall"}, {"title", "Missed call"}, {"description", ""}, {"href", ""},
            {"thumb", ""}, {"params", params({{"calltype", 0}, {"duration", 0}, {"isCaller", 0}, {"reason", 2}})}}), false);
        QCOMPARE(missed.messageType, QString("call"));
        QVERIFY(missed.extra.value("missed").toBool());
        QVERIFY(!missed.extra.value("video").toBool());

        auto calling = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.calling"}, {"title", "Cuộc gọi đi"}, {"description", "Cuộc gọi đi"}, {"href", ""},
            {"thumb", ""}, {"duration", 14}, {"params", "{}"}}), false);
        QCOMPARE(calling.messageType, QString("call"));
        QVERIFY(calling.extra.value("outgoing").toBool());
        QVERIFY(!calling.extra.value("missed").toBool());
        QCOMPARE(calling.extra.value("seconds").toInt(), 14);

        auto receiveCall = client.toMessageItemForTesting(base("chat.recommended", QJsonObject{
            {"action", "recommened.receivecall"}, {"title", "Cuộc gọi đến"}, {"description", "Cuộc gọi đến"}, {"href", ""},
            {"thumb", ""}, {"params", "{\"isEnableCallback\":1}"}}), false);
        QCOMPARE(receiveCall.messageType, QString("call"));
        QVERIFY(!receiveCall.extra.value("outgoing").toBool());
        QVERIFY(!receiveCall.extra.value("missed").toBool());

        auto voice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.aac"}, {"thumb", ""},
            {"params", params({{"duration", 12672}, {"fileSize", 1000}, {"m4a", ""}})}}), false);
        QCOMPARE(voice.messageType, QString("voice"));
        QCOMPARE(voice.href, QString("https://example.org/v.aac"));
        QCOMPARE(voice.extra.value("durationMs").toLongLong(), 12672);

        auto phoneVoice = client.toMessageItemForTesting(base("chat.voice", QJsonObject{
            {"action", ""}, {"title", ""}, {"description", ""}, {"href", "https://example.org/v.amr"}, {"thumb", ""},
            {"params", params({{"duration", 3000}, {"m4a", "https://example.org/v.aac"}})}}), false);
        QCOMPARE(phoneVoice.href, QString("https://example.org/v.aac"));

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
        QCOMPARE(poll.messageType, QString("poll"));
        QCOMPARE(poll.pollData.value("poll_id").toLongLong(), 4242);
        pollMsg["content"] = QJsonObject{{"action", "vote"}, {"params", params({{"pollId", 4242}})}};
        const auto pollEvent = client.toMessageItemForTesting(pollMsg, true);
        QCOMPARE(pollEvent.messageType, QString("poll"));
        QCOMPARE(pollEvent.extra.value("pollEvent").toString(), QString("vote"));

        QJsonObject mentionMsg = base("webchat", QString("@Fixture hi"));
        mentionMsg["idTo"] = "g-fixture";
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-peer2"}, {"pos", 0}, {"len", 8}, {"type", 0}}};
        auto mention = client.toMessageItemForTesting(mentionMsg, true);
        QCOMPARE(mention.mentions.size(), 1);
        const QString html = MessageModel::linkify(mention.text, mention.mentions);
        QVERIFY(html.contains("zalos-mention:u-peer2"));
        QVERIFY(html.contains("@Fixture"));
        QVERIFY(html.endsWith(" hi"));
        mentionMsg["mentions"] = QJsonArray{QJsonObject{{"uid", "u-x"}, {"pos", 5}, {"len", 99}}};
        QCOMPARE(client.toMessageItemForTesting(mentionMsg, true).mentions.size(), 0);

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

    void testSharedItemsAndPollDetail() {
        MessageModel model;
        MessageItem photo; photo.id = "1"; photo.messageType = "image"; photo.mediaUrl = "https://example.org/p.jpg"; photo.ts = 1;
        MessageItem file; file.id = "2"; file.messageType = "file"; file.text = "a.pdf"; file.href = "https://example.org/a.pdf"; file.ts = 2;
        MessageItem text; text.id = "3"; text.text = "see https://example.org/x."; text.ts = 3;
        MessageItem poll; poll.id = "4"; poll.messageType = "poll"; poll.pollData = {{"poll_id", 7}}; poll.ts = 4;
        model.mergeMessages("c", {photo, file, text, poll});
        model.loadConversation("c");
        QCOMPARE(model.sharedItems("media").size(), 1);
        QCOMPARE(model.sharedItems("file").value(0).toMap().value("title").toString(), QString("a.pdf"));
        QCOMPARE(model.sharedItems("link").value(0).toMap().value("url").toString(), QString("https://example.org/x"));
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
        QCOMPARE(styled.extra.value("styles").toList().size(), 1);

        const MessageItem gif = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "g1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.gif"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"thumb", "https://example.com/t.jpg"}, {"href", "https://example.com/a.gif"},
                                    {"params", "{\"width\":200,\"height\":200}"}}}}, false);
        QCOMPARE(gif.mediaUrl, QString("https://example.com/t.jpg"));
        QCOMPARE(gif.extra.value("animatedUrl").toString(), QString("https://example.com/a.gif"));
        const MessageItem photo = client.toMessageItemForTesting(QJsonObject{
            {"msgId", "p1"}, {"uidFrom", "u-a"}, {"idTo", "u-me"}, {"msgType", "chat.photo"}, {"ts", "1700000000000"},
            {"content", QJsonObject{{"thumb", "https://example.com/t.jpg"}, {"href", "https://example.com/o.jpg"}}}}, false);
        QVERIFY(!photo.extra.contains("animatedUrl"));

        MessageModel model;
        auto tile = [](const QString& id, const QString& type, qint64 ts, const QString& sender = "u-a") {
            MessageItem m;
            m.id = id; m.messageType = type; m.ts = ts; m.senderId = sender; m.mediaUrl = "https://example.com/" + id;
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
        QCOMPARE(client.currentUnreadReactionCount(), 0);

        client.handleReactionsForTesting(QJsonArray{react("9901", "/-heart", 5, "ev-1"),
                                                    react("9902", "/-heart", 5, "ev-2")}, false, true);
        QCOMPARE(client.currentUnreadReactionCount(), 1);
        QCOMPARE(client.nextUnreadReactionMsgId(), QStringLiteral("9901"));
        QVERIFY(!client.currentUnreadReactionIcon().isEmpty());

        client.handleReactionsForTesting(QJsonArray{react("9901", "/-heart", 5, "ev-1")}, false, false);
        client.handleReactionsForTesting(QJsonArray{react("9901", "/-strong", 3, "ev-3")}, false, false);
        QCOMPARE(client.currentUnreadReactionCount(), 1);

        client.handleReactionsForTesting(QJsonArray{react("9901", "", -1, "ev-4")}, false, true);
        QCOMPARE(client.currentUnreadReactionCount(), 0);

        client.handleReactionsForTesting(QJsonArray{react("9901", "/-heart", 5, "ev-5")}, false, false);
        QCOMPARE(client.currentUnreadReactionCount(), 1);
        client.markReactionsSeen("9901");
        QCOMPARE(client.currentUnreadReactionCount(), 0);
        QVERIFY(client.offlineStore()->unreadReactionsOf("u-rx-peer").isEmpty());

        client.handleReactionsForTesting(QJsonArray{react("9901", "/-heart", 5, "ev-6")}, false, false);
        QCOMPARE(client.currentUnreadReactionCount(), 1);
        QCOMPARE(client.offlineStore()->messageText("9901"), QStringLiteral("fixture own words"));
        client.markReactionsSeen("9901");

        QJsonObject cliReact{
            {"uidFrom", "u-rx-peer"}, {"idTo", "u-rx-owner"}, {"msgId", "ev-cli-1"}, {"ts", QString::number(now)},
            {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3},
                                    {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "0"}, {"cMsgID", "9901"}}}}}}
        };
        client.handleReactionsForTesting(QJsonArray{cliReact}, false, true);
        QCOMPARE(client.currentUnreadReactionCount(), 1);
        QCOMPARE(client.nextUnreadReactionMsgId(), QStringLiteral("9901"));
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("reaction:u-rx-peer:9901")), 2);
        client.markReactionsSeen("9901");

        client.handleReactionsForTesting(QJsonArray{react("8456208657318", ":>", 0, "ev-uncached-1")}, false, true);
        QCOMPARE(client.currentUnreadReactionCount(), 1);
        QCOMPARE(client.nextUnreadReactionMsgId(), QStringLiteral("8456208657318"));
        QCOMPARE(client.notificationsForTesting()->shownForTesting(QStringLiteral("reaction:u-rx-peer:8456208657318")), 1);
        client.markReactionsSeen("8456208657318");

        client.handleReactionsForTesting(QJsonArray{react("9901", "/-heart", 5, "ev-7")}, false, false);
        client.offlineStore()->deleteMessage("9901");
        QVERIFY(client.offlineStore()->unreadReactionsOf("u-rx-peer").isEmpty());
        QVERIFY(client.offlineStore()->messageText("9901").isEmpty());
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

    void testChatBackgroundModes() {
        {
            QSettings settings;
            settings.remove("settings/chatBackgroundMode");
            settings.remove("settings/chatBackgroundImage");
            settings.remove("settings/useAvatarAsChatBackground");
            settings.setValue("settings/chatBackgroundMode", "background");
        }
        ZaloClient client;
        QCOMPARE(client.chatBackgroundMode(), QString("none"));
        QCOMPARE(client.currentConversationBackground(), QString());

        QCOMPARE(ZaloClient::backgroundOf({{"cover", "https://x/cover.jpg"},
                                           {"bgavatar", "https://x/bg.jpg"}}),
                 QString("https://x/cover.jpg"));
        QCOMPARE(ZaloClient::backgroundOf({{"avatar", "https://x/av.jpg"},
                                           {"bgavatar", "https://x/bg.jpg"}}),
                 QString("https://x/bg.jpg"));
        QCOMPARE(ZaloClient::backgroundOf({{"avt", "https://x/avt.jpg"},
                                           {"fullAvt", "https://x/full.jpg"}}),
                 QString("https://x/full.jpg"));
        QCOMPARE(ZaloClient::backgroundOf({{"avatar", "https://x/av.jpg"}}),
                 QString("https://cover-talk.zadn.vn/default"));

        QSignalSpy bgSpy(&client, &ZaloClient::currentConversationBackgroundChanged);
        client.setGroupForTesting("grp-1", "Nh\u1ed3m th\u1eed", "https://x/group_av.jpg");
        client.setUserForTesting("u-peer-2", "B\u1ea1n th\u1eed", "https://x/peer2_av.jpg");
        client.selectConversation("grp-1", "Nh\u1ee9m th\u1eed", "https://x/group_av.jpg");
        QCOMPARE(client.currentConversationBackground(), QString());
        const int spyBeforeMode = bgSpy.count();
        client.setChatBackgroundMode("avatar");
        QCOMPARE(client.chatBackgroundMode(), QString("avatar"));
        QCOMPARE(client.currentConversationBackground(), QString("https://x/group_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 1);

        client.selectConversation("u-peer-2", QString(), QString());
        QCOMPARE(client.currentConversationBackground(), QString("https://x/peer2_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 2);

        client.openWelcomeScreen();
        QCOMPARE(client.currentConversationBackground(), QString());
        QCOMPARE(bgSpy.count(), spyBeforeMode + 3);

        client.selectConversation("grp-1", "Nh\u1ee9m th\u1eed", "https://x/group_av.jpg");
        QCOMPARE(client.currentConversationBackground(), QString("https://x/group_av.jpg"));
        QCOMPARE(bgSpy.count(), spyBeforeMode + 4);

        client.setChatBackgroundMode("wallpaper");
        QCOMPARE(client.chatBackgroundMode(), QString("none"));
        QCOMPARE(client.currentConversationBackground(), QString());

        QTemporaryFile source;
        source.setFileTemplate(QDir::tempPath() + QStringLiteral("/zalos_bg_XXXXXX.png"));
        QVERIFY(source.open());
        source.write("fake-image-bytes");
        source.flush();

        client.setChatBackgroundImage(QUrl::fromLocalFile(source.fileName()).toString());
        QCOMPARE(client.chatBackgroundMode(), QString("custom"));
        QVERIFY(!client.chatBackgroundImage().isEmpty());
        QVERIFY(QFileInfo::exists(client.chatBackgroundImage()));
        QVERIFY(client.currentConversationBackground().startsWith(QStringLiteral("file://")));
        const QString firstCopy = client.chatBackgroundImage();
        const QString firstUrl = client.currentConversationBackground();
        QTest::qWait(2);
        client.setChatBackgroundImage(QUrl::fromLocalFile(source.fileName()).toString());
        QVERIFY(client.currentConversationBackground() != firstUrl);
        QVERIFY(!QFileInfo::exists(firstCopy));
        QVERIFY(QFileInfo::exists(client.chatBackgroundImage()));

        client.clearChatBackgroundImage();
        QCOMPARE(client.chatBackgroundMode(), QString("none"));
        QVERIFY(client.chatBackgroundImage().isEmpty());
        QCOMPARE(client.currentConversationBackground(), QString());

        {
            QSettings legacySettings;
            legacySettings.setValue("settings/useAvatarAsChatBackground", true);
            legacySettings.setValue("settings/chatBackgroundMode", "none");
        }
        {
            ZaloClient clientNone;
            QCOMPARE(clientNone.chatBackgroundMode(), QString("none"));
            QSettings legacySettings;
            QVERIFY(!legacySettings.contains("settings/useAvatarAsChatBackground"));
        }

        QSettings settings;
        settings.remove("settings/chatBackgroundMode");
        settings.remove("settings/chatBackgroundImage");
        settings.remove("settings/useAvatarAsChatBackground");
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
        client.sendMessage("gửi rồi");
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
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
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

    void testMessageSchedulerSplit() {
        using Zalos::Core::Network::MessageScheduler;
        MessageScheduler scheduler;
        bool ready = false;
        QStringList sent;
        std::function<void(bool, const QString&)> pendingDone;
        scheduler.setReadyCheck([&ready]() { return ready; });
        scheduler.setSender([&](const QString& convId, bool, const QString& text, std::function<void(bool, const QString&)> done) {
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
            s1.setSender([](const QString&, bool, const QString&, std::function<void(bool, const QString&)>) {});
            QVERIFY(s1.schedule("c1", false, "in-flight", at));
            s1.runDue(at + 1);
        }
        {
            MessageScheduler s2;
            s2.setAccount(QStringLiteral("u-sched-crash"));
            int resent = 0;
            s2.setReadyCheck([]() { return true; });
            s2.setSender([&](const QString&, bool, const QString&, std::function<void(bool, const QString&)>) { ++resent; });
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
            s3.setSender([&](const QString&, bool, const QString&, std::function<void(bool, const QString&)> done) { inFlight = done; });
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

    void testIconProviderAntialiases() {
        Zalos::Core::Platform::IconImageProvider provider;
        const QString check = "M9 16.17L4.83 12l-1.42 1.41L9 19 21 7l-1.41-1.41z";
        QSize size;
        const QImage img = provider.requestImage(
            "f/" + QString::fromLatin1(QUrl::toPercentEncoding("#0068ff")) + "/" + QString::fromLatin1(QUrl::toPercentEncoding(check)),
            &size, QSize(36, 36));
        QCOMPARE(size, QSize(36, 36));
        int opaque = 0, partial = 0;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) {
                const int a = qAlpha(img.pixel(x, y));
                if (a == 255) ++opaque;
                else if (a > 0) ++partial;
            }
        QVERIFY(opaque > 20);
        QVERIFY(partial > 10);
        QVERIFY(Zalos::Core::Platform::IconImageProvider::svgFor(false, QColor("#123456"), check).contains("stroke=\"#123456\""));
        QVERIFY(!provider.requestImage("f/x/", &size, QSize(16, 16)).isNull());
    }

    void testAuthenticUserAccountSessionAndResponsiveLayout() {
        ZaloClient client;
        client.setComposerCompact(false);

        client.logout();
        QCOMPARE(client.isLoggedIn(), false);
        QCOMPARE(client.currentUserName(), QString(""));
        QCOMPARE(client.conversationModel()->rowCount(), 0);
        QCOMPARE(client.messageModel()->rowCount(), 0);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto makeConv = [&](const QString& id, const QString& name, bool pinned, qint64 ts, bool group, int members) {
            ConversationItem item;
            item.id = id;
            item.name = name;
            item.isPinned = pinned;
            item.lastTs = ts;
            item.isGroup = group;
            item.memberCount = members;
            item.lastMessage = "test";
            return item;
        };
        auto* convModel = client.conversationModel();
        convModel->setCategoryFilter("");
        convModel->upsertConversation(makeConv("u-old", "Fixture Old", false, now - 3600000, false, 0));
        convModel->upsertConversation(makeConv("u-new", "Fixture New", false, now - 60000, false, 0));
        convModel->upsertConversation(makeConv("g-pin", "Fixture Group", true, now - 86400000, true, 12));
        QCOMPARE(convModel->rowCount(), 3);
        QCOMPARE(convModel->data(convModel->index(0), ConversationModel::IdRole).toString(), QString("g-pin"));
        QCOMPARE(convModel->data(convModel->index(1), ConversationModel::IdRole).toString(), QString("u-new"));
        QCOMPARE(convModel->data(convModel->index(2), ConversationModel::IdRole).toString(), QString("u-old"));

        convModel->recordMessage("u-old", "hi", "", now, true);
        QCOMPARE(convModel->data(convModel->index(1), ConversationModel::IdRole).toString(), QString("u-old"));
        QCOMPARE(convModel->totalUnreadCount(), 1);
        convModel->setCategoryFilter("unread");
        QCOMPARE(convModel->rowCount(), 1);
        convModel->setCategoryFilter("");

        MessageItem m1; m1.id = "2"; m1.ts = now; m1.text = "second";
        MessageItem m2; m2.id = "1"; m2.ts = now - 1000; m2.text = "first";
        client.selectConversation("u-new", "Fixture New", "");
        client.messageModel()->mergeMessages("u-new", {m1, m2, m1});
        QCOMPARE(client.messageModel()->rowCount(), 2);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::TextRole).toString(), QString("first"));

        auto* msgModel = client.messageModel();
        msgModel->setReaction("u-new", "1", QString::fromUtf8("❤️👍 2"));
        QCOMPARE(msgModel->data(msgModel->index(0), MessageModel::ReactionRole).toString(), QString::fromUtf8("❤️👍 2"));
        MessageItem mine; mine.id = "3"; mine.ts = now + 1000; mine.text = "mine"; mine.isMine = true; mine.status = "sent";
        msgModel->mergeMessages("u-new", {mine});
        msgModel->markSeenUpTo("u-new", "3");
        QCOMPARE(msgModel->data(msgModel->index(2), MessageModel::StatusRole).toString(), QString("seen"));
        msgModel->markRecalled("u-new", "2", "recalled");
        QCOMPARE(msgModel->data(msgModel->index(1), MessageModel::IsRecalledRole).toBool(), true);
        QCOMPARE(msgModel->data(msgModel->index(1), MessageModel::TextRole).toString(), QString("recalled"));

        convModel->setTyping("u-old", true);
        convModel->setTag("g-pin", "Fixture Tag", "#2563EB");
        convModel->setOnlineIds({"u-new"});
        QCOMPARE(convModel->data(convModel->index(0), ConversationModel::TagRole).toString(), QString("Fixture Tag"));

        ContactItem invite; invite.id = "inv-1"; invite.name = "Fixture Request"; invite.category = "invites";
        invite.subtitle = "hello";
        ContactItem friendItem; friendItem.id = "f-1"; friendItem.name = "Fixture Friend";
        client.contactModel()->setContacts({invite, friendItem});
        QCOMPARE(client.contactModel()->inviteCount(), 1);
        QCOMPARE(client.contactModel()->friendCount(), 1);

        client.setLoggedInForTesting(true);
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        QQmlApplicationEngine engine;
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        engine.rootContext()->setContextProperty("zaloClient", &client);
        engine.rootContext()->setContextProperty("themeManager", &themeMgr);
        engine.rootContext()->setContextProperty("trayController", &trayCtrl);
        loadMainWindow(engine);
        auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);

        std::function<int(QQuickItem*)> countItems = [&](QQuickItem* item) {
            int n = 1;
            for (QQuickItem* c : item->childItems()) n += countItems(c);
            return n;
        };
        auto itemCount = [&]() { return countItems(window->contentItem()); };
        {
            QQmlComponent probe(&engine);
            probe.setData("import QtQuick\nimport Zalos\nQtObject { property var c: ZaloClient }", QUrl());
            std::unique_ptr<QObject> o(probe.create());
            QVERIFY2(o, qPrintable(probe.errorString()));
            QCOMPARE(o->property("c").value<QObject*>(), static_cast<QObject*>(&client));
        }
        const int closedItems = itemCount();
        client.ui()->setShowSettingsModal(true);
        QTest::qWait(100);
        const int openItems = itemCount();
        client.ui()->setShowSettingsModal(false);
        QTest::qWait(100);
        QVERIFY2(openItems > closedItems + 50, "settings must be created on open");
        QVERIFY2(itemCount() < openItems, "settings must be destroyed on close");
        window->resize(1040, 760);
        for (const QString& tab : {QStringLiteral("general"), QStringLiteral("storage"), QStringLiteral("about"), QStringLiteral("chat")}) {
            client.openSettings(tab);
            TestSupport::waitForUiSettled(window, 400);
            window->grabWindow().save(QStringLiteral(ZALOS_BUILD_DIR "/ui_settings_%1.png").arg(tab));
            client.ui()->setShowSettingsModal(false);
            QTest::qWait(100);
        }

        QCOMPARE(client.ui()->showConversationInfo(), false);
        QCOMPARE(window->findChild<QQuickItem*>("conversationInfoPanel"), nullptr);
        client.ui()->setShowConversationInfo(true);
        QTest::qWait(100);
        QVERIFY(window->findChild<QQuickItem*>("conversationInfoPanel") != nullptr);
        client.ui()->setShowConversationInfo(false);
        QTest::qWait(100);
        QCOMPARE(window->findChild<QQuickItem*>("conversationInfoPanel"), nullptr);

        QVERIFY(window->minimumWidth() <= 360);
        QVERIFY(window->minimumHeight() <= 420);
        const QList<QSize> sizes{{1920, 1080}, {960, 1080}, {1280, 720}, {640, 480}, {480, 1040}, {480, 540},
                                 {360, 720}, {360, 420}};
        auto visibleItem = [&](const char* name) {
            auto* item = window->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item && item->isVisible();
        };
        auto rightEdge = [&](const char* name) {
            auto* item = window->findChild<QQuickItem*>(QString::fromLatin1(name));
            return item ? item->mapToScene(QPointF(item->width(), 0)).x() : -1.0;
        };
        for (const QSize& size : sizes) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            QCOMPARE(window->size(), size);
            auto* list = window->findChild<QQuickItem*>("messageList");
            auto* composer = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(list != nullptr && composer != nullptr);
            const bool compact = size.width() < 720;
            const QString where = QStringLiteral("%1x%2 list %3 composer %4")
                                      .arg(size.width()).arg(size.height()).arg(list->width()).arg(composer->height());
            QVERIFY2(visibleItem("navigationRail") == !compact, qPrintable(where));
            if (compact) QVERIFY2(visibleItem("headerMoreButton"), qPrintable(where));
            auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
            QVERIFY(chatArea != nullptr);
            const bool composerOverflow = chatArea->property("composerOverflow").toBool();
            QVERIFY2(visibleItem("composerMoreButton") == composerOverflow, qPrintable(where));
            if (size.width() < 480) QVERIFY2(composerOverflow, qPrintable(where));
            if (size.width() >= 1280) QVERIFY2(!composerOverflow, qPrintable(where));
            QVERIFY2(visibleItem("headerMoreButton") == chatArea->property("headerOverflow").toBool(), qPrintable(where));
            if (compact) {
                QVERIFY2(list->width() >= size.width() - 1, qPrintable(where));
                QVERIFY2(rightEdge("headerMoreButton") <= size.width(), qPrintable(where));
            }
            if (size.width() < 480) QVERIFY2(rightEdge("composerMoreButton") <= size.width(), qPrintable(where));
            if (size.height() < 600) QVERIFY2(composer->height() < 130, qPrintable(where));
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_%1x%2.png").arg(size.width()).arg(size.height()));
        }

        const int rowsBeforeList = client.messageModel()->rowCount();
        client.openWelcomeScreen();
        for (const QSize& size : {QSize(480, 1040), QSize(480, 540)}) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY(visibleItem("navigationRail"));
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_list_%1x%2.png").arg(size.width()).arg(size.height()));
        }
        client.selectConversation("u-new", "Fixture New", "");
        QTest::qWait(100);
        QCOMPARE(client.messageModel()->rowCount(), rowsBeforeList);

        window->resize(480, 540);
        TestSupport::waitForUiSettled(window, 250);
        client.ui()->setShowConversationInfo(true);
        QTest::qWait(100);
        QTest::mouseClick(window, Qt::BackButton, {}, QPoint(240, 300));
        QTest::qWait(100);
        QVERIFY(!client.ui()->showConversationInfo());
        QCOMPARE(client.currentConversationId(), QString("u-new"));
        QTest::mouseClick(window, Qt::BackButton, {}, QPoint(240, 300));
        QTest::qWait(100);
        QVERIFY(client.currentConversationId().isEmpty());
        client.selectConversation("u-new", "Fixture New", "");
        QTest::qWait(100);
        QCOMPARE(client.messageModel()->rowCount(), rowsBeforeList);
        window->resize(1280, 720);
        QTest::qWait(100);

        convModel->recordMessage("u-old", "fixture unread", "", now + 2000, true);
        QVERIFY(convModel->conversation("u-old").unreadCount > 0);
        client.markConversationRead("u-old");
        QCOMPARE(convModel->conversation("u-old").unreadCount, 0);
        convModel->recordMessage("g-pin", "fixture mention", "", now + 3000, true, true);
        QVERIFY(convModel->conversation("g-pin").hasUnreadMention);
        QVERIFY(client.markAllConversationsRead() >= 1);
        QCOMPARE(convModel->totalUnreadCount(), 0);

        QCOMPARE(client.copyMessages({"1", "3"}), QString("first\nmine"));
        QVERIFY(!client.canModerateCurrent());
        client.openForwardModalMulti({"3", "1"});
        QCOMPARE(client.ui()->forwardMode(), QString("messages"));
        QVERIFY(client.ui()->showForwardModal());
        client.ui()->closeForwardModal();
        {
            MessageItem call; call.id = "9960"; call.ts = now + 4000; call.messageType = "call"; call.text = "Fixture call";
            MessageItem sticker; sticker.id = "9961"; sticker.ts = now + 5000; sticker.messageType = "sticker";
            sticker.mediaUrl = "https://example.invalid/s.png";
            client.messageModel()->mergeMessages("u-new", {call, sticker});
            QSignalSpy notices(&client, &ZaloClient::notice);
            QCOMPARE(client.copyMessages({"1", "9960"}), QString("first"));
            client.openForwardModal("9960", "Fixture call");
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModal("9961", QString());
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModalMulti({"9960", "9961"});
            QVERIFY(!client.ui()->showForwardModal());
            client.openForwardModalMulti({"9960", "1"});
            QVERIFY(client.ui()->showForwardModal());
            QCOMPARE(client.ui()->forwardSourceMsgId(), QString("1"));
            client.ui()->closeForwardModal();
            QCOMPARE(notices.count(), 4);
        }
        {
            MessageItem a; a.id = "9970"; a.ts = now - 600000; a.messageType = "image"; a.mediaUrl = "https://example.invalid/1.jpg";
            a.senderId = "u-album"; a.extra.insert("groupLayoutId", "L1");
            MessageItem b = a; b.id = "9971"; b.ts = now; b.mediaUrl = "https://example.invalid/2.jpg";
            MessageItem c = a; c.id = "9972"; c.ts = now + 1000; c.mediaUrl = "https://example.invalid/3.jpg"; c.extra.insert("groupLayoutId", "L2");
            MessageModel albums;
            albums.loadConversation("album-fixture");
            albums.mergeMessages("album-fixture", {a, b, c});
            QCOMPARE(albums.rowCount(), 3);
            QVERIFY(albums.data(albums.index(1), MessageModel::InMediaRunRole).toBool());
            QVERIFY(!albums.data(albums.index(2), MessageModel::InMediaRunRole).toBool());
        }

        client.setScrollAnchor("u-old", "fixture-anchor");
        QCOMPARE(client.scrollAnchor("u-old"), QString("fixture-anchor"));
        client.setScrollAnchor("u-old", "");
        QVERIFY(client.scrollAnchor("u-old").isEmpty());
        QTemporaryDir downloadsDir;
        client.setDownloadDirectory(QUrl::fromLocalFile(downloadsDir.path()).toString());
        QCOMPARE(client.downloadDirectory(), downloadsDir.path());
        client.setDownloadDirectory(QString());
        QVERIFY(client.downloadDirectory().endsWith(QStringLiteral("Zalos")));
        QVERIFY(!UpdateController::updateCheckDue(100000, 0, 0, true));
        QVERIFY(UpdateController::updateCheckDue(100000, 0, 1, true));
        QVERIFY(!UpdateController::updateCheckDue(100000, 0, 1, false));
        QVERIFY(UpdateController::updateCheckDue(100000, 0, 24, false));
        QVERIFY(!UpdateController::updateCheckDue(100000, 100000 - 3600, 24, true));
        QVERIFY(UpdateController::updateCheckDue(100000 + 86400, 100000, 24, false));
        QVERIFY(!UpdateController::updateCheckDue(100000 + 86400, 100000, 168, false));
        QVERIFY(!UpdateController::updateBannerDue(false, false, false, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QVERIFY(!UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QStringLiteral("v9.9.9"), 1000, 1000 + 3600));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.9"), QStringLiteral("v9.9.9"), 1000, 1000 + 3 * 86400));
        QVERIFY(UpdateController::updateBannerDue(true, false, false, QStringLiteral("v9.9.10"), QStringLiteral("v9.9.9"), 1000, 1000 + 3600));
        QVERIFY(UpdateController::updateBannerDue(false, true, false, QString(), QString(), 0, 1000));
        QVERIFY(!UpdateController::updateBannerDue(true, true, true, QStringLiteral("v9.9.9"), QString(), 0, 1000));
        QCOMPARE(UpdateController::whatsNewFor(QString(), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.3.3"), QStringLiteral("1.3.4")), QStringLiteral("1.3.4"));
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.3.4"), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::whatsNewFor(QStringLiteral("1.4.0"), QStringLiteral("1.3.4")), QString());
        QCOMPARE(UpdateController::releaseNotesText(QStringLiteral("## Fixed\r\n\r\n\r\n- **Fixture** item with [link](https://example.invalid)\n* `code` <b>tag</b>\n---\n")),
                 QStringLiteral("Fixed\n\n• Fixture item with link\n• code tag"));
        QVERIFY(UpdateController::releaseNotesText(QString(5000, QLatin1Char('a'))).size() <= 4001);
        QCOMPARE(WindowFrame::platformFor({}, true, true), QByteArray("wayland;xcb"));
        QCOMPARE(WindowFrame::platformFor({}, false, true), QByteArray("xcb"));
        QVERIFY(WindowFrame::platformFor({}, false, false).isEmpty());
        QCOMPARE(WindowFrame::platformFor(QByteArray("wayland"), true, true), QByteArray("wayland"));
        const bool previousFrame = client.customWindowFrame();
        client.setCustomWindowFrame(!previousFrame);
        QVERIFY(client.windowFrameRestartRequired());
        QCOMPARE(WindowFrame::customFrameEnabled(), !previousFrame);
        client.setCustomWindowFrame(previousFrame);
        QVERIFY(!client.windowFrameRestartRequired());
        UpdateController* updates = client.updates();
        const int previousHours = updates->updateCheckHours();
        updates->setUpdateCheckHours(5);
        QCOMPARE(updates->updateCheckHours(), previousHours);
        updates->setUpdateCheckHours(0);
        QCOMPARE(updates->updateCheckHours(), 0);
        updates->setUpdateCheckHours(previousHours);
        auto* noFile = client.fileStateView(QStringLiteral("https://example.invalid/none.bin"));
        QVERIFY(!noFile->downloading());
        QVERIFY(noFile->path().isEmpty());
        QVERIFY(!noFile->hasLocalPath());
        QCOMPARE(noFile->size(), qint64(0));
        QCOMPARE(client.fileStateView(QStringLiteral("https://example.invalid/none.bin")), noFile);

        client.deleteConversationWithUndo("u-old");
        QVERIFY(!convModel->contains("u-old"));
        QCOMPARE(client.pendingDeleteConversation(), QString("u-old"));
        QTest::qWait(50);
        QVERIFY(visibleItem("undoDeleteBar"));
        client.undoDeleteConversation();
        QVERIFY(convModel->contains("u-old"));
        QVERIFY(client.pendingDeleteConversation().isEmpty());

        {
            Zalos::Core::Platform::SwipeBack swipe;
            QObject target;
            target.installEventFilter(&swipe);
            QSignalSpy swiped(&swipe, &Zalos::Core::Platform::SwipeBack::swipeBack);
            QPointingDevice pad(QStringLiteral("fixture touchpad"), 4242, QInputDevice::DeviceType::TouchPad,
                                QPointingDevice::PointerType::Finger,
                                QInputDevice::Capability::Position | QInputDevice::Capability::Scroll, 2, 0);
            auto send = [&](QPoint pixels, Qt::ScrollPhase phase, quint64 timestamp = 0) {
                QWheelEvent ev(QPointF(10, 10), QPointF(10, 10), pixels, pixels, Qt::NoButton, Qt::NoModifier, phase, false,
                               Qt::MouseEventSynthesizedBySystem, &pad);
                ev.setTimestamp(timestamp);
                QCoreApplication::sendEvent(&target, &ev);
            };
            send(QPoint(-10, 0), Qt::ScrollBegin);
            send(QPoint(-120, 2), Qt::ScrollUpdate);
            send(QPoint(-120, 1), Qt::ScrollUpdate);
            send(QPoint(-60, 0), Qt::ScrollUpdate);
            send(QPoint(0, 0), Qt::ScrollEnd);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, -10), Qt::ScrollBegin);
            send(QPoint(-120, 200), Qt::ScrollUpdate);
            send(QPoint(-120, 200), Qt::ScrollUpdate);
            send(QPoint(0, 0), Qt::ScrollEnd);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, 0), Qt::ScrollBegin, 100);
            for (quint64 t = 101; t <= 103; ++t) {
                send(QPoint(-60, 0), Qt::ScrollUpdate, t);
                send(QPoint(-100, 0), Qt::ScrollUpdate, t);
            }
            send(QPoint(0, 0), Qt::ScrollEnd, 104);
            QCOMPARE(swiped.count(), 1);
            send(QPoint(0, 0), Qt::ScrollBegin, 200);
            send(QPoint(-150, 0), Qt::ScrollUpdate, 201);
            send(QPoint(-150, 0), Qt::ScrollUpdate, 202);
            send(QPoint(0, 0), Qt::ScrollEnd, 203);
            QCOMPARE(swiped.count(), 2);
        }

        using Zalos::Core::Platform::SystemTrayController;
        QVERIFY(SystemTrayController::launcherDesktopFiles().contains(QStringLiteral("zalos.desktop")));
        QImage colour(4, 4, QImage::Format_ARGB32);
        colour.fill(QColor(0, 104, 255, 255));
        const QImage dim = SystemTrayController::dimmedImage(colour);
        QCOMPARE(qRed(dim.pixel(1, 1)), qBlue(dim.pixel(1, 1)));
        QVERIFY(qAlpha(dim.pixel(1, 1)) < 255);
        trayCtrl.setOffline(true);
        QVERIFY(!trayCtrl.offline());
        trayCtrl.setOffline(false);
        QVERIFY(!trayCtrl.offline());

        client.ui()->setShowConversationInfo(true);
        for (const QSize& size : sizes) {
            window->resize(size);
            TestSupport::waitForUiSettled(window, 250);
            auto* panel = window->findChild<QQuickItem*>("conversationInfoPanel");
            auto* list = window->findChild<QQuickItem*>("messageList");
            QVERIFY(panel != nullptr && list != nullptr);
            const QString where = QStringLiteral("%1x%2 panel %3 list %4 visible %5")
                                      .arg(size.width()).arg(size.height()).arg(panel->width()).arg(list->width())
                                      .arg(list->isVisible());
            if (size.width() < 720) {
                QVERIFY2(qAbs(panel->width() - size.width()) < 1.0, qPrintable(where));
                QVERIFY2(visibleItem("infoBackButton"), qPrintable(where));
            } else {
                QVERIFY2(panel->width() <= 280.5, qPrintable(where));
                QVERIFY2(list->isVisible() && list->width() > 200, qPrintable(where));
            }
            window->grabWindow().save(QString(ZALOS_BUILD_DIR "/test_chat_info_%1x%2.png").arg(size.width()).arg(size.height()));
        }
        client.ui()->setShowConversationInfo(false);

        window->resize(1280, 720);
        client.setCurrentNavigationTab("contacts");
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_contacts_tab.png");
        client.contactModel()->setCategoryFilter("invites");
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_contacts_invites.png");
        client.contactModel()->setCategoryFilter("friends");

        client.setCurrentNavigationTab("messages");
        auto accountMenu = window->findChild<QObject*>("accountMenu");
        if (accountMenu) {
            QMetaObject::invokeMethod(accountMenu, "open");
            TestSupport::waitForUiSettled(window, 200);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_settings_popup.png");
            QMetaObject::invokeMethod(accountMenu, "close");
        }
        QCOMPARE(client.showLabelFolders(), false);
        client.labels()->applyServer(QJsonObject{{"version", 1}, {"labelData", QJsonArray{
            QJsonObject{{"id", 1}, {"text", "Công việc"}, {"color", "#D91B1B"}, {"offset", 0}, {"conversations", QJsonArray{}}},
            QJsonObject{{"id", 2}, {"text", "Gia đình"}, {"color", "#4BC377"}, {"offset", 1}, {"conversations", QJsonArray{}}},
            QJsonObject{{"id", 3}, {"text", "Bạn bè"}, {"color", "#2F80ED"}, {"offset", 2}, {"conversations", QJsonArray{}}}}}});
        client.setShowLabelFolders(true);
        QCOMPARE(client.showLabelFolders(), true);
        QTest::qWait(150);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_rail_label_folders.png");
        client.setShowLabelFolders(false);

        client.setAppLanguage("en");
        QCOMPARE(client.appLanguage(), QString("en"));
        QTest::qWait(150);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_english.png");
        client.setAppLanguage("vi");
        QCOMPARE(client.appLanguage(), QString("vi"));

        client.setCurrentNavigationTab("messages");
        themeMgr.setThemeMode(0);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_light.png");
        themeMgr.setThemeMode(1);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_dark.png");

        auto chatArea = window->findChild<QQuickItem*>("chatArea");
        if (chatArea) {
            QCOMPARE(chatArea->property("isFormattingActive").toBool(), false);
            QCOMPARE(chatArea->property("isEditorExpanded").toBool(), false);

            chatArea->setProperty("isFormattingActive", true);
            TestSupport::waitForUiSettled(window, 200);
            QCOMPARE(chatArea->property("isFormattingActive").toBool(), true);
            QTest::qWait(150);
            auto formatBar = window->findChild<QQuickItem*>("formatToolbar");
            QVERIFY(formatBar != nullptr);
            QVERIFY2(formatBar->height() >= 30, qPrintable(QString::number(formatBar->height())));
            auto composer = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(composer != nullptr);
            QVERIFY2(composer->height() >= 32 + 1 + 34 + 2 * 18 + 32, qPrintable(QString::number(composer->height())));
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_rtf_toolbar.png");

            chatArea->setProperty("isEditorExpanded", true);
            TestSupport::waitForUiSettled(window, 200);
            QCOMPARE(chatArea->property("isEditorExpanded").toBool(), true);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_expanded_editor.png");

            chatArea->setProperty("isEditorExpanded", false);
            chatArea->setProperty("isFormattingActive", false);
            QTest::qWait(100);

            client.setComposerCompact(true);
            TestSupport::waitForUiSettled(window, 250);
            auto compactBox = window->findChild<QQuickItem*>("composerBox");
            QVERIFY(compactBox != nullptr);
            QVERIFY2(compactBox->height() <= 64, qPrintable(QString::number(compactBox->height())));
            auto compactInput = window->findChild<QQuickItem*>("msgInput");
            QVERIFY(compactInput != nullptr);
            const double oneLineHeight = compactBox->height();
            compactInput->setProperty("text", QStringLiteral("first line\nsecond line\nthird line\nfourth line"));
            TestSupport::waitForUiSettled(window, 250);
            QVERIFY2(compactBox->height() > oneLineHeight + 20,
                     qPrintable(QStringLiteral("compact box did not grow: %1 -> %2").arg(oneLineHeight).arg(compactBox->height())));
            compactInput->setProperty("text", QString());
            TestSupport::waitForUiSettled(window, 250);
            auto compactAttach = window->findChild<QQuickItem*>("composerAttachButton");
            QVERIFY(compactAttach != nullptr && compactAttach->isVisible());
            QVERIFY(window->findChild<QQuickItem*>("composerEmojiButton") != nullptr);
            themeMgr.setThemeMode(0);
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_light.png");
            themeMgr.setThemeMode(1);
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_dark.png");
            compactInput->forceActiveFocus();
            TestSupport::waitForUiSettled(window, 300);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_composer_new_focus.png");
            compactInput->setProperty("focus", false);
            QTest::qWait(100);
            themeMgr.setThemeMode(0);
            QTest::qWait(150);
            client.setComposerCompact(false);
            QTest::qWait(100);

            themeMgr.setThemeMode(0);
            const QString peer = client.currentConversationId();
            const QString nowTs = QString::number(QDateTime::currentMSecsSinceEpoch());
            QJsonObject q{{"msgId", "8801"}, {"cliMsgId", "21"}, {"uidFrom", peer}, {"idTo", "0"}, {"msgType", "webchat"},
                          {"content", QString::fromUtf8("Tin nhắn có trích dẫn")}, {"ts", nowTs},
                          {"quote", QJsonObject{{"ownerId", "u-other"}, {"globalMsgId", 1}, {"fromD", "Fixture A"},
                                                {"msg", QString::fromUtf8("Nội dung gốc được trích dẫn")}}}};
            emit client.apiClient()->session()->messagesReceived(QJsonArray{q}, false, false);
            client.setReplyTarget("8801");
            QVERIFY(client.scheduleMessage(QString::fromUtf8("Tin hẹn giờ"), QDateTime::currentMSecsSinceEpoch() + 3600000));
            QMetaObject::invokeMethod(chatArea, "openSearch");
            TestSupport::waitForUiSettled(window, 250);
            window->grabWindow().save(ZALOS_BUILD_DIR "/test_chat_reply_schedule.png");
            QMetaObject::invokeMethod(chatArea, "closeSearch");
            client.clearReplyTarget();
            for (const QVariant& v : client.scheduledMessages()) client.cancelScheduledMessage(v.toMap().value("id").toString());
            QTest::qWait(100);
        }

        auto* calls = client.calls();
        QSignalSpy incomingSpy(calls, &Zalos::Core::Call::CallBridge::incomingCall);
        calls->injectUiLineForTesting(R"({"type":"state","phase":"incoming","name":"Fixture Caller","avatar":"","text":"","since":0})");
        QCOMPARE(calls->phase(), QString("incoming"));
        QCOMPARE(calls->canAnswer(), true);
        QCOMPARE(incomingSpy.count(), 1);
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_call_incoming.png");
        const qint64 since = QDateTime::currentMSecsSinceEpoch() - 65000;
        calls->injectUiLineForTesting(QStringLiteral(R"({"type":"state","phase":"connected","name":"Fixture Caller","since":%1,"peerMuted":true})")
                                          .arg(since).toUtf8());
        QCOMPARE(calls->phase(), QString("connected"));
        QCOMPARE(calls->peerMuted(), true);
        TestSupport::waitForUiSettled(window, 1200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_call_connected.png");
        calls->injectUiLineForTesting(R"({"type":"close","text":""})");
        QCOMPARE(calls->phase(), QString("ended"));
        calls->hangup();
        QCOMPARE(calls->phase(), QString(""));

        client.setLoggedInForTesting(false);
        client.logout();
        TestSupport::waitForUiSettled(window, 200);
        window->grabWindow().save(ZALOS_BUILD_DIR "/test_qr_view.png");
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
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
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
            if (r.target.contains(QStringLiteral("/api/message/mforward"))) return TestSupport::jsonEnvelope(1);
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
            item.messageType = QStringLiteral("text");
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
        QSignalSpy notices(&client, &ZaloClient::notice);
        auto hasNotice = [&notices](const QString& fragment) {
            for (const QList<QVariant>& args : notices) {
                if (args.first().toString().contains(fragment)) return true;
            }
            return false;
        };
        client.forwardMessageToMany(targets, QStringLiteral("m-fwd-1"));
        QTRY_VERIFY_WITH_TIMEOUT(hasNotice(QStringLiteral("2/3")), 5000);
        QVERIFY(!hasNotice(QStringLiteral("3/3")));
        QCOMPARE(api.count(QStringLiteral("/api/message/sms")), 3);

        ZaloClient offline;
        QSignalSpy offlineNotices(&offline, &ZaloClient::notice);
        offline.selectConversation(QStringLiteral("u-fwd-src"), QStringLiteral("Fixture Source"), QString());
        offline.messageModel()->mergeMessages(QStringLiteral("u-fwd-src"), {sourceMessage()});
        offline.forwardMessageToMany(targets, QStringLiteral("m-fwd-1"));
        QVERIFY(offlineNotices.count() >= 1);
        QVERIFY(offlineNotices.last().first().toString().contains(QStringLiteral("0/3")));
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

    void testSearchFieldsClearButton() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));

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

        client.closeUserProfile();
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
        client.closeUserProfile();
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

    void testSidebarTagPillAndBadgesKeepTheirSize() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setConversationLabelStyle(QStringLiteral("pill"));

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

        std::function<void(QQuickItem*, const QString&, QList<QQuickItem*>&)> findVisual =
            [&](QQuickItem* node, const QString& name, QList<QQuickItem*>& out) {
                if (!node) return;
                if (node->objectName() == name && node->isVisible()) out.append(node);
                for (QQuickItem* child : node->childItems()) findVisual(child, name, out);
            };
        QList<QQuickItem*> pills;
        findVisual(window->contentItem(), QStringLiteral("convTagPill"), pills);
        QCOMPARE(pills.size(), 2);

        for (QQuickItem* pill : std::as_const(pills)) {
            QList<QQuickItem*> texts;
            findVisual(pill, QStringLiteral("convTagText"), texts);
            QCOMPARE(texts.size(), 1);
            auto* text = texts.first();
            const qreal natural = text->property("implicitWidth").toReal();
            QCOMPARE(text->property("textFormat").toInt(), int(Qt::PlainText));
            QVERIFY(pill->width() <= 96.0);
            QVERIFY(text->width() <= pill->width());
            if (natural + 8.0 <= 96.0) {
                QVERIFY2(pill->width() >= natural + 8.0 - 0.5,
                         qPrintable(QStringLiteral("pill %1 < text %2").arg(pill->width()).arg(natural)));
                QVERIFY(!text->property("truncated").toBool());
            } else {
                QCOMPARE(pill->width(), 96.0);
                QVERIFY(text->property("truncated").toBool());
            }
        }

        client.setConversationLabelStyle(QStringLiteral("icon"));
        QTest::qWait(50);
        QList<QQuickItem*> iconsNow, pillsNow;
        findVisual(window->contentItem(), QStringLiteral("convLabelIcon"), iconsNow);
        findVisual(window->contentItem(), QStringLiteral("convTagPill"), pillsNow);
        QCOMPARE(iconsNow.size(), 2);
        QCOMPARE(pillsNow.size(), 0);
        client.setConversationLabelStyle(QStringLiteral("pill"));
        QTest::qWait(50);

        QList<QQuickItem*> mentions, unread;
        findVisual(window->contentItem(), QStringLiteral("mentionBadge"), mentions);
        findVisual(window->contentItem(), QStringLiteral("convUnreadBadge"), unread);
        QCOMPARE(mentions.size(), 1);
        QCOMPARE(unread.size(), 1);
        QCOMPARE(mentions.first()->width(), 20.0);
        QCOMPARE(mentions.first()->height(), 20.0);
        QVERIFY(unread.first()->width() >= 20.0);
        QCOMPARE(unread.first()->height(), 20.0);
    }

    void testSettingsNavIconsAndLabelsAcrossScales() {
        ZaloClient client;
        ThemeManager themeMgr;
        SystemTrayController trayCtrl;
        themeMgr.setInterfaceScalePercent(100);
        client.setLoggedInForTesting(true);

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("avatar"), new AvatarImageProvider);
        engine.addImageProvider(QStringLiteral("media"), new AvatarImageProvider(false));
        engine.addImageProvider(QStringLiteral("icon"), new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath(QStringLiteral("qrc:/"));
        engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1040, 680);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 1040, 1000);
        const int origThemeMode = themeMgr.themeMode();
        themeMgr.setThemeMode(0);
        QVERIFY(themeMgr.borderColor().alpha() <= 0x1A);
        QVERIFY(themeMgr.dividerColor().alpha() <= 0x18);
        themeMgr.setThemeMode(origThemeMode);

        client.ui()->setProperty("showSettingsModal", true);

        std::function<void(QQuickItem*, const QString&, QList<QQuickItem*>&)> findVisual =
            [&](QQuickItem* node, const QString& name, QList<QQuickItem*>& out) {
                if (!node) return;
                if (node->objectName() == name && node->isVisible()) out.append(node);
                for (QQuickItem* child : node->childItems()) findVisual(child, name, out);
            };

        QList<QQuickItem*> icons;
        QList<QQuickItem*> labels;
        QTRY_COMPARE_WITH_TIMEOUT(([&]() {
            icons.clear();
            labels.clear();
            findVisual(window->contentItem(), QStringLiteral("settingsNavIcon"), icons);
            findVisual(window->contentItem(), QStringLiteral("settingsNavLabel"), labels);
            return icons.size();
        }()), 11, 2000);
        QCOMPARE(labels.size(), 11);

        for (const int pct : {100, 150, 80, 125, 110, 90, 100}) {
            themeMgr.setInterfaceScalePercent(pct);
            const qreal expectedPx = std::round(18.0 * pct / 100.0);
            QTRY_VERIFY_WITH_TIMEOUT(qAbs(icons.first()->width() - expectedPx) <= 1.0, 2000);
            QTest::qWait(20);

            icons.clear();
            labels.clear();
            findVisual(window->contentItem(), QStringLiteral("settingsNavIcon"), icons);
            findVisual(window->contentItem(), QStringLiteral("settingsNavLabel"), labels);
            QCOMPARE(icons.size(), 11);
            QCOMPARE(labels.size(), 11);

            for (QQuickItem* icon : std::as_const(icons)) {
                QVERIFY2(qAbs(icon->width() - icon->height()) <= 0.5,
                         qPrintable(QStringLiteral("scale=%1 icon %2x%3 stretched")
                                    .arg(pct).arg(icon->width()).arg(icon->height())));
                QVERIFY2(qAbs(icon->width() - expectedPx) <= 1.0,
                         qPrintable(QStringLiteral("scale=%1 icon width %2 != %3")
                                    .arg(pct).arg(icon->width()).arg(expectedPx)));
            }
            for (QQuickItem* label : std::as_const(labels)) {
                QVERIFY2(!label->property("truncated").toBool(),
                         qPrintable(QStringLiteral("scale=%1 nav label '%2' truncated (w=%3, imp=%4)")
                                    .arg(pct)
                                    .arg(label->property("text").toString())
                                    .arg(label->width())
                                    .arg(label->property("implicitWidth").toReal())));
            }
        }

        QList<QQuickItem*> borders;
        QList<QQuickItem*> rails;
        findVisual(window->contentItem(), QStringLiteral("settingsDialogBorder"), borders);
        findVisual(window->contentItem(), QStringLiteral("settingsNavRail"), rails);
        QCOMPARE(borders.size(), 1);
        QCOMPARE(rails.size(), 1);
        QVERIFY(rails.first()->mapToItem(borders.first(), QPointF(0, 0)).x() >= 1.0);

        window->resize(800, 600);
        QTRY_COMPARE_WITH_TIMEOUT(window->width(), 800, 1000);
        themeMgr.setInterfaceScalePercent(150);
        const qreal px150 = std::round(18.0 * 150 / 100.0);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(icons.first()->width() - px150) <= 1.0, 2000);
        QTest::qWait(20);
        icons.clear();
        labels.clear();
        findVisual(window->contentItem(), QStringLiteral("settingsNavIcon"), icons);
        findVisual(window->contentItem(), QStringLiteral("settingsNavLabel"), labels);
        QCOMPARE(icons.size(), 11);
        QCOMPARE(labels.size(), 11);
        for (QQuickItem* label : std::as_const(labels)) {
            QVERIFY2(!label->property("truncated").toBool(),
                     qPrintable(QStringLiteral("800px/150%% nav label '%1' truncated")
                                .arg(label->property("text").toString())));
        }

        themeMgr.setInterfaceScalePercent(100);
        client.ui()->setProperty("showSettingsModal", false);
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
        QCOMPARE(item1.messageType, QStringLiteral("system"));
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
        QCOMPARE(item2.messageType, QStringLiteral("system"));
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
        QCOMPARE(item3.messageType, QStringLiteral("system"));
        QCOMPARE(item3.text, QString::fromUtf8("Bạn vừa kết bạn với Andy Tran"));

        ZaloOfflineStore store;
        store.bindOwner(QStringLiteral("u-me"));
        store.clearCache();
        store.bindOwner(QStringLiteral("u-me"));
        Zalos::Core::Models::MessageItem stale;
        stale.id = QStringLiteral("m-fr-1");
        stale.senderId = QStringLiteral("u-andy");
        stale.messageType = QStringLiteral("text");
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
        QCOMPARE(reloaded.first().messageType, QStringLiteral("system"));
    }

    void testForwardDoubleSubmitSendsOnce() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        MessageItem source;
        source.id = QStringLiteral("fwd-guard-1");
        source.messageType = QStringLiteral("text");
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

    void testPhotoShareNoUrlLeak() {
        using Zalos::Core::Network::sanitizeMediaCaption;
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
        QCOMPARE(storedItem.messageType, QStringLiteral("image"));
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
        QCOMPARE(parsedPhoto.messageType, QStringLiteral("image"));
        QCOMPARE(parsedPhoto.text, QString());

        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Models::MessageModel;
        MessageModel model;
        MessageItem polluted1;
        polluted1.id = QStringLiteral("p-1");
        polluted1.senderId = QStringLiteral("u-peer");
        polluted1.messageType = QStringLiteral("image");
        polluted1.mediaUrl = cdnUrl;
        polluted1.href = cdnUrl;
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
        QCOMPARE(parsedPhonePhoto.messageType, QStringLiteral("image"));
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
        QVERIFY(!parsedQuote.quoteText.contains(QStringLiteral("/storage/emulated")));
        QVERIFY(parsedQuote.quoteText == QStringLiteral("[Hình ảnh]") || parsedQuote.quoteText == QStringLiteral("[Photo]"));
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

        composer.addMentionPick(QStringLiteral("u-1"), QStringLiteral("@An"));
        composer.addMentionPick(QStringLiteral("u-2"), QStringLiteral("@An"));
        const QVariantList picks = composer.collectMentions(QStringLiteral("@An hi @An"));
        QCOMPARE(picks.size(), 2);
        QCOMPARE(picks.at(0).toMap().value(QStringLiteral("uid")).toString(), QStringLiteral("u-1"));
        QCOMPARE(picks.at(0).toMap().value(QStringLiteral("pos")).toInt(), 0);
        QCOMPARE(picks.at(1).toMap().value(QStringLiteral("uid")).toString(), QStringLiteral("u-2"));
        QCOMPARE(picks.at(1).toMap().value(QStringLiteral("pos")).toInt(), 7);
        QCOMPARE(picks.at(1).toMap().value(QStringLiteral("len")).toInt(), 3);
        composer.clearMentionPicks();
        QVERIFY(composer.collectMentions(QStringLiteral("@An")).isEmpty());

        QVERIFY(!composer.hasQuickMessages());
        QVERIFY(composer.quickMatches(QStringLiteral("he"), 8).isEmpty());
        QObject fakeClient;
        fakeClient.setProperty("quickMessages", QVariantList{
            QVariantMap{{QStringLiteral("keyword"), QStringLiteral("hello")}, {QStringLiteral("text"), QStringLiteral("Xin  chào bạn")}},
            QVariantMap{{QStringLiteral("keyword"), QStringLiteral("bye")}, {QStringLiteral("text"), QStringLiteral("Tạm biệt")}}});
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
        drafts.clear();
        QCOMPARE(drafts.count(), 0);
        QCOMPARE(countSpy.count(), 4);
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
        engine.addImageProvider("avatar", new AvatarImageProvider);
        engine.addImageProvider("media", new AvatarImageProvider(false));
        engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
        engine.addImportPath("qrc:/");
        engine.addImportPath("qrc:/qt/qml");
        loadMainWindow(engine);
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
        QVERIFY(window != nullptr);
        window->resize(1280, 800);
        QQuickItem* chatArea = nullptr;
        QTRY_VERIFY_WITH_TIMEOUT((chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"))) != nullptr, 3000);

        QVERIFY(QMetaObject::invokeMethod(chatArea, "openComposerMore", Q_ARG(QQuickItem*, chatArea)));
        QObject* menu = window->findChild<QObject*>(QStringLiteral("composerMoreMenu"));
        QObject* noteRow = window->findChild<QObject*>(QStringLiteral("composerMoreCreateNote"));
        QVERIFY(menu != nullptr && noteRow != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(menu->property("opened").toBool(), 2000);
        QVERIFY(noteRow->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(noteRow, "triggered"));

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
        QVERIFY(!noteRow->property("visible").toBool());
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
            engine.addImageProvider("avatar", new AvatarImageProvider);
            engine.addImageProvider("media", new AvatarImageProvider(false));
            engine.addImageProvider("icon", new Zalos::Core::Platform::IconImageProvider);
            engine.addImportPath("qrc:/");
            engine.addImportPath("qrc:/qt/qml");
            loadMainWindow(engine);
            auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
            QVERIFY(window != nullptr);
            window->resize(1280, 800);
            window->show();
            QVERIFY(QTest::qWaitForWindowExposed(window));
            TestSupport::waitForUiSettled(window, 200);

            auto* chatArea = window->findChild<QQuickItem*>(QStringLiteral("chatArea"));
            auto* msgInput = window->findChild<QQuickItem*>(QStringLiteral("msgInput"));
            QVERIFY(chatArea != nullptr && msgInput != nullptr);
            msgInput->forceActiveFocus();
            msgInput->setProperty("text", QStringLiteral("Styled Send"));
            QTRY_VERIFY_WITH_TIMEOUT(client.composer()->styles().isEmpty(), 500);
            QVERIFY(client.composer()->apply(QStringLiteral("b"), 0, 6));
            QVERIFY(client.composer()->apply(QStringLiteral("c_db342e"), 0, 6));
            QVERIFY(QMetaObject::invokeMethod(chatArea, "sendComposer"));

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

int runChatTests(int argc, char** argv) {
    TestSystemChat test;
    if (!systemClassSelected(test.metaObject(), argc, argv)) return 0;
    return QTest::qExec(&test, argc, argv);
}

#include "test_system_chat.moc"
