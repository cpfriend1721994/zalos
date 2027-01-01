#include "test_system_support.h"
#include "core/media/voice_recorder.h"
#include "core/platform/system_tray.h"
#include "core/network/zalo_client_internal.h"
#include "platform/app_updater.h"
#include "core/paint/scene_paint.h"
#include "core/network/app_preferences.h"
#include "core/platform/avatar_image_provider.h"
#include "core/offline/data_transfer.h"
#include "core/crypto/db_cross.h"
#include "core/network/deep_link.h"
#include "core/network/message_parser.h"
#include "core/network/conversation_actions.h"
#include "core/network/mute_snapshot.h"
#include <openssl/evp.h>
#include "core/network/download_resume.h"
#include "core/network/file_transfers.h"
#include "core/network/friend_requests.h"
#include "core/fs/file_utils.h"
#include "core/fs/folder_zip.h"
#include "core/network/group_admin.h"
#include "core/network/link_opener.h"
#include "core/network/incoming_batch.h"
#include <lzma.h>
#include "core/offline/media_archive.h"
#include "core/network/media_saver.h"
#include "core/media/media_utils.h"
#include "core/network/message_removal.h"
#include "core/models/message_search_model.h"
#include "core/models/message_splitter.h"
#include "core/sync/mobile_history_sync.h"
#include "core/sync/v2/sync_v2_frames.h"
#include <QPalette>
#include <QTextDocument>
#include <openssl/rsa.h>
#include "core/network/reaction_board.h"
#include "core/network/read_state.h"
#include "core/platform/render_profile.h"
#include "core/models/rich_composer.h"
#include "core/network/zalo_session.h"
#include "core/platform/storage_manager.h"
#include "core/platform/theme_manager.h"
#include "core/platform/ui_state.h"
#include "core/base/app_settings.h"
#include "core/base/url_policy.h"
#include <openssl/x509.h>
#include "core/network/safe_network_access_manager.h"
#include "core/network/zalo_api_client.h"
#include "core/network/zalo_crypto.h"
#include <tuple>
#include <vector>
#include "core/base/file_name_policy.h"
#include "core/base/media_caption.h"
#include "core/views/chat_controller_views.h"
#include "core/views/chat_reaction_views.h"
#include "core/views/bank_views.h"
#include "core/views/file_state_views.h"
#include "core/views/social_views.h"
#include "core/views/view_list_pool.h"
#include "core/platform/qr_image_provider.h"
#include "test_support_loopback.h"
#include "test_support_ws.h"
#include <QDirIterator>
#include <QMessageAuthenticationCode>
#include <QNetworkAccessManager>
#include <QNetworkInformation>
#include <QNetworkProxy>
#include <QThread>
#include <QThreadPool>
#include <QtEndian>

namespace {
void feedV2BatchesWithoutSessionInfo(Zalos::Core::Sync::MobileHistorySync& sync) {
    const auto control = [&sync](const QString& act, const QJsonObject& data) {
        sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
    };
    control("transfer_status", {{"status", 5}});
    for (int idx : {4, 3, 1, 2}) {
        control("upload_batch", {{"batchType", 1}, {"idx", idx}, {"isLast", idx == 4},
                                 {"msgUrl", QStringLiteral("https://example.invalid/batch-%1").arg(idx)}});
    }
}

QByteArray jxlFixture() {
    return QByteArray::fromBase64("/wrBQUBxIQgCAQBcAEsYixUA1IoxiFEXiABAlqSLARJw+EcG");
}

QByteArray encodedFixture(const char* format, const QColor& color) {
    QImage image(16, 8, QImage::Format_RGB32);
    image.fill(color);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, format);
    return bytes;
}

bool writeFixture(const QString& path, const QByteArray& bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

qint64 totalChanges(ZaloOfflineStore& store) {
    Db::Query q(store.databaseForTesting());
    return q.exec(QStringLiteral("SELECT total_changes();")) && q.next() ? q.int64At(0) : -1;
}

QString storedColumn(ZaloOfflineStore& store, const QString& id, const QString& column) {
    Db::Query q(store.databaseForTesting());
    if (!q.prepare(QStringLiteral("SELECT quote(%1) FROM messages WHERE id = :id;").arg(column))) return {};
    q.bindValue(QStringLiteral(":id"), id);
    return q.exec() && q.next() ? q.textAt(0) : QString();
}

class PhotoArchiveFixture {
public:
    explicit PhotoArchiveFixture(ZaloClient& client) : m_archive(client.mediaArchive()) {
        m_archive->setBaseDirectoryForTesting(m_base.path());
        m_archive->setCacheDirectoryForTesting(m_cache.path());
        m_archive->setAutoSavePhotos(true);
        m_archive->bindAccount(QStringLiteral("u-photo-fixture"));
    }
    bool add(const QString& url, const QByteArray& bytes) {
        const QString key = QString::fromLatin1(QCryptographicHash::hash(QUrl(url).toEncoded(), QCryptographicHash::Md5).toHex());
        QDir().mkpath(m_cache.path() + QStringLiteral("/avatars"));
        if (!writeFixture(m_cache.path() + QStringLiteral("/avatars/") + key, bytes)) return false;
        Zalos::Core::Models::MessageItem item;
        item.id = QStringLiteral("m-photo-fixture-%1").arg(++m_seq);
        item.setMessageType(Zalos::Core::Models::MessageType::Image);
        item.setMediaUrl(url);
        item.setHref(url);
        item.ts = 1700000000000LL + m_seq;
        m_archive->enqueueMessage(QStringLiteral("c-photo-fixture"), item);
        return QTest::qWaitFor([&]() { return !m_archive->localPathForUrl(url).isEmpty(); }, 5000);
    }

private:
    QTemporaryDir m_base;
    QTemporaryDir m_cache;
    Zalos::Core::Offline::MediaArchive* m_archive;
    int m_seq{0};
};

QByteArray downloadFixture(int size, int seed) {
    QByteArray bytes(size, Qt::Uninitialized);
    for (int i = 0; i < size; ++i) bytes[i] = static_cast<char>((i * 31 + i / 251 + seed) & 0xff);
    return bytes;
}

QByteArray downloadAnswer(const QByteArray& status, const QByteArray& headers, const QByteArray& body, qint64 announced = -1) {
    return "HTTP/1.1 " + status + "\r\nContent-Length: " + QByteArray::number(announced < 0 ? body.size() : announced) + "\r\n"
           + headers + "Connection: close\r\n\r\n" + body;
}

QByteArray requestHeader(const TestSupport::LoopbackApi::Request& request, const QByteArray& lowerName) {
    for (const QByteArray& line : request.headers.split('\n')) {
        const qsizetype colon = line.indexOf(':');
        if (colon > 0 && line.left(colon).trimmed().toLower() == lowerName) return line.mid(colon + 1).trimmed();
    }
    return {};
}

qsizetype resumeStart(const TestSupport::LoopbackApi::Request& request) {
    const QByteArray range = requestHeader(request, "range");
    if (!range.startsWith("bytes=") || !range.endsWith('-')) return -1;
    bool ok = false;
    const qlonglong start = range.mid(6, range.size() - 7).toLongLong(&ok);
    return ok ? qsizetype(start) : -1;
}

QByteArray contentRangeHeader(qsizetype start, qsizetype total) {
    return "Content-Range: bytes " + QByteArray::number(start) + "-" + QByteArray::number(total - 1) + "/"
           + QByteArray::number(total) + "\r\n";
}

const QByteArray kRangedV1 = QByteArrayLiteral("Accept-Ranges: bytes\r\nETag: \"v1\"\r\n");

class DownloadFixture {
public:
    DownloadFixture(bool throughCurl, TestSupport::LoopbackApi::Responder responder,
                    int resumeDelayMs = 30, int availabilityWaitMs = 150)
        : api(std::move(responder)),
          m_network(throughCurl ? std::make_unique<SafeNetworkAccessManager>() : std::make_unique<QNetworkAccessManager>()),
          m_session(m_network.get(), &m_cookies),
          m_files(hooks(), &m_archive) {
        m_files.setTimingsForTesting(resumeDelayMs, availabilityWaitMs);
        QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"),
                                                         static_cast<quint16>(QUrl(api.baseUrl()).port())));
    }
    ~DownloadFixture() { QNetworkProxy::setApplicationProxy(QNetworkProxy(QNetworkProxy::NoProxy)); }

    void start() {
        cancel = m_files.download(QStringLiteral("http://203.0.113.7/fixture.bin"), path(), FileTransfers::Origin::Internal,
                                  [this](const QString& result) {
                                      ++finished;
                                      error = result;
                                  },
                                  [this](qint64 received, qint64 total) { progress.append({received, total}); });
    }
    void check() {
        m_files.checkAvailable(QStringLiteral("http://203.0.113.7/fixture.bin"), FileTransfers::Origin::Internal,
                               [this](const QString& result) {
                                   ++finished;
                                   error = result;
                               });
    }
    bool run(int timeoutMs = 20000) {
        start();
        return QTest::qWaitFor([this]() { return finished > 0; }, timeoutMs);
    }
    QString path() const { return m_dir.filePath(QStringLiteral("fixture.bin")); }
    QByteArray saved() const {
        QFile file(path());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    QStringList leftovers() const { return QDir(m_dir.path()).entryList(QDir::Files | QDir::Hidden | QDir::System); }
    bool progressNeverDrops() const {
        return std::is_sorted(progress.cbegin(), progress.cend(), [](const auto& a, const auto& b) { return a.first < b.first; });
    }

    TestSupport::LoopbackApi api;
    FileTransfers::Canceller cancel;
    QList<QPair<qint64, qint64>> progress;
    QString error;
    int finished{0};

private:
    FileTransfers::Hooks hooks() {
        FileTransfers::Hooks hooks;
        hooks.network = [this]() { return &m_session; };
        hooks.isFolder = [](const QString&) { return false; };
        return hooks;
    }

    QTemporaryDir m_dir;
    std::unique_ptr<QNetworkAccessManager> m_network;
    SessionCookieJar m_cookies;
    ZaloSession m_session;
    MediaArchive m_archive;
    FileTransfers m_files;
};

constexpr int kUploadChunk = 65536;

class UploadFixture {
public:
    explicit UploadFixture(const QString& conv) : convId(conv), api([](const TestSupport::LoopbackApi::Request& r) {
        if (r.target.contains(QStringLiteral("/upload"))) return QByteArray();
        return TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", "9300"}});
    }) {
        client.setAppLanguage(QStringLiteral("en"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        ZaloSession* session = client.apiClient()->session();
        session->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        session->setServerSettingsForTesting(QJsonObject{
            {"features", QJsonObject{{"sharefile", QJsonObject{{"chunk_size_file", kUploadChunk}}}}}});
        session->setApiPostObserverForTesting([this](const QString& path, const QJsonObject& params) {
            if (path.contains(QStringLiteral("asyncfile/msg"))) sent = params;
        });
        client.setUserForTesting(convId, QStringLiteral("Fixture Peer"), QString());
        client.selectConversation(convId, QStringLiteral("Fixture Peer"), QString());
    }

    QString send(const QString& name, int chunks) {
        bytes = downloadFixture(kUploadChunk * (chunks - 1) + 100, 7);
        for (int i = 0; i < chunks; ++i) bytes[i * kUploadChunk] = char('a' + i);
        const QString path = dir.filePath(name);
        if (!writeFixture(path, bytes)) return {};
        client.sendFileToConversation(convId, QUrl::fromLocalFile(path).toString());
        const auto& thread = client.messageModel()->threadOf(convId);
        return thread.isEmpty() ? QString() : thread.last().id;
    }
    int uploads() const { return api.count(QStringLiteral("asyncfile/upload")); }
    char lastPart() const {
        const QByteArray body = api.lastRequest().body;
        const qsizetype start = body.indexOf("\r\n\r\n");
        return start < 0 || start + 4 >= body.size() ? '\0' : body.at(start + 4);
    }
    QString status(const QString& id) const { return client.messageModel()->message(convId, id).status(); }

    QString convId;
    TestSupport::LoopbackApi api;
    ZaloClient client;
    QTemporaryDir dir;
    QByteArray bytes;
    QJsonObject sent;
};

constexpr qint64 kV2FixtureTs = 1700000000000LL;
constexpr qint64 kV2FixtureLastTs = kV2FixtureTs + 100000;

QByteArray protoVarint(quint64 value) {
    QByteArray out;
    while (value >= 0x80) {
        out.append(static_cast<char>((value & 0x7f) | 0x80));
        value >>= 7;
    }
    out.append(static_cast<char>(value));
    return out;
}

QByteArray protoNumber(int field, quint64 value) {
    return protoVarint(static_cast<quint64>(field) << 3) + protoVarint(value);
}

QByteArray protoBytes(int field, const QByteArray& body) {
    return protoVarint((static_cast<quint64>(field) << 3) | 2) + protoVarint(static_cast<quint64>(body.size())) + body;
}

Zalos::Core::Sync::V2::SessionRecord v2FixtureSession() {
    Zalos::Core::Sync::V2::SessionRecord record;
    record.sessionId = QByteArray(32, 'i');
    record.key = QByteArray(32, 'k');
    record.recordId = 7;
    return record;
}

QByteArray sealedV2Frame(const QByteArray& plain) {
    const auto record = v2FixtureSession();
    const QByteArray salt(32, 's');
    const QByteArray nonce(12, 'n');
    const QByteArray prk = QMessageAuthenticationCode::hash(record.key, salt, QCryptographicHash::Sha256);
    const QByteArray key = QMessageAuthenticationCode::hash(QByteArray("ZaloSyncMsgSecure") + '\x01', prk,
                                                            QCryptographicHash::Sha256);
    QByteArray aad = record.sessionId;
    for (int i = 0; i < 8; ++i) aad.append(static_cast<char>((record.recordId >> (8 * i)) & 0xff));
    aad.append('\x01');
    aad.append(salt);

    QByteArray body(plain.size(), '\0');
    QByteArray tag(16, '\0');
    auto* out = reinterpret_cast<unsigned char*>(body.data());
    int length = 0;
    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(), &EVP_CIPHER_CTX_free);
    const bool ok = ctx
        && EVP_EncryptInit_ex(ctx.get(), EVP_chacha20_poly1305(), nullptr,
                              reinterpret_cast<const unsigned char*>(key.constData()),
                              reinterpret_cast<const unsigned char*>(nonce.constData())) == 1
        && EVP_EncryptUpdate(ctx.get(), nullptr, &length, reinterpret_cast<const unsigned char*>(aad.constData()),
                             static_cast<int>(aad.size())) == 1
        && EVP_EncryptUpdate(ctx.get(), out, &length, reinterpret_cast<const unsigned char*>(plain.constData()),
                             static_cast<int>(plain.size())) == 1
        && EVP_EncryptFinal_ex(ctx.get(), out + length, &length) == 1
        && EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_AEAD_GET_TAG, 16, tag.data()) == 1;
    if (!ok) return {};
    return salt + nonce + body + tag;
}

QByteArray v2Frame(const QByteArray& partition, const QByteArray& sender, int first, int count) {
    QByteArray part = protoBytes(1, partition);
    for (int i = first; i < first + count; ++i) {
        part += protoBytes(2, protoBytes(1, sender) + protoNumber(2, 100000 + i) + protoNumber(5, kV2FixtureTs + i)
                                  + protoNumber(6, 700000 + i) + protoBytes(7, "fixture " + QByteArray::number(i)));
    }
    const QByteArray sealed = sealedV2Frame(protoBytes(2, part));
    QByteArray framed;
    for (int i = 0; i < 4; ++i) framed.append(static_cast<char>((sealed.size() >> (8 * i)) & 0xff));
    return framed + sealed;
}

QByteArray v2GroupFrame(int first, int count) { return v2Frame("group/enc-g", "oneone/enc-s", first, count); }

QByteArray v2PeerFrame(int first, int count) { return v2Frame("oneone/enc-u", "oneone/enc-u", first, count); }

class V2ImportFixture {
public:
    explicit V2ImportFixture(const QString& owner) : m_owner(owner) {
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
        }
        m_client = std::make_unique<ZaloClient>();
        m_client->openOfflineCacheForTesting(owner);
    }

    Zalos::Core::Sync::MobileHistorySync* sync() const { return m_client->historySyncForTesting(); }

    void begin() {
        QVector<Zalos::Core::Sync::V2::ParsedSyncV2Conversation> convs(2);
        convs[0].convId = QStringLiteral("enc-g");
        convs[0].convType = 2;
        convs[0].lastTs = kV2FixtureLastTs;
        convs[1].convId = QStringLiteral("enc-u");
        convs[1].convType = 1;
        convs[1].lastTs = kV2FixtureLastTs;
        sync()->setLanguage(QStringLiteral("en"));
        sync()->beginV2ImportForTesting(convs, v2FixtureSession(), QStringLiteral("enc-me"), m_owner,
                                        {{QStringLiteral("enc-g"), QStringLiteral("g-v2-fixture")},
                                         {QStringLiteral("enc-u"), QStringLiteral("u-v2-peer")},
                                         {QStringLiteral("enc-s"), QStringLiteral("u-v2-sender")}});
    }

    int storedGroup() const { return stored(QStringLiteral("g-v2-fixture")); }
    int storedPeer() const { return stored(QStringLiteral("u-v2-peer")); }
    QHash<QString, qint64> checkpoints() const { return m_client->offlineStore()->syncCheckpoints(); }
    QString syncedMarker() const { return m_client->offlineStore()->metaValue(QStringLiteral("phone_history_synced")); }

private:
    int stored(const QString& thread) const {
        Db::Query q(m_client->offlineStore()->databaseForTesting());
        if (!q.prepare(QStringLiteral("SELECT COUNT(*) FROM messages WHERE conv_id = ?"))) return -1;
        q.addBindValue(thread);
        return q.exec() && q.next() ? q.value(0).toInt() : -1;
    }

    QString m_owner;
    std::unique_ptr<ZaloClient> m_client;
};

QByteArray realtimeFrame(quint16 cmd, char subCmd, const QJsonObject& body) {
    QByteArray header(4, '\0');
    header[0] = 1;
    qToLittleEndian<quint16>(cmd, header.data() + 1);
    header[3] = subCmd;
    return header + QJsonDocument(body).toJson(QJsonDocument::Compact);
}

class V2LinkFixture {
public:
    V2LinkFixture()
        : m_peer([](TestSupport::Ws::RawWsPeer& peer, const QByteArray& request) {
              peer.write(TestSupport::Ws::acceptResponse(request)
                         + TestSupport::Ws::serverFrame(0x82, realtimeFrame(1, 1, {{"key", "a2V5"}})));
          }) {
        session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-link-me"}, {"zpw_ws", QJsonArray{m_peer.url(QStringLiteral("/")).toString()}}});
        sync()->setLanguage(QStringLiteral("en"));
        QObject::connect(sync(), &Zalos::Core::Sync::MobileHistorySync::stateChanged, &m_context,
                         [this](int, const QString& status) { m_status = status; });
    }

    ZaloSession* session() const { return m_client.apiClient()->session(); }
    Zalos::Core::Sync::MobileHistorySync* sync() const { return m_client.historySyncForTesting(); }
    QString status() const { return m_status; }
    void connectRealtime() { session()->connectRealtime(); }
    void dropRealtime() { m_peer.dropClient(); }

    void requestSession(int conversationsDone) {
        sync()->beginV2MessageSessionForTesting(6, conversationsDone, 0);
        sync()->armTimeoutForTesting(Zalos::Core::Sync::MobileHistorySync::Wait::FirstBatch);
        sync()->expireTimeoutForTesting();
    }

    QList<QJsonObject> requests() const {
        QList<QJsonObject> out;
        for (const auto& frame : m_peer.frames()) {
            if (frame.payload.size() < 4 || qFromLittleEndian<quint16>(frame.payload.constData() + 1) != 590) continue;
            out.append(QJsonDocument::fromJson(frame.payload.mid(4)).object());
        }
        return out;
    }

    void acknowledge(int err) {
        session()->injectWsBinaryForTesting(realtimeFrame(
            590, 0, {{"data", QJsonObject{{"reqId", requests().last().value("reqId")}, {"err", err}}}}));
    }

private:
    QObject m_context;
    QString m_status;
    TestSupport::Ws::RawWsPeer m_peer;
    ZaloClient m_client;
};
}

class TestSystemData : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { systemTestSetup(); }
    void init() { systemTestPerTest(); }
    void cleanupTestCase() { systemTestTeardown(); }

    void testLockedGroupKeepsNoDraft() {
        ZaloClient client;
        client.setAppLanguage("vi");
        client.setMyUidForTesting("u-dl-me");
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-dl-lock", QJsonObject{{"name", "Fixture Locked"}, {"totalMember", 3}, {"creatorId", "u-dl-owner"},
                                      {"setting", QJsonObject{{"lockSendMsg", 1}}}}},
            {"g-dl-own", QJsonObject{{"name", "Fixture Own"}, {"totalMember", 3}, {"creatorId", "u-dl-me"},
                                     {"setting", QJsonObject{{"lockSendMsg", 1}}}}},
            {"g-dl-late", QJsonObject{{"name", "Fixture Late"}, {"totalMember", 3}, {"creatorId", "u-dl-owner"}}},
            {"g-dl-ro", QJsonObject{{"name", "Fixture Removed"}, {"totalMember", 3}, {"creatorId", "u-dl-owner"}}}});
        auto* model = client.conversationModel();
        for (const char* id : {"g-dl-lock", "g-dl-own", "g-dl-late", "g-dl-ro"})
            model->addConversation({.id = QString::fromLatin1(id), .name = "Fixture", .lastMessage = "fixture", .timestampStr = "10:00"});
        auto previewOf = [model](const QString& id) {
            return model->data(model->index(model->rowOfConversation(id)), ConversationModel::PreviewTextRole).toString();
        };

        client.setDraft("g-dl-lock", "u");
        QVERIFY(client.draftFor("g-dl-lock").isEmpty());
        QVERIFY(!previewOf("g-dl-lock").contains(QString::fromUtf8("Bản nháp")));
        client.reloadDraftsForTesting();
        QVERIFY(client.draftFor("g-dl-lock").isEmpty());

        client.setDraft("g-dl-own", "fixture own draft");
        QCOMPARE(client.draftFor("g-dl-own"), QStringLiteral("fixture own draft"));

        client.setDraft("g-dl-late", "fixture late draft");
        QCOMPARE(client.draftFor("g-dl-late"), QStringLiteral("fixture late draft"));
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-dl-late", QJsonObject{{"name", "Fixture Late"}, {"totalMember", 3}, {"creatorId", "u-dl-owner"},
                                      {"setting", QJsonObject{{"lockSendMsg", 1}}}}}});
        QVERIFY(client.draftFor("g-dl-late").isEmpty());
        QVERIFY(!previewOf("g-dl-late").contains(QString::fromUtf8("Bản nháp")));
        client.reloadDraftsForTesting();
        QVERIFY(client.draftFor("g-dl-late").isEmpty());

        client.setDraft("g-dl-ro", "fixture removed draft");
        client.handleGroupControlForTesting("remove_member", QJsonObject{
            {"groupId", "g-dl-ro"}, {"sourceId", "u-dl-owner"},
            {"updateMembers", QJsonArray{QJsonObject{{"id", "u-dl-me"}, {"dName", "Fixture Me"}}}}});
        QVERIFY(client.draftFor("g-dl-ro").isEmpty());
        client.setDraft("g-dl-own", QString());
    }

    void testGroupRemovalKeepsHistoryReadOnly() {
        ZaloClient client;
        client.setAppLanguage("vi");
        client.setMyUidForTesting("u-ro-me");
        client.applyGroupInfoForTesting(QJsonObject{
            {"g-ro", QJsonObject{{"name", "Fixture RO Group"}, {"totalMember", 3}, {"creatorId", "u-ro-owner"}}},
            {"g-dis", QJsonObject{{"name", "Fixture Disband Group"}, {"totalMember", 3}, {"creatorId", "u-ro-owner"}}},
            {"g-lock", QJsonObject{{"name", "Fixture Locked Group"}, {"totalMember", 3}, {"creatorId", "u-ro-owner"},
                                   {"setting", QJsonObject{{"lockSendMsg", 1}}}}},
            {"g-own", QJsonObject{{"name", "Fixture Own Group"}, {"totalMember", 3}, {"creatorId", "u-ro-me"},
                                  {"setting", QJsonObject{{"lockSendMsg", 1}}}}}});
        auto* model = client.conversationModel();
        for (const char* id : {"g-ro", "g-dis", "g-lock", "g-own", "g-left"})
            model->addConversation({.id = QString::fromLatin1(id), .name = "Fixture", .lastMessage = "fixture", .timestampStr = "10:00"});
        auto noticeIn = [&client](const QString& thread, const QString& text) {
            client.selectConversation(thread, "Fixture", "");
            auto* m = client.messageModel();
            for (int r = 0; r < m->rowCount(); ++r)
                if (m->data(m->index(r), MessageModel::TextRole).toString() == text) return true;
            return false;
        };
        client.selectConversation("g-ro", "Fixture RO Group", "");
        QVERIFY(client.composerLockReason().isEmpty());
        client.handleGroupControlForTesting("remove_member", QJsonObject{
            {"groupId", "g-ro"}, {"sourceId", "u-ro-owner"},
            {"updateMembers", QJsonArray{QJsonObject{{"id", "u-ro-me"}, {"dName", "Fixture Me"}}}}});
        QVERIFY(model->contains("g-ro"));
        QVERIFY(client.isThreadReadOnly("g-ro"));
        QCOMPARE(client.composerLockReason(), QString::fromUtf8("Bạn đã bị xóa khỏi nhóm"));
        QVERIFY(client.composerLockDeletable());
        QVERIFY(noticeIn("g-ro", QString::fromUtf8("Bạn đã bị xóa khỏi nhóm")));

        client.handleGroupControlForTesting("disperse", QJsonObject{{"groupId", "g-dis"}, {"sourceId", "u-ro-owner"}});
        QVERIFY(client.isThreadReadOnly("g-dis"));
        QVERIFY(noticeIn("g-dis", QString::fromUtf8("Trưởng nhóm đã giải tán nhóm")));

        client.handleGroupControlForTesting("update_ttl", QJsonObject{{"groupId", "g-lock"}, {"sourceId", "u-ro-me"},
                                                                       {"ttl", 86400000}});
        QVERIFY(noticeIn("g-lock", QString::fromUtf8("Bạn đã đặt thời gian tự xóa cho tin nhắn là 1 ngày")));
        QCOMPARE(client.conversationActions()->conversationAutoDelete("g-lock"), qint64(86400000));
        client.handleGroupControlForTesting("update_ttl", QJsonObject{{"groupId", "g-lock"}, {"sourceId", "u-ro-me"}, {"ttl", 0}});
        QVERIFY(noticeIn("g-lock", QString::fromUtf8("Bạn đã tắt tin nhắn tự xóa")));

        client.selectConversation("g-lock", "Fixture Locked Group", "");
        QCOMPARE(client.composerLockReason(), QString::fromUtf8("Nhóm không cho phép thành viên gửi tin nhắn"));
        QVERIFY(!client.composerLockDeletable());
        client.selectConversation("g-own", "Fixture Own Group", "");
        QVERIFY(client.composerLockReason().isEmpty());

        ZaloClient restarted;
        restarted.setMyUidForTesting("u-ro-me");
        restarted.reloadReadOnlyForTesting();
        QVERIFY(restarted.isThreadReadOnly("g-ro"));
        client.handleGroupControlForTesting("leave", QJsonObject{
            {"groupId", "g-left"}, {"sourceId", "u-ro-me"}, {"updateMembers", QJsonArray{QJsonObject{{"id", "u-ro-me"}}}}});
        QVERIFY(model->contains("g-left"));
        QVERIFY(client.isThreadReadOnly("g-left"));

        client.deleteConversation("g-ro");
        client.deleteConversation("g-dis");
        client.deleteConversation("g-left");
        QVERIFY(!model->contains("g-ro"));
        QVERIFY(!model->contains("g-left"));
        QVERIFY(!client.isThreadReadOnly("g-ro"));
        QVERIFY(!client.isThreadReadOnly("g-dis"));
        QVERIFY(!client.isThreadReadOnly("g-left"));
    }

    void testLeavingAGroupIsNotReportedAsRemoval() {
        const QString me = QStringLiteral("u-out-me");
        const QString left = QString::fromUtf8("Bạn đã rời nhóm");
        const QString kicked = QString::fromUtf8("Bạn đã bị xóa khỏi nhóm");
        const QString disbanded = QString::fromUtf8("Trưởng nhóm đã giải tán nhóm");
        ZaloClient client;
        client.setAppLanguage("vi");
        client.setMyUidForTesting(me);
        QJsonObject info;
        for (const char* gid : {"g-out-app", "g-out-phone", "g-out-kick", "g-out-block", "g-out-dis"}) {
            info.insert(QLatin1String(gid), QJsonObject{{"name", "Fixture Out Group"}, {"totalMember", 3}, {"creatorId", "u-out-owner"}});
            client.conversationModel()->addConversation({.id = QString::fromLatin1(gid), .name = "Fixture Out Group",
                                                         .lastMessage = "fixture", .timestampStr = "10:00"});
        }
        client.applyGroupInfoForTesting(info);
        const auto control = [&](const QString& act, const QString& gid, const QString& actor) {
            client.handleGroupControlForTesting(act, QJsonObject{
                {"groupId", gid}, {"sourceId", actor}, {"time", "1700000000000"},
                {"updateMembers", QJsonArray{QJsonObject{{"id", me}, {"dName", "Fixture Me"}}}}});
        };
        const auto noticesIn = [&client](const QString& gid) {
            QStringList texts;
            for (const auto& item : client.messageModel()->threadOf(gid)) {
                if (item.type() == MessageType::System) texts << item.text;
            }
            return texts;
        };

        emit client.groupAdmin()->groupLeft("g-out-app", false);
        QCOMPARE(client.composerLockReasonFor("g-out-app"), left);
        QCOMPARE(noticesIn("g-out-app"), QStringList{left});
        control("leave", "g-out-app", me);
        control("remove_member", "g-out-app", "u-out-owner");
        QCOMPARE(client.composerLockReasonFor("g-out-app"), left);
        QCOMPARE(noticesIn("g-out-app"), QStringList{left});

        client.selectConversation("g-out-phone", "Fixture Out Group", QString());
        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        control("leave", "g-out-phone", me);
        QVERIFY(composer.count() >= 1);
        QCOMPARE(client.composerLockReason(), left);
        QVERIFY(client.composerLockDeletable());
        emit client.groupAdmin()->groupLeft("g-out-phone", false);
        QCOMPARE(noticesIn("g-out-phone"), QStringList{left});

        control("remove_member", "g-out-kick", "u-out-owner");
        control("leave", "g-out-kick", me);
        QCOMPARE(client.composerLockReasonFor("g-out-kick"), kicked);
        QCOMPARE(noticesIn("g-out-kick").size(), 1);
        control("block_member", "g-out-block", "u-out-owner");
        QCOMPARE(client.composerLockReasonFor("g-out-block"), kicked);

        control("disperse", "g-out-dis", "u-out-owner");
        control("leave", "g-out-dis", me);
        control("remove_member", "g-out-dis", "u-out-owner");
        QCOMPARE(client.composerLockReasonFor("g-out-dis"), disbanded);
        QCOMPARE(noticesIn("g-out-dis"), QStringList{disbanded});

        {
            ZaloClient restarted;
            restarted.setAppLanguage("vi");
            restarted.setMyUidForTesting(me);
            restarted.reloadReadOnlyForTesting();
            QCOMPARE(restarted.composerLockReasonFor("g-out-app"), left);
            QCOMPARE(restarted.composerLockReasonFor("g-out-kick"), kicked);
            QCOMPARE(restarted.composerLockReasonFor("g-out-dis"), disbanded);
        }

        control("join", "g-out-phone", me);
        QVERIFY(!client.isThreadReadOnly("g-out-phone"));
        QVERIFY(client.composerLockReason().isEmpty());
        control("remove_member", "g-out-phone", "u-out-owner");
        QCOMPARE(client.composerLockReason(), kicked);

        const QString storedKey = QStringLiteral("readonlyThreads/u-out-old");
        {
            AppSettings::Scope settings;
            settings.setValue(storedKey, QVariantMap{{"g-out-old", "removed"}, {"g-out-over", "disbanded"}, {"g-out-gone", "deleted"}});
        }
        ZaloClient upgraded;
        upgraded.setAppLanguage("vi");
        upgraded.setMyUidForTesting("u-out-old");
        upgraded.reloadReadOnlyForTesting();
        QCOMPARE(upgraded.composerLockReasonFor("g-out-old"), kicked);
        QCOMPARE(upgraded.composerLockReasonFor("g-out-over"), disbanded);
        QCOMPARE(upgraded.composerLockReasonFor("g-out-gone"), left);
        AppSettings::Scope settings;
        settings.remove(storedKey);
        settings.remove(QStringLiteral("readonlyThreads/") + me);
    }

    void testLeaveGroupOptionallyDeletesChat() {
        const QString me = QStringLiteral("u-lv-me");
        {
            ZaloOfflineStore owner;
            owner.bindOwner(me);
            owner.clearCache();
        }
        bool failLeave = false;
        TestSupport::LoopbackApi api([&failLeave](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/leave")))
                return failLeave ? TestSupport::jsonEnvelope(1)
                                 : TestSupport::jsonEnvelope(0, QJsonObject{{"memberError", QJsonArray{}}});
            if (r.target.contains(QStringLiteral("/api/group/change-owner")))
                return TestSupport::jsonEnvelope(0, QJsonObject{});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage("vi");
        client.openOfflineCacheForTesting(me);
        client.setMyUidForTesting(me);
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        auto* session = client.apiClient()->session();
        auto* model = client.conversationModel();
        auto* store = client.offlineStore();
        const QStringList groups{"g-lv-keep", "g-lv-fail", "g-lv-del", "g-lv-own"};
        QJsonObject info;
        for (const QString& gid : groups)
            info.insert(gid, QJsonObject{{"name", "Fixture Leave Group"}, {"totalMember", 3}, {"creatorId", "u-lv-peer"}});
        client.applyGroupInfoForTesting(info);
        auto message = [](const QString& gid, const QString& id) {
            return QJsonArray{QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-lv-peer"}, {"idTo", gid},
                                          {"msgType", "webchat"}, {"content", "fixture leave words"},
                                          {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}};
        };
        for (int i = 0; i < groups.size(); ++i) {
            emit session->messagesReceived(message(groups.at(i), QString::number(88001 + i)), true, true);
            QVERIFY(model->contains(groups.at(i)));
            QCOMPARE(store->loadMessages(groups.at(i)).size(), 1);
        }
        auto stored = [store](const QString& gid) {
            for (const auto& c : store->loadConversations()) {
                if (c.id == gid) return true;
            }
            return false;
        };
        QSignalSpy notices(&client, &ZaloClient::notice);
        auto said = [&notices](const QString& prefix) {
            for (const auto& call : notices) {
                if (call.first().toString().startsWith(prefix)) return true;
            }
            return false;
        };

        client.groupAdmin()->leaveGroup("g-lv-keep", false, false);
        QTRY_VERIFY_WITH_TIMEOUT(client.isThreadReadOnly("g-lv-keep"), 3000);
        QCOMPARE(client.composerLockReasonFor("g-lv-keep"), QString::fromUtf8("Bạn đã rời nhóm"));
        QVERIFY(model->contains("g-lv-keep"));
        QVERIFY(stored("g-lv-keep"));
        QVERIFY(!store->loadMessages("g-lv-keep").isEmpty());

        failLeave = true;
        notices.clear();
        client.groupAdmin()->leaveGroup("g-lv-fail", false, true);
        QTRY_VERIFY_WITH_TIMEOUT(said(QString::fromUtf8("Rời nhóm thất bại")), 3000);
        client.groupAdmin()->leaveGroupWithOwner("g-lv-own", "u-lv-peer", false, true);
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("/api/group/leave")), 3, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 2, 3000);
        for (const char* gid : {"g-lv-fail", "g-lv-own"}) {
            QVERIFY(model->contains(gid));
            QVERIFY(!client.isThreadReadOnly(gid));
            QVERIFY(stored(gid));
            QCOMPARE(store->loadMessages(gid).size(), 1);
        }

        failLeave = false;
        notices.clear();
        client.groupAdmin()->leaveGroup("g-lv-del", true, true);
        QVERIFY(model->contains("g-lv-del"));
        client.groupAdmin()->leaveGroupWithOwner("g-lv-own", "u-lv-peer", true, true);
        QTRY_VERIFY_WITH_TIMEOUT(!model->contains("g-lv-del") && !model->contains("g-lv-own"), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 2, 5000);
        QVERIFY(said(QString::fromUtf8("Đã rời nhóm và xóa cuộc trò chuyện")));
        QCOMPARE(api.count(QStringLiteral("/api/group/change-owner")), 2);
        QCOMPARE(api.count(QStringLiteral("deleteconver")), 0);
        for (const char* gid : {"g-lv-del", "g-lv-own"}) {
            QVERIFY(!stored(gid));
            QVERIFY(store->loadMessages(gid).isEmpty());
        }

        const QJsonObject leftEvent{{"groupId", "g-lv-del"}, {"sourceId", me},
                                    {"updateMembers", QJsonArray{QJsonObject{{"id", me}}}}};
        client.handleGroupControlForTesting("leave", leftEvent);
        emit session->messagesReceived(message("g-lv-del", "88101"), true, false);
        client.handleSyncControlForTesting("pinned_convers", "update",
                                           QJsonObject{{"action", 1}, {"pinIds", QJsonArray{"gg-lv-del"}}});
        client.applyGroupInfoForTesting(QJsonObject{{"g-lv-del", info.value("g-lv-del")}});
        QVERIFY(!model->contains("g-lv-del"));
        QVERIFY(!stored("g-lv-del"));
        QVERIFY(store->loadMessages("g-lv-del").isEmpty());

        ZaloClient restarted;
        restarted.setMyUidForTesting(me);
        restarted.reloadReadOnlyForTesting();
        emit restarted.apiClient()->session()->messagesReceived(message("g-lv-del", "88102"), true, false);
        QVERIFY(!restarted.conversationModel()->contains("g-lv-del"));

        client.handleGroupControlForTesting("join", leftEvent);
        QVERIFY(model->contains("g-lv-del"));
        QVERIFY(!client.isThreadReadOnly("g-lv-del"));
        emit session->messagesReceived(message("g-lv-del", "88103"), true, false);
        QVERIFY(!store->rawMessage("88103").isEmpty());
    }

    void testIncomingBatchDecisions() {
        const auto undo = [](const QString& type, const QString& from, const QString& target) {
            return QJsonObject{{"msgId", "9100"}, {"msgType", type}, {"uidFrom", from}, {"idTo", "u-to"}, {"ts", "77"},
                               {"content", QJsonObject{{"globalMsgId", target}, {"deleteMsg", 1}}}};
        };
        const QJsonArray messages{undo("chat.undo", "u-peer", "9001"), QJsonObject{{"msgId", "9002"}, {"msgType", "webchat"}, {"content", "fixture"}},
                                  undo("chat.delete.everyone", "0", "9003")};
        const IncomingRecalls direct = recallsIn(messages, false, "u-me", {"deleted", "recalled"});
        QCOMPARE(direct.carriers, (QVector<bool>{true, false, true}));
        QCOMPARE(direct.byTarget.size(), 2);
        const Recall theirs = direct.byTarget.value("9001");
        QCOMPARE(theirs.thread, QStringLiteral("u-peer"));
        QCOMPARE(theirs.actor, QStringLiteral("u-peer"));
        QCOMPARE(theirs.kind, QStringLiteral("undo"));
        QCOMPARE(theirs.placeholder, QStringLiteral("recalled"));
        QCOMPARE(theirs.ts, 77);
        const Recall mine = direct.byTarget.value("9003");
        QCOMPARE(mine.thread, QStringLiteral("u-to"));
        QCOMPARE(mine.actor, QStringLiteral("u-me"));
        QCOMPARE(mine.kind, QStringLiteral("delete"));
        QCOMPARE(mine.placeholder, QStringLiteral("deleted"));
        QCOMPARE(recallsIn(messages, true, "u-me", {}).byTarget.value("9001").thread, QStringLiteral("u-to"));

        QCOMPARE(numericMessageId("9001"), 9001ULL);
        QCOMPARE(numericMessageId("local-1"), 0ULL);
        MessageItem item;
        item.id = "9001";
        QVERIFY(!mentionsUser(item, "u-me"));
        item.setMentions({{"u-me", 0, 3}});
        QVERIFY(mentionsUser(item, "u-me"));
        QVERIFY(!mentionsUser(item, "u-other"));
        item.setMentions({{"-1", 0, 3}});
        QVERIFY(mentionsUser(item, "u-other"));
        QVERIFY(!mentionsUser(item, QString()));

        const auto plan = [](NoticeRules rules, NoticeScene scene) {
            const NoticePlan p = noticePlan(rules, scene);
            return (p.sound ? 1 : 0) + (p.popup ? 2 : 0);
        };
        QCOMPARE(plan({false, true, true}, {false, false, false}), 3);
        QCOMPARE(plan({false, true, true}, {false, true, false}), 1);
        QCOMPARE(plan({false, true, true}, {true, true, false}), 0);
        QCOMPARE(plan({true, true, true}, {true, true, false}), 3);
        QCOMPARE(plan({false, true, true}, {true, false, true}), 2);
        QCOMPARE(plan({false, false, true}, {false, false, false}), 2);

        QCOMPARE(noticeFor(item, "Fixture Group", true, "Sender", "hi").body, QStringLiteral("Sender: hi"));
        QCOMPARE(noticeFor(item, "Fixture Group", true, "Sender", "hi").title, QStringLiteral("Fixture Group"));
        QCOMPARE(noticeFor(item, QString(), false, "Sender", "hi").title, QStringLiteral("Sender"));
        QCOMPARE(noticeFor(item, QString(), false, "Sender", "hi").body, QStringLiteral("hi"));
        item.setMessageType(MessageType::System);
        QCOMPARE(noticeFor(item, "Fixture Group", true, "Sender", "hi").body, QStringLiteral("hi"));
    }

    void testUndoEventsAndAccountStates() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-undo-owner");
            owner.clearCache();
        }
        ZaloClient client;
        client.setAppLanguage("vi");
        client.openOfflineCacheForTesting("u-undo-owner");
        client.setMyUidForTesting("u-undo-owner");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        auto msg = [now](const QString& id, const QString& type, const QJsonValue& content, int age) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-undo-peer"}, {"idTo", "u-undo-owner"},
                               {"msgType", type}, {"content", content}, {"ts", QString::number(now - age)}};
        };
        const QJsonObject undoFirst = msg("9902", "chat.undo", QJsonObject{{"globalMsgId", "9901"}, {"deleteMsg", 1}}, 10);
        const QJsonObject original = msg("9901", "webchat", QString("fixture recalled words"), 50);
        auto* session = client.apiClient()->session();
        emit session->messagesReceived(QJsonArray{undoFirst, original}, false, true);
        auto* store = client.offlineStore();
        QVERIFY(store->rawMessage("9902").isEmpty());
        QCOMPARE(store->searchMessages("fixture recalled").size(), 0);

        emit session->messagesReceived(QJsonArray{msg("9903", "webchat", QString("fixture later recalled"), 40)}, false, true);
        QCOMPARE(store->searchMessages("fixture later recalled").size(), 1);
        emit session->messagesReceived(QJsonArray{msg("9904", "chat.undo",
            QJsonObject{{"globalMsgId", "9903"}, {"deleteMsg", 1}}, 5)}, false, true);
        QCOMPARE(store->searchMessages("fixture later recalled").size(), 0);
        emit session->messagesReceived(QJsonArray{msg("9903", "webchat", QString("fixture later recalled"), 40)}, false, true);
        QCOMPARE(store->searchMessages("fixture later recalled").size(), 0);
        int recalled = 0;
        for (const auto& row : store->loadMessages("u-undo-peer")) {
            if (row.id == "9901" || row.id == "9903") {
                QVERIFY(row.isRecalled);
                QCOMPARE(row.text, QString::fromUtf8("Tin nhắn đã được thu hồi"));
                ++recalled;
            }
        }
        QCOMPARE(recalled, 2);

        QCOMPARE(MessageRemoval::undoTargetOf(msg("9905", "chat.undo", QJsonObject{{"globalMsgId", "9801"}, {"deleteMsg", 1}}, 0)), QString("9801"));
        QCOMPARE(MessageRemoval::undoTargetOf(msg("9907", "webchat", QString("{\"globalMsgId\":\"9801\",\"deleteMsg\":1}"), 0)), QString());
        QCOMPARE(MessageRemoval::undoTargetOf(original), QString());
        const MessageItem bareUndo = client.toMessageItemForTesting(msg("9906", "chat.undo", QJsonObject{}, 0), false);
        QVERIFY(bareUndo.isRecalled);

        auto quoted = [&](const QJsonObject& quote) {
            QJsonObject m = msg("9950", "webchat", QString("fixture reply"), 0);
            m.insert("quote", quote);
            return client.toMessageItemForTesting(m, false).quoteText();
        };
        QCOMPARE(quoted(QJsonObject{{"msg", "fixture plain"}}), QString("fixture plain"));
        const MessageItem sizedPhoto = client.toMessageItemForTesting(msg("9960", "chat.photo",
            QJsonObject{{"thumb", "https://example.invalid/t.jpg"}, {"params", "{\"width\":\"1280\",\"height\":960}"}}, 0), false);
        QCOMPARE(sizedPhoto.extra().value("mediaW").toInt(), 1280);
        QCOMPARE(sizedPhoto.extra().value("mediaH").toInt(), 960);
        const MessageItem sizedVideo = client.toMessageItemForTesting(msg("9961", "chat.video.msg",
            QJsonObject{{"thumb", "https://example.invalid/v.jpg"}, {"params", "{\"video_width\":720,\"video_height\":1280}"}}, 0), false);
        QCOMPARE(sizedVideo.extra().value("mediaH").toInt(), 1280);
        const MessageItem unsized = client.toMessageItemForTesting(msg("9962", "chat.photo",
            QJsonObject{{"thumb", "https://example.invalid/u.jpg"}, {"params", "{\"width\":0}"}}, 0), false);
        QVERIFY(!unsized.extra().contains("mediaW"));
        const MessageItem albumPhoto = client.toMessageItemForTesting(msg("9963", "chat.photo",
            QJsonObject{{"thumb", "https://example.invalid/a.jpg"}, {"params", "{\"group_layout_id\":\"777\"}"}}, 0), false);
        QCOMPARE(albumPhoto.extra().value("groupLayoutId").toString(), QString("777"));
        QJsonObject urgentRaw = msg("9964", "webchat", QString("fixture urgent"), 0);
        urgentRaw.insert("metaData", QJsonObject{{"urgency", 2}});
        QCOMPARE(client.toMessageItemForTesting(urgentRaw, false).extra().value("urgency").toInt(), 2);
        QVERIFY(!client.toMessageItemForTesting(msg("9965", "webchat", QString("fixture normal"), 0), false).extra().contains("urgency"));
        client.setComposerUrgency(5);
        QCOMPARE(client.composerUrgency(), 0);
        client.setComposerUrgency(1);
        QCOMPARE(client.composerUrgency(), 1);
        client.setComposerUrgency(0);
        QCOMPARE(quoted(QJsonObject{{"msg", "fixture.png"}, {"cliMsgType", 1}}), QString("fixture.png"));
        QCOMPARE(quoted(QJsonObject{{"msg", "https://f1.photo.talk.zdn.vn/fixture/a.jpg"}, {"cliMsgType", 32}}),
                 QString::fromUtf8("[Hình ảnh]"));
        QCOMPARE(quoted(QJsonObject{{"msg", "{\"href\":\"https://example.invalid/a.png\"}"}, {"cliMsgType", "2"}}),
                 QString::fromUtf8("[Hình ảnh]"));
        QCOMPARE(quoted(QJsonObject{{"msg", "fixture caption"}, {"cliMsgType", 2}}),
                 QString::fromUtf8("[Hình ảnh] fixture caption"));
        QCOMPARE(quoted(QJsonObject{{"msg", "https://example.invalid/video/clip.mp4"}}), QString::fromUtf8("[Video]"));
        QCOMPARE(quoted(QJsonObject{{"msg", "sendBubbleMessage"}, {"cliMsgType", 36}}), QString::fromUtf8("[Nhãn dán]"));
        QCOMPARE(quoted(QJsonObject{{"msg", ""}, {"cliMsgType", 46},
                                    {"attach", "{\"title\":\"fixture.pdf\",\"params\":\"{\\\"fileExt\\\":\\\"pdf\\\"}\"}"}}),
                 QString::fromUtf8("[Tập tin] fixture.pdf"));
        QCOMPARE(quoted(QJsonObject{{"msg", ""}, {"cliMsgType", 31}}), QString::fromUtf8("[Tin nhắn thoại]"));
        QCOMPARE(quoted(QJsonObject{{"msg", ""}}), QString::fromUtf8("[Tin nhắn]"));
        emit session->messagesReceived(QJsonArray{msg("9980", "webchat", QString("fixture original text"), 3)}, false, true);
        QCOMPARE(quoted(QJsonObject{{"msg", ""}, {"globalMsgId", "9980"}}), QString("fixture original text"));
        QCOMPARE(bareUndo.text, QString::fromUtf8("Tin nhắn đã thu hồi"));
        QCOMPARE(client.toMessageItemForTesting(msg("9907", "chat.delete.everyone", QJsonObject{}, 0), false).text,
                 QString::fromUtf8("Tin nhắn đã bị xóa"));
        QCOMPARE(client.toMessageItemForTesting(msg("9908", "chat.fixture.unknown", QJsonObject{}, 0), false).text,
                 QString::fromUtf8("[Tin nhắn chưa hỗ trợ ở phiên bản hiện tại]"));
        QJsonObject early = msg("9909", "webchat", QString("fixture"), 0);
        early.insert("ts", "5");
        QVERIFY(client.toMessageItemForTesting(early, false).timeStr.isEmpty());
        const MessageItem video = client.toMessageItemForTesting(msg("9910", "chat.video.msg",
            QJsonObject{{"href", "https://example.invalid/v.mp4"}, {"params", "{\"fileSize\":\"2048\"}"}}, 0), false);
        QCOMPARE(video.fileSize(), qint64(2048));

        QCOMPARE(client.friendlyErrorForTesting("x", 126), QString::fromUtf8("Tài khoản đã ngừng hoạt động."));
        QCOMPARE(client.friendlyErrorForTesting("x", 164), QString::fromUtf8("Bạn không còn là thành viên trong nhóm này"));
        QVERIFY(client.friendlyErrorForTesting("x", 301).contains(QString::fromUtf8("24 giờ")));
        QVERIFY(FileTransfers::isGoneError("HTTP 404"));
        QVERIFY(!FileTransfers::isGoneError("HTTP 500"));

        client.selectConversation("u-undo-peer", "Fixture Peer", "");
        QVERIFY(!client.currentConversationBlocked());
        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        client.noteAccountFlagsForTesting("u-undo-peer", QJsonObject{{"accountStatus", 1}, {"isBlocked", 1}});
        QVERIFY(composer.count() >= 1);
        QVERIFY(client.currentConversationBlocked());
        QCOMPARE(client.currentConversationStatus(), QString::fromUtf8("Tài khoản đã ngừng hoạt động"));
        QVERIFY(!client.currentConversationHasPresence());
        client.noteAccountFlagsForTesting("u-undo-peer", QJsonObject{{"accountStatus", 0}, {"isBlocked", 0}});
        QVERIFY(!client.currentConversationBlocked());
        QVERIFY(client.currentConversationStatus() != QString::fromUtf8("Tài khoản đã ngừng hoạt động"));
    }

    void testCachedParseMigrationAndSpecialCards() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-mig-owner");
            owner.clearCache();
            owner.bindOwner("u-mig-owner");
            MessageItem stale;
            stale.id = "9971";
            stale.senderId = "u-mig-peer";
            stale.text = QString::fromUtf8("[Nội dung web của Zalo]");
            stale.setMessageType(MessageType::Text);
            stale.ts = 1700000000000LL;
            const QJsonObject raw{{"msgId", "9971"}, {"uidFrom", "u-mig-peer"}, {"idTo", "u-mig-owner"},
                                  {"msgType", "chat.webcontent"}, {"ts", "1700000000000"},
                                  {"content", QJsonObject{{"title", "Fixture became member"}, {"href", ""},
                                                          {"params", "{\"type\":6}"}}}};
            QVERIFY(owner.saveMessage("u-mig-peer", stale, raw, false));
            Zalos::Core::Models::ConversationItem conv;
            conv.id = "u-mig-peer";
            conv.name = "Fixture Peer";
            conv.lastMessage = stale.text;
            conv.lastTs = stale.ts;
            owner.saveConversation(conv);
            owner.setMetaValue("parse_version", "0");
        }
        ZaloClient client;
        client.setAppLanguage("vi");
        client.openOfflineCacheForTesting("u-mig-owner");
        auto* store = client.offlineStore();
        QTRY_COMPARE_WITH_TIMEOUT(store->metaValue("parse_version"), QString::number(kMessageParseVersion), 5000);
        const auto rows = store->loadMessages("u-mig-peer");
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().messageType(), QString("system"));
        QCOMPARE(rows.first().text, QString::fromUtf8("Bạn đã trở thành thành viên của nhóm"));
        QCOMPARE(store->searchMessages(QString::fromUtf8("Nội dung web")).size(), 0);
        QCOMPARE(client.conversationModel()->conversation("u-mig-peer").lastMessage,
                 QString::fromUtf8("Bạn đã trở thành thành viên của nhóm"));

        auto parse = [&client](const QString& type, const QJsonValue& content) {
            return client.toMessageItemForTesting(QJsonObject{{"msgId", "9972"}, {"uidFrom", "u-mig-peer"},
                {"idTo", "u-mig-owner"}, {"msgType", type}, {"ts", "1700000000000"}, {"content", content}}, false);
        };
        const MessageItem bank = parse("chat.webcontent", QJsonObject{{"title", "Fixture bank"}, {"href", ""},
            {"action", "zinstant.bankcard"}, {"params", "{\"item\":{\"zinstantdata_id\":\"templateId=11845\"}}"}});
        QCOMPARE(bank.messageType(), QString("bankcard"));
        QCOMPARE(bank.text, QString("Fixture bank"));
        const MessageItem devices = parse("chat.list.action", QJsonArray{QJsonObject{
            {"title", "Fixture login alert"}, {"href", ""}, {"action", "action.open.logindevices"}}});
        QCOMPARE(devices.messageType(), QString("link"));
        QVERIFY(devices.href().isEmpty());
        QCOMPARE(devices.text, QString("Fixture login alert"));
        QCOMPARE(parse("chat.list.action", QJsonArray{}).messageType(), QString("link"));

        const MessageItem todo = parse("chat.todo", QJsonObject{{"message", "Hop 15 gi"},
            {"params", "{\"topicId\":\"4242\"}"}});
        QCOMPARE(todo.messageType(), QString("system"));
        QCOMPARE(todo.text, QString("Hop 15 gi"));
        QCOMPARE(todo.extra().value("reminderEventId").toString(), QString("4242"));
        QCOMPARE(parse("chat.todo", QJsonObject{{"message", QJsonObject{{"message", "Nho uong thuoc"}}}}).text,
                 QString("Nho uong thuoc"));
        QCOMPARE(parse("chat.todo", QJsonObject{{"title", "Cuoc hop giao ban"}}).text, QString("Cuoc hop giao ban"));
        QCOMPARE(parse("chat.todo", QJsonObject{}).text, QString::fromUtf8("Nhắc nhở"));
    }

    void testPhoneSyncDrainedQueueKeepsNextSessionTimer() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        using W = MHS::Wait;
        QCOMPARE(MHS::drainedQueueWait(true, false, false, false), W::PhoneBackup);
        QCOMPARE(MHS::drainedQueueWait(true, false, false, true), W::BatchIdle);
        QCOMPARE(MHS::drainedQueueWait(true, false, true, true), W::None);
        QCOMPARE(MHS::drainedQueueWait(true, true, false, true), W::None);
        QCOMPARE(MHS::drainedQueueWait(false, false, false, true), W::None);
        QCOMPARE(MHS::waitMs(W::PhoneBackup), 30 * 60 * 1000);
        QCOMPARE(MHS::waitMs(W::BatchIdle), 20 * 1000);
        QVERIFY(MHS::v2SessionFulfilled(true, 3, 3));
        QVERIFY(MHS::v2SessionFulfilled(true, -1, 0));
        QVERIFY(!MHS::v2SessionFulfilled(true, 3, 2));
        QVERIFY(!MHS::v2SessionFulfilled(false, -1, 5));
    }

    void testPhoneSyncTransferErrorOrder() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        using K = MHS::TransferErrorKind;
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"status", 2}, {"error_code", -1}}) == K::PhoneIdle);
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"status", 1}, {"error_code", -1}}) == K::PhoneActive);
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"status", 1}}) == K::PhoneActive);
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"error_code", -1}}) == K::Failed);
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"status", 0}, {"error_code", 7}}) == K::Failed);
        QVERIFY(MHS::classifyTransferError(QJsonObject{{"status", 0}, {"error_code", 0}}) == K::Ignore);
    }

    void testOfflineRawCodecContextReuse() {
        const QList<int> sizes{0, 1, 64, 1024, 4096};
        for (int round = 0; round < 3; ++round) {
            for (const int size : sizes) {
                QJsonObject raw;
                raw.insert(QStringLiteral("id"), size);
                if (size > 0) raw.insert(QStringLiteral("body"), QString(size, QLatin1Char('a' + (size % 7))));
                const QByteArray packed = ZaloOfflineStore::encodeRaw(raw);
                QCOMPARE(ZaloOfflineStore::decodeRaw(packed), raw);
            }
        }
        QVERIFY(ZaloOfflineStore::encodeRaw(QJsonObject()).isEmpty());
        QVERIFY(ZaloOfflineStore::decodeRaw(QVariant(QByteArray("\x28\xB5\x2F\xFD\x00\x00", 6))).isEmpty());
    }

    void testOfflineStoreSqlite() {
        ZaloOfflineStore store;

        Zalos::Core::Models::ConversationItem item;
        item.id = "test-conv-sqlite";
        item.name = "Test SQLite Contact";
        item.lastMessage = "Tin nhắn lưu ngoại tuyến";
        item.timestampStr = "12:30";
        item.unreadCount = 0;
        item.isOnline = true;
        item.isPinned = false;
        item.category = "priority";

        bool savedConv = store.saveConversation(item);
        QVERIFY(savedConv);

        QVector<Zalos::Core::Models::ConversationItem> convs = store.loadConversations();
        QVERIFY(!convs.isEmpty());

        Zalos::Core::Models::MessageItem msg;
        msg.id = "msg-sqlite-1";
        msg.senderName = "Tôi";
        msg.text = "Tin nhắn offline SQLite";
        msg.timeStr = "12:31";
        msg.isMine = true;
        msg.isE2EE = false;
        msg.setMessageType(Zalos::Core::Models::MessageType::Text);

        bool savedMsg = store.saveMessage("test-conv-sqlite", msg);
        QVERIFY(savedMsg);

        QVector<Zalos::Core::Models::MessageItem> msgs = store.loadMessages("test-conv-sqlite");
        QVERIFY(!msgs.isEmpty());
        QCOMPARE(msgs.first().text, QString("Tin nhắn offline SQLite"));
        const QHash<QString, QString> saved = store.savedMessageSenders({"msg-sqlite-1", "msg-sqlite-missing"});
        QCOMPARE(saved.size(), 1);
        QVERIFY(saved.contains("msg-sqlite-1"));
        QVERIFY(store.savedMessageSenders({}).isEmpty());
        Zalos::Core::Models::MessageItem other;
        other.id = "msg-sqlite-2";
        other.senderId = "u-wrong";
        other.text = "x";
        other.setMessageType(Zalos::Core::Models::MessageType::Text);
        QVERIFY(store.saveMessage("test-conv-sqlite", other));
        QCOMPARE(store.correctMessageSenders({{"msg-sqlite-2", "u-right"}, {"msg-sqlite-1", "u-right"}}), 1);
        QCOMPARE(store.savedMessageSenders({"msg-sqlite-2"}).value("msg-sqlite-2"), QStringLiteral("u-right"));
        QCOMPARE(store.correctMessageSenders({{"msg-sqlite-2", "u-right"}}), 0);
        Zalos::Core::Models::MessageItem legacy = other;
        legacy.id = "msg-sqlite-3";
        QVERIFY(store.saveMessage("test-conv-sqlite", legacy));
        Db::Database& nullingDb = store.databaseForTesting();
        QVERIFY(nullingDb.exec(QStringLiteral("UPDATE messages SET sender_id = NULL WHERE id = 'msg-sqlite-3';")));
        QCOMPARE(store.correctMessageSenders({{"msg-sqlite-3", "u-right"}}), 1);
        QCOMPARE(store.savedMessageSenders({"msg-sqlite-3"}).value("msg-sqlite-3"), QStringLiteral("u-right"));
        Zalos::Core::Models::MessageItem quoted = other;
        quoted.id = "msg-sqlite-4";
        QVERIFY(store.saveMessage("test-conv-sqlite", quoted,
                                  QJsonObject{{"msgId", "msg-sqlite-4"}, {"uidFrom", "u-wrong"}, {"quote", QJsonObject{}}}));
        QCOMPARE(store.correctMessageSenders({{"msg-sqlite-4", "u-right"}}), 1);
        QCOMPARE(store.rawMessage("msg-sqlite-4").value("uidFrom").toString(), QStringLiteral("u-right"));

        ZaloClient parserClient;
        parserClient.setMyUidForTesting(QStringLiteral("u-sqlite-me"));
        const Zalos::Core::Models::MessageItem parsedPlain = parserClient.toMessageItemForTesting(
            QJsonObject{{"msgId", "msg-sqlite-plain"}, {"cliMsgId", "cli-sqlite-plain"},
                        {"uidFrom", "u-sqlite-peer"}, {"idTo", "u-sqlite-me"},
                        {"msgType", "webchat"}, {"content", "Tin nhan thuong"},
                        {"ts", "1700000000000"}},
            false);
        QCOMPARE(parsedPlain.type(), Zalos::Core::Models::MessageType::Text);
        QVERIFY(!parsedPlain.hasExtras());
        QVERIFY(store.saveMessage(QStringLiteral("test-conv-sqlite-plain"), parsedPlain));
        const QVector<Zalos::Core::Models::MessageItem> reloadedPlain =
            store.loadMessages(QStringLiteral("test-conv-sqlite-plain"));
        QCOMPARE(reloadedPlain.size(), 1);
        QCOMPARE(reloadedPlain.first().type(), Zalos::Core::Models::MessageType::Text);
        QCOMPARE(reloadedPlain.first().text, QStringLiteral("Tin nhan thuong"));
        QVERIFY(!reloadedPlain.first().hasExtras());

        store.setOfflineActive(true);
        QCOMPARE(store.syncState(), QString("DISCONNECTED"));

        store.setOfflineActive(false);
        QCOMPARE(store.syncState(), QString("CONNECTED"));
    }

    void testRecalledContentLeavesStore() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("live.db")));
        store.bindOwner(QStringLiteral("u-recall-owner"));
        const QString secret = QStringLiteral("fixturesecretword");
        auto item = [&](const QString& id) {
            MessageItem m;
            m.id = id;
            m.cliMsgId = id + QStringLiteral("-cli");
            m.senderId = QStringLiteral("u-recall-peer");
            m.text = secret + QLatin1Char(' ') + id;
            m.setMessageType(MessageType::Text);
            m.ts = 1000;
            m.timeStr = QStringLiteral("00:00");
            return m;
        };
        auto raw = [&](const QString& id) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id + "-cli"}, {"uidFrom", "u-recall-peer"},
                               {"idTo", "u-recall-owner"}, {"ts", "1000"}, {"msgType", "webchat"},
                               {"content", secret}, {"actionId", "1"}};
        };

        QVERIFY(store.saveMessage("c-recall", item("r-1"), raw("r-1")));
        QVERIFY(store.markRecalled("c-recall", "r-1", "Recalled"));
        const QJsonObject scrubbed = store.rawMessage("r-1");
        QCOMPARE(scrubbed.value("msgId").toString(), QString("r-1"));
        QCOMPARE(scrubbed.value("cliMsgId").toString(), QString("r-1-cli"));
        QCOMPARE(scrubbed.value("uidFrom").toString(), QString("u-recall-peer"));
        QVERIFY(!scrubbed.contains("content"));
        QVERIFY(!scrubbed.contains("actionId"));

        MessageItem live = item("r-2");
        QVERIFY(store.saveMessage("c-recall", live, raw("r-2")));
        live.isRecalled = true;
        live.text = QStringLiteral("Recalled");
        QVERIFY(store.saveMessage("c-recall", live, raw("r-2")));
        QVERIFY(!store.rawMessage("r-2").contains("content"));
        QVERIFY(store.saveMessage("c-recall", item("r-2"), raw("r-2")));
        QVERIFY(!store.rawMessage("r-2").contains("content"));
        QCOMPARE(store.rawMessage("r-2").value("msgId").toString(), QString("r-2"));

        QVERIFY(store.saveMessage("c-recall", item("r-3"), raw("r-3")));
        QVERIFY(store.deleteMessage("r-3"));
        const QString snapshot = tmp.filePath("snapshot.db");
        QVERIFY(store.snapshotTo(snapshot));
        QFile file(snapshot);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!file.readAll().contains(secret.toUtf8()));
        QCOMPARE(store.searchMessages(secret).size(), 0);
    }

    void testTombstonesHoldAcrossSavesAndImports() {
        using Zalos::Core::Models::MessageItem;
        QTemporaryDir tmp;
        ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath("tombstones.db")));
        store.bindOwner(QStringLiteral("u-tomb-owner"));
        const QString conv = QStringLiteral("u-tomb-peer");
        const QString peer = QStringLiteral("u-tomb-peer");
        auto item = [](const QString& id, const QString& sender) {
            MessageItem m;
            m.id = id;
            m.senderId = sender;
            m.text = QStringLiteral("Fixture body ") + id;
            m.setMessageType(MessageType::Text);
            m.ts = 5000;
            return m;
        };
        auto stored = [&store, &conv](const QString& id) {
            for (const auto& m : store.loadMessages(conv)) {
                if (m.id == id) return m;
            }
            return MessageItem();
        };

        QVERIFY(store.recordRecall(conv, "t-1", "undo", peer, "Recalled", 4000));
        QCOMPARE(store.tombstoneFor(conv, "t-1", peer).kind, QStringLiteral("undo"));
        QVERIFY(store.saveMessage(conv, item("t-1", peer), {}, false));
        QVERIFY(stored("t-1").isRecalled);
        QCOMPARE(stored("t-1").text, QStringLiteral("Recalled"));

        QVERIFY(store.recordRecall(conv, "t-2", "undo", peer, "Recalled", 4000));
        QVERIFY(store.saveMessage(conv, item("t-2", QStringLiteral("u-tomb-third")), {}, false));
        QVERIFY(!stored("t-2").isRecalled);
        QCOMPARE(stored("t-2").text, QStringLiteral("Fixture body t-2"));

        QVERIFY(store.saveMessage(conv, item("t-3", peer), {}, false));
        QVERIFY(store.deleteMessage("t-3"));
        QVERIFY(!store.saveMessage(conv, item("t-3", peer), {}, false));
        QVERIFY(stored("t-3").id.isEmpty());

        ZaloOfflineStore source;
        QVERIFY(source.initializeDatabase(tmp.filePath("tombstones-source.db")));
        source.bindOwner(QStringLiteral("u-tomb-owner"));
        QVERIFY(source.saveMessage(conv, item("t-3", peer), {}, false));
        QVERIFY(source.saveMessage(conv, item("t-4", peer), {}, false));
        QVERIFY(source.recordRecall(conv, "t-5", "undo", peer, "Recalled", 4000));
        QVERIFY(source.snapshotTo(tmp.filePath("tombstones-snapshot.db")));
        QVERIFY(store.mergeFromSnapshot(tmp.filePath("tombstones-snapshot.db")).ok);
        QVERIFY(stored("t-3").id.isEmpty());
        QVERIFY(!stored("t-4").id.isEmpty());
        QVERIFY(stored("t-5").isRecalled);
        QVERIFY(store.saveMessage(conv, item("t-5", peer), {}, false));
        QVERIFY(stored("t-5").isRecalled);

        store.clearCache();
        QVERIFY(store.tombstoneFor(conv, "t-1", peer).kind.isEmpty());
        QVERIFY(store.tombstoneFor(conv, "t-3", peer).kind.isEmpty());
    }

    void testOfflineCacheTimelineAndOwner() {
        {
            ZaloOfflineStore store;
            store.bindOwner("u-owner-fixture");
            store.clearCache();
            store.bindOwner("u-owner-fixture");
            ConversationItem conv; conv.id = "u-fixture-peer"; conv.name = "Fixture Peer"; conv.lastTs = 2000;
            conv.lastMessage = "second"; conv.isMuted = true;
            QVERIFY(store.saveConversation(conv));
            MessageItem later; later.id = "502"; later.text = "second"; later.ts = 2000; later.senderId = "u-fixture-peer";
            MessageItem earlier; earlier.id = "501"; earlier.text = "first"; earlier.ts = 1000; earlier.isMine = true;
            earlier.setStatus(MessageStatus::Seen); earlier.setQuoteText("q"); earlier.setQuoteSender("Fixture");
            const QJsonObject raw{{"msgId", "502"}, {"uidFrom", "u-fixture-peer"}, {"idTo", "0"}, {"content", "second"}};
            QVERIFY(store.saveMessage("u-fixture-peer", later, raw, false));
            QVERIFY(store.saveMessage("u-fixture-peer", earlier, {}, false));
            MessageItem localEcho; localEcho.id = "local-1-1"; localEcho.text = "x";
            QVERIFY(!store.saveMessage("u-fixture-peer", localEcho));
            later.reaction = "❤️";
            QVERIFY(store.saveMessage("u-fixture-peer", later));
            store.saveProfile({"u-fixture-peer", "Fixture Peer", "", false, 0, true});

            QHash<QString, QJsonObject> raws;
            const auto msgs = store.loadMessages("u-fixture-peer", &raws);
            QCOMPARE(msgs.size(), 2);
            QCOMPARE(msgs.at(0).id, QString("501"));
            QCOMPARE(msgs.at(0).status(), QString("seen"));
            QCOMPARE(msgs.at(0).quoteText(), QString("q"));
            QCOMPARE(msgs.at(1).reaction, QString::fromUtf8("❤️"));
            QCOMPARE(raws.value("502").value("content").toString(), QString("second"));
            QCOMPARE(store.loadConversations().first().lastTs, qint64(2000));
        }

        {
            ZaloClient client;
            QVERIFY(!client.openOfflineCacheForTesting("u-someone-else"));
            QVERIFY(client.openOfflineCacheForTesting("u-owner-fixture"));
            QVERIFY(client.conversationModel()->contains("u-fixture-peer"));
            QCOMPARE(client.conversationModel()->conversation("u-fixture-peer").isMuted, true);
            selectConversationSettled(client, "u-fixture-peer", "Fixture Peer", "");
            QCOMPARE(client.messageModel()->rowCount(), 2);
            QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                     QString("501"));
            QVERIFY(client.removal()->canRecall("501") == false);
        }

        {
            ZaloOfflineStore store;
            QVERIFY(store.bindOwner("u-other-owner"));
            QVERIFY(store.loadConversations().isEmpty());
            QVERIFY(store.loadMessages("u-fixture-peer").isEmpty());
            store.clearCache();
        }
    }

    void testUnreadMentionRestoredFromStore() {
        const QString owner = QStringLiteral("u-mention-owner");
        {
            ZaloOfflineStore store;
            store.clearCache();
            store.bindOwner(owner);
            const auto mentionOf = [](const QString& uid) {
                return QJsonArray{QJsonObject{{"uid", uid}, {"pos", 0}, {"len", 4}, {"type", 0}}};
            };
            const auto addConv = [&store](const QString& id, int unread) {
                ConversationItem conv;
                conv.id = id;
                conv.name = id;
                conv.unreadCount = unread;
                conv.isGroup = id.startsWith(QStringLiteral("g-"));
                conv.lastTs = 1700000000000LL;
                QVERIFY(store.saveConversation(conv));
            };
            const auto addIncoming = [&store, &owner](const QString& convId, const QString& msgId, const QJsonArray& mentions,
                                                      bool isMine, bool isRecalled) {
                MessageItem item;
                item.id = msgId;
                item.text = QStringLiteral("Fixture");
                item.ts = 1700000000000LL + msgId.toLongLong();
                item.senderId = isMine ? owner : QStringLiteral("u-mention-peer");
                item.isMine = isMine;
                item.isRecalled = isRecalled;
                item.setMessageType(MessageType::Text);
                QJsonObject raw{{"msgId", msgId}, {"uidFrom", item.senderId}, {"idTo", convId}, {"msgType", "webchat"},
                                {"content", "Fixture"}, {"ts", QString::number(item.ts)}};
                if (!mentions.isEmpty()) raw.insert(QStringLiteral("mentions"), mentions);
                QVERIFY(store.saveMessage(convId, item, raw, convId.startsWith(QStringLiteral("g-"))));
            };
            const QJsonArray none;

            addConv(QStringLiteral("u-mm-hit"), 2);
            QVERIFY(store.saveReadPoint(QStringLiteral("u-mm-hit"), QStringLiteral("100")));
            addIncoming(QStringLiteral("u-mm-hit"), QStringLiteral("101"), none, false, false);
            addIncoming(QStringLiteral("u-mm-hit"), QStringLiteral("102"), mentionOf(owner), false, false);

            addConv(QStringLiteral("g-mm-all"), 1);
            QVERIFY(store.saveReadPoint(QStringLiteral("g-mm-all"), QStringLiteral("200")));
            addIncoming(QStringLiteral("g-mm-all"), QStringLiteral("201"), mentionOf(QStringLiteral("-1")), false, false);

            addConv(QStringLiteral("g-mm-other"), 2);
            QVERIFY(store.saveReadPoint(QStringLiteral("g-mm-other"), QStringLiteral("300")));
            addIncoming(QStringLiteral("g-mm-other"), QStringLiteral("301"), mentionOf(owner + QStringLiteral("-2")), false, false);
            addIncoming(QStringLiteral("g-mm-other"), QStringLiteral("302"), mentionOf(QStringLiteral("-10")), false, false);

            addConv(QStringLiteral("u-mm-before"), 1);
            QVERIFY(store.saveReadPoint(QStringLiteral("u-mm-before"), QStringLiteral("500")));
            addIncoming(QStringLiteral("u-mm-before"), QStringLiteral("400"), mentionOf(owner), false, false);
            addIncoming(QStringLiteral("u-mm-before"), QStringLiteral("501"), none, false, false);

            addConv(QStringLiteral("u-mm-mine"), 1);
            QVERIFY(store.saveReadPoint(QStringLiteral("u-mm-mine"), QStringLiteral("600")));
            addIncoming(QStringLiteral("u-mm-mine"), QStringLiteral("601"), mentionOf(owner), true, false);

            addConv(QStringLiteral("u-mm-recalled"), 1);
            QVERIFY(store.saveReadPoint(QStringLiteral("u-mm-recalled"), QStringLiteral("700")));
            addIncoming(QStringLiteral("u-mm-recalled"), QStringLiteral("701"), mentionOf(owner), false, true);

            addConv(QStringLiteral("u-mm-noread"), 1);
            addIncoming(QStringLiteral("u-mm-noread"), QStringLiteral("801"), mentionOf(owner), false, false);

            addConv(QStringLiteral("u-mm-zero"), 0);
            QVERIFY(store.saveReadPoint(QStringLiteral("u-mm-zero"), QStringLiteral("900")));
            addIncoming(QStringLiteral("u-mm-zero"), QStringLiteral("901"), mentionOf(owner), false, false);
        }
        {
            ZaloClient client;
            client.setMyUidForTesting(owner);
            QVERIFY(client.openOfflineCacheForTesting(owner));
            auto* model = client.conversationModel();
            QVERIFY(model->conversation(QStringLiteral("u-mm-hit")).hasUnreadMention);
            QVERIFY(model->conversation(QStringLiteral("g-mm-all")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("g-mm-other")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("u-mm-before")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("u-mm-mine")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("u-mm-recalled")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("u-mm-noread")).hasUnreadMention);
            QVERIFY(!model->conversation(QStringLiteral("u-mm-zero")).hasUnreadMention);
            QVERIFY(model->hasAnyUnreadMention());
            model->clearUnread(QStringLiteral("u-mm-hit"));
            QVERIFY(!model->conversation(QStringLiteral("u-mm-hit")).hasUnreadMention);
            QVERIFY(model->hasAnyUnreadMention());
            model->setUnreadCount(QStringLiteral("g-mm-all"), 0);
            QVERIFY(!model->conversation(QStringLiteral("g-mm-all")).hasUnreadMention);
            QVERIFY(!model->hasAnyUnreadMention());
        }
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
        }
    }

    void testMobileHistoryBackupPipeline() {
        using Zalos::Core::Sync::MobileHistorySync;

        const auto keys = MobileHistorySync::generateKeyPair();
        QVERIFY(!keys.publicKeyBase64.isEmpty());
        const QByteArray der = QByteArray::fromBase64(keys.publicKeyBase64.toLatin1());
        const unsigned char* p = reinterpret_cast<const unsigned char*>(der.constData());
        EVP_PKEY* pub = d2i_PUBKEY(nullptr, &p, der.size());
        QVERIFY(pub != nullptr);
        const QByteArray backupKey = QByteArray::fromHex("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff");
        EVP_PKEY_CTX* ectx = EVP_PKEY_CTX_new(pub, nullptr);
        QVERIFY(EVP_PKEY_encrypt_init(ectx) == 1);
        EVP_PKEY_CTX_set_rsa_padding(ectx, RSA_PKCS1_PADDING);
        size_t clen = 0;
        EVP_PKEY_encrypt(ectx, nullptr, &clen, reinterpret_cast<const unsigned char*>(backupKey.constData()), backupKey.size());
        QByteArray cipher(int(clen), '\0');
        QVERIFY(EVP_PKEY_encrypt(ectx, reinterpret_cast<unsigned char*>(cipher.data()), &clen,
                                 reinterpret_cast<const unsigned char*>(backupKey.constData()), backupKey.size()) == 1);
        cipher.resize(int(clen));
        EVP_PKEY_CTX_free(ectx);
        EVP_PKEY_free(pub);
        bool ok = false;
        QCOMPARE(MobileHistorySync::rsaDecrypt(keys.privateKeyPem, QString::fromLatin1(cipher.toBase64()), &ok), backupKey);
        QVERIFY(ok);
        const QString keyText = MobileHistorySync::backupKeyText(backupKey, 1);
        QCOMPARE(keyText, QString::fromLatin1(backupKey.toHex()));

        QTemporaryDir work;
        QVERIFY(work.isValid());
        auto makeDb = [&](const QString& name, const QList<QVariantList>& rows) {
            {
                auto db = Db::Database::open(work.filePath(name), Db::OpenMode::ReadWriteCreate);
                QVERIFY(db.isOpen());
                QVERIFY(db.exec(QStringLiteral("CREATE TABLE ChatContent (MsgType INTEGER, TimeStamp INTEGER, MsgStatus INTEGER, "
                                               "CliMsgId TEXT, SenderId TEXT, GlbMsgId TEXT, MsgContent TEXT, BinNet BLOB, TTL INTEGER)")));
                Db::Query q(db);
                for (const QVariantList& r : rows) {
                    q.prepare(QStringLiteral("INSERT INTO ChatContent VALUES (?,?,?,?,?,?,?,?,?)"));
                    for (const QVariant& v : r) q.addBindValue(v);
                    QVERIFY(q.exec());
                }
                q.finish();
                db.close();
            }
        };
        makeDb("1001.db", {{0, 1000, 1, "c1", "1001", "5001", QString::fromUtf8("chào bạn"), QByteArray(), 0},
                           {0, 2000, 1, "c2", "1111", "5002", QString::fromUtf8("chào"), QByteArray(), 0},
                           {36, 3000, 1, "c3", "1001", "5003", "", QByteArray(), 0}});
        makeDb("group_2002.db", {{0, 1500, 1, "c4", "1003", "6001", "hello group", QByteArray(), 0}});

        QByteArray payload;
        QByteArray table;
        QStringList names{"1001.db", "group_2002.db"};
        auto be32 = [](QByteArray& b, quint32 v) { b.append(char(v >> 24)).append(char(v >> 16)).append(char(v >> 8)).append(char(v)); };
        for (const QString& n : names) {
            QFile f(work.filePath(n));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray data = f.readAll();
            be32(table, quint32(n.size()));
            table.append(n.toLatin1());
            be32(table, quint32(data.size()));
            payload.append(data);
        }
        QByteArray xz(int(lzma_stream_buffer_bound(size_t(payload.size()))), '\0');
        size_t xzLen = 0;
        QCOMPARE(lzma_easy_buffer_encode(6, LZMA_CHECK_CRC64, nullptr, reinterpret_cast<const uint8_t*>(payload.constData()),
                                         size_t(payload.size()), reinterpret_cast<uint8_t*>(xz.data()), &xzLen, size_t(xz.size())),
                 LZMA_OK);
        xz.resize(int(xzLen));
        QByteArray plain = QByteArray("ZDB4.0") + QByteArray(8, '\0');
        be32(plain, quint32(names.size()));
        plain += table + xz;
        plain.append(QByteArray((16 - plain.size() % 16) % 16, '\0'));
        const QByteArray aesKey = keyText.left(32).toUpper().toLatin1();
        QByteArray enc;
        for (int off = 0; off < plain.size(); off += 65536) {
            const QByteArray part = plain.mid(off, 65536);
            EVP_CIPHER_CTX* c = EVP_CIPHER_CTX_new();
            const unsigned char iv[16] = {0};
            EVP_EncryptInit_ex(c, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char*>(aesKey.constData()), iv);
            EVP_CIPHER_CTX_set_padding(c, 0);
            QByteArray out(part.size() + 16, '\0');
            int l1 = 0, l2 = 0;
            EVP_EncryptUpdate(c, reinterpret_cast<unsigned char*>(out.data()), &l1,
                              reinterpret_cast<const unsigned char*>(part.constData()), part.size());
            EVP_EncryptFinal_ex(c, reinterpret_cast<unsigned char*>(out.data()) + l1, &l2);
            EVP_CIPHER_CTX_free(c);
            enc += out.left(l1 + l2);
        }
        QFile backup(work.filePath("backup.zdb"));
        QVERIFY(backup.open(QIODevice::WriteOnly));
        backup.write(enc);
        backup.close();

        std::string err;
        QVERIFY(!Zalos::Core::Crypto::DbCross::decompressAndDecryptZdb4(work.filePath("backup.zdb").toStdString(),
                                                                       work.filePath("bad").toStdString(),
                                                                       std::string(64, 'f'), &err));
        QVERIFY(!err.empty());
        QVERIFY(Zalos::Core::Crypto::DbCross::decompressAndDecryptZdb4(work.filePath("backup.zdb").toStdString(),
                                                                      work.filePath("out").toStdString(),
                                                                      keyText.toStdString(), &err));
        {
            QFile odd(QDir(work.filePath("out")).filePath("u-odd.db"));
            QVERIFY(odd.open(QIODevice::WriteOnly));
        }
        const auto stats = Zalos::Core::Sync::PhoneBackup::scan(work.filePath("out"), "1111");
        auto convs = stats.conversations;
        QCOMPARE(stats.groups, QSet<QString>{"2002"});
        QVERIFY(stats.users.contains("1001"));
        QVERIFY(!stats.users.contains("1111"));
        for (auto& c : convs) {
            QVERIFY(c.rows.isEmpty());
            Zalos::Core::Sync::PhoneBackup::Reader reader(c.sourceFile);
            for (auto page = reader.next(2); !page.isEmpty(); page = reader.next(2)) {
                QVERIFY(page.size() <= 2);
                c.rows += page;
            }
            QCOMPARE(int(c.rows.size()), c.rowCount);
        }
        QCOMPARE(convs.size(), 2);
        QCOMPARE(stats.files, 3);
        QCOMPARE(stats.badName, 1);
        QCOMPARE(stats.noRows, 0);
        QCOMPARE(stats.badNameShapes, (QMap<QString, int>{{"u5", 1}}));

        const QHash<QString, QString> ids{{"1001", "9001"}, {"2002", "9002"}, {"1003", "9003"}};
        int skipped = 0;
        QJsonArray oneToOne;
        QJsonArray group;
        for (const auto& c : convs) {
            const QJsonArray m = MobileHistorySync::toMessages(c, ids, "1111", "u-me-fixture", &skipped);
            (c.isGroup ? group : oneToOne) = m;
        }
        QCOMPARE(skipped, 0);
        {
            bool sawRecall = false;
            for (const QJsonValue& v : oneToOne) {
                if (v.toObject().value("msgType").toString() == QStringLiteral("chat.undo")
                    && v.toObject().value("content").toObject().value("globalMsgId").toString() == QStringLiteral("5003")) {
                    sawRecall = true;
                }
            }
            QVERIFY(sawRecall);
        }
        {
            MobileHistorySync::BackupConversation media;
            media.plainId = "1001";
            MobileHistorySync::BackupRow photoRow;
            photoRow.globalMsgId = "7001"; photoRow.cliMsgId = "c9"; photoRow.msgType = 3; photoRow.ts = 4000;
            photoRow.senderId = "1001"; photoRow.text = "[Photo] ";
            media.rows = {photoRow};
            int skippedMedia = 0;
            QVERIFY(MobileHistorySync::toMessages(media, ids, "1111", "u-me-fixture", &skippedMedia).isEmpty());
            QCOMPARE(skippedMedia, 1);
        }
        QCOMPARE(oneToOne.size(), 4);
        QCOMPARE(oneToOne.at(0).toObject().value("uidFrom").toString(), QString("9001"));
        QCOMPARE(oneToOne.at(1).toObject().value("uidFrom").toString(), QString("0"));
        QCOMPARE(oneToOne.at(1).toObject().value("idTo").toString(), QString("9001"));
        QCOMPARE(group.at(0).toObject().value("idTo").toString(), QString("9002"));
        QCOMPARE(group.at(0).toObject().value("uidFrom").toString(), QString("9003"));
        QVERIFY(MobileHistorySync::toMessages(convs.at(0), {}, "1111", "u-me-fixture").isEmpty());

        ZaloClient client;
        emit client.apiClient()->session()->messagesReceived(oneToOne, false, true);
        emit client.apiClient()->session()->messagesReceived(group, true, true);
        QVERIFY(client.conversationModel()->contains("9001"));
        QVERIFY(client.conversationModel()->contains("9002"));
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 0);
        client.selectConversation("9001", "Fixture", "");
        QCOMPARE(client.messageModel()->rowCount(), 3);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::TextRole).toString(),
                 QString::fromUtf8("chào bạn"));

        client.requestMobileSync();
        QCOMPARE(client.mobileSyncState(), 5);

        MobileHistorySync::BackupConversation v2Conv;
        v2Conv.plainId = "u-v2-peer";
        v2Conv.isGroup = true;
        MobileHistorySync::BackupRow v2Row;
        v2Row.globalMsgId = "9009";
        v2Row.cliMsgId = "5005";
        v2Row.msgType = 1;
        v2Row.ts = 1700000300000ULL;
        v2Row.ttl = 30000;
        v2Row.senderId = "u-v2-sender";
        v2Row.text = "@All hello";
        Zalos::Core::Sync::V2::ParsedSyncV2Quote q;
        q.ownerId = "u-v2-owner";
        q.globalMsgId = 8008;
        q.cliMsgId = 4004;
        q.msg = "prev";
        q.fromD = "Owner";
        q.ts = 1700000200000ULL;
        v2Row.v2Quote = q;
        v2Row.v2Mentions = {Zalos::Core::Sync::V2::ParsedSyncV2Mention{QStringLiteral("-1"), 0, 4, 1},
                            Zalos::Core::Sync::V2::ParsedSyncV2Mention{QStringLiteral("u-v2-ment"), 5, 2, 0}};
        v2Conv.rows = {v2Row};
        const QHash<QString, QString> v2Ids{{"u-v2-peer", "u-v2-peer"}, {"u-v2-sender", "u-v2-sender"},
                                            {"u-v2-owner", "u-v2-owner"}, {"u-v2-ment", "u-v2-ment"}};
        const QJsonArray v2Out = MobileHistorySync::toMessages(v2Conv, v2Ids, "u-me-fixture", "u-me-fixture");
        QCOMPARE(v2Out.size(), 1);
        const QJsonObject v2Obj = v2Out.at(0).toObject();
        QCOMPARE(v2Obj.value("ttl").toVariant().toLongLong(), 30000LL);
        QCOMPARE(v2Obj.value("quote").toObject().value("ownerId").toString(), QStringLiteral("u-v2-owner"));
        QCOMPARE(v2Obj.value("quote").toObject().value("msg").toString(), QStringLiteral("prev"));
        QCOMPARE(v2Obj.value("mentions").toArray().size(), 2);
        QCOMPARE(v2Obj.value("mentions").toArray().at(0).toObject().value("uid").toString(), QStringLiteral("-1"));
        QCOMPARE(v2Obj.value("mentions").toArray().at(1).toObject().value("uid").toString(), QStringLiteral("u-v2-ment"));
    }

    void testPhoneSyncV2BatchImportsInBoundedChunks() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2ImportFixture fixture(QStringLiteral("u-v2b-owner"));
        fixture.begin();
        QByteArray batch;
        for (int i = 0; i < 4; ++i) batch += v2GroupFrame(i * 600, 600);
        for (int i = 4; i < 8; ++i) batch += v2PeerFrame(i * 600, 600);

        QStringList statuses;
        QObject context;
        connect(fixture.sync(), &MHS::stateChanged, &context,
                [&statuses](int, const QString& status) { statuses << status; });
        QVERIFY(!fixture.sync()->receiveV2BatchForTesting(batch, true).isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Done), 60000);

        QCOMPARE(fixture.storedGroup(), 2400);
        QCOMPARE(fixture.storedPeer(), 2400);
        QVERIFY2(statuses.last().contains("4800 messages from 2 conversations"), qPrintable(statuses.last()));
        QVERIFY(!statuses.filter("(8/8 conversations)").isEmpty());
        QCOMPARE(fixture.checkpoints().value("group/enc-g"), kV2FixtureLastTs);
        QCOMPARE(fixture.checkpoints().value("oneone/enc-u"), kV2FixtureLastTs);

        const qsizetype peak = fixture.sync()->peakV2RowsHeldForTesting();
        QVERIFY(peak > 0);
        QVERIFY(peak <= 500);
        qInfo("v2 batch of 4800 rows: rows held at once with whole-batch expansion 4800, with chunked import %lld",
              static_cast<long long>(peak));
    }

    void testPhoneSyncV2CorruptFrameKeepsCheckpointAndRetryCompletes() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2ImportFixture fixture(QStringLiteral("u-v2x-owner"));
        const QByteArray first = v2GroupFrame(0, 700);
        const QByteArray second = v2PeerFrame(1000, 300) + v2PeerFrame(1300, 300) + v2PeerFrame(1600, 300);
        QByteArray corrupt = second;
        corrupt[corrupt.size() - 1] = static_cast<char>(corrupt.at(corrupt.size() - 1) ^ 0x01);

        fixture.begin();
        fixture.sync()->receiveV2BatchForTesting(first, false);
        fixture.sync()->receiveV2BatchForTesting(corrupt, true);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Failed), 60000);
        QCOMPARE(fixture.storedGroup(), 700);
        QCOMPARE(fixture.storedPeer(), 0);
        QVERIFY(fixture.checkpoints().isEmpty());
        QVERIFY(fixture.syncedMarker() != QLatin1String("1"));

        fixture.begin();
        fixture.sync()->receiveV2BatchForTesting(first, false);
        fixture.sync()->receiveV2BatchForTesting(second, true);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Done), 60000);
        QCOMPARE(fixture.storedGroup(), 700);
        QCOMPARE(fixture.storedPeer(), 900);
        QCOMPARE(fixture.checkpoints().size(), 2);
    }

    void testPhoneSyncV2ReadFailureAfterFirstChunkKeepsCheckpoint() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2ImportFixture fixture(QStringLiteral("u-v2r-owner"));
        QByteArray batch;
        for (int i = 0; i < 4; ++i) batch += v2GroupFrame(i * 750, 750);

        fixture.begin();
        QString path;
        QStringList statuses;
        QObject context;
        connect(fixture.sync(), &MHS::messagesImported, &context, [&path]() { QFile::remove(path); });
        connect(fixture.sync(), &MHS::stateChanged, &context,
                [&statuses](int, const QString& status) { statuses << status; });
        path = fixture.sync()->receiveV2BatchForTesting(batch, true);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Failed), 60000);
        QVERIFY2(statuses.last().contains("read back"), qPrintable(statuses.last()));
        QCOMPARE(fixture.storedGroup(), 500);
        QVERIFY(fixture.checkpoints().isEmpty());
        QVERIFY(fixture.syncedMarker() != QLatin1String("1"));

        disconnect(fixture.sync(), nullptr, &context, nullptr);
        fixture.begin();
        fixture.sync()->receiveV2BatchForTesting(batch, true);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Done), 60000);
        QCOMPARE(fixture.storedGroup(), 3000);
        QCOMPARE(fixture.checkpoints().value("group/enc-g"), kV2FixtureLastTs);
    }

    void testPhoneSyncV2CancelMidBatchStopsAndRetries() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2ImportFixture fixture(QStringLiteral("u-v2k-owner"));
        QByteArray batch;
        for (int i = 0; i < 4; ++i) batch += v2GroupFrame(i * 750, 750);

        fixture.begin();
        MHS* sync = fixture.sync();
        int imports = 0;
        QString path;
        {
            QObject context;
            connect(sync, &MHS::messagesImported, &context, [sync, &imports]() {
                if (++imports == 1) QMetaObject::invokeMethod(sync, [sync]() { sync->cancel(); }, Qt::QueuedConnection);
            });
            path = sync->receiveV2BatchForTesting(batch, true);
            QTRY_COMPARE_WITH_TIMEOUT(sync->state(), int(MHS::Idle), 60000);
            QTest::qWait(300);
        }
        QCOMPARE(imports, 1);
        const int saved = fixture.storedGroup();
        QVERIFY(saved > 0);
        QVERIFY(saved <= 500);
        QVERIFY(fixture.checkpoints().isEmpty());
        QVERIFY(!QFile::exists(path));

        fixture.begin();
        sync->receiveV2BatchForTesting(batch, true);
        QTRY_COMPARE_WITH_TIMEOUT(sync->state(), int(MHS::Done), 60000);
        QCOMPARE(fixture.storedGroup(), 3000);
        QCOMPARE(fixture.checkpoints().value("group/enc-g"), kV2FixtureLastTs);
    }

    void testPhoneSyncV2BatchSpool() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("batch-1.bin");
        const QByteArray bytes("\x00\x01payload", 9);
        QVERIFY(MHS::spoolV2Batch(path, bytes));
        QVERIFY(QFile::exists(path));
        QFile spooled(path);
        QVERIFY(spooled.open(QIODevice::ReadOnly));
        QCOMPARE(spooled.readAll(), bytes);

        QVERIFY(MHS::v2SessionDrained(true, false, 0, false, false));
        QVERIFY(!MHS::v2SessionDrained(false, false, 0, false, false));
        QVERIFY(!MHS::v2SessionDrained(true, true, 0, false, false));
        QVERIFY(!MHS::v2SessionDrained(true, false, 1, false, false));
        QVERIFY(!MHS::v2SessionDrained(true, false, 0, true, false));
        QVERIFY(!MHS::v2SessionDrained(true, false, 0, false, true));
    }

    void testPhoneSyncV2IncrementalRanges() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        using Conv = Zalos::Core::Sync::V2::ParsedSyncV2Conversation;
        Conv group;
        group.convId = "g-a";
        group.convType = 2;
        group.lastTs = 5000;
        Conv direct;
        direct.convId = "u-b";
        direct.convType = 1;
        direct.lastTs = 9000;
        Conv unknown;
        unknown.convId = "u-c";
        unknown.convType = 1;
        unknown.lastTs = 0;
        QCOMPARE(MHS::v2PartitionOf(group), QStringLiteral("group/g-a"));
        QCOMPARE(MHS::v2PartitionOf(direct), QStringLiteral("oneone/u-b"));

        qint64 from = -1;
        qint64 to = -1;
        QVERIFY(MHS::v2QueryRange(5000, 0, &from, &to));
        QCOMPARE(from, qint64(0));
        QCOMPARE(to, qint64(5000));
        QVERIFY(MHS::v2QueryRange(5000, 4000, &from, &to));
        QCOMPARE(from, qint64(0));
        QCOMPARE(to, qint64(5000));
        QVERIFY(MHS::v2QueryRange(1000000, 900000, &from, &to));
        QCOMPARE(from, qint64(840000));
        QCOMPARE(to, qint64(1000000));
        QVERIFY(MHS::v2QueryRange(1000000, 1000, &from, &to));
        QCOMPARE(from, qint64(0));
        QVERIFY(!MHS::v2QueryRange(5000, 5000, &from, &to));
        QVERIFY(!MHS::v2QueryRange(5000, 6000, &from, &to));
        QVERIFY(MHS::v2QueryRange(0, 4000, &from, &to));
        QCOMPARE(from, qint64(0));
        QCOMPARE(to, qint64(9007199254740991LL));

        int upToDate = -1;
        const auto fetch = MHS::v2ConversationsToFetch({group, direct, unknown},
                                                       {{"group/g-a", 5000}, {"oneone/u-b", 100}}, &upToDate);
        QCOMPARE(upToDate, 1);
        QCOMPARE(fetch.size(), 2);
        QCOMPARE(fetch.at(0).convId, QStringLiteral("u-b"));
        QCOMPARE(fetch.at(1).convId, QStringLiteral("u-c"));
        Conv older;
        older.convId = "u-d";
        older.convType = 1;
        older.lastTs = 100;
        const auto ordered = MHS::v2ConversationsToFetch({unknown, older, direct}, {}, &upToDate);
        QCOMPARE(upToDate, 0);
        QCOMPARE(ordered.size(), 3);
        QCOMPARE(ordered.at(0).convId, QStringLiteral("u-b"));
        QCOMPARE(ordered.at(1).convId, QStringLiteral("u-d"));
        QCOMPARE(ordered.at(2).convId, QStringLiteral("u-c"));
        const auto marks = MHS::v2SessionCheckpoints({group, direct, unknown}, 0, 3, false, {});
        QCOMPARE(marks.size(), 2);
        QCOMPARE(marks.value("group/g-a"), qint64(5000));
        QCOMPARE(marks.value("oneone/u-b"), qint64(9000));
        QCOMPARE(MHS::v2SessionCheckpoints({group, direct}, 1, 2, false, {}).keys(), QStringList{"oneone/u-b"});
        QVERIFY(MHS::v2SessionCheckpoints({group, direct}, 0, 2, true, {}).isEmpty());
        QCOMPARE(MHS::v2SessionCheckpoints({group, direct}, 0, 2, false, {"g-a"}).keys(), QStringList{"oneone/u-b"});
        QVERIFY(MHS::v2SessionCheckpoints({group, direct}, 0, 2, false, {}, 1).isEmpty());
    }

    void testPhoneSyncV2PrefersIncremental() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QVERIFY(!MHS::v2PreferIncremental(QString(), QString()));
        QVERIFY(MHS::v2PreferIncremental("1", QString()));
        QVERIFY(!MHS::v2PreferIncremental("1", "1"));
        QVERIFY(!MHS::v2PreferIncremental(QString(), "1"));
        QVERIFY(MHS::v2IncrementalUnsupported(false));
        QVERIFY(!MHS::v2IncrementalUnsupported(true));
    }

    void testOfflineStoreSyncCheckpoints() {
        ZaloOfflineStore store;
        store.clearCache();
        QVERIFY(store.syncCheckpoints().isEmpty());
        QVERIFY(store.saveSyncCheckpoints({{"group/g-a", 5000}, {"oneone/u-b", 100}}));
        QVERIFY(store.saveSyncCheckpoints({{"group/g-a", 4000}, {"oneone/u-b", 300}}));
        const auto saved = store.syncCheckpoints();
        QCOMPARE(saved.size(), 2);
        QCOMPARE(saved.value("group/g-a"), qint64(5000));
        QCOMPARE(saved.value("oneone/u-b"), qint64(300));
        store.clearCache();
        QVERIFY(store.syncCheckpoints().isEmpty());
        MessageItem m;
        m.id = "9001";
        m.text = "x";
        m.setMessageType(MessageType::Text);
        m.ts = 1000;
        QVERIFY(store.saveMessage("u-ids", m));
        QCOMPARE(store.existingMessageIds({"9001", "9002"}), QSet<QString>{"9001"});
        QVERIFY(store.existingMessageIds({}).isEmpty());
        store.clearCache();
    }

    void testPhoneSyncV2StatusTimers() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        using W = MHS::Wait;
        QCOMPARE(MHS::v2StatusWait(2, false), W::PhoneBackup);
        QCOMPARE(MHS::v2StatusWait(2, true), W::PhoneBackup);
        QCOMPARE(MHS::v2StatusWait(1, false), W::FirstBatch);
        QCOMPARE(MHS::v2StatusWait(5, false), W::FirstBatch);
        QCOMPARE(MHS::v2StatusWait(4, false), W::FirstBatch);
        QCOMPARE(MHS::v2StatusWait(1, true), W::BatchIdle);
        QCOMPARE(MHS::v2StatusWait(4, true), W::BatchIdle);
        QCOMPARE(MHS::waitMs(W::FirstBatch), 60 * 1000);
        QCOMPARE(MHS::waitMs(W::SessionInfo), 60 * 1000);
        QVERIFY(MHS::v2CanRetrySession(0));
        QVERIFY(!MHS::v2CanRetrySession(1));
        QCOMPARE(MHS::v2AckTimeoutMs(), 10 * 1000);
        QVERIFY(!MHS::v2BatchSeen(0, 0));
        QVERIFY(MHS::v2BatchSeen(2, 2));
        QVERIFY(MHS::v2BatchSeen(0, 1));
    }

    void testPhoneSyncV2StallEndsPartially() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QVERIFY(!MHS::v2StallEndsPartially(0));
        QVERIFY(MHS::v2StallEndsPartially(30));
        QCOMPARE(MHS::v2PartialStatus(true, 270, 2707),
                 QStringLiteral("The phone stopped answering after 270 of 2707 conversations. Sync again to continue."));
        QCOMPARE(MHS::v2PartialStatus(false, 270, 2707),
                 QStringLiteral("Điện thoại ngừng phản hồi sau 270/2707 hội thoại. Bấm Đồng bộ lại để lấy tiếp."));
    }

    void testPhoneSyncV2FetchesStoredConversationWithoutCheckpoint() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        Zalos::Core::Sync::V2::ParsedSyncV2Conversation conv;
        conv.convId = "u-stored";
        conv.convType = 1;
        conv.lastTs = 9000;
        conv.lastGlobalId = 777;

        int upToDate = -1;
        const auto noCheckpoint = MHS::v2ConversationsToFetch({conv}, {}, &upToDate);
        QCOMPARE(upToDate, 0);
        QCOMPARE(noCheckpoint.size(), 1);
        QCOMPARE(noCheckpoint.at(0).convId, QStringLiteral("u-stored"));

        QVERIFY(MHS::v2ConversationsToFetch({conv}, {{"oneone/u-stored", 9000}}, &upToDate).isEmpty());
        QCOMPARE(upToDate, 1);
        QVERIFY(MHS::v2ConversationsToFetch({conv}, {{"oneone/u-stored", 9500}}, &upToDate).isEmpty());
        QCOMPARE(upToDate, 1);
        QCOMPARE(MHS::v2ConversationsToFetch({conv}, {{"oneone/u-stored", 8000}}, &upToDate).size(), 1);
    }

    void testPhoneSyncV2DownloadsBatches() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        TestSupport::LoopbackApi api;
        QVERIFY(api.isListening());
        V2ImportFixture fixture(QStringLiteral("u-v2-download"));
        MHS* sync = fixture.sync();
        QString status;
        connect(sync, &MHS::stateChanged, this, [&status](int, const QString& text) { status = text; });
        const auto announce = [&](const QString& name, int type, bool last) {
            sync->handleControl({{"act_type", "transfer_sync2"}, {"act", "upload_batch"},
                                 {"data", QJsonObject{{"batchType", type}, {"idx", 0}, {"isLast", last}, {"msgUrl", api.baseUrl() + name}}}});
        };
        const auto failsWith = [&](const QByteArray& response, int type, const QString& text) {
            api.setResponder([response](const TestSupport::LoopbackApi::Request&) { return response; });
            fixture.begin();
            announce(QStringLiteral("/broken-%1").arg(api.total()), type, true);
            const bool failed = QTest::qWaitFor([&]() { return sync->state() == MHS::Failed; }, 5000);
            return failed && status.contains(text) && sync->queuedV2BatchesForTesting() == 0;
        };

        api.setResponder([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("group")) ? v2GroupFrame(0, 40) : v2PeerFrame(100, 5);
        });
        fixture.begin();
        announce(QStringLiteral("/group"), 1, false);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.storedGroup(), 40, 5000);
        sync->handleControl({{"act_type", "transfer_sync2"}, {"act", "upload_batch"},
                             {"data", QJsonObject{{"batchType", 1}, {"idx", 1}, {"isLast", true}, {"msgUrl", api.baseUrl() + "/peer"}}}});
        QTRY_COMPARE_WITH_TIMEOUT(fixture.storedPeer(), 5, 5000);
        QTRY_COMPARE_WITH_TIMEOUT(sync->state(), int(MHS::Done), 5000);
        QCOMPARE(api.total(), 2);

        QVERIFY2(failsWith("HTTP/1.1 503 Busy\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 1,
                           QStringLiteral("Couldn't receive messages from the phone")), qPrintable(status));
        QVERIFY2(failsWith("HTTP/1.1 200 OK\r\nContent-Length: 70000000\r\nConnection: close\r\n\r\n" + QByteArray(4096, 'x'), 1,
                           QStringLiteral("too large (over 64 MB)")), qPrintable(status));
        QVERIFY2(failsWith("HTTP/1.1 503 Busy\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 2,
                           QStringLiteral("Couldn't receive messages from the phone")), qPrintable(status));

        api.setResponder([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        fixture.begin();
        announce(QStringLiteral("/late"), 1, true);
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);
        sync->cancel();
        const int stateAfterCancel = sync->state();
        api.answerHeld(v2GroupFrame(40, 40));
        QTest::qWait(150);
        QCOMPARE(sync->state(), stateAfterCancel);
        QCOMPARE(fixture.storedGroup(), 40);
        const QDir work(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("sync")));
        QDirIterator leftovers(work.path(), {QStringLiteral("v2-*.bin")}, QDir::Files, QDirIterator::Subdirectories);
        QVERIFY2(!leftovers.hasNext(), qPrintable(leftovers.next()));
    }

    void testPhoneSyncV2RequestSurvivesConnectionLoss() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2LinkFixture link;
        link.connectRealtime();
        QTRY_VERIFY(link.session()->isRealtimeConnected());
        link.requestSession(2);
        QTRY_COMPARE(link.requests().size(), 1);

        link.dropRealtime();
        QTRY_VERIFY(link.status().contains(QStringLiteral("Waiting to reconnect")));
        QCOMPARE(link.sync()->state(), int(MHS::PhonePreparing));
        QCOMPARE(link.sync()->pendingWaitForTesting(), MHS::Wait::Link);
        const int linkWaitMs = link.sync()->pendingWaitRemainingMsForTesting();
        QVERIFY2(linkWaitMs > 0 && linkWaitMs <= 2 * 60 * 1000 + 1000, qPrintable(QString::number(linkWaitMs)));

        link.connectRealtime();
        QTRY_COMPARE(link.requests().size(), 2);
        QCOMPARE(link.requests().at(1).value("data"), link.requests().at(0).value("data"));
        QVERIFY(!link.status().contains(QStringLiteral("Waiting to reconnect")));
        QCOMPARE(link.sync()->pendingWaitForTesting(), MHS::Wait::Confirm);
        QCOMPARE(link.sync()->v2SessionRetriesForTesting(), 1);

        link.acknowledge(0);
        QTest::qWait(400);
        QCOMPARE(link.requests().size(), 2);
        QCOMPARE(link.sync()->state(), int(MHS::PhonePreparing));
    }

    void testPhoneSyncV2RequestWaitsForFirstConnection() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        {
            V2LinkFixture link;
            link.requestSession(0);
            QVERIFY2(link.status().contains(QStringLiteral("Waiting to reconnect")), qPrintable(link.status()));
            QVERIFY(link.sync()->state() != int(MHS::Failed));
            link.connectRealtime();
            QTRY_COMPARE(link.requests().size(), 1);
        }
        {
            V2LinkFixture link;
            link.requestSession(0);
            link.sync()->expireTimeoutForTesting();
            QCOMPARE(link.sync()->state(), int(MHS::Failed));
            QVERIFY2(link.status().contains(QStringLiteral("Not connected to Zalo's servers yet")), qPrintable(link.status()));
        }
        {
            V2LinkFixture link;
            link.requestSession(0);
            QVERIFY(link.sync()->state() != int(MHS::Failed));
            link.sync()->cancel();
            QCOMPARE(link.sync()->state(), int(MHS::Idle));
            link.connectRealtime();
            QTRY_VERIFY(link.session()->isRealtimeConnected());
            QTest::qWait(500);
            QCOMPARE(link.requests().size(), 0);
        }
    }

    void testPhoneSyncV2RequestResendsAreLimited() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2LinkFixture link;
        link.connectRealtime();
        QTRY_VERIFY(link.session()->isRealtimeConnected());
        link.requestSession(2);
        for (int sent = 1; sent <= 3; ++sent) {
            QTRY_COMPARE(link.requests().size(), sent);
            QVERIFY(link.sync()->state() != int(MHS::Done));
            link.dropRealtime();
            QTRY_VERIFY(!link.session()->isRealtimeConnected());
            if (sent < 3) link.connectRealtime();
        }
        QTRY_COMPARE(link.sync()->state(), int(MHS::Done));
        QVERIFY2(link.status().contains(QStringLiteral("2 of 6 conversations")), qPrintable(link.status()));
    }

    void testPhoneSyncV2RequestIsNotRepeatedOnceAnswered() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        {
            V2LinkFixture link;
            link.connectRealtime();
            QTRY_VERIFY(link.session()->isRealtimeConnected());
            link.requestSession(2);
            QTRY_COMPARE(link.requests().size(), 1);
            const QString syncId = link.requests().at(0).value("data").toObject().value("syncId").toString();
            link.dropRealtime();
            QTRY_VERIFY(link.status().contains(QStringLiteral("Waiting to reconnect")));
            link.sync()->handleControl({{"act_type", "transfer_sync2"}, {"act", "transfer_status"},
                                        {"data", QJsonObject{{"syncId", syncId}, {"status", 5}}}});
            QCOMPARE(link.sync()->pendingWaitForTesting(), MHS::Wait::FirstBatch);
            link.connectRealtime();
            QTRY_VERIFY(link.session()->isRealtimeConnected());
            QTest::qWait(500);
            QCOMPARE(link.requests().size(), 1);
        }
        {
            V2LinkFixture link;
            link.connectRealtime();
            QTRY_VERIFY(link.session()->isRealtimeConnected());
            link.requestSession(2);
            QTRY_COMPARE(link.requests().size(), 1);
            link.acknowledge(4);
            QTRY_COMPARE(link.sync()->state(), int(MHS::Done));
            link.dropRealtime();
            QTRY_VERIFY(!link.session()->isRealtimeConnected());
            link.connectRealtime();
            QTRY_VERIFY(link.session()->isRealtimeConnected());
            QTest::qWait(500);
            QCOMPARE(link.requests().size(), 1);
        }
    }

    void testLoginInfoRequestIsSignedAndReadable() {
        const ZaloSession::LoginInfoRequest info = ZaloSession::loginInfoRequest("test-imei", "vi", 30, 685, 1700000000000LL);
        QStringList keys;
        QMap<QString, QString> values;
        for (const auto& [key, value] : info.query) {
            keys << key;
            values.insert(key, value);
        }
        QCOMPARE(keys, (QStringList{"client_version", "enc_ver", "params", "type", "zcid", "zcid_ext", "signkey", "nretry"}));
        QCOMPARE(values.value("type"), QString("30"));
        QCOMPARE(values.value("client_version"), QString("685"));
        QCOMPARE(values.value("enc_ver"), QString("v2"));
        QCOMPARE(values.value("nretry"), QString("0"));
        QCOMPARE(values.value("zcid"), QString("D030581B24D15348598F1FC1D1CE6BDF7786AACE1A11883E6084878E9DC9FEED"));
        const QMap<QString, QString> expected{{"computer_name", "Web"}, {"imei", "test-imei"}, {"language", "vi"}, {"ts", "1700000000000"}};
        bool ok = false;
        const QJsonObject body = QJsonDocument::fromJson(ZaloCrypto::decodeRespAES(info.key, values.value("params"), &ok)).object();
        QVERIFY(ok);
        QCOMPARE(body.size(), expected.size());
        for (auto it = expected.cbegin(); it != expected.cend(); ++it) QCOMPARE(body.value(it.key()).toVariant().toString(), it.value());
        const QString signature = values.take("signkey");
        values.remove("nretry");
        QCOMPARE(signature, ZaloCrypto::signKey("getlogininfo", values));
    }

    void testPhoneSyncV2RetriesSessionWithoutInfoBatch() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 2, 0);
        feedV2BatchesWithoutSessionInfo(sync);
        QCOMPARE(sync.queuedV2BatchesForTesting(), 4);

        QSignalSpy states(&sync, &MHS::stateChanged);
        int queuedWhenRetrySent = -1;
        connect(&sync, &MHS::stateChanged, this, [&](int state, const QString& status) {
            if (state == MHS::PhonePreparing && status.contains("(6/6)")) queuedWhenRetrySent = sync.queuedV2BatchesForTesting();
        });
        sync.expireTimeoutForTesting();
        QCOMPARE(sync.v2SessionRetriesForTesting(), 1);
        QCOMPARE(queuedWhenRetrySent, 0);
        QVERIFY(!states.isEmpty());
        QCOMPARE(states.first().at(0).toInt(), int(MHS::PhonePreparing));
        QVERIFY(states.first().at(1).toString().contains("(6/6)"));
    }

    void testPhoneSyncV2EndsPartiallyWhenSessionInfoNeverArrives() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 2, 1);
        feedV2BatchesWithoutSessionInfo(sync);

        QSignalSpy states(&sync, &MHS::stateChanged);
        sync.expireTimeoutForTesting();
        QCOMPARE(sync.state(), int(MHS::Done));
        QVERIFY(!states.isEmpty());
        const QString status = states.last().at(1).toString();
        QVERIFY2(status.contains("2 of 6 conversations"), qPrintable(status));
        QVERIFY2(!status.contains("30 minutes"), qPrintable(status));
    }

    void testPhoneSyncV2FailsClearlyWhenFirstSessionInfoNeverArrives() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 0, 1);
        feedV2BatchesWithoutSessionInfo(sync);

        QSignalSpy states(&sync, &MHS::stateChanged);
        sync.expireTimeoutForTesting();
        QCOMPARE(sync.state(), int(MHS::Failed));
        const QString status = states.last().at(1).toString();
        QVERIFY2(!status.contains("30 minutes"), qPrintable(status));
        QVERIFY2(status.contains("details needed to read"), qPrintable(status));
    }

    void testPhoneSyncV2NewBatchesExtendSessionInfoWaitUpToCap() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QCOMPARE(MHS::sessionInfoWaitMs(-5), 60 * 1000);
        QCOMPARE(MHS::sessionInfoWaitMs(0), 60 * 1000);
        QCOMPARE(MHS::sessionInfoWaitMs(150 * 1000), 30 * 1000);
        QCOMPARE(MHS::sessionInfoWaitMs(200 * 1000), 0);

        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.beginV2MessageSessionForTesting(6, 0, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        const auto batch = [&control](int idx) {
            control("upload_batch", {{"batchType", 1}, {"idx", idx}, {"isLast", false},
                                     {"msgUrl", QStringLiteral("https://example.invalid/batch-%1").arg(idx)}});
        };
        control("transfer_status", {{"status", 5}});
        batch(0);
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);

        sync.ageSessionInfoWaitForTesting(50 * 1000);
        batch(1);
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() > 50 * 1000);

        sync.ageSessionInfoWaitForTesting(100 * 1000);
        batch(2);
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() <= 32 * 1000);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() > 20 * 1000);

        control("transfer_status", {{"status", 5}});
        QVERIFY(sync.pendingWaitRemainingMsForTesting() <= 32 * 1000);
        QCOMPARE(sync.queuedV2BatchesForTesting(), 3);
    }

    void testPhoneSyncV2DownloadStallEndsPartially() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        for (const int done : {2, 0}) {
            MHS sync(&session);
            sync.setLanguage("en");
            sync.beginV2MessageSessionForTesting(6, done, 0);
            sync.armTimeoutForTesting(MHS::Wait::Download);
            QSignalSpy states(&sync, &MHS::stateChanged);
            sync.expireTimeoutForTesting();
            QVERIFY(!states.isEmpty());
            const QString status = states.last().at(1).toString();
            if (done > 0) {
                QCOMPARE(sync.state(), int(MHS::Done));
                QVERIFY2(status.contains("2 of 6 conversations"), qPrintable(status));
            } else {
                QCOMPARE(sync.state(), int(MHS::Failed));
                QVERIFY2(status.contains("network was down"), qPrintable(status));
            }
            QVERIFY2(!status.contains("Backup"), qPrintable(status));
        }
    }

    void testPhoneSyncV2BatchNoticeWithoutUrlIsNotSuccess() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 0, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        control("transfer_status", {{"status", 5}});
        control("upload_batch", {{"batchType", 1}, {"idx", 0}, {"isLast", false}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::FirstBatch);

        sync.expireTimeoutForTesting();
        QCOMPARE(sync.state(), int(MHS::Failed));
    }

    void testPhoneSyncV2MessageBatchErrorsKeepSessionAlive() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 0, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        control("transfer_status", {{"status", 5}});
        for (int i = 0; i < 3; ++i) {
            control("transfer_error", {{"batchType", 1}, {"idx", 1}, {"isLast", false}, {"errorCode", 502}});
        }
        control("upload_batch", {{"batchType", 1}, {"idx", 2}, {"isLast", false}, {"err", 7}});
        QVERIFY(sync.state() != int(MHS::Failed));
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::BatchIdle);

        control("transfer_error", {{"batchType", 2}, {"idx", 0}, {"isLast", true}, {"errorCode", 502}});
        QCOMPARE(sync.state(), int(MHS::Failed));
    }

    void testPhoneSyncV2PauseOutlastsMissingSessionInfo() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.beginV2MessageSessionForTesting(6, 0, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        control("transfer_status", {{"status", 2}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::PhoneBackup);
        control("upload_batch", {{"batchType", 1}, {"idx", 0}, {"isLast", true},
                                 {"msgUrl", "https://example.invalid/batch-0"}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::PhoneBackup);
        control("transfer_status", {{"status", 4}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);
        const int firstDeadline = sync.pendingWaitRemainingMsForTesting();
        QTest::qWait(50);
        control("transfer_status", {{"status", 5}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() < firstDeadline);
    }

    void testPhoneSyncV2UnansweredDialogAfterPauseIsReportedAsUnconfirmed() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 0, 0);
        const auto status = [&sync](int value) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", "transfer_status"},
                                {"data", QJsonObject{{"status", value}}}});
        };
        status(2);
        sync.handleControl({{"act_type", "transfer_sync2"}, {"act", "upload_batch"},
                            {"data", QJsonObject{{"batchType", 1}, {"idx", 0}, {"isLast", true},
                                                 {"msgUrl", "https://example.invalid/batch-0"}}}});
        status(3);
        QCOMPARE(sync.state(), int(MHS::WaitingConfirm));
        QCOMPARE(sync.queuedV2BatchesForTesting(), 1);
        QSignalSpy states(&sync, &MHS::stateChanged);
        sync.expireTimeoutForTesting();
        QCOMPARE(sync.state(), int(MHS::Failed));
        const QString text = states.last().at(1).toString();
        QVERIFY2(text.contains("did not confirm"), qPrintable(text));
        QCOMPARE(sync.v2SessionRetriesForTesting(), 0);
    }

    void testPhoneSyncV2DialogAfterQueuedBatchWaitsForConfirmation() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.setLanguage("en");
        sync.beginV2MessageSessionForTesting(6, 2, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        control("transfer_status", {{"status", 5}});
        control("upload_batch", {{"batchType", 1}, {"idx", 0}, {"isLast", true},
                                 {"msgUrl", "https://example.invalid/batch-0"}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::SessionInfo);
        control("transfer_status", {{"status", 3}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Confirm);
        const int deadline = sync.pendingWaitRemainingMsForTesting();
        QVERIFY(deadline > 60 * 1000);
        QTest::qWait(50);
        control("transfer_status", {{"status", 3}});
        QVERIFY(sync.pendingWaitRemainingMsForTesting() < deadline);

        QSignalSpy states(&sync, &MHS::stateChanged);
        sync.expireTimeoutForTesting();
        QCOMPARE(sync.state(), int(MHS::Failed));
        const QString text = states.last().at(1).toString();
        QVERIFY2(text.contains("did not confirm"), qPrintable(text));
    }

    void testPhoneSyncV2QueuedBatchKeepsOpenDialogDeadline() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        MHS sync(&session);
        sync.beginV2MessageSessionForTesting(6, 2, 0);
        const auto control = [&sync](const QString& act, const QJsonObject& data) {
            sync.handleControl({{"act_type", "transfer_sync2"}, {"act", act}, {"data", data}});
        };
        control("transfer_status", {{"status", 3}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Confirm);
        control("upload_batch", {{"batchType", 1}, {"idx", 0}, {"isLast", true},
                                 {"msgUrl", "https://example.invalid/batch-0"}});
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Confirm);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() > 60 * 1000);
        for (const auto wait : {MHS::Wait::BatchIdle, MHS::Wait::FirstBatch, MHS::Wait::PhoneBackup, MHS::Wait::SessionInfo}) {
            sync.armTimeoutForTesting(wait);
            QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Confirm);
        }
        sync.armTimeoutForTesting(MHS::Wait::Download);
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Download);
        sync.armTimeoutForTesting(MHS::Wait::BatchIdle);
        QCOMPARE(sync.pendingWaitForTesting(), MHS::Wait::Confirm);
        QVERIFY(sync.pendingWaitRemainingMsForTesting() > 60 * 1000);
    }

    void testPhoneSyncFirstConfirmationWaitsLonger() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        using W = MHS::Wait;
        constexpr int kConfirmedAtMinuteFour = 4 * 60 * 1000 + 22 * 1000;
        QVERIFY(MHS::waitMs(W::FirstConfirm) > kConfirmedAtMinuteFour);
        QCOMPARE(MHS::waitMs(W::FirstConfirm), 10 * 60 * 1000);
        QCOMPARE(MHS::v2RequestWait("conversation"), W::FirstConfirm);
        QCOMPARE(MHS::v2RequestWait("message"), W::Confirm);
        QCOMPARE(MHS::waitMs(W::Confirm), 3 * 60 * 1000);
        QCOMPARE(MHS::confirmWaitAfterV2SignalMs(0), 3 * 60 * 1000);
        QCOMPARE(MHS::confirmWaitAfterV2SignalMs(60 * 1000), 2 * 60 * 1000);
        QCOMPARE(MHS::confirmWaitAfterV2SignalMs(5 * 60 * 1000), 0);
    }

    void testPhoneSyncV2ImportingStateIsNotFlipped() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QVERIFY(MHS::holdsImportingState(MHS::Importing, MHS::PhonePreparing, true, true));
        QVERIFY(!MHS::holdsImportingState(MHS::Importing, MHS::PhonePreparing, true, false));
        QVERIFY(!MHS::holdsImportingState(MHS::Importing, MHS::PhonePreparing, false, true));
        QVERIFY(!MHS::holdsImportingState(MHS::PhonePreparing, MHS::Importing, true, true));
        QVERIFY(!MHS::holdsImportingState(MHS::Importing, MHS::Done, true, true));
        QVERIFY(!MHS::holdsImportingState(MHS::Importing, MHS::Failed, true, true));
    }

    void testPhoneSyncV2ProgressKeepsMoving() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QCOMPARE(MHS::v2MessageSessionProgress(0, 2706), 30);
        QCOMPARE(MHS::v2MessageSessionProgress(2706, 2706), 98);
        QVERIFY(MHS::v2MessageSessionProgress(720, 2706) > MHS::v2MessageSessionProgress(690, 2706));
        QCOMPARE(MHS::v2MessageSessionProgress(0, 0), 30);
        QCOMPARE(MHS::v2DownloadProgress(true, 2, 31), 31);
        QCOMPARE(MHS::v2DownloadProgress(true, 1, 34), 34);
        QCOMPARE(MHS::v2DownloadProgress(false, 2, 0), 30);
        QCOMPARE(MHS::v2DownloadProgress(false, 1, 0), 50);
    }

    void testPhoneSyncImportTickSizeFollowsTime() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        QCOMPARE(MHS::nextRowsPerTick(300, 400), 150);
        QCOMPARE(MHS::nextRowsPerTick(20, 400), 10);
        QCOMPARE(MHS::nextRowsPerTick(10, 400), 10);
        QCOMPARE(MHS::nextRowsPerTick(40, 10), 80);
        QCOMPARE(MHS::nextRowsPerTick(300, 10), 300);
        QCOMPARE(MHS::nextRowsPerTick(40, 40), 40);
    }

    void testPhoneSyncImportSkipsSavedMessages() {
        using Zalos::Core::Sync::MobileHistorySync;
        const QJsonArray in{QJsonObject{{"msgId", "1"}, {"uidFrom", "a"}}, QJsonObject{{"msgId", "2"}, {"uidFrom", "b"}},
                            QJsonObject{{"msgId", "3"}, {"uidFrom", "c"}}, QJsonObject{{"msgId", "4"}, {"uidFrom", "0"}},
                            QJsonObject{{"msgId", "5"}, {"uidFrom", ""}}};
        int dropped = 0;
        QHash<QString, QString> fixes;
        const QJsonArray out = MobileHistorySync::withoutSavedMessages(
            in, {{"2", "b"}, {"3", "wrong"}, {"4", "x"}, {"5", "y"}, {"9", "z"}}, true, &dropped, &fixes);
        QCOMPARE(out.size(), 1);
        QCOMPARE(out.at(0).toObject().value("msgId").toString(), QStringLiteral("1"));
        QCOMPARE(dropped, 4);
        QCOMPARE(fixes, (QHash<QString, QString>{{"3", "c"}}));
        QCOMPARE(MobileHistorySync::messageIdsOf(in), QStringList({"1", "2", "3", "4", "5"}));
        int droppedV1 = 0;
        QHash<QString, QString> fixesV1;
        const QJsonArray outV1 = MobileHistorySync::withoutSavedMessages(in, {{"3", "wrong"}}, false, &droppedV1, &fixesV1);
        QCOMPARE(outV1.size(), 4);
        QCOMPARE(droppedV1, 1);
        QVERIFY(fixesV1.isEmpty());
        int droppedLocal = 0;
        QHash<QString, QString> fixesLocal;
        const QJsonArray local{QJsonObject{{"msgId", "6003_g-a"}, {"uidFrom", "c"}}};
        QVERIFY(MobileHistorySync::withoutSavedMessages(local, {{"6003_g-a", "wrong"}}, true, &droppedLocal, &fixesLocal)
                    .isEmpty());
        QCOMPARE(droppedLocal, 1);
        QVERIFY(fixesLocal.isEmpty());
    }

    void testPhoneLocalCopyKeepsTheServerMessage() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-sc-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-sc-owner");
        auto msg = [](const QString& id) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", "6003"}, {"uidFrom", "u-sc-a"}, {"idTo", "u-sc-owner"},
                               {"msgType", "webchat"}, {"content", "fixture"}, {"ts", "1700000000000"}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("7003")}, false, false);
        const QString local = Zalos::Core::Sync::MobileHistorySync::phoneLocalId("6003", "u-sc-a", "u-sc-a");
        emit client.historySyncForTesting()->messagesImported(QJsonArray{msg(local)}, false);
        QVERIFY(client.offlineStore()->existingMessageIds({"7003"}).contains("7003"));
        QVERIFY(!client.offlineStore()->existingMessageIds({local}).contains(local));

        QJsonObject other = msg("7005");
        other["cliMsgId"] = "6005";
        other["uidFrom"] = "u-sc-b";
        other["idTo"] = "g-sc";
        emit client.apiClient()->session()->messagesReceived(QJsonArray{other}, true, false);
        QJsonObject mine = other;
        const QString otherLocal = Zalos::Core::Sync::MobileHistorySync::phoneLocalId("6005", "u-sc-a", "g-sc");
        mine["msgId"] = otherLocal;
        mine["uidFrom"] = "u-sc-a";
        emit client.historySyncForTesting()->messagesImported(QJsonArray{mine}, true);
        QVERIFY(client.offlineStore()->existingMessageIds({otherLocal}).contains(otherLocal));

        QJsonObject target = msg("7007");
        target["cliMsgId"] = "6007";
        emit client.apiClient()->session()->messagesReceived(QJsonArray{target}, false, false);
        const QString recallLocal = Zalos::Core::Sync::MobileHistorySync::phoneLocalId("6007", "u-sc-a", "u-sc-a");
        QJsonObject placeholder = msg(recallLocal);
        placeholder["cliMsgId"] = "6007";
        placeholder["content"] = QString();
        const QJsonObject undo{{"msgId", "undo:" + recallLocal}, {"cliMsgId", ""}, {"msgType", "chat.undo"},
                               {"uidFrom", "u-sc-a"}, {"idTo", "u-sc-owner"}, {"ts", "1700000001000"},
                               {"content", QJsonObject{{"globalMsgId", recallLocal}, {"cliMsgId", "6007"}, {"deleteMsg", 1}}}};
        emit client.historySyncForTesting()->messagesImported(QJsonArray{placeholder, undo}, false);
        bool recalled = false;
        for (const auto& row : client.offlineStore()->loadMessages("u-sc-a")) {
            if (row.id == QLatin1String("7007")) recalled = row.isRecalled;
        }
        QVERIFY(recalled);
    }

    void testPhoneLocalIdsAreNotServerMessages() {
        QVERIFY(ZaloClient::isServerMessageId("7001"));
        QVERIFY(!ZaloClient::isServerMessageId(""));
        QVERIFY(!ZaloClient::isServerMessageId("local-1"));
        QVERIFY(!ZaloClient::isServerMessageId("6003_u-pl-a"));
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-pl-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-pl-owner");
        auto own = [](const char* id, const char* cli) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", cli}, {"uidFrom", "0"}, {"idTo", "u-pl-a"},
                               {"msgType", "webchat"}, {"content", "fixture"}, {"ts", "1700000000000"}};
        };
        client.selectConversation("u-pl-a", "Fixture", "");
        emit client.apiClient()->session()->messagesReceived(QJsonArray{own("6003_u-pl-a", "6003"), own("7003", "6004")}, false, false);
        QVERIFY(client.removal()->canRecall("7003"));
        QVERIFY(!client.removal()->canRecall("6003_u-pl-a"));
    }

    void testPhoneBackupImportsPageByPage() {
        using Zalos::Core::Sync::MobileHistorySync;
        QTemporaryDir root;
        const QString work = root.filePath("work");
        QVERIFY(QDir().mkpath(work));
        auto makeDb = [&](const QString& name, const QString& sender, int first, int count) {
            auto db = Db::Database::open(QDir(work).filePath(name), Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            QVERIFY(db.exec(QStringLiteral("CREATE TABLE ChatContent (MsgType INTEGER, TimeStamp INTEGER, MsgStatus INTEGER, "
                                           "CliMsgId TEXT, SenderId TEXT, GlbMsgId TEXT, MsgContent TEXT)")));
            QVERIFY(db.transaction());
            Db::Query q(db);
            q.prepare(QStringLiteral("INSERT INTO ChatContent VALUES (0,?,1,?,?,?,?)"));
            for (int i = 0; i < count; ++i) {
                q.addBindValue(1700000000000LL + i);
                q.addBindValue(QString::number(first + 500000 + i));
                q.addBindValue(sender);
                q.addBindValue(QString::number(first + i));
                q.addBindValue(QStringLiteral("fixture %1").arg(i));
                QVERIFY(q.exec());
                q.finish();
            }
            QVERIFY(db.commit());
        };
        makeDb("1001.db", "1001", 100000, 1203);
        makeDb("group_2002.db", "1003", 200000, 2);
        makeDb("3003.db", "3003", 300000, 0);

        MobileHistorySync sync(nullptr);
        QStringList direct;
        int grouped = 0;
        int lastProgress = 0;
        bool backwards = false;
        connect(&sync, &MobileHistorySync::messagesImported, &sync, [&](const QJsonArray& messages, bool isGroup) {
            if (isGroup) grouped += int(messages.size());
            else for (const QJsonValue& m : messages) direct.append(m.toObject().value("msgId").toString());
        });
        connect(&sync, &MobileHistorySync::stateChanged, &sync, [&](int, const QString&, int progress) {
            backwards = backwards || progress < lastProgress;
            lastProgress = progress;
        });
        sync.importBackupForTesting(work, "1111", "9000", {{"1001", "9001"}, {"1003", "9003"}, {"2002", "9002"}});
        QTRY_COMPARE_WITH_TIMEOUT(sync.state(), int(MobileHistorySync::Done), 10000);
        QCOMPARE(direct.size(), 1203);
        QCOMPARE(QSet<QString>(direct.cbegin(), direct.cend()).size(), 1203);
        QCOMPARE(direct.first(), QStringLiteral("100000"));
        QCOMPARE(direct.last(), QStringLiteral("101202"));
        QCOMPARE(grouped, 2);
        QVERIFY(!backwards);
        QVERIFY(!QDir(work).exists());

        QVERIFY(QDir().mkpath(work));
        makeDb("1001.db", "1001", 100000, 1203);
        direct.clear();
        sync.importBackupForTesting(work, "1111", "9000", {{"1001", "9001"}});
        sync.cancel();
        QCOMPARE(sync.state(), int(MobileHistorySync::Idle));
        QVERIFY(!QDir(work).exists());
        QTest::qWait(100);
        QVERIFY(direct.isEmpty());
    }

    void testPhoneSyncV2IdsToResolve() {
        using Zalos::Core::Sync::MobileHistorySync;
        using Zalos::Core::Sync::V2::ParsedSyncV2Mention;
        using Zalos::Core::Sync::V2::ParsedSyncV2Quote;
        MobileHistorySync::BackupConversation a;
        a.plainId = "enc-a";
        MobileHistorySync::BackupRow r1;
        r1.senderId = "enc-s1";
        ParsedSyncV2Quote q;
        q.ownerId = "enc-q";
        r1.v2Quote = q;
        r1.v2Mentions = {ParsedSyncV2Mention{QStringLiteral("-1"), 0, 1, 1}, ParsedSyncV2Mention{QStringLiteral("enc-m"), 1, 1, 0},
                         ParsedSyncV2Mention{QStringLiteral("enc-me"), 2, 1, 0}};
        MobileHistorySync::BackupRow r2;
        r2.senderId = "0";
        MobileHistorySync::BackupRow r3;
        r3.senderId = "enc-known";
        a.rows = {r1, r2, r3};
        MobileHistorySync::BackupConversation b;
        b.plainId = "enc-bad";
        b.rows = {r2};
        const QHash<QString, QString> known{{"enc-known", "u-known"}};
        const QSet<QString> unresolved{"enc-bad"};
        QStringList ids = MobileHistorySync::v2IdsToResolve({a, b}, known, unresolved, "enc-me");
        ids.sort();
        QCOMPARE(ids, QStringList({"enc-a", "enc-m", "enc-q", "enc-s1"}));
    }

    void testPhoneSyncV2RowsUseDecryptedIds() {
        using Zalos::Core::Sync::MobileHistorySync;
        using Zalos::Core::Sync::V2::ParsedSyncV2Mention;
        using Zalos::Core::Sync::V2::ParsedSyncV2Quote;
        MobileHistorySync::BackupConversation conv;
        conv.plainId = "enc-group";
        conv.isGroup = true;
        auto row = [](const QString& gid, const QString& cli, const QString& sender) {
            MobileHistorySync::BackupRow r;
            r.globalMsgId = gid;
            r.cliMsgId = cli;
            r.msgType = 1;
            r.ts = 1700000400000LL;
            r.senderId = sender;
            r.text = "hi";
            return r;
        };
        MobileHistorySync::BackupRow peer = row("7001", "6001", "enc-peer");
        ParsedSyncV2Quote q;
        q.ownerId = "enc-unknown";
        q.globalMsgId = 7000;
        q.msg = "prev";
        peer.v2Quote = q;
        peer.v2Mentions = {ParsedSyncV2Mention{QStringLiteral("-1"), 0, 1, 1},
                           ParsedSyncV2Mention{QStringLiteral("enc-peer"), 1, 1, 0},
                           ParsedSyncV2Mention{QStringLiteral("enc-unknown"), 2, 1, 0}};
        conv.rows = {peer, row("7002", "6002", "0"), row("0", "6003", "enc-peer"), row("", "6004", "enc-peer"),
                     row("7005", "6005", "enc-unknown"), row("", "", "enc-peer"), row("", "6004", "0")};
        const QHash<QString, QString> ids{{"enc-group", "g-plain"}, {"enc-peer", "u-peer"}};
        int skipped = 0;
        QHash<QString, int> reasons;
        const QJsonArray out = MobileHistorySync::toMessages(conv, ids, "enc-me", "u-me", &skipped, 0, -1, &reasons, true);
        QCOMPARE(out.size(), 5);
        QCOMPARE(out.at(4).toObject().value("msgId").toString(), QStringLiteral("6004_0_g-plain"));
        QCOMPARE(out.at(2).toObject().value("msgId").toString(), QStringLiteral("6003_u-peer_g-plain"));
        QCOMPARE(out.at(2).toObject().value("cliMsgId").toString(), QStringLiteral("6003"));
        QCOMPARE(out.at(3).toObject().value("msgId").toString(), QStringLiteral("6004_u-peer_g-plain"));
        const QJsonObject a = out.at(0).toObject();
        QCOMPARE(a.value("msgId").toString(), QStringLiteral("7001"));
        QCOMPARE(a.value("uidFrom").toString(), QStringLiteral("u-peer"));
        QCOMPARE(a.value("idTo").toString(), QStringLiteral("g-plain"));
        QCOMPARE(a.value("quote").toObject().value("ownerId").toString(), QString());
        const QJsonArray mentions = a.value("mentions").toArray();
        QCOMPARE(mentions.size(), 2);
        QCOMPARE(mentions.at(0).toObject().value("uid").toString(), QStringLiteral("-1"));
        QCOMPARE(mentions.at(1).toObject().value("uid").toString(), QStringLiteral("u-peer"));
        const QJsonObject mine = out.at(1).toObject();
        QCOMPARE(mine.value("msgId").toString(), QStringLiteral("7002"));
        QCOMPARE(mine.value("uidFrom").toString(), QStringLiteral("0"));
        QCOMPARE(skipped, 2);
        QCOMPARE(reasons.value("no_global_id"), 1);
        QCOMPARE(reasons.value("no_sender"), 1);

        conv.plainId = "enc-missing";
        reasons.clear();
        QVERIFY(MobileHistorySync::toMessages(conv, ids, "enc-me", "u-me", nullptr, 0, -1, &reasons, true).isEmpty());
        QCOMPARE(reasons.value("no_thread"), conv.rows.size());
    }

    void testBulkHistoryImportPerformance() {
        ZaloClient client;
        auto* convs = client.conversationModel();
        QSignalSpy resets(convs, &QAbstractItemModel::modelReset);
        QJsonArray batch;
        const qint64 base = 1700000000000LL;
        for (int t = 0; t < 200; ++t) {
            for (int m = 0; m < 100; ++m) {
                const int n = t * 100 + m;
                batch.append(QJsonObject{{"msgId", QString::number(800000 + n)}, {"cliMsgId", QString::number(n)},
                                         {"uidFrom", m % 2 ? "0" : QString("u-bulk-%1").arg(t)},
                                         {"idTo", m % 2 ? QString("u-bulk-%1").arg(t) : "u-me"},
                                         {"msgType", "webchat"}, {"content", QString("fixture %1").arg(n)},
                                         {"ts", QString::number(base + n)}});
            }
        }
        QElapsedTimer timer;
        timer.start();
        emit client.apiClient()->session()->messagesReceived(batch, false, true);
        const qint64 ms = timer.elapsed();
        qInfo("bulk import of %d messages took %lld ms", int(batch.size()), ms);
        QCOMPARE(convs->rowCount(), 200);
        QCOMPARE(resets.count(), 1);
        QCOMPARE(convs->totalUnreadCount(), 0);
        QVERIFY2(ms < 20000, "bulk import is too slow");
    }

    void testMessageSearchDropsStaleAsyncResults() {
        using Zalos::Core::Models::MessageSearchModel;
        std::vector<std::function<void(QVector<MessageSearchModel::Hit>)>> pending;
        MessageSearchModel model(MessageSearchModel::Async{},
                                 [&pending](const QString&, const Zalos::Core::StopFlag&, std::function<void(QVector<MessageSearchModel::Hit>)> done) {
                                     pending.push_back(std::move(done));
                                 },
                                 nullptr, 2);
        const auto hit = [](const QString& id) {
            MessageSearchModel::Hit h;
            h.msgId = id;
            h.convId = QStringLiteral("c-fixture");
            return h;
        };
        model.setQuery(QStringLiteral("abc"));
        QTRY_COMPARE(pending.size(), std::size_t(1));
        model.setQuery(QStringLiteral("abd"));
        pending[0]({hit(QStringLiteral("stale"))});
        QCOMPARE(model.count(), 0);
        QTRY_COMPARE(pending.size(), std::size_t(2));
        pending[1]({hit(QStringLiteral("fresh"))});
        QCOMPARE(model.count(), 1);
        model.setQuery(QStringLiteral("x"));
        QCOMPARE(model.count(), 0);
    }

    void testHistoryImportMemoryFootprint() {
        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-mem-owner");
            owner.clearCache();
            owner.bindOwner("u-mem-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-mem-owner");
        const qint64 before = vmRssKb();
        const qint64 base = 1700000000000LL;
        for (int t = 0; t < 400; ++t) {
            QJsonArray batch;
            for (int m = 0; m < 170; ++m) {
                const int n = t * 170 + m;
                batch.append(QJsonObject{{"msgId", QString::number(900000 + n)}, {"cliMsgId", QString::number(n)},
                                         {"uidFrom", m % 2 ? "0" : QString("u-mem-%1").arg(t)},
                                         {"idTo", m % 2 ? QString("u-mem-%1").arg(t) : "u-me"},
                                         {"msgType", "webchat"},
                                         {"content", QString("fixture message number %1 with some typical length text").arg(n)},
                                         {"ts", QString::number(base + n)}});
            }
            emit client.apiClient()->session()->messagesReceived(batch, false, true);
        }
        const qint64 after = vmRssKb();
        qInfo("RSS before %lld kB, after 68000 history messages %lld kB (+%lld kB)", before, after, after - before);
        QCOMPARE(client.conversationModel()->rowCount(), 400);
        QVERIFY2(after - before < 70000, "history of closed threads must not stay in RAM");
        selectConversationSettled(client, "u-mem-7", "Fixture", "");
        QCOMPARE(client.messageModel()->rowCount(), 170);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                 QString::number(900000 + 7 * 170));
        for (int t = 0; t < 40; ++t) selectConversationSettled(client, QString("u-mem-%1").arg(t), "Fixture", "");
        QCOMPARE(client.messageModel()->threadSize("u-mem-0"), 0);
        selectConversationSettled(client, "u-mem-0", "Fixture", "");
        QCOMPARE(client.messageModel()->rowCount(), 170);
        QJsonArray big;
        for (int m = 0; m < 500; ++m) {
            big.append(QJsonObject{{"msgId", QString::number(5000000 + m)}, {"cliMsgId", QString::number(800000 + m)},
                                   {"uidFrom", "u-mem-big"}, {"idTo", "u-me"}, {"msgType", "webchat"},
                                   {"content", QString("fixture long thread message %1").arg(m)},
                                   {"ts", QString::number(base + 1000000 + m)}});
        }
        emit client.apiClient()->session()->messagesReceived(big, false, true);
#ifdef __GLIBC__
        const size_t heapBefore = mallinfo2().uordblks;
#endif
        selectConversationSettled(client, "u-mem-big", "Fixture", "");
        QCOMPARE(client.messageModel()->rowCount(), 200);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                 QString::number(5000000 + 300));
        QSignalSpy hitsSpy(&client, &ZaloClient::conversationHitsReady);
        client.requestConversationHits("fixture long thread message 12");
        QTRY_COMPARE(hitsSpy.count(), 1);
        QStringList found;
        for (const QVariant& v : hitsSpy.takeFirst().at(0).toList()) found << v.toMap().value("msgId").toString();
        QVERIFY(found.contains(QString::number(5000000 + 12)));
        QCOMPARE(found.first(), QString::number(5000000 + 12));
        QSignalSpy revealOutcomes(&client, &ZaloClient::revealFinished);
        client.requestReveal(QString::number(5000000 + 12));
        QTRY_COMPARE(revealOutcomes.count(), 1);
        QCOMPARE(revealOutcomes.takeFirst().at(1).toInt(), 0);
        QCOMPARE(client.messageModel()->rowCount(), 500);
        client.requestReveal("does-not-exist");
        QTRY_COMPARE(revealOutcomes.count(), 1);
        QCOMPARE(revealOutcomes.takeFirst().at(1).toInt(), 1);
        for (const bool indexed : {true, false}) {
            const auto search = [&client, indexed](const std::atomic<bool>& stop) {
                return Zalos::Core::Offline::ZaloOfflineStore::searchMessagesAt(client.offlineStore()->databasePath(), QStringLiteral("fixture long thread message 12"),
                                                          QString(), 80, indexed, &stop).size();
            };
            QVERIFY(search(std::atomic<bool>(false)) > 0);
            QCOMPARE(search(std::atomic<bool>(true)), 0);
        }
        client.messageSearch()->setQuery("fixture long thread message 12");
        client.messageSearch()->runNow();
        QVERIFY(client.messageSearch()->count() >= 1);
        const QModelIndex first = client.messageSearch()->index(0);
        QCOMPARE(client.messageSearch()->data(first, Zalos::Core::Models::MessageSearchModel::ConvIdRole).toString(),
                 QString("u-mem-big"));
        client.messageSearch()->setQuery("x");
        QCOMPARE(client.messageSearch()->count(), 0);
        QSignalSpy revealSpy(&client, &ZaloClient::revealRequested);
        client.openMessageFromSearch("u-mem-big", QString::number(5000000 + 12));
        QTRY_COMPARE(revealSpy.count(), 1);
        for (int t = 1; t < 16; ++t) selectConversationSettled(client, QString("u-mem-%1").arg(t), "Fixture", "");
        QCOMPARE(client.messageModel()->threadSize("u-mem-big"), 0);
        revealSpy.clear();
        client.openMessageFromSearch("u-mem-big", QString::number(5000000 + 12));
        QTRY_COMPARE(revealSpy.count(), 1);
        selectConversationSettled(client, "u-mem-1", "Fixture", "");
        for (int t = 2; t < 16; ++t) selectConversationSettled(client, QString("u-mem-%1").arg(t), "Fixture", "");
        selectConversationSettled(client, "u-mem-big", "Fixture", "");
        QCOMPARE(client.messageModel()->rowCount(), 200);
        client.loadOlderMessages();
        QVERIFY(client.isLoadingHistory());
        emit client.currentConversationChanged();
        QVERIFY(client.isLoadingHistory());
        QSignalSpy modeSpy(client.settings(), &AppPreferences::chatBackgroundModeChanged);
        QSignalSpy opacitySpy(client.settings(), &AppPreferences::chatBackgroundOpacityChanged);
        client.settings()->setChatBackgroundOpacity(0.35);
        client.settings()->setChatBackgroundOpacity(0.45);
        QCOMPARE(modeSpy.count(), 0);
        QCOMPARE(opacitySpy.count(), 2);
        QTRY_COMPARE_WITH_TIMEOUT(QSettings().value(QStringLiteral("settings/chatBackgroundOpacity")).toReal(), 0.45, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        QCOMPARE(client.messageModel()->rowCount(), 400);
        client.loadOlderMessages();
        QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        QCOMPARE(client.messageModel()->rowCount(), 500);
        client.loadOlderMessages();
        QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
#ifdef __GLIBC__
        qInfo("heap for 500 resident cached messages: %zu kB (%zu B each)", (mallinfo2().uordblks - heapBefore) / 1024,
              (mallinfo2().uordblks - heapBefore) / 500);
#endif
        QCOMPARE(client.messageModel()->rowCount(), 500);
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                 QString::number(5000000));
        client.setReplyTarget(QString::number(5000000));
        QCOMPARE(client.replyTarget().value("id").toString(), QString::number(5000000));
        client.clearReplyTarget();
        ZaloOfflineStore cleanup;
        cleanup.clearCache();
    }

    void testSessionHeadersAndZaloappDownloadCookies() {
        ZaloClient client;
        auto* session = client.apiClient()->session();

        QNetworkRequest getReq(QUrl("https://wpa.chat.zalo.me/api/message/pull_mobile_msg"));
        session->applyHeadersForTesting(getReq, false);
        QVERIFY(!getReq.hasRawHeader("Content-Type"));
        QCOMPARE(getReq.rawHeader("Origin"), QByteArray("https://chat.zalo.me"));
        QCOMPARE(getReq.rawHeader("Referer"), QByteArray("https://chat.zalo.me/"));

        QNetworkRequest postReq(QUrl("https://wpa.chat.zalo.me/api/message/sms"));
        session->applyHeadersForTesting(postReq, true);
        QCOMPARE(getReq.header(QNetworkRequest::ContentTypeHeader).toString(), QString());
        QCOMPARE(postReq.header(QNetworkRequest::ContentTypeHeader).toString(), QStringLiteral("application/x-www-form-urlencoded"));

        session->setLoginInfoForTesting(QJsonObject{{"uid", "123456789"}, {"zpw_sek", "fixture_sek"}});
        QNetworkReply* replyZaloapp = session->getWithCookies(QUrl("https://trans-bin.zaloapp.com/download/test_batch"));
        QVERIFY(replyZaloapp != nullptr);
        const QByteArray cookieHeader = replyZaloapp->request().rawHeader("Cookie");
        QVERIFY2(cookieHeader.contains("zpw_uin=123456789"), cookieHeader.constData());
        QVERIFY2(cookieHeader.contains("zpw_sek=fixture_sek"), cookieHeader.constData());
        QCOMPARE(replyZaloapp->request().rawHeader("Referer"), QByteArray("https://chat.zalo.me/"));
        QCOMPARE(replyZaloapp->request().transferTimeout(), 150000);
        replyZaloapp->abort();
        replyZaloapp->deleteLater();

        QNetworkReply* replyExternal = session->getWithCookies(QUrl("https://s3.amazonaws.com/backup/test.zdb"));
        QVERIFY(replyExternal != nullptr);
        QVERIFY(!replyExternal->request().hasRawHeader("Cookie"));
        replyExternal->abort();
        replyExternal->deleteLater();

        QVERIFY(ZaloSession::sendsSessionCookies(QUrl("https://trans-bin.zaloapp.com/x")));
        QVERIFY(!ZaloSession::sendsSessionCookies(QUrl("http://trans-bin.zaloapp.com/x")));
        QVERIFY(!ZaloSession::sendsSessionCookies(QUrl("https://zalo.me.invalid/x")));
        QVERIFY(!ZaloSession::sendsSessionCookies(QUrl("https://evilzalo.me/x")));
        QVERIFY(ZaloSession::sendsSessionCookies(QUrl("https://chat.zalo.me/x")));
        QVERIFY(!ZaloSession::sendsSessionCookies(QUrl("https://f21-zpc.zdn.vn/x")));
        QVERIFY(!ZaloSession::sendsSessionCookies(QUrl("https://s1.dlmd.me/x")));
        for (const char* url : {"http://f1.dlfl.vn/fixture.bin", "http://f1.dlfl.me/fixture.bin", "http://f1.dlfl.info/fixture.bin",
                                "http://f1.flchat.vn/fixture.bin", "http://f1.pchat.vn/fixture.bin", "http://f1.mdchat.me/fixture.bin"}) {
            QVERIFY(!ZaloSession::sendsSessionCookies(QUrl(QString::fromLatin1(url))));
            QNetworkReply* replyFile = session->getWithCookies(QUrl(QString::fromLatin1(url)));
            QVERIFY(replyFile != nullptr);
            QCOMPARE(replyFile->request().url().scheme(), QStringLiteral("https"));
            QVERIFY(!ZaloSession::sendsSessionCookies(replyFile->request().url()));
            QVERIFY(!replyFile->request().hasRawHeader("Cookie"));
            replyFile->abort();
            replyFile->deleteLater();
        }
        QNetworkReply* replyCdn = session->getWithCookies(QUrl("http://f21-zpc.zdn.vn/fixture.jpg"));
        QVERIFY(replyCdn != nullptr);
        QCOMPARE(replyCdn->request().url().scheme(), QStringLiteral("https"));
        QVERIFY(!replyCdn->request().hasRawHeader("Cookie"));
        replyCdn->abort();
        replyCdn->deleteLater();
        QNetworkReply* replyPlain = session->getWithCookies(QUrl("http://trans-bin.zaloapp.com/download/test_batch"));
        QVERIFY(replyPlain != nullptr);
        QCOMPARE(replyPlain->request().url().scheme(), QStringLiteral("https"));
        QVERIFY(replyPlain->request().rawHeader("Cookie").contains("zpw_sek=fixture_sek"));
        replyPlain->abort();
        replyPlain->deleteLater();

        auto makeCookie = [](const QByteArray& name, const QByteArray& value, const QString& domain) {
            QNetworkCookie c(name, value);
            c.setDomain(domain);
            c.setPath(QStringLiteral("/"));
            return c;
        };
        client.apiClient()->cookieJar()->replaceCookies({
            makeCookie("zpw_sek", "", QStringLiteral(".zalo.me")),
            makeCookie("zpw_uin", "", QStringLiteral(".zalo.me")),
            makeCookie("fixture_chat", "chat_value", QStringLiteral(".zalo.me")),
            makeCookie("fixture_cdn", "cdn_value", QStringLiteral(".zaloapp.com")),
        });
        QNetworkReply* replyJar = session->getWithCookies(QUrl("https://trans-bin.zaloapp.com/download/test_batch"));
        QVERIFY(replyJar != nullptr);
        QCOMPARE(replyJar->request().attribute(QNetworkRequest::CookieLoadControlAttribute).toInt(),
                 int(QNetworkRequest::Manual));
        const QByteArray jarHeader = replyJar->request().rawHeader("Cookie");
        QVERIFY2(jarHeader.contains("zpw_sek=fixture_sek"), jarHeader.constData());
        QVERIFY2(jarHeader.contains("zpw_uin=123456789"), jarHeader.constData());
        QVERIFY2(jarHeader.contains("fixture_chat=chat_value"), jarHeader.constData());
        QVERIFY2(!jarHeader.contains("zpw_sek=;") && !jarHeader.endsWith("zpw_sek="), jarHeader.constData());
        QVERIFY2(!jarHeader.contains("fixture_cdn"), jarHeader.constData());
        replyJar->abort();
        replyJar->deleteLater();
        client.apiClient()->cookieJar()->replaceCookies({});
    }

    void testUniqueDownloadFilePath() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), "CV.pdf"), dir.filePath("CV.pdf"));
        QFile a(dir.filePath("CV.pdf"));
        QVERIFY(a.open(QIODevice::WriteOnly));
        a.close();
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), "CV.pdf"), dir.filePath("CV (1).pdf"));
        QFile b(dir.filePath("CV (1).pdf"));
        QVERIFY(b.open(QIODevice::WriteOnly));
        b.close();
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), "CV.pdf"), dir.filePath("CV (2).pdf"));
        QFile c(dir.filePath("README"));
        QVERIFY(c.open(QIODevice::WriteOnly));
        c.close();
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), "README"), dir.filePath("README (1)"));
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), ""), dir.filePath("file"));
    }

    void testPersonalQrLinkIsDetected() {
        using Zalos::Core::Network::DeepLink;
        const DeepLink link = DeepLink::parse(QStringLiteral("http://zaloapp.com/qr/p/mhdr4bfakk09"));
        QVERIFY(link.isValid());
        QCOMPARE(int(link.kind), int(DeepLink::Kind::QrProfile));
        QCOMPARE(link.value, QStringLiteral("http://zaloapp.com/qr/p/mhdr4bfakk09"));
        QVERIFY(!DeepLink::parse(QStringLiteral("http://zaloapp.com/qr/p/")).isValid());
    }

    void testDownloadFileNameSanitizing() {
        using Zalos::Core::FileNamePolicy::localAttachmentType;
        QCOMPARE(localAttachmentType(QStringLiteral("png")), QStringLiteral("image"));
        QCOMPARE(localAttachmentType(QStringLiteral("gif")), QStringLiteral("image"));
        QCOMPARE(localAttachmentType(QStringLiteral("mp4")), QStringLiteral("file"));
        QCOMPARE(localAttachmentType(QStringLiteral("pdf")), QStringLiteral("file"));
        using Zalos::Core::FileNamePolicy::sanitize;
        QCOMPARE(sanitize(QStringLiteral("exe\u202Efdp.exe")), QStringLiteral("exefdp.exe"));
        QCOMPARE(sanitize(QStringLiteral("invoice\u2066\u2069.pdf")), QStringLiteral("invoice.pdf"));
        QCOMPARE(sanitize(QStringLiteral("a\u200B\u200C\u200D\u200E\u200Fb.txt")), QStringLiteral("ab.txt"));
        QCOMPARE(sanitize(QStringLiteral("\uFEFFdoc.txt")), QStringLiteral("doc.txt"));
        QCOMPARE(sanitize(QStringLiteral("bad\x01name\x7F.txt")), QStringLiteral("badname.txt"));
        QCOMPARE(sanitize(QStringLiteral("report.pdf. ")), QStringLiteral("report.pdf"));
        QCOMPARE(sanitize(QStringLiteral("notes...")), QStringLiteral("notes"));
        QCOMPARE(sanitize(QStringLiteral("   ")), QString());
        QCOMPARE(sanitize(QStringLiteral("CON")), QStringLiteral("_CON"));
        QCOMPARE(sanitize(QStringLiteral("con.txt")), QStringLiteral("_con.txt"));
        QCOMPARE(sanitize(QStringLiteral("NUL.tar.gz")), QStringLiteral("_NUL.tar.gz"));
        QCOMPARE(sanitize(QStringLiteral("lpt9")), QStringLiteral("_lpt9"));
        QCOMPARE(sanitize(QStringLiteral("COM1 .txt")), QStringLiteral("_COM1 .txt"));
        QCOMPARE(sanitize(QStringLiteral("COM10.txt")), QStringLiteral("COM10.txt"));
        QCOMPARE(sanitize(QStringLiteral("LPT0")), QStringLiteral("LPT0"));
        QCOMPARE(sanitize(QStringLiteral("CONSOLE.txt")), QStringLiteral("CONSOLE.txt"));
        QCOMPARE(sanitize(QStringLiteral("a:b?c.txt")), QStringLiteral("a_b_c.txt"));
        QCOMPARE(sanitize(QStringLiteral("\u1EA2nh \U0001F600.jpg")), QStringLiteral("\u1EA2nh \U0001F600.jpg"));
        QCOMPARE(sanitize(QStringLiteral(".env")), QStringLiteral(".env"));

        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), "CON"), dir.filePath("_CON"));
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), QStringLiteral("\u202E")), dir.filePath("file"));
        QCOMPARE(Zalos::Core::Fs::FileUtils::uniqueFilePath(dir.path(), QStringLiteral("exe\u202Efdp.exe")), dir.filePath("exefdp.exe"));
    }

    void testMobileSyncDownloadRetryPolicy() {
        using Zalos::Core::Sync::MobileHistorySync;
        const QDateTime now = QDateTime::fromString(QStringLiteral("2026-01-01T00:00:00Z"), Qt::ISODate);
        const int none = int(QNetworkReply::NoError);

        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(404, none, 1, {}, now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(400, none, 2, {}, now), 2000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(502, none, 3, {}, now), 4000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(500, none, 4, {}, now), 8000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(500, none, 5, {}, now), -1);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(403, none, 1, {}, now), -1);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(401, none, 1, {}, now), -1);

        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::RemoteHostClosedError), 1, {}, now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::TimeoutError), 1, {}, now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::HostNotFoundError), 1, {}, now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::OperationCanceledError), 1, {}, now), -1);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::SslHandshakeFailedError), 1, {}, now), -1);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(0, int(QNetworkReply::InsecureRedirectError), 1, {}, now), -1);

        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 1, "5", now), 5000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(503, none, 1, " 12 ", now), 12000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 3, "0", now), 4000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 1, "86400", now), 30000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 1, "Thu, 01 Jan 2026 00:00:07 GMT", now), 7000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 1, "Wed, 31 Dec 2025 23:00:00 GMT", now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(429, none, 1, "garbage", now), 1000);
        QCOMPARE(MobileHistorySync::downloadRetryDelayMs(500, none, 1, "20", now), 1000);
    }

    void testCrossDeviceSyncControls() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting("u-me");
        auto* session = client.apiClient()->session();
        auto* convs = client.conversationModel();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "8001"}, {"uidFrom", "u-sync"}, {"idTo", "u-me"},
            {"msgType", "webchat"}, {"content", "a"}, {"ts", ts}}}, false, true);
        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "8002"}, {"uidFrom", "u-sync"}, {"idTo", "g-sync"},
            {"msgType", "webchat"}, {"content", "b"}, {"ts", ts}}}, true, true);
        QVERIFY(convs->contains("u-sync") && convs->contains("g-sync"));

        client.applyAliasesForTesting({{"u-sync", QString::fromUtf8("Anh Tư")}});
        QCOMPARE(convs->conversation("u-sync").name, QString::fromUtf8("Anh Tư"));

        emit session->controlReceived("group", "update", QJsonObject{{"groupId", "g-sync"}, {"groupName", "Fixture Team"},
                                                                     {"sourceId", "u-sync"}}, false);
        QCOMPARE(convs->conversation("g-sync").name, QString("Fixture Team"));
        client.selectConversation("g-sync", "Fixture Team", "");
        bool notice = false;
        for (int r = 0; r < client.messageModel()->rowCount(); ++r) {
            const QModelIndex i = client.messageModel()->index(r);
            notice |= client.messageModel()->data(i, MessageModel::MessageTypeRole).toString() == "system";
        }
        QVERIFY(notice);

        QSignalSpy switched(&client, &ZaloClient::currentConversationChanged);
        QSignalSpy details(&client, &ZaloClient::currentConversationDetailsChanged);
        QSignalSpy flags(&client, &ZaloClient::currentConversationFlagsChanged);
        emit session->controlReceived("mute", "set", QJsonObject{{"toId", "g-sync"}, {"duration", -1}, {"muteType", 1}}, false);
        QVERIFY(client.currentConversationMuted());
        QCOMPARE(flags.count(), 1);
        emit session->controlReceived("group", "update", QJsonObject{{"groupId", "g-sync"}, {"groupName", "Fixture Renamed"},
                                                                     {"sourceId", "u-sync"}}, false);
        QCOMPARE(client.currentConversationName(), QString("Fixture Renamed"));
        QVERIFY(details.count() >= 1);
        QCOMPARE(flags.count(), 1);
        QCOMPARE(switched.count(), 0);

        emit session->controlReceived("mute", "set", QJsonObject{{"toId", "u-sync"}, {"duration", -1}, {"muteType", 1}}, false);
        QVERIFY(convs->conversation("u-sync").isMuted);
        emit session->controlReceived("mute", "unset", QJsonObject{{"toId", "u-sync"}}, false);
        QVERIFY(!convs->conversation("u-sync").isMuted);
        emit session->controlReceived("pinned_convers", "update", QJsonObject{{"action", 1}, {"pinIds", QJsonArray{"u" + QString("u-sync")}}}, false);
        QVERIFY(convs->conversation("u-sync").isPinned);
        emit session->controlReceived("mark_unread", "add", QJsonObject{{"convsUser", QJsonArray{QJsonObject{{"id", "u-sync"}}}}}, false);
        QVERIFY(client.readState()->isMarkedUnread("u-sync"));
        QCOMPARE(convs->conversation("u-sync").unreadCount, 1);
        emit session->controlReceived("mark_unread", "remove", QJsonObject{{"convsUser", QJsonArray{"u-sync"}}}, false);
        QVERIFY(!client.readState()->isMarkedUnread("u-sync"));
        QCOMPARE(convs->conversation("u-sync").unreadCount, 0);

        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "8003"}, {"uidFrom", "u-me"}, {"idTo", "u-sync"},
            {"msgType", "chat.delete"}, {"ts", ts},
            {"content", QJsonArray{QJsonObject{{"uidFrom", "u-me"}, {"uidTo", "u-sync"}, {"globalDelMsgId", "8001"}, {"type", 2}}}}}},
            false, false);
        QTRY_VERIFY(!convs->contains("u-sync"));

    }

    void testRemoteDeleteKeepsNewerStoredMessages() {
        const QString me = QStringLiteral("u-rd-me");
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner(me);
        }
        ZaloClient client;
        client.openOfflineCacheForTesting(me);
        client.setMyUidForTesting(me);
        auto* session = client.apiClient()->session();
        auto* convs = client.conversationModel();
        auto* store = client.offlineStore();
        const qint64 base = QDateTime::currentMSecsSinceEpoch() - 100000;
        const auto msg = [&](const QString& peer, int id) {
            return QJsonObject{{"msgId", QString::number(id)}, {"cliMsgId", QString::number(id)}, {"uidFrom", peer}, {"idTo", me},
                               {"msgType", "webchat"}, {"content", "fixture remote"}, {"ts", QString::number(base + id)}};
        };
        const auto wipe = [&](const QString& peer, int upTo) {
            return QJsonObject{{"msgId", QString::number(90000 + upTo)}, {"uidFrom", me}, {"idTo", peer}, {"msgType", "chat.delete"},
                               {"ts", QString::number(base + 50000)},
                               {"content", QJsonArray{QJsonObject{{"uidFrom", me}, {"uidTo", peer},
                                                                  {"globalDelMsgId", QString::number(upTo)}, {"type", 2}}}}};
        };
        const auto stored = [store](const QString& peer) {
            QStringList ids;
            for (const MessageItem& m : store->loadMessages(peer)) ids << m.id;
            return ids;
        };
        emit session->messagesReceived(QJsonArray{msg("u-rd-part", 8101), msg("u-rd-part", 8102), msg("u-rd-part", 8103),
                                                  msg("u-rd-all", 8111), msg("u-rd-all", 8112), msg("u-rd-late", 8121)}, false, true);
        QCOMPARE(client.messageModel()->threadSize("u-rd-part"), 0);
        QCOMPARE(stored("u-rd-part").size(), 3);

        emit session->messagesReceived(QJsonArray{wipe("u-rd-part", 8102), wipe("u-rd-all", 8119), wipe("u-rd-late", 8121)}, false, false);
        emit session->messagesReceived(QJsonArray{msg("u-rd-late", 8122)}, false, true);
        QTRY_VERIFY_WITH_TIMEOUT(!convs->contains("u-rd-all"), 5000);
        QVERIFY(QThreadPool::globalInstance()->waitForDone(30000));
        QCoreApplication::processEvents();
        QVERIFY(stored("u-rd-all").isEmpty());
        QCOMPARE(stored("u-rd-part"), QStringList{"8103"});
        QVERIFY(convs->contains("u-rd-part"));
        QCOMPARE(stored("u-rd-late"), QStringList{"8122"});
        QVERIFY(convs->contains("u-rd-late"));
        store->clearCache();
    }

    void testClosedPictureGroupsKeepNoMemberList() {
        const QString me = QStringLiteral("u-cg-me");
        QJsonObject infos;
        for (const QString& id : {QStringLiteral("g-cg-open"), QStringLiteral("g-cg-closed"), QStringLiteral("g-cg-plain")}) {
            infos.insert(id, QJsonObject{{"name", "Fixture " + id}, {"totalMember", 3}, {"creatorId", "u-cg-owner"},
                                         {"avt", id == QLatin1String("g-cg-plain") ? "" : "https://example.invalid/g.jpg"},
                                         {"memVerList", QJsonArray{"u-cg-owner_0", me + "_0", "u-cg-peer_0"}}});
        }
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/getmg-v2")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"gridInfoMap", infos}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setMyUidForTesting(me);
        client.selectConversation("g-cg-open", "Fixture Open", "https://example.invalid/g.jpg");
        client.applyGroupInfoForTesting(infos);
        QCOMPARE(client.groupMembers("g-cg-open").size(), 3);
        QCOMPARE(client.groupMembers("g-cg-plain").size(), 3);
        QVERIFY(client.groupMembers("g-cg-closed").isEmpty());
        QCOMPARE(client.myGroupRole("g-cg-closed"), QString("member"));

        client.trimIdleCaches();
        QCOMPARE(client.groupMembers("g-cg-open").size(), 3);
        QCOMPARE(client.groupMembers("g-cg-plain").size(), 3);

        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        client.selectConversation("g-cg-closed", "Fixture Closed", "https://example.invalid/g.jpg");
        QTRY_COMPARE_WITH_TIMEOUT(client.groupMembers("g-cg-closed").size(), 3, 5000);
        QCOMPARE(api.count("/api/group/getmg-v2"), 1);
    }

    void testGroupPhotoChangeWithoutAddressIsLookedUp() {
        const QString me = QStringLiteral("u-gp-me");
        const QString group = QStringLiteral("g-gp");
        const QString fresh = QStringLiteral("https://example.invalid/new.jpg");
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/group/getmg-v2"))) return TestSupport::jsonEnvelope(1);
            return TestSupport::jsonEnvelope(0, QJsonObject{{"gridInfoMap", QJsonObject{{group, QJsonObject{
                {"name", "Fixture Photo"}, {"totalMember", 2}, {"avt", fresh}}}}}});
        });
        ZaloClient client;
        client.setMyUidForTesting(me);
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        ConversationItem item;
        item.id = group;
        item.name = QStringLiteral("Fixture Photo");
        item.isGroup = true;
        item.avatarUrl = QStringLiteral("https://example.invalid/old.jpg");
        client.conversationModel()->upsertConversation(item);
        client.setGroupForTesting(group, item.name, item.avatarUrl);

        client.handleGroupControlForTesting("update_avatar", QJsonObject{{"groupId", group}, {"avt", "https://example.invalid/sent.jpg"}});
        QCOMPARE(client.conversationModel()->conversation(group).avatarUrl, QStringLiteral("https://example.invalid/sent.jpg"));
        QCOMPARE(api.count("/api/group/getmg-v2"), 0);

        client.handleGroupControlForTesting("update_avatar", QJsonObject{{"groupId", group}});
        QTRY_COMPARE(client.conversationModel()->conversation(group).avatarUrl, fresh);
        QCOMPARE(api.count("/api/group/getmg-v2"), 1);
    }

    void testReceiptsAreFetchedOnceAClosedGroupGetsItsMembersBack() {
        using Zalos::Core::Models::MessageItem;
        const QString me = QStringLiteral("u-rc-me");
        const QString group = QStringLiteral("g-rc");
        const QJsonObject infos{{group, QJsonObject{{"name", "Fixture Receipts"}, {"totalMember", 2}, {"creatorId", me},
                                                    {"avt", "https://example.invalid/g.jpg"},
                                                    {"memVerList", QJsonArray{me + "_0", "u-rc-peer_0"}}}}};
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/getmg-v2")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"gridInfoMap", infos}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setMyUidForTesting(me);
        client.selectConversation(group, "Fixture Receipts", "https://example.invalid/g.jpg");
        MessageItem own;
        own.id = QStringLiteral("8801");
        own.senderId = me;
        own.isMine = true;
        own.setMessageType(MessageType::Text);
        own.text = QStringLiteral("fixture own text");
        own.ts = 1790000000000LL;
        client.messageModel()->mergeMessages(group, {own});
        client.selectConversation("u-rc-other", "Fixture Other", QString());
        client.applyGroupInfoForTesting(infos);
        client.setLoggedInForTesting(true);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        client.resyncAfterReconnectForTesting();
        QTRY_VERIFY_WITH_TIMEOUT(api.count("/api/group/getStatusMsg") >= 1, 5000);
    }

    void testTrimmedRostersKeepRightsAndAreNotRefetched() {
        const QString me = QStringLiteral("u-rt-me");
        QJsonObject versions;
        QJsonObject infos;
        for (const QString& id : {QStringLiteral("g-rt-run"), QStringLiteral("g-rt-plain")}) {
            versions.insert(id, QStringLiteral("1"));
            infos.insert(id, QJsonObject{{"name", "Fixture " + id}, {"totalMember", 3}, {"creatorId", "u-rt-owner"},
                                         {"avt", "https://example.invalid/g.jpg"},
                                         {"adminIds", id == QLatin1String("g-rt-run") ? QJsonArray{me} : QJsonArray{}},
                                         {"memVerList", QJsonArray{"u-rt-owner_0", me + "_0", "u-rt-peer_0"}},
                                         {"setting", QJsonObject{{"lockSendMsg", 1}}}});
        }
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("/api/group/getlg/v4")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"gridVerMap", versions}});
            if (r.target.contains(QStringLiteral("/api/group/getmg-v2")))
                return TestSupport::jsonEnvelope(0, QJsonObject{{"gridInfoMap", infos}});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setAppLanguage("vi");
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(me);
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(me));
        emit client.friendRequests()->groupJoined();
        QTRY_COMPARE_WITH_TIMEOUT(client.myGroupRole("g-rt-run"), QString("admin"), 5000);
        QCOMPARE(api.count("/api/group/getmg-v2"), 1);

        client.trimMemoryForBackground();
        QCOMPARE(client.myGroupRole("g-rt-run"), QString("admin"));
        QCOMPARE(client.myGroupRole("g-rt-plain"), QString("member"));
        QVERIFY(client.composerLockReasonFor("g-rt-run").isEmpty());
        QVERIFY(!client.composerLockReasonFor("g-rt-plain").isEmpty());
        client.setDraft("g-rt-run", "fixture kept draft");
        QCOMPARE(client.draftFor("g-rt-run"), QString("fixture kept draft"));
        client.setDraft("g-rt-run", QString());
        const auto invites = client.groupsForInvite("u-rt-peer");
        QCOMPARE(invites.size(), 2);
        for (const auto& row : invites) QVERIFY(row.isMember);
        QVERIFY(!client.groupsForInvite("u-rt-stranger").first().isMember);

        const int listed = api.count("/api/group/getlg/v4");
        emit client.friendRequests()->groupJoined();
        QTRY_COMPARE_WITH_TIMEOUT(api.count("/api/group/getlg/v4"), listed + 1, 5000);
        QTest::qWait(200);
        QCOMPARE(api.count("/api/group/getmg-v2"), 1);

        QVERIFY(client.groupMembers("g-rt-run").isEmpty());
        QVERIFY(client.groupMembers("g-rt-run").isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(client.groupMembers("g-rt-run").size(), 3, 5000);
        QCOMPARE(api.count("/api/group/getmg-v2"), 2);
    }

    void testUnknownRosterNeverLocksTheComposer() {
        ZaloClient client;
        client.setMyUidForTesting("u-ur-me");
        client.setGroupForTesting("g-ur", "Fixture Unknown", {});
        client.groupAdmin()->rememberSettings("g-ur", QJsonObject{{"lockSendMsg", 1}});
        client.selectConversation("g-ur", "Fixture Unknown", {});
        QVERIFY(client.composerLockReason().isEmpty());
        client.setDraft("g-ur", "fixture early draft");
        QCOMPARE(client.draftFor("g-ur"), QString("fixture early draft"));
        QSignalSpy composer(&client, &ZaloClient::composerStateChanged);
        client.applyGroupInfoForTesting(QJsonObject{{"g-ur", QJsonObject{{"name", "Fixture Unknown"}, {"totalMember", 3},
            {"creatorId", "u-ur-owner"}, {"setting", QJsonObject{{"lockSendMsg", 1}}}}}});
        QVERIFY(composer.count() >= 1);
        QVERIFY(!client.composerLockReason().isEmpty());
        QVERIFY(client.draftFor("g-ur").isEmpty());
    }

    void testLateHistoryReplyLeavesTheOpenChatLoading() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            return r.target.contains(QStringLiteral("/api/cm/getrecentv2")) ? QByteArray() : TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.setMyUidForTesting("u-lh-me");
        client.setGroupForTesting("g-lh-a", "Fixture A", {});
        client.setGroupForTesting("g-lh-b", "Fixture B", {});
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-lh-me")));
        client.setLoggedInForTesting(true);
        client.selectConversation("g-lh-a", "Fixture A", {});
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);
        client.selectConversation("g-lh-b", "Fixture B", {});
        QVERIFY(client.isLoadingHistory());
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTRY_VERIFY_WITH_TIMEOUT(!client.historyRequestedForTesting("g-lh-a"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(api.held(), 1, 5000);
        QVERIFY(client.isLoadingHistory());
        api.answerHeld(TestSupport::jsonEnvelope(1));
        QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 5000);
    }

    void testPhoneImportRefreshesOpenConversation() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-pi-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-pi-owner");
        const qint64 base = 1700000000000LL;
        auto msg = [base](const char* id, int offset) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-pi-a"}, {"idTo", "u-pi-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(id)},
                               {"ts", QString::number(base + offset)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("8801", 10)}, false, false);
        selectConversationSettled(client, "u-pi-a", "Fixture", "");
        QVERIFY(!client.messageModel()->message("u-pi-a", "8801").id.isEmpty());

        emit client.historySyncForTesting()->messagesImported(QJsonArray{msg("8800", 0)}, false);
        QVERIFY(client.offlineStore()->existingMessageIds({"8800"}).contains("8800"));
        emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Done, "ok", 100);
        QTRY_VERIFY(!client.messageModel()->message("u-pi-a", "8800").id.isEmpty());
        QVERIFY(!client.messageModel()->message("u-pi-a", "8801").id.isEmpty());
    }

    void testPhoneImportFillsAGapInTheOpenConversation() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-gap-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-gap-owner");
        const qint64 base = 1700000000000LL;
        auto msg = [base](int id, int offset) {
            const QString mid = QString::number(id);
            return QJsonObject{{"msgId", mid}, {"cliMsgId", mid}, {"uidFrom", "u-gap-a"}, {"idTo", "u-gap-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(mid)},
                               {"ts", QString::number(base + offset)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg(9000, 1000), msg(9001, 2000)}, false,
                                                             false);
        selectConversationSettled(client, "u-gap-a", "Fixture", "");
        QCOMPARE(client.messageModel()->threadSize("u-gap-a"), 2);

        QJsonArray imported;
        for (int i = 0; i < 300; ++i) imported.append(msg(9100 + i, 1100 + i));
        emit client.historySyncForTesting()->messagesImported(imported, false);
        emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Done, "ok", 100);
        for (int i = 0; i < 5; ++i) {
            client.loadOlderMessages();
            QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        }
        QCOMPARE(client.messageModel()->threadSize("u-gap-a"), 302);
    }

    void testPhoneImportKeepsUnsavedResidentMessages() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-ku-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-ku-owner");
        const qint64 base = 1700000000000LL;
        auto msg = [base](const char* id, int offset) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-ku-a"}, {"idTo", "u-ku-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(id)},
                               {"ts", QString::number(base + offset)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("8701", 10)}, false, false);
        selectConversationSettled(client, "u-ku-a", "Fixture", "");
        Zalos::Core::Models::MessageItem unsaved;
        unsaved.id = "8702";
        unsaved.text = "sent, not echoed yet";
        unsaved.isMine = true;
        unsaved.setMessageType(Zalos::Core::Models::MessageType::Text);
        unsaved.ts = base + 20;
        client.messageModel()->mergeMessages("u-ku-a", {unsaved});
        emit client.historySyncForTesting()->messagesImported(QJsonArray{msg("8700", 0)}, false);
        emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Done, "ok", 100);
        QVERIFY(!client.messageModel()->message("u-ku-a", "8702").id.isEmpty());
        QTRY_VERIFY(!client.messageModel()->message("u-ku-a", "8700").id.isEmpty());
    }

    void testCachePagingAfterInactiveTrim() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-tr-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-tr-owner");
        const qint64 base = 1700000000000LL;
        auto msg = [base](const QString& from, int id, int offset) {
            const QString mid = QString::number(id);
            return QJsonObject{{"msgId", mid}, {"cliMsgId", mid}, {"uidFrom", from}, {"idTo", "u-tr-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(mid)},
                               {"ts", QString::number(base + offset)}};
        };
        QJsonArray history;
        for (int i = 0; i < 300; ++i) history.append(msg("u-tr-a", 7000 + i, i));
        emit client.historySyncForTesting()->messagesImported(history, false);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("u-tr-b", 7500, 500)}, false, false);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("u-tr-c", 7600, 600)}, false, false);
        client.selectConversation("u-tr-a", "A", "");
        for (int i = 0; i < 5; ++i) {
            client.loadOlderMessages();
            QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        }
        QCOMPARE(client.messageModel()->threadSize("u-tr-a"), 300);
        client.selectConversation("u-tr-b", "B", "");
        client.selectConversation("u-tr-c", "C", "");
        client.selectConversation("u-tr-a", "A", "");
        for (int i = 0; i < 5; ++i) {
            client.loadOlderMessages();
            QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        }
        QCOMPARE(client.messageModel()->threadSize("u-tr-a"), 300);
    }

    void testPhoneImportRefreshesAfterCancel() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-pc-owner");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("u-pc-owner");
        const qint64 base = 1700000000000LL;
        auto msg = [base](const char* id, int offset) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-pc-a"}, {"idTo", "u-pc-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(id)},
                               {"ts", QString::number(base + offset)}};
        };
        emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("8901", 10)}, false, false);
        selectConversationSettled(client, "u-pc-a", "Fixture", "");
        emit client.historySyncForTesting()->messagesImported(QJsonArray{msg("8900", 0)}, false);
        emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Idle, "", 0);
        QTRY_VERIFY(!client.messageModel()->message("u-pc-a", "8900").id.isEmpty());
    }

    void testCachedFirstPageLoadsOffTheGuiThread() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-fp-owner");
        }
        const qint64 base = 1700000000000LL;
        auto msg = [base](const char* id, int offset) {
            return QJsonObject{{"msgId", id}, {"cliMsgId", id}, {"uidFrom", "u-fp-a"}, {"idTo", "u-fp-owner"},
                               {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(id)},
                               {"ts", QString::number(base + offset)}};
        };
        {
            ZaloClient client;
            client.openOfflineCacheForTesting("u-fp-owner");
            emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("8601", 10)}, false, false);
            selectConversationSettled(client, "u-fp-a", "Fixture", "");
            QVERIFY(!client.messageModel()->message("u-fp-a", "8601").id.isEmpty());
            QVERIFY(!client.isLoadingHistory());
            emit client.historySyncForTesting()->messagesImported(QJsonArray{msg("8600", 0)}, false);
            emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Done, "ok", 100);
            QVERIFY(client.isLoadingHistory());
            QVERIFY(client.messageModel()->message("u-fp-a", "8600").id.isEmpty());
            QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 5000);
            QVERIFY(!client.messageModel()->message("u-fp-a", "8600").id.isEmpty());
            QVERIFY(!client.messageModel()->message("u-fp-a", "8601").id.isEmpty());
        }
        {
            ZaloClient client;
            client.openOfflineCacheForTesting("u-fp-owner");
            emit client.apiClient()->session()->messagesReceived(QJsonArray{msg("8603", 30)}, false, false);
            selectConversationSettled(client, "u-fp-a", "Fixture", "");
            emit client.historySyncForTesting()->messagesImported(QJsonArray{msg("8602", 20)}, false);
            emit client.historySyncForTesting()->stateChanged(Zalos::Core::Sync::MobileHistorySync::Done, "ok", 100);
            QVERIFY(client.isLoadingHistory());
            QVERIFY(QThreadPool::globalInstance()->waitForDone(30000));
            client.logout();
            QCoreApplication::sendPostedEvents();
            QVERIFY(client.messageModel()->message("u-fp-a", "8602").id.isEmpty());
            QVERIFY(!client.isLoadingHistory());
        }
    }

    void testPhoneImportSkipsTheMessageList() {
        QVERIFY(ZaloClient::storeOnlyIngest(false, true, false));
        QVERIFY(!ZaloClient::storeOnlyIngest(true, true, false));
        QVERIFY(ZaloClient::storeOnlyIngest(true, true, true));
        QVERIFY(!ZaloClient::storeOnlyIngest(true, false, true));
        QVERIFY(!ZaloClient::storeOnlyIngest(false, false, false));
    }

    void testSyncV2AckOf() {
        QString reqId;
        int err = -1;
        QVERIFY(ZaloSession::syncV2AckOf(QJsonObject{{"reqId", "req_9"}, {"err", 0}, {"ts", 1}}, &reqId, &err));
        QCOMPARE(reqId, QStringLiteral("req_9"));
        QCOMPARE(err, 0);
        QVERIFY(ZaloSession::syncV2AckOf(QJsonObject{{"reqId", "req_3"}, {"err", 221}}, &reqId, &err));
        QCOMPARE(err, 221);
        QVERIFY(!ZaloSession::syncV2AckOf(QJsonObject{{"err", 0}}, &reqId, &err));
        QVERIFY(!ZaloSession::syncV2AckOf(QJsonObject{}, &reqId, &err));
        const QJsonObject envelope{{"error_code", 0}, {"error_message", ""},
                                   {"data", QJsonObject{{"reqId", "req_12"}, {"err", 0}, {"ts", 1}}}};
        QVERIFY(ZaloSession::syncV2AckOf(envelope, &reqId, &err));
        QCOMPARE(reqId, QStringLiteral("req_12"));
    }

    void testIncomingDedupeReadPointsQuoteAndReply() {
        ZaloClient client;
        client.setLoggedInForTesting(true);
        auto* session = client.apiClient()->session();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        QJsonObject msg{{"msgId", "7001"}, {"cliMsgId", "11"}, {"uidFrom", "u-fixture"}, {"idTo", "0"},
                        {"msgType", "webchat"}, {"content", "xin chào"}, {"ts", ts}};
        emit session->messagesReceived(QJsonArray{msg}, false, false);
        emit session->messagesReceived(QJsonArray{msg}, false, false);
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 1);

        QJsonObject msg2 = msg;
        msg2["msgId"] = "7002";
        msg2["cliMsgId"] = "12";
        msg2["content"] = "trả lời";
        msg2["quote"] = QJsonObject{{"ownerId", "u-other"}, {"globalMsgId", 7001}, {"msg", "xin chào"}, {"fromD", "Fixture A"}};
        emit session->messagesReceived(QJsonArray{msg2}, false, false);
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 2);

        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-fixture"}, {"lastMsgId", "7001"}, {"isGroup", 0}}});
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 1);
        emit session->readPointsReceived(QJsonArray{QJsonObject{{"idTo", "u-fixture"}, {"lastMsgId", "7002"},
                                                                {"type", 2}, {"sct", 1}}});
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 1);

        client.selectConversation("u-fixture", "Fixture", "");
        QCOMPARE(client.conversationModel()->totalUnreadCount(), 0);
        bool quoted = false;
        for (int r = 0; r < client.messageModel()->rowCount(); ++r) {
            const QModelIndex i = client.messageModel()->index(r);
            if (client.messageModel()->data(i, MessageModel::IdRole).toString() == "7002") {
                quoted = client.messageModel()->data(i, MessageModel::QuoteTextRole).toString() == "xin chào"
                         && client.messageModel()->data(i, MessageModel::QuoteSenderRole).toString() == "Fixture A";
            }
        }
        QVERIFY(quoted);

        client.setReplyTarget("local-unknown");
        QVERIFY(client.replyTarget().isEmpty());
        client.setReplyTarget("7001");
        QCOMPARE(client.replyTarget().value("id").toString(), QString("7001"));
        client.clearReplyTarget();
        QVERIFY(client.replyTarget().isEmpty());
        client.setReplyTarget("7001");
        QCOMPARE(client.replyTarget().value("id").toString(), QString("7001"));
        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "7003"}, {"cliMsgId", "13"}, {"uidFrom", "u-fixture"},
            {"idTo", "0"}, {"msgType", "chat.undo"}, {"content", QJsonObject{{"globalMsgId", "7001"}, {"deleteMsg", 1}}},
            {"ts", ts}}}, false, false);
        QVERIFY(client.replyTarget().isEmpty());
        client.setReplyTarget("7001");
        QVERIFY(client.replyTarget().isEmpty());

        QVERIFY(!client.scheduleMessage("muộn", QDateTime::currentMSecsSinceEpoch() - 1000));
        QVERIFY(client.scheduleMessage("hẹn giờ", QDateTime::currentMSecsSinceEpoch() + 3600000));
        QCOMPARE(client.scheduledMessages().size(), 1);
        client.cancelScheduledMessage(client.scheduledMessages().first().toMap().value("id").toString());
        QCOMPARE(client.scheduledMessages().size(), 0);
    }

    void testReactionHistoryPersists() {
        {
            ZaloOfflineStore store;
            store.bindOwner("u-react-owner");
            store.clearCache();
            store.bindOwner("u-react-owner");
            ConversationItem conv; conv.id = "u-react-peer"; conv.name = "Fixture"; conv.lastTs = 1000;
            QVERIFY(store.saveConversation(conv));
            MessageItem m; m.id = "7001"; m.text = "old"; m.ts = 1000; m.senderId = "u-react-peer";
            QVERIFY(store.saveMessage("u-react-peer", m));
            QVERIFY(store.addReactionEvent("7001", "u-a", "/-heart", "ev-1", 1000));
            QVERIFY(!store.addReactionEvent("7001", "u-a", "/-heart", "ev-1", 1000));
            QVERIFY(store.setMessageReaction("7001", QString::fromUtf8("❤️")));
            QVERIFY(store.saveMessage("u-react-peer", m));
            QCOMPARE(store.loadMessages("u-react-peer").first().reaction, QString::fromUtf8("❤️"));
            QCOMPARE(store.reactionEventsOf("7001").size(), 1);
            QCOMPARE(store.reactionEventsOf("7001").first().icon, QString("/-heart"));
            QCOMPARE(store.reactedMessageIds(QStringList{"7001", "7002"}), QSet<QString>{"7001"});
            QVERIFY(store.clearReactions("7001", "u-a"));
            QVERIFY(store.reactionEventsOf("7001").isEmpty());
        }
        {
            ZaloClient client;
            QVERIFY(client.openOfflineCacheForTesting("u-react-owner"));
            client.setMyUidForTesting("u-react-owner");
            client.reactionBoard()->receive(QJsonArray{QJsonObject{{"uidFrom", "u-react-peer"}, {"idTo", "0"},
                {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3}, {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "7001"}}}}}}}}, false);
        }
        {
            ZaloOfflineStore store;
            store.bindOwner("u-react-owner");
            QCOMPARE(store.loadMessages("u-react-peer").first().reaction, QString::fromUtf8("👍"));
            ZaloClient client;
            QVERIFY(client.openOfflineCacheForTesting("u-react-owner"));
            const QVariantMap d = client.reactionBoard()->details("7001");
            QVERIFY(d.value("known").toBool());
            QCOMPARE(d.value("people").toList().first().toMap().value("uid").toString(), QString("u-react-peer"));
            store.clearCache();
        }
    }

    void testReactionSummariesProbeOnlyLoadedPage() {
        const QString owner = QStringLiteral("u-rp-owner");
        const QString peer = QStringLiteral("u-rp-peer");
        const qint64 base = 1700000000000LL;
        {
            ZaloOfflineStore store;
            store.bindOwner(owner);
            store.clearCache();
            store.bindOwner(owner);
            ConversationItem conv; conv.id = peer; conv.name = "Fixture Peer"; conv.lastTs = base + 300;
            QVERIFY(store.saveConversation(conv));
            ConversationItem other; other.id = "u-rp-other"; other.name = "Fixture Other"; other.lastTs = base;
            QVERIFY(store.saveConversation(other));
            store.beginBatch();
            for (int i = 0; i < 300; ++i) {
                MessageItem m; m.id = QString::number(710000 + i); m.text = "fixture words"; m.ts = base + i; m.senderId = peer;
                QVERIFY(store.saveMessage(peer, m));
            }
            for (int i = 0; i < 3000; ++i) {
                const QString id = QString::number(720000 + i);
                MessageItem m; m.id = id; m.text = "fixture other"; m.ts = base - 10000 + i; m.senderId = "u-rp-other";
                QVERIFY(store.saveMessage("u-rp-other", m));
                QVERIFY(store.addReactionEvent(id, "u-rp-a", "/-heart", "ev-o-" + id, base));
            }
            QVERIFY(store.addReactionEvent("710299", "u-rp-a", "/-heart", "ev-p-1", base + 400));
            QVERIFY(store.addReactionEvent("710000", "u-rp-a", "/-strong", "ev-p-2", base + 400));
            store.endBatch();
            QCOMPARE(store.reactedMessageIds(QStringList{"710299", "710298", "720001"}), (QSet<QString>{"710299", "720001"}));
            QVERIFY(store.reactedMessageIds(QStringList{}).isEmpty());

            QVERIFY(store.addReactionEvent("710100", "u-rp-b", "/-heart", "ev-c-1", 1000));
            QVERIFY(store.addReactionEvent("710100", "u-rp-b", "/-strong", "ev-c-2", 3000));
            QVERIFY(store.clearReactions("710100", "u-rp-b", 2000));
            QCOMPARE(store.reactionEventsOf("710100").size(), 1);
            QCOMPARE(store.reactionEventsOf("710100").first().eventId, QStringLiteral("ev-c-2"));
            QVERIFY(store.clearReactions("710100", "u-rp-b"));
            QVERIFY(store.reactionEventsOf("710100").isEmpty());
        }
        ZaloClient client;
        QVERIFY(client.openOfflineCacheForTesting(owner));
        client.setMyUidForTesting(owner);
        selectConversationSettled(client, peer, "Fixture Peer", "");
        QCOMPARE(client.messageModel()->rowCount(), 200);
        QTRY_COMPARE(client.messageModel()->message(peer, "710299").reaction, QString::fromUtf8("❤️"));
        QCOMPARE(client.messageModel()->message(peer, "710298").reaction, QString());
        QVERIFY(client.messageModel()->message(peer, "710000").id.isEmpty());
        QVERIFY(client.reactionBoard()->cacheCountForTesting() <= 1);

        client.reactionBoard()->receive(QJsonArray{QJsonObject{{"uidFrom", peer}, {"idTo", owner}, {"msgId", "ev-early"},
            {"ts", QString::number(base + 500)},
            {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3}, {"rMsg", QJsonArray{QJsonObject{{"gMsgID", "710400"}}}}}}}}, false);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "710400"}, {"cliMsgId", "710400"}, {"uidFrom", peer}, {"idTo", owner},
                        {"msgType", "webchat"}, {"content", "fixture late words"}, {"ts", QString::number(base + 450)}}},
            false, false);
        QTRY_COMPARE(client.messageModel()->message(peer, "710400").reaction, QString::fromUtf8("👍"));

        QJsonArray bucket;
        for (int i = 0; i < 500; ++i) {
            bucket.append(QJsonObject{{"uidFrom", "u-rp-other"}, {"idTo", owner}, {"msgId", QStringLiteral("ev-b-%1").arg(i)},
                {"ts", QString::number(base + 600)},
                {"content", QJsonObject{{"rIcon", "/-strong"}, {"rType", 3},
                                        {"rMsg", QJsonArray{QJsonObject{{"gMsgID", QString::number(720000 + i)}}}}}}});
        }
        client.reactionBoard()->receive(bucket, false);
        QVERIFY(client.reactionBoard()->cacheCountForTesting() <= 2);
        QCOMPARE(client.reactionBoard()->details("720010").value("total").toInt(), 2);

        QJsonArray clears;
        for (int i = 0; i < 2500; ++i) {
            clears.append(QJsonObject{{"uidFrom", "u-rp-c"}, {"idTo", owner}, {"msgId", QStringLiteral("ev-x-%1").arg(i)},
                {"ts", QString::number(base + 700)},
                {"content", QJsonObject{{"rIcon", ""}, {"rType", -1},
                                        {"rMsg", QJsonArray{QJsonObject{{"gMsgID", QString::number(730000 + i)}}}}}}});
        }
        client.reactionBoard()->receive(clears, false);
        QCOMPARE(client.reactionBoard()->clearMarkCountForTesting(), Zalos::Core::kMaxTrackedIds);
        QCOMPARE(client.messageModel()->message(peer, "710299").reaction, QString::fromUtf8("❤️"));
        client.offlineStore()->clearCache();
    }

    void testReactionSnapshotAndFallbackIds() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");

        const QJsonObject msgWithReacts{
            {"msgId", "m-snap1"},
            {"cliMsgId", "c-snap1"},
            {"uidFrom", "u-friend"},
            {"idTo", "u-me"},
            {"msgType", "webchat"},
            {"content", "Hello snapshot"},
            {"reacts", QJsonObject{
                {"reactions", QJsonObject{
                    {"u-friend", QJsonObject{{"5", 2}}},
                    {"u-other", QJsonObject{{"3", 1}}}
                }}
            }}
        };
        const Zalos::Core::Models::MessageItem item1 = client.toMessageItemForTesting(msgWithReacts, false);
        QCOMPARE(item1.reaction, QString::fromUtf8("❤️👍 3"));

        const QJsonObject msgWithArrayReacts{
            {"msgId", "m-snap2"},
            {"cliMsgId", "c-snap2"},
            {"uidFrom", "u-friend"},
            {"idTo", "u-me"},
            {"msgType", "webchat"},
            {"content", "Hello array"},
            {"reacts", QJsonObject{
                {"reactions", QJsonArray{
                    QJsonObject{{"rIcon", "/-strong"}, {"count", 1}}
                }}
            }}
        };
        const Zalos::Core::Models::MessageItem item2 = client.toMessageItemForTesting(msgWithArrayReacts, false);
        QCOMPARE(item2.reaction, QString::fromUtf8("👍"));

        const QJsonObject rMsgWithZeroGMsg{
            {"msgId", "ev-cmsg"},
            {"uidFrom", "u-friend"},
            {"idTo", "u-me"},
            {"content", QJsonObject{
                {"rIcon", "/-heart"},
                {"rType", 5},
                {"rMsg", QJsonArray{
                    QJsonObject{{"gMsgID", "0"}, {"cMsgID", "c-client-target"}}
                }}
            }}
        };
        client.reactionBoard()->receive(QJsonArray{rMsgWithZeroGMsg}, false);
        emit client.apiClient()->session()->messagesReceived(QJsonArray{
            QJsonObject{{"msgId", "m-late-target"}, {"cliMsgId", "c-client-target"}, {"uidFrom", "u-friend"}, {"idTo", "u-me"},
                        {"msgType", "webchat"}, {"content", "fixture late target"}, {"ts", "1700000000000"}}}, false, true);
        const QVariantMap d = client.reactionBoard()->details("m-late-target");
        QVERIFY(d.value("known").toBool());
        QCOMPARE(d.value("total").toInt(), 1);
        QCOMPARE(d.value("people").toList().first().toMap().value("uid").toString(), QString("u-friend"));

        const QJsonObject fwdMsg{
            {"msgId", "m-fwd"},
            {"uidFrom", "u-friend"},
            {"idTo", "u-me"},
            {"content", "Forwarded text"},
            {"reference", QJsonObject{{"fw", 1}}},
            {"e2eeStatus", 1}
        };
        const Zalos::Core::Models::MessageItem itemFwd = client.toMessageItemForTesting(fwdMsg, false);
        QVERIFY(itemFwd.isForwarded);
        QVERIFY(itemFwd.isE2EE);
    }

    void testE2eeTextShowsHonestPlaceholder() {
        ZaloClient client;
        client.setMyUidForTesting("u-me");
        QByteArray payload(48, '\x11');
        payload[0] = '\x00';
        payload[1] = '\x33';
        payload[2] = '\x0a';
        payload[3] = '\x21';
        const QString cipher = QString::fromLatin1(payload.toBase64());
        const QJsonObject encrypted{{"msgId", "m-e2ee-cipher"}, {"uidFrom", "u-friend"}, {"idTo", "u-me"},
                                    {"content", cipher}, {"e2eeStatus", 1}};
        const auto cipherItem = client.toMessageItemForTesting(encrypted, false);
        QVERIFY(cipherItem.isE2EE);
        QVERIFY(!cipherItem.text.isEmpty());
        QVERIFY(!cipherItem.text.contains(cipher));
        QVERIFY(!cipherItem.text.contains(QStringLiteral("E2EE")));

        const QJsonObject emptyEncrypted{{"msgId", "m-e2ee-empty"}, {"uidFrom", "u-friend"}, {"idTo", "u-me"},
                                         {"content", ""}, {"e2eeStatus", 1}};
        QVERIFY(!client.toMessageItemForTesting(emptyEncrypted, false).text.isEmpty());

        const QJsonObject readable{{"msgId", "m-e2ee-plain"}, {"uidFrom", "u-friend"}, {"idTo", "u-me"},
                                   {"content", "Fixture readable note"}, {"e2eeStatus", 1}};
        QCOMPARE(client.toMessageItemForTesting(readable, false).text, QStringLiteral("Fixture readable note"));

        const QJsonObject plainCipherLike{{"msgId", "m-plain-cipher"}, {"uidFrom", "u-friend"}, {"idTo", "u-me"},
                                          {"content", cipher}};
        const auto plainItem = client.toMessageItemForTesting(plainCipherLike, false);
        QVERIFY(!plainItem.isE2EE);
        QCOMPARE(plainItem.text, cipher);
    }

    void testMemoryAndStorageTuning() {
        const QByteArray saved = qgetenv("VK_LOADER_DRIVERS_DISABLE");
        const QByteArray savedRhi = qgetenv("QSG_RHI_BACKEND");
        const QByteArray savedAtlasW = qgetenv("QSG_ATLAS_WIDTH");
        const QByteArray savedAtlasH = qgetenv("QSG_ATLAS_HEIGHT");
        const QByteArray savedQuick = qgetenv("QT_QUICK_BACKEND");
        auto restoreEnv = qScopeGuard([&] {
            if (savedQuick.isEmpty()) qunsetenv("QT_QUICK_BACKEND"); else qputenv("QT_QUICK_BACKEND", savedQuick);
            if (savedAtlasW.isEmpty()) qunsetenv("QSG_ATLAS_WIDTH"); else qputenv("QSG_ATLAS_WIDTH", savedAtlasW);
            if (savedAtlasH.isEmpty()) qunsetenv("QSG_ATLAS_HEIGHT"); else qputenv("QSG_ATLAS_HEIGHT", savedAtlasH);
            if (saved.isEmpty()) qunsetenv("VK_LOADER_DRIVERS_DISABLE"); else qputenv("VK_LOADER_DRIVERS_DISABLE", saved);
            if (savedRhi.isEmpty()) qunsetenv("QSG_RHI_BACKEND"); else qputenv("QSG_RHI_BACKEND", savedRhi);
        });
        qunsetenv("VK_LOADER_DRIVERS_DISABLE");
        qunsetenv("QSG_ATLAS_WIDTH");
        qunsetenv("QSG_ATLAS_HEIGHT");
        using RenderProfile = Zalos::Core::Platform::RenderProfile;
        RenderProfile vk;
        vk.backend = RenderProfile::Backend::Vulkan;
        vk.apply();
        QCOMPARE(qgetenv("VK_LOADER_DRIVERS_DISABLE"), QByteArray("*lvp_icd*,*dzn_icd*"));
        QCOMPARE(qgetenv("QSG_ATLAS_WIDTH"), QByteArray("2048"));
        QCOMPARE(qgetenv("QSG_ATLAS_HEIGHT"), QByteArray("1024"));
        qunsetenv("VK_LOADER_DRIVERS_DISABLE");
        qputenv("QSG_ATLAS_WIDTH", "512");
        qunsetenv("QSG_ATLAS_HEIGHT");
        RenderProfile gl;
        gl.backend = RenderProfile::Backend::OpenGL;
        gl.apply();
        QVERIFY(qgetenv("VK_LOADER_DRIVERS_DISABLE").isEmpty());
        QCOMPARE(qgetenv("QSG_ATLAS_WIDTH"), QByteArray("512"));
        QVERIFY(qgetenv("QSG_ATLAS_HEIGHT").isEmpty());
        qunsetenv("QSG_ATLAS_WIDTH");
        RenderProfile sw;
        sw.backend = RenderProfile::Backend::Software;
        sw.apply();
        QVERIFY(qgetenv("QSG_ATLAS_WIDTH").isEmpty());

        ZaloOfflineStore store;
        QCOMPARE(store.pragmaForTesting("journal_mode").toLower(), QString("wal"));
        QCOMPARE(store.pragmaForTesting("synchronous"), QString("1"));
        QCOMPARE(store.pragmaForTesting("cache_size"), QString("-4096"));
    }

    void testTdesktopMemoryOptimizations() {
        QImage big(1600, 900, QImage::Format_RGB32);
        big.fill(QColor("#0068FF"));
        QByteArray pngBytes;
        {
            QBuffer out(&pngBytes);
            QVERIFY(out.open(QIODevice::WriteOnly));
            QVERIFY(big.save(&out, "PNG"));
        }
        {
            QBuffer in(&pngBytes);
            QVERIFY(in.open(QIODevice::ReadOnly));
            const QImage avatarDecoded = AvatarImageProvider::decodeScaled(&in, 96, true);
            QVERIFY(!avatarDecoded.isNull());
            QCOMPARE( qMin(avatarDecoded.width(), avatarDecoded.height()), 96 );
            QVERIFY(avatarDecoded.width() < 300);
        }
        {
            QBuffer in(&pngBytes);
            QVERIFY(in.open(QIODevice::ReadOnly));
            const QImage coverDecoded = AvatarImageProvider::decodeScaled(&in, 320, false);
            QVERIFY(!coverDecoded.isNull());
            QCOMPARE(coverDecoded.width(), 320);
            QCOMPARE(coverDecoded.height(), 180);
        }

        {
            ZaloOfflineStore owner;
            owner.bindOwner("me-opt");
            owner.clearCache();
            owner.bindOwner("me-opt");
        }
        ZaloClient client;
        client.openOfflineCacheForTesting("me-opt");

        client.selectConversation("u-active", "Active Peer", "");
        QJsonArray incoming;
        for (int i = 1; i <= 5; ++i) {
            const QString peer = QStringLiteral("u-cold-%1").arg(i);
            client.selectConversation(peer, peer, "");
            incoming.append(QJsonObject{
                {"msgId", QStringLiteral("990%1").arg(i)},
                {"cliMsgId", QStringLiteral("10%1").arg(i)},
                {"uidFrom", peer},
                {"idTo", "me-opt"},
                {"msgType", "webchat"},
                {"content", QStringLiteral("Hello %1").arg(i)},
                {"ts", QString::number(1700000000000LL + i * 1000)}
            });
        }
        client.selectConversation("u-active", "Active Peer", "");
        emit client.apiClient()->session()->messagesReceived(incoming, false, false);

        QCOMPARE(client.rawMessageCountForTesting(), 0);
        QVERIFY(client.residentThreadCountForTesting() >= 5);

        client.storage()->setAvatarMemoryCleaner([]() { AvatarImageProvider::clearMemCache(); });
        AvatarImageProvider::insertMemCache("test-bg-trim-key", QImage(32, 32, QImage::Format_ARGB32));
        QImage dummyOut;
        QVERIFY(AvatarImageProvider::lookupMemCache("test-bg-trim-key", &dummyOut));

        client.trimMemoryForBackground();
        QCOMPARE(client.residentThreadCountForTesting(), 1);
        QCOMPARE(client.currentConversationId(), QString("u-active"));
        QVERIFY(!AvatarImageProvider::lookupMemCache("test-bg-trim-key", &dummyOut));

        ZaloOfflineStore cleanup;
        cleanup.clearCache();
    }

    void testBackgroundMemoryTrimHelpers() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        Zalos::Core::Offline::MediaArchive archive;
        archive.shrinkMemory();
        archive.setBaseDirectoryForTesting(tempDir.path());
        QVERIFY(archive.bindAccount(QStringLiteral("u-trim-test")));
        QVERIFY(archive.localPathForUrl(QStringLiteral("https://example.invalid/a.jpg")).isEmpty());
        QCOMPARE(archive.lookupCacheCountForTesting(), 1);
        archive.shrinkMemory();
        QCOMPARE(archive.lookupCacheCountForTesting(), 0);

        QObject owner;
        Zalos::Core::Views::PooledList<QObject> list;
        list.resize(&owner, 5);
        QCOMPARE(list.size(), 5);
        QCOMPARE(list.pool.size(), 0);
        list.resize(&owner, 2);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.pool.size(), 3);
        list.shrink(1);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.pool.size(), 1);
        list.shrink();
        QCOMPARE(list.size(), 2);
        QCOMPARE(list.pool.size(), 0);

        Zalos::Core::Views::SocialViews social;
        social.shrinkPools();
        Zalos::Core::Views::BankAccountListView bankAccounts;
        bankAccounts.shrinkPools();
        Zalos::Core::Views::ReactionDetailView reactions;
        reactions.shrinkPools();

        const Zalos::Core::Paint::ScenePaint::BoxStyle style{QColor(Qt::red), 6.0, QColor(Qt::black), 1.0, false};
        const QImage box = Zalos::Core::Paint::ScenePaint::boxImage(QSizeF(32, 32), style, 1.0);
        QVERIFY(!box.isNull());
        Zalos::Core::Paint::ScenePaint::clearCaches();
        const QImage boxAgain = Zalos::Core::Paint::ScenePaint::boxImage(QSizeF(32, 32), style, 1.0);
        QCOMPARE(boxAgain.size(), box.size());

        const QList<bool> modules{true, false, false, true};
        const QString url = Zalos::Core::Platform::QrImageProvider::publish(
            2, modules, Zalos::Core::Platform::QrImageProvider::Style::Plain);
        QVERIFY(url.startsWith(QStringLiteral("image://qr/")));
        const QString id = url.mid(QStringLiteral("image://qr/").size());
        Zalos::Core::Platform::QrImageProvider provider;
        QSize size;
        const QImage before = provider.requestImage(id, &size, QSize(32, 32));
        QCOMPARE(before.pixelColor(12, 12), QColor(Qt::black));
        Zalos::Core::Platform::QrImageProvider::clearRegistry();
        const QImage after = provider.requestImage(id, &size, QSize(32, 32));
        QCOMPARE(after.pixelColor(12, 12), QColor(Qt::white));
    }

    void testComprehensiveMemoryLifecycle() {
        const qint64 initialRss = vmRssKb();

        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-mem-audit");
            owner.clearCache();
            owner.bindOwner("u-mem-audit");
        }

        ZaloClient client;
        client.openOfflineCacheForTesting("u-mem-audit");

        const qint64 baseTs = 1700000000000LL;
        for (int c = 0; c < 30; ++c) {
            QJsonArray batch;
            const QString convId = QString("u-audit-conv-%1").arg(c);
            for (int m = 0; m < 100; ++m) {
                const int id = c * 100 + m;
                batch.append(QJsonObject{
                    {"msgId", QString::number(1000000 + id)},
                    {"cliMsgId", QString::number(id)},
                    {"uidFrom", m % 2 == 0 ? "0" : convId},
                    {"idTo", m % 2 == 0 ? convId : "u-mem-audit"},
                    {"msgType", "webchat"},
                    {"content", QString("Audit message payload #%1 for testing RAM scaling").arg(id)},
                    {"ts", QString::number(baseTs + id)}
                });
            }
            emit client.apiClient()->session()->messagesReceived(batch, false, true);
        }

        QCOMPARE(client.conversationModel()->rowCount(), 30);
        QCOMPARE(client.rawMessageCountForTesting(), 0);

        const qint64 rssAfterIngestion = vmRssKb();
        qInfo("[MemoryAudit] Ingestion (3,000 msgs): Initial RSS = %lld kB, Post-Ingestion = %lld kB (+%lld kB)",
              initialRss, rssAfterIngestion, rssAfterIngestion - initialRss);
        QVERIFY2(rssAfterIngestion - initialRss < 65000, "Cold message ingestion exceeded bounded RSS limit!");

        for (int round = 0; round < 2; ++round) {
            for (int c = 0; c < 30; ++c) {
                client.selectConversation(QString("u-audit-conv-%1").arg(c), "Peer", "");
            }
        }

        QCOMPARE(client.currentConversationId(), QString("u-audit-conv-29"));
        QVERIFY2(client.residentThreadCountForTesting() <= 12,
                 "Resident thread LRU eviction failed: more than 12 threads held in RAM!");
        QCOMPARE(client.messageModel()->threadSize("u-audit-conv-0"), 0);

        QByteArray encodedJpg;
        {
            QImage highRes4K(3840, 2160, QImage::Format_RGB32);
            highRes4K.fill(QColor("#0068FF"));
            QBuffer buffer(&encodedJpg);
            buffer.open(QIODevice::WriteOnly);
            highRes4K.save(&buffer, "JPG", 85);
        }

#ifdef __GLIBC__
        const size_t heapBeforeImage = mallinfo2().uordblks;
#endif
        {
            QBuffer inBuf(&encodedJpg);
            inBuf.open(QIODevice::ReadOnly);
            const QImage thumb = AvatarImageProvider::decodeScaled(&inBuf, 96, true);
            QVERIFY(!thumb.isNull());
            QCOMPARE(qMin(thumb.width(), thumb.height()), 96);
        }

#ifdef __GLIBC__
        const size_t heapAfterImage = mallinfo2().uordblks;
        const size_t imageHeapDelta = heapAfterImage > heapBeforeImage ? (heapAfterImage - heapBeforeImage) : 0;
        qInfo("[MemoryAudit] 4K Image Scaled Decode Heap Delta: %zu bytes (~%zu kB)",
              imageHeapDelta, imageHeapDelta / 1024);
        QVERIFY2(imageHeapDelta < 16 * 1024 * 1024, "Image decode triggered full-resolution heap spike!");
#endif

        client.storage()->setAvatarMemoryCleaner([]() { AvatarImageProvider::clearMemCache(); });
        AvatarImageProvider::insertMemCache("audit-avatar-1", QImage(64, 64, QImage::Format_ARGB32));
        AvatarImageProvider::insertMemCache("audit-avatar-2", QImage(64, 64, QImage::Format_ARGB32));

        QImage probe;
        QVERIFY(AvatarImageProvider::lookupMemCache("audit-avatar-1", &probe));

        client.trimMemoryForBackground();

        QCOMPARE(client.residentThreadCountForTesting(), 1);
        QCOMPARE(client.currentConversationId(), QString("u-audit-conv-29"));
        QVERIFY(!AvatarImageProvider::lookupMemCache("audit-avatar-1", &probe));
        QVERIFY(!AvatarImageProvider::lookupMemCache("audit-avatar-2", &probe));

        ZaloOfflineStore cleanup;
        cleanup.clearCache();
    }

    void testMemoryBudgetBreakdown() {
#ifndef __GLIBC__
        QSKIP("heap accounting needs glibc mallinfo2");
#else
        const auto kib = [](qint64 bytes) { return qMax<qint64>(0, bytes) / 1024; };

        bool scaleOk = false;
        const int perConv = qEnvironmentVariableIntValue("ZALOS_MEMORY_BUDGET_MESSAGES", &scaleOk);
        const int messagesPerConv = scaleOk && perConv > 0 ? perConv : 150;
        const int convCount = 40;
        const QString owner = QStringLiteral("u-mem-budget");
        {
            ZaloOfflineStore reset;
            reset.bindOwner(owner);
            reset.clearCache();
            reset.bindOwner(owner);
        }

        const qint64 rssStart = statusKb("VmRSS:");
        ZaloClient client;
        client.openOfflineCacheForTesting(owner);
        QVERIFY(client.offlineStore());
        QCOMPARE(client.offlineStore()->ownerUid(), owner);

        const QStringList bodies{
            QStringLiteral("Fixture tin nhắn tiếng Việt có dấu số %1, hẹn gặp lúc 9 giờ nhé"),
            QStringLiteral("Xem tài liệu tại https://example.test/doc/%1 rồi phản hồi giúp mình :)"),
            QStringLiteral("ok %1"),
            QStringLiteral("Đoạn dài %1: ") + QStringLiteral("nội dung kiểm thử bộ nhớ ").repeated(24),
        };
        const qint64 baseTs = 1764000000000LL;
        for (int c = 0; c < convCount; ++c) {
            const QString convId = QStringLiteral("u-budget-%1").arg(c);
            QJsonArray batch;
            for (int m = 0; m < messagesPerConv; ++m) {
                const int id = c * messagesPerConv + m;
                batch.append(QJsonObject{{"msgId", QString::number(5000000 + id)},
                                         {"cliMsgId", QString::number(id)},
                                         {"uidFrom", m % 2 == 0 ? QStringLiteral("0") : convId},
                                         {"idTo", m % 2 == 0 ? convId : owner},
                                         {"msgType", "webchat"},
                                         {"content", bodies.at(m % bodies.size()).arg(id)},
                                         {"ts", QString::number(baseTs + qint64(id) * 1000)}});
            }
            emit client.apiClient()->session()->messagesReceived(batch, false, true);
        }
        QCOMPARE(client.conversationModel()->rowCount(), convCount);
        const qint64 heapIngested = heapInUse();

        MessageModel* model = client.messageModel();
        qint64 renderedRows = 0;
        for (int c = 0; c < convCount; ++c) {
            selectConversationSettled(client, QStringLiteral("u-budget-%1").arg(c), QStringLiteral("Fixture %1").arg(c), {});
            for (int row = 0; row < model->rowCount(); ++row) {
                const QModelIndex index = model->index(row);
                QCOMPARE(model->data(index, MessageModel::RichTextRole).toString().isEmpty(),
                         !model->data(index, MessageModel::HasRichMarkupRole).toBool());
                ++renderedRows;
            }
        }
        QVERIFY(renderedRows > 0);

        int searchHits = 0;
        for (const QString& query : {QStringLiteral("hẹn gặp"), QStringLiteral("tài liệu"), QStringLiteral("kiểm thử"),
                                     QStringLiteral("example"), QStringLiteral("Fixture")}) {
            searchHits += int(client.offlineStore()->searchMessages(query).size());
        }
        QVERIFY(searchHits > 0);

        AvatarImageProvider::clearMemCache();
        for (int c = 0; c < convCount; ++c) {
            QImage avatar(96, 96, QImage::Format_ARGB32_Premultiplied);
            avatar.fill(QColor::fromHsv((c * 9) % 360, 160, 200));
            AvatarImageProvider::insertMemCache(QStringLiteral("budget@avatar-%1").arg(c), avatar);
        }
        for (int p = 0; p < 40; ++p) {
            QImage photo(640, 480, QImage::Format_ARGB32_Premultiplied);
            photo.fill(QColor::fromHsv((p * 23) % 360, 120, 180));
            AvatarImageProvider::insertMemCache(QStringLiteral("budget#photo-%1").arg(p), photo);
        }

        const qint64 rssLoaded = statusKb("VmRSS:");
        const qint64 anonLoaded = statusKb("RssAnon:");
        const qint64 heapLoaded = heapInUse();
        const qsizetype richCost = model->richTextCacheCostForTesting();
        const qsizetype richCount = model->richTextCacheCountForTesting();

        qint64 mark = heapInUse();
        model->clearRichTextCache();
        const qint64 richHeap = mark - heapInUse();

        mark = heapInUse();
        AvatarImageProvider::clearMemCache();
        const qint64 imageHeap = mark - heapInUse();

        mark = heapInUse();
        client.offlineStore()->shrinkMemory();
        const qint64 sqliteHeap = mark - heapInUse();

        mark = heapInUse();
        client.storage()->setAvatarMemoryCleaner([]() { AvatarImageProvider::clearMemCache(); });
        client.trimMemoryForBackground();
        const qint64 trimHeap = mark - heapInUse();
        const qint64 heapAfter = heapInUse();
        qint64 residentAfterTrim = 0;
        for (int c = 0; c < convCount; ++c) residentAfterTrim += model->threadSize(QStringLiteral("u-budget-%1").arg(c));
        malloc_trim(0);
        const qint64 rssAfter = statusKb("VmRSS:");

        const qint64 imageCapKiB = 8 * 1024 + 4 * 1024;
        const qint64 sqliteCapKiB = 4 * 1024;
        const qint64 richCapKiB = MessageModel::kRichTextCacheBytes / 1024;
        qInfo("[MemoryBudget] workload: %d conversations x %d messages, %lld rows rendered, %d search hits, "
              "40 avatars 96x96 + 40 photos 640x480",
              convCount, messagesPerConv, renderedRows, searchHits);
        qInfo("[MemoryBudget] %-28s %8s %8s", "component", "heap KiB", "cap KiB");
        qInfo("[MemoryBudget] %-28s %8lld %8lld", "rich text LRU", kib(richHeap), richCapKiB);
        qInfo("[MemoryBudget] %-28s %8lld %8lld", "avatar + media image cache", kib(imageHeap), imageCapKiB);
        qInfo("[MemoryBudget] %-28s %8lld %8lld", "SQLite page cache", kib(sqliteHeap), sqliteCapKiB);
        qInfo("[MemoryBudget] %-28s %8lld %8s", "other background trim", kib(trimHeap), "-");
        qInfo("[MemoryBudget] rich text entries %lld, logical cost %lld KiB",
              qint64(richCount), qint64(richCost) / 1024);
        qInfo("[MemoryBudget] resident messages after trim %lld, current thread rows %d",
              residentAfterTrim, model->rowCount());
        qInfo("[MemoryBudget] heap after ingest %lld KiB", kib(heapIngested));
        qInfo("[MemoryBudget] heap loaded %lld KiB -> after trim %lld KiB; RSS start %lld, loaded %lld (anon %lld), "
              "after trim %lld kB",
              kib(heapLoaded), kib(heapAfter), rssStart, rssLoaded, anonLoaded, rssAfter);

        const QString reportPath = QStringLiteral(ZALOS_BUILD_DIR "/memory_budget.json");
        QFile report(reportPath);
        if (report.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            report.write(QJsonDocument(QJsonObject{
                {"conversations", convCount},
                {"messagesPerConversation", messagesPerConv},
                {"renderedRows", renderedRows},
                {"richTextKiB", kib(richHeap)},
                {"richTextEntries", qint64(richCount)},
                {"imageCacheKiB", kib(imageHeap)},
                {"sqlitePageCacheKiB", kib(sqliteHeap)},
                {"otherTrimKiB", kib(trimHeap)},
                {"heapIngestedKiB", kib(heapIngested)},
                {"heapLoadedKiB", kib(heapLoaded)},
                {"heapAfterTrimKiB", kib(heapAfter)},
                {"residentMessagesAfterTrim", residentAfterTrim},
                {"rssStartKb", rssStart},
                {"rssLoadedKb", rssLoaded},
                {"rssAnonLoadedKb", anonLoaded},
                {"rssAfterTrimKb", rssAfter},
            }).toJson());
        }

        QVERIFY2(qint64(richCost) <= MessageModel::kRichTextCacheBytes, "rich text LRU exceeded its byte budget");
        QVERIFY2(kib(imageHeap) <= imageCapKiB + 1024, "image caches exceeded their combined budget");
        QVERIFY2(kib(sqliteHeap) <= sqliteCapKiB + 1024, "SQLite released more than its page cache budget");
        QImage probe;
        QVERIFY(!AvatarImageProvider::lookupMemCache(QStringLiteral("budget@avatar-0"), &probe));
        QCOMPARE(model->richTextCacheCountForTesting(), 0);
        QCOMPARE(client.residentThreadCountForTesting(), 1);
        QCOMPARE(residentAfterTrim, qint64(model->rowCount()));

        ZaloOfflineStore cleanup;
        cleanup.bindOwner(owner);
        cleanup.clearCache();
#endif
    }

    void testSqliteCacheSizeBenchmark() {
        if (qEnvironmentVariableIntValue("ZALOS_SQLITE_CACHE_BENCH") != 1) QSKIP("set ZALOS_SQLITE_CACHE_BENCH=1 to run");
#ifndef __GLIBC__
        QSKIP("heap accounting needs glibc mallinfo2");
#else
        const int convCount = 200;
        const int seedPerConv = 200;
        const int newPerConv = 10;
        const QString owner = QStringLiteral("u-cache-bench");
        const QStringList bodies{
            QStringLiteral("Fixture tin nhắn tiếng Việt có dấu số %1, hẹn gặp lúc 9 giờ nhé"),
            QStringLiteral("Xem tài liệu tại https://example.test/doc/%1 rồi phản hồi giúp mình :)"),
            QStringLiteral("ok %1"),
            QStringLiteral("Đoạn dài %1: ") + QStringLiteral("nội dung kiểm thử bộ nhớ ").repeated(24),
        };
        const auto batchFor = [&](int conv, int from, int count) {
            const QString convId = QStringLiteral("u-bench-%1").arg(conv);
            QJsonArray batch;
            for (int m = from; m < from + count; ++m) {
                const qint64 id = qint64(conv) * 100000 + m;
                batch.append(QJsonObject{{"msgId", QString::number(7000000000LL + id)},
                                         {"cliMsgId", QString::number(id)},
                                         {"uidFrom", m % 2 == 0 ? QStringLiteral("0") : convId},
                                         {"idTo", m % 2 == 0 ? convId : owner},
                                         {"msgType", "webchat"},
                                         {"content", bodies.at(m % bodies.size()).arg(id)},
                                         {"ts", QString::number(1764000000000LL + qint64(m) * 60000 + conv)}});
            }
            return batch;
        };
        const auto resetOwner = [&]() {
            ZaloOfflineStore reset;
            reset.bindOwner(owner);
            reset.clearCache();
            reset.bindOwner(owner);
        };

        resetOwner();
        QString dbPath;
        {
            ZaloClient seed;
            seed.openOfflineCacheForTesting(owner);
            QCOMPARE(seed.offlineStore()->ownerUid(), owner);
            dbPath = seed.offlineStore()->databasePath();
            for (int c = 0; c < convCount; ++c)
                emit seed.apiClient()->session()->messagesReceived(batchFor(c, 0, seedPerConv), false, true);
        }
        QVERIFY(!dbPath.isEmpty());
        const QString snapshot = dbPath + QStringLiteral(".bench");
        QFile::remove(snapshot);
        QVERIFY(QFile::copy(dbPath, snapshot));
        const qint64 dbKiB = QFileInfo(dbPath).size() / 1024;

        const QList<int> sizesKiB{2048, 4096, 8192, 16384};
        const QStringList queries{QStringLiteral("hẹn gặp"), QStringLiteral("tài liệu"), QStringLiteral("kiểm thử"),
                                  QStringLiteral("example"), QStringLiteral("Fixture")};
        struct Sample {
            double startupMs = 1e18;
            double writeMs = 1e18;
            double searchMs = 1e18;
            qint64 cacheKiB = 0;
        };
        QHash<int, Sample> best;
        for (int round = 0; round < 3; ++round) {
            for (const int sizeKiB : sizesKiB) {
                for (const QString& suffix : {QStringLiteral("-wal"), QStringLiteral("-shm")}) QFile::remove(dbPath + suffix);
                QFile::remove(dbPath);
                QVERIFY(QFile::copy(snapshot, dbPath));

                ZaloClient client;
                client.openOfflineCacheForTesting(owner);
                ZaloOfflineStore* store = client.offlineStore();
                QCOMPARE(store->ownerUid(), owner);
                store->shrinkMemory();
                QVERIFY(store->databaseForTesting().exec(QStringLiteral("PRAGMA cache_size=-%1;").arg(sizeKiB)));
                QCOMPARE(store->pragmaForTesting(QStringLiteral("cache_size")), QString::number(-sizeKiB));

                QElapsedTimer timer;
                timer.start();
                const auto convs = store->loadConversations();
                QStringList ids;
                for (const auto& conv : convs) ids << conv.id;
                const auto latest = store->loadLatestMessages(ids);
                const double startupMs = double(timer.nsecsElapsed()) / 1e6;
                QCOMPARE(int(convs.size()), convCount);
                QCOMPARE(int(latest.size()), convCount);

                timer.restart();
                for (int c = 0; c < convCount; ++c)
                    emit client.apiClient()->session()->messagesReceived(batchFor(c, seedPerConv, newPerConv), false, true);
                const double writeMs = double(timer.nsecsElapsed()) / 1e6;

                timer.restart();
                int hits = 0;
                for (const QString& q : queries) hits += int(ZaloOfflineStore::searchMessagesAt(dbPath, q, {}, 80, true).size());
                const double searchMs = double(timer.nsecsElapsed()) / 1e6;
                QVERIFY(hits > 0);

                const qint64 mark = heapInUse();
                store->shrinkMemory();
                const qint64 cacheKiB = qMax<qint64>(0, mark - heapInUse()) / 1024;

                Sample& s = best[sizeKiB];
                s.startupMs = qMin(s.startupMs, startupMs);
                s.writeMs = qMin(s.writeMs, writeMs);
                s.searchMs = qMin(s.searchMs, searchMs);
                s.cacheKiB = qMax(s.cacheKiB, cacheKiB);
            }
        }

        qInfo("[CacheBench] db %lld KiB, %d conversations x %d messages; per run: startup list load, %d new messages, "
              "%d searches (best of 3)",
              dbKiB, convCount, seedPerConv, convCount * newPerConv, int(queries.size()));
        qInfo("[CacheBench] %10s %12s %12s %12s %12s", "cache KiB", "startup ms", "write ms", "search ms", "used KiB");
        QJsonArray rows;
        for (const int sizeKiB : sizesKiB) {
            const Sample& s = best.value(sizeKiB);
            qInfo("[CacheBench] %10d %12.1f %12.1f %12.1f %12lld", sizeKiB, s.startupMs, s.writeMs, s.searchMs, s.cacheKiB);
            rows.append(QJsonObject{{"cacheKiB", sizeKiB}, {"startupMs", s.startupMs}, {"writeMs", s.writeMs},
                                    {"searchMs", s.searchMs}, {"usedKiB", s.cacheKiB}});
        }
        QFile report(QStringLiteral(ZALOS_BUILD_DIR "/sqlite_cache_bench.json"));
        if (report.open(QIODevice::WriteOnly | QIODevice::Truncate))
            report.write(QJsonDocument(QJsonObject{{"dbKiB", dbKiB}, {"conversations", convCount},
                                                   {"messagesPerConversation", seedPerConv},
                                                   {"newMessagesPerRun", convCount * newPerConv},
                                                   {"rows", rows}}).toJson());

        QFile::remove(snapshot);
        resetOwner();
#endif
    }

    void testSystemThemePaletteSnapshot() {
        const QPalette original = QGuiApplication::palette();

        QPalette system;
        system.setColor(QPalette::Window, QColor("#101010"));
        system.setColor(QPalette::Base, QColor("#0A0A0A"));
        system.setColor(QPalette::AlternateBase, QColor("#202020"));
        system.setColor(QPalette::WindowText, QColor("#EAEAEA"));
        system.setColor(QPalette::PlaceholderText, QColor("#7F7F7F"));
        system.setColor(QPalette::Link, QColor("#FF00FF"));
        QGuiApplication::setPalette(system);

        {
            ThemeManager theme;
            theme.setThemeMode(ThemeManager::SystemTheme);
            QVERIFY(ThemeManager::oklabLightness(theme.backgroundColor())
                    - ThemeManager::oklabLightness(theme.chatBackgroundColor()) >= 0.065);
            QCOMPARE(theme.chatBackgroundColor(), QColor("#0A0A0A"));
            QCOMPARE(theme.cardBackgroundColor(), QColor("#202020"));
            QCOMPARE(theme.textColor(), QColor("#EAEAEA"));
            QCOMPARE(QGuiApplication::palette().color(QPalette::Window), theme.backgroundColor());
            QVERIFY(QGuiApplication::palette().color(QPalette::Link) != QColor("#FF00FF"));
            QCOMPARE(theme.linkColor(), QColor("#FF00FF"));
            QCOMPARE(theme.uiLinkColor(), QColor("#FF00FF"));
            QCOMPARE(theme.reactionSurfaceColor(), QColor("#0A0A0A"));
            QVERIFY(ThemeManager::contrastRatio(theme.inactiveSubtleColor(), theme.surfaceColor()) >= 3.0);

            theme.setThemeMode(ThemeManager::ZaloLight);
            QCOMPARE(theme.uiAccentColor(), QColor("#0068FF"));
            QCOMPARE(theme.activenessColor(), QColor("#0068FF"));
            QCOMPARE(theme.uiLinkColor(), QColor("#005AE0"));
            QCOMPARE(theme.cardBackgroundColor(), QColor("#FFFFFF"));
            QCOMPARE(theme.reactionSurfaceColor(), QColor("#FFFFFF"));
            QCOMPARE(theme.inactiveSubtleColor(), QColor("#7D8690"));
            QCOMPARE(theme.inactiveDisabledColor(), QColor("#DBDBDB"));
            QCOMPARE(theme.activeDisabledColor(), QColor("#ADD1FF"));
            QCOMPARE(theme.dropOverlayColor(), QColor("#F0F7FF"));

            theme.setThemeMode(ThemeManager::ZaloDark);
            QCOMPARE(theme.activenessColor(), QColor("#66A6FF"));
            QCOMPARE(theme.uiLinkColor(), QColor("#66A6FF"));
            QCOMPARE(theme.cardBackgroundColor(), QColor("#272D36"));
            QCOMPARE(theme.reactionSurfaceColor(), QColor("#272D36"));
            QCOMPARE(theme.inactiveSubtleColor(), QColor("#6F7883"));
            QCOMPARE(theme.inactiveDisabledColor(), QColor("#333333"));
            QCOMPARE(theme.activeDisabledColor(), QColor("#00378A"));
            QCOMPARE(theme.dropOverlayColor(), QColor("#001029"));
        }

        QGuiApplication::setPalette(original);
    }

    void testUpdateDownloadsStayPrivate() {
        QTemporaryDir base;
        QVERIFY(base.isValid());
        const QString dir = prepareUpdateDirectory(base.path());
        QVERIFY(!dir.isEmpty());
        const QFileDevice::Permissions shared = QFile::ReadGroup | QFile::WriteGroup | QFile::ExeGroup | QFile::ReadOther
            | QFile::WriteOther | QFile::ExeOther;
        QCOMPARE(QFileInfo(dir).permissions() & shared, QFileDevice::Permissions());
        QCOMPARE(updateFilePath(dir, QStringLiteral("../../Zalos-9.9.9-x86_64.AppImage")),
                 QDir(dir).filePath(QStringLiteral("Zalos-9.9.9-x86_64.AppImage")));
        QVERIFY(updateFilePath(dir, QStringLiteral("..")).isEmpty());
        QVERIFY(updateFilePath(dir, QString()).isEmpty());
        QVERIFY(updateFilePath(QString(), QStringLiteral("fixture.deb")).isEmpty());
        QVERIFY(prepareUpdateDirectory(QString()).isEmpty());
        QTemporaryDir linked;
        QTemporaryDir target;
        QVERIFY(linked.isValid() && target.isValid());
        QVERIFY(QFile::link(target.path(), QDir(linked.path()).filePath(QStringLiteral("updates"))));
        QVERIFY(prepareUpdateDirectory(linked.path()).isEmpty());
    }

    void reactionSnapshotShapes_data() {
        QTest::addColumn<QString>("json");
        QTest::addColumn<QString>("expected");
        QTest::newRow("per-user counts ordered by count") << QStringLiteral(R"({"reacts":{"u1":{"5":1},"u2":{"3":2}}})") << QStringLiteral("👍❤️ 3");
        QTest::newRow("unknown rType is a bullet, never heart") << QStringLiteral(R"({"reacts":{"u1":{"999":1}}})") << QStringLiteral("•");
        QTest::newRow("negative rType and zero count skipped") << QStringLiteral(R"({"reacts":{"u1":{"-1":4,"5":0}}})") << QString();
        QTest::newRow("string count accepted") << QStringLiteral(R"({"reacts":{"u1":{"5":"2"}}})") << QStringLiteral("❤️ 2");
        QTest::newRow("null reacts empty") << QStringLiteral(R"({"reacts":null})") << QString();
        QTest::newRow("missing reacts empty") << QStringLiteral(R"({})") << QString();
        QTest::newRow("top three emojis then total") << QStringLiteral(R"({"reacts":{"u1":{"5":5,"3":4,"0":3,"32":2,"2":1}}})")
                                                       << QStringLiteral("❤️👍😆 15");
        QTest::newRow("legacy icon array") << QStringLiteral(R"({"reacts":["/-heart","/-heart"]})") << QStringLiteral("❤️ 2");
    }

    void reactionSnapshotShapes() {
        QFETCH(QString, json);
        QFETCH(QString, expected);
        const QJsonObject msg = QJsonDocument::fromJson(json.toUtf8()).object();
        QCOMPARE(Zalos::Core::Network::Detail::parseReactionSnapshot(msg), expected);
    }

    void muteSnapshotHandlesIndefiniteExpiryAndUnits() {
        using Zalos::Core::Network::Detail::parseMuteSnapshot;
        const qint64 now = 1700000000;
        const QJsonObject obj{
            {"systemTime", now * 1000},
            {"chatEntries", QJsonArray{
                QJsonObject{{"id", "u-forever"}, {"muteMode", 2}, {"duration", -1}, {"startTime", now - 100}},
                QJsonObject{{"id", "u-hour"}, {"muteMode", 1}, {"duration", 3600}, {"startTime", now - 60}},
                QJsonObject{{"id", "u-expired"}, {"muteMode", 1}, {"duration", 60}, {"startTime", now - 3600}},
                QJsonObject{{"id", ""}, {"muteMode", 1}, {"duration", -1}},
            }},
            {"groupChatEntries", QJsonArray{
                QJsonObject{{"id", "g-long"}, {"muteMode", 3}, {"duration", 0}, {"startTime", now}},
            }},
        };
        const auto snap = parseMuteSnapshot(obj, now);
        QCOMPARE(snap.muted, (QSet<QString>{"u-forever", "u-hour", "g-long"}));
        QCOMPARE(snap.until.value("u-forever"), qint64(0));
        QCOMPARE(snap.until.value("u-hour"), (now - 60 + 3600) * 1000);
        QCOMPARE(snap.until.value("g-long"), qint64(0));
        QVERIFY(!snap.muted.contains("u-expired"));

        const auto noClock = parseMuteSnapshot(QJsonObject{{"chatEntries", QJsonArray{
            QJsonObject{{"id", "u-x"}, {"muteMode", 1}, {"duration", -1}}}}}, now);
        QVERIFY(noClock.muted.contains("u-x"));
        QVERIFY(parseMuteSnapshot(QJsonObject{}, now).muted.isEmpty());
        QVERIFY(snap.valid);
        QVERIFY(!parseMuteSnapshot(QJsonObject{}, now).valid);

        const QJsonObject loose{
            {"systemTime", QString::number(now)},
            {"groupChatEntries", QJsonArray{
                QJsonObject{{"id", "group_1001"}, {"muteMode", "2"}, {"duration", "-1"}},
                QJsonObject{{"grid", "g1002"}, {"muteMode", "1"}, {"duration", "3600"}, {"startTime", QString::number((now - 60) * 1000)}},
            }},
            {"chatEntries", QJsonArray{
                QJsonObject{{"toId", "u2001"}, {"muteMode", 1}, {"duration", 600}, {"startTime", now}},
                QJsonObject{{"id", "u-fixture"}, {"muteMode", 2}, {"duration", -1}},
            }},
        };
        const auto looseSnap = parseMuteSnapshot(QString::fromUtf8(QJsonDocument(loose).toJson(QJsonDocument::Compact)), now);
        QVERIFY(looseSnap.valid);
        QCOMPARE(looseSnap.muted, (QSet<QString>{"1001", "1002", "2001", "u-fixture"}));
        QCOMPARE(looseSnap.until.value("1002"), (now - 60 + 3600) * 1000);
        QCOMPARE(Zalos::Core::Network::Detail::normalizeMuteId("U3001"), QString("3001"));
        QCOMPARE(Zalos::Core::Network::Detail::normalizeMuteId("group"), QString("group"));

        const auto failed = parseMuteSnapshot(QJsonObject{{"error_code", 114}, {"chatEntries", QJsonArray{}}}, now);
        QVERIFY(!failed.valid);
        QVERIFY(failed.muted.isEmpty());

        using Zalos::Core::Network::ZaloSession;
        using Zalos::Core::Network::ZaloCrypto::signKey;
        auto toMap = [](const QList<QPair<QString, QString>>& q) {
            QMap<QString, QString> m;
            for (const auto& kv : q) m.insert(kv.first, kv.second);
            return m;
        };
        QMap<QString, QString> legacy = toMap(ZaloSession::serverInfoQuery("fixture-imei", false, 7, 8));
        QCOMPARE(legacy.size(), 5);
        QVERIFY(!legacy.contains("sp_mtn"));
        const QString legacyKey = legacy.take("signkey");
        QCOMPARE(legacyKey, signKey("getserverinfo", legacy));
        QMap<QString, QString> signedAll = toMap(ZaloSession::serverInfoQuery("fixture-imei", true, -1, 3));
        QCOMPARE(signedAll.value("sp_mtn"), QString("-1"));
        QCOMPARE(signedAll.value("bkt"), QString("3"));
        QCOMPARE(signedAll.value("floatMenuPos"), QString("null"));
        const QString allKey = signedAll.take("signkey");
        QCOMPARE(allKey, signKey("getserverinfo", signedAll));
        QVERIFY(allKey != legacyKey);
    }

    void offlineSaveStatsCountInsertUpdateDedupe() {
        ZaloOfflineStore store;
        store.bindOwner("u-stats-fixture");
        store.clearCache();
        store.bindOwner("u-stats-fixture");
        const auto base = store.saveStats();
        Zalos::Core::Models::MessageItem a;
        a.id = "stats-a"; a.senderName = "Fixture"; a.text = "one"; a.setMessageType(Zalos::Core::Models::MessageType::Text); a.senderId = "u-peer"; a.cliMsgId = "cli-7";
        QVERIFY(store.saveMessage("stats-conv", a, {}, false));
        QVERIFY(store.saveMessage("stats-conv", a, {}, false));
        Zalos::Core::Models::MessageItem b = a;
        b.id = "stats-b";
        QVERIFY(store.saveMessage("stats-conv", b, {}, false));
        const auto after = store.saveStats();
        QCOMPARE(after.inserted - base.inserted, 2);
        QCOMPARE(after.updated - base.updated, 1);
        QCOMPARE(after.unchanged - base.unchanged, 1);
        QCOMPARE(after.deduped - base.deduped, 1);
        QCOMPARE(after.failed - base.failed, 0);
        store.clearCache();
    }

    void offlineResaveOfIdenticalRowsWritesNothing() {
        QTemporaryDir tmp;
        ZaloOfflineStore store(tmp.filePath(QStringLiteral("resave.db")));
        QVERIFY(store.isDatabaseOpen());
        const QString conv = QStringLiteral("g-resave");
        constexpr int kRows = 50;
        constexpr qint64 kTs = 1700000000000LL;
        auto itemAt = [](int i) {
            MessageItem m;
            m.id = QString::number(7000 + i);
            m.cliMsgId = QStringLiteral("cli-resave-%1").arg(i);
            m.senderId = QStringLiteral("u-peer-%1").arg(i % 3);
            m.senderName = QStringLiteral("Fixture %1").arg(i % 3);
            m.text = QStringLiteral("fixtureresave body %1").arg(i);
            m.timeStr = QStringLiteral("10:00");
            m.ts = kTs + i;
            m.isMine = i % 2 == 0;
            m.setMessageType(MessageType::Text);
            if (i % 5 == 1) {
                m.setMessageType(MessageType::Image);
                m.setMediaUrl(QStringLiteral("https://example.test/thumb-%1.jpg").arg(i));
                m.setHref(QStringLiteral("https://example.test/full-%1.jpg").arg(i));
                m.setFileSize(1024 + i);
            }
            if (i % 5 == 2) {
                m.setQuoteMsgId(QStringLiteral("6999"));
                m.setQuoteSender(QStringLiteral("Fixture quoted"));
                m.setQuoteText(QStringLiteral("fixture quote"));
            }
            if (i % 5 == 3) {
                m.setStatus(QStringLiteral("seen"));
                m.setSeenUids({QStringLiteral("u-1"), QStringLiteral("u-2")});
                m.reaction = QString::fromUtf8("❤️ 2");
            }
            if (i % 5 == 4) {
                m.isRecalled = true;
                m.text = QStringLiteral("Recalled");
                m.senderAvatar = QStringLiteral("");
            }
            return m;
        };
        auto rawAt = [](int i) {
            if (i % 7 == 0) return QJsonObject();
            QJsonObject raw{{"msgId", QString::number(7000 + i)}, {"msgType", "webchat"},
                            {"content", QStringLiteral("fixture payload %1").arg(i)}, {"actionId", 9007199254740993LL + i}};
            if (i % 6 == 0) raw.insert(QStringLiteral("ttl"), 60000);
            return raw;
        };
        for (int i = 0; i < kRows; ++i) QVERIFY(store.saveMessage(conv, itemAt(i), rawAt(i), true));
        Db::Query legacy(store.databaseForTesting());
        QVERIFY(legacy.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE id = '7001';")));
        legacy.bindValue(QStringLiteral(":raw"), qCompress(QJsonDocument(rawAt(1)).toJson(QJsonDocument::Compact), 6));
        QVERIFY(legacy.exec());

        const qint64 writes = totalChanges(store);
        const auto base = store.saveStats();
        for (int i = 0; i < kRows; ++i) QVERIFY(store.saveMessage(conv, itemAt(i), rawAt(i), true));
        QCOMPARE(totalChanges(store) - writes, qint64(0));
        const auto after = store.saveStats();
        QCOMPARE(after.inserted - base.inserted, 0);
        QCOMPARE(after.updated - base.updated, kRows);
        QCOMPARE(after.unchanged - base.unchanged, kRows);
        QCOMPARE(after.failed - base.failed, 0);
        QCOMPARE(store.rawMessage(QStringLiteral("7001")), rawAt(1));
        QCOMPARE(store.searchMessages(QStringLiteral("fixtureresave"), conv).size(), 40);

        QJsonObject nearby = rawAt(1);
        nearby.insert(QStringLiteral("actionId"), 9007199254740993LL);
        QVERIFY(store.saveMessage(conv, itemAt(1), nearby, true));
        QVERIFY(totalChanges(store) > writes);
        QCOMPARE(store.rawMessage(QStringLiteral("7001")).value("actionId").toInteger(), 9007199254740993LL);

        Db::Query text(store.databaseForTesting());
        QVERIFY(text.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE id = '7002';")));
        text.bindValue(QStringLiteral(":raw"), QString::fromUtf8(QJsonDocument(rawAt(2)).toJson(QJsonDocument::Compact)));
        QVERIFY(text.exec());
        QVERIFY(store.saveMessage(conv, itemAt(2), rawAt(2), true));
        QCOMPARE(storedColumn(store, QStringLiteral("7002"), QStringLiteral("typeof(raw)")), QStringLiteral("'blob'"));
        QCOMPARE(store.rawMessage(QStringLiteral("7002")), rawAt(2));

        QVERIFY(store.databaseForTesting().exec(QStringLiteral(
            "INSERT INTO messages (id, conv_id, sender_id, cli_msg_id, text) "
            "VALUES ('7999', 'g-resave', 'u-peer-0', 'cli-resave-3', 'fixture duplicate');")));
        const auto beforeDuplicate = store.saveStats();
        QVERIFY(store.saveMessage(conv, itemAt(3), rawAt(3), true));
        QCOMPARE(store.saveStats().deduped - beforeDuplicate.deduped, 1);
        QCOMPARE(store.saveStats().unchanged - beforeDuplicate.unchanged, 1);
        QVERIFY(store.existingMessageIds({QStringLiteral("7999")}).isEmpty());
    }

    void offlineResaveWritesEveryChangedColumn() {
        struct Save {
            QString conv{QStringLiteral("c-columns")};
            MessageItem item;
            QJsonObject raw;
            bool group{false};
        };
        struct Change {
            QString column;
            std::function<void(Save&)> apply;
        };
        const QList<Change> changes{
            {QStringLiteral("conv_id"), [](Save& s) { s.conv = QStringLiteral("c-columns-2"); }},
            {QStringLiteral("sender_name"), [](Save& s) { s.item.senderName = QStringLiteral("Fixture B"); }},
            {QStringLiteral("text"), [](Save& s) { s.item.text = QStringLiteral("fixture edited"); }},
            {QStringLiteral("time_str"), [](Save& s) { s.item.timeStr = QStringLiteral("10:01"); }},
            {QStringLiteral("is_mine"), [](Save& s) { s.item.isMine = true; }},
            {QStringLiteral("is_e2ee"), [](Save& s) { s.item.isE2EE = true; }},
            {QStringLiteral("reaction"), [](Save& s) { s.item.reaction = QStringLiteral("x 2"); }},
            {QStringLiteral("message_type"), [](Save& s) { s.item.setMessageType(MessageType::File); }},
            {QStringLiteral("media_url"), [](Save& s) { s.item.setMediaUrl(QStringLiteral("https://example.test/b.jpg")); }},
            {QStringLiteral("ts"), [](Save& s) { s.item.ts += 1; }},
            {QStringLiteral("sender_id"), [](Save& s) { s.item.senderId = QStringLiteral("u-other"); }},
            {QStringLiteral("sender_avatar"), [](Save& s) { s.item.senderAvatar = QStringLiteral(""); }},
            {QStringLiteral("status"), [](Save& s) { s.item.setStatus(QStringLiteral("seen")); }},
            {QStringLiteral("is_recalled"), [](Save& s) { s.item.isRecalled = true; }},
            {QStringLiteral("cli_msg_id"), [](Save& s) { s.item.cliMsgId += QStringLiteral("-b"); }},
            {QStringLiteral("quote_msg_id"), [](Save& s) { s.item.setQuoteMsgId(QStringLiteral("2")); }},
            {QStringLiteral("quote_sender"), [](Save& s) { s.item.setQuoteSender(QStringLiteral("Fixture C")); }},
            {QStringLiteral("quote_text"), [](Save& s) { s.item.setQuoteText(QStringLiteral("fixture quote b")); }},
            {QStringLiteral("is_group"), [](Save& s) { s.group = true; }},
            {QStringLiteral("raw"), [](Save& s) { s.raw.insert(QStringLiteral("content"), QStringLiteral("fixture other")); }},
            {QStringLiteral("href"), [](Save& s) { s.item.setHref(QStringLiteral("https://example.test/b-full.jpg")); }},
            {QStringLiteral("file_size"), [](Save& s) { s.item.setFileSize(4096); }},
            {QStringLiteral("expire_on"), [](Save& s) { s.raw.insert(QStringLiteral("ttl"), 90000); }},
            {QStringLiteral("seen_uids"), [](Save& s) { s.item.setSeenUids({QStringLiteral("u-2")}); }},
        };
        QTemporaryDir tmp;
        ZaloOfflineStore store(tmp.filePath(QStringLiteral("columns.db")));
        QVERIFY(store.isDatabaseOpen());
        QSet<QString> covered{QStringLiteral("id")};
        for (qsizetype i = 0; i < changes.size(); ++i) {
            const QString& column = changes.at(i).column;
            covered.insert(column);
            Save save;
            save.item.id = QString::number(8000 + i);
            save.item.cliMsgId = QStringLiteral("cli-columns-%1").arg(i);
            save.item.senderId = QStringLiteral("u-peer");
            save.item.senderName = QStringLiteral("Fixture A");
            save.item.text = QStringLiteral("fixture text");
            save.item.timeStr = QStringLiteral("10:00");
            save.item.ts = 1700000000000LL;
            save.item.reaction = QStringLiteral("x");
            save.item.setMessageType(MessageType::Image);
            save.item.setMediaUrl(QStringLiteral("https://example.test/a.jpg"));
            save.item.setHref(QStringLiteral("https://example.test/a-full.jpg"));
            save.item.setFileSize(2048);
            save.item.setStatus(QStringLiteral("sent"));
            save.item.setQuoteMsgId(QStringLiteral("1"));
            save.item.setQuoteSender(QStringLiteral("Fixture B"));
            save.item.setQuoteText(QStringLiteral("fixture quote"));
            save.item.setSeenUids({QStringLiteral("u-1")});
            save.raw = QJsonObject{{"msgId", save.item.id}, {"msgType", "chat.photo"}, {"content", "fixture"}, {"ttl", 60000}};
            QVERIFY(store.saveMessage(save.conv, save.item, save.raw, save.group));
            const QString before = storedColumn(store, save.item.id, column);
            changes.at(i).apply(save);
            const qint64 writes = totalChanges(store);
            const auto base = store.saveStats();
            QVERIFY(store.saveMessage(save.conv, save.item, save.raw, save.group));
            QVERIFY2(totalChanges(store) > writes, qPrintable(column));
            QCOMPARE(store.saveStats().unchanged, base.unchanged);
            QVERIFY2(storedColumn(store, save.item.id, column) != before, qPrintable(column));
            const qint64 settled = totalChanges(store);
            QVERIFY(store.saveMessage(save.conv, save.item, save.raw, save.group));
            QVERIFY2(totalChanges(store) == settled, qPrintable(column));
        }
        Db::Query info(store.databaseForTesting());
        QVERIFY(info.exec(QStringLiteral("PRAGMA table_info(messages);")));
        while (info.next()) QVERIFY2(covered.contains(info.textAt(1)), qPrintable(info.textAt(1)));
    }

    void offlineResaveKeepsMergeRules() {
        QTemporaryDir tmp;
        ZaloOfflineStore store(tmp.filePath(QStringLiteral("rules.db")));
        QVERIFY(store.isDatabaseOpen());
        const QString conv = QStringLiteral("c-rules");
        constexpr qint64 kTs = 1700000000000LL;
        auto photo = [](const QString& id, const QString& url) {
            MessageItem m;
            m.id = id;
            m.cliMsgId = id + QStringLiteral("-cli");
            m.senderId = QStringLiteral("u-peer");
            m.text = QStringLiteral("fixturerules caption");
            m.ts = kTs;
            m.setMessageType(MessageType::Image);
            m.setMediaUrl(url);
            m.setHref(url);
            m.setFileSize(2048);
            return m;
        };
        auto rawOf = [](const MessageItem& m, qint64 ttl) {
            QJsonObject raw{{"msgId", m.id}, {"cliMsgId", m.cliMsgId}, {"uidFrom", m.senderId}, {"msgType", "chat.photo"},
                            {"content", QJsonObject{{"href", m.href()}}}};
            if (ttl > 0) raw.insert(QStringLiteral("ttl"), ttl);
            return raw;
        };
        auto writesOf = [&store, &conv](const MessageItem& m, const QJsonObject& raw) {
            const qint64 before = totalChanges(store);
            return store.saveMessage(conv, m, raw) ? totalChanges(store) - before : qint64(-1);
        };

        const MessageItem live = photo(QStringLiteral("9101"), QStringLiteral("https://example.test/live.jpg"));
        QVERIFY(writesOf(live, rawOf(live, 0)) > 0);
        QCOMPARE(store.searchMessages(QStringLiteral("fixturerules"), conv).size(), 1);
        MessageItem recalled = live;
        recalled.isRecalled = true;
        recalled.text = QStringLiteral("Recalled");
        recalled.setMessageType(MessageType::Text);
        QVERIFY(writesOf(recalled, {}) > 0);
        QVERIFY(!store.rawMessage(live.id).contains("content"));
        QCOMPARE(store.rawMessage(live.id).value("msgId").toString(), live.id);
        QCOMPARE(writesOf(recalled, {}), qint64(0));
        QCOMPARE(writesOf(recalled, rawOf(live, 0)), qint64(0));
        QCOMPARE(writesOf(live, rawOf(live, 0)), qint64(0));
        QCOMPARE(store.searchMessages(QStringLiteral("fixturerules"), conv).size(), 0);
        QCOMPARE(store.messageText(live.id), QStringLiteral("Recalled"));
        QVERIFY(!store.rawMessage(live.id).contains("content"));

        Db::Query unscrubbed(store.databaseForTesting());
        QVERIFY(unscrubbed.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE id = '9101';")));
        unscrubbed.bindValue(QStringLiteral(":raw"), ZaloOfflineStore::encodeRaw(rawOf(live, 0)));
        QVERIFY(unscrubbed.exec());
        QVERIFY(writesOf(recalled, {}) > 0);
        QVERIFY(!store.rawMessage(live.id).contains("content"));

        const MessageItem timed = photo(QStringLiteral("9102"), QStringLiteral("https://example.test/timed.jpg"));
        QVERIFY(writesOf(timed, rawOf(timed, 60000)) > 0);
        QCOMPARE(store.nextExpiry(kTs), kTs + 60000);
        QCOMPARE(writesOf(timed, rawOf(timed, 60000)), qint64(0));
        QCOMPARE(writesOf(timed, {}), qint64(0));
        QCOMPARE(store.nextExpiry(kTs), kTs + 60000);
        QVERIFY(writesOf(timed, rawOf(timed, 90000)) > 0);
        QCOMPARE(store.nextExpiry(kTs), kTs + 90000);
        QCOMPARE(store.purgeExpired(kTs + 90000).size(), 1);

        MessageItem own = photo(QStringLiteral("9103"), QStringLiteral("https://example.test/own.jpg"));
        own.isMine = true;
        own.reaction = QStringLiteral("x");
        own.setStatus(QStringLiteral("seen"));
        own.setSeenUids({QStringLiteral("u-1"), QStringLiteral("u-2")});
        QVERIFY(writesOf(own, rawOf(own, 0)) > 0);
        MessageItem older = own;
        older.reaction.clear();
        older.setStatus(QStringLiteral("sent"));
        older.setSeenUids({QStringLiteral("u-2")});
        QCOMPARE(writesOf(older, {}), qint64(0));
        QCOMPARE(storedColumn(store, own.id, QStringLiteral("status")), QStringLiteral("'seen'"));
        QCOMPARE(storedColumn(store, own.id, QStringLiteral("seen_uids")), QStringLiteral("'u-1,u-2'"));
        QCOMPARE(storedColumn(store, own.id, QStringLiteral("reaction")), QStringLiteral("'x'"));

        const QString rescued = QStringLiteral("https://example.test/rescued.jpg");
        const QString fresh = QStringLiteral("https://example.test/fresh.jpg");
        store.setArchivedLookup([rescued, fresh](const QString& url) { return url == rescued || url == fresh; });
        const MessageItem archived = photo(QStringLiteral("9104"), rescued);
        QVERIFY(writesOf(archived, rawOf(archived, 0)) > 0);
        MessageItem expired = photo(QStringLiteral("9104"), QStringLiteral("https://example.test/expired.jpg"));
        expired.setFileSize(1);
        QCOMPARE(writesOf(expired, rawOf(expired, 0)), qint64(0));
        QCOMPARE(store.rawMessage(archived.id), rawOf(archived, 0));
        QCOMPARE(storedColumn(store, archived.id, QStringLiteral("href")), QLatin1Char('\'') + rescued + QLatin1Char('\''));
        const MessageItem replaced = photo(QStringLiteral("9104"), fresh);
        QVERIFY(writesOf(replaced, rawOf(replaced, 0)) > 0);
        QCOMPARE(storedColumn(store, archived.id, QStringLiteral("href")), QLatin1Char('\'') + fresh + QLatin1Char('\''));
    }

    void syncUndoAndPollRowsAreImported() {
        using Zalos::Core::Sync::MobileHistorySync;
        MobileHistorySync::BackupConversation conv;
        conv.plainId = "1001";
        MobileHistorySync::BackupRow undo;
        undo.globalMsgId = "9100";
        undo.cliMsgId = "c9100";
        undo.msgType = 36;
        undo.text = R"({"globalMsgId":"5001","cliMsgId":"c5001","deleteMsg":1})";
        undo.senderId = "1001";
        undo.ts = 1700000000000LL;
        MobileHistorySync::BackupRow poll;
        poll.globalMsgId = "9200";
        poll.cliMsgId = "c9200";
        poll.msgType = 26;
        poll.text = R"({"poll_id":77,"action":"create","params":{"question":"q"}})";
        poll.senderId = "1001";
        poll.ts = 1700000001000LL;
        MobileHistorySync::BackupRow brokenUndo = undo;
        brokenUndo.globalMsgId = "9300";
        brokenUndo.text = "{}";
        conv.rows << undo << poll << brokenUndo;
        int skipped = 0;
        QHash<QString, int> reasons;
        const QJsonArray out = MobileHistorySync::toMessages(conv, {{"1001", "9001"}}, "1111", "u-me-fixture", &skipped, 0, -1, &reasons);
        QCOMPARE(out.size(), 5);
        QCOMPARE(out.at(0).toObject().value("msgType").toString(), QStringLiteral("webchat"));
        QCOMPARE(out.at(0).toObject().value("msgId").toString(), QStringLiteral("5001"));
        QCOMPARE(out.at(1).toObject().value("msgType").toString(), QStringLiteral("chat.undo"));
        QCOMPARE(out.at(1).toObject().value("content").toObject().value("globalMsgId").toString(), QStringLiteral("5001"));
        QCOMPARE(out.at(2).toObject().value("msgType").toString(), QStringLiteral("group.poll"));
        QCOMPARE(out.at(2).toObject().value("content").toObject().value("poll_id").toInt(), 77);
        QCOMPARE(skipped, 0);
    }

    void testStoragePruneAndVoiceRecorder() {
        using Zalos::Core::Platform::StorageManager;
        QTemporaryDir dir;
        const QDateTime now = QDateTime::currentDateTime();
        auto make = [&](const QString& name, int kb, int daysOld) {
            QFile f(dir.path() + "/" + name);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(QByteArray(kb * 1024, 'x'));
            f.flush();
            QVERIFY(f.setFileTime(now.addDays(-daysOld), QFileDevice::FileModificationTime));
            f.close();
        };
        make("old", 10, 40);
        make("mid", 10, 5);
        make("new", 10, 0);
        const qint64 freed = StorageManager::pruneDirectory(dir.path(), 15 * 1024, 31LL * 24 * 3600 * 1000);
        QCOMPARE(freed, qint64(20 * 1024));
        QVERIFY(!QFile::exists(dir.path() + "/old"));
        QVERIFY(!QFile::exists(dir.path() + "/mid"));
        QVERIFY(QFile::exists(dir.path() + "/new"));
        StorageManager storage;
        const QVariantList usage = storage.usage();
        QCOMPARE(usage.size(), 6);
        for (const QVariant& v : usage) {
            const QVariantMap m = v.toMap();
            QCOMPARE(m.value("clearable").toBool(), m.value("key").toString() != "downloads");
        }
        QSignalSpy downloadsCleared(&storage, &StorageManager::usageChanged);
        storage.clear(QStringLiteral("downloads"));
        QTest::qWait(100);
        QCOMPARE(downloadsCleared.count(), 0);

        Zalos::Core::Media::VoiceRecorder recorder;
        if (recorder.available()) QSKIP("a microphone is present");
        QSignalSpy failed(&recorder, &Zalos::Core::Media::VoiceRecorder::failed);
        QVERIFY(!recorder.start());
        QVERIFY(!recorder.recording());
        QCOMPARE(failed.count(), 1);

        QTemporaryDir takes;
        const QString take = takes.path() + "/take.aac";
        QFile f(take);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray(2048, '\0'));
        f.close();
        ZaloClient client;
        client.selectConversation("u-voice", "Voice", "");
        client.sendVoiceMessage("u-voice", take, 3200);
        QCOMPARE(client.messageModel()->rowCount(), 1);
        const QModelIndex i = client.messageModel()->index(0);
        QCOMPARE(client.messageModel()->data(i, MessageModel::MessageTypeRole).toString(), QString("voice"));
        QCOMPARE(client.messageModel()->data(i, MessageModel::StatusRole).toString(), QString("failed"));
        QCOMPARE(client.messageModel()->data(i, MessageModel::ExtraRole).toMap().value("durationMs").toInt(), 3200);
    }

    void testSyncPromptStickersAndReactionList() {
        ZaloClient client;
        client.setMyUidForTesting("u-prompt-owner");
        if (client.offlineStore()) client.offlineStore()->bindOwner("u-prompt-owner");
        Zalos::Core::Models::ConversationItem emptyGroup;
        emptyGroup.id = QStringLiteral("g-prompt");
        emptyGroup.name = QStringLiteral("Fixture Prompt Group");
        emptyGroup.isGroup = true;
        client.conversationModel()->upsertConversation(emptyGroup);
        QSettings settings;
        settings.remove("mobileSync/neverAsk/u-prompt-owner");
        client.maybeOfferMobileSync();
        QVERIFY(!client.showSyncPrompt());
        client.setLoggedInForTesting(true);
        client.maybeOfferMobileSync();
        QVERIFY(client.showSyncPrompt());
        client.dismissSyncPrompt(false);
        QVERIFY(!client.showSyncPrompt());
        client.maybeOfferMobileSync();
        QVERIFY(!client.showSyncPrompt());
        client.dismissSyncPrompt(true);
        client.maybeOfferMobileSync();
        QVERIFY(!client.showSyncPrompt());
        settings.remove("mobileSync/neverAsk/u-prompt-owner");
        client.setLoggedInForTesting(false);

        const QVariantList reactions = client.reactionBoard()->options();
        QVERIFY(reactions.size() > 6);
        QSet<QString> emojis;
        for (const QVariant& v : reactions) emojis.insert(v.toMap().value("emoji").toString());
        QCOMPARE(emojis.size(), reactions.size());

        auto* session = client.apiClient()->session();
        const QString ts = QString::number(QDateTime::currentMSecsSinceEpoch());
        emit session->messagesReceived(QJsonArray{QJsonObject{{"msgId", "9301"}, {"uidFrom", "u-stk"}, {"idTo", "0"},
            {"msgType", "chat.sticker"}, {"content", QJsonObject{{"id", 12345}, {"catId", 10}, {"type", 7}}}, {"ts", ts}}},
            false, false);
        selectConversationSettled(client, "u-stk", "Sticker", "");
        QCOMPARE(client.messageModel()->rowCount(), 1);
        const QModelIndex i = client.messageModel()->index(0);
        QCOMPARE(client.messageModel()->data(i, MessageModel::MessageTypeRole).toString(), QString("sticker"));
        QVERIFY(client.messageModel()->data(i, MessageModel::MediaUrlRole).toString().isEmpty());
    }

    void testCorruptedStorageRecovery() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath("corrupted_offline.db");

        {
            QFile f(dbPath);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("CORRUPTED_GARBAGE_HEADER_NOT_SQLITE3_DATABASE_FILE_TEST");
            f.close();
        }

        ZaloOfflineStore store;
        const bool openResult = store.initializeDatabase(dbPath);
        if (!openResult) {
            QVERIFY(!store.isDatabaseOpen());
        }
    }

    void testSmartMobileSyncOfferLogic() {
        Zalos::Core::Network::ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-smart-sync"));
        if (client.offlineStore()) client.offlineStore()->bindOwner(QStringLiteral("u-smart-sync"));
        client.setLoggedInForTesting(true);
        QSettings settings;
        settings.remove(QStringLiteral("mobileSync/neverAsk/u-smart-sync"));

        QCOMPARE(client.shouldOfferMobileSync(), false);

        Zalos::Core::Models::ConversationItem emptyGroup;
        emptyGroup.id = QStringLiteral("g-empty");
        emptyGroup.name = QStringLiteral("Fixture Empty Group");
        emptyGroup.isGroup = true;
        client.conversationModel()->upsertConversation(emptyGroup);
        QCOMPARE(client.shouldOfferMobileSync(), true);

        emptyGroup.lastMessage = QStringLiteral("Hello");
        emptyGroup.lastTs = 1700000000000LL;
        client.conversationModel()->upsertConversation(emptyGroup);
        QCOMPARE(client.shouldOfferMobileSync(), true);
    }

    void testTypingIndicatorGroupAndHistory() {
        ZaloClient client;
        auto* session = client.apiClient()->session();

        ConversationItem grp;
        grp.id = QStringLiteral("grp-typing");
        grp.name = QStringLiteral("Team");
        grp.isGroup = true;
        grp.memberCount = 5;
        client.conversationModel()->setConversations({grp});
        client.selectConversation(grp.id, grp.name, "");

        QSignalSpy statusSpy(&client, &ZaloClient::conversationStatusChanged);
        emit session->typingReceived(grp.id, QStringLiteral("u-bob"), true);
        QCOMPARE(client.currentConversationIsTyping(), true);
        QVERIFY(statusSpy.count() >= 1);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QJsonObject oldMsg{{"msgId", "9001"}, {"uidFrom", "u-bob"}, {"idTo", grp.id},
                           {"msgType", "webchat"}, {"content", "old"}, {"ts", now - 60000}};
        emit session->messagesReceived(QJsonArray{oldMsg}, true, true);
        QCOMPARE(client.currentConversationIsTyping(), true);

        QJsonObject liveMsg{{"msgId", "9002"}, {"uidFrom", "u-bob"}, {"idTo", grp.id},
                            {"msgType", "webchat"}, {"content", "live"}, {"ts", now}};
        emit session->messagesReceived(QJsonArray{liveMsg}, true, false);
        QCOMPARE(client.currentConversationIsTyping(), false);
    }

    void testGroupImageThenTextViewedOnPhoneHistorySync() {
        ZaloClient parseClient;
        QCOMPARE(parseClient.apiClient()->session()->serviceUrls(QStringLiteral("group_cloud_message")),
                 QStringList{QStringLiteral("https://tt-group-cm.api.zaloapp.com")});
        const MessageItem stringPhoto = parseClient.toMessageItemForTesting(
            QJsonObject{{"msgId", "1998"},
                        {"uidFrom", "u-peer"},
                        {"idTo", "g-photo"},
                        {"msgType", "chat.photo"},
                        {"ts", "1730000000500"},
                        {"content", QStringLiteral("{\"normalUrl\":\"https://cdn.example/norm.jpg\","
                                                   "\"thumbUrl\":\"https://cdn.example/th.jpg\","
                                                   "\"description\":\"Ảnh nhóm\"}")}},
            true);
        QCOMPARE(stringPhoto.messageType(), QStringLiteral("image"));
        QCOMPARE(stringPhoto.mediaUrl(), QStringLiteral("https://cdn.example/th.jpg"));
        QCOMPARE(stringPhoto.href(), QStringLiteral("https://cdn.example/norm.jpg"));
        QCOMPARE(stringPhoto.text, QString::fromUtf8("Ảnh nhóm"));

        const MessageItem hdPlaceholder = parseClient.toMessageItemForTesting(
            QJsonObject{{"msgId", "1999"},
                        {"uidFrom", "u-peer"},
                        {"idTo", "g-photo"},
                        {"msgType", "chat.photo"},
                        {"ts", "1730000000700"},
                        {"content", QJsonObject{{"title", "[Photo]"},
                                                {"description", "https://cdn.example/desc-url"},
                                                {"hdUrl", "https://cdn.example/hd.jpg"}}}},
            true);
        QCOMPARE(hdPlaceholder.messageType(), QStringLiteral("image"));
        QCOMPARE(hdPlaceholder.mediaUrl(), QStringLiteral("https://cdn.example/hd.jpg"));
        QCOMPARE(hdPlaceholder.href(), QStringLiteral("https://cdn.example/hd.jpg"));
        QVERIFY(hdPlaceholder.text.isEmpty());

        {
            ZaloOfflineStore owner;
            owner.bindOwner("u-photo-rep");
            owner.clearCache();
            owner.bindOwner("u-photo-rep");
            MessageItem stale;
            stale.id = "2000";
            stale.senderId = "u-peer";
            stale.text = QString();
            stale.setMessageType(MessageType::Image);
            stale.ts = 1730000000800LL;
            const QJsonObject raw{
                {"msgId", "2000"},
                {"uidFrom", "u-peer"},
                {"idTo", "g-photo"},
                {"msgType", "chat.photo"},
                {"ts", "1730000000800"},
                {"content", QStringLiteral("{\"href\":\"https://cdn.example/full2000.jpg\","
                                           "\"thumb\":\"https://cdn.example/th2000.jpg\"}")}};
            QVERIFY(owner.saveMessage("g-photo", stale, raw, true));
            owner.setMetaValue("parse_version", "5");
        }
        {
            ZaloClient repClient;
            repClient.openOfflineCacheForTesting("u-photo-rep");
            auto* store = repClient.offlineStore();
            QTRY_COMPARE_WITH_TIMEOUT(store->metaValue("parse_version"), QString::number(kMessageParseVersion), 5000);
            const auto rows = store->loadMessages("g-photo");
            QCOMPARE(rows.size(), 1);
            QCOMPARE(rows.first().messageType(), QStringLiteral("image"));
            QCOMPARE(rows.first().mediaUrl(), QStringLiteral("https://cdn.example/th2000.jpg"));
            QCOMPARE(rows.first().href(), QStringLiteral("https://cdn.example/full2000.jpg"));
            store->clearCache();
        }

        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QStringList cmPaths;
        QStringList oldCursors;
        int oldCalls = 0;
        const QString keyB64 = QString::fromLatin1(QByteArray(32, 'C').toBase64());

        connect(&server, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                    const QByteArray raw = sock->readAll();
                    const int sp1 = raw.indexOf(' ');
                    const int sp2 = raw.indexOf(' ', sp1 + 1);
                    const QUrl url(QString::fromUtf8(raw.mid(sp1 + 1, sp2 - sp1 - 1)));
                    const QString path = url.path();
                    if (path.startsWith(QLatin1String("/api/cm/"))) cmPaths.append(path);

                    QJsonObject dataObj;
                    if (path == QLatin1String("/api/cm/getrecentv2")) {
                        dataObj = QJsonObject{
                            {"data", QJsonObject{{"groupMsgs", QJsonArray{}},
                                                 {"hasMore", 1},
                                                 {"isOld", 1},
                                                 {"lastMsgId", "2002"}}}};
                    } else if (path == QLatin1String("/api/cm/getoldv2")) {
                        ++oldCalls;
                        const QUrlQuery q(url.query(QUrl::FullyDecoded));
                        const QString enc = QUrl::fromPercentEncoding(
                            q.queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
                        bool decOk = false;
                        const QByteArray dec = Zalos::Core::Network::ZaloCrypto::decodeAES(keyB64, enc, &decOk);
                        if (decOk) {
                            oldCursors.append(
                                QJsonDocument::fromJson(dec).object().value("globalMsgId").toVariant().toString());
                        }
                        const QJsonObject img2001{
                            {"msgId", "2001"},
                            {"uidFrom", "u-peer"},
                            {"idTo", "g-img-sync"},
                            {"msgType", "chat.photo"},
                            {"ts", "1730000001000"},
                            {"content", QStringLiteral("{\"href\":\"https://cdn.example/full2001.jpg\","
                                                       "\"thumb\":\"https://cdn.example/th2001.jpg\"}")}};
                        const QJsonObject txt2002{
                            {"msgId", "2002"},
                            {"uidFrom", "u-peer"},
                            {"idTo", "g-img-sync"},
                            {"msgType", "webchat"},
                            {"ts", "1730000002000"},
                            {"content", "Đã xem ảnh"}};
                        const QJsonObject older2000{
                            {"msgId", "2000"},
                            {"uidFrom", "u-peer"},
                            {"idTo", "g-img-sync"},
                            {"msgType", "webchat"},
                            {"ts", "1730000000500"},
                            {"content", "Tin cũ hơn"}};
                        if (oldCalls == 1) {
                            dataObj = QJsonObject{{"groupMsgs", QJsonArray{img2001, txt2002}},
                                                  {"hasMore", 1},
                                                  {"isOld", 1},
                                                  {"lastMsgId", "2001"}};
                        } else {
                            dataObj = QJsonObject{{"groupMsgs", QJsonArray{older2000}},
                                                  {"hasMore", 0},
                                                  {"isOld", 1},
                                                  {"lastMsgId", "2000"}};
                        }
                    }

                    const QByteArray body = QJsonDocument(QJsonObject{{"error_code", 0}, {"data", dataObj}})
                                                .toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-img-sync"), QString::fromUtf8("Nhóm Ảnh"), {});
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", keyB64},
            {"zpw_service_map_v3", QJsonObject{{"group_cloud_message", QJsonArray{baseUrl}},
                                               {"conversation", QJsonArray{baseUrl}},
                                               {"group", QJsonArray{baseUrl}},
                                               {"profile", QJsonArray{baseUrl}}}}
        });

        client.setLoggedInForTesting(false);
        client.selectConversation(QStringLiteral("g-img-sync"), QString::fromUtf8("Nhóm Ảnh"), {});
        QCoreApplication::processEvents();
        QVERIFY(cmPaths.isEmpty());

        client.setLoggedInForTesting(true);
        client.selectConversation(QStringLiteral("g-img-sync"), QString::fromUtf8("Nhóm Ảnh"), {});
        QTRY_VERIFY_WITH_TIMEOUT(client.messageModel()->rowCount() == 2 && !client.isLoadingHistory(), 3000);

        QCOMPARE(cmPaths, (QStringList{QStringLiteral("/api/cm/getrecentv2"), QStringLiteral("/api/cm/getoldv2")}));
        QCOMPARE(oldCursors, QStringList{QStringLiteral("2002")});
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                 QStringLiteral("2001"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::MessageTypeRole).toString(),
                 QStringLiteral("image"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::MediaUrlRole).toString(),
                 QStringLiteral("https://cdn.example/th2001.jpg"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::HrefRole).toString(),
                 QStringLiteral("https://cdn.example/full2001.jpg"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(1), MessageModel::IdRole).toString(),
                 QStringLiteral("2002"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(1), MessageModel::TextRole).toString(),
                 QString::fromUtf8("Đã xem ảnh"));

        client.loadOlderMessages();
        QTRY_VERIFY_WITH_TIMEOUT(client.messageModel()->rowCount() == 3 && !client.isLoadingHistory(), 3000);
        QCOMPARE(oldCalls, 2);
        QCOMPARE(oldCursors.at(1), QStringLiteral("2001"));
        QCOMPARE(client.messageModel()->data(client.messageModel()->index(0), MessageModel::IdRole).toString(),
                 QStringLiteral("2000"));
        QVERIFY(client.historyExhausted());
    }

    void testGroupScrollUsesCacheWhenCloudHistoryFails() {
        {
            ZaloOfflineStore owner;
            owner.clearCache();
            owner.bindOwner("u-gcf-owner");
        }
        const QString keyB64 = QString::fromLatin1(QByteArray(32, 'E').toBase64());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        int cloudCalls = 0;
        QStringList oldCursors;
        connect(&server, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                    const QByteArray raw = sock->readAll();
                    const int sp1 = raw.indexOf(' ');
                    const int sp2 = raw.indexOf(' ', sp1 + 1);
                    const QUrl url(QString::fromUtf8(raw.mid(sp1 + 1, sp2 - sp1 - 1)));
                    QJsonObject payload{{"error_code", 604}, {"error_message", QStringLiteral("cloud err")}};
                    if (url.path().startsWith(QLatin1String("/api/cm/"))) ++cloudCalls;
                    if (url.path() == QLatin1String("/api/cm/getoldv2")) {
                        const QUrlQuery q(url.query(QUrl::FullyDecoded));
                        const QString enc = QUrl::fromPercentEncoding(
                            q.queryItemValue(QStringLiteral("params"), QUrl::FullyEncoded).toUtf8());
                        bool decOk = false;
                        const QByteArray dec = Zalos::Core::Network::ZaloCrypto::decodeAES(keyB64, enc, &decOk);
                        if (decOk) {
                            oldCursors.append(
                                QJsonDocument::fromJson(dec).object().value("globalMsgId").toVariant().toString());
                        }
                    }
                    const QByteArray body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        ZaloClient client;
        client.openOfflineCacheForTesting("u-gcf-owner");
        client.setMyUidForTesting(QStringLiteral("u-gcf-owner"));
        client.setGroupForTesting(QStringLiteral("g-gcf"), QStringLiteral("Group Cache"), {});
        const qint64 base = 1700000000000LL;
        QJsonArray history;
        for (int i = 0; i < 300; ++i) {
            const QString mid = QString::number(6000 + i);
            history.append(QJsonObject{{"msgId", mid}, {"cliMsgId", mid}, {"uidFrom", "u-gcf-peer"}, {"idTo", "g-gcf"},
                                       {"msgType", "webchat"}, {"content", QStringLiteral("fixture %1").arg(mid)},
                                       {"ts", QString::number(base + i * 1000)}});
        }
        emit client.historySyncForTesting()->messagesImported(history, true);

        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-gcf-owner"},
            {"zpw_enk", keyB64},
            {"zpw_service_map_v3", QJsonObject{{"group_cloud_message", QJsonArray{baseUrl}},
                                               {"group", QJsonArray{baseUrl}},
                                               {"conversation", QJsonArray{baseUrl}},
                                               {"profile", QJsonArray{baseUrl}}}}
        });
        client.setLoggedInForTesting(true);

        client.selectConversation(QStringLiteral("g-gcf"), QStringLiteral("Group Cache"), {});
        QTRY_VERIFY_WITH_TIMEOUT(cloudCalls >= 1 && !client.isLoadingHistory(), 3000);
        QCOMPARE(client.messageModel()->threadSize("g-gcf"), 200);

        for (int i = 0; i < 5 && client.messageModel()->threadSize("g-gcf") < 300; ++i) {
            client.loadOlderMessages();
            QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        }
        QCOMPARE(client.messageModel()->threadSize("g-gcf"), 300);
        QCOMPARE(oldCursors, QStringList{QStringLiteral("6100")});

        const int callsBefore = cloudCalls;
        client.loadOlderMessages();
        QTest::qWait(200);
        QCOMPARE(cloudCalls, callsBefore);
        QVERIFY(!client.isLoadingHistory());
        QVERIFY(!client.historyExhausted());
    }

    void testCloudHistoryFallbackAndExhaustedErrorCode() {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        QString mode = QStringLiteral("fallback");
        QStringList hitPaths;
        const QString keyB64 = QString::fromLatin1(QByteArray(32, 'D').toBase64());

        connect(&server, &QTcpServer::newConnection, this, [&]() {
            while (QTcpSocket* sock = server.nextPendingConnection()) {
                connect(sock, &QTcpSocket::readyRead, sock, [&, sock]() {
                    const QByteArray raw = sock->readAll();
                    const int sp1 = raw.indexOf(' ');
                    const int sp2 = raw.indexOf(' ', sp1 + 1);
                    const QString path = QUrl(QString::fromUtf8(raw.mid(sp1 + 1, sp2 - sp1 - 1))).path();
                    if (path.startsWith(QLatin1String("/api/cm/")) || path == QLatin1String("/api/group/history")) {
                        hitPaths.append(path);
                    }
                    QJsonObject payload{{"error_code", 0}, {"data", QJsonObject{}}};
                    if (path == QLatin1String("/api/cm/getrecentv2")) {
                        payload = QJsonObject{{"error_code", mode == QLatin1String("exhausted") ? -69 : -1},
                                              {"error_message", QStringLiteral("cloud err")}};
                    } else if (path == QLatin1String("/api/group/history")) {
                        const QJsonObject img3001{
                            {"msgId", "3001"},
                            {"uidFrom", "u-peer"},
                            {"idTo", "g-fallback"},
                            {"msgType", "chat.photo"},
                            {"ts", "1730000003000"},
                            {"content", QJsonObject{{"href", "https://cdn.example/full3001.jpg"},
                                                    {"thumb", "https://cdn.example/th3001.jpg"}}}};
                        payload = QJsonObject{{"error_code", 0},
                                              {"data", QJsonObject{{"groupMsgs", QJsonArray{img3001}}}}};
                    }
                    const QByteArray body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
                    sock->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
                                + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body);
                    sock->disconnectFromHost();
                });
                connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });

        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.setGroupForTesting(QStringLiteral("g-fallback"), QStringLiteral("Group Fallback"), {});
        client.setGroupForTesting(QStringLiteral("g-exhaust"), QStringLiteral("Group Exhaust"), {});
        const QString baseUrl = QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort());
        client.apiClient()->session()->setLoginInfoForTesting(QJsonObject{
            {"uid", "u-me"},
            {"zpw_enk", keyB64},
            {"zpw_service_map_v3", QJsonObject{{"group_cloud_message", QJsonArray{baseUrl}},
                                               {"group", QJsonArray{baseUrl}},
                                               {"conversation", QJsonArray{baseUrl}},
                                               {"profile", QJsonArray{baseUrl}}}}
        });
        client.setLoggedInForTesting(true);

        client.selectConversation(QStringLiteral("g-fallback"), QStringLiteral("Group Fallback"), {});
        QVERIFY(client.isLoadingHistory());
        QTRY_VERIFY_WITH_TIMEOUT(!client.isLoadingHistory(), 3000);
        QCOMPARE(hitPaths, QStringList{QStringLiteral("/api/cm/getrecentv2")});
        QCOMPARE(client.messageModel()->rowCount(), 0);
        QVERIFY(!client.historyExhausted());

        hitPaths.clear();
        mode = QStringLiteral("exhausted");
        client.selectConversation(QStringLiteral("g-exhaust"), QStringLiteral("Group Exhaust"), {});
        QTRY_VERIFY_WITH_TIMEOUT(client.historyExhausted() && !client.isLoadingHistory(), 3000);
        QCOMPARE(hitPaths, QStringList{QStringLiteral("/api/cm/getrecentv2")});
        QCOMPARE(client.messageModel()->rowCount(), 0);
    }

    void testTrayAvailabilityIsCached() {
        SystemTrayController tray;
        QSignalSpy changed(&tray, &SystemTrayController::availabilityChanged);
        QVERIFY(!tray.cachedAvailable());
        tray.seedAvailabilitySync();
        QVERIFY(!tray.cachedAvailable());
        QCOMPARE(changed.count(), 0);
        ZaloClient client;
        QVERIFY(!client.trayAvailable());
        const QMetaObject* meta = client.metaObject();
        const QMetaProperty prop = meta->property(meta->indexOfProperty("trayAvailable"));
        QCOMPARE(prop.notifySignal().name(), QByteArray("trayAvailableChanged"));
    }

    void testStorageUsageReadyAndVoiceClear() {
        QTemporaryDir cacheRoot;
        const QByteArray oldCache = qgetenv("XDG_CACHE_HOME");
        auto restoreCache = qScopeGuard([&] { if (oldCache.isEmpty()) qunsetenv("XDG_CACHE_HOME"); else qputenv("XDG_CACHE_HOME", oldCache); });
        qputenv("XDG_CACHE_HOME", cacheRoot.path().toUtf8());
        {
            StorageManager storage;
            const QVariantList expected = storage.usage();
            QSignalSpy ready(&storage, &StorageManager::usageReady);
            storage.refreshUsageAsync();
            QTRY_COMPARE_WITH_TIMEOUT(ready.count(), 1, 5000);
            const QVariantList got = ready.first().first().toList();
            QCOMPARE(int(got.size()), int(expected.size()));
            for (qsizetype i = 0; i < got.size(); ++i) {
                const QVariantMap a = got.at(i).toMap();
                const QVariantMap b = expected.at(i).toMap();
                QCOMPARE(a.value("key").toString(), b.value("key").toString());
                QVERIFY(a.contains("bytes") && a.contains("files") && a.contains("clearable") && a.contains("path"));
            }

            const QString voiceDir = StorageManager::directory(QStringLiteral("voice"));
            QDir().mkpath(voiceDir);
            QFile clip(voiceDir + QStringLiteral("/fixture-clip.aac"));
            QVERIFY(clip.open(QIODevice::WriteOnly));
            clip.write("fixture");
            clip.close();
            QSignalSpy cleared(&storage, &StorageManager::usageChanged);
            storage.clear(QStringLiteral("voice"));
            QTRY_COMPARE_WITH_TIMEOUT(cleared.count(), 1, 5000);
            QVERIFY(QDir(voiceDir).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty());
        }
    }

    void testReadPointSyncRunsUnderSteadyTraffic() {
        QCOMPARE(ReadState::kReadPointMaxWaitMs, qint64(15000));
        QCOMPARE(ReadState::kDefaultSyncDelayMs, 4000);
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("get-last-seen"))) return TestSupport::jsonEnvelope(0, QJsonObject{});
            return TestSupport::jsonEnvelope(1);
        });
        ZaloClient client;
        client.readState()->setSyncTimingsForTesting(120, 400);
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        ConversationItem peer;
        peer.id = QStringLiteral("u-rp-max");
        peer.name = QStringLiteral("Fixture Steady");
        client.conversationModel()->setConversations({peer});
        ZaloSession* session = client.apiClient()->session();

        emit session->realtimeStateChanged(true);
        for (int i = 0; i < 30 && api.count(QStringLiteral("get-last-seen")) == 0; ++i) {
            emit session->messagesReceived(QJsonArray{QJsonObject{
                {"msgId", QString::number(60000 + i)}, {"cliMsgId", QString::number(60000 + i)},
                {"uidFrom", "u-rp-max"}, {"idTo", "u-me"}, {"msgType", "webchat"},
                {"content", QStringLiteral("Fixture steady %1").arg(i)},
                {"ts", QString::number(QDateTime::currentMSecsSinceEpoch())}}}, false, false);
            QTest::qWait(40);
            if (i == 2) QCOMPARE(api.count(QStringLiteral("get-last-seen")), 0);
        }
        QVERIFY(api.count(QStringLiteral("get-last-seen")) > 0);
    }

    void testStorageManagerIncludesVideoCache() {
        using Zalos::Core::Platform::StorageManager;
        QTemporaryDir cacheRoot;
        const QByteArray oldCache = qgetenv("XDG_CACHE_HOME");
        qputenv("XDG_CACHE_HOME", cacheRoot.path().toUtf8());
        auto cleanupEnv = qScopeGuard([&]() {
            if (oldCache.isEmpty()) qunsetenv("XDG_CACHE_HOME");
            else qputenv("XDG_CACHE_HOME", oldCache);
        });

        const QVariant prevMaxAge = QSettings().value(QStringLiteral("storage/maxAgeDays"));
        auto restoreMaxAge = qScopeGuard([&]() {
            if (prevMaxAge.isValid()) QSettings().setValue(QStringLiteral("storage/maxAgeDays"), prevMaxAge);
            else QSettings().remove(QStringLiteral("storage/maxAgeDays"));
        });

        const QString videoDir = StorageManager::directory(QStringLiteral("videos"));
        QVERIFY(videoDir.endsWith(QStringLiteral("/videos")));
        QDir().mkpath(videoDir);
        QFile oldVid(videoDir + QStringLiteral("/old.mp4"));
        QVERIFY(oldVid.open(QIODevice::WriteOnly));
        oldVid.write(QByteArray(4096, 'v'));
        oldVid.flush();
        QVERIFY(oldVid.setFileTime(QDateTime::currentDateTime().addDays(-45), QFileDevice::FileModificationTime));
        oldVid.close();

        QFile freshVid(videoDir + QStringLiteral("/fresh.mp4"));
        QVERIFY(freshVid.open(QIODevice::WriteOnly));
        freshVid.write(QByteArray(2048, 'n'));
        freshVid.flush();
        freshVid.close();

        const QString gifDir = StorageManager::directory(QStringLiteral("gifs"));
        QVERIFY(gifDir.endsWith(QStringLiteral("/gifs")));
        QDir().mkpath(gifDir);
        const auto writeGif = [&gifDir](const QString& name, int daysOld) {
            QFile file(gifDir + name);
            if (!file.open(QIODevice::WriteOnly)) return;
            file.write(QByteArray(1024, 'g'));
            file.flush();
            file.setFileTime(QDateTime::currentDateTime().addDays(-daysOld), QFileDevice::FileModificationTime);
        };
        writeGif(QStringLiteral("/old.gif"), 45);
        writeGif(QStringLiteral("/fresh.gif"), 0);

        StorageManager storage;
        storage.setMaxAgeDays(31);
        const QVariantList stats = storage.usage();
        QCOMPARE(stats.size(), 6);
        bool foundVideos = false;
        for (const QVariant& item : stats) {
            const QVariantMap m = item.toMap();
            if (m.value(QStringLiteral("key")).toString() == QLatin1String("videos")) {
                foundVideos = true;
                QCOMPARE(m.value(QStringLiteral("files")).toInt(), 4);
                QCOMPARE(m.value(QStringLiteral("bytes")).toLongLong(), qint64(8192));
                QCOMPARE(m.value(QStringLiteral("clearable")).toBool(), true);
            }
        }
        QVERIFY(foundVideos);

        QCOMPARE(StorageManager::cacheLabel(QStringLiteral("videos"), true), QStringLiteral("Temporary videos and GIFs"));

        QSignalSpy pruned(&storage, &StorageManager::usageChanged);
        storage.pruneAsync();
        QTRY_COMPARE_WITH_TIMEOUT(pruned.count(), 1, 5000);
        QVERIFY(!QFile::exists(videoDir + QStringLiteral("/old.mp4")));
        QVERIFY(QFile::exists(videoDir + QStringLiteral("/fresh.mp4")));
        QVERIFY(!QFile::exists(gifDir + QStringLiteral("/old.gif")));
        QVERIFY(QFile::exists(gifDir + QStringLiteral("/fresh.gif")));

        QSignalSpy cleared(&storage, &StorageManager::usageChanged);
        storage.clear(QStringLiteral("videos"));
        QTRY_COMPARE_WITH_TIMEOUT(cleared.count(), 1, 5000);
        QVERIFY(QDir(videoDir).entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(QDir(gifDir).entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty());

        const QString avatarDir = StorageManager::directory(QStringLiteral("avatars"));
        const QVariant prevDlDir = QSettings().value(QStringLiteral("settings/downloadDir"));
        auto restoreDl = qScopeGuard([&]() {
            if (prevDlDir.isValid()) QSettings().setValue(QStringLiteral("settings/downloadDir"), prevDlDir);
            else QSettings().remove(QStringLiteral("settings/downloadDir"));
        });
        QDir().mkpath(avatarDir);
        QDir().mkpath(cacheRoot.path() + QStringLiteral("/dl"));
        QSettings().setValue(QStringLiteral("settings/downloadDir"), cacheRoot.path() + QStringLiteral("/dl"));
        QFile avFile(avatarDir + QStringLiteral("/a.img"));
        QVERIFY(avFile.open(QIODevice::WriteOnly));
        avFile.write("AV");
        avFile.close();
        QFile vFile(videoDir + QStringLiteral("/v.mp4"));
        QVERIFY(vFile.open(QIODevice::WriteOnly));
        vFile.write("VID");
        vFile.close();
        QFile dlFile(StorageManager::directory(QStringLiteral("downloads")) + QStringLiteral("/keep.txt"));
        QVERIFY(dlFile.open(QIODevice::WriteOnly));
        dlFile.write("KEEP");
        dlFile.close();

        storage.clearAllCaches();
        QTRY_COMPARE_WITH_TIMEOUT(cleared.count(), 2, 5000);
        QVERIFY(QDir(avatarDir).entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(QDir(videoDir).entryList(QDir::Files | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(QFile::exists(dlFile.fileName()));
    }

    void testMediaRekeyUsesMessageIndexes() {
        using Zalos::Core::Offline::MediaArchive;
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        QVERIFY(archive.bindAccount(QStringLiteral("u-rekey-plan")));

        {
            auto db = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            const QStringList statements = MediaArchive::rekeyStatements();
            QCOMPARE(statements.size(), 4);
            QStringList conversationScans;
            for (const QString& sql : statements) {
                Db::Query q(db);
                QVERIFY2(q.prepare(QStringLiteral("EXPLAIN QUERY PLAN ") + sql), qPrintable(q.lastErrorText()));
                q.bindValue(QStringLiteral(":new_id"), QStringLiteral("srv-1"));
                q.bindValue(QStringLiteral(":conv"), QStringLiteral("conv-1"));
                q.bindValue(QStringLiteral(":cli"), QStringLiteral("cli-1"));
                QVERIFY2(q.exec(), qPrintable(q.lastErrorText()));
                QStringList plan;
                while (q.next()) plan << q.textAt(3);
                const QString detail = plan.join(QStringLiteral(" | "));
                const bool usesMessageIndex = detail.contains(QStringLiteral("_msg ")) || detail.contains(QStringLiteral("_cli "));
                if (!usesMessageIndex) conversationScans << detail + QStringLiteral(" <- ") + sql;
            }
            QVERIFY2(conversationScans.isEmpty(), qPrintable(conversationScans.join(QLatin1Char('\n'))));

            Db::Query lookup(db);
            QVERIFY2(lookup.prepare(QStringLiteral("EXPLAIN QUERY PLAN ") + MediaArchive::rekeyLookupStatement()),
                     qPrintable(lookup.lastErrorText()));
            lookup.bindValue(QStringLiteral(":new_id"), QStringLiteral("srv-1"));
            lookup.bindValue(QStringLiteral(":conv"), QStringLiteral("conv-1"));
            lookup.bindValue(QStringLiteral(":cli"), QStringLiteral("cli-1"));
            QVERIFY2(lookup.exec(), qPrintable(lookup.lastErrorText()));
            QStringList searches;
            while (lookup.next()) {
                const QString step = lookup.textAt(3);
                QVERIFY2(!step.contains(QStringLiteral("SCAN media_")), qPrintable(step));
                if (step.contains(QStringLiteral("SEARCH media_"))) searches << step;
            }
            lookup.finish();
            QCOMPARE(searches.size(), 4);
            for (const QString& step : std::as_const(searches)) {
                QVERIFY2(step.contains(QStringLiteral("_msg ")) || step.contains(QStringLiteral("_cli ")), qPrintable(step));
            }

            Db::Query seed(db);
            QVERIFY(seed.prepare(QStringLiteral(
                "INSERT INTO media_items (url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path) "
                "VALUES (:h, :u, :m, :c, 'conv-1', 'photos', 'p.jpg');")));
            const QList<QStringList> rows{{QStringLiteral("h-zero"), QStringLiteral("0"), QStringLiteral("0")},
                                          {QStringLiteral("h-real"), QStringLiteral("cli-2"), QStringLiteral("cli-2")}};
            for (const QStringList& row : rows) {
                seed.bindValue(QStringLiteral(":h"), row.at(0));
                seed.bindValue(QStringLiteral(":u"), QStringLiteral("https://example.invalid/") + row.at(0));
                seed.bindValue(QStringLiteral(":m"), row.at(1));
                seed.bindValue(QStringLiteral(":c"), row.at(2));
                QVERIFY2(seed.exec(), qPrintable(seed.lastErrorText()));
            }
            archive.rekeyMessage(QStringLiteral("conv-1"), QStringLiteral("0"), QStringLiteral("srv-zero"));
            archive.rekeyMessage(QStringLiteral("conv-1"), QStringLiteral("cli-2"), QStringLiteral("srv-2"));
            Db::Query check(db);
            QVERIFY(check.exec(QStringLiteral("SELECT url_hash, msg_id FROM media_items ORDER BY url_hash;")));
            QHash<QString, QString> ids;
            while (check.next()) ids.insert(check.textAt(0), check.textAt(1));
            QCOMPARE(ids.value(QStringLiteral("h-zero")), QStringLiteral("0"));
            QCOMPARE(ids.value(QStringLiteral("h-real")), QStringLiteral("srv-2"));
        }
        archive.unbindAccount();
    }

    void testMediaRekeyMovesRowsOfEveryTable() {
        using Zalos::Core::Offline::MediaArchive;
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        QVERIFY(archive.bindAccount(QStringLiteral("u-rekey-tables")));
        {
            auto db = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            for (const char* sql : {
                     "INSERT INTO media_items (url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path) VALUES "
                     "('i-cli', 'https://example.invalid/1', 'old', 'k-1', 'conv-1', 'photos', 'p.jpg'), "
                     "('i-msg', 'https://example.invalid/2', 'k-2', '', 'conv-1', 'photos', 'p.jpg'), "
                     "('i-other', 'https://example.invalid/3', 'k-5', 'k-5', 'conv-2', 'photos', 'p.jpg');",
                     "INSERT INTO media_queue (url_hash, url, msg_id, cli_msg_id, conv_id, kind, state) VALUES "
                     "('q-cli', 'https://example.invalid/4', 'old', 'k-3', 'conv-1', 'photos', 'failed'), "
                     "('q-msg', 'https://example.invalid/5', 'k-4', '', 'conv-1', 'photos', 'failed');"}) {
                QVERIFY2(db.exec(QString::fromLatin1(sql)), qPrintable(db.lastErrorText()));
            }
            for (int i = 1; i <= 5; ++i) {
                archive.rekeyMessage(QStringLiteral("conv-1"), QStringLiteral("k-%1").arg(i), QStringLiteral("srv-%1").arg(i));
            }
            Db::Query check(db);
            QVERIFY(check.exec(QStringLiteral("SELECT url_hash, msg_id FROM media_items "
                                              "UNION ALL SELECT url_hash, msg_id FROM media_queue;")));
            QHash<QString, QString> ids;
            while (check.next()) ids.insert(check.textAt(0), check.textAt(1));
            QCOMPARE(ids.value(QStringLiteral("i-cli")), QStringLiteral("srv-1"));
            QCOMPARE(ids.value(QStringLiteral("i-msg")), QStringLiteral("srv-2"));
            QCOMPARE(ids.value(QStringLiteral("q-cli")), QStringLiteral("srv-3"));
            QCOMPARE(ids.value(QStringLiteral("q-msg")), QStringLiteral("srv-4"));
            QCOMPARE(ids.value(QStringLiteral("i-other")), QStringLiteral("k-5"));
        }
        archive.unbindAccount();
    }

    void testMediaQueuePickUsesOrderedIndex() {
        using Zalos::Core::Offline::MediaArchive;
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        QVERIFY(archive.bindAccount(QStringLiteral("u-pick-plan")));
        const QString dbPath = archive.indexDatabasePath();
        archive.unbindAccount();
        {
            auto db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            Db::Query legacy(db);
            QVERIFY2(legacy.exec(QStringLiteral("CREATE INDEX idx_media_queue_due ON media_queue(state, next_retry_ms, msg_ts);")),
                     qPrintable(legacy.lastErrorText()));
        }
        QVERIFY(archive.bindAccount(QStringLiteral("u-pick-plan")));

        {
            auto db = Db::Database::open(dbPath, Db::OpenMode::ReadWriteCreate);
            QVERIFY(db.isOpen());
            Db::Query legacy(db);
            QVERIFY(legacy.exec(QStringLiteral("SELECT COUNT(*) FROM sqlite_master WHERE name = 'idx_media_queue_due';")));
            QVERIFY(legacy.next());
            QCOMPARE(legacy.int64At(0), qint64(0));

            const QStringList kinds{QStringLiteral("'photos'"), QStringLiteral("'files'")};
            for (const int excluded : {0, 2}) {
                Db::Query plan(db);
                QVERIFY2(plan.prepare(QStringLiteral("EXPLAIN QUERY PLAN ") + MediaArchive::pickStatement(kinds, excluded)),
                         qPrintable(plan.lastErrorText()));
                plan.addBindValue(qint64(1000));
                for (int i = 0; i < excluded; ++i) plan.addBindValue(QStringLiteral("h-excluded-%1").arg(i));
                QVERIFY2(plan.exec(), qPrintable(plan.lastErrorText()));
                QStringList steps;
                while (plan.next()) steps << plan.textAt(3);
                const QString detail = steps.join(QStringLiteral(" | "));
                QVERIFY2(detail.contains(QStringLiteral("idx_media_queue_pick")), qPrintable(detail));
                QVERIFY2(!detail.contains(QStringLiteral("TEMP B-TREE")), qPrintable(detail));
            }

            Db::Query seed(db);
            QVERIFY(seed.prepare(QStringLiteral(
                "INSERT INTO media_queue (url_hash, url, msg_id, conv_id, kind, msg_ts, next_retry_ms) "
                "VALUES (:h, :u, :h, 'conv-1', 'photos', :ts, :retry);")));
            const QList<std::tuple<QString, qint64, qint64>> rows{
                {QStringLiteral("h-undated"), 0, 0}, {QStringLiteral("h-old"), 10, 0},
                {QStringLiteral("h-new"), 30, 0}, {QStringLiteral("h-mid"), 20, 0},
                {QStringLiteral("h-later"), 40, 5000}};
            for (const auto& [hash, ts, retry] : rows) {
                seed.bindValue(QStringLiteral(":h"), hash);
                seed.bindValue(QStringLiteral(":u"), QStringLiteral("https://example.invalid/") + hash);
                seed.bindValue(QStringLiteral(":ts"), ts);
                seed.bindValue(QStringLiteral(":retry"), retry);
                QVERIFY2(seed.exec(), qPrintable(seed.lastErrorText()));
            }
            QStringList picked;
            while (picked.size() < 5) {
                Db::Query pick(db);
                QVERIFY2(pick.prepare(MediaArchive::pickStatement(kinds, int(picked.size()))), qPrintable(pick.lastErrorText()));
                pick.addBindValue(qint64(1000));
                for (const QString& hash : std::as_const(picked)) pick.addBindValue(hash);
                QVERIFY2(pick.exec(), qPrintable(pick.lastErrorText()));
                if (!pick.next()) break;
                picked << pick.textAt(0);
            }
            QCOMPARE(picked, QStringList({QStringLiteral("h-new"), QStringLiteral("h-mid"), QStringLiteral("h-old"),
                                          QStringLiteral("h-undated")}));
        }
        archive.unbindAccount();
    }

    void testMediaLookupIsBoundedLru() {
        using Zalos::Core::Offline::MediaArchive;
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        QVERIFY(archive.bindAccount(QStringLiteral("u-lookup-lru")));
        const QDir accountDir = QFileInfo(archive.indexDatabasePath()).absoluteDir();
        const int total = MediaArchive::kLookupCacheEntries + 1000;
        const auto urlOf = [](int i) { return QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/lookup-%1.jpg").arg(i); };
        const auto relOf = [](int i) { return QStringLiteral("photos/lookup-%1.jpg").arg(i); };
        const auto seed = [&archive](const QList<QPair<QString, QString>>& rows) {
            {
                auto db = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWriteCreate);
                QVERIFY(db.isOpen());
                QVERIFY(db.transaction());
                Db::Query q(db);
                QVERIFY(q.prepare(QStringLiteral("INSERT INTO media_items (url_hash, url, msg_id, conv_id, kind, local_path) "
                                                 "VALUES (?, ?, ?, 'conv-lru', 'photos', ?);")));
                for (const auto& row : rows) {
                    q.addBindValue(MediaArchive::urlHashOf(row.first));
                    q.addBindValue(row.first);
                    q.addBindValue(QStringLiteral("m-") + MediaArchive::urlHashOf(row.first));
                    q.addBindValue(row.second);
                    QVERIFY2(q.exec(), qPrintable(q.lastErrorText()));
                }
                q.finish();
                QVERIFY(db.commit());
            }
        };
        QList<QPair<QString, QString>> rows;
        for (int i = 0; i < total; ++i) rows.append({urlOf(i), relOf(i)});
        seed(rows);
        for (int i : {0, 1, 5, total - 1}) {
            QFile f(accountDir.filePath(relOf(i)));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("x");
        }
        archive.unbindAccount();
        QVERIFY(archive.bindAccount(QStringLiteral("u-lookup-lru")));
        QCOMPARE(archive.lookupCacheCountForTesting(), 0);

        int reads = archive.lookupDbReadsForTesting();
        QCOMPARE(archive.localPathForUrl(urlOf(0)), accountDir.filePath(relOf(0)));
        QCOMPARE(archive.lookupDbReadsForTesting(), reads + 1);
        QCOMPARE(archive.localPathForUrl(urlOf(0)), accountDir.filePath(relOf(0)));
        QCOMPARE(archive.lookupDbReadsForTesting(), reads + 1);
        QVERIFY(archive.localPathForUrl(urlOf(2)).isEmpty());

        const QString unknown = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/unknown.jpg");
        reads = archive.lookupDbReadsForTesting();
        QVERIFY(archive.localPathForUrl(unknown).isEmpty());
        QVERIFY(archive.localPathForUrl(unknown).isEmpty());
        QCOMPARE(archive.lookupDbReadsForTesting(), reads + 1);

        for (int i = 0; i < total; ++i) archive.localPathForUrl(urlOf(i));
        QCOMPARE(archive.lookupCacheCountForTesting(), MediaArchive::kLookupCacheEntries);
        reads = archive.lookupDbReadsForTesting();
        QCOMPARE(archive.localPathForUrl(urlOf(total - 1)), accountDir.filePath(relOf(total - 1)));
        QCOMPARE(archive.lookupDbReadsForTesting(), reads);
        QCOMPARE(archive.localPathForUrl(urlOf(1)), accountDir.filePath(relOf(1)));
        QCOMPARE(archive.lookupDbReadsForTesting(), reads + 1);
        QCOMPARE(archive.lookupCacheCountForTesting(), MediaArchive::kLookupCacheEntries);

        QString fromWorker;
        std::unique_ptr<QThread> worker(QThread::create([&archive, &fromWorker, &urlOf]() {
            fromWorker = archive.localPathForUrl(urlOf(5));
        }));
        worker->start();
        QVERIFY(worker->wait(10000));
        QCOMPARE(fromWorker, accountDir.filePath(relOf(5)));
        QCOMPARE(archive.lookupDbReadsForTesting(), reads + 2);

        seed({{unknown, QStringLiteral("photos/unknown.jpg")}});
        {
            QFile f(accountDir.filePath(QStringLiteral("photos/unknown.jpg")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("x");
        }
        archive.beginBatch();
        archive.endBatch();
        QCOMPARE(archive.localPathForUrl(unknown), accountDir.filePath(QStringLiteral("photos/unknown.jpg")));

        archive.unbindAccount();
        QCOMPARE(archive.lookupCacheCountForTesting(), 0);
        QVERIFY(archive.localPathForUrl(urlOf(0)).isEmpty());
    }

    void testMessageDownloadUrlPolicy() {
        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Models::MessageModel;
        using Zalos::Core::Network::ZaloClient;
        using Zalos::Core::Offline::MediaArchive;

        QVERIFY(MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/a.pdf"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://fixture.example.invalid/a.pdf"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://notzdn.vn/a.pdf"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://zdn.vn.example.invalid/a.pdf"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("file:///fixture/a.pdf"))));
        for (const QString& domain : {QStringLiteral("dlfl.vn"), QStringLiteral("dlfl.me"), QStringLiteral("dlfl.info"),
                                      QStringLiteral("flchat.vn"), QStringLiteral("pchat.vn"), QStringLiteral("mdchat.me")}) {
            const auto allowed = [](const QString& url) { return MediaArchive::isAllowedCdnUrl(QUrl(url)); };
            QVERIFY(allowed(QStringLiteral("https://%1/fixture/a.pdf").arg(domain)));
            QVERIFY(allowed(QStringLiteral("https://f1.file.%1/fixture/a.pdf").arg(domain)));
            QVERIFY(!allowed(QStringLiteral("http://f1.file.%1/fixture/a.pdf").arg(domain)));
            QVERIFY(!allowed(QStringLiteral("https://not%1/fixture/a.pdf").arg(domain)));
            QVERIFY(!allowed(QStringLiteral("https://%1.example.invalid/fixture/a.pdf").arg(domain)));
            QVERIFY(Zalos::Core::isBareMediaUrl(QStringLiteral("f1.file.") + domain));
        }

        QTemporaryDir root;
        QVERIFY(root.isValid());
        QVERIFY(QDir().mkpath(root.path() + QStringLiteral("/archive")));
        QVERIFY(QDir().mkpath(root.path() + QStringLiteral("/archive2")));
        const auto touch = [](const QString& path) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write("fixture") == 7;
        };
        QVERIFY(touch(root.path() + QStringLiteral("/archive/item.bin")));
        QVERIFY(touch(root.path() + QStringLiteral("/archive2/item.bin")));
        QVERIFY(touch(root.path() + QStringLiteral("/outside.bin")));
        const QStringList roots{root.path() + QStringLiteral("/archive"), QString()};
        QVERIFY(FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/archive/item.bin"), roots));
        QVERIFY(!FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/archive2/item.bin"), roots));
        QVERIFY(!FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/outside.bin"), roots));
        QVERIFY(!FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/archive/missing.bin"), roots));
        QVERIFY(!FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/archive/../outside.bin"), roots));
        QVERIFY(!FileTransfers::pathWithinRoots(root.path() + QStringLiteral("/archive/item.bin"), QStringList()));

        MessageModel model;
        MessageItem echo;
        echo.id = QStringLiteral("local-fixture-1");
        echo.setMediaUrl(QStringLiteral("file:///fixture/local-photo.png"));
        MessageItem remote;
        remote.id = QStringLiteral("fixture-2");
        remote.setMediaUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/photo.jpg"));
        model.mergeMessages(QStringLiteral("c-fixture"), {echo, remote});
        QVERIFY(model.hasLocalEchoMediaUrl(QStringLiteral("file:///fixture/local-photo.png")));
        QVERIFY(!model.hasLocalEchoMediaUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/photo.jpg")));
        QVERIFY(!model.hasLocalEchoMediaUrl(QStringLiteral("file:///fixture/other.png")));
        QVERIFY(!model.hasLocalEchoMediaUrl(QString()));
    }

    void testMediaRedirectHopPolicy() {
        using Zalos::Core::Offline::MediaArchive;
        const auto hop = [](const char* url) { return MediaArchive::isAllowedRedirectHop(QUrl(QString::fromLatin1(url))); };
        const auto first = [](const char* url) { return MediaArchive::isAllowedCdnUrl(QUrl(QString::fromLatin1(url))); };
        for (const char* url : {"https://cdn.fixture.example/a.pdf", "https://cdn.fixture.example:443/a.pdf", "https://8.8.8.8/a.pdf"}) {
            QVERIFY2(hop(url), url);
            QVERIFY2(!first(url), url);
        }
        QVERIFY(hop("https://f1.flchat.vn/a.pdf"));
        for (const char* url : {"http://cdn.fixture.example/a.pdf", "http://f1.flchat.vn/a.pdf", "ftp://cdn.fixture.example/a.pdf",
                                "file:///fixture/a.pdf", "https://user@cdn.fixture.example/a.pdf",
                                "https://user:pass@f1.flchat.vn/a.pdf", "https://cdn.fixture.example:8443/a.pdf",
                                "https://127.0.0.1/a.pdf", "https://10.0.0.8/a.pdf", "https://192.168.1.1/a.pdf",
                                "https://169.254.169.254/a.pdf", "https://[::1]/a.pdf", "https://localhost/a.pdf",
                                "https://printer.local/a.pdf", "https://nas/a.pdf", "https://f1.flchat.vn/renewmedia/1",
                                "https://cdn.fixture.example/renewMedia/1", "http://127.0.0.1/a.pdf"}) {
            QVERIFY2(!hop(url), url);
        }
        QVERIFY(MediaArchive::isAllowedRedirectHop(QUrl(QStringLiteral("http://127.0.0.1:8080/a.pdf")), true));
        QVERIFY(!MediaArchive::isAllowedRedirectHop(QUrl(QStringLiteral("http://10.0.0.8/a.pdf")), true));
    }

    void testJpegVariantOfPhotoUrl() {
        using Zalos::Core::UrlPolicy;
        QCOMPARE(UrlPolicy::jpegVariant(QStringLiteral("https://f9-zpcloud.zdn.vn/jxl/12/ab.jxl")),
                 QStringLiteral("https://f9-zpcloud.zdn.vn/jpg/12/ab.jpg"));
        QCOMPARE(UrlPolicy::jpegVariant(QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jxl/ab.jxl?jxlstatus=1")),
                 QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jpg/ab.jpg"));
        QCOMPARE(UrlPolicy::jpegVariant(QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jxl/ab.jxl?jxlstatus=1&k=v%2B1")),
                 QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jpg/ab.jpg?k=v%2B1"));
        for (const char* url : {"https://f9-zpcloud.zdn.vn/gr/jxl/ab.jxl?e2esession=1", "https://f9-zpcloud.zdn.vn/jpg/ab.jpg",
                                "https://f9-zpcloud.zdn.vn/other/ab.jxl", "file:///fixture/jxl/ab.jxl", ""}) {
            QVERIFY2(UrlPolicy::jpegVariant(QString::fromLatin1(url)).isEmpty(), url);
        }
    }

    void testPhotoFileMatchesItsSuffix() {
        QTemporaryDir dir;
        const auto at = [&dir](const char* name) { return dir.filePath(QString::fromLatin1(name)); };
        QVERIFY(writeFixture(at("plain.jpg"), encodedFixture("PNG", Qt::green)));
        QCOMPARE(MediaUtils::matchPhotoToSuffix(at("plain.jpg")), at("plain.jpg"));
        QCOMPARE(MediaUtils::imageFormatOf(at("plain.jpg")), QByteArray("jpeg"));

        const QByteArray png = encodedFixture("PNG", Qt::green);
        QVERIFY(writeFixture(at("same.png"), png));
        QCOMPARE(MediaUtils::matchPhotoToSuffix(at("same.png")), at("same.png"));
        QFile same(at("same.png"));
        QVERIFY(same.open(QIODevice::ReadOnly));
        QCOMPARE(same.readAll(), png);

        const QByteArray gif = QByteArray::fromBase64("R0lGODlhAQABAIAAAP///wAAACwAAAAAAQABAAACAkQBADs=");
        QVERIFY(writeFixture(at("moving.jpg"), gif));
        QCOMPARE(MediaUtils::matchPhotoToSuffix(at("moving.jpg")), at("moving.gif"));
        QVERIFY(!QFileInfo::exists(at("moving.jpg")));

        QImage clear(4, 4, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        QVERIFY(clear.save(at("clear.png")));
        QVERIFY(MediaUtils::transcodeImage(at("clear.png"), at("clear.jpg")));
        QVERIFY(QImage(at("clear.jpg")).pixelColor(1, 1).lightness() > 250);

        QVERIFY(writeFixture(at("broken.jpg"), QByteArray::fromHex("ff0a0000")));
        QCOMPARE(MediaUtils::matchPhotoToSuffix(at("broken.jpg")), at("broken.jxl"));

        if (!MediaUtils::isJxlSupported()) QSKIP("no JPEG XL reader in this Qt");
        for (const char* name : {"photo.jpg", "photo.png"}) {
            QVERIFY(writeFixture(at(name), jxlFixture()));
            QCOMPARE(MediaUtils::imageFormatOf(at(name)), QByteArray("jxl"));
            QCOMPARE(MediaUtils::matchPhotoToSuffix(at(name)), at(name));
            QCOMPARE(MediaUtils::imageFormatOf(at(name)), QByteArray(name).endsWith("png") ? QByteArray("png") : QByteArray("jpeg"));
            const QImage image(at(name));
            QCOMPARE(image.size(), QSize(16, 8));
            QVERIFY(qAbs(image.pixelColor(8, 4).red() - 200) < 6);
        }
        QVERIFY(writeFixture(at("raw.jxl"), jxlFixture()));
        QCOMPARE(MediaUtils::matchPhotoToSuffix(at("raw.jxl")), at("raw.jxl"));
        QCOMPARE(MediaUtils::imageFormatOf(at("raw.jxl")), QByteArray("jxl"));
    }

    void testSavePhotoPrefersServerJpegThenDecodes() {
        if (!MediaUtils::isJxlSupported()) QSKIP("no JPEG XL reader in this Qt");
        ZaloClient client;
        PhotoArchiveFixture archive(client);
        QTemporaryDir out;
        const QString url = QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jxl/fixture-a.jxl?jxlstatus=1");
        QCOMPARE(QFileInfo(QUrl(client.mediaSaver()->photoSaveUrl(url)).toLocalFile()).fileName(), QStringLiteral("fixture-a.jpg"));
        QCOMPARE(QFileInfo(QUrl(client.mediaSaver()->mediaSaveUrl(url)).toLocalFile()).fileName(), QStringLiteral("fixture-a.jxl"));
        const QByteArray serverJpeg = encodedFixture("JPG", Qt::blue);
        QVERIFY(archive.add(url, jxlFixture()));
        QVERIFY(archive.add(QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jpg/fixture-a.jpg"), serverJpeg));

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.mediaSaver()->savePhoto(url, QUrl::fromLocalFile(out.filePath("a.jpg")).toString());
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 1, 5000);
        QFile saved(out.filePath("a.jpg"));
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), serverJpeg);

        const QString second = QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jxl/fixture-b.jxl");
        QVERIFY(archive.add(second, jxlFixture()));
        QVERIFY(archive.add(QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jpg/fixture-b.jpg"), QByteArray("not a picture")));
        client.mediaSaver()->savePhoto(second, QUrl::fromLocalFile(out.filePath("b.jpg")).toString());
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 2, 5000);
        QCOMPARE(MediaUtils::imageFormatOf(out.filePath("b.jpg")), QByteArray("jpeg"));
        QVERIFY(QImage(out.filePath("b.jpg")).pixelColor(8, 4).red() > 190);

        client.mediaSaver()->savePhoto(url, QUrl::fromLocalFile(out.filePath("c.png")).toString());
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 3, 5000);
        QCOMPARE(MediaUtils::imageFormatOf(out.filePath("c.png")), QByteArray("png"));

        client.mediaSaver()->saveMedia(url, QUrl::fromLocalFile(out.filePath("d.jxl")).toString());
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 4, 5000);
        QFile raw(out.filePath("d.jxl"));
        QVERIFY(raw.open(QIODevice::ReadOnly));
        QCOMPARE(raw.readAll(), jxlFixture());
    }

    void testSaveAlbumIntoNumberedFolder() {
        using Zalos::Core::Models::MessageItem;
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        PhotoArchiveFixture archive(client);
        QTemporaryDir downloads;
        client.files()->setDirectory(QUrl::fromLocalFile(downloads.path()).toString());
        const auto restore = qScopeGuard([&client]() { client.files()->setDirectory(QString()); });
        client.selectConversation(QStringLiteral("u-album-fixture"), QStringLiteral("../Fixture: Album"), QString());

        QVector<MessageItem> photos;
        for (int i = 0; i < 4; ++i) {
            MessageItem photo;
            photo.id = QStringLiteral("81%1").arg(i);
            photo.senderId = QStringLiteral("u-album-fixture");
            photo.setMessageType(MessageType::Image);
            const QString albumPhotoUrl = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/album-%1.png").arg(i);
            photo.setMediaUrl(albumPhotoUrl);
            photo.setHref(albumPhotoUrl);
            photo.ts = 1700000000000LL + i * 1000;
            photo.insertExtra(QStringLiteral("groupLayoutId"), i < 3 ? QStringLiteral("L1") : QStringLiteral("L2"));
            if (i == 1) photo.text = QStringLiteral("Fixture caption");
            if (i != 2) QVERIFY(archive.add(photo.href(), encodedFixture("PNG", QColor(10 * i, 0, 0))));
            photos.append(photo);
        }
        const QString blockedPhotoUrl = QStringLiteral("https://fixture.example.invalid/blocked.png");
        photos[2].setMediaUrl(blockedPhotoUrl);
        photos[2].setHref(blockedPhotoUrl);
        client.messageModel()->mergeMessages(QStringLiteral("u-album-fixture"), photos);
        QCOMPARE(client.messageModel()->albumUrls(QStringLiteral("811")).size(), 3);
        QCOMPARE(client.messageModel()->albumUrls(QStringLiteral("813")).size(), 1);
        QVERIFY(client.messageModel()->albumUrls(QStringLiteral("missing")).isEmpty());
        QCOMPARE(client.chatController()->menuInfoFor(QStringLiteral("811")).value(QStringLiteral("albumCount")).toInt(), 3);

        QSignalSpy notices(&client, &ZaloClient::notice);
        client.mediaSaver()->saveAlbum(QStringLiteral("811"));
        client.mediaSaver()->saveAlbum(QStringLiteral("811"));
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 3, 5000);
        QVERIFY(notices.at(2).first().toString().startsWith(QStringLiteral("Đã lưu 2/3 ảnh vào ")));
        const QFileInfoList folders = QDir(downloads.path()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCOMPARE(folders.size(), 1);
        QVERIFY2(folders.first().fileName().startsWith(QStringLiteral("_Fixture_ Album ")), qPrintable(folders.first().fileName()));
        QCOMPARE(QDir(folders.first().filePath()).entryList(QDir::Files, QDir::Name),
                 QStringList({QStringLiteral("01.png"), QStringLiteral("02.png")}));

        client.mediaSaver()->saveBatch({QVariantMap{{"url", photos[2].href()}}});
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 5, 5000);
        QVERIFY(notices.last().first().toString().startsWith(QStringLiteral("Không lưu được ảnh nào")));
        QCOMPARE(QDir(downloads.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 1);
    }

    void testSaveSelectedMessagesKeepsFileNames() {
        using Zalos::Core::Models::MessageItem;
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("vi"));
        PhotoArchiveFixture archive(client);
        QTemporaryDir downloads;
        client.files()->setDirectory(QUrl::fromLocalFile(downloads.path()).toString());
        const auto restore = qScopeGuard([&client]() { client.files()->setDirectory(QString()); });
        client.selectConversation(QStringLiteral("u-pick-fixture"), QStringLiteral("Fixture Picks"), QString());

        const auto add = [&](const QString& id, const QString& type, const QString& text, const QString& url) {
            MessageItem m;
            m.id = id;
            m.senderId = QStringLiteral("u-pick-fixture");
            m.setMessageType(type);
            m.text = text;
            m.setHref(url);
            m.setMediaUrl(type == QLatin1String("image") ? url : QString());
            m.ts = 1700000000000LL + id.toLongLong() * 1000;
            return m;
        };
        const QString base = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/");
        QVector<MessageItem> items{
            add(QStringLiteral("901"), QStringLiteral("text"), QStringLiteral("Fixture text"), QString()),
            add(QStringLiteral("902"), QStringLiteral("image"), QString(), base + QStringLiteral("pick-photo.png")),
            add(QStringLiteral("903"), QStringLiteral("file"), QStringLiteral("report.pdf"), base + QStringLiteral("pick-a.pdf")),
            add(QStringLiteral("904"), QStringLiteral("file"), QStringLiteral("report.pdf"), base + QStringLiteral("pick-b.pdf")),
            add(QStringLiteral("905"), QStringLiteral("file"), QStringLiteral("../../escape.pdf"), base + QStringLiteral("pick-c.pdf")),
            add(QStringLiteral("906"), QStringLiteral("file"), QStringLiteral("not-picked.pdf"), base + QStringLiteral("pick-d.pdf")),
            add(QStringLiteral("907"), QStringLiteral("file"), QStringLiteral("recalled.pdf"), base + QStringLiteral("pick-e.pdf"))};
        items.last().isRecalled = true;
        for (int i = 1; i < items.size(); ++i) QVERIFY(archive.add(items.at(i).href(), encodedFixture("PNG", QColor(10 * i, 0, 0))));
        client.messageModel()->mergeMessages(QStringLiteral("u-pick-fixture"), items);

        QSignalSpy notices(&client, &ZaloClient::notice);
        QVERIFY(!client.mediaSaver()->saveMessages({QStringLiteral("901")}));
        QCOMPARE(notices.count(), 1);
        QVERIFY(QDir(downloads.path()).isEmpty());

        const QStringList picked{QStringLiteral("905"), QStringLiteral("901"), QStringLiteral("902"), QStringLiteral("903"),
                                 QStringLiteral("904"), QStringLiteral("907")};
        QVERIFY(client.mediaSaver()->saveMessages(picked));
        QVERIFY(!client.mediaSaver()->saveMessages(picked));
        QTRY_VERIFY_WITH_TIMEOUT(notices.last().first().toString().startsWith(QStringLiteral("Đã lưu 4 mục vào ")), 5000);
        const QFileInfoList folders = QDir(downloads.path()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        QCOMPARE(folders.size(), 1);
        const QStringList saved = QDir(folders.first().filePath()).entryList(QDir::Files | QDir::Hidden, QDir::Name);
        QCOMPARE(saved.size(), 4);
        QVERIFY(saved.contains(QStringLiteral("01.png")));
        QVERIFY(saved.contains(QStringLiteral("report.pdf")));
        QCOMPARE(int(std::ranges::count_if(saved, [](const QString& name) { return name.startsWith(QStringLiteral("report")); })), 2);
        QCOMPARE(int(std::ranges::count_if(saved, [](const QString& name) { return name.endsWith(QStringLiteral("escape.pdf")); })), 1);
        QVERIFY(!QFileInfo::exists(QDir(downloads.path()).filePath(QStringLiteral("escape.pdf"))));
    }

    void testAlbumWithoutLayoutIdFollowsVisibleGrid() {
        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Models::MessageModel;
        MessageModel model;
        model.loadConversation(QStringLiteral("c-grid"));
        QVector<MessageItem> photos;
        for (int i = 0; i < 20; ++i) {
            MessageItem photo;
            photo.id = QStringLiteral("82%1").arg(i, 2, 10, QLatin1Char('0'));
            photo.senderId = QStringLiteral("u-grid");
            photo.setMessageType(MessageType::Image);
            photo.setMediaUrl(QStringLiteral("https://example.invalid/%1.jpg").arg(i));
            photo.ts = 1700000000000LL + i * 1000;
            photos.append(photo);
        }
        model.mergeMessages(QStringLiteral("c-grid"), photos);
        QCOMPARE(model.albumUrls(QStringLiteral("8205")).size(), 16);
        QCOMPARE(model.albumUrls(QStringLiteral("8218")).size(), 4);
        QCOMPARE(model.albumUrls(QStringLiteral("8218")).first(), QStringLiteral("https://example.invalid/16.jpg"));
    }

    void testForwardAlbumGathersWholeRun() {
        using Zalos::Core::Models::MessageItem;
        ZaloClient client;
        client.selectConversation(QStringLiteral("u-fwd-album"), QStringLiteral("Fixture Album"), QString());
        QVector<MessageItem> photos;
        for (int i = 0; i < 4; ++i) {
            MessageItem photo;
            photo.id = QStringLiteral("84%1").arg(i);
            photo.senderId = QStringLiteral("u-fwd-album");
            photo.setMessageType(MessageType::Image);
            photo.setMediaUrl(QStringLiteral("https://example.invalid/fwd-%1.jpg").arg(i));
            photo.ts = 1700000000000LL + i * 1000;
            photo.insertExtra(QStringLiteral("groupLayoutId"), i < 3 ? QStringLiteral("L1") : QStringLiteral("L2"));
            photos.append(photo);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-fwd-album"), photos);
        QCOMPARE(client.messageModel()->albumIds(QStringLiteral("841")),
                 QStringList({QStringLiteral("840"), QStringLiteral("841"), QStringLiteral("842")}));

        client.openForwardAlbum(QStringLiteral("841"));
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("messages"));
        QCOMPARE(client.ui()->forwardSourceMsgIds(),
                 QStringList({QStringLiteral("840"), QStringLiteral("841"), QStringLiteral("842")}));
        client.ui()->closeForwardModal();

        client.openForwardAlbum(QStringLiteral("843"), QStringLiteral("Fixture"));
        QCOMPARE(client.ui()->forwardMode(), QStringLiteral("message"));
        QCOMPARE(client.ui()->forwardSourceMsgId(), QStringLiteral("843"));
        client.ui()->closeForwardModal();

        client.selectConversation(QStringLiteral("u-fwd-mixed"), QStringLiteral("Fixture Mixed"), QString());
        QVector<MessageItem> mixed;
        for (int i = 0; i < 3; ++i) {
            MessageItem item;
            item.id = QStringLiteral("85%1").arg(i);
            item.senderId = QStringLiteral("u-fwd-mixed");
            item.setMessageType(i < 2 ? MessageType::Image : MessageType::Sticker);
            item.setMediaUrl(QStringLiteral("https://example.invalid/mixed-%1.png").arg(i));
            item.ts = 1700000000000LL + i * 1000;
            mixed.append(item);
        }
        client.messageModel()->mergeMessages(QStringLiteral("u-fwd-mixed"), mixed);
        QCOMPARE(client.messageModel()->albumIds(QStringLiteral("850")),
                 QStringList({QStringLiteral("850"), QStringLiteral("851")}));
        QVERIFY(client.messageModel()->albumIds(QStringLiteral("852")).isEmpty());
        client.openForwardAlbum(QStringLiteral("850"));
        QCOMPARE(client.ui()->forwardSourceMsgIds(),
                 QStringList({QStringLiteral("850"), QStringLiteral("851")}));
        client.ui()->closeForwardModal();
    }

    void testPhotoCaptionKeepsGroupMentions() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("photo_original/upload"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"photoId", "p-caption"}, {"normalUrl", "https://f9-zpcloud.zdn.vn/fixture/caption.png"},
                    {"hdUrl", "https://f9-zpcloud.zdn.vn/fixture/caption-hd.png"},
                    {"thumbUrl", "https://f9-zpcloud.zdn.vn/fixture/caption-thumb.png"}});
            }
            return TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", "9100"}});
        });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QJsonObject sent;
        client.apiClient()->session()->setApiPostObserverForTesting([&sent](const QString& path, const QJsonObject& params) {
            if (path.contains(QStringLiteral("photo_original/send"))) sent = params;
        });
        client.setGroupForTesting(QStringLiteral("g-caption"), QStringLiteral("Fixture Group"), QString());
        client.selectConversation(QStringLiteral("g-caption"), QStringLiteral("Fixture Group"), QString());
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("caption.png"));
        QVERIFY(writeFixture(path, encodedFixture("PNG", Qt::red)));

        const QVariantList mentions{QVariantMap{{"uid", "u-peer"}, {"pos", 2}, {"len", 8}}};
        QTextDocument doc(QStringLiteral("  @Fixture hello "));
        client.composer()->attachDocument(&doc);
        client.composer()->setMentions(mentions);
        QVERIFY(client.chatController()->submitComposer(doc.toPlainText(), {QUrl::fromLocalFile(path).toString()}));
        client.composer()->attachDocument(nullptr);
        const auto& thread = client.messageModel()->threadOf(QStringLiteral("g-caption"));
        QVERIFY(!thread.isEmpty());
        QCOMPARE(thread.last().text, QStringLiteral("@Fixture hello"));
        QCOMPARE(thread.last().mentions().size(), 1);
        QCOMPARE(thread.last().mentions().first().uid, QStringLiteral("u-peer"));
        QCOMPARE(thread.last().mentions().first().pos, 0);

        QTRY_VERIFY_WITH_TIMEOUT(!sent.isEmpty(), 5000);
        QCOMPARE(sent.value("desc").toString(), QStringLiteral("@Fixture hello"));
        const QJsonArray wire = QJsonDocument::fromJson(sent.value("mentionInfo").toString().toUtf8()).array();
        QCOMPARE(wire.size(), 1);
        QCOMPARE(wire.first().toObject().value("uid").toString(), QStringLiteral("u-peer"));
        QCOMPARE(wire.first().toObject().value("pos").toInt(), 0);
        QCOMPARE(wire.first().toObject().value("len").toInt(), 8);
        QCOMPARE(wire.first().toObject().value("type").toInt(), 0);
    }

    void testStyledTextWithOnePhotoKeepsItsFormatting() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& r) {
            if (r.target.contains(QStringLiteral("photo_original/upload"))) {
                return TestSupport::jsonEnvelope(0, QJsonObject{
                    {"photoId", "p-styled"}, {"normalUrl", "https://f9-zpcloud.zdn.vn/fixture/styled.png"},
                    {"hdUrl", "https://f9-zpcloud.zdn.vn/fixture/styled-hd.png"},
                    {"thumbUrl", "https://f9-zpcloud.zdn.vn/fixture/styled-thumb.png"}});
            }
            const bool photo = r.target.contains(QStringLiteral("photo_original/send"));
            return TestSupport::jsonEnvelope(0, QJsonObject{{"msgId", photo ? "9202" : "9201"}});
        });
        const QString group = QStringLiteral("g-styled");
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        QJsonObject sentText;
        QJsonObject sentPhoto;
        client.apiClient()->session()->setApiPostObserverForTesting([&](const QString& path, const QJsonObject& params) {
            if (path.contains(QStringLiteral("/api/group/quote"))) sentText = params;
            if (path.contains(QStringLiteral("photo_original/send"))) sentPhoto = params;
        });
        client.setGroupForTesting(group, QStringLiteral("Fixture Group"), QString());
        client.selectConversation(group, QStringLiteral("Fixture Group"), QString());
        MessageItem asked;
        asked.id = QStringLiteral("9200");
        asked.senderId = QStringLiteral("u-peer");
        asked.senderName = QStringLiteral("Fixture Peer");
        asked.text = QStringLiteral("fixture question");
        asked.ts = 1700000000000LL;
        client.messageModel()->mergeMessages(group, {asked});
        client.insertRawMessageForTesting(group, asked.id, QJsonObject{
            {"msgId", asked.id}, {"cliMsgId", "9200"}, {"uidFrom", "u-peer"}, {"idTo", group}, {"msgType", "webchat"},
            {"content", asked.text}, {"ts", "1700000000000"}});
        client.setReplyTarget(asked.id);
        QVERIFY(!client.replyTarget().isEmpty());
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("styled.png"));
        QVERIFY(writeFixture(path, encodedFixture("PNG", Qt::red)));
        const QString url = QUrl::fromLocalFile(path).toString();

        QTextDocument doc(QStringLiteral("  @Fixture hello "));
        client.composer()->attachDocument(&doc);
        const auto detach = qScopeGuard([&client]() { client.composer()->attachDocument(nullptr); });
        QVERIFY(client.composer()->apply(QStringLiteral("b"), 11, 16));
        client.composer()->setMentions({QVariantMap{{"uid", "u-peer"}, {"pos", 2}, {"len", 8}}});
        client.saveComposerDraft(group, doc.toPlainText());
        QVERIFY(client.chatController()->submitComposer(doc.toPlainText(), {url}));

        const QVector<MessageItem> thread = client.messageModel()->threadOf(group);
        QCOMPARE(thread.size(), 3);
        const MessageItem& text = thread.at(1);
        QCOMPARE(text.messageType(), QStringLiteral("text"));
        QCOMPARE(text.text, QStringLiteral("@Fixture hello"));
        QCOMPARE(text.quoteMsgId(), asked.id);
        QCOMPARE(text.mentions().size(), 1);
        QCOMPARE(text.mentions().first().pos, 0);
        const QVariantList styles = text.extra().value(QStringLiteral("styles")).toList();
        QCOMPARE(styles.size(), 1);
        QCOMPARE(styles.first().toMap().value("st").toString(), QStringLiteral("b"));
        QCOMPARE(styles.first().toMap().value("start").toInt(), 9);
        QCOMPARE(styles.first().toMap().value("len").toInt(), 5);
        QCOMPARE(thread.at(2).messageType(), QStringLiteral("image"));
        QVERIFY(thread.at(2).text.isEmpty());
        QVERIFY(client.replyTarget().isEmpty());
        QVERIFY(client.draftFor(group).isEmpty());
        QVERIFY(client.composer()->styles().isEmpty());
        QVERIFY(client.composer()->mentionsFor(doc.toPlainText()).isEmpty());

        QTRY_VERIFY_WITH_TIMEOUT(!sentText.isEmpty() && !sentPhoto.isEmpty(), 5000);
        QCOMPARE(sentText.value("message").toString(), QStringLiteral("@Fixture hello"));
        QVERIFY(sentText.value("mentionInfo").toString().contains(QStringLiteral("u-peer")));
        const QJsonArray wire = QJsonDocument::fromJson(sentText.value("textProperties").toString().toUtf8())
                                    .object().value("styles").toArray();
        QCOMPARE(wire.size(), 1);
        QCOMPARE(wire.first().toObject().value("start").toInt(), 9);
        QVERIFY(sentPhoto.value("desc").toString().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(client.messageModel()->threadOf(group).last().id, QStringLiteral("9202"), 5000);

        doc.setPlainText(QStringLiteral("hello  "));
        QVERIFY(client.composer()->apply(QStringLiteral("b"), 5, 7));
        QVERIFY(!client.composer()->styles().isEmpty());
        const int before = client.messageModel()->threadSize(group);
        QVERIFY(client.chatController()->submitComposer(doc.toPlainText(), {url}));
        QCOMPARE(client.messageModel()->threadSize(group), before + 1);
        QCOMPARE(client.messageModel()->threadOf(group).last().messageType(), QStringLiteral("image"));
        QCOMPARE(client.messageModel()->threadOf(group).last().text, QStringLiteral("hello"));
        QTRY_COMPARE_WITH_TIMEOUT(api.count(QStringLiteral("photo_original/send")), 2, 5000);
    }

    void testReplyGoesWithTheMessageItWasPickedFor() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        const QString group = QStringLiteral("g-reply-a");
        const QString other = QStringLiteral("g-reply-b");
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setGroupForTesting(group, QStringLiteral("Fixture A"), QString());
        client.setGroupForTesting(other, QStringLiteral("Fixture B"), QString());
        client.selectConversation(group, QStringLiteral("Fixture A"), QString());
        MessageItem asked;
        asked.id = QStringLiteral("9400");
        asked.senderId = QStringLiteral("u-peer");
        asked.text = QStringLiteral("fixture question");
        asked.ts = 1700000000000LL;
        client.messageModel()->mergeMessages(group, {asked});
        client.insertRawMessageForTesting(group, asked.id, QJsonObject{
            {"msgId", asked.id}, {"cliMsgId", "9400"}, {"uidFrom", "u-peer"}, {"idTo", group}, {"msgType", "webchat"},
            {"content", asked.text}, {"ts", "1700000000000"}});
        QTemporaryDir dir;
        const QString photo = dir.filePath(QStringLiteral("reply.png"));
        const QString note = dir.filePath(QStringLiteral("reply.txt"));
        QVERIFY(writeFixture(photo, encodedFixture("PNG", Qt::red)));
        QVERIFY(writeFixture(note, QByteArray("fixture")));
        const auto quotesOf = [&](const QString& text, const QStringList& paths) {
            client.setReplyTarget(asked.id);
            const bool replying = !client.replyTarget().isEmpty();
            const qsizetype from = client.messageModel()->threadOf(group).size();
            QStringList urls;
            for (const QString& path : paths) urls << QUrl::fromLocalFile(path).toString();
            const bool sent = client.chatController()->submitComposer(text, urls)
                              && client.chatController()->submitComposer(QStringLiteral("next"), {});
            QStringList out;
            const QVector<MessageItem> thread = client.messageModel()->threadOf(group);
            for (qsizetype i = from; i < thread.size(); ++i)
                out << thread.at(i).messageType() + QLatin1Char(':') + thread.at(i).text + QLatin1Char(':') + thread.at(i).quoteMsgId();
            return replying && sent ? out : QStringList();
        };
        const QString answer = QStringLiteral("answer");
        const QString next = QStringLiteral("text:next:");
        QCOMPARE(quotesOf(answer, {photo}), QStringList({"text:answer:9400", "image::", next}));
        QCOMPARE(quotesOf(QString(), {photo}), QStringList({"image::", next}));
        QCOMPARE(quotesOf(QString(), {note}), QStringList({"file:reply.txt:", next}));
        QCOMPARE(quotesOf(answer, {note}), QStringList({"text:answer:9400", "file:reply.txt:", next}));
        QCOMPARE(quotesOf(answer, {}), QStringList({"text:answer:9400", next}));
        QVERIFY(client.chatController()->submitComposer(answer, {QUrl::fromLocalFile(photo).toString()}));
        QCOMPARE(client.messageModel()->threadOf(group).last().text, answer);

        client.setReplyTarget(asked.id);
        QVERIFY(!client.replyTarget().isEmpty());
        client.selectConversation(group, QStringLiteral("Fixture A"), QString());
        QVERIFY(!client.replyTarget().isEmpty());
        client.selectConversation(other, QStringLiteral("Fixture B"), QString());
        QVERIFY(client.replyTarget().isEmpty());
        client.setReplyTarget(asked.id);
        QVERIFY(client.replyTarget().isEmpty());
        QVERIFY(client.chatController()->submitComposer(answer, {}));
        QCOMPARE(client.messageModel()->threadOf(other).size(), 1);
        QVERIFY(client.messageModel()->threadOf(other).last().quoteMsgId().isEmpty());
        client.selectConversation(group, QStringLiteral("Fixture A"), QString());
        client.setReplyTarget(asked.id);
        QVERIFY(!client.replyTarget().isEmpty());
        client.openWelcomeScreen();
        QVERIFY(client.replyTarget().isEmpty());
    }

    void testRefusedStyledTextHoldsBackThePhoto() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        const QString group = QStringLiteral("g-styled-long");
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setGroupForTesting(group, QStringLiteral("Fixture Group"), QString());
        client.selectConversation(group, QStringLiteral("Fixture Group"), QString());
        client.saveComposerDraft(group, QStringLiteral("fixture draft"));
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("held.png"));
        QVERIFY(writeFixture(path, encodedFixture("PNG", Qt::blue)));

        QTextDocument doc(QStringLiteral("@Fixture ") + QString(MessageSplitter::kMaxComposerChars, QLatin1Char('a')));
        client.composer()->attachDocument(&doc);
        const auto detach = qScopeGuard([&client]() { client.composer()->attachDocument(nullptr); });
        QVERIFY(client.composer()->apply(QStringLiteral("b"), 9, 14));
        client.composer()->setMentions({QVariantMap{{"uid", "u-peer"}, {"pos", 0}, {"len", 8}}});
        const QString text = doc.toPlainText();
        QSignalSpy tooLong(&client, &ZaloClient::textTooLong);
        QVERIFY(!client.chatController()->submitComposer(text, {QUrl::fromLocalFile(path).toString()}));
        QCOMPARE(tooLong.count(), 1);
        QVERIFY(client.messageModel()->threadOf(group).isEmpty());
        QCOMPARE(client.draftFor(group), QStringLiteral("fixture draft"));
        QCOMPARE(client.composer()->styles().size(), 1);
        QCOMPARE(client.composer()->mentionsFor(text).size(), 1);
        QTest::qWait(100);
        QCOMPARE(api.count(QStringLiteral("photo_original")), 0);
        client.setDraft(group, QString());
    }

    void testUnsentPhotosKeepTheMessageBox() {
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        const QString group = QStringLiteral("g-keep");
        const QString text = QStringLiteral("@Fixture hello");
        ZaloClient client;
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        client.setGroupForTesting(group, QStringLiteral("Fixture Group"), QString());
        client.selectConversation(group, QStringLiteral("Fixture Group"), QString());
        QTemporaryDir dir;
        const auto photo = [&dir](const char* name) { return dir.filePath(QString::fromLatin1(name)); };
        QVERIFY(writeFixture(photo("one.png"), encodedFixture("PNG", Qt::red)));
        QVERIFY(writeFixture(photo("two.png"), encodedFixture("PNG", Qt::blue)));
        const QString one = QUrl::fromLocalFile(photo("one.png")).toString();
        const QString two = QUrl::fromLocalFile(photo("two.png")).toString();
        const QString gone = QUrl::fromLocalFile(photo("gone.png")).toString();

        QTextDocument doc(text);
        client.composer()->attachDocument(&doc);
        client.composer()->setMentions({QVariantMap{{"uid", "u-peer"}, {"pos", 0}, {"len", 8}}});
        client.saveComposerDraft(group, text);
        QSignalSpy notices(&client, &ZaloClient::notice);
        const auto refused = [&](const QStringList& urls) {
            notices.clear();
            const bool sent = client.chatController()->submitComposer(text, urls);
            return !sent && notices.count() == 1 && client.draftFor(group) == text
                   && client.composer()->mentionsFor(text).size() == 1 && client.messageModel()->threadOf(group).isEmpty();
        };

        client.setLoggedInForTesting(false);
        QVERIFY(refused({one}));
        QVERIFY(refused({one, two}));
        client.setLoggedInForTesting(true);
        QVERIFY(refused({gone}));
        QVERIFY(refused({one, gone}));

        QVERIFY(client.chatController()->submitComposer(text, {one}));
        QVERIFY(client.draftFor(group).isEmpty());
        QCOMPARE(client.messageModel()->threadOf(group).size(), 1);
        QCOMPARE(client.messageModel()->threadOf(group).last().text, text);
        client.composer()->attachDocument(nullptr);
    }

    void testLargeFileUploadsInParallelWithTheLastPartAlone() {
        UploadFixture upload(QStringLiteral("u-upload-a"));
        const QByteArray partDone = TestSupport::jsonEnvelope(0, QJsonObject{{"fileId", -1}});
        const QString id = upload.send(QStringLiteral("large.bin"), 7);
        QVERIFY(!id.isEmpty());
        auto* state = upload.client.files()->uploadOf(id);
        QVERIFY(state->downloading());
        QList<double> shown;
        connect(state, &Zalos::Core::Views::FileStateView::changed, state, [&shown, state]() {
            if (state->downloading()) shown.append(state->progress());
        });
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 4, 5000);
        QTRY_VERIFY(state->progress() > 0.5);
        QTest::qWait(150);
        QCOMPARE(upload.uploads(), 4);

        upload.api.answerHeld(partDone);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 2, 5000);
        QTest::qWait(150);
        QCOMPARE(upload.uploads(), 6);
        QVERIFY(upload.lastPart() != 'g');

        upload.api.answerHeld(partDone);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 1, 5000);
        QCOMPARE(upload.lastPart(), 'g');
        QCOMPARE(upload.uploads(), 7);
        QVERIFY(state->downloading());

        upload.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"fileId", "f-1"}, {"clientFileId", "c-1"}}));
        QTRY_VERIFY(!state->downloading());
        QCOMPARE(upload.status(id), QStringLiteral("sending"));
        QVERIFY(std::is_sorted(shown.cbegin(), shown.cend()));
        QVERIFY(!shown.isEmpty() && shown.last() < 1.0);
        upload.client.files()->cancelUpload(id);
        QCOMPARE(upload.status(id), QStringLiteral("sending"));

        upload.client.apiClient()->session()->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "file_done"}, {"fileId", "f-1"}, {"data", QJsonObject{{"url", "https://f9-zpcloud.zdn.vn/fixture/large.bin"}}}}}}});
        QTRY_VERIFY(!upload.sent.isEmpty());
        QCOMPARE(upload.sent.value("checksum").toString(),
                 QString::fromLatin1(QCryptographicHash::hash(upload.bytes, QCryptographicHash::Md5).toHex()));
        QTRY_COMPARE(upload.client.messageModel()->threadOf(upload.convId).last().status(), QStringLiteral("sent"));
    }

    void testUploadsShareTheParallelLimitAndFailOnce() {
        UploadFixture upload(QStringLiteral("u-upload-b"));
        const QString first = upload.send(QStringLiteral("first.bin"), 6);
        const QString second = upload.send(QStringLiteral("second.bin"), 6);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 4, 5000);
        QTest::qWait(150);
        QCOMPARE(upload.uploads(), 4);

        QSignalSpy notices(&upload.client, &ZaloClient::notice);
        upload.api.setResponder([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(114); });
        upload.api.answerHeld(TestSupport::jsonEnvelope(114));
        QTRY_COMPARE_WITH_TIMEOUT(upload.status(first), QStringLiteral("failed"), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(upload.status(second), QStringLiteral("failed"), 5000);
        QTest::qWait(150);
        QCOMPARE(notices.count(), 2);
        QVERIFY(!upload.client.files()->uploadOf(first)->downloading());
        QVERIFY(!upload.client.files()->uploadOf(second)->downloading());
    }

    void testCancelledUploadStopsAndLeavesNoMessage() {
        using Zalos::Core::Models::MessageItem;
        UploadFixture upload(QStringLiteral("u-upload-c"));
        Zalos::Core::Models::ConversationItem conv;
        conv.id = upload.convId;
        conv.name = QStringLiteral("Fixture Peer");
        conv.lastMessage = QStringLiteral("fixture earlier words");
        conv.lastTs = 1700000000000LL;
        upload.client.conversationModel()->upsertConversation(conv);
        const QString id = upload.send(QStringLiteral("stop.bin"), 8);
        QCOMPARE(upload.client.conversationModel()->conversation(upload.convId).lastMessage, QStringLiteral("[File] stop.bin"));
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 4, 5000);

        QSignalSpy notices(&upload.client, &ZaloClient::notice);
        upload.client.files()->cancelUpload(id);
        QCOMPARE(notices.count(), 1);
        QCOMPARE(notices.first().first().toString(), QStringLiteral("Sending cancelled"));
        QVERIFY(upload.client.messageModel()->message(upload.convId, id).id.isEmpty());
        QCOMPARE(upload.client.conversationModel()->conversation(upload.convId).lastMessage, conv.lastMessage);
        QTRY_COMPARE(upload.api.held(), 0);
        QTest::qWait(150);
        QCOMPARE(upload.uploads(), 4);
        QCOMPARE(notices.count(), 1);

        const QString next = upload.send(QStringLiteral("next.bin"), 3);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 2, 5000);
        QCOMPARE(upload.status(next), QStringLiteral("sending"));
    }

    void testFolderGoesOutAsOneMessage() {
        UploadFixture upload(QStringLiteral("u-folder-a"));
        Zalos::Core::Models::ConversationItem conv;
        conv.id = upload.convId;
        conv.name = QStringLiteral("Fixture Peer");
        conv.lastMessage = QStringLiteral("fixture earlier words");
        conv.lastTs = 1700000000000LL;
        upload.client.conversationModel()->upsertConversation(conv);
        const auto temps = []() {
            return QDir(Zalos::Core::Platform::StorageManager::privateTempDir()).entryList({QStringLiteral("zalos_dir_*")}, QDir::Dirs).size();
        };
        const auto lastId = [&upload]() {
            const auto& thread = upload.client.messageModel()->threadOf(upload.convId);
            return thread.isEmpty() ? QString() : thread.last().id;
        };
        const qsizetype before = temps();
        QSignalSpy notices(&upload.client, &ZaloClient::notice);
        const QString folder = upload.dir.filePath(QStringLiteral("Fixture trip"));
        QVERIFY(QDir().mkpath(folder + QStringLiteral("/inner")));
        upload.client.sendFileToConversation(upload.convId, QUrl::fromLocalFile(folder).toString());
        QTRY_COMPARE_WITH_TIMEOUT(notices.count(), 1, 5000);
        QCOMPARE(notices.first().first().toString(), QStringLiteral("An empty folder can't be sent."));
        QVERIFY(lastId().isEmpty());

        QVERIFY(writeFixture(folder + QStringLiteral("/inner/one.png"), "one"));
        QVERIFY(writeFixture(folder + QStringLiteral("/two.txt"), "two"));
        upload.client.sendFileToConversation(upload.convId, QUrl::fromLocalFile(folder).toString());
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 1, 5000);
        const QString id = lastId();
        const auto message = upload.client.messageModel()->message(upload.convId, id);
        QCOMPARE(message.text, QStringLiteral("Fixture trip.zip"));
        QCOMPARE(message.extra().value(QStringLiteral("folderFiles")).toInt(), 2);
        QCOMPARE(message.fileSize(), 6);
        QCOMPARE(upload.client.conversationModel()->conversation(upload.convId).lastMessage, QStringLiteral("[Folder] Fixture trip"));
        QVERIFY(upload.client.files()->uploadOf(id)->downloading());
        QCOMPARE(temps(), before + 1);

        upload.api.answerHeld(TestSupport::jsonEnvelope(0, QJsonObject{{"fileId", "f-d1"}, {"clientFileId", "c-d1"}}));
        QTRY_VERIFY(!upload.client.files()->uploadOf(id)->downloading());
        QVERIFY(upload.sent.isEmpty());
        QCOMPARE(upload.status(id), QStringLiteral("sending"));
        upload.client.apiClient()->session()->handleControlsForTesting(QJsonArray{QJsonObject{{"content", QJsonObject{
            {"act_type", "file_done"}, {"fileId", "f-d1"}, {"data", QJsonObject{{"url", "https://f9-zpcloud.zdn.vn/fixture/trip.zip"}}}}}}});
        QTRY_VERIFY(!upload.sent.isEmpty());
        QCOMPARE(upload.sent.value("fileName").toString(), QStringLiteral("Fixture trip.zip"));
        QCOMPARE(upload.sent.value("extention").toString(), QStringLiteral("zip"));
        QCOMPARE(upload.sent.value("fType").toInt(), 2);
        QCOMPARE(upload.sent.value("fileCount").toInt(), 2);
        const QJsonObject details = QJsonDocument::fromJson(upload.sent.value("fdata").toString().toUtf8()).object();
        QCOMPARE(details.value("total").toInt(), 2);
        QCOMPARE(details.value("cntImg").toInt(), 1);
        QCOMPARE(details.value("suffix").toString(), QStringLiteral("[ZaloPC_Folder]"));
        QTRY_COMPARE(upload.client.messageModel()->threadOf(upload.convId).last().status(), QStringLiteral("sent"));
        QTRY_COMPARE(temps(), before);
    }

    void testFolderRefusedOrCancelledCleansUp() {
        UploadFixture upload(QStringLiteral("u-folder-b"));
        const auto temps = []() {
            return QDir(Zalos::Core::Platform::StorageManager::privateTempDir()).entryList({QStringLiteral("zalos_dir_*")}, QDir::Dirs).size();
        };
        const auto lastId = [&upload]() {
            const auto& thread = upload.client.messageModel()->threadOf(upload.convId);
            return thread.isEmpty() ? QString() : thread.last().id;
        };
        const qsizetype before = temps();
        const QString folder = upload.dir.filePath(QStringLiteral("Fixture trip"));
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(writeFixture(folder + QStringLiteral("/two.txt"), "two"));
        QSignalSpy notices(&upload.client, &ZaloClient::notice);
        const QString folderUrl = QUrl::fromLocalFile(folder).toString();
        QVERIFY(upload.client.canSendFiles({folderUrl}));

        upload.client.sendFileToConversation(upload.convId, folderUrl);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 1, 5000);
        const QString cancelled = lastId();
        upload.client.files()->cancelUpload(cancelled);
        QTRY_COMPARE(notices.count(), 1);
        QCOMPARE(notices.first().first().toString(), QStringLiteral("Sending cancelled"));
        QVERIFY(upload.client.messageModel()->message(upload.convId, cancelled).id.isEmpty());
        QTRY_COMPARE(temps(), before);
        QTRY_COMPARE(upload.api.held(), 0);

        upload.client.sendFileToConversation(upload.convId, folderUrl);
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 1, 5000);
        const QString refused = lastId();
        upload.api.setResponder([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(114); });
        upload.api.answerHeld(TestSupport::jsonEnvelope(114));
        QTRY_COMPARE_WITH_TIMEOUT(upload.status(refused), QStringLiteral("failed"), 5000);
        QCOMPARE(notices.count(), 2);
        QVERIFY(notices.last().first().toString().startsWith(QStringLiteral("Couldn't send the folder: ")));
        QVERIFY(!upload.client.files()->uploadOf(refused)->downloading());
        QTRY_COMPARE(temps(), before);
    }

    void testFoldersAndFilesGoOutTogether() {
        UploadFixture upload(QStringLiteral("u-folder-c"));
        const QString folder = upload.dir.filePath(QStringLiteral("Shots.png"));
        const QString file = upload.dir.filePath(QStringLiteral("note.txt"));
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(writeFixture(folder + QStringLiteral("/one.txt"), "one"));
        QVERIFY(writeFixture(file, "note"));
        upload.client.sendPhotoAlbum({QUrl::fromLocalFile(folder).toString(), QUrl::fromLocalFile(file).toString()});
        QTRY_COMPARE_WITH_TIMEOUT(upload.api.held(), 2, 5000);
        QStringList names;
        for (const auto& message : upload.client.messageModel()->threadOf(upload.convId)) names.append(message.text);
        names.sort();
        QCOMPARE(names, (QStringList{QStringLiteral("Shots.png.zip"), QStringLiteral("note.txt")}));
    }

    void testReceivedFolderIsUnpackedNextToDownloads() {
        namespace Fs = Zalos::Core::Fs;
        ZaloClient client;
        client.setAppLanguage(QStringLiteral("en"));
        QTemporaryDir downloads;
        client.files()->setDirectory(QUrl::fromLocalFile(downloads.path()).toString());
        const auto restore = qScopeGuard([&client]() { client.files()->setDirectory(QString()); });
        QTemporaryDir incoming(Zalos::Core::Platform::StorageManager::privateTempDir() + QStringLiteral("/fixture_dir_XXXXXX"));
        const QString source = incoming.filePath(QStringLiteral("Trip"));
        QVERIFY(QDir().mkpath(source));
        QVERIFY(writeFixture(source + QStringLiteral("/one.txt"), "one"));
        const std::atomic_bool stop{false};
        const QString zip = incoming.filePath(QStringLiteral("trip.zip"));
        QCOMPARE(int(Fs::packFolder(Fs::listFolder(source, stop), zip, stop).error), int(Fs::FolderError::None));
        const QString broken = incoming.filePath(QStringLiteral("broken.zip"));
        QVERIFY(writeFixture(broken, "not an archive"));

        QSignalSpy notices(&client, &ZaloClient::notice);
        const QString url = QUrl::fromLocalFile(zip).toString();
        auto* state = client.files()->stateOf(url);
        client.files()->save(url, QStringLiteral("Trip.zip"), true);
        QVERIFY(state->downloading());
        client.files()->save(url, QStringLiteral("Trip.zip"), true);
        QCOMPARE(notices.last().first().toString(), QStringLiteral("The folder is still downloading..."));
        const QString unpacked = QDir(downloads.path()).filePath(QStringLiteral("Trip"));
        QTRY_COMPARE_WITH_TIMEOUT(state->path(), unpacked, 5000);
        QVERIFY(!state->downloading());
        QCOMPARE(notices.last().first().toString(), QStringLiteral("Downloaded to ") + unpacked);
        QVERIFY(QFileInfo::exists(unpacked + QStringLiteral("/one.txt")));

        client.files()->save(url, QStringLiteral("Trip.zip"), true);
        QCOMPARE(notices.last().first().toString(), QStringLiteral("Folder is already saved at ") + unpacked);

        const QString brokenUrl = QUrl::fromLocalFile(broken).toString();
        client.files()->save(brokenUrl, QStringLiteral("Trip.zip"), true);
        QTRY_COMPARE_WITH_TIMEOUT(notices.last().first().toString(),
                                  QStringLiteral("The received folder is damaged and can't be opened."), 5000);
        QVERIFY(!client.files()->stateOf(brokenUrl)->downloading());

        client.files()->save(brokenUrl, QStringLiteral("Trip.zip"), true);
        client.files()->cancel(brokenUrl);
        QTRY_COMPARE_WITH_TIMEOUT(notices.last().first().toString(), QStringLiteral("Download cancelled"), 5000);
        const QDir saved(downloads.path());
        QCOMPARE(saved.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList{QStringLiteral("Trip")});
    }

    void testFilesThatRunProgramsAreSpottedByContent() {
        using Zalos::Core::Network::LinkOpener;
        QTemporaryDir dir;
        const auto risky = [&dir](const QString& name, const QByteArray& bytes) {
            const QString path = dir.filePath(name);
            return writeFixture(path, bytes) && LinkOpener::isRiskyToOpen(path);
        };
        QByteArray elf("\x7f" "ELF\x02\x01\x01", 7);
        elf.append(QByteArray(9, '\0')).append(QByteArray("\x02\x00\x3e\x00\x01\x00\x00\x00", 8)).append(QByteArray(200, '\0'));
        QVERIFY(risky(QStringLiteral("fixture"), elf));
        QVERIFY(risky(QStringLiteral("fixture.pdf"), elf));
        QVERIFY(risky(QStringLiteral("fixture-script"), "#!/bin/sh\necho fixture\n"));
        QVERIFY(risky(QStringLiteral("fixture.sh"), "echo fixture\n"));
        QVERIFY(!risky(QStringLiteral("fixture.txt"), "#!/bin/sh\necho fixture\n"));
        QVERIFY(!risky(QStringLiteral("fixture-notes"), "plain fixture words\n"));
        QVERIFY(!risky(QStringLiteral("fixture.png"), encodedFixture("PNG", Qt::red)));
        QVERIFY(!risky(QStringLiteral("real.pdf"), "%PDF-1.7\nfixture\n"));
        QVERIFY(!LinkOpener::isRiskyToOpen(dir.filePath(QStringLiteral("missing"))));
        QVERIFY(LinkOpener::isRiskyToOpen(dir.filePath(QStringLiteral("missing.exe"))));
    }

    void testSaveDialogsOpenInTheLastFolder() {
        ZaloClient client;
        QTemporaryDir downloads;
        QTemporaryDir chosen;
        client.files()->setDirectory(QUrl::fromLocalFile(downloads.path()).toString());
        const auto restore = qScopeGuard([&client]() { client.files()->setDirectory(QString()); });
        const auto folderOf = [](const QString& url) { return QFileInfo(QUrl(url).toLocalFile()).absolutePath(); };
        const QString photo = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/last.png");
        const QString name = QStringLiteral("fixture.docx");
        const QString pictures = folderOf(client.mediaSaver()->photoSaveUrl(photo));
        QCOMPARE(folderOf(client.mediaSaver()->fileSaveUrl(name)), downloads.path());

        client.mediaSaver()->saveMedia(QStringLiteral("https://fixture.example.invalid/a.docx"),
                                       QUrl::fromLocalFile(chosen.filePath(name)).toString());
        QCOMPARE(client.mediaSaver()->fileSaveUrl(name), QUrl::fromLocalFile(chosen.filePath(name)).toString());
        QCOMPARE(folderOf(client.mediaSaver()->photoSaveUrl(photo)), chosen.path());
        QCOMPARE(folderOf(client.mediaSaver()->mediaSaveUrl(photo)), chosen.path());
        QCOMPARE(folderOf(client.files()->fileUrl(name)), downloads.path());

        client.files()->setDirectory(QUrl::fromLocalFile(downloads.path()).toString());
        QCOMPARE(folderOf(client.mediaSaver()->fileSaveUrl(name)), downloads.path());
        QCOMPARE(folderOf(client.mediaSaver()->photoSaveUrl(photo)), pictures);

        QTemporaryDir gone;
        client.mediaSaver()->savePhoto(QStringLiteral("https://fixture.example.invalid/a.png"),
                                       QUrl::fromLocalFile(gone.filePath(QStringLiteral("a.png"))).toString());
        QCOMPARE(folderOf(client.mediaSaver()->photoSaveUrl(photo)), gone.path());
        QVERIFY(gone.remove());
        QCOMPARE(folderOf(client.mediaSaver()->photoSaveUrl(photo)), pictures);
    }

    void testExpiredFileIsKnownBeforeSaving() {
        for (const bool throughCurl : {true, false}) {
            for (const QByteArray& status : {QByteArray("404 Not Found"), QByteArray("403 Forbidden"), QByteArray("410 Gone")}) {
                DownloadFixture gone(throughCurl, [&status](const auto&) { return downloadAnswer(status, {}, "gone"); });
                gone.check();
                QTRY_COMPARE_WITH_TIMEOUT(gone.finished, 1, 5000);
                QVERIFY2(FileTransfers::isGoneError(gone.error), qPrintable(gone.error));
            }
            DownloadFixture busy(throughCurl, [](const auto&) { return downloadAnswer("503 Busy", {}, "busy"); });
            busy.check();
            QTRY_COMPARE_WITH_TIMEOUT(busy.finished, 1, 5000);
            QVERIFY(!FileTransfers::isGoneError(busy.error));

            DownloadFixture there(throughCurl, [](const auto&) { return downloadAnswer("200 OK", {}, downloadFixture(500000, 3)); });
            there.check();
            QTRY_COMPARE_WITH_TIMEOUT(there.finished, 1, 5000);
            QCOMPARE(there.error, QString());
            QVERIFY(there.leftovers().isEmpty());
        }
        DownloadFixture silent(false, [](const auto&) { return QByteArray(); });
        silent.check();
        QTRY_COMPARE_WITH_TIMEOUT(silent.finished, 1, 3000);
        QCOMPARE(silent.error, QString());
        QTRY_COMPARE(silent.api.held(), 0);
        QCOMPARE(silent.finished, 1);

        ZaloClient client;
        PhotoArchiveFixture archive(client);
        const QString kept = QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/kept.png");
        QVERIFY(archive.add(kept, encodedFixture("PNG", Qt::red)));
        QSignalSpy ready(client.mediaSaver(), &Zalos::Core::Network::MediaSaver::saveReady);
        client.mediaSaver()->prepareSave(kept, QStringLiteral("kept.png"));
        QCOMPARE(ready.count(), 1);
        QCOMPARE(ready.first().at(0).toString(), kept);
        QCOMPARE(ready.first().at(1).toString(), QStringLiteral("kept.png"));
    }

    void testForwardedJxlPhotoIsUploadedAsPhoto() {
        using Zalos::Core::Models::MessageItem;
        if (!MediaUtils::isJxlSupported()) QSKIP("no JPEG XL reader in this Qt");
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return TestSupport::jsonEnvelope(1); });
        ZaloClient client;
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        client.apiClient()->session()->setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-me")));
        PhotoArchiveFixture archive(client);
        const QString url = QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jxl/fixture-f.jxl");
        QVERIFY(archive.add(url, jxlFixture()));
        QVERIFY(archive.add(QStringLiteral("https://f9-zpcloud.zdn.vn/gr/jpg/fixture-f.jpg"), encodedFixture("JPG", Qt::blue)));
        MessageItem photo;
        photo.id = QStringLiteral("8301");
        photo.senderId = QStringLiteral("u-peer");
        photo.setMessageType(MessageType::Image);
        photo.setMediaUrl(url);
        photo.setHref(url);
        photo.ts = 1700000000000LL;
        client.messageModel()->mergeMessages(QStringLiteral("u-peer"), {photo});
        client.forwardMessage(QStringLiteral("u-target"), QStringLiteral("8301"));
        QTRY_VERIFY_WITH_TIMEOUT(api.count(QStringLiteral("photo_original/upload")) > 0, 5000);
        QCOMPARE(api.count(QStringLiteral("asyncfile/upload")), 0);
    }

    void testMediaArchiveLifecycleAndPolicy() {
        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Offline::MediaArchive;
        using Zalos::Core::Platform::AvatarImageProvider;

        QVERIFY(MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/a/b.jpg"))));
        QVERIFY(MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://video.dlmd.me/v.mp4"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("http://f9-zpcloud.zdn.vn/a/b.jpg"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://evil.example.com/a.jpg"))));
        QVERIFY(!MediaArchive::isAllowedCdnUrl(QUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/renewmedia/123"))));

        {
            QTemporaryDir partDir;
            QFile part(partDir.filePath(QStringLiteral("a.bin.part")));
            QVERIFY(part.open(QIODevice::WriteOnly));
            QCOMPARE(part.write(QByteArray(512, 'x')), qint64(512));
            QVERIFY(MediaArchive::closePartFile(part, true));
            QCOMPARE(QFileInfo(part.fileName()).size(), qint64(512));
            QVERIFY(part.open(QIODevice::WriteOnly));
            QVERIFY(!MediaArchive::closePartFile(part, false));
            QFile full(QStringLiteral("/dev/full"));
            if (full.open(QIODevice::WriteOnly)) {
                QCOMPARE(full.write(QByteArray(512, 'x')), qint64(512));
                QVERIFY(!MediaArchive::closePartFile(full, true));
            }
        }

        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        QStringList requestOrder;
        bool sawCookieHeader = false;
        QTcpServer cdnServer;
        QVERIFY(cdnServer.listen(QHostAddress::LocalHost, 0));
        QObject::connect(&cdnServer, &QTcpServer::newConnection, &cdnServer, [&]() {
            while (QTcpSocket* sock = cdnServer.nextPendingConnection()) {
                auto buf = std::make_shared<QByteArray>();
                auto responded = std::make_shared<bool>(false);
                QObject::connect(sock, &QTcpSocket::readyRead, sock,
                                 [sock, buf, responded, &requestOrder, &sawCookieHeader]() {
                    if (*responded) {
                        sock->readAll();
                        return;
                    }
                    buf->append(sock->readAll());
                    const int eoh = buf->indexOf("\r\n\r\n");
                    if (eoh < 0) return;
                    *responded = true;
                    const QList<QByteArray> lines = buf->left(eoh).split('\n');
                    const QList<QByteArray> reqLine = lines.isEmpty() ? QList<QByteArray>{} : lines.first().trimmed().split(' ');
                    const QString target = reqLine.size() >= 2 ? QString::fromUtf8(reqLine.at(1)) : QString();
                    requestOrder << target;
                    for (const QByteArray& h : lines) {
                        if (h.trimmed().toLower().startsWith("cookie:")) sawCookieHeader = true;
                    }
                    QByteArray status = "HTTP/1.1 404 Not Found\r\nContent-Length: 4\r\nConnection: close\r\n\r\ngone";
                    if (target == QLatin1String("/shared.bin") || target == QLatin1String("/slow.bin")) {
                        const QByteArray body(4096, 'S');
                        status = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: "
                                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                        if (target == QLatin1String("/slow.bin")) {
                            QTimer::singleShot(400, sock, [sock, status]() {
                                sock->write(status);
                                sock->flush();
                                sock->disconnectFromHost();
                            });
                            return;
                        }
                    } else if (target == QLatin1String("/big.bin")) {
                        const QByteArray body(2 * 1024 * 1024, 'B');
                        status = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: "
                                 + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                    } else if (target == QLatin1String("/photo-old.jpg") || target == QLatin1String("/photo-new.jpg")) {
                        const QByteArray png = QByteArray::fromBase64(
                            "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=");
                        status = "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: "
                                 + QByteArray::number(png.size()) + "\r\nConnection: close\r\n\r\n" + png;
                    }
                    sock->write(status);
                    if (sock->bytesToWrite() == 0) {
                        sock->disconnectFromHost();
                    } else {
                        QObject::connect(sock, &QTcpSocket::bytesWritten, sock, [sock]() {
                            if (sock->bytesToWrite() == 0) sock->disconnectFromHost();
                        });
                    }
                });
                QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
            }
        });
        const QString cdnBase = QStringLiteral("http://127.0.0.1:%1").arg(cdnServer.serverPort());

        ZaloClient client;
        auto* archive = client.mediaArchive();
        QVERIFY(archive != nullptr);
        auto restoreArchiveSettings = qScopeGuard([&]() {
            archive->setAutoSavePhotos(true);
            archive->setAutoSaveVoice(true);
            archive->setAutoSaveVideos(true);
            archive->setAutoSaveFiles(true);
            archive->setMaxAutoSaveMb(25);
        });
        archive->setBaseDirectoryForTesting(baseDir.path());
        archive->setCacheDirectoryForTesting(cacheDir.path());
        archive->setAllowLoopbackForTesting(true);
        archive->setAutoSavePhotos(true);
        archive->setAutoSaveVoice(true);
        archive->setAutoSaveVideos(true);
        archive->setAutoSaveFiles(true);
        archive->setMaxAutoSaveMb(1);
        QVERIFY(archive->bindAccount(QStringLiteral("u-arch-1")));

        const QString cachedUrl = QStringLiteral("https://f9-zpcloud.zdn.vn/cached-thumb.jpg");
        const QString md5Hex = QString::fromLatin1(
            QCryptographicHash::hash(QUrl(cachedUrl).toEncoded(), QCryptographicHash::Md5).toHex());
        QDir().mkpath(cacheDir.path() + QStringLiteral("/avatars"));
        QFile cachedSrc(cacheDir.path() + QStringLiteral("/avatars/") + md5Hex);
        QVERIFY(cachedSrc.open(QIODevice::WriteOnly));
        cachedSrc.write("RESCUED_IMAGE_BYTES");
        cachedSrc.close();

        MessageItem cachedMsg;
        cachedMsg.id = QStringLiteral("m-cache-1");
        cachedMsg.setMessageType(MessageType::Image);
        cachedMsg.setMediaUrl(cachedUrl);
        cachedMsg.setHref(cachedUrl);
        cachedMsg.ts = 500;
        archive->enqueueMessage(QStringLiteral("conv-1"), cachedMsg);
        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(cachedUrl).isEmpty(), 5000);

        const QString selfDestructUrl = cdnBase + QStringLiteral("/self-destruct.jpg");
        MessageItem selfDestructMsg;
        selfDestructMsg.id = QStringLiteral("m-self-destruct-1");
        selfDestructMsg.setMessageType(MessageType::Image);
        selfDestructMsg.setMediaUrl(selfDestructUrl);
        selfDestructMsg.setHref(selfDestructUrl);
        selfDestructMsg.ts = 600;
        selfDestructMsg.setExpireOn(QDateTime::currentMSecsSinceEpoch() + 60000);
        archive->enqueueMessage(QStringLiteral("conv-1"), selfDestructMsg);
        QTest::qWait(300);
        QVERIFY(archive->localPathForUrl(selfDestructUrl).isEmpty());
        QVERIFY(!requestOrder.contains(QStringLiteral("/self-destruct.jpg")));
        const QString rescuedPath = archive->localPathForUrl(cachedUrl);
        QVERIFY(QFile::exists(rescuedPath));
        QCOMPARE(AvatarImageProvider::resolveLocalMedia(cachedUrl), rescuedPath);
        QCOMPARE(requestOrder.size(), 0);

        const QString oldUrl = cdnBase + QStringLiteral("/photo-old.jpg");
        const QString newUrl = cdnBase + QStringLiteral("/photo-new.jpg");
        const QString bigUrl = cdnBase + QStringLiteral("/big.bin");

        MessageItem newerMsg;
        newerMsg.id = QStringLiteral("c-new");
        newerMsg.cliMsgId = QStringLiteral("c-new");
        newerMsg.setMessageType(MessageType::Image);
        newerMsg.setMediaUrl(newUrl);
        newerMsg.setHref(newUrl);
        newerMsg.ts = 2000;
        archive->enqueueMessage(QStringLiteral("conv-1"), newerMsg);

        MessageItem olderMsg;
        olderMsg.id = QStringLiteral("m-old");
        olderMsg.setMessageType(MessageType::Image);
        olderMsg.setMediaUrl(oldUrl);
        olderMsg.setHref(oldUrl);
        olderMsg.ts = 1000;
        archive->enqueueMessage(QStringLiteral("conv-1"), olderMsg);

        MessageItem bigFileMsg;
        bigFileMsg.id = QStringLiteral("m-big");
        bigFileMsg.setMessageType(MessageType::File);
        bigFileMsg.setHref(bigUrl);
        bigFileMsg.setFileSize(0);
        bigFileMsg.ts = 3000;
        archive->enqueueMessage(QStringLiteral("conv-1"), bigFileMsg);

        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(oldUrl).isEmpty() && !archive->localPathForUrl(newUrl).isEmpty(), 5000);
        QCOMPARE(sawCookieHeader, false);
        QVERIFY(requestOrder.contains(QStringLiteral("/photo-old.jpg")));
        QTRY_COMPARE_WITH_TIMEOUT(archive->pendingCount(), 0, 5000);
        QVERIFY(archive->localPathForUrl(bigUrl).isEmpty());

        archive->setMaxAutoSaveMb(0);
        QCOMPARE(archive->maxAutoSaveMb(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(bigUrl).isEmpty(), 5000);
        archive->setMaxAutoSaveMb(500);
        QCOMPARE(archive->maxAutoSaveMb(), 500);
        archive->setMaxAutoSaveMb(1);

        client.offlineStore()->clearCache();
        QVERIFY(QFile::exists(archive->localPathForUrl(newUrl)));

        archive->rekeyMessage(QStringLiteral("conv-1"), QStringLiteral("c-new"), QStringLiteral("srv-new-1"));
        archive->removeForMessage(QStringLiteral("conv-1"), QStringLiteral("srv-new-1"));
        QVERIFY(archive->localPathForUrl(newUrl).isEmpty());

        QVERIFY(QFile::exists(rescuedPath));
        auto usageFor = [archive](const QString& convId) {
            for (const auto& usage : archive->conversationUsage()) {
                if (usage.convId == convId) return usage;
            }
            return MediaArchive::ConversationUsage{};
        };
        QVERIFY(usageFor(QStringLiteral("conv-1")).files >= 3);
        QVERIFY(usageFor(QStringLiteral("conv-1")).bytes > 0);
        Zalos::Core::Models::ConversationItem storageConv;
        storageConv.id = QStringLiteral("conv-1");
        storageConv.name = QStringLiteral("Fixture Storage Chat");
        client.conversationModel()->upsertConversation(storageConv);
        const QVariantList storageRows = client.conversationStorageRows();
        QCOMPARE(storageRows.size(), 1);
        QCOMPARE(storageRows.first().toMap().value(QStringLiteral("convId")).toString(), QStringLiteral("conv-1"));
        QCOMPARE(storageRows.first().toMap().value(QStringLiteral("convName")).toString(), QStringLiteral("Fixture Storage Chat"));
        QCOMPARE(storageRows.first().toMap().value(QStringLiteral("usageFiles")).toInt(), usageFor(QStringLiteral("conv-1")).files);
        client.clearConversationMedia({QStringLiteral("conv-1"), QString()});
        QVERIFY(archive->localPathForUrl(cachedUrl).isEmpty());
        QVERIFY(!QFile::exists(rescuedPath));
        QCOMPARE(usageFor(QStringLiteral("conv-1")).files, 0);
        QVERIFY(client.conversationStorageRows().isEmpty());
        client.conversationModel()->removeConversation(QStringLiteral("conv-1"));

        const QString sharedUrl = cdnBase + QStringLiteral("/shared.bin");
        MessageItem sharedA;
        sharedA.id = QStringLiteral("m-shared-a");
        sharedA.setMessageType(MessageType::File);
        sharedA.setHref(sharedUrl);
        sharedA.setFileSize(5 * 1024 * 1024);
        sharedA.ts = 4000;
        archive->enqueueMessage(QStringLiteral("conv-shared-a"), sharedA);
        MessageItem sharedB = sharedA;
        sharedB.id = QStringLiteral("m-shared-b");
        archive->enqueueMessage(QStringLiteral("conv-shared-b"), sharedB);
        archive->removeForConversation(QStringLiteral("conv-shared-a"));
        archive->setMaxAutoSaveMb(0);
        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(sharedUrl).isEmpty(), 5000);
        const QString sharedPath = archive->localPathForUrl(sharedUrl);
        archive->removeForConversation(QStringLiteral("conv-shared-b"));
        QVERIFY(archive->localPathForUrl(sharedUrl).isEmpty());
        QVERIFY(!QFile::exists(sharedPath));

        const QString slowUrl = cdnBase + QStringLiteral("/slow.bin");
        MessageItem slowMsg;
        slowMsg.id = QStringLiteral("m-slow");
        slowMsg.setMessageType(MessageType::File);
        slowMsg.setHref(slowUrl);
        slowMsg.ts = 4500;
        archive->enqueueMessage(QStringLiteral("conv-slow"), slowMsg);
        QTRY_VERIFY_WITH_TIMEOUT(requestOrder.contains(QStringLiteral("/slow.bin")), 5000);
        archive->removeForMessage(QStringLiteral("conv-slow"), QStringLiteral("m-slow"));
        QTRY_COMPARE_WITH_TIMEOUT(archive->pendingCount(), 0, 5000);
        QTest::qWait(600);
        QVERIFY(archive->localPathForUrl(slowUrl).isEmpty());
        archive->enqueueMessage(QStringLiteral("conv-slow"), slowMsg);
        QTest::qWait(200);
        QCOMPARE(requestOrder.count(QStringLiteral("/slow.bin")), 1);
        QVERIFY(QDir(QDir(archive->accountDirectory()).filePath(QStringLiteral("files")))
                    .entryList({QStringLiteral("*.part")}, QDir::Files).isEmpty());
        archive->setMaxAutoSaveMb(1);

        MessageItem keepMsg;
        keepMsg.id = QStringLiteral("m-keep");
        keepMsg.setMessageType(MessageType::Image);
        keepMsg.setMediaUrl(oldUrl);
        keepMsg.setHref(oldUrl);
        keepMsg.ts = 1500;
        archive->enqueueMessage(QStringLiteral("conv-keep"), keepMsg);
        QTRY_VERIFY_WITH_TIMEOUT(!archive->localPathForUrl(oldUrl).isEmpty(), 5000);
        const QString keptFile = archive->localPathForUrl(oldUrl);

        client.logout(false);
        QVERIFY(QFile::exists(keptFile));

        QVERIFY(archive->bindAccount(QStringLiteral("u-arch-1")));
        QCOMPARE(archive->localPathForUrl(oldUrl), keptFile);
        client.forgetPasscodeAndLogout();
        QVERIFY(!QFile::exists(keptFile));
        archive->setMaxAutoSaveMb(25);
    }

    void testDataTransferExportImportRoundTrip() {
        using Zalos::Core::Models::ConversationItem;
        using Zalos::Core::Models::MessageItem;
        using Zalos::Core::Offline::DataTransfer;

        QTemporaryDir dbDir;
        QTemporaryDir mediaBase;
        QTemporaryDir cacheDir;
        QTemporaryDir outDir;

        ZaloClient client;
        QVERIFY(client.offlineStore()->initializeDatabase(dbDir.filePath(QStringLiteral("offline.db"))));
        client.offlineStore()->bindOwner(QStringLiteral("u-xfer-1"));
        client.mediaArchive()->setBaseDirectoryForTesting(mediaBase.path());
        client.mediaArchive()->setCacheDirectoryForTesting(cacheDir.path());
        client.mediaArchive()->bindAccount(QStringLiteral("u-xfer-1"));

        ConversationItem conv;
        conv.id = QStringLiteral("u-peer-x");
        conv.name = QStringLiteral("Peer Export");
        conv.lastMessage = QStringLiteral("hello export");
        conv.lastTs = 5000;
        QVERIFY(client.offlineStore()->saveConversation(conv));

        const QString photoUrl = QStringLiteral("https://f9-zpcloud.zdn.vn/export-test.jpg");
        const QString md5Hex = QString::fromLatin1(
            QCryptographicHash::hash(QUrl(photoUrl).toEncoded(), QCryptographicHash::Md5).toHex());
        QDir().mkpath(cacheDir.path() + QStringLiteral("/avatars"));
        QFile cacheImg(cacheDir.path() + QStringLiteral("/avatars/") + md5Hex);
        QVERIFY(cacheImg.open(QIODevice::WriteOnly));
        cacheImg.write("EXPORT_PHOTO_PAYLOAD");
        cacheImg.close();

        MessageItem msg;
        msg.id = QStringLiteral("m-exp-1");
        msg.senderId = QStringLiteral("u-peer-x");
        msg.senderName = QStringLiteral("Peer Export");
        msg.text = QStringLiteral("photo caption");
        msg.setMessageType(MessageType::Image);
        msg.setMediaUrl(photoUrl);
        msg.setHref(photoUrl);
        msg.ts = 5000;
        QVERIFY(client.offlineStore()->saveMessage(conv.id, msg, {}, false));
        client.mediaArchive()->enqueueMessage(conv.id, msg);
        QTRY_VERIFY_WITH_TIMEOUT(!client.mediaArchive()->localPathForUrl(photoUrl).isEmpty(), 5000);
        const QString origArchived = client.mediaArchive()->localPathForUrl(photoUrl);

        auto* xfer = client.dataTransfer();
        QVERIFY(xfer != nullptr);
        xfer->refreshEstimateAsync();
        QTRY_COMPARE_WITH_TIMEOUT(xfer->estimate().value(QStringLiteral("messagesCount")).toInt(), 1, 5000);
        const QVariantMap est = xfer->estimate();
        QCOMPARE(est.value(QStringLiteral("messagesCount")).toInt(), 1);
        QCOMPARE(est.value(QStringLiteral("photosCount")).toInt(), 1);

        const QString backupPath = outDir.filePath(QStringLiteral("test-backup.zbak"));
        QSignalSpy expSpy(xfer, &DataTransfer::exportFinished);
        xfer->startExport(QUrl::fromLocalFile(backupPath).toString(), true, true, true, true, true);
        QTRY_COMPARE_WITH_TIMEOUT(expSpy.count(), 1, 10000);
        QCOMPARE(expSpy.first().at(0).toBool(), true);
        QVERIFY(QFile::exists(backupPath));

        client.offlineStore()->clearCache();
        client.offlineStore()->bindOwner(QStringLiteral("u-xfer-1"));
        client.mediaArchive()->clearArchive();
        QCOMPARE(client.offlineStore()->loadConversations().size(), 0);
        QVERIFY(client.mediaArchive()->localPathForUrl(photoUrl).isEmpty());

        QSignalSpy impSpy(xfer, &DataTransfer::importFinished);
        xfer->startImport(backupPath);
        QTRY_COMPARE_WITH_TIMEOUT(impSpy.count(), 1, 10000);
        QCOMPARE(impSpy.first().at(0).toBool(), true);
        QCOMPARE(impSpy.first().at(1).toInt(), 1);
        QCOMPARE(impSpy.first().at(2).toInt(), 1);
        QCOMPARE(client.offlineStore()->loadConversations().size(), 1);
        const QString restoredPath = client.mediaArchive()->localPathForUrl(photoUrl);
        QVERIFY(!restoredPath.isEmpty());
        QFile restoredFile(restoredPath);
        QVERIFY(restoredFile.open(QIODevice::ReadOnly));
        QCOMPARE(restoredFile.readAll(), QByteArray("EXPORT_PHOTO_PAYLOAD"));

        impSpy.clear();
        xfer->startImport(backupPath);
        QTRY_COMPARE_WITH_TIMEOUT(impSpy.count(), 1, 10000);
        QCOMPARE(impSpy.first().at(0).toBool(), true);
        QCOMPARE(impSpy.first().at(1).toInt(), 0);
        QCOMPARE(impSpy.first().at(2).toInt(), 0);

        client.offlineStore()->bindOwner(QStringLiteral("u-other-acc"));
        client.mediaArchive()->bindAccount(QStringLiteral("u-other-acc"));
        impSpy.clear();
        xfer->startImport(backupPath);
        QTRY_COMPARE_WITH_TIMEOUT(impSpy.count(), 1, 10000);
        QCOMPARE(impSpy.first().at(0).toBool(), false);

        client.offlineStore()->bindOwner(QStringLiteral("u-xfer-1"));
        client.mediaArchive()->bindAccount(QStringLiteral("u-xfer-1"));
        QByteArray corrupted;
        {
            QFile bf(backupPath);
            QVERIFY(bf.open(QIODevice::ReadOnly));
            corrupted = bf.readAll();
        }
        const int flipAt = qMin(60, int(corrupted.size()) - 20);
        corrupted[flipAt] = char(corrupted.at(flipAt) ^ 0xFF);
        const QString corruptPath = outDir.filePath(QStringLiteral("corrupt.zbak"));
        {
            QFile cf(corruptPath);
            QVERIFY(cf.open(QIODevice::WriteOnly));
            cf.write(corrupted);
        }
        impSpy.clear();
        xfer->startImport(corruptPath);
        QTRY_COMPARE_WITH_TIMEOUT(impSpy.count(), 1, 10000);
        QCOMPARE(impSpy.first().at(0).toBool(), false);
    }

    void testRawJsonZstdAndLegacyZlib() {
        ZaloOfflineStore store;
        store.bindOwner(QStringLiteral("u-zstd-test"));
        store.clearCache();
        store.saveConversation({.id = QStringLiteral("conv-zstd-1"),
                                .name = QStringLiteral("Fixture Zstd"),
                                .lastMessage = QStringLiteral("hi"),
                                .timestampStr = QStringLiteral("10:00")});

        Zalos::Core::Models::MessageItem item;
        item.id = QStringLiteral("msg-zstd-1");
        item.senderId = QStringLiteral("u-peer");
        item.text = QStringLiteral("fixture zstd payload");
        item.setMessageType(MessageType::Text);
        const QJsonObject rawObj{
            {QStringLiteral("msgId"), QStringLiteral("msg-zstd-1")},
            {QStringLiteral("uidFrom"), QStringLiteral("u-peer")},
            {QStringLiteral("content"), QStringLiteral("fixture zstd payload")},
            {QStringLiteral("ts"), QStringLiteral("1700000000000")},
        };
        QVERIFY(store.saveMessage(QStringLiteral("conv-zstd-1"), item, rawObj));

        Db::Database& db = store.databaseForTesting();
        Db::Query check(db);
        QVERIFY(check.exec(QStringLiteral("SELECT raw FROM messages WHERE id = 'msg-zstd-1';")));
        QVERIFY(check.next());
        const QByteArray zstdBlob = check.blobAt(0);
        QVERIFY(zstdBlob.size() >= 4);
        QCOMPARE(static_cast<unsigned char>(zstdBlob.at(0)), 0x28u);
        QCOMPARE(static_cast<unsigned char>(zstdBlob.at(1)), 0xB5u);
        QCOMPARE(static_cast<unsigned char>(zstdBlob.at(2)), 0x2Fu);
        QCOMPARE(static_cast<unsigned char>(zstdBlob.at(3)), 0xFDu);
        check.finish();

        QCOMPARE(store.rawMessage(QStringLiteral("msg-zstd-1")), rawObj);

        Zalos::Core::Models::MessageItem legacyItem = item;
        legacyItem.id = QStringLiteral("msg-zlib-1");
        QVERIFY(store.saveMessage(QStringLiteral("conv-zstd-1"), legacyItem));
        const QJsonObject legacyRaw{
            {QStringLiteral("msgId"), QStringLiteral("msg-zlib-1")},
            {QStringLiteral("uidFrom"), QStringLiteral("u-legacy")},
            {QStringLiteral("content"), QStringLiteral("fixture legacy zlib payload")},
            {QStringLiteral("ts"), QStringLiteral("1700000000001")},
        };
        const QByteArray zlibBlob = qCompress(QJsonDocument(legacyRaw).toJson(QJsonDocument::Compact), 6);
        Db::Query updateLegacy(db);
        updateLegacy.prepare(QStringLiteral("UPDATE messages SET raw = :raw WHERE id = 'msg-zlib-1';"));
        updateLegacy.bindValue(QStringLiteral(":raw"), zlibBlob);
        QVERIFY(updateLegacy.exec());
        updateLegacy.finish();

        QCOMPARE(store.rawMessage(QStringLiteral("msg-zlib-1")), legacyRaw);
    }

    void testLatestOwnMessageIdAtOrBeforeInOfflineStore() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        Zalos::Core::Offline::ZaloOfflineStore store;
        QVERIFY(store.initializeDatabase(tmp.filePath(QStringLiteral("offline.db"))));
        store.bindOwner(QStringLiteral("u-me"));
        QCOMPARE(store.ownerUid(), QStringLiteral("u-me"));
        auto saveMsg = [&store](const QString& convId, const QString& id, qint64 ts, bool isMine) {
            MessageItem m;
            m.id = id;
            m.cliMsgId = QStringLiteral("cli-") + id;
            m.senderId = isMine ? QStringLiteral("u-me") : QStringLiteral("u-peer");
            m.isMine = isMine;
            m.setMessageType(MessageType::Text);
            m.text = QStringLiteral("msg ") + id;
            m.ts = ts;
            QCOMPARE(store.saveMessage(convId, m), !id.startsWith(QLatin1String("local-")));
        };
        const QString conv1 = QStringLiteral("conv-1");
        const QString conv2 = QStringLiteral("conv-2");
        saveMsg(conv1, QStringLiteral("200"), 1000, true);
        saveMsg(conv1, QStringLiteral("201"), 1500, false);
        saveMsg(conv1, QStringLiteral("202"), 2000, true);
        saveMsg(conv1, QStringLiteral("local-9"), 2500, true);
        saveMsg(conv2, QStringLiteral("300"), 1800, true);
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 0), QString());
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 999), QString());
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 1000), QStringLiteral("200"));
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 1500), QStringLiteral("200"));
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 2000), QStringLiteral("202"));
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv1, 3000), QStringLiteral("202"));
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(conv2, 2000), QStringLiteral("300"));
        QCOMPARE(store.latestOwnMessageIdAtOrBefore(QStringLiteral("missing"), 3000), QString());
    }

    void testStyledTextPersistsAcrossOfflineReload() {
        ZaloClient client;
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QVERIFY(client.offlineStore()->initializeDatabase(tmp.filePath(QStringLiteral("offline.db"))));
        client.offlineStore()->bindOwner(QStringLiteral("u-me"));
        client.setLoggedInForTesting(true);
        client.setMyUidForTesting(QStringLiteral("u-me"));
        const QString convId = QStringLiteral("u-styled-peer");
        const QJsonObject raw{
            {"msgId", "88001"},
            {"cliMsgId", "88001"},
            {"uidFrom", "0"},
            {"idTo", convId},
            {"msgType", "webchat"},
            {"ts", QDateTime::currentMSecsSinceEpoch()},
            {"content", "Hello bold"},
            {"params", QStringLiteral(R"({"styles":[{"start":0,"len":5,"st":"b"}]})")}
        };
        const MessageItem item = client.toMessageItemForTesting(raw, false);
        QCOMPARE(item.extra().value(QStringLiteral("styles")).toList().size(), 1);
        QVERIFY(client.offlineStore()->saveMessage(convId, item, raw, false));

        selectConversationSettled(client, convId, QStringLiteral("Styled Peer"), QString());
        const MessageItem reloaded = client.messageModel()->message(convId, QStringLiteral("88001"));
        QCOMPARE(reloaded.extra().value(QStringLiteral("styles")).toList().size(), 1);
        QVERIFY(client.messageModel()->data(client.messageModel()->index(0, 0), MessageModel::RichTextRole)
                    .toString().contains(QStringLiteral("<b>Hello</b>")));
    }

    void testWorkerPragmasAndMediaImportBatch() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QString dbPath = tmp.filePath(QStringLiteral("offline.db"));
        {
            ZaloOfflineStore mainStore;
            QVERIFY(mainStore.initializeDatabase(dbPath));
            QCOMPARE(mainStore.pragmaForTesting(QStringLiteral("cache_size")), QStringLiteral("-4096"));
        }
        auto worker = ZaloOfflineStore::openWorker(dbPath, false);
        QVERIFY(worker != nullptr);
        QCOMPARE(worker->pragmaForTesting(QStringLiteral("cache_size")), QStringLiteral("-1024"));
        QCOMPARE(worker->pragmaForTesting(QStringLiteral("mmap_size")), QStringLiteral("0"));
        QCOMPARE(worker->pragmaForTesting(QStringLiteral("temp_store")), QStringLiteral("2"));

        const QString baseDir = tmp.filePath(QStringLiteral("media"));
        const QString importDir = tmp.filePath(QStringLiteral("import"));
        QDir().mkpath(importDir + QStringLiteral("/media/photos"));
        Zalos::Core::Offline::MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir);
        QVERIFY(archive.bindAccount(QStringLiteral("u-import-batch")));

        const QString impIndex = importDir + QStringLiteral("/media_index.db");
        {
            Db::Database impDb = Db::Database::open(impIndex, Db::OpenMode::ReadWriteCreate);
            QVERIFY(impDb.isOpen());
            QVERIFY(impDb.exec(u"CREATE TABLE media_items (url_hash TEXT PRIMARY KEY, url TEXT NOT NULL, "
                               u"msg_id TEXT NOT NULL, cli_msg_id TEXT NOT NULL DEFAULT '', conv_id TEXT NOT NULL, "
                               u"kind TEXT NOT NULL, local_path TEXT NOT NULL, file_name TEXT NOT NULL DEFAULT '', "
                               u"size_bytes INTEGER NOT NULL DEFAULT 0, msg_ts INTEGER NOT NULL DEFAULT 0, "
                               u"created_at INTEGER NOT NULL DEFAULT 0);"));
            Db::Query ins(impDb);
            QVERIFY(ins.prepare(u"INSERT INTO media_items (url_hash, url, msg_id, cli_msg_id, conv_id, kind, local_path, file_name, size_bytes, msg_ts, created_at) "
                                u"VALUES (?, ?, ?, '', 'c-1', 'photos', ?, '', ?, ?, 0);"));
            for (int i = 0; i < 3; ++i) {
                const QString url = QStringLiteral("https://photo.zdn.vn/batch-%1.jpg").arg(i);
                const QString hash = Zalos::Core::Offline::MediaArchive::urlHashOf(url);
                const QString rel = QStringLiteral("photos/%1.jpg").arg(hash);
                const QByteArray payload = QByteArray("img-") + QByteArray::number(i);
                QVERIFY(writeFixture(importDir + QStringLiteral("/media/") + rel, payload));
                ins.addBindValue(hash);
                ins.addBindValue(url);
                ins.addBindValue(QStringLiteral("m-%1").arg(i));
                ins.addBindValue(rel);
                ins.addBindValue(payload.size());
                ins.addBindValue(1700000000000LL + i);
                QVERIFY(ins.exec());
            }
        }
        QCOMPARE(archive.mergeImportedMedia(importDir, impIndex), 3);
        QCOMPARE(archive.totalFiles(), 3);
        QCOMPARE(archive.mergeImportedMedia(importDir, impIndex), 0);
    }

    void testPhoneSyncV2PartialRunIsNotMarkedComplete() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        V2ImportFixture fixture(QStringLiteral("u-v2-partial"));
        QString status;
        QObject context;
        connect(fixture.sync(), &MHS::stateChanged, &context, [&status](int, const QString& text) { status = text; });

        fixture.begin();
        fixture.sync()->receiveV2BatchForTesting(v2GroupFrame(0, 40), false);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.storedGroup(), 40, 10000);
        fixture.sync()->handleControl({{"act_type", "transfer_sync2"}, {"act", "transfer_error"},
                                       {"data", QJsonObject{{"batchType", 1}, {"idx", 1}, {"isLast", true}, {"errorCode", 7}}}});
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Done), 10000);
        QVERIFY2(status.contains(MHS::v2UnfinishedStatus(true, 2)), qPrintable(status));
        QVERIFY(fixture.syncedMarker() != QLatin1String("1"));
        QVERIFY(fixture.checkpoints().isEmpty());

        fixture.begin();
        fixture.sync()->receiveV2BatchForTesting(v2GroupFrame(0, 40), false);
        fixture.sync()->receiveV2BatchForTesting(v2PeerFrame(100, 5), true);
        QTRY_COMPARE_WITH_TIMEOUT(fixture.sync()->state(), int(MHS::Done), 10000);
        QCOMPARE(fixture.storedGroup(), 40);
        QCOMPARE(fixture.storedPeer(), 5);
        QCOMPARE(fixture.syncedMarker(), QStringLiteral("1"));
        QCOMPARE(fixture.checkpoints().size(), 2);
    }

    void testPhoneSyncResumesFromCheckpointsWithoutTheMarker() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) { return QByteArray(); });
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        session.setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-resume")));
        const auto firstProgress = [&session](const QHash<QString, qint64>& saved) {
            MHS sync(&session);
            sync.setStoreHooks([](const QString&) { return QString(); }, [](const QString&, const QString&) {});
            sync.setCheckpointStore([saved]() { return saved; }, [](const QHash<QString, qint64>&) {});
            QList<int> progress;
            connect(&sync, &MHS::stateChanged, &sync, [&progress](int, const QString&, int value) { progress << value; });
            sync.start(QStringLiteral("u-resume"), QStringLiteral("Fixture PC"));
            const int first = progress.value(0, -1);
            sync.cancel();
            return first;
        };
        QCOMPARE(firstProgress({}), 5);
        QCOMPARE(firstProgress({{QStringLiteral("group/enc-g"), 9000}}), 10);
    }

    void testPhoneBackupKeepsWhatContactMatchingFound() {
        using MHS = Zalos::Core::Sync::MobileHistorySync;
        int answered = 0;
        bool failLater = true;
        TestSupport::LoopbackApi api([&](const TestSupport::LoopbackApi::Request& r) {
            if (!r.target.contains(QStringLiteral("/api/znoise"))) return TestSupport::jsonEnvelope(1);
            const int batch = answered++;
            if (batch > 0 && failLater) return batch % 2 ? TestSupport::jsonEnvelope(0, QJsonObject{}) : TestSupport::jsonEnvelope(1);
            QJsonArray fids;
            for (int i = 0; i < (batch == 0 ? 100 : 20); ++i) fids.append(QStringLiteral("9%1").arg(batch * 1000 + i));
            return TestSupport::jsonEnvelope(0, QJsonObject{{"fids", fids}, {"gids", batch == 0 ? QJsonArray{"8001"} : QJsonArray{}}});
        });
        QNetworkAccessManager network;
        SessionCookieJar cookies;
        ZaloSession session(&network, &cookies);
        session.setLoginInfoForTesting(api.loginInfo(QStringLiteral("u-noise")));

        QTemporaryDir root;
        const QString work = root.filePath("work");
        const auto makeBackup = [&work]() {
            if (!QDir().mkpath(work)) return false;
            auto db = Db::Database::open(QDir(work).filePath("group_2002.db"), Db::OpenMode::ReadWriteCreate);
            Db::Query q(db);
            bool ok = q.exec(QStringLiteral("CREATE TABLE ChatContent (MsgType INTEGER, TimeStamp INTEGER, MsgStatus INTEGER, "
                                            "CliMsgId TEXT, SenderId TEXT, GlbMsgId TEXT, MsgContent TEXT)"))
                && q.prepare(QStringLiteral("INSERT INTO ChatContent VALUES (0,?,1,?,?,?,?)"));
            for (int i = 0; ok && i < 120; ++i) {
                q.addBindValue(1700000000000LL + i);
                q.addBindValue(QString::number(500000 + i));
                q.addBindValue(QString::number(3000 + i));
                q.addBindValue(QString::number(100000 + i));
                q.addBindValue(QStringLiteral("fixture %1").arg(i));
                ok = q.exec();
                q.finish();
            }
            return ok;
        };

        MHS sync(&session);
        sync.setLanguage(QStringLiteral("en"));
        QHash<QString, QString> meta;
        sync.setStoreHooks([&meta](const QString& key) { return meta.value(key); },
                           [&meta](const QString& key, const QString& value) { meta.insert(key, value); });
        int imported = 0;
        QString status;
        connect(&sync, &MHS::messagesImported, &sync, [&imported](const QJsonArray& rows, bool) { imported += int(rows.size()); });
        connect(&sync, &MHS::stateChanged, &sync, [&status](int, const QString& text) { status = text; });

        QVERIFY(makeBackup());
        sync.resolveBackupForTesting(work, QStringLiteral("1111"), QStringLiteral("u-noise"));
        QTRY_COMPARE_WITH_TIMEOUT(sync.state(), int(MHS::Done), 15000);
        QCOMPARE(imported, 100);
        QVERIFY2(status.contains("20 contacts couldn't be matched"), qPrintable(status));
        QVERIFY(meta.value(QStringLiteral("phone_history_synced")) != QLatin1String("1"));
        QCOMPARE(answered, 4);

        answered = 0;
        imported = 0;
        failLater = false;
        QVERIFY(makeBackup());
        sync.resolveBackupForTesting(work, QStringLiteral("1111"), QStringLiteral("u-noise"));
        QTRY_VERIFY_WITH_TIMEOUT(sync.state() == MHS::Done && imported == 120, 15000);
        QCOMPARE(meta.value(QStringLiteral("phone_history_synced")), QStringLiteral("1"));
    }

    void testMediaQueueWaitsForItsNextRetry() {
        using Zalos::Core::Offline::MediaArchive;
        const QNetworkInformation* info = QNetworkInformation::instance();
        if (info && info->reachability() == QNetworkInformation::Reachability::Disconnected) QSKIP("the queue sleeps while offline");
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request&) {
            return QByteArray("HTTP/1.1 500 Busy\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        });
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        archive.setAllowLoopbackForTesting(true);
        const bool photosWere = archive.autoSavePhotos();
        const auto restore = qScopeGuard([&archive, photosWere]() { archive.setAutoSavePhotos(photosWere); });
        archive.setAutoSavePhotos(true);
        QCOMPARE(archive.pumpDelayForTesting(), -1);
        QVERIFY(archive.bindAccount(QStringLiteral("u-queue-retry")));
        QTRY_COMPARE_WITH_TIMEOUT(archive.pumpDelayForTesting(), -1, 3000);

        const auto photo = [](const QString& id, const QString& url) {
            Zalos::Core::Models::MessageItem item;
            item.id = id;
            item.setMessageType(Zalos::Core::Models::MessageType::Image);
            item.setMediaUrl(url);
            item.ts = 1796100000000LL;
            return item;
        };
        const auto queued = [&archive](const QString& id) {
            auto db = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWrite);
            Db::Query q(db);
            if (!q.prepare(QStringLiteral("SELECT state, next_retry_ms FROM media_queue WHERE msg_id = ?"))) return QPair<QString, qint64>();
            q.addBindValue(id);
            return q.exec() && q.next() ? QPair<QString, qint64>(q.textAt(0), q.int64At(1)) : QPair<QString, qint64>();
        };

        archive.enqueueMessage(QStringLiteral("conv-1"), photo(QStringLiteral("m-busy"), api.baseUrl() + QStringLiteral("/busy.jpg")));
        QTRY_COMPARE_WITH_TIMEOUT(api.total(), 1, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(archive.pumpDelayForTesting() > 5000, 5000);
        QVERIFY(archive.pumpDelayForTesting() <= 33000);
        QCOMPARE(queued(QStringLiteral("m-busy")).first, QStringLiteral("pending"));
        QCOMPARE(api.total(), 1);

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        archive.failHostForTesting(QStringLiteral("f9-zpcloud.zdn.vn"));
        archive.enqueueMessage(QStringLiteral("conv-1"),
                               photo(QStringLiteral("m-held"), QStringLiteral("https://f9-zpcloud.zdn.vn/fixture/held.jpg")));
        QTRY_VERIFY_WITH_TIMEOUT(queued(QStringLiteral("m-held")).second > now + MediaArchive::kSslHostHoldMs / 2, 5000);
        QCOMPARE(queued(QStringLiteral("m-held")).first, QStringLiteral("pending"));

        archive.unbindAccount();
        QCOMPARE(archive.pumpDelayForTesting(), -1);
        archive.setAutoSavePhotos(false);
        QVERIFY(archive.bindAccount(QStringLiteral("u-queue-retry")));
        QTRY_COMPARE_WITH_TIMEOUT(archive.pumpDelayForTesting(), -1, 3000);
        QCOMPARE(api.total(), 1);
        archive.unbindAccount();
    }

    void testMediaQueueRequeuesBlockedRowsOnce() {
        using Zalos::Core::Offline::MediaArchive;
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        const bool photosWere = archive.autoSavePhotos();
        const auto restore = qScopeGuard([&archive, photosWere]() { archive.setAutoSavePhotos(photosWere); });
        archive.setAutoSavePhotos(false);
        const QString uid = QStringLiteral("u-queue-blocked");
        QVERIFY(archive.bindAccount(uid));
        const QString indexPath = archive.indexDatabasePath();
        archive.unbindAccount();

        const auto run = [&indexPath](const QString& sql) {
            auto db = Db::Database::open(indexPath, Db::OpenMode::ReadWrite);
            return db.isOpen() && db.exec(sql);
        };
        const auto row = [&indexPath](const QString& id) {
            auto db = Db::Database::open(indexPath, Db::OpenMode::ReadWrite);
            Db::Query q(db);
            if (!q.prepare(QStringLiteral("SELECT state, attempts FROM media_queue WHERE msg_id = ?"))) return QString();
            q.addBindValue(id);
            return q.exec() && q.next() ? QStringLiteral("%1:%2").arg(q.textAt(0)).arg(q.int64At(1)) : QString();
        };
        const auto addBlocked = [&run](const QString& id, const QString& url) {
            return run(QStringLiteral("INSERT INTO media_queue (url_hash, url, msg_id, conv_id, kind, attempts, state) "
                                      "VALUES ('%1', '%2', '%3', 'conv-1', 'photos', 2, 'blocked');")
                           .arg(MediaArchive::urlHashOf(url), url, id));
        };
        QVERIFY(addBlocked(QStringLiteral("m-new-host"), QStringLiteral("https://f1.flchat.vn/fixture/a.jpg")));
        QVERIFY(addBlocked(QStringLiteral("m-redirected"), QStringLiteral("https://f1.dlfl.vn/fixture/b.jpg")));
        QVERIFY(addBlocked(QStringLiteral("m-lookalike"), QStringLiteral("https://evilflchat.vn/fixture/c.jpg")));
        QVERIFY(run(QStringLiteral("PRAGMA user_version = 1;")));

        QVERIFY(archive.bindAccount(uid));
        QCOMPARE(row(QStringLiteral("m-new-host")), QStringLiteral("pending:0"));
        QCOMPARE(row(QStringLiteral("m-redirected")), QStringLiteral("pending:0"));
        QCOMPARE(row(QStringLiteral("m-lookalike")), QStringLiteral("blocked:2"));
        archive.unbindAccount();

        QVERIFY(run(QStringLiteral("UPDATE media_queue SET state = 'blocked', attempts = 1 WHERE msg_id = 'm-redirected';")));
        QVERIFY(archive.bindAccount(uid));
        QCOMPARE(row(QStringLiteral("m-redirected")), QStringLiteral("blocked:1"));
        archive.unbindAccount();
    }

    void testMediaQueueFollowsRedirects() {
        using Zalos::Core::Offline::MediaArchive;
        const QNetworkInformation* info = QNetworkInformation::instance();
        if (info && info->reachability() == QNetworkInformation::Reachability::Disconnected) QSKIP("the queue sleeps while offline");
        TestSupport::LoopbackApi api([](const TestSupport::LoopbackApi::Request& request) {
            const auto redirect = [](const QByteArray& location) -> QByteArray {
                return "HTTP/1.1 301 Moved\r\nLocation: " + location + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            };
            if (request.target == QLatin1String("/moved.jpg")) return redirect("/final.jpg");
            if (request.target == QLatin1String("/loop.jpg")) return redirect("/loop.jpg");
            if (request.target == QLatin1String("/private.jpg")) return redirect("https://10.0.0.8/fixture.jpg");
            if (request.target == QLatin1String("/other.jpg")) return redirect("https://cdn.fixture.invalid/fixture.jpg");
            return QByteArray("HTTP/1.1 200 OK\r\nContent-Length: 7\r\nConnection: close\r\n\r\nfixture");
        });
        QTemporaryDir baseDir;
        QTemporaryDir cacheDir;
        MediaArchive archive;
        archive.setBaseDirectoryForTesting(baseDir.path());
        archive.setCacheDirectoryForTesting(cacheDir.path());
        archive.setAllowLoopbackForTesting(true);
        const bool photosWere = archive.autoSavePhotos();
        const auto restore = qScopeGuard([&archive, photosWere]() { archive.setAutoSavePhotos(photosWere); });
        archive.setAutoSavePhotos(true);
        QVERIFY(archive.bindAccount(QStringLiteral("u-queue-redirect")));

        const auto enqueue = [&archive, &api](const QString& name) {
            Zalos::Core::Models::MessageItem item;
            item.id = QStringLiteral("m-") + name;
            item.setMessageType(Zalos::Core::Models::MessageType::Image);
            item.setMediaUrl(api.baseUrl() + QLatin1Char('/') + name + QStringLiteral(".jpg"));
            item.ts = 1796100000000LL;
            archive.enqueueMessage(QStringLiteral("conv-1"), item);
            return item.mediaUrl();
        };
        const auto stateOf = [&archive](const QString& name) {
            auto db = Db::Database::open(archive.indexDatabasePath(), Db::OpenMode::ReadWrite);
            Db::Query q(db);
            if (!q.prepare(QStringLiteral("SELECT state FROM media_queue WHERE msg_id = ?"))) return QString();
            q.addBindValue(QStringLiteral("m-") + name);
            return q.exec() && q.next() ? q.textAt(0) : QString();
        };

        const QString moved = enqueue(QStringLiteral("moved"));
        QTRY_VERIFY_WITH_TIMEOUT(!archive.localPathForUrl(moved).isEmpty(), 5000);
        QCOMPARE(api.count(QStringLiteral("/final.jpg")), 1);

        enqueue(QStringLiteral("loop"));
        QTRY_COMPARE_WITH_TIMEOUT(stateOf(QStringLiteral("loop")), QStringLiteral("blocked"), 5000);
        QCOMPARE(api.count(QStringLiteral("/loop.jpg")), 4);

        enqueue(QStringLiteral("private"));
        QTRY_COMPARE_WITH_TIMEOUT(stateOf(QStringLiteral("private")), QStringLiteral("blocked"), 5000);

        enqueue(QStringLiteral("other"));
        QTRY_VERIFY_WITH_TIMEOUT(archive.pumpDelayForTesting() > 5000, 30000);
        QCOMPARE(stateOf(QStringLiteral("other")), QStringLiteral("pending"));
        QCOMPARE(api.count(QStringLiteral("/other.jpg")), 1);
        archive.unbindAccount();
    }

    void testDownloadResumeHeaderRules() {
        using namespace Zalos::Core::Network::DownloadResume;
        const Head first{200, "100", {}, "bytes", "\"v1\"", {}};
        const auto firstWith = [&first](auto change) {
            Head head = first;
            change(head);
            return resumableTag(head);
        };
        QCOMPARE(resumableTag(first), QByteArray("\"v1\""));
        QCOMPARE(firstWith([](Head& h) { h.acceptRanges = "none, Bytes"; }), QByteArray("\"v1\""));
        QCOMPARE(firstWith([](Head& h) { h.contentEncoding = "identity"; }), QByteArray("\"v1\""));
        QVERIFY(firstWith([](Head& h) { h.status = 206; }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.acceptRanges = "none"; }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.acceptRanges.clear(); }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.etag = "W/\"v1\""; }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.etag = "v1"; }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.etag = "\"v1\", \"v2\""; }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.etag.clear(); }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.contentLength.clear(); }).isEmpty());
        QVERIFY(firstWith([](Head& h) { h.contentEncoding = "gzip"; }).isEmpty());
        QCOMPARE(announcedLength(first), qint64(100));
        QCOMPARE(announcedLength(Head{200, "100", "gzip", {}, {}, {}}), qint64(-1));
        QCOMPARE(announcedLength(Head{200, "-5", {}, {}, {}, {}}), qint64(-1));

        const Head next{206, "60", {}, {}, "\"v1\"", "bytes 40-99/100"};
        const auto answerWith = [&next](auto change) {
            Head head = next;
            change(head);
            return answerOf(head, "\"v1\"", 40, 100);
        };
        QVERIFY(answerOf(next, "\"v1\"", 40, 100) == Answer::Continue);
        QVERIFY(answerOf(next, {}, 40, 100) == Answer::Refuse);
        QVERIFY(answerWith([](Head& h) { h.status = 200; }) == Answer::Restart);
        QVERIFY(answerWith([](Head& h) { h.status = 416; }) == Answer::Refuse);
        QVERIFY(answerWith([](Head& h) { h.etag = "\"v2\""; }) == Answer::Refuse);
        QVERIFY(answerWith([](Head& h) { h.etag.clear(); }) == Answer::Refuse);
        QVERIFY(answerWith([](Head& h) { h.contentEncoding = "gzip"; }) == Answer::Refuse);
        QVERIFY(answerWith([](Head& h) { h.status = 200; h.contentEncoding = "gzip"; }) == Answer::Refuse);
        for (const char* range : {"", "bytes 39-99/100", "bytes 41-99/100", "bytes 40-98/100", "bytes 40-99/101", "bytes 40-99/*",
                                  "bytes */100", "items 40-99/100"}) {
            QVERIFY2(answerWith([range](Head& h) { h.contentRange = range; }) == Answer::Refuse, range);
        }

        QNetworkRequest base(QUrl(QStringLiteral("https://f9-zpcloud.zdn.vn/fixture.bin")));
        base.setRawHeader("Accept", "*/*");
        const QNetworkRequest resumed = requestFrom(base, "\"v1\"", 40);
        QCOMPARE(resumed.url(), base.url());
        QCOMPARE(resumed.rawHeader("Accept"), QByteArray("*/*"));
        QCOMPARE(resumed.rawHeader("Range"), QByteArray("bytes=40-"));
        QCOMPARE(resumed.rawHeader("If-Range"), QByteArray("\"v1\""));
        QCOMPARE(resumed.rawHeader("Accept-Encoding"), QByteArray("identity"));

        QVERIFY(isTransient(QNetworkReply::RemoteHostClosedError));
        QVERIFY(isTransient(QNetworkReply::HostNotFoundError));
        QVERIFY(!isTransient(QNetworkReply::OperationCanceledError));
        QVERIFY(!isTransient(QNetworkReply::ContentAccessDenied));
        QVERIFY(!isTransient(QNetworkReply::SslHandshakeFailedError));
        QVERIFY(delayMs(0) < delayMs(1) && delayMs(1) < delayMs(2));
    }

    void testDownloadContinuesAfterTheConnectionBreaks() {
        QCOMPARE(DownloadResume::delayMs(0), 1000);
        QCOMPARE(DownloadResume::delayMs(1), 2000);
        QCOMPARE(DownloadResume::delayMs(2), 4000);
        QCOMPARE(FileTransfers::kAvailabilityWaitMs, 4000);
        const QByteArray body = downloadFixture(60000, 1);
        for (const bool throughCurl : {false, true}) {
            QByteArray condition;
            QByteArray encoding;
            qsizetype start = -1;
            DownloadFixture fixture(throughCurl, [&](const TestSupport::LoopbackApi::Request& r) {
                if (r.sequence == 1) return downloadAnswer("200 OK", kRangedV1, body.left(20000), body.size());
                start = resumeStart(r);
                condition = requestHeader(r, "if-range");
                encoding = requestHeader(r, "accept-encoding");
                return downloadAnswer("206 Partial Content", kRangedV1 + contentRangeHeader(start, body.size()), body.mid(start));
            });
            QVERIFY(fixture.run());
            QCOMPARE(fixture.error, QString());
            QCOMPARE(fixture.api.total(), 2);
            QVERIFY2(start > 0 && start <= 20000, qPrintable(QString::number(start)));
            QCOMPARE(condition, QByteArray("\"v1\""));
            QCOMPARE(encoding, QByteArray("identity"));
            QVERIFY(fixture.saved() == body);
            QCOMPARE(fixture.leftovers(), QStringList{QStringLiteral("fixture.bin")});
            QVERIFY(!fixture.progress.isEmpty());
            QVERIFY(fixture.progressNeverDrops());
            for (const auto& step : std::as_const(fixture.progress)) QCOMPARE(step.second, qint64(body.size()));
            QCOMPARE(fixture.progress.last().first, qint64(body.size()));
            QCOMPARE(fixture.finished, 1);
        }
    }

    void testDownloadRestartsWhenTheFileChanged() {
        const QByteArray before = downloadFixture(60000, 1);
        const QByteArray after = downloadFixture(45000, 7);
        for (const bool throughCurl : {false, true}) {
            DownloadFixture fixture(throughCurl, [&](const TestSupport::LoopbackApi::Request& r) {
                if (r.sequence == 1) return downloadAnswer("200 OK", kRangedV1, before.left(20000), before.size());
                return downloadAnswer("200 OK", "Accept-Ranges: bytes\r\nETag: \"v2\"\r\n", after);
            });
            QVERIFY(fixture.run());
            QCOMPARE(fixture.error, QString());
            QCOMPARE(fixture.api.total(), 2);
            QVERIFY(fixture.saved() == after);
            QVERIFY(fixture.progressNeverDrops());
        }
    }

    void testDownloadRefusesUnsafeContinuations() {
        const QByteArray body = downloadFixture(60000, 1);
        const QByteArray partial = "206 Partial Content";
        struct Case {
            const char* name;
            std::function<QByteArray(qsizetype start)> answer;
            QString error;
        };
        const QString broken = QStringLiteral("connection_closed");
        const QList<Case> cases{
            {"other tag", [&](qsizetype start) {
                 return downloadAnswer(partial, "ETag: \"v2\"\r\n" + contentRangeHeader(start, body.size()), body.mid(start));
             }, broken},
            {"other start", [&](qsizetype start) {
                 return downloadAnswer(partial, kRangedV1 + contentRangeHeader(start - 1, body.size()), body.mid(start - 1));
             }, broken},
            {"other total", [&](qsizetype start) {
                 return downloadAnswer(partial, kRangedV1 + contentRangeHeader(start, body.size() + 1), body.mid(start) + 'x');
             }, broken},
            {"no range", [&](qsizetype start) { return downloadAnswer(partial, kRangedV1, body.mid(start)); }, broken},
            {"short body", [&](qsizetype start) {
                 return downloadAnswer(partial, kRangedV1 + contentRangeHeader(start, body.size()), body.mid(start, 10));
             }, broken},
            {"http error", [&](qsizetype) { return downloadAnswer("416 Range Not Satisfiable", {}, {}); }, QStringLiteral("HTTP 416")},
        };
        for (const Case& c : cases) {
            DownloadFixture fixture(false, [&](const TestSupport::LoopbackApi::Request& r) {
                if (r.sequence == 1) return downloadAnswer("200 OK", kRangedV1, body.left(20000), body.size());
                return c.answer(resumeStart(r));
            });
            QVERIFY2(fixture.run(), c.name);
            QVERIFY2(fixture.error == c.error, qPrintable(QLatin1String(c.name) + QStringLiteral(": ") + fixture.error));
            QVERIFY2(fixture.api.total() == 2, c.name);
            QVERIFY2(fixture.leftovers().isEmpty(), c.name);
        }
    }

    void testDownloadWithoutSafeRangesFailsOnce() {
        const QByteArray body = downloadFixture(60000, 1);
        for (const bool throughCurl : {false, true}) {
            for (const QByteArray& headers : {QByteArray("ETag: \"v1\"\r\n"), QByteArray("Accept-Ranges: bytes\r\n"),
                                              QByteArray("Accept-Ranges: bytes\r\nETag: W/\"v1\"\r\n")}) {
                DownloadFixture fixture(throughCurl, [&](const TestSupport::LoopbackApi::Request&) {
                    return downloadAnswer("200 OK", headers, body.left(20000), body.size());
                });
                QVERIFY(fixture.run());
                QCOMPARE(fixture.error, QStringLiteral("connection_closed"));
                QCOMPARE(fixture.api.total(), 1);
                QVERIFY(fixture.leftovers().isEmpty());
            }
        }
    }

    void testDownloadStopsAfterThreeResumes() {
        const QByteArray body = downloadFixture(60000, 1);
        DownloadFixture fixture(false, [&](const TestSupport::LoopbackApi::Request& r) {
            if (r.sequence == 1) return downloadAnswer("200 OK", kRangedV1, body.left(10000), body.size());
            const qsizetype start = resumeStart(r);
            return downloadAnswer("206 Partial Content", kRangedV1 + contentRangeHeader(start, body.size()), body.mid(start, 10000),
                                  body.size() - start);
        });
        QVERIFY(fixture.run(40000));
        QCOMPARE(fixture.error, QStringLiteral("connection_closed"));
        QCOMPARE(fixture.api.total(), 1 + DownloadResume::kMaxResumes);
        QVERIFY(fixture.progressNeverDrops());
        QVERIFY(fixture.leftovers().isEmpty());
    }

    void testDownloadCancelWhileWaitingToResume() {
        const QByteArray body = downloadFixture(60000, 1);
        DownloadFixture fixture(false, [&](const TestSupport::LoopbackApi::Request&) {
            return downloadAnswer("200 OK", kRangedV1, body.left(20000), body.size());
        }, 250, 150);
        fixture.start();
        QTRY_COMPARE_WITH_TIMEOUT(fixture.api.total(), 1, 5000);
        QTest::qWait(80);
        QCOMPARE(fixture.finished, 0);
        QVERIFY(!QFile::exists(fixture.path()));
        QVERIFY(fixture.cancel);
        fixture.cancel();
        QCOMPARE(fixture.finished, 1);
        QCOMPARE(fixture.error, QStringLiteral("cancelled"));
        QVERIFY(fixture.leftovers().isEmpty());
        QTest::qWait(350);
        QCOMPARE(fixture.api.total(), 1);
        QCOMPARE(fixture.finished, 1);
    }
};

int runDataTests(int argc, char** argv, int shard, int shards) {
    static const QList<QByteArray> heavy{"testHistoryImportMemoryFootprint",
                                         "testMediaArchiveLifecycleAndPolicy",
                                         "testMemoryBudgetBreakdown"};
    return runShardedSuite<TestSystemData>(argc, argv, shard, shards, heavy);
}

#include "test_system_data.moc"
