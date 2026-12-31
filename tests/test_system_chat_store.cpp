#include "test_system_chat_support.h"
#include "core/base/text_fold.h"
#include "core/offline/offline_backfill.h"
#include "core/network/zalo_api_client.h"
#include <QRegularExpression>

namespace {

using Zalos::Core::Offline::BackfillOptions;
using Zalos::Core::Offline::BackfillOutcome;
using Zalos::Core::Offline::runOfflineBackfill;

bool runFixtureSql(const QString& path, const QStringList& statements) {
    bool ok = false;
    {
        auto db = Db::Database::open(path, Db::OpenMode::ReadWriteCreate);
        if (db.isOpen()) {
            ok = true;
            for (const QString& sql : statements) {
                Db::Query query(db);
                if (!query.exec(sql)) {
                    ok = false;
                    break;
                }
            }
        }
        db.close();
    }
    return ok;
}

QList<QVariantList> fixtureRows(const QString& path, const QString& sql) {
    QList<QVariantList> rows;
    {
        auto db = Db::Database::open(path, Db::OpenMode::ReadWriteCreate);
        if (db.isOpen()) {
            Db::Query query(db);
            if (query.exec(sql)) {
                const int columns = query.columnCount();
                while (query.next()) {
                    QVariantList row;
                    for (int i = 0; i < columns; ++i) row << query.value(i);
                    rows << row;
                }
            }
        }
        db.close();
    }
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
            out << QStringLiteral("%1|%2").arg(row.at(0).toLongLong()).arg(Zalos::Core::foldForSearch(text));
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
        m.setMessageType(isSystem ? MessageType::System : MessageType::Text);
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

}

class TestSystemChatStore : public QObject {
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
                m.setMessageType(MessageType::Text);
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
            auto legacy = Db::Database::open(path, Db::OpenMode::ReadWriteCreate);
            QVERIFY(legacy.isOpen());
            Db::Query q(legacy);
            QVERIFY(q.exec(QStringLiteral("INSERT INTO messages (id, conv_id, text, message_type, ts, is_recalled, raw) VALUES "
                                          "('7100', 'u-fts-c', 'Đường cũ', 'text', 10, 0, '{\"legacy\":true}');")));
            QVERIFY(q.exec(QStringLiteral("DELETE FROM meta WHERE key IN ('fts_version', 'raw_codec');")));
            QVERIFY(q.exec(QStringLiteral("DELETE FROM messages_fts;")));
            q.finish();
            legacy.close();
        }
        QCOMPARE(int(runOfflineBackfill(path, BackfillOptions{})), int(BackfillOutcome::Complete));
        {
            ZaloOfflineStore upgraded;
            QCOMPARE(upgraded.searchMessages("duong cu").size(), 1);
            QCOMPARE(upgraded.rawMessage("7100").value("legacy").toBool(), true);
            QCOMPARE(upgraded.pragmaForTesting("auto_vacuum"), QString("2"));
            upgraded.clearCache();
        }
    }

    void testCachedReadsLeaveNoSnapshotBehind() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        ZaloOfflineStore store(path);
        QVERIFY(store.isDatabaseOpen());
        const auto msg = [](const QString& id) {
            MessageItem m;
            m.id = id;
            m.cliMsgId = QStringLiteral("9") + id;
            m.text = QStringLiteral("Fixture snapshot %1").arg(id);
            m.setMessageType(MessageType::Text);
            m.ts = id.toLongLong();
            return m;
        };
        QVERIFY(store.saveMessage(QStringLiteral("u-snap"), msg(QStringLiteral("500"))));
        const QList<std::function<bool()>> reads{
            [&store]() { return store.isMineMessage(QStringLiteral("500")) == 0; },
            [&store]() { return store.resolveMessageIdByCliId(QStringLiteral("u-snap"), QStringLiteral("9500")) == QLatin1String("500"); },
            [&store]() { return store.resolveMessageIdByCliId(QString(), QStringLiteral("9500")) == QLatin1String("500"); },
            [&store]() { return store.messageText(QStringLiteral("500")) == QLatin1String("Fixture snapshot 500"); }};
        for (int i = 0; i < reads.size(); ++i) {
            const QString other = QString::number(600 + i);
            QVERIFY(store.saveMessage(QStringLiteral("u-snap-other"), msg(other)));
            QVERIFY(reads.at(i)());
            QVERIFY(ZaloOfflineStore::deleteMessagesUpToAt(path, QStringLiteral("u-snap-other"), other, false));
            QVERIFY2(store.saveMessage(QStringLiteral("u-snap"), msg(QString::number(700 + i))), qPrintable(QString::number(i)));
        }
        QCOMPARE(store.loadMessages(QStringLiteral("u-snap")).size(), 1 + int(reads.size()));
    }

    void testEditedTextReplacesItsSearchEntry() {
        using Zalos::Core::Models::MessageItem;
        QTest::failOnWarning(QRegularExpression(QStringLiteral("sqlite")));
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        ZaloOfflineStore store(dir.filePath(QStringLiteral("offline.db")));
        QVERIFY(store.ftsReady());
        MessageItem m;
        m.id = QStringLiteral("7201");
        m.setMessageType(MessageType::Text);
        m.ts = 1000;
        m.text = QStringLiteral("fixture before");
        QVERIFY(store.saveMessage(QStringLiteral("u-edit"), m));
        QCOMPARE(store.searchMessages(QStringLiteral("before")).size(), 1);
        m.text = QStringLiteral("fixture after");
        QVERIFY(store.saveMessage(QStringLiteral("u-edit"), m));
        QCOMPARE(store.searchMessages(QStringLiteral("after")).size(), 1);
        QVERIFY(store.searchMessages(QStringLiteral("before")).isEmpty());
        m.text.clear();
        QVERIFY(store.saveMessage(QStringLiteral("u-edit"), m));
        QVERIFY(store.searchMessages(QStringLiteral("fixture")).isEmpty());
        QVERIFY(store.searchMessages(QStringLiteral("after")).isEmpty());
    }

    void testBoundedDeleteCoversPhoneRowsAndDropsOnlyEmptyChats() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("offline.db"));
        ZaloOfflineStore store(path);
        QVERIFY(store.isDatabaseOpen());
        const QString conv = QStringLiteral("u-bound");
        const auto save = [&store, &conv](const QString& id, qint64 ts) {
            MessageItem m;
            m.id = id;
            m.text = QStringLiteral("Fixture bound");
            m.setMessageType(MessageType::Text);
            m.ts = ts;
            return store.saveMessage(conv, m);
        };
        const auto ids = [&store, &conv]() {
            QStringList out;
            for (const MessageItem& m : store.loadMessages(conv)) out << m.id;
            return out;
        };
        QVERIFY(save(QStringLiteral("1_1"), 1000));
        QVERIFY(save(QStringLiteral("801"), 2000));
        QVERIFY(save(QStringLiteral("sys-bound"), 2500));
        QVERIFY(save(QStringLiteral("1_2"), 3000));
        QVERIFY(save(QStringLiteral("802"), 4000));
        QVERIFY(ZaloOfflineStore::deleteMessagesUpToAt(path, conv, QStringLiteral("801"), false));
        QCOMPARE(ids(), (QStringList{"sys-bound", "1_2", "802"}));
        QVERIFY(!store.dropEmptyConversation(conv));
        QCOMPARE(ids().size(), 3);
        QVERIFY(ZaloOfflineStore::deleteMessagesUpToAt(path, conv, QStringLiteral("802"), false));
        QCOMPARE(ids(), QStringList{"sys-bound"});
        QVERIFY(store.dropEmptyConversation(conv));
        QVERIFY(ids().isEmpty());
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
                m.setMessageType(MessageType::Text);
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
        QVERIFY(ZaloOfflineStore::deleteMessagesUpToAt(path, QStringLiteral("u-chunk"), QString(), true));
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
        late.setMessageType(MessageType::Text);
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
        m.setMessageType(MessageType::Text);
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
            timed.setMessageType(MessageType::Text);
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
        Db::Database& db = store.databaseForTesting();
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
            {ZaloOfflineStore::kSqlRecentMissedCalls, "idx_messages_missed_call"},
            {ZaloOfflineStore::kSqlMarkDirectSeen, "idx_messages_own_unseen"},
            {ZaloOfflineStore::kSqlUnreadRaws, "idx_messages_conv_ts"},
        };
        QTRY_COMPARE_WITH_TIMEOUT(fixtureRows(store.databasePath(), QStringLiteral(
            "SELECT name FROM sqlite_master WHERE name = 'idx_messages_own_unseen';")).size(), 1, 5000);
        {
            Db::Query reloadSchema(db);
            QVERIFY(reloadSchema.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master;")));
            QVERIFY(reloadSchema.next());
        }
        for (const auto& c : cases) {
            Db::Query q(db);
            QVERIFY2(q.prepare(QStringLiteral("EXPLAIN QUERY PLAN ") + QString::fromUtf8(c.sql)), c.sql);
            for (const char* name : {":conv", ":c", ":cli", ":id", ":now", ":limit"}) {
                if (QByteArray(c.sql).contains(QByteArray(name) + ' ') || QByteArray(c.sql).contains(QByteArray(name) + ';')) {
                    q.bindValue(QString::fromLatin1(name), QStringLiteral("x"));
                }
            }
            QVERIFY2(q.exec(), c.sql);
            QStringList plan;
            while (q.next()) plan << q.textAt(3);
            const QString joined = plan.join(QStringLiteral(" | "));
            QVERIFY2(joined.contains(QLatin1String(c.index)), qPrintable(QStringLiteral("%1 -> %2").arg(c.sql, joined)));
        }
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
};

int runChatStoreTests(int argc, char** argv) { return runSuite<TestSystemChatStore>(argc, argv); }

#include "test_system_chat_store.moc"
