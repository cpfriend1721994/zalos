#include <QTest>
#include <QProcess>
#include <QTemporaryDir>
#include <QFile>
#include "core/offline/pc_backup.h"

using namespace Zalos::Core::Offline;
static PcBackup::KeyPtr testKey(const QByteArray& bytes) { return std::make_shared<PcBackup::Key>(bytes); }
class TestPcBackup : public QObject {
    Q_OBJECT
private slots:
    void loginKeyIsOwnedByTheOperation() {
        const QByteArray value("0123456789abcdef0123456789abcdef");
        auto response = [&](const QByteArray& uid) {
            return QByteArray("{\"data\":{\"uid\":\"") + uid + "\", \"dkey\" : \"" + value + "\"},\"error_code\":0}";
        };
        auto plain = response("7");
        const auto key = PcBackup::takeLoginKey(plain, "7");
        QVERIFY(key);
        QCOMPARE(key->bytes(), value);
        QCOMPARE(plain, QByteArray(plain.size(), '\0'));
        plain = response("8");
        QVERIFY(!PcBackup::takeLoginKey(plain, "7"));
        QCOMPARE(plain, QByteArray(plain.size(), '\0'));
    }
    void readsNumericTypesWithoutAName() {
        auto typeOf = [](int code) {
            return PcBackup::toWire({{"msgId", "1"}, {"fromUid", "42"}, {"toUid", "7"}, {"msgType", code}, {"message", QJsonObject{}}})
                .value("msgType").toString();
        };
        for (const int code : {3, 31}) QCOMPARE(typeOf(code), QStringLiteral("chat.voice"));
        for (const int code : {5, 37}) QCOMPARE(typeOf(code), QStringLiteral("chat.doodle"));
        const QJsonObject wire{{"msgId", "1"}, {"msgType", "chat.doodle"}, {"uidFrom", "42"}, {"idTo", "7"}, {"content", QJsonObject{}}};
        QJsonObject pc = PcBackup::toPc(wire, "7", false);
        pc.remove("originMsgType");
        QCOMPARE(PcBackup::toWire(pc).value("msgType").toString(), QStringLiteral("chat.doodle"));
    }
    void stripsLocalMediaFromRawRecord() {
        const QJsonObject pc{{"msgId", "1"}, {"fromUid", "7"}, {"toUid", "42"}, {"originMsgType", "chat.video.msg"},
            {"localPath", "/tmp/private.mp4"}, {"message", QJsonObject{
                {"thumbUrl", "file:///tmp/private.png"}, {"oriUrl", "https://example.test/video.mp4"},
                {"params", "{\"hd\":\"file:///tmp/private.mp4\",\"width\":320}"}}}};
        const auto raw = PcBackup::toWire(pc);
        const auto encoded = QJsonDocument(raw).toJson(QJsonDocument::Compact);
        QVERIFY(!encoded.contains("/tmp/private"));
        QVERIFY(encoded.contains("https://example.test/video.mp4"));
        QVERIFY(encoded.contains("320"));
    }
    void hdOnlyPhotoUsesHdLink() {
        const QString hd = "https://example.test/photo-hd.jpg";
        const auto photo = PcBackup::toWire({{"msgId", "1"}, {"fromUid", "42"}, {"toUid", "7"}, {"originMsgType", "chat.photo"},
                                             {"message", QJsonObject{{"hdUrl", hd}}}});
        QCOMPARE(photo.value("content").toObject().value("href").toString(), hd);
        QCOMPARE(photo.value("content").toObject().value("thumb").toString(), hd);
        const QString playback = "https://example.test/clip.mp4";
        const auto video = PcBackup::toWire({{"msgId", "2"}, {"fromUid", "42"}, {"toUid", "7"}, {"originMsgType", "chat.video.msg"},
                                             {"message", QJsonObject{{"normalUrl", playback}}}});
        QCOMPARE(video.value("content").toObject().value("href").toString(), playback);
        QVERIFY(!video.value("content").toObject().contains("thumb"));
    }
    void recordMapping() {
        const QJsonObject pc{{"msgId", "9007199254740993"}, {"cliMsgId", "44"},
            {"fromUid", "42"}, {"toUid", "42"}, {"originMsgType", "webchat"},
            {"message", "hello"}, {"sendDttm", "1796100000000"}, {"msgType", 1}};
        const auto wire = PcBackup::toWire(pc);
        QCOMPARE(wire.value("uidFrom").toString(), QString("42"));
        QCOMPARE(wire.value("content").toString(), QString("hello"));
        QCOMPARE(wire.value("msgType").toString(), QString("webchat"));
        QCOMPARE(wire.value("ts").toVariant().toLongLong(), 1796100000000LL);
        const auto restored = PcBackup::toPc(wire, "7", false);
        QCOMPARE(restored.value("msgId"), pc.value("msgId"));
        QCOMPARE(restored.value("message"), pc.value("message"));
        QCOMPARE(restored.value("toUid"), pc.value("toUid"));
        QVERIFY(restored.value("z_parsedTokens").isNull());
    }
    void resourcesAndMediaMapping() {
        QJsonObject wire{{"msgId", "123"}, {"cliMsgId", "55"}, {"uidFrom", "0"},
            {"idTo", "99"}, {"msgType", "chat.photo"}, {"ts", 1796100000000LL},
            {"content", QJsonObject{{"href", "https://example.test/p.jpg"}, {"thumb", "https://example.test/t.jpg"}}}};
        const auto pc = PcBackup::toPc(wire, "7", true);
        QCOMPARE(pc.value("msgType").toInt(), 2);
        QCOMPARE(pc.value("toUid").toString(), QString("g99"));
        QCOMPARE(pc.value("message").toObject().value("oriUrl").toString(), QString("https://example.test/p.jpg"));
        const auto rebuilt = PcBackup::toWire(pc);
        QCOMPARE(rebuilt.value("content").toObject().value("href").toString(), QString("https://example.test/p.jpg"));
        const auto path = PcBackup::resourcePath(pc, "https://example.test/p.jpg", "photos", "7");
        const auto md5 = QCryptographicHash::hash("https://example.test/p.jpg", QCryptographicHash::Md5).toHex();
        QCOMPARE(path, "7/ZaloDownloads/resource/g99/picture/55_7_g99_" + md5 + ".jpg");
        QCOMPARE(PcBackup::resourcePath(pc, "", "voice", "7"), QString("7/ZaloDownloads/resource/g99/voice/55_7_g99"));
        auto unsafe = pc; unsafe["toUid"] = "../../escape";
        QVERIFY(PcBackup::resourcePath(unsafe, "", "files", "7").isEmpty());
        auto body = wire.value("content").toObject(); body["params"] = "{\"hd\":\"\"}"; wire["content"] = body;
        QCOMPARE(PcBackup::toPc(wire, "7", true).value("message").toObject().value("oriUrl").toString(), QString("https://example.test/p.jpg"));
        auto emptyOriginal = pc; body = pc.value("message").toObject(); body["oriUrl"] = ""; body["normalUrl"] = "https://example.test/normal.jpg"; emptyOriginal["message"] = body;
        QCOMPARE(PcBackup::toWire(emptyOriginal).value("content").toObject().value("href").toString(), QString("https://example.test/normal.jpg"));
    }
    void independentArchive() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QProcess python;
        python.start("python3", {"-c", R"PY(
import io, tarfile, sys, hashlib, ctypes as c
root = sys.argv[1]
with tarfile.open(root+'/plain.tar', 'w', format=tarfile.USTAR_FORMAT) as t:
    for table, data in [('zmessage', b'{"msgId":"9007199254740993","fromUid":"42","toUid":"7","originMsgType":"webchat","message":"hello","sendDttm":"1796100000000"}\n'), ('zconversation', b'{"userId":"42","isGroup":0}\n')]:
        i = tarfile.TarInfo('7/ZaloDownloads/database/7_'+table+'.zdb')
        i.size = len(data)
        t.addfile(i, io.BytesIO(data))
key = b'0123456789abcdef0123456789abcdef'
lib = c.CDLL('libcrypto.so.3')
lib.EVP_CIPHER_CTX_new.restype = c.c_void_p
lib.EVP_aes_256_cbc.restype = c.c_void_p
lib.EVP_EncryptInit_ex.argtypes = [c.c_void_p,c.c_void_p,c.c_void_p,c.c_char_p,c.c_char_p]
lib.EVP_EncryptUpdate.argtypes = [c.c_void_p,c.c_void_p,c.POINTER(c.c_int),c.c_char_p,c.c_int]
lib.EVP_EncryptFinal_ex.argtypes = [c.c_void_p,c.c_void_p,c.POINTER(c.c_int)]
lib.EVP_CIPHER_CTX_free.argtypes = [c.c_void_p]
def encrypt(plain, name):
    ctx = lib.EVP_CIPHER_CTX_new()
    assert lib.EVP_EncryptInit_ex(ctx,lib.EVP_aes_256_cbc(),None,hashlib.sha256(key).digest(),b'zie'+key[:13]) == 1
    out = c.create_string_buffer(len(plain)+32)
    n = c.c_int()
    assert lib.EVP_EncryptUpdate(ctx,out,c.byref(n),plain,len(plain)) == 1
    end = c.c_int()
    assert lib.EVP_EncryptFinal_ex(ctx,c.byref(out,n.value),c.byref(end)) == 1
    open(root+'/'+name+'.zl.zip','wb').write(out.raw[:n.value+end.value])
    lib.EVP_CIPHER_CTX_free(ctx)
plain = open(root+'/plain.tar','rb').read()
encrypt(plain,'test')
def extra_archive(name, path, payload, replace_message=False):
    out = io.BytesIO()
    with tarfile.open(fileobj=io.BytesIO(plain)) as original, tarfile.open(fileobj=out,mode='w') as target:
        for m in original:
            if replace_message and m.name.endswith('_zmessage.zdb'):
                continue
            target.addfile(m,original.extractfile(m))
        m=tarfile.TarInfo(path); m.size=len(payload)
        target.addfile(m,io.BytesIO(payload))
    encrypt(out.getvalue(),name)
extra_archive('unknown-layout','7/ZaloDownloads/unexpected/payload',b'data')
import sqlite3
db=sqlite3.connect(root+'/wrong.db')
db.execute('create table wrong_schema (id text)')
db.commit(); db.close()
extra_archive('sqlite','7/ZaloDownloads/database/7_zmessage.zdb',open(root+'/wrong.db','rb').read(),True)
tarfs = bytearray(plain)
pos = 0
while any(tarfs[pos:pos+512]):
    header = tarfs[pos:pos+512]
    size = int(header[124:136].strip(b'\0 '),8)
    checksum = sum(header[:148])+8*32+sum(header[156:])
    tarfs[pos+148:pos+156] = ('%06o ' % checksum).encode()+b'\0'
    pos += 512+((size+511)//512)*512
encrypt(bytes(tarfs),'tarfs')
oversized = bytearray(plain)
oversized[124:136] = ('%011o' % (1 << 31)).encode()+b'\0'
oversized[148:156] = b' '*8
oversized[148:156] = ('%06o' % sum(oversized[:512])).encode()+b'\0 '
encrypt(bytes(oversized), 'oversized-entry')
import gzip
encrypt(gzip.compress(b'\0'*(16 << 20)),'nested-compression')
encrypt(plain[:600], 'truncated-tar')
bad = bytearray(plain); bad[0] ^= 1
encrypt(bytes(bad), 'bad-checksum')
encrypt(plain+b'x', 'trailer')
for mode in ['traversal','symlink','hardlink','pax-traversal','invalid-json','duplicate']:
    out = io.BytesIO()
    with tarfile.open(fileobj=out, mode='w', format=tarfile.PAX_FORMAT) as t:
        if mode in ['traversal','pax-traversal']:
            i=tarfile.TarInfo('../escape' if mode=='traversal' else 'safe')
            if mode=='pax-traversal': i.pax_headers={'path':'../escape'}
        elif mode in ['symlink','hardlink']:
            i=tarfile.TarInfo('7/ZaloDownloads/link');i.type=tarfile.SYMTYPE if mode=='symlink' else tarfile.LNKTYPE;i.linkname='/tmp'
        else:
            i=tarfile.TarInfo('7/ZaloDownloads/database/7_zmessage.zdb');i.size=3
        t.addfile(i, io.BytesIO(b'bad'))
        if mode=='invalid-json':
            conv=tarfile.TarInfo('7/ZaloDownloads/database/7_zconversation.zdb');conv.size=16
            t.addfile(conv,io.BytesIO(b'{"userId":"42"}\n '))
        if mode=='duplicate':t.addfile(i,io.BytesIO(b'bad'))
    encrypt(out.getvalue(),mode)
)PY", tmp.path()});
        QVERIFY(python.waitForFinished());
        QVERIFY2(python.exitCode() == 0, python.readAllStandardError().constData());
        std::atomic<bool> cancel{false};
        QString error;
        const QByteArray key("0123456789abcdef0123456789abcdef");
        QVERIFY2(PcBackup::unpack(tmp.filePath("test.zl.zip"), tmp.filePath("out"), "7", testKey(key), cancel, &error), qPrintable(error));
        const auto messageMember = PcBackup::databasePath({}, "7", "zmessage");
        QVERIFY(QFile::exists(PcBackup::extractedPath(tmp.filePath("out"), messageMember)));
        QVERIFY(!QFile::exists(PcBackup::databasePath(tmp.filePath("out"), "7", "zmessage")));
        QVERIFY2(PcBackup::unpack(tmp.filePath("tarfs.zl.zip"), tmp.filePath("tarfs"), "7", testKey(key), cancel, &error), qPrintable(error));
        QVERIFY(!PcBackup::unpack(tmp.filePath("test.zl.zip"), tmp.filePath("wrong-account"), "8", testKey(key), cancel, &error));
        QVERIFY(!PcBackup::unpack(tmp.filePath("test.zl.zip"), tmp.filePath("wrong-key"), "7", testKey(QByteArray(32, 'f')), cancel, &error));
        for (const QString& attack : {"traversal", "symlink", "hardlink", "pax-traversal", "duplicate",
                                     "truncated-tar", "bad-checksum", "trailer", "oversized-entry", "nested-compression"}) {
            QVERIFY2(!PcBackup::unpack(tmp.filePath(attack + ".zl.zip"), tmp.filePath(attack), "7", testKey(key), cancel, &error), qPrintable(attack));
        }
        QVERIFY(!QFile::exists(tmp.filePath("escape")));
        QVERIFY(!PcBackup::unpack(tmp.filePath("unknown-layout.zl.zip"), tmp.filePath("unknown-layout"), "7", testKey(key), cancel, &error));
        QVERIFY(QDir(tmp.filePath("unknown-layout")).entryList(QDir::Files).isEmpty());
        QVERIFY2(PcBackup::unpack(tmp.filePath("invalid-json.zl.zip"), tmp.filePath("invalid-json"), "7", testKey(key), cancel, &error), qPrintable(error));
        QVERIFY2(PcBackup::unpack(tmp.filePath("sqlite.zl.zip"), tmp.filePath("sqlite"), "7", testKey(key), cancel, &error), qPrintable(error));
        const auto destination = tmp.filePath("existing.zl.zip");
        QFile existing(destination); QVERIFY(existing.open(QIODevice::WriteOnly)); existing.write("keep"); existing.close();
        cancel = true;
        QVERIFY(!PcBackup::unpack(tmp.filePath("test.zl.zip"), tmp.filePath("cancel"), "7", testKey(key), cancel, &error));
        QVERIFY(!PcBackup::pack(tmp.filePath("out"), destination, testKey(key), cancel, &error));
        QVERIFY(existing.open(QIODevice::ReadOnly)); QCOMPARE(existing.readAll(), QByteArray("keep"));
        existing.close();
        cancel = false;
        QVERIFY(existing.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadOther));
        QVERIFY2(PcBackup::pack(tmp.filePath("out"), destination, testKey(key), cancel, &error), qPrintable(error));
        QVERIFY(!(existing.permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup
                    | QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther)));
        const auto alias = tmp.filePath("alias.zl.zip");
        QVERIFY(QFile::link(destination, alias));
        QVERIFY(!PcBackup::pack(tmp.filePath("out"), alias, testKey(key), cancel, &error));
    }
};
QTEST_GUILESS_MAIN(TestPcBackup)
#include "test_pc_backup.moc"
