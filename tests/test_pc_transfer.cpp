#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QSqlQuery>
#include <QScopeGuard>
#include "core/offline/pc_backup.h"
#include "core/offline/offline_store.h"
#include "core/offline/media_archive.h"
#include "core/offline/data_transfer.h"

using namespace Zalos::Core::Offline;
static PcBackup::KeyPtr testKey(const QByteArray& bytes) { return std::make_shared<PcBackup::Key>(bytes); }
class TestPcTransfer : public QObject {
    Q_OBJECT
    bool write(const QString& path, const QByteArray& data) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        return f.open(QIODevice::WriteOnly) && f.write(data) == data.size();
    }
private slots:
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
        QVERIFY2(PcBackup::stageImport(tmp.path(), "7", cancel, &error), qPrintable(error));
        const QString connection = "video_thumbnail_check";
        const auto remove = qScopeGuard([&] { QSqlDatabase::removeDatabase(connection); });
        auto db = QSqlDatabase::addDatabase("QSQLITE", connection);
        db.setDatabaseName(tmp.filePath("media_index.db"));
        QVERIFY(db.open());
        QSqlQuery rows(db);
        QVERIFY(rows.exec("SELECT url FROM media_items ORDER BY url"));
        QVERIFY(rows.next());
        QCOMPARE(rows.value(0).toString(), playback);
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
        message.messageType = "text";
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
        QVERIFY(status.contains(".zbak"));
        QVERIFY2(status.contains("loại tin nhắn") || status.contains("message type"), qPrintable(status));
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
        const auto name = QStringLiteral("pc_file_name");
        {
            auto db = QSqlDatabase::addDatabase("QSQLITE", name);
            db.setDatabaseName(tmp.filePath("media_index.db"));
            QVERIFY(db.open());
            QSqlQuery rows(db);
            QVERIFY(rows.exec("SELECT file_name, local_path FROM media_items"));
            QVERIFY(rows.next());
            QCOMPARE(rows.value(0).toString(), title);
            QFile staged(tmp.filePath("media/" + rows.value(1).toString()));
            QVERIFY(staged.open(QIODevice::ReadOnly));
            QCOMPARE(staged.readAll(), QByteArray("fixture attachment"));
            QVERIFY(!rows.next());
        }
        QSqlDatabase::removeDatabase(name);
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
    }
    void importExportMerge() {
        QTemporaryDir tmp;
        const auto content = tmp.filePath("input");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonObject pc{{"msgId", "9007199254740993"}, {"cliMsgId", "4001"},
            {"fromUid", "42"}, {"toUid", "42"}, {"msgType", 1}, {"originMsgType", "webchat"},
            {"message", QString::fromUtf8("Tiếng Việt 😀")}, {"dName", "Friend"}, {"sendDttm", QString::number(now)}};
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
        QCOMPARE(store.loadMessages("99").size(), 2);
        merge = store.mergeFromSnapshot(QDir(extracted).filePath("offline.db"));
        QVERIFY(merge.ok); QCOMPARE(merge.messagesAdded, 0);
        QVERIFY(store.markRecalled("9007199254740994", "Recalled"));
        auto repeated = store.loadMessages("99").last();
        repeated.id = "9007199254740996"; repeated.cliMsgId = "4004";
        auto repeatedRaw = store.rawMessage("9007199254740995");
        repeatedRaw["msgId"] = repeated.id; repeatedRaw["cliMsgId"] = repeated.cliMsgId; repeatedRaw["idTo"] = "100";
        QVERIFY(store.saveMessage("100", repeated, repeatedRaw, true));
        Zalos::Core::Models::MessageItem notice;
        notice.id = "sys-99-local-notice";
        notice.senderId = "system";
        notice.messageType = "system";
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
        int localNoticesSkipped = 0;
        QVERIFY2(PcBackup::stageExport(snapshot, QDir(extracted).filePath("media_index.db"), QDir(extracted).filePath("media"), exported, "7", cancel, &error, &localNoticesSkipped), qPrintable(error));
        QCOMPARE(localNoticesSkipped, 1);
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
                QSqlDatabase index = QSqlDatabase::addDatabase("QSQLITE", "bad-media");
                index.setDatabaseName(badIndex);
                QVERIFY(index.open());
                QSqlQuery update(index);
                QVERIFY(update.exec("UPDATE media_items SET conv_id = ''"));
                index.close();
            }
            QSqlDatabase::removeDatabase("bad-media");
            int missing = 0, unsupported = 0;
            QVERIFY2(PcBackup::stageExport(snapshot, badIndex, QDir(extracted).filePath("media"), tmp.filePath("output-bad-index"), "7",
                                           cancel, &error, nullptr, nullptr, &missing, &unsupported), qPrintable(error));
            QCOMPARE(missing, 0);
            QCOMPARE(unsupported, 2);
        }
        {
            QSqlDatabase index = QSqlDatabase::addDatabase("QSQLITE", "missing-media");
            index.setDatabaseName(QDir(extracted).filePath("media_index.db"));
            QVERIFY(index.open());
            QSqlQuery paths(index);
            QVERIFY(paths.exec("SELECT local_path FROM media_items"));
            while (paths.next()) QVERIFY(QFile::remove(QDir(extracted).filePath("media/" + paths.value(0).toString())));
            index.close();
        }
        QSqlDatabase::removeDatabase("missing-media");
        const auto withoutMedia = tmp.filePath("output-without-media");
        int missingMedia = 0;
        QVERIFY2(PcBackup::stageExport(snapshot, QDir(extracted).filePath("media_index.db"), QDir(extracted).filePath("media"), withoutMedia, "7", cancel, &error, nullptr, nullptr, &missingMedia), qPrintable(error));
        QCOMPARE(missingMedia, 2);
        QFile withoutMediaOutput(PcBackup::databasePath(withoutMedia, "7", "zmessage")); QVERIFY(withoutMediaOutput.open(QIODevice::ReadOnly));
        QVERIFY(withoutMediaOutput.readAll().contains("9007199254740995"));
        QVERIFY(!QFileInfo::exists(QDir(withoutMedia).filePath(PcBackup::resourcePath(photo, url, "photos", "7"))));
        QVERIFY2(PcBackup::pack(exported, tmp.filePath("out.zl.zip"), testKey(key), cancel, &error), qPrintable(error));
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
        QCOMPARE(apiStore.exportSummary().messageCount, 3);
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
};
QTEST_GUILESS_MAIN(TestPcTransfer)
#include "test_pc_transfer.moc"
