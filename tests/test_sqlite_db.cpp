#include <QTest>

#include <functional>

#include "core/db/sqlite_db.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QStringList>
#include <QTemporaryDir>
#include <QThread>

#include <sqlite3.h>

#include <atomic>
#include <cmath>
#include <limits>
#include <memory>

using namespace Zalos::Core::Db;

namespace {

QJsonObject loadParityFixture()
{
    QFile file(QStringLiteral(ZALOS_SOURCE_DIR) + QStringLiteral("/tests/data/qsqlite_parity.json"));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

QVariant parityInput(const QString& label)
{
    if (label == QLatin1String("zero")) return QVariant(0);
    if (label == QLatin1String("one")) return QVariant(1);
    if (label == QLatin1String("minus_one")) return QVariant(-1);
    if (label == QLatin1String("int64_min")) return QVariant(std::numeric_limits<qlonglong>::min());
    if (label == QLatin1String("int64_max")) return QVariant(std::numeric_limits<qlonglong>::max());
    if (label == QLatin1String("double_1_5")) return QVariant(1.5);
    if (label == QLatin1String("empty_text")) return QVariant(QString());
    if (label == QLatin1String("text_abc")) return QVariant(QStringLiteral("abc"));
    if (label == QLatin1String("text_emoji")) return QVariant(QString::fromUtf8("Tiếng Việt 🇻🇳"));
    if (label == QLatin1String("text_nfd")) return QVariant(QStringLiteral(u"Tie\u0302\u0301ng Vie\u0323\u0302\u0301t"));
    if (label == QLatin1String("blob_empty")) return QVariant(QByteArray());
    if (label == QLatin1String("blob_ff00")) return QVariant(QByteArray::fromHex("ff00"));
    if (label == QLatin1String("bool_true")) return QVariant(true);
    if (label == QLatin1String("bool_false")) return QVariant(false);
    if (label == QLatin1String("null_invalid")) return QVariant();
    return QVariant(QMetaType::fromType<QString>());
}

QJsonObject storedRowFor(const QJsonArray& rows, const QString& label)
{
    for (const QJsonValue& row : rows) {
        if (row.toObject()["label"].toString() == label) return row.toObject();
    }
    return {};
}

Database openIn(const QTemporaryDir& dir, const char* name, OpenMode mode = OpenMode::ReadWriteCreate, int busyMs = 5000)
{
    return Database::open(dir.filePath(QString::fromLatin1(name)), mode, busyMs);
}

}

class TestSqliteDb : public QObject {
    Q_OBJECT

private slots:
    void versionAndFts5();
    void openModesAndReadOnlyWrites();
    void defaultBusyTimeout();
    void busyTimeoutWaitsThenFails();
    void walReaderKeepsSnapshot();
    void parityFixtureRoundTrip();
    void multiStatementRejected();
    void execScriptRunsAllStatements();
    void typedBindRoundTrip();
    void largeAndUnicodeRoundTrip();
    void namedAndPositionalBindings();
    void finishAndReexecute();
    void rebindAfterCompletedExecUsesNewValues();
    void nullVersusEmptyBindings();
    void persistentStatementReuse();
    void lastInsertIdAndRowsAffected();
    void transactionRollsBackOnScopeExit();
    void statementOutlivesDatabase();
    void attachQuickCheckDetach();
    void userVersionRoundTrip();
    void fts5VietnameseMatch();
    void moveSemantics();
    void blobViewValidUntilNext();
    void statementsGiveUpWhenAsked();
};

void TestSqliteDb::versionAndFts5()
{
#ifndef ZALOS_SYSTEM_SQLITE
    QCOMPARE(sqliteVersion(), QStringLiteral("3.55.0"));
#endif
    QVERIFY(hasFts5());
}

void TestSqliteDb::openModesAndReadOnlyWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("modes.sqlite"));
    QVERIFY(!Database::open(file, OpenMode::ReadOnly).isOpen());
    {
        Database db = Database::open(file, OpenMode::ReadWriteCreate);
        QVERIFY(db.isOpen());
        QCOMPARE(db.path(), file);
        QVERIFY(db.exec(u"CREATE TABLE t(v INTEGER)"));
        QVERIFY(db.exec(u"INSERT INTO t VALUES(7)"));
    }
    Database ro = Database::open(file, OpenMode::ReadOnly);
    QVERIFY(ro.isOpen());
    QVERIFY(!ro.exec(u"INSERT INTO t VALUES(8)"));
    QCOMPARE(ro.lastErrorCode(), SQLITE_READONLY);
    Query count(ro);
    QVERIFY(count.exec(u"SELECT count(*) FROM t"));
    QVERIFY(count.next());
    QCOMPARE(count.int64At(0), qint64(1));
}

void TestSqliteDb::defaultBusyTimeout()
{
    const QJsonObject fixture = loadParityFixture();
    QVERIFY(!fixture.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "busy.sqlite");
    QCOMPARE(db.pragma(u"busy_timeout"), fixture["busyTimeoutDefault"].toString());
}

void TestSqliteDb::busyTimeoutWaitsThenFails()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database holder = openIn(dir, "busy.sqlite");
    QVERIFY(holder.exec(u"CREATE TABLE t(v INTEGER)"));
    Database writer = openIn(dir, "busy.sqlite", OpenMode::ReadWrite, 100);
    QVERIFY(holder.exec(u"BEGIN IMMEDIATE"));

    QElapsedTimer timer;
    timer.start();
    QVERIFY(!writer.exec(u"INSERT INTO t VALUES(1)"));
    QVERIFY(timer.elapsed() >= 80);
    QCOMPARE(writer.lastErrorCode() & 0xff, SQLITE_BUSY);

    QVERIFY(holder.exec(u"COMMIT"));
    QVERIFY(writer.exec(u"INSERT INTO t VALUES(2)"));
}

void TestSqliteDb::walReaderKeepsSnapshot()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database writer = openIn(dir, "wal.sqlite");
    QCOMPARE(writer.pragma(u"journal_mode=WAL"), QStringLiteral("wal"));
    QVERIFY(writer.exec(u"CREATE TABLE t(v INTEGER)"));
    QVERIFY(writer.exec(u"INSERT INTO t VALUES(1)"));

    Database reader = openIn(dir, "wal.sqlite", OpenMode::ReadOnly);
    QVERIFY(reader.transaction());
    Query before(reader);
    QVERIFY(before.exec(u"SELECT count(*) FROM t"));
    QVERIFY(before.next());
    QCOMPARE(before.int64At(0), qint64(1));

    QVERIFY(writer.exec(u"INSERT INTO t VALUES(2)"));

    Query during(reader);
    QVERIFY(during.exec(u"SELECT count(*) FROM t"));
    QVERIFY(during.next());
    QCOMPARE(during.int64At(0), qint64(1));

    before.finish();
    during.finish();
    QVERIFY(reader.commit());
    Query after(reader);
    QVERIFY(after.exec(u"SELECT count(*) FROM t"));
    QVERIFY(after.next());
    QCOMPARE(after.int64At(0), qint64(2));
}

void TestSqliteDb::parityFixtureRoundTrip()
{
    const QJsonObject fixture = loadParityFixture();
    QVERIFY(!fixture.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "parity.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE parity(label TEXT, b BOOLEAN, i INTEGER, n NUMERIC, r REAL, s TEXT, u)"));

    const QJsonArray inserts = fixture["insertResults"].toArray();
    for (const QJsonValue& entry : inserts) {
        const QJsonObject insert = entry.toObject();
        const QString label = insert["label"].toString();
        Query query(db);
        QVERIFY(query.prepare(u"INSERT INTO parity(label, b, i, n, r, s, u) VALUES(?, ?, ?, ?, ?, ?, ?)"));
        const QVariant value = parityInput(label);
        query.addBindValue(QVariant(label));
        for (int column = 0; column < 6; ++column) query.addBindValue(value);
        QCOMPARE(query.exec(), insert["insertOk"].toBool());
    }

    const QJsonArray expectedRows = fixture["stored"].toArray();
    Query select(db);
    QVERIFY(select.exec(u"SELECT label, b, i, n, r, s, u FROM parity ORDER BY rowid"));
    const char* const columnNames[] = {"b", "i", "n", "r", "s", "u"};
    int checkedRows = 0;
    while (select.next()) {
        const QString label = select.textAt(0);
        const QJsonObject expected = storedRowFor(expectedRows, label);
        QVERIFY2(!expected.isEmpty(), qPrintable(label));
        const QJsonObject columns = expected["columns"].toObject();
        for (int column = 0; column < 6; ++column) {
            const QJsonObject want = columns[QString::fromLatin1(columnNames[column])].toObject();
            const QVariant value = select.value(column + 1);
            QCOMPARE(value.typeId(), want["typeId"].toInt());
            QCOMPARE(value.isValid(), want["isValid"].toBool());
            QCOMPARE(value.isNull(), want["isNull"].toBool());
            QCOMPARE(value.toBool(), want["toBool"].toBool());
            QCOMPARE(QString::number(value.toLongLong()), want["toLongLong"].toString());
            switch (value.typeId()) {
            case QMetaType::Double:
                QCOMPARE(value.toDouble(), want["toString"].toString().toDouble());
                break;
            case QMetaType::QString:
                QCOMPARE(value.toString(), want["toString"].toString());
                break;
            case QMetaType::QByteArray:
                QCOMPARE(QString::fromLatin1(value.toByteArray().toHex()), want["toByteArrayHex"].toString());
                break;
            default:
                QCOMPARE(QString::number(value.toLongLong()), want["toString"].toString());
                break;
            }
        }
        ++checkedRows;
    }
    QCOMPARE(checkedRows, static_cast<int>(expectedRows.size()));
}

void TestSqliteDb::multiStatementRejected()
{
    const QJsonObject fixture = loadParityFixture();
    QVERIFY(!fixture.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "multi.sqlite");

    Query query(db);
    QVERIFY(!query.exec(u"SELECT 1; SELECT 2"));
    const QString prefix = QStringLiteral("not an error ");
    QCOMPARE(query.lastErrorText(), fixture["multiStatementError"].toString().mid(prefix.size()));
    QVERIFY(!db.exec(u"SELECT 1; SELECT 2"));
    QVERIFY(db.exec(u"SELECT 1;"));
    QCOMPARE(fixture["multiStatementOk"].toBool(), false);
}

void TestSqliteDb::execScriptRunsAllStatements()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "script.sqlite");
    QVERIFY(db.execScript(u"CREATE TABLE s(v INTEGER); INSERT INTO s VALUES(1); INSERT INTO s VALUES(2);"));
    Query count(db);
    QVERIFY(count.exec(u"SELECT count(*) FROM s"));
    QVERIFY(count.next());
    QCOMPARE(count.int64At(0), qint64(2));
    QVERIFY(!db.execScript(u"INSERT INTO s VALUES(3); SELECT * FROM missing_table;"));
}

void TestSqliteDb::typedBindRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "typed.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE typed(i INTEGER, r REAL, t TEXT, b BLOB, n)"));

    Query insert(db);
    QVERIFY(insert.prepare(u"INSERT INTO typed VALUES(?, ?, ?, ?, ?)"));
    insert.bindInt64(1, std::numeric_limits<qint64>::min());
    insert.bindDouble(2, std::numeric_limits<double>::infinity());
    insert.bindText(3, u"Tiếng");
    insert.bindBlob(4, QByteArray("a\0b", 3));
    insert.bindNull(5);
    QVERIFY(insert.exec());

    Query select(db);
    QVERIFY(select.exec(u"SELECT i, r, t, b, n FROM typed"));
    QVERIFY(select.next());
    QCOMPARE(select.int64At(0), std::numeric_limits<qint64>::min());
    QVERIFY(std::isinf(select.doubleAt(1)));
    QCOMPARE(select.textAt(2), QString::fromUtf8("Tiếng"));
    QCOMPARE(select.blobAt(3), QByteArray("a\0b", 3));
    QVERIFY(select.isNullAt(4));
    QVERIFY(select.value(4).isNull());
}

void TestSqliteDb::largeAndUnicodeRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "unicode.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE u(v TEXT)"));

    const QString nfc = QString::fromUtf8("Tiếng Việt");
    const QString nfd = nfc.normalized(QString::NormalizationForm_D);
    QVERIFY(nfc != nfd);
    const QString zwj = QStringLiteral(u"\U0001F468\u200D\U0001F469\u200D\U0001F467");
    const QString big(5 * 1024 * 1024, QLatin1Char('a'));

    const QStringList samples{nfc, nfd, zwj, big};
    for (const QString& sample : samples) {
        Query insert(db);
        QVERIFY(insert.prepare(u"INSERT INTO u(v) VALUES(?)"));
        insert.bindText(1, sample);
        QVERIFY(insert.exec());
    }

    Query select(db);
    QVERIFY(select.exec(u"SELECT v FROM u ORDER BY rowid"));
    for (const QString& sample : samples) {
        QVERIFY(select.next());
        QCOMPARE(select.textAt(0), sample);
    }
    QVERIFY(!select.next());
}

void TestSqliteDb::rebindAfterCompletedExecUsesNewValues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "rebind.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE t (id TEXT PRIMARY KEY, n INTEGER)"));

    Query typed(db);
    QVERIFY(typed.prepare(u"INSERT INTO t (id, n) VALUES (?1, ?2)", Persistence::Persistent));
    for (int i = 0; i < 4; ++i) {
        typed.bindText(1, QStringLiteral("typed-%1").arg(i));
        typed.bindInt64(2, i);
        QVERIFY2(typed.exec(), qPrintable(typed.lastErrorText()));
        QCOMPARE(db.lastInsertRowId(), qint64(i + 1));
    }

    Query named(db);
    QVERIFY(named.prepare(u"INSERT INTO t (id, n) VALUES (:id, :n)"));
    for (int i = 0; i < 3; ++i) {
        named.bindValue(u":id", QStringLiteral("named-%1").arg(i));
        named.bindValue(u":n", 10 + i);
        QVERIFY2(named.exec(), qPrintable(named.lastErrorText()));
    }

    Query positional(db);
    QVERIFY(positional.prepare(u"INSERT INTO t (id, n) VALUES (?, ?)"));
    for (int i = 0; i < 2; ++i) {
        positional.addBindValue(QStringLiteral("pos-%1").arg(i));
        positional.addBindValue(20 + i);
        QVERIFY2(positional.exec(), qPrintable(positional.lastErrorText()));
    }

    Query check(db);
    QVERIFY(check.exec(u"SELECT count(*), sum(n) FROM t"));
    QVERIFY(check.next());
    QCOMPARE(check.int64At(0), qint64(9));
    QCOMPARE(check.int64At(1), qint64(0 + 1 + 2 + 3 + 10 + 11 + 12 + 20 + 21));
}

void TestSqliteDb::nullVersusEmptyBindings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "empties.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE t (k TEXT, v)"));

    const QString emptyText = QStringLiteral("");
    const QByteArray emptyBytes("");
    QVERIFY(!emptyText.isNull());
    QVERIFY(!emptyBytes.isNull());

    Query insert(db);
    QVERIFY(insert.prepare(u"INSERT INTO t (k, v) VALUES (?1, ?2)"));
    const auto put = [&insert](const QString& key, const std::function<void(Query&)>& bind) {
        insert.bindText(1, key);
        bind(insert);
        return insert.exec();
    };
    QVERIFY(put(QStringLiteral("variant-null-text"), [](Query& q) { q.bindValue(u"?2", QVariant(QString())); }));
    QVERIFY(put(QStringLiteral("variant-empty-text"), [&](Query& q) { q.bindValue(u"?2", QVariant(emptyText)); }));
    QVERIFY(put(QStringLiteral("typed-null-text"), [](Query& q) { q.bindText(2, QString()); }));
    QVERIFY(put(QStringLiteral("typed-empty-text"), [&](Query& q) { q.bindText(2, emptyText); }));
    QVERIFY(put(QStringLiteral("typed-null-blob"), [](Query& q) { q.bindBlob(2, QByteArray()); }));
    QVERIFY(put(QStringLiteral("typed-empty-blob"), [&](Query& q) { q.bindBlob(2, emptyBytes); }));
    QVERIFY(put(QStringLiteral("variant-empty-blob"), [&](Query& q) { q.bindValue(u"?2", QVariant(emptyBytes)); }));

    QHash<QString, QString> types;
    Query read(db);
    QVERIFY(read.exec(u"SELECT k, typeof(v), length(v) FROM t"));
    while (read.next()) types.insert(read.textAt(0), read.textAt(1) + QLatin1Char(':') + QString::number(read.int64At(2)));
    QCOMPARE(types.value(QStringLiteral("variant-null-text")), QStringLiteral("null:0"));
    QCOMPARE(types.value(QStringLiteral("variant-empty-text")), QStringLiteral("text:0"));
    QCOMPARE(types.value(QStringLiteral("typed-null-text")), QStringLiteral("null:0"));
    QCOMPARE(types.value(QStringLiteral("typed-empty-text")), QStringLiteral("text:0"));
    QCOMPARE(types.value(QStringLiteral("typed-null-blob")), QStringLiteral("null:0"));
    QCOMPARE(types.value(QStringLiteral("typed-empty-blob")), QStringLiteral("blob:0"));
    QCOMPARE(types.value(QStringLiteral("variant-empty-blob")), QStringLiteral("blob:0"));
}

void TestSqliteDb::namedAndPositionalBindings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "binds.sqlite");

    Query named(db);
    QVERIFY(named.prepare(u"SELECT :a + :a AS twice, :b"));
    named.bindValue(u":a", QVariant(7));
    named.bindValue(u"b", QVariant(QStringLiteral("x")));
    QVERIFY(named.exec());
    QVERIFY(named.next());
    QCOMPARE(named.value(0).toInt(), 14);
    QCOMPARE(named.textAt(1), QStringLiteral("x"));

    Query partial(db);
    QVERIFY(partial.prepare(u"SELECT :a, :b"));
    partial.bindValue(u":a", QVariant(1));
    partial.bindValue(u":b", QVariant(2));
    QVERIFY(partial.exec());
    QVERIFY(partial.next());
    partial.bindValue(u":b", QVariant(3));
    QVERIFY(partial.exec());
    QVERIFY(partial.next());
    QCOMPARE(partial.int64At(0), qint64(1));
    QCOMPARE(partial.int64At(1), qint64(3));

    Query positional(db);
    QVERIFY(positional.prepare(u"SELECT ?, ?"));
    positional.addBindValue(QVariant(1));
    positional.addBindValue(QVariant(QStringLiteral("two")));
    QVERIFY(positional.exec());
    QVERIFY(positional.next());
    QCOMPARE(positional.int64At(0), qint64(1));
    QCOMPARE(positional.textAt(1), QStringLiteral("two"));
}

void TestSqliteDb::finishAndReexecute()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "finish.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE t(v INTEGER)"));

    Query insert(db);
    QVERIFY(insert.prepare(u"INSERT INTO t(v) VALUES(?)"));
    insert.addBindValue(QVariant(1));
    QVERIFY(insert.exec());
    insert.finish();
    insert.addBindValue(QVariant(2));
    QVERIFY(insert.exec());
    insert.addBindValue(QVariant(3));
    QVERIFY(insert.exec());

    Query count(db);
    QVERIFY(count.exec(u"SELECT count(*) FROM t"));
    QVERIFY(count.next());
    QCOMPARE(count.int64At(0), qint64(3));
}

void TestSqliteDb::persistentStatementReuse()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "persist.sqlite");

    Query query(db);
    QVERIFY(query.prepare(u"SELECT ?", Persistence::Persistent));
    for (int i = 0; i < 10000; ++i) {
        query.bindInt64(1, i);
        QVERIFY(query.exec());
        QVERIFY(query.next());
        QCOMPARE(query.int64At(0), static_cast<qint64>(i));
        query.finish();
    }
}

void TestSqliteDb::lastInsertIdAndRowsAffected()
{
    const QJsonObject fixture = loadParityFixture();
    QVERIFY(!fixture.isEmpty());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "rows.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE r(id INTEGER PRIMARY KEY, v INTEGER)"));

    Query insert(db);
    QVERIFY(insert.exec(u"INSERT INTO r(v) VALUES(5)"));
    QCOMPARE(insert.lastInsertId().toLongLong(), qint64(1));
    QVERIFY(db.exec(u"INSERT INTO r(v) VALUES(5)"));
    QVERIFY(db.exec(u"INSERT INTO r(v) VALUES(6)"));
    QCOMPARE(db.lastInsertRowId(), qint64(3));

    Query none(db);
    QVERIFY(none.exec(u"UPDATE r SET v = 0 WHERE v = 99"));
    QCOMPARE(none.numRowsAffected(), fixture["numRowsAffectedNone"].toInt());

    Query two(db);
    QVERIFY(two.exec(u"UPDATE r SET v = 0 WHERE v = 5"));
    QCOMPARE(two.numRowsAffected(), fixture["numRowsAffectedTwo"].toInt());
    QCOMPARE(db.changes(), fixture["numRowsAffectedTwo"].toInt());
}

void TestSqliteDb::transactionRollsBackOnScopeExit()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "tx.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE tx(v INTEGER)"));

    const auto rowCount = [&db]() {
        Query count(db);
        count.exec(u"SELECT count(*) FROM tx");
        count.next();
        return count.int64At(0);
    };

    {
        Transaction tx(db);
        QVERIFY(tx.ok());
        QVERIFY(db.exec(u"INSERT INTO tx VALUES(1)"));
    }
    QCOMPARE(rowCount(), qint64(0));

    {
        Transaction tx(db);
        QVERIFY(tx.ok());
        QVERIFY(db.exec(u"INSERT INTO tx VALUES(2)"));
        QVERIFY(tx.commit());
    }
    QCOMPARE(rowCount(), qint64(1));
}

void TestSqliteDb::statementOutlivesDatabase()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    std::unique_ptr<Query> query;
    {
        Database db = openIn(dir, "outlive.sqlite");
        QVERIFY(db.exec(u"CREATE TABLE o(v INTEGER)"));
        QVERIFY(db.exec(u"INSERT INTO o VALUES(42)"));
        query = std::make_unique<Query>(db);
        QVERIFY(query->prepare(u"SELECT v FROM o"));
    }
    QVERIFY(query->exec());
    QVERIFY(query->next());
    QCOMPARE(query->int64At(0), qint64(42));
}

void TestSqliteDb::attachQuickCheckDetach()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        Database source = openIn(dir, "source.sqlite");
        QVERIFY(source.exec(u"CREATE TABLE x(v INTEGER)"));
    }
    Database db = openIn(dir, "main.sqlite");
    Query attach(db);
    QVERIFY(attach.prepare(u"ATTACH DATABASE ? AS imp"));
    attach.bindText(1, dir.filePath(QStringLiteral("source.sqlite")));
    QVERIFY(attach.exec());
    QCOMPARE(db.pragma(u"imp.quick_check"), QStringLiteral("ok"));
    QVERIFY(db.exec(u"PRAGMA trusted_schema=OFF"));
    QCOMPARE(db.pragma(u"trusted_schema"), QStringLiteral("0"));
    QVERIFY(db.exec(u"DETACH DATABASE imp"));
}

void TestSqliteDb::userVersionRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "version.sqlite");
    QVERIFY(db.exec(u"PRAGMA user_version = 42"));
    QCOMPARE(db.pragma(u"user_version"), QStringLiteral("42"));
}

void TestSqliteDb::fts5VietnameseMatch()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "fts.sqlite");
    QVERIFY(db.exec(u"CREATE VIRTUAL TABLE messages_fts USING fts5(body, tokenize='unicode61 remove_diacritics 2', prefix='2 3')"));

    Query insert(db);
    QVERIFY(insert.prepare(u"INSERT INTO messages_fts(body) VALUES(?)"));
    insert.bindText(1, QString::fromUtf8("Tiếng Việt"));
    QVERIFY(insert.exec());

    const auto matches = [&db](const QString& term) {
        Query query(db);
        query.prepare(u"SELECT count(*) FROM messages_fts WHERE messages_fts MATCH ?");
        query.bindText(1, term);
        query.exec();
        query.next();
        return query.int64At(0);
    };
    QCOMPARE(matches(QStringLiteral("tieng viet")), qint64(1));
    QCOMPARE(matches(QStringLiteral("ti*")), qint64(1));
    QCOMPARE(matches(QStringLiteral("vie*")), qint64(1));
}

void TestSqliteDb::moveSemantics()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database first = openIn(dir, "move.sqlite");
    Database second = std::move(first);
    QVERIFY(!first.isOpen());
    QVERIFY(second.isOpen());

    Query query(second);
    QVERIFY(query.prepare(u"SELECT 1"));
    Query moved = std::move(query);
    QVERIFY(moved.exec());
    QVERIFY(moved.next());
    QCOMPARE(moved.int64At(0), qint64(1));
    QVERIFY(!query.isActive());
}

void TestSqliteDb::blobViewValidUntilNext()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "blob.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE bl(b BLOB)"));
    Query insert(db);
    QVERIFY(insert.prepare(u"INSERT INTO bl(b) VALUES(?)"));
    insert.bindBlob(1, QByteArray::fromHex("0102"));
    QVERIFY(insert.exec());
    insert.finish();
    insert.bindBlob(1, QByteArray::fromHex("0304"));
    QVERIFY(insert.exec());

    Query select(db);
    QVERIFY(select.exec(u"SELECT b FROM bl ORDER BY rowid"));
    QVERIFY(select.next());
    const QByteArrayView first = select.blobViewAt(0);
    QCOMPARE(QByteArray(first.data(), first.size()), QByteArray::fromHex("0102"));
    QVERIFY(select.next());
    const QByteArrayView second = select.blobViewAt(0);
    QCOMPARE(QByteArray(second.data(), second.size()), QByteArray::fromHex("0304"));
    QVERIFY(!select.next());
}

void TestSqliteDb::statementsGiveUpWhenAsked()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Database db = openIn(dir, "stop.sqlite");
    QVERIFY(db.exec(u"CREATE TABLE t(a INTEGER)"));
    std::atomic<bool> stop{false};
    db.giveUpWhen(&stop);
    const auto askSoon = [&stop]() {
        return std::unique_ptr<QThread>(QThread::create([&stop]() {
            QThread::msleep(50);
            stop.store(true);
        }));
    };

    auto asker = askSoon();
    QElapsedTimer timer;
    timer.start();
    asker->start();
    QVERIFY(!db.exec(u"WITH RECURSIVE c(n) AS (SELECT 1 UNION ALL SELECT n + 1 FROM c WHERE n < 2000000000) "
                     u"INSERT INTO t SELECT max(n) FROM c"));
    QVERIFY(timer.elapsed() < 3000);
    asker->wait();

    stop.store(false);
    Database other = openIn(dir, "stop.sqlite");
    QVERIFY(other.exec(u"BEGIN IMMEDIATE"));
    asker = askSoon();
    timer.restart();
    asker->start();
    QVERIFY(!db.exec(u"BEGIN IMMEDIATE"));
    QVERIFY(timer.elapsed() < 3000);
    asker->wait();
    QVERIFY(other.exec(u"ROLLBACK"));

    stop.store(false);
    QVERIFY(db.exec(u"BEGIN IMMEDIATE"));
    QVERIFY(db.exec(u"INSERT INTO t(a) VALUES(1)"));
    stop.store(true);
    QVERIFY(db.exec(u"ROLLBACK"));
}

QTEST_MAIN(TestSqliteDb)
#include "test_sqlite_db.moc"
