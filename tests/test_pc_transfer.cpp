#include <QTest>
#include <QThread>
#include <QSignalSpy>
#include <algorithm>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QDirIterator>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QtEndian>
#include "test_isolated_home.h"
#include "core/offline/pc_backup.h"
#include "core/network/message_parser.h"
#include "core/offline/offline_store.h"
#include "core/offline/media_archive.h"
#include "core/offline/data_transfer.h"
#include "core/models/message_model.h"
#include "core/db/sqlite_db.h"

using namespace Zalos::Core::Offline;
namespace Db = Zalos::Core::Db;
static PcBackup::KeyPtr testKey(const QByteArray& bytes) { return std::make_shared<PcBackup::Key>(bytes); }
class TestPcTransfer : public QObject {
    Q_OBJECT
    bool write(const QString& path, const QByteArray& data) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
    }
    static QHash<QString, QByteArray> backupEntries(const QString& path) {
        QHash<QString, QByteArray> out;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly) || f.read(8).size() != 8) return out;
        while (!out.contains("manifest.json")) {
            const QByteArray size = f.read(4);
            if (size.size() != 4) return {};
            const QString name = QString::fromUtf8(f.read(qFromBigEndian<quint32>(size.constData())));
            const QByteArray head = f.read(1 + 8 + 8 + 32);
            if (head.size() != 49) return {};
            const auto rawSize = qFromBigEndian<quint64>(head.constData() + 1);
            QByteArray payload = f.read(qint64(qFromBigEndian<quint64>(head.constData() + 9)));
            if (head.at(0) == 1) {
                QByteArray prefix(4, Qt::Uninitialized);
                qToBigEndian(quint32(rawSize), prefix.data());
                payload = qUncompress(prefix + payload);
            }
            out.insert(name, payload);
        }
        return out;
    }
private slots:
    void testImportedMessagesNeedNoSecondParse() {
        using namespace Zalos::Core;
        QTemporaryDir dir;
        const QString root = dir.path();
        auto record = [n = 7181097192000LL](const QString& type, const QJsonValue& message) mutable {
            const QString id = QString::number(++n) + "_000";
            return QJsonDocument(QJsonObject{{"msgId", id}, {"cliMsgId", QString::number(n)}, {"fromUid", "42"}, {"toUid", "42"},
                {"msgType", 1}, {"originMsgType", type}, {"message", message}, {"dName", "Friend"},
                {"sendDttm", QString::number(1700000000000LL + n % 1000)}}).toJson(QJsonDocument::Compact) + '\n';
        };
        QByteArray rows;
        rows += record("webchat", "plain text");
        rows += record("chat.voice", QJsonObject{{"href", "https://example.test/v.m4a"}, {"params", "{\"duration\":1200}"}});
        rows += record("chat.recommended", QJsonObject{{"title", "Fixture link"}, {"href", "https://example.test/page"},
                                                       {"action", "recommened.link"}, {"params", "{\"mediaTitle\":\"Page\"}"}});
        rows += record("chat.recommended", QJsonObject{{"title", ""}, {"action", "recommened.misscall"}, {"params", "{\"calltype\":1}"}});
        rows += record("chat.location.new", QJsonObject{{"title", ""}, {"params", "{\"latitude\":10.5,\"longitude\":106.5}"}});
        rows += record("share.file", QJsonObject{{"title", "report"}, {"href", "https://example.test/f"},
                                                 {"params", "{\"fileExt\":\"pdf\",\"fileSize\":\"9\"}"}});
        rows += record("chat.webcontent", QJsonObject{{"title", "Fixture notice"}, {"href", ""}, {"params", "{\"type\":6}"}});
        auto put = [](const QString& path, const QByteArray& bytes) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile f(path);
            return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
        };
        QVERIFY(put(PcBackup::extractedPath(root, PcBackup::databasePath({}, "7", "zmessage")), rows));
        QVERIFY(put(PcBackup::extractedPath(root, PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\",\"isGroup\":0}\n"));
        std::atomic<bool> cancel{false};
        QString error;
        QVERIFY2(PcBackup::stageImport(root, "7", cancel, &error), qPrintable(error));
        ZaloOfflineStore staged(QDir(root).filePath("offline.db"));
        QCOMPARE(staged.metaValue("parse_version"), QString::number(Network::kMessageParseVersion));
        const Network::MessageContext context("7", false);
        qint64 after = 0;
        QSet<QString> touched;
        int parsed = 0;
        staged.reparseStoredChunk([&](const QJsonObject& raw, bool group, Models::MessageItem* out) {
            QString thread, preview;
            *out = Network::MessageParser(context, raw, group).run(&thread, &preview);
            ++parsed;
            return true;
        }, after, 100, touched);
        QCOMPARE(parsed, 7);
        QVERIFY2(touched.isEmpty(), "importing must store what the live parser shows");
        QHash<QString, QString> types;
        for (const auto& item : staged.loadMessages("42")) types.insert(item.messageType(), item.text);
        QCOMPARE(types.value("location"), QString::fromUtf8("Vị trí được chia sẻ"));
        QCOMPARE(types.value("call"), QString::fromUtf8("Cuộc gọi video nhỡ"));
        QCOMPARE(types.value("file"), QStringLiteral("report.pdf"));
        QVERIFY(types.contains("link"));
        QVERIFY(types.contains("system"));
    }

    void backgroundMergeRunsInSlices() {
        QTemporaryDir tmp;
        auto text = [](const QString& id, const QString& sender, qint64 ts) {
            Zalos::Core::Models::MessageItem item;
            item.id = id;
            item.senderId = sender;
            item.setMessageType(u"text");
            item.text = "fixture " + id;
            item.ts = ts;
            return item;
        };
        const QString snapshot = tmp.filePath("snapshot.db");
        {
            ZaloOfflineStore source(tmp.filePath("source.db"));
            source.bindOwner("7");
            for (int i = 0; i < 60; ++i) QVERIFY(source.saveMessage("42", text(QString::number(100 + i), "42", 1796100000000 + i)));
            QVERIFY(source.addReactionEvent("101", "42", "/-heart", "e1", 1));
            QVERIFY(ZaloOfflineStore::snapshotAt(source.databasePath(), snapshot, "7"));
            QVERIFY(!ZaloOfflineStore::snapshotAt(source.databasePath(), tmp.filePath("other.db"), "8"));
        }
        const QString live = tmp.filePath("live.db");
        ZaloOfflineStore store(live);
        store.bindOwner("7");
        QVERIFY(store.recordRecall("42", "110", "undo", "42", "placeholder", 1796100000010));
        const auto worker = ZaloOfflineStore::openWorker(live, store.ftsAvailable());
        QVERIFY(worker);
        QVERIFY(!ZaloOfflineStore::openWorker(tmp.filePath("missing.db"), true));

        ZaloOfflineStore::MergeOptions options;
        options.background = true;
        options.chunkRows = 7;
        options.owner = "8";
        auto merged = worker->mergeFromSnapshot(snapshot, options);
        QVERIFY(!merged.ok && merged.cancelled);
        QCOMPARE(store.loadMessages("42").size(), 1);

        std::atomic<bool> cancel{false};
        int liveSaves = 0;
        options.owner = "7";
        options.cancel = &cancel;
        options.progress = [&](qreal) {
            cancel = true;
        };
        merged = worker->mergeFromSnapshot(snapshot, options);
        QVERIFY(!merged.ok && merged.cancelled);
        QCOMPARE(merged.messagesAdded, 7);

        cancel = false;
        qreal last = 0;
        options.progress = [&](qreal value) { last = value; };
        std::atomic<bool> done{false};
        std::unique_ptr<QThread> thread(QThread::create([&] {
            const auto own = ZaloOfflineStore::openWorker(live, true);
            merged = own->mergeFromSnapshot(snapshot, options);
            done = true;
        }));
        thread->start();
        while (!done) {
            if (store.saveMessage("43", text(QString::number(9000 + liveSaves), "43", 1796200000000 + liveSaves))) ++liveSaves;
            else QFAIL("a live message must be saved while an import runs");
            QThread::msleep(1);
        }
        QVERIFY(thread->wait(10000));
        QVERIFY2(merged.ok, qPrintable(merged.error));
        QCOMPARE(merged.messagesAdded, 52);
        QCOMPARE(last, 1.0);
        QVERIFY(liveSaves > 0);
        QCOMPARE(store.loadMessages("43").size(), liveSaves);
        const auto rows = store.loadMessages("42");
        QCOMPARE(rows.size(), 60);
        for (const auto& row : rows) QCOMPARE(row.isRecalled, row.id == "110");
        QCOMPARE(store.reactionEventsOf("101").size(), 1);
        if (store.ftsReady()) {
            QCOMPARE(store.searchMessages("fixture 159").size(), 1);
            QVERIFY(store.searchMessages("fixture 110").isEmpty());
        }
        const auto again = worker->mergeFromSnapshot(snapshot, options);
        QVERIFY(again.ok);
        QCOMPARE(again.messagesAdded, 0);
    }
    void exportDropsHiddenTextFromTheSearchIndex() {
        QTemporaryDir tmp;
        ZaloOfflineStore store(tmp.filePath("live.db"));
        if (!store.ftsAvailable()) QSKIP("no FTS5");
        store.bindOwner("7");
        for (const QString& conv : {QStringLiteral("42"), QStringLiteral("43")}) {
            Zalos::Core::Models::MessageItem item;
            item.id = "1" + conv;
            item.senderId = conv;
            item.setMessageType(u"text");
            item.text = conv == "42" ? "visiblefixture" : "hiddenfixture";
            item.ts = 1796100000000;
            QVERIFY(store.saveMessage(conv, item));
        }
        DataTransfer transfer(&store, nullptr);
        transfer.setHiddenThreadsProvider([] { return QSet<QString>{"43"}; });
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        const QString path = tmp.filePath("b.zbak");
        transfer.startExport(path, true, false, false, false, false);
        QVERIFY(transfer.busy());
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY2(exported.first().at(0).toBool(), qPrintable(exported.first().at(2).toString()));
        ZaloOfflineStore target(tmp.filePath("target.db"));
        target.bindOwner("7");
        DataTransfer importer(&target, nullptr);
        QSignalSpy imported(&importer, &DataTransfer::importFinished);
        importer.startImport(path);
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000);
        QVERIFY2(imported.first().at(0).toBool(), qPrintable(imported.first().at(3).toString()));
        QCOMPARE(imported.first().at(1).toInt(), 1);
        QCOMPARE(target.loadMessages("42").size(), 1);
        QVERIFY(target.loadMessages("43").isEmpty());
    }
    void damagedBackupsAreRefused() {
        QTemporaryDir tmp;
        DataTransfer::setLanguage(QStringLiteral("en"));
        ZaloOfflineStore source(tmp.filePath("source.db"));
        source.bindOwner("7");
        Zalos::Core::Models::MessageItem item;
        item.id = "101";
        item.senderId = "42";
        item.setMessageType(u"text");
        item.text = "fixture";
        item.ts = 1796100000000;
        QVERIFY(source.saveMessage("42", item));
        DataTransfer exporter(&source, nullptr);
        QSignalSpy exported(&exporter, &DataTransfer::exportFinished);
        const QString path = tmp.filePath("good.zbak");
        exporter.startExport(path, true, false, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY(exported.first().at(0).toBool());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray good = file.readAll();
        file.close();

        const qsizetype footer = good.size() - 16;
        const qsizetype manifest = qFromBigEndian<quint64>(good.constData() + footer);
        const qsizetype name = 8 + 4;
        QCOMPARE(good.mid(name, 10), QByteArray("offline.db"));
        const auto patched = [&good](qsizetype at, const QByteArray& bytes) { return QByteArray(good).replace(at, bytes.size(), bytes); };
        QByteArray emptied = good.left(8) + good.mid(manifest);
        qToBigEndian<quint64>(8, emptied.data() + emptied.size() - 16);

        ZaloOfflineStore target(tmp.filePath("target.db"));
        target.bindOwner("7");
        DataTransfer importer(&target, nullptr);
        const auto outcome = [&](const QByteArray& bytes, bool cancel = false) {
            const QString broken = tmp.filePath("broken.zbak");
            if (!write(broken, bytes)) return QStringLiteral("cannot write");
            QSignalSpy imported(&importer, &DataTransfer::importFinished);
            importer.startImport(broken);
            if (cancel) importer.cancel();
            if (!QTest::qWaitFor([&]() { return imported.size() == 1 && !importer.busy(); }, 10000)) return QStringLiteral("no answer");
            return imported.first().at(0).toBool() ? QStringLiteral("ok") : imported.first().at(3).toString();
        };

        const QString invalid = QStringLiteral("This file is not a valid Zalos backup.");
        QCOMPARE(outcome(good.left(20)), invalid);
        QCOMPARE(outcome(patched(0, "X")), invalid);
        const QString unsupported = QStringLiteral("The backup file is corrupted or unsupported.");
        QCOMPARE(outcome(patched(footer + 12, "XXXX")), unsupported);
        QCOMPARE(outcome(patched(footer + 11, "\x02")), unsupported);
        QCOMPARE(outcome(patched(footer, QByteArray(8, '\x7f'))), unsupported);
        QCOMPARE(outcome(patched(footer - 2, "\xff\xff")), QStringLiteral("Backup verification failed."));
        const QString damaged = QStringLiteral("Backup checksum verification failed.");
        QCOMPARE(outcome(patched(manifest - 5, "\xff\xff\xff\xff")), damaged);
        QCOMPARE(outcome(patched(name, "0ffline.db")), damaged);
        const QString unsafe = QStringLiteral("Backup contains an unsafe path.");
        QCOMPARE(outcome(patched(name, "../ine.dbx")), unsafe);
        QCOMPARE(outcome(patched(8, QByteArray(4, '\0'))), unsafe);
        QCOMPARE(outcome(emptied), QStringLiteral("Backup is missing expected entries."));
        QCOMPARE(outcome(good, true), QStringLiteral("Import cancelled or account changed."));
        target.bindOwner("8");
        QCOMPARE(outcome(good), QStringLiteral("This backup belongs to a different Zalo account."));
        target.bindOwner("7");
        QVERIFY(target.loadMessages("42").isEmpty());
        QCOMPARE(outcome(good), QStringLiteral("ok"));
        QCOMPARE(target.loadMessages("42").size(), 1);
        DataTransfer::setLanguage(QStringLiteral("vi"));
    }
    void videoDoesNotUsePlaybackBytesAsThumbnail() {
        QTemporaryDir tmp;
        const QString playback = "https://example.test/clip.mp4";
        const QString thumbnail = "https://example.test/clip.jpg";
        const QJsonObject record{{"msgId", "101"}, {"cliMsgId", "201"}, {"fromUid", "42"}, {"toUid", "42"},
            {"originMsgType", "chat.video.msg"}, {"msgType", 18}, {"sendDttm", "1796100000000"},
            {"message", QJsonObject{{"oriUrl", playback}, {"thumbUrl", thumbnail}}}};
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zmessage")),
                      QJsonDocument(record).toJson(QJsonDocument::Compact) + '\n'));
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\"}\n"));
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::resourcePath(record, playback, "videos", "7")), "fixture video"));
        std::atomic<bool> cancel{false};
        QString error;
        const QString liveDb = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("offline.db");
        const bool liveExisted = QFile::exists(liveDb);
        QVERIFY2(PcBackup::stageImport(tmp.path(), "7", cancel, &error), qPrintable(error));
        if (!liveExisted) QVERIFY(!QFile::exists(liveDb));
        auto db = Db::Database::open(tmp.filePath("media_index.db"), Db::OpenMode::ReadWriteCreate);
        QVERIFY(db.isOpen());
        Db::Query rows(db);
        QVERIFY(rows.exec(QStringLiteral("SELECT url FROM media_items ORDER BY url")));
        QVERIFY(rows.next());
        QCOMPARE(rows.textAt(0), playback);
        QVERIFY(!rows.next());
    }
    void unsupportedPcExportPreservesDestination() {
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        Zalos::Core::Models::MessageItem message;
        message.id = "101";
        message.senderId = "42";
        message.setMessageType(u"text");
        message.ts = QDateTime::currentMSecsSinceEpoch();
        QVERIFY(store.saveMessage("42", message, {{"msgType", "chat.unmapped.fixture"}}, true));
        const auto destination = tmp.filePath("existing.zl.zip");
        QVERIFY(write(destination, "original backup"));
        DataTransfer transfer(&store, nullptr);
        transfer.setPcKeyProvider([](const QString&, DataTransfer::PcKeyResult callback) {
            callback(std::make_shared<PcBackup::Key>(QByteArray("0123456789abcdef0123456789abcdef")));
        });
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        transfer.startExport(destination, true, false, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY(!exported.first().at(0).toBool());
        QFile file(destination);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("original backup"));
        const auto status = exported.first().at(2).toString();
        QVERIFY2(status.contains("tên tệp khác") || status.contains("another file name"), qPrintable(status));
        file.close();
        const auto fresh = tmp.filePath("fresh.zl.zip");
        transfer.startExport(fresh, true, false, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
        QVERIFY(exported.at(1).at(0).toBool());
        QVERIFY(QFileInfo::exists(fresh));
        const auto skipped = exported.at(1).at(2).toString();
        QVERIFY2(skipped.contains(".zbak"), qPrintable(skipped));
    }
    void hiddenThreadsStayOutOfPcExport() {
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        for (const QString& conv : {QStringLiteral("42"), QStringLiteral("43")}) {
            Zalos::Core::Models::MessageItem message;
            message.id = conv == QLatin1String("42") ? QStringLiteral("101") : QStringLiteral("102");
            message.senderId = conv;
            message.setMessageType(u"text");
            message.text = "fixture " + conv;
            message.ts = QDateTime::currentMSecsSinceEpoch();
            QVERIFY(store.saveMessage(conv, message, {{"msgType", "webchat"}, {"content", message.text}}, false));
        }
        const QByteArray key("0123456789abcdef0123456789abcdef");
        DataTransfer transfer(&store, nullptr);
        transfer.setPcKeyProvider([key](const QString&, DataTransfer::PcKeyResult callback) {
            callback(std::make_shared<PcBackup::Key>(key));
        });
        transfer.setHiddenThreadsProvider([] { return QSet<QString>{QStringLiteral("43")}; });
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        const auto path = tmp.filePath("hidden.zl.zip");
        transfer.startExport(path, true, false, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY2(exported.first().at(0).toBool(), qPrintable(exported.first().at(2).toString()));
        std::atomic<bool> cancel{false};
        QString error;
        QVERIFY2(PcBackup::unpack(path, tmp.filePath("out"), "7", testKey(key), cancel, &error), qPrintable(error));
        QFile messages(PcBackup::extractedPath(tmp.filePath("out"), PcBackup::databasePath({}, "7", "zmessage")));
        QVERIFY(messages.open(QIODevice::ReadOnly));
        const auto body = messages.readAll();
        QVERIFY(body.contains("fixture 42"));
        QVERIFY(!body.contains("fixture 43"));
    }
    void rescuedAttachmentRelinksPcRecord() {
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        const QString oldUrl = "https://example.test/expired.jpg";
        const QString oldThumb = "https://example.test/expired-thumb.jpg";
        const QString newUrl = "https://example.test/rescued.jpg";
        const QJsonObject record{{"msgId", "101"}, {"cliMsgId", "201"}, {"fromUid", "42"}, {"toUid", "42"},
            {"originMsgType", "chat.photo"}, {"msgType", 2}, {"sendDttm", "1796100000000"},
            {"message", QJsonObject{{"oriUrl", oldUrl}, {"hdUrl", oldUrl}, {"normalUrl", oldUrl}, {"thumbUrl", oldThumb}}}};
        Zalos::Core::Models::MessageItem item;
        item.id = "101";
        item.cliMsgId = "201";
        item.senderId = "42";
        item.setMessageType(u"image");
        item.setHref(oldUrl);
        item.setMediaUrl(oldThumb);
        item.ts = 1796100000000LL;
        QVERIFY(store.saveMessage("42", item, PcBackup::toWire(record), false));
        const ZaloOfflineStore::AttachmentCandidate candidate{"42", "image", "101", "pc-101", oldThumb, oldUrl, newUrl, newUrl, 10};
        QVERIFY(store.restoreAttachment(candidate));
        const auto message = PcBackup::toPc(store.rawMessage("101"), "7", false).value("message").toObject();
        for (const char* key : {"oriUrl", "hdUrl", "normalUrl", "thumbUrl"})
            QCOMPARE(message.value(QLatin1String(key)).toString(), newUrl);
    }
    void resaveKeepsArchivedAttachment() {
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        const QString rescued = "https://example.test/rescued.jpg";
        const QString expired = "https://example.test/expired.jpg";
        store.setArchivedLookup([rescued](const QString& url) { return url == rescued; });
        Zalos::Core::Models::MessageItem item;
        item.id = "101";
        item.senderId = "42";
        item.setMessageType(u"image");
        item.setHref(rescued);
        item.setMediaUrl(rescued);
        item.ts = 1796100000000LL;
        QVERIFY(store.saveMessage("42", item, {{"msgType", "chat.photo"}, {"content", QJsonObject{{"href", rescued}}}}, false));
        item.setHref(expired);
        item.setMediaUrl(expired);
        QVERIFY(store.saveMessage("42", item, {{"msgType", "chat.photo"}, {"content", QJsonObject{{"href", expired}}}}, false));
        auto stored = store.loadMessages("42");
        QCOMPARE(stored.size(), 1);
        QCOMPARE(stored.first().href(), rescued);
        QCOMPARE(stored.first().mediaUrl(), rescued);
        QCOMPARE(store.rawMessage("101").value("content").toObject().value("href").toString(), rescued);
        const QString fresh = "https://example.test/fresh.jpg";
        store.setArchivedLookup([rescued, fresh](const QString& url) { return url == rescued || url == fresh; });
        item.setHref(fresh);
        item.setMediaUrl(fresh);
        QVERIFY(store.saveMessage("42", item, {{"msgType", "chat.photo"}, {"content", QJsonObject{{"href", fresh}}}}, false));
        stored = store.loadMessages("42");
        QCOMPARE(stored.first().href(), fresh);
    }
    void pcExportDoesNotAppendExtensionToSelectedPath() {
        QTemporaryDir tmp;
        const auto selected = tmp.filePath("selected");
        const auto suffixed = selected + ".zl.zip";
        QVERIFY(write(suffixed, "existing backup"));
        DataTransfer transfer(nullptr, nullptr);
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        transfer.startPcBackupExport(selected, true, false, false, false, false);
        QCOMPARE(exported.size(), 1);
        QVERIFY(!exported.first().at(0).toBool());
        QVERIFY(exported.first().at(2).toString().contains(".zl.zip"));
        QVERIFY(!QFileInfo::exists(selected));
        QFile existing(suffixed);
        QVERIFY(existing.open(QIODevice::ReadOnly));
        QCOMPARE(existing.readAll(), QByteArray("existing backup"));
    }
    void pcFileKeepsOriginalName() {
        QTemporaryDir tmp;
        const QString title = QString::fromUtf8("Tệp đính kèm thử.txt");
        const QString url = "https://example.test/opaque-download";
        const QJsonObject record{{"msgId", "101"}, {"cliMsgId", "201"}, {"fromUid", "42"}, {"toUid", "42"},
            {"originMsgType", "share.file"}, {"msgType", 19}, {"sendDttm", "1796100000000"},
            {"message", QJsonObject{{"title", title}, {"href", url}}}};
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zmessage")),
                      QJsonDocument(record).toJson(QJsonDocument::Compact) + '\n'));
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\"}\n"));
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::resourcePath(record, url, "files", "7")), "fixture attachment"));
        std::atomic<bool> cancel{false};
        QString error;
        QVERIFY2(PcBackup::stageImport(tmp.path(), "7", cancel, &error), qPrintable(error));
        {
            auto db = Db::Database::open(tmp.filePath("media_index.db"), Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            Db::Query rows(db);
            QVERIFY(rows.exec(QStringLiteral("SELECT file_name, local_path FROM media_items")));
            QVERIFY(rows.next());
            QCOMPARE(rows.textAt(0), title);
            QFile staged(tmp.filePath("media/" + rows.textAt(1)));
            QVERIFY(staged.open(QIODevice::ReadOnly));
            QCOMPARE(staged.readAll(), QByteArray("fixture attachment"));
            QVERIFY(!rows.next());
        }
    }
    void malformedPcDatabasesAreRejected() {
        const QList<QByteArray> payloads{QByteArray("bad"), QByteArray("SQLite format 3\0", 16) + QByteArray(64, '\1'),
            QByteArray("{\"msgId\":\"1\",\"fromUid\":\"42\"}\n")};
        for (const auto& payload : payloads) {
            QTemporaryDir tmp;
            QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zmessage")), payload));
            QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\"}\n"));
            std::atomic<bool> cancel{false};
            QString error;
            QVERIFY(!PcBackup::stageImport(tmp.path(), "7", cancel, &error));
        }
    }
    void recalledPcRecord() {
        QTemporaryDir tmp;
        QJsonObject row{{"msgId", "101"}, {"cliMsgId", "201"}, {"fromUid", "42"}, {"toUid", "42"},
            {"originMsgType", "chat.undo"}, {"msgType", 20}, {"message", "recalled-content"}, {"sendDttm", "1796100000000"}};
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zmessage")),
                      QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n'));
        QVERIFY(write(PcBackup::extractedPath(tmp.path(), PcBackup::databasePath({}, "7", "zconversation")),
                      "{\"userId\":\"42\",\"isGroup\":false}\n"));
        std::atomic<bool> cancel{false}; QString error;
        QVERIFY2(PcBackup::stageImport(tmp.path(), "7", cancel, &error), qPrintable(error));
        ZaloOfflineStore store; QVERIFY(store.initializeDatabase(tmp.filePath("offline.db")));
        const auto messages = store.loadMessages("42"); QCOMPARE(messages.size(), 1);
        QVERIFY(messages.first().isRecalled);
        QVERIFY(messages.first().text != "recalled-content");
        QTemporaryDir english;
        QVERIFY(write(PcBackup::extractedPath(english.path(), PcBackup::databasePath({}, "7", "zmessage")),
                      QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n'));
        QVERIFY(write(PcBackup::extractedPath(english.path(), PcBackup::databasePath({}, "7", "zconversation")),
                      "{\"userId\":\"42\",\"isGroup\":false}\n"));
        QVERIFY2(PcBackup::stageImport(english.path(), "7", cancel, &error, true), qPrintable(error));
        ZaloOfflineStore englishStore; QVERIFY(englishStore.initializeDatabase(english.filePath("offline.db")));
        QCOMPARE(englishStore.loadMessages("42").first().text, QStringLiteral("Message recalled"));
    }
    void pcImportRestoresAttachmentsWithinGuards() {
        QTemporaryDir tmp;
        const auto oldData = qgetenv("XDG_DATA_HOME");
        auto restoreEnv = qScopeGuard([&] { if (oldData.isNull()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", oldData); });
        qputenv("XDG_DATA_HOME", tmp.filePath("data").toUtf8());
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto save = [&](const QString& id, const QString& cli, const QString& type, const QString& href, bool recalled) {
            Zalos::Core::Models::MessageItem item;
            item.id = id;
            item.cliMsgId = cli;
            item.senderId = "42";
            item.setMessageType(type);
            item.setMediaUrl(href);
            item.setHref(href);
            item.text = "kept " + id;
            item.ts = now;
            item.isRecalled = recalled;
            const QString msgType = type == "file" ? "share.file" : "chat.photo";
            return store.saveMessage("42", item, {{"msgType", msgType}, {"content", QJsonObject{{"href", href}, {"thumb", href}}}}, false);
        };
        const QString urlE = "https://example.test/e.jpg";
        QVERIFY(save("9001", "6001", "image", "https://example.test/expired-a.jpg", false));
        QVERIFY(save("9002", "6002", "image", "https://example.test/expired-b.jpg", true));
        QVERIFY(save("9003", "6003", "file", "https://example.test/expired-c.pdf", false));
        QVERIFY(save("9004", "6004", "image", urlE, false));
        QVERIFY(save("9006", "6006", "image", "https://example.test/expired-g.jpg", false));
        QVERIFY(save("9007", "6009", "image", "https://example.test/expired-h.jpg", false));
        QVERIFY(save("9008", "6010", "image", "https://example.test/expired-i.jpg", false));
        const auto content = tmp.filePath("input");
        QByteArray rows;
        auto photo = [&](const QString& msgId, const QString& cli, const QString& from, const QString& url, bool withFile) {
            QJsonObject row{{"msgId", msgId}, {"cliMsgId", cli}, {"fromUid", from}, {"toUid", "42"}, {"msgType", 2},
                {"originMsgType", "chat.photo"}, {"message", QJsonObject{{"oriUrl", url}, {"thumbUrl", url}}},
                {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
            rows += QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
            if (withFile) QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(row, url, "photos", "7")), "bytes-" + msgId.toUtf8()));
        };
        photo("7181097191601_000", "6001", "42", "https://example.test/pc-a.jpg", true);
        photo("7181097191602_000", "6002", "42", "https://example.test/pc-b.jpg", true);
        photo("7181097191603_000", "6003", "42", "https://example.test/pc-c.jpg", true);
        photo("7181097191604_000", "6004", "42", "https://example.test/pc-d.jpg", true);
        photo("7181097191605_000", "6005", "42", urlE, true);
        photo("7181097191606_000", "6006", "42", "https://example.test/pc-g.jpg", false);
        photo("7181097191607_000", "6001", "43", "https://example.test/pc-f.jpg", true);
        auto variants = [&](const QString& msgId, const QString& cli, const QString& ori, const QString& thumb, const QString& stored) {
            QJsonObject row{{"msgId", msgId}, {"cliMsgId", cli}, {"fromUid", "42"}, {"toUid", "42"}, {"msgType", 2},
                {"originMsgType", "chat.photo"}, {"message", QJsonObject{{"oriUrl", ori}, {"thumbUrl", thumb}}},
                {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
            rows += QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
            QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(row, stored, "photos", "7")), "bytes-" + msgId.toUtf8()));
        };
        variants("7181097191609_000", "6009", "https://example.test/pc-h.jpg", "https://example.test/pc-h-thumb.jpg",
                 "https://example.test/pc-h-thumb.jpg");
        variants("7181097191610_000", "6010", "https://example.test/pc-i.jpg", "https://example.test/pc-i-thumb.jpg",
                 "https://example.test/pc-i.jpg");
        QJsonObject reply{{"msgId", "7181097191608_000"}, {"cliMsgId", "6008"}, {"fromUid", "42"}, {"toUid", "42"},
            {"msgType", 1}, {"originMsgType", "webchat"}, {"message", "reply"}, {"dName", "Friend"},
            {"sendDttm", QString::number(now + 1)}, {"quote", QJsonObject{{"globalMsgId", "0"}, {"msgId", "7181097191601_000"}, {"msg", "photo"}}}};
        rows += QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n';
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zmessage")), rows));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\",\"isGroup\":0}\n"));
        std::atomic<bool> cancel{false}; QString error;
        QVERIFY2(PcBackup::stageImport(content, "7", cancel, &error), qPrintable(error));
        const auto merge = store.mergePcSnapshot(QDir(content).filePath("offline.db"));
        QVERIFY2(merge.ok, qPrintable(merge.error));
        QCOMPARE(merge.messagesAdded, 3);
        MediaArchive archive;
        QVERIFY(archive.bindAccount("7"));
        archive.mergeImportedMedia(content, QDir(content).filePath("media_index.db"));
        QCOMPARE(DataTransfer::restoreAttachments(&store, &archive, merge.attachments).size(), 3);
        QHash<QString, Zalos::Core::Models::MessageItem> byId;
        for (const auto& item : store.loadMessages("42")) byId.insert(item.id, item);
        QCOMPARE(byId.size(), 9);
        QCOMPARE(byId.value("7181097191608_000").quoteMsgId(), QString("9001"));
        QCOMPARE(store.rawMessage("7181097191608_000").value("quote").toObject().value("msgId").toString(), QString("9001"));
        QCOMPARE(byId.value("9007").href(), QString("https://example.test/pc-h-thumb.jpg"));
        QCOMPARE(byId.value("9007").mediaUrl(), QString("https://example.test/pc-h-thumb.jpg"));
        QCOMPARE(byId.value("9008").href(), QString("https://example.test/pc-i.jpg"));
        QCOMPARE(byId.value("9008").mediaUrl(), QString("https://example.test/pc-i.jpg"));
        QCOMPARE(store.rawMessage("9008").value("content").toObject().value("href").toString(), QString("https://example.test/pc-i.jpg"));
        QCOMPARE(store.rawMessage("9008").value("content").toObject().value("thumb").toString(), QString("https://example.test/pc-i.jpg"));
        QCOMPARE(store.rawMessage("9001").value("content").toObject().value("href").toString(), QString("https://example.test/pc-a.jpg"));
        QCOMPARE(store.loadMessages("43").size(), 1);
        QCOMPARE(byId.value("9001").href(), QString("https://example.test/pc-a.jpg"));
        QCOMPARE(byId.value("9001").text, QString("kept 9001"));
        QCOMPARE(byId.value("9001").messageType(), QString("image"));
        QCOMPARE(byId.value("9001").senderId, QString("42"));
        QCOMPARE(byId.value("9001").ts, now);
        QVERIFY(byId.value("9002").isRecalled);
        QVERIFY(byId.value("9002").href().isEmpty());
        QVERIFY(!store.rawMessage("9002").contains("content"));
        QCOMPARE(byId.value("9003").href(), QString("https://example.test/expired-c.pdf"));
        QCOMPARE(byId.value("9004").href(), urlE);
        QCOMPARE(byId.value("9006").href(), QString("https://example.test/expired-g.jpg"));
        const QString local = archive.localPathForUrl(byId.value("9001").href());
        QVERIFY2(!local.isEmpty(), "the restored link must open the imported file");

        ZaloOfflineStore::AttachmentCandidate unsafe{"42", "image", "9006", "x", {}, {}, "file:///etc/passwd", "file:///etc/passwd", 1};
        QVERIFY(!store.restoreAttachment(unsafe));

        auto archived = [&](const QString& url) { return !archive.localPathForUrl(url).isEmpty(); };
        auto rebuilt = byId.value("9001");
        rebuilt.setHref("https://example.test/expired-a.jpg");
        rebuilt.setMediaUrl(rebuilt.href());
        ZaloOfflineStore::keepArchivedAttachment(byId.value("9001"), &rebuilt, archived);
        QCOMPARE(rebuilt.href(), QString("https://example.test/pc-a.jpg"));
        qint64 after = 0; QSet<QString> touched;
        store.reparseStoredChunk([](const QJsonObject& raw, bool, Zalos::Core::Models::MessageItem* out) {
            out->setMessageType(u"image");
            out->text = "kept " + raw.value("content").toObject().value("href").toString().section('/', -1).section('.', 0, 0);
            const QString parsedHref = raw.value("content").toObject().value("href").toString();
            out->setHref(parsedHref);
            out->setMediaUrl(parsedHref);
            return true;
        }, after, 500, touched, archived);
        QCOMPARE(store.loadMessages("42").constFirst().id.isEmpty(), false);
        for (const auto& item : store.loadMessages("42"))
            if (item.id == "9001") QCOMPARE(item.href(), QString("https://example.test/pc-a.jpg"));

        {
            const QString snap = tmp.filePath("export.db");
            const QString idx = tmp.filePath("export_index.db");
            QVERIFY(store.snapshotTo(snap));
            QVERIFY(archive.snapshotIndexTo(idx));
            const QString out = tmp.filePath("reexport");
            QVERIFY2(PcBackup::stageExport(snap, idx, archive.accountDirectory(), out, "7", cancel, &error), qPrintable(error));
            bool found = false;
            for (QDirIterator it(out, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
                QFile file(it.next());
                if (file.open(QIODevice::ReadOnly) && file.readAll() == "bytes-7181097191601_000") found = true;
            }
            QVERIFY2(found, "a Zalo PC re-export must include the restored file");
        }
        {
            Zalos::Core::Models::MessageModel model;
            auto stale = byId.value("9001");
            stale.setHref("https://example.test/expired-a.jpg");
            stale.setMediaUrl(stale.href());
            model.mergeMessages("42", {stale});
            const auto& fresh = byId.value("9001");
            model.setAttachment("42", "9001", fresh.mediaUrl(), fresh.href(), fresh.fileSize());
            QCOMPARE(model.threadOf("42").at(0).href(), QString("https://example.test/pc-a.jpg"));
        }
        archive.removeForMessage("42", "9001");
        QVERIFY2(!QFileInfo::exists(local), "deleting the kept message must remove the restored file");
    }
    void pcImportLinksMessageToArchivedPhotoVariant() {
        QTemporaryDir tmp;
        const auto oldData = qgetenv("XDG_DATA_HOME");
        auto restoreEnv = qScopeGuard([&] { if (oldData.isNull()) qunsetenv("XDG_DATA_HOME"); else qputenv("XDG_DATA_HOME", oldData); });
        qputenv("XDG_DATA_HOME", tmp.filePath("data").toUtf8());
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QString original = "https://example.test/gr/jxl/photo.jxl";
        const QString normal = original + "?jxlstatus=1";
        QJsonObject row{{"msgId", "7181097191701_000"}, {"cliMsgId", "6101"}, {"fromUid", "42"}, {"toUid", "42"}, {"msgType", 2},
            {"originMsgType", "chat.photo"}, {"message", QJsonObject{{"oriUrl", original}, {"normalUrl", normal}, {"thumbUrl", normal}}},
            {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
        const auto content = tmp.filePath("input");
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zmessage")),
                      QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n'));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\",\"isGroup\":0}\n"));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(row, normal, "photos", "7")), "normal-bytes"));
        QVERIFY(PcBackup::resourcePath(row, original, "photos", "7") != PcBackup::resourcePath(row, normal, "photos", "7"));
        std::atomic<bool> cancel{false}; QString error;
        QVERIFY2(PcBackup::stageImport(content, "7", cancel, &error), qPrintable(error));
        const auto merge = store.mergePcSnapshot(QDir(content).filePath("offline.db"));
        QVERIFY2(merge.ok, qPrintable(merge.error));
        MediaArchive archive;
        QVERIFY(archive.bindAccount("7"));
        QCOMPARE(archive.mergeImportedMedia(content, QDir(content).filePath("media_index.db")), 1);
        const auto messages = store.loadMessages("42");
        QCOMPARE(messages.size(), 1);
        QVERIFY2(!archive.localPathForUrl(messages.first().href()).isEmpty(), "the message must open the archived photo");
        QVERIFY2(!archive.localPathForUrl(messages.first().mediaUrl()).isEmpty(), "the preview must use the archived photo");
        const auto raw = store.rawMessage("7181097191701_000").value("content").toObject();
        QVERIFY2(!archive.localPathForUrl(raw.value("href").toString()).isEmpty(), "reparsing must keep the archived photo");
    }
    void pcImportKeepsSharedOriginalAndSkipsEmptyVariants() {
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner("7");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QString shared = "https://example.test/gr/jxl/shared.jxl";
        auto photo = [&](const QString& msgId, const QString& cli, const QJsonObject& urls) {
            QJsonObject row{{"msgId", msgId}, {"cliMsgId", cli}, {"fromUid", "42"}, {"toUid", "42"}, {"msgType", 2},
                {"originMsgType", "chat.photo"}, {"message", urls}, {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
            return row;
        };
        const auto first = photo("7181097191711_000", "6111", QJsonObject{{"oriUrl", shared}, {"thumbUrl", shared}});
        const auto second = photo("7181097191712_000", "6112", QJsonObject{{"oriUrl", shared}, {"thumbUrl", shared + "?thumb=1"}});
        const QString normal = "https://example.test/gr/jxl/empty.jxl?jxlstatus=1";
        const QString hd = "https://example.test/gr/jxl/empty-hd.jxl";
        const auto third = photo("7181097191713_000", "6113", QJsonObject{{"oriUrl", "https://example.test/gr/jxl/empty.jxl"},
            {"hdUrl", hd}, {"normalUrl", normal}, {"thumbUrl", normal}});
        const auto content = tmp.filePath("input");
        QByteArray rows;
        for (const auto& row : {first, second, third}) rows += QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zmessage")), rows));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::databasePath({}, "7", "zconversation")), "{\"userId\":\"42\",\"isGroup\":0}\n"));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(first, shared, "photos", "7")), "shared-bytes"));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(second, shared + "?thumb=1", "photos", "7")), "thumb-bytes"));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(third, hd, "photos", "7")), ""));
        QVERIFY(write(PcBackup::extractedPath(content, PcBackup::resourcePath(third, normal, "photos", "7")), "normal-bytes"));
        std::atomic<bool> cancel{false}; QString error;
        QVERIFY2(PcBackup::stageImport(content, "7", cancel, &error), qPrintable(error));
        const auto merge = store.mergePcSnapshot(QDir(content).filePath("offline.db"));
        QVERIFY2(merge.ok, qPrintable(merge.error));
        QHash<QString, Zalos::Core::Models::MessageItem> byId;
        for (const auto& item : store.loadMessages("42")) byId.insert(item.id, item);
        QCOMPARE(byId.value("7181097191712_000").href(), shared);
        QCOMPARE(byId.value("7181097191713_000").href(), normal);
    }
    void importExportMerge() {
        QTemporaryDir tmp;
        const auto content = tmp.filePath("input");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonObject pc{{"msgId", "9007199254740993"}, {"cliMsgId", "4001"},
            {"fromUid", "42"}, {"toUid", "42"}, {"msgType", 1}, {"originMsgType", "webchat"},
            {"message", QString::fromUtf8("Tiếng Việt 😀\nDòng thứ hai")}, {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
        auto group = pc; group["msgId"] = "9007199254740994"; group["cliMsgId"] = "4002"; group["toUid"] = "g99";
        auto photo = group; photo["msgId"] = "9007199254740995"; photo["cliMsgId"] = "4003"; photo["msgType"] = 2;
        const QString url = "https://example.test/photo.jpg";
        photo["originMsgType"] = "chat.photo"; photo["message"] = QJsonObject{{"oriUrl", url}, {"thumbUrl", url}};
        QByteArray rows;
        for (const auto& row : {pc, group, photo}) rows += QJsonDocument(row).toJson(QJsonDocument::Compact) + '\n';
        QVERIFY(write(PcBackup::databasePath(content, "7", "zmessage"), rows));
        QVERIFY(write(PcBackup::databasePath(content, "7", "zconversation"), "{\"userId\":\"42\",\"isGroup\":0}\n{\"userId\":\"g99\",\"isGroup\":1}\n"));
        QVERIFY(write(QDir(content).filePath(PcBackup::resourcePath(photo, url, "photos", "7")), "photo-bytes"));
        const QByteArray key("0123456789abcdef0123456789abcdef");
        std::atomic<bool> cancel{false}; QString error;
        const auto archive = tmp.filePath("in.zl.zip");
        QVERIFY2(PcBackup::pack(content, archive, testKey(key), cancel, &error), qPrintable(error));
        const auto extracted = tmp.filePath("extracted");
        QVERIFY2(PcBackup::unpack(archive, extracted, "7", testKey(key), cancel, &error), qPrintable(error));
        QVERIFY2(PcBackup::stageImport(extracted, "7", cancel, &error), qPrintable(error));
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db"))); store.bindOwner("7"); QCOMPARE(store.ownerUid(), QString("7"));
        auto merge = store.mergeFromSnapshot(QDir(extracted).filePath("offline.db"));
        QVERIFY2(merge.ok, qPrintable(merge.error)); QCOMPARE(merge.messagesAdded, 3);
        QCOMPARE(store.loadMessages("42").first().text, pc.value("message").toString());
        bool previewFound = false;
        for (const auto& conversation : store.loadConversations()) {
            if (conversation.id != "42") continue;
            previewFound = true;
            QCOMPARE(conversation.lastMessage, QString::fromUtf8("Tiếng Việt 😀 Dòng thứ hai"));
        }
        QVERIFY(previewFound);
        QCOMPARE(store.loadMessages("99").size(), 2);
        merge = store.mergeFromSnapshot(QDir(extracted).filePath("offline.db"));
        QVERIFY(merge.ok); QCOMPARE(merge.messagesAdded, 0);
        QVERIFY(store.markRecalled("99", "9007199254740994", "Recalled"));
        auto repeated = store.loadMessages("99").last();
        repeated.id = "9007199254740996"; repeated.cliMsgId = "4004";
        auto repeatedRaw = store.rawMessage("9007199254740995");
        repeatedRaw["msgId"] = repeated.id; repeatedRaw["cliMsgId"] = repeated.cliMsgId; repeatedRaw["idTo"] = "100";
        QVERIFY(store.saveMessage("100", repeated, repeatedRaw, true));
        Zalos::Core::Models::MessageItem notice;
        notice.id = "sys-99-local-notice";
        notice.senderId = "system";
        notice.setMessageType(u"system");
        notice.text = "Local system notice";
        notice.ts = now;
        QVERIFY(store.saveMessage("99", notice, {}, true));
        auto serverNotice = notice;
        serverNotice.id = "9007199254740997";
        serverNotice.cliMsgId = "4005";
        serverNotice.senderId = "42";
        const QJsonObject noticeBody{{"title", "Server system notice"}};
        QVERIFY(store.saveMessage("99", serverNotice, {{"msgType", "chat.list.action"}, {"content", noticeBody}}, true));
        const auto snapshot = tmp.filePath("snapshot.db"); QVERIFY(store.snapshotTo(snapshot));
        const auto exported = tmp.filePath("output");
        PcBackup::ExportCounts exportCounts;
        QVERIFY2(PcBackup::stageExport(snapshot, QDir(extracted).filePath("media_index.db"), QDir(extracted).filePath("media"), exported, "7", cancel, &error, &exportCounts), qPrintable(error));
        QCOMPARE(exportCounts.localNotices, 1);
        QFile output(PcBackup::databasePath(exported, "7", "zmessage")); QVERIFY(output.open(QIODevice::ReadOnly));
        const auto data = output.readAll();
        QVERIFY(!data.contains("9007199254740994")); QVERIFY(data.contains("9007199254740993"));
        QVERIFY(!data.contains("Local system notice"));
        QVERIFY(data.contains("Server system notice"));
        QVERIFY(QFileInfo::exists(QDir(exported).filePath(PcBackup::resourcePath(photo, url, "photos", "7"))));
        auto repeatedPc = photo; repeatedPc["toUid"] = "g100"; repeatedPc["msgId"] = repeated.id; repeatedPc["cliMsgId"] = repeated.cliMsgId;
        QVERIFY(QFileInfo::exists(QDir(exported).filePath(PcBackup::resourcePath(repeatedPc, url, "photos", "7"))));
        {
            const QString badIndex = tmp.filePath("bad_media_index.db");
            QVERIFY(QFile::copy(QDir(extracted).filePath("media_index.db"), badIndex));
            {
                auto index = Db::Database::open(badIndex, Db::OpenMode::ReadWriteCreate);
                QVERIFY(index.isOpen());
                Db::Query update(index);
                QVERIFY(update.exec(QStringLiteral("UPDATE media_items SET conv_id = ''")));
                update.finish();
                index.close();
            }
            PcBackup::ExportCounts badIndexCounts;
            QVERIFY2(PcBackup::stageExport(snapshot, badIndex, QDir(extracted).filePath("media"), tmp.filePath("output-bad-index"), "7",
                                           cancel, &error, &badIndexCounts), qPrintable(error));
            QCOMPARE(badIndexCounts.missingMedia, 0);
            QCOMPARE(badIndexCounts.unsupportedMedia, 2);
        }
        {
            auto index = Db::Database::open(QDir(extracted).filePath("media_index.db"), Db::OpenMode::ReadWriteCreate);
            QVERIFY(index.isOpen());
            Db::Query paths(index);
            QVERIFY(paths.exec(QStringLiteral("SELECT local_path FROM media_items")));
            while (paths.next()) QVERIFY(QFile::remove(QDir(extracted).filePath("media/" + paths.textAt(0))));
            paths.finish();
            index.close();
        }
        const auto withoutMedia = tmp.filePath("output-without-media");
        PcBackup::ExportCounts withoutMediaCounts;
        QVERIFY2(PcBackup::stageExport(snapshot, QDir(extracted).filePath("media_index.db"), QDir(extracted).filePath("media"), withoutMedia, "7", cancel, &error, &withoutMediaCounts), qPrintable(error));
        QCOMPARE(withoutMediaCounts.missingMedia, 2);
        QFile withoutMediaOutput(PcBackup::databasePath(withoutMedia, "7", "zmessage")); QVERIFY(withoutMediaOutput.open(QIODevice::ReadOnly));
        QVERIFY(withoutMediaOutput.readAll().contains("9007199254740995"));
        QVERIFY(!QFileInfo::exists(QDir(withoutMedia).filePath(PcBackup::resourcePath(photo, url, "photos", "7"))));
        QVERIFY2(PcBackup::pack(exported, tmp.filePath("out.zl.zip"), testKey(key), cancel, &error), qPrintable(error));
        {
            QList<qreal> staged, packed;
            const auto tracked = tmp.filePath("output-progress");
            PcBackup::ExportCounts trackedCounts;
            QVERIFY2(PcBackup::stageExport(snapshot, QDir(extracted).filePath("media_index.db"), QDir(extracted).filePath("media"),
                                           tracked, "7", cancel, &error, &trackedCounts,
                                           [&](qreal value) { staged.append(value); }), qPrintable(error));
            QCOMPARE(trackedCounts.missingMedia, withoutMediaCounts.missingMedia);
            QFile first(PcBackup::databasePath(withoutMedia, "7", "zmessage")), second(PcBackup::databasePath(tracked, "7", "zmessage"));
            QVERIFY(first.open(QIODevice::ReadOnly) && second.open(QIODevice::ReadOnly));
            QCOMPARE(second.readAll(), first.readAll());
            QVERIFY2(PcBackup::pack(exported, tmp.filePath("out-progress.zl.zip"), testKey(key), cancel, &error,
                                    [&](qreal value) { packed.append(value); }), qPrintable(error));
            for (const auto* values : {&staged, &packed}) {
                QVERIFY(!values->isEmpty());
                QCOMPARE(values->last(), 1.0);
                QVERIFY(std::is_sorted(values->cbegin(), values->cend()));
            }
            QVERIFY2(PcBackup::unpack(tmp.filePath("out-progress.zl.zip"), tmp.filePath("roundtrip-progress"), "7", testKey(key),
                                      cancel, &error), qPrintable(error));
        }
        QVERIFY2(PcBackup::unpack(tmp.filePath("out.zl.zip"), tmp.filePath("roundtrip"), "7", testKey(key), cancel, &error), qPrintable(error));
        const auto oldConfig = qgetenv("XDG_CONFIG_HOME");
        auto restore = qScopeGuard([&] { if (oldConfig.isNull()) qunsetenv("XDG_CONFIG_HOME"); else qputenv("XDG_CONFIG_HOME", oldConfig); });
        qputenv("XDG_CONFIG_HOME", tmp.filePath("config").toUtf8());
        const auto keyPath = tmp.filePath("config/Zalos/zalo-pc-key");
        QVERIFY(write(keyPath, key)); QVERIFY(QFile::setPermissions(keyPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        ZaloOfflineStore apiStore; QVERIFY(apiStore.initializeDatabase(tmp.filePath("api.db"))); apiStore.bindOwner("7");
        DataTransfer transfer(&apiStore, nullptr); QSignalSpy imported(&transfer, &DataTransfer::importFinished);
        transfer.startImport(archive);
        QCOMPARE(imported.size(), 1);
        QVERIFY(!imported.first().at(0).toBool());
        QVERIFY(!apiStore.hasAnyMessages());
        int keyRequests = 0;
        transfer.setPcKeyProvider([&](const QString&, DataTransfer::PcKeyResult callback) {
            ++keyRequests;
            callback(std::make_shared<PcBackup::Key>(key));
        });
        imported.clear();
        transfer.startImport(archive);
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000);
        QVERIFY2(imported.first().at(0).toBool(), qPrintable(imported.first().at(3).toString()));
        QCOMPARE(imported.first().at(1).toInt(), 3);
        imported.clear(); transfer.startImport(archive);
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000);
        QVERIFY(imported.first().at(0).toBool()); QCOMPARE(imported.first().at(1).toInt(), 0);
        QCOMPARE(keyRequests, 2);
        imported.clear(); transfer.startImport(archive); transfer.cancel();
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000); QVERIFY(!imported.first().at(0).toBool());
        imported.clear(); transfer.startImport(archive); apiStore.bindOwner("8");
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000); QVERIFY(!imported.first().at(0).toBool());
        QVERIFY(!apiStore.hasAnyMessages());
        apiStore.bindOwner("7"); imported.clear(); transfer.startImport(archive);
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000); QVERIFY(imported.first().at(0).toBool());
        QSignalSpy exportedSignal(&transfer, &DataTransfer::exportFinished);
        transfer.startExport(tmp.filePath("api.zl.zip"), true, false, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exportedSignal.size(), 1, 10000);
        QVERIFY2(exportedSignal.first().at(0).toBool(), qPrintable(exportedSignal.first().at(2).toString()));
        QVERIFY2(PcBackup::unpack(tmp.filePath("api.zl.zip"), tmp.filePath("api-export"), "7", testKey(key), cancel, &error), qPrintable(error));
        transfer.setPcKeyProvider([](const QString&, DataTransfer::PcKeyResult callback) { callback({}); });
        imported.clear(); transfer.startImport(archive);
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000); QVERIFY(!imported.first().at(0).toBool());
        QCOMPARE(ZaloOfflineStore::exportSummaryAt(apiStore.databasePath()).messageCount, 3);
        DataTransfer::PcKeyResult pending;
        QString requestedOwner;
        transfer.setPcKeyProvider([&](const QString& owner, DataTransfer::PcKeyResult callback) {
            requestedOwner = owner;
            pending = std::move(callback);
        });
        imported.clear();
        transfer.startImport(archive);
        QCOMPARE(requestedOwner, QString("7"));
        QVERIFY(transfer.busy());
        QVERIFY(pending);
        std::exchange(pending, {})(std::make_shared<PcBackup::Key>(key));
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000);
        QVERIFY(imported.first().at(0).toBool());
        QVERIFY(QFile::remove(keyPath));
        exportedSignal.clear();
        transfer.startExport(tmp.filePath("online.zl.zip"), true, false, false, false, false);
        QVERIFY(pending);
        std::exchange(pending, {})(std::make_shared<PcBackup::Key>(key));
        QTRY_COMPARE_WITH_TIMEOUT(exportedSignal.size(), 1, 10000);
        QVERIFY(exportedSignal.first().at(0).toBool());
        QVERIFY2(PcBackup::unpack(tmp.filePath("online.zl.zip"), tmp.filePath("online-export"), "7", testKey(key), cancel, &error), qPrintable(error));
        imported.clear();
        transfer.startImport(archive);
        QVERIFY(pending);
        transfer.cancel();
        std::exchange(pending, {})(std::make_shared<PcBackup::Key>(key));
        QCOMPARE(imported.size(), 1);
        QVERIFY(!imported.first().at(0).toBool());
        QVERIFY(!transfer.busy());
        imported.clear();
        transfer.startImport(archive);
        QVERIFY(pending);
        apiStore.bindOwner("8");
        std::exchange(pending, {})(std::make_shared<PcBackup::Key>(key));
        QCOMPARE(imported.size(), 1);
        QVERIFY(!imported.first().at(0).toBool());
        QVERIFY(!apiStore.hasAnyMessages());
        apiStore.bindOwner("7");
        QVERIFY(write(keyPath, key));
        QVERIFY(QFile::setPermissions(keyPath, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
        imported.clear();
        transfer.startImport(archive);
        QVERIFY(pending);
        std::exchange(pending, {})({});
        QTRY_COMPARE_WITH_TIMEOUT(imported.size(), 1, 10000);
        QVERIFY(!imported.first().at(0).toBool());
    }
    void hiddenThreadsLeaveNoTraceInAnyTable() {
        QTemporaryDir tmp;
        const QString hidden = QStringLiteral("conv-hiddenfixture");
        ZaloOfflineStore store(tmp.filePath("live.db"));
        store.bindOwner("7");
        for (const QString& conv : {QStringLiteral("42"), hidden}) {
            Zalos::Core::Models::MessageItem item;
            item.id = conv == hidden ? QStringLiteral("msg-hiddenfixture") : QStringLiteral("142");
            item.senderId = conv;
            item.setMessageType(u"text");
            item.text = conv == hidden ? "text hiddenfixture" : "visiblefixture";
            item.ts = 1796100000000;
            QVERIFY(store.saveMessage(conv, item));
        }
        const auto run = [](const Db::Database& db, const QString& sql) {
            Db::Query q(db);
            return q.exec(sql);
        };
        for (const char* sql : {
                 "INSERT OR REPLACE INTO conversations (id, name, last_message) VALUES ('conv-hiddenfixture', 'name hiddenfixture', 'last hiddenfixture')",
                 "INSERT INTO profiles (id, name, avatar) VALUES ('conv-hiddenfixture', 'name hiddenfixture', '')",
                 "INSERT INTO reaction_events (msg_id, uid, icon, event_id) VALUES ('msg-hiddenfixture', 'u-1', '+', 'e-1')",
                 "INSERT INTO reaction_events (msg_id, uid, icon, event_id) VALUES ('gone-hiddenfixture', 'u-1', '+', 'e-2')",
                 "INSERT INTO reaction_events (msg_id, uid, icon, event_id) VALUES ('142', 'u-1', '+', 'e-3')",
                 "INSERT INTO reactions (msg_id, uid, icon) VALUES ('msg-hiddenfixture', 'u-1', '+')",
                 "INSERT INTO unread_reactions (conv_id, msg_id, event_id, uid) VALUES ('conv-hiddenfixture', 'msg-hiddenfixture', 'e-1', 'u-1')",
                 "INSERT OR REPLACE INTO read_points (conv_id, msg_id) VALUES ('conv-hiddenfixture', 'msg-hiddenfixture')",
                 "INSERT INTO message_tombstones (conv_id, msg_id, kind, text) VALUES ('conv-hiddenfixture', 'old-hiddenfixture', 'recall', 'was hiddenfixture')",
                 "INSERT INTO sync_checkpoints (partition, synced_to) VALUES ('oneone/enc-hiddenfixture', 5)",
                 "INSERT OR REPLACE INTO meta (key, value) VALUES ('last_chat', 'conv-hiddenfixture')",
                 "INSERT OR REPLACE INTO meta (key, value) VALUES ('labels_cache', '[\"conv-hiddenfixture\"]')"}) {
            QVERIFY2(run(store.databaseForTesting(), QString::fromLatin1(sql)), sql);
        }
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(tmp.filePath("media"));
        archive.setCacheDirectoryForTesting(tmp.filePath("cache"));
        QVERIFY(archive.bindAccount("7"));
        QVERIFY(write(QDir(archive.accountDirectory()).filePath("photos/shown.jpg"), "shown-bytes"));
        QVERIFY(write(QDir(archive.accountDirectory()).filePath("photos/hiddenfixture.jpg"), "secret-hiddenfixture"));
        {
            Db::Database index = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWrite);
            const QString columns = QStringLiteral("(url_hash, url, msg_id, conv_id, kind, local_path) VALUES ");
            QVERIFY(run(index, "INSERT INTO media_items " + columns + "('h1', 'https://example.test/shown', '142', '42', 'photos', 'photos/shown.jpg')"));
            QVERIFY(run(index, "INSERT INTO media_items " + columns
                                   + "('h2', 'https://example.test/hiddenfixture', 'msg-hiddenfixture', 'conv-hiddenfixture', 'photos', 'photos/hiddenfixture.jpg')"));
            QVERIFY(run(index, "INSERT INTO media_queue (url_hash, url, msg_id, conv_id, kind, file_name, next_retry_ms) VALUES "
                               "('h3', 'https://example.test/queued-hiddenfixture', 'msg-hiddenfixture', 'conv-hiddenfixture', 'files', 'hiddenfixture.pdf', 9000000000000)"));
        }
        DataTransfer transfer(&store, &archive);
        transfer.setHiddenThreadsProvider([hidden] { return QSet<QString>{hidden}; });
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        const QString path = tmp.filePath("clean.zbak");
        transfer.startExport(path, true, true, false, true, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY2(exported.first().at(0).toBool(), qPrintable(exported.first().at(2).toString()));
        const auto entries = backupEntries(path);
        QVERIFY(entries.contains("offline.db"));
        QVERIFY(entries.contains("media_index.db"));
        QCOMPARE(entries.value("media/photos/shown.jpg"), QByteArray("shown-bytes"));
        QVERIFY(entries.value("offline.db").contains("visiblefixture"));
        for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
            QVERIFY2(!it.key().contains("hiddenfixture") && !it.value().contains("hiddenfixture"), qPrintable(it.key()));
        }
        QVERIFY(write(tmp.filePath("copy.db"), entries.value("offline.db")));
        Db::Database copy = Db::Database::open(tmp.filePath("copy.db"), Db::OpenMode::ReadWrite);
        Db::Query q(copy);
        QVERIFY(q.exec(QStringLiteral("SELECT COUNT(*) FROM reaction_events")) && q.next());
        QCOMPARE(q.int64At(0), 1);
        QVERIFY(q.exec(QStringLiteral("SELECT value FROM meta WHERE key = 'owner_uid'")) && q.next());
        QCOMPARE(q.textAt(0), QStringLiteral("7"));
    }
    void failedExportKeepsTheOldBackupAndMissingFilesAreCounted() {
        QTemporaryDir tmp;
        const auto language = qScopeGuard([] { DataTransfer::setLanguage(QStringLiteral("vi")); });
        DataTransfer::setLanguage(QStringLiteral("en"));
        ZaloOfflineStore store(tmp.filePath("live.db"));
        store.bindOwner("7");
        Zalos::Core::Models::MessageItem item;
        item.id = "142";
        item.senderId = "42";
        item.setMessageType(u"text");
        item.text = "fixture";
        item.ts = 1796100000000;
        QVERIFY(store.saveMessage("42", item));
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(tmp.filePath("media"));
        archive.setCacheDirectoryForTesting(tmp.filePath("cache"));
        QVERIFY(archive.bindAccount("7"));
        QVERIFY(write(QDir(archive.accountDirectory()).filePath("photos/a.jpg"), "a-bytes"));
        const auto run = [&archive](const QString& sql) {
            Db::Database index = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWrite);
            Db::Query q(index);
            return q.exec(sql);
        };
        QVERIFY(run("INSERT INTO media_items (url_hash, url, msg_id, conv_id, kind, local_path) VALUES "
                    "('h1', 'https://example.test/a', '142', '42', 'photos', 'photos/a.jpg'), "
                    "('h2', 'https://example.test/b', '142', '42', 'photos', 'photos/b.jpg')"));
        const QString path = tmp.filePath("kept.zbak");
        QVERIFY(write(path, "previous backup"));

        DataTransfer transfer(&store, &archive);
        QSignalSpy exported(&transfer, &DataTransfer::exportFinished);
        QVERIFY(QDir().mkpath(path + ".part/occupied"));
        transfer.startExport(path, true, true, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        QVERIFY(!exported.takeFirst().at(0).toBool());
        QFile kept(path);
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(), QByteArray("previous backup"));
        kept.close();

        QVERIFY(QDir(path + ".part").removeRecursively());
        transfer.startExport(path, true, true, false, false, false);
        QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
        const auto result = exported.takeFirst();
        QVERIFY2(result.at(0).toBool(), qPrintable(result.at(2).toString()));
        QVERIFY2(result.at(2).toString().contains("Skipped 1 attachments"), qPrintable(result.at(2).toString()));
        const auto entries = backupEntries(path);
        QCOMPARE(entries.value("media/photos/a.jpg"), QByteArray("a-bytes"));
        QCOMPARE(QJsonDocument::fromJson(entries.value("manifest.json")).object().value("mediaCount").toInt(), 1);
        QVERIFY(!QFile::exists(path + ".part"));
    }
    void mediaImportCountsOnlyWhatWasCommitted() {
        QTemporaryDir tmp;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(tmp.filePath("media"));
        archive.setCacheDirectoryForTesting(tmp.filePath("cache"));
        QVERIFY(archive.bindAccount("7"));
        const QString content = tmp.filePath("input");
        const QString indexPath = QDir(content).filePath("media_index.db");
        QVERIFY(QDir().mkpath(content + "/media/photos"));
        {
            Db::Database index = Db::Database::open(indexPath, Db::OpenMode::ReadWriteCreate);
            Db::Query q(index);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE media_items (url_hash TEXT, url TEXT, msg_id TEXT, cli_msg_id TEXT, "
                                          "conv_id TEXT, kind TEXT, local_path TEXT, file_name TEXT, msg_ts INTEGER)")));
            QVERIFY(q.exec(QStringLiteral("BEGIN")));
            for (int i = 0; i < 250; ++i) {
                const QString url = QStringLiteral("https://example.test/slice-%1.jpg").arg(i);
                const QString rel = QStringLiteral("photos/%1.jpg").arg(i);
                QVERIFY(write(content + "/media/" + rel, "bytes " + QByteArray::number(i)));
                QVERIFY(q.prepare(QStringLiteral("INSERT INTO media_items VALUES (?, ?, ?, '', '42', 'photos', ?, '', ?)")));
                q.addBindValue(MediaArchive::urlHashOf(url));
                q.addBindValue(url);
                q.addBindValue(QStringLiteral("m-%1").arg(i));
                q.addBindValue(rel);
                q.addBindValue(1796100000000LL + i);
                QVERIFY(q.exec());
            }
            QVERIFY(q.exec(QStringLiteral("COMMIT")));
        }
        const auto run = [&archive](const QString& sql) {
            Db::Database live = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWrite);
            Db::Query q(live);
            return q.exec(sql);
        };
        QVERIFY(run("CREATE TRIGGER refuse BEFORE INSERT ON media_items WHEN new.msg_id = 'm-150' BEGIN SELECT RAISE(ABORT, 'fixture'); END"));
        QSignalSpy archived(&archive, &MediaArchive::mediaArchived);
        bool complete = true;
        QCOMPARE(archive.mergeImportedMedia(content, indexPath, nullptr, {}, true, &complete), 100);
        QVERIFY(!complete);
        QCOMPARE(archive.totalFiles(), 100);
        QCOMPARE(archived.size(), 100);
        const QDir photos(QDir(archive.accountDirectory()).filePath("photos"));
        QCOMPARE(photos.entryList(QDir::Files).size(), 100);

        QVERIFY(run("DROP TRIGGER refuse"));
        QCOMPARE(archive.mergeImportedMedia(content, indexPath, nullptr, {}, true, &complete), 150);
        QVERIFY(complete);
        QCOMPARE(archive.totalFiles(), 250);

        archive.removeForConversation("42");
        QVERIFY(photos.entryList(QDir::Files).isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(QDir(archive.accountDirectory()).entryList({".trash-*"}, QDir::Dirs | QDir::Hidden).isEmpty(), 5000);
    }
};
int main(int argc, char** argv) {
    TestSupport::IsolatedHome home(QStringLiteral("pc-transfer"));
    QCoreApplication app(argc, argv);
    TestPcTransfer tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_pc_transfer.moc"
