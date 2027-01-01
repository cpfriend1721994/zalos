#include <QTest>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include <QRandomGenerator>

#include "network/bank_catalog.h"
#include "network/bank_directory.h"
#include "network/vietqr.h"
#include "base/user_agent.h"
#include "network/zalo_crypto.h"

using namespace Zalos::Core;
using namespace Zalos::Core::Network;

class TestProtocol : public QObject {
    Q_OBJECT

private slots:
    void paramsEncryptorMatchesZcaJs() {
        const ZaloCrypto::ParamsEncryptor enc(30, "test-imei", 1700000000000LL, "a1b2c3d4e5");
        QCOMPARE(enc.zcid(), QString("D030581B24D15348598F1FC1D1CE6BDF7786AACE1A11883E6084878E9DC9FEED"));
        QCOMPARE(enc.encryptKey(), QString("C3A3B143D3512D54581CDE9DE740E81A"));
        QCOMPARE(enc.encrypt(R"({"a":1})"), QString("sWMVJgssED496svyKnIncg=="));
    }

    void bankHintsFindAccountWithBankAndHolder() {
        const QList<BankCatalog::BankHint> hints = BankCatalog::findHints(
            QStringLiteral("Vietcombank 0123456789012 NGUYEN VAN A"), {});
        QCOMPARE(hints.size(), qsizetype(1));
        QCOMPARE(hints.first().bin, 970436);
        QCOMPARE(hints.first().bankName, QStringLiteral("Vietcombank"));
        QCOMPARE(hints.first().accountNumber, QStringLiteral("0123456789012"));
        QCOMPARE(hints.first().holderName, QStringLiteral("NGUYEN VAN A"));
    }

    void bankHintsUseKeywordAndSkipPlainNumbers() {
        const QList<BankCatalog::BankHint> keyed = BankCatalog::findHints(
            QStringLiteral("STK: 1234 5678 9012\nChu TK: NGUYEN VAN B"), {});
        QCOMPARE(keyed.size(), qsizetype(1));
        QCOMPARE(keyed.first().accountNumber, QStringLiteral("123456789012"));
        QCOMPARE(keyed.first().bin, 0);
        QCOMPARE(keyed.first().holderName, QStringLiteral("NGUYEN VAN B"));
        QVERIFY(BankCatalog::findHints(QStringLiteral("Gọi 0912345678 nhé"), {}).isEmpty());
        QVERIFY(BankCatalog::findHints(QStringLiteral("Hẹn 3 giờ chiều"), {}).isEmpty());
    }

    void bankHintsPreferServerNames() {
        QVariantMap bank{{QStringLiteral("bin"), 970436},
                         {QStringLiteral("shortName"), QStringLiteral("VCB Server")},
                         {QStringLiteral("name"), QStringLiteral("Ngân hàng TMCP Ngoại thương")}};
        const QList<BankCatalog::BankHint> hints = BankCatalog::findHints(
            QStringLiteral("VCB Server 0123456789 A"), {bank});
        QCOMPARE(hints.size(), qsizetype(1));
        QCOMPARE(hints.first().bankName, QStringLiteral("VCB Server"));
    }

    void bankShortNameAndNumberWithoutHolder() {
        const QList<BankCatalog::BankHint> hints = BankCatalog::findHints(QStringLiteral("ACB 9489627"), {});
        QCOMPARE(hints.size(), qsizetype(1));
        QCOMPARE(hints.first().bin, 970416);
        QCOMPARE(hints.first().accountNumber, QStringLiteral("9489627"));
        QCOMPARE(hints.first().holderName, QString());
    }

    void bankSearchIgnoresTypedNumbers() {
        BankDirectory directory;
        const QVariantList byName = directory.search(QStringLiteral("acb"));
        QVERIFY(!byName.isEmpty());
        const QVariantList withNumber = directory.search(QStringLiteral("ACB 9489627"));
        QCOMPARE(withNumber.size(), byName.size());
        QCOMPARE(withNumber.first().toMap().value(QStringLiteral("bin")).toInt(), 970416);
        QVERIFY(directory.search(QStringLiteral("9489627")).size() >= byName.size());
    }

    void bankCachedLogoIsAdopted() {
        QStandardPaths::setTestModeEnabled(true);
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/banks");
        QVERIFY(QDir().mkpath(cache));
        QFile logo(cache + QStringLiteral("/999999.png"));
        QVERIFY(logo.open(QIODevice::WriteOnly));
        logo.close();
        BankDirectory directory;
        directory.setBanks(QJsonArray{QJsonObject{{"bin", 999999}, {"short_name", "Fixture"}},
                                      QJsonObject{{"bin", 999998}, {"short_name", "Other"}}});
        QCOMPARE(directory.logoSource(999999), QUrl::fromLocalFile(logo.fileName()).toString());
        QVERIFY(directory.logoSource(999998).isEmpty());
        QVERIFY(logo.remove());
    }

    void bankDetectionRejectsAmountsAndPhones() {
        const QList<BankCatalog::BankHint> amount = BankCatalog::findHints(
            QStringLiteral("Chuyen 1.000.000 VND cho MB 0123456789"), {});
        QCOMPARE(amount.size(), qsizetype(1));
        QCOMPARE(amount.first().accountNumber, QStringLiteral("0123456789"));
        QCOMPARE(amount.first().bin, 970422);
        QVERIFY(BankCatalog::findHints(QStringLiteral("SDT 0912345678 Vietcombank"), {}).isEmpty());
        QVERIFY(BankCatalog::findHints(QStringLiteral("Vietcombank 0912345678"), {}).isEmpty());
        QVERIFY(BankCatalog::findHints(QStringLiteral("Hen 12/05/2026 luc 20:20"), {}).isEmpty());
    }

    void bankDetectionPicksNearestBankAndKeepsHolder() {
        const QList<BankCatalog::BankHint> nearest = BankCatalog::findHints(
            QStringLiteral("Chuyen tu VCB sang MB 0123456789012"), {});
        QCOMPARE(nearest.size(), qsizetype(1));
        QCOMPARE(nearest.first().bin, 970422);
        const QList<BankCatalog::BankHint> holder = BankCatalog::findHints(
            QStringLiteral("Techcombank 19031234567890 TECHCOMBANK NGUYEN VAN NAM"), {});
        QCOMPARE(holder.size(), qsizetype(1));
        QCOMPARE(holder.first().bin, 970407);
        QCOMPARE(holder.first().holderName, QStringLiteral("NGUYEN VAN NAM"));
    }

    void bankDetectionMultilineAndAliases() {
        const QList<BankCatalog::BankHint> multiline = BankCatalog::findHints(
            QStringLiteral("Vietcombank\nSTK: 0123456789012\nChu TK: NGUYEN VAN A"), {});
        QCOMPARE(multiline.size(), qsizetype(1));
        QCOMPARE(multiline.first().bin, 970436);
        QCOMPARE(multiline.first().holderName, QStringLiteral("NGUYEN VAN A"));
        const QList<BankCatalog::BankHint> alias = BankCatalog::findHints(
            QStringLiteral("Ngan hang Ngoai thuong 0011001234567"), {});
        QCOMPARE(alias.size(), qsizetype(1));
        QCOMPARE(alias.first().bin, 970436);
        const QList<BankCatalog::BankHint> keywordOnly = BankCatalog::findHints(
            QStringLiteral("stk 123456789012 nguyen van b"), {});
        QCOMPARE(keywordOnly.size(), qsizetype(1));
        QCOMPARE(keywordOnly.first().bin, 0);
    }

    void bankDetectionReadsNumberAloneOnItsLine() {
        const auto only = [](const QString& text) {
            const QList<BankCatalog::BankHint> hints = BankCatalog::findHints(text, {});
            return hints.size() == 1 ? hints.first() : BankCatalog::BankHint{};
        };
        const auto check = [&only](const QString& text, int bin, const QString& number, const QString& holder) {
            const BankCatalog::BankHint hint = only(text);
            QCOMPARE(hint.accountNumber, number);
            QCOMPARE(hint.bin, bin);
            QCOMPARE(hint.holderName, holder);
        };
        const QString number = QStringLiteral("19031234567890");
        const QString holder = QStringLiteral("NGUYEN VAN MAU");
        check(QStringLiteral("80$, tỉ giá 25.9\nBank\n19031234567890\nNGUYEN VAN MAU\nTECHCOMBANK"), 970407, number, holder);
        check(QStringLiteral("Techcombank\n\n1903 1234 5678 90\n\nNGUYEN VAN MAU"), 970407, number, holder);
        check(QStringLiteral("NGUYEN VAN MAU\nMB\n19031234567890"), 970422, number, holder);
        check(QStringLiteral("19031234567890 NGUYEN VAN MAU\nNgân hàng: MB"), 970422, number, holder);
        check(QStringLiteral("19031234567890\nNGUYEN VAN MAU - VCB"), 970436, number, holder);
        check(QStringLiteral("19031234567890\nVIETCOMBANK TRAN THI HANG"), 970436, number, QStringLiteral("TRAN THI HANG"));
        check(QStringLiteral("Số: 19031234567890\nChủ TK: NGUYỄN VĂN MẪU\nVietinBank"), 970415, number,
              QStringLiteral("NGUYỄN VĂN MẪU"));
        check(QStringLiteral("Bạn chuyển khoản qua Techcombank giúp mình\n19031234567890"), 970407, number, QString());
    }

    void bankDetectionKeepsSeveralAccountsApart() {
        const auto read = [](const QString& text) {
            QStringList out;
            for (const BankCatalog::BankHint& hint : BankCatalog::findHints(text, {}))
                out << QStringLiteral("%1/%2/%3").arg(hint.bin).arg(hint.accountNumber, hint.holderName);
            return out;
        };
        const QStringList expected{QStringLiteral("970436/1111222233/NGUYEN VAN MAU"),
                                   QStringLiteral("970407/4444555566/TRAN THI THU")};
        QCOMPARE(read(QStringLiteral("VCB\n1111222233\nNGUYEN VAN MAU\nTechcombank\n4444555566\nTRAN THI THU")), expected);
        QCOMPARE(read(QStringLiteral("1111222233\nNGUYEN VAN MAU\nVCB\n4444555566\nTRAN THI THU\nTechcombank")), expected);
        QCOMPARE(read(QStringLiteral("NGUYEN VAN MAU\nVCB\n1111222233\nTRAN THI THU\nTechcombank\n4444555566")), expected);
        QCOMPARE(read(QStringLiteral("Của mình đây\n1111222233\nNGUYEN VAN MAU\nVCB\n4444555566\nTRAN THI THU\nTechcombank")),
                 expected);
        QCOMPARE(read(QStringLiteral("VCB\nSTK: 1111222233\nChủ TK: NGUYEN VAN MAU\nTechcombank\nSTK: 4444555566\nChủ TK: TRAN THI THU")),
                 expected);
    }

    void bankDetectionLeavesOtherNumbersAlone() {
        const QStringList texts{
            QStringLiteral("Mã đơn hàng\n123456789012\nThanh toán qua Techcombank"),
            QStringLiteral("CCCD\n012345678901\nNGUYEN VAN MAU\nTechcombank"),
            QStringLiteral("NGUYEN VAN MAU\n0912345678\nTechcombank"),
            QStringLiteral("Techcombank\n15000000"),
            QStringLiteral("Techcombank\n15.000.000"),
            QStringLiteral("Vietcombank vừa nhận 5000000"),
            QStringLiteral("Hôm qua ghé Techcombank đông quá\n123456789012"),
            QStringLiteral("123456789012\nmột\nhai\nba\nTechcombank"),
            QStringLiteral("123456789012\nNGUYEN VAN MAU"),
            QStringLiteral("Vietcombank mã giao dịch 123456789012"),
            QStringLiteral("Tải file 700 MB\n123456789012"),
        };
        for (const QString& text : texts) QVERIFY2(BankCatalog::findHints(text, {}).isEmpty(), qPrintable(text));
    }

    void bankNamesFollowTheGivenList() {
        const QString text = QStringLiteral("Ngân hàng Mẫu\n19031234567890\nNGUYEN VAN MAU");
        const QVariantList sample{QVariantMap{{QStringLiteral("bin"), 999999},
                                              {QStringLiteral("shortName"), QStringLiteral("Ngân hàng Mẫu")}}};
        QVERIFY(BankCatalog::findHints(text, {}).isEmpty());
        QCOMPARE(BankCatalog::findHints(text, sample).size(), qsizetype(1));
        QVERIFY(BankCatalog::findHints(text, {}).isEmpty());
    }

    void vietQrCrcAndPayloadStructure() {
        QCOMPARE(VietQr::crc16Ccitt(QByteArray("123456789")), QStringLiteral("29B1"));
        const QString payload = VietQr::buildBankPayload(970436, QStringLiteral("1234567890"),
                                                         QStringLiteral("Nguyễn Văn Á"), 50000, QString());
        QVERIFY(payload.startsWith(QStringLiteral("000201010211")));
        QVERIFY(payload.contains(QStringLiteral("0010A000000727")));
        QVERIFY(payload.contains(QStringLiteral("0006970436")));
        QVERIFY(payload.contains(QStringLiteral("01101234567890")));
        QVERIFY(payload.contains(QStringLiteral("0208QRIBFTTA")));
        QVERIFY(payload.contains(QStringLiteral("5303704")));
        QVERIFY(payload.contains(QStringLiteral("540550000")));
        QVERIFY(payload.contains(QStringLiteral("5802VN")));
        QVERIFY(payload.contains(QStringLiteral("5912NGUYEN VAN A")));
        QCOMPARE(payload.right(8).left(4), QStringLiteral("6304"));
        QCOMPARE(payload.right(4), VietQr::crc16Ccitt(payload.left(payload.size() - 4).toLatin1()));
        QVERIFY(VietQr::buildBankPayload(0, QStringLiteral("1234567"), QString(), 0, QString()).isEmpty());
        QVERIFY(VietQr::buildBankPayload(970436, QString(), QString(), 0, QString()).isEmpty());
    }

    void sessionAesRoundTrip() {
        const QString secret = "MDEyMzQ1Njc4OWFiY2RlZg==";
        const QByteArray plain = QString(R"({"hello":"xin chào"})").toUtf8();
        QCOMPARE(ZaloCrypto::encodeAES(secret, plain), QString("z3dsYWfIx8uKMXMiewXppO84lv16LDftlqN7eXztGaU="));

        bool ok = false;
        QCOMPARE(ZaloCrypto::decodeAES(secret, "z3dsYWfIx8uKMXMiewXppO84lv16LDftlqN7eXztGaU%3D", &ok), plain);
        QVERIFY(ok);
    }

    void signKeySortsParameters() {
        const QMap<QString, QString> params{{"zcid", "Z"}, {"type", "30"}, {"client_version", "685"}, {"params", "P"}};
        QCOMPARE(ZaloCrypto::signKey("getlogininfo", params), QString("b9d0c7d8a5449edfbaddce76ad794884"));
    }

    void websocketEventGcmInflate() {
        const QString key = "BwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwc=";
        const QString data = "AQEBAQEBAQEBAQEBAQEBAQICAgICAgICAgICAgICAgLlPG8RpxlrlL5m1hl7n06USc6evCDWDZiY3JRt7ii6b%2B5i%2F%2BXR3KbbO8PT2wPAcz5nCxh2m%2BTwDyVrZ2kU70awx0%2FxRaklfPA%3D";
        bool ok = false;
        const QByteArray json = ZaloCrypto::decodeEventData(data, 2, key, &ok);
        QVERIFY(ok);
        const QJsonObject root = QJsonDocument::fromJson(json).object();
        const QJsonObject msg = root.value("data").toObject().value("msgs").toArray().first().toObject();
        QCOMPARE(msg.value("content").toString(), QString("chào"));

        QString tampered = data;
        tampered[60] = tampered[60] == 'A' ? 'B' : 'A';
        ZaloCrypto::decodeEventData(tampered, 2, key, &ok);
        QVERIFY(!ok);
    }

    void aesGcmSealRoundTrip() {
        const QByteArray key(32, '\x07');
        const QByteArray iv(12, '\x09');
        const QByteArray aad = QByteArrayLiteral("aad-fixture");
        const QByteArray plain = QByteArrayLiteral("{\"cookies\":[]}");
        bool ok = false;
        const QByteArray sealed = ZaloCrypto::aesGcmEncrypt(key, iv, aad, plain, &ok);
        QVERIFY(ok);
        QCOMPARE(sealed.size(), plain.size() + 16);
        QCOMPARE(ZaloCrypto::aesGcmDecrypt(key, iv, aad, sealed, &ok), plain);
        QVERIFY(ok);

        QByteArray tampered = sealed;
        tampered[0] ^= 0x01;
        ZaloCrypto::aesGcmDecrypt(key, iv, aad, tampered, &ok);
        QVERIFY(!ok);
        ZaloCrypto::aesGcmDecrypt(key, iv, QByteArrayLiteral("other"), sealed, &ok);
        QVERIFY(!ok);
    }

    void plainEventPassesThrough() {
        bool ok = false;
        QCOMPARE(ZaloCrypto::decodeEventData(R"({"x":1})", 0, QString(), &ok), QByteArray(R"({"x":1})"));
        QVERIFY(ok);
    }

    void sessionAesPropertyRoundTrip() {
        const QString secret = "MDEyMzQ1Njc4OWFiY2RlZg==";
        QRandomGenerator rng(0x5a10u);
        const int sizes[] = {0, 1, 15, 16, 17, 31, 32, 33, 1024, 4096};
        for (int size : sizes) {
            QByteArray plain(size, '\0');
            for (char& c : plain) c = static_cast<char>(rng.bounded(256));
            const QString cipher = ZaloCrypto::encodeAES(secret, plain);
            QCOMPARE(ZaloCrypto::encodeAES(secret, plain), cipher);
            bool ok = false;
            const QByteArray back = ZaloCrypto::decodeAES(secret, cipher, &ok);
            QVERIFY2(ok, qPrintable(QStringLiteral("size %1").arg(size)));
            QCOMPARE(back, plain);
        }
    }

    void sessionAesRejectsBadInput() {
        const QString secret = "MDEyMzQ1Njc4OWFiY2RlZg==";
        const QByteArray plain = QByteArray(40, 'x');
        const QString cipher = ZaloCrypto::encodeAES(secret, plain);
        const QByteArray raw = QByteArray::fromBase64(cipher.toLatin1());

        bool ok = true;
        ZaloCrypto::decodeAES(secret, QString::fromLatin1(raw.left(raw.size() - 1).toBase64()), &ok);
        QVERIFY(!ok);

        ok = true;
        ZaloCrypto::decodeAES(secret, "%%%not-base64%%%", &ok);
        QVERIFY(!ok);

        ok = true;
        const QByteArray wrongKey = ZaloCrypto::decodeAES(QStringLiteral("ZXhhbXBsZS1vdGhlci1rZXktMTY="), cipher, &ok);
        QVERIFY(!ok || wrongKey != plain);
    }

    void eventDataRejectsMalformed_data() {
        QTest::addColumn<QString>("data");
        QTest::addColumn<int>("encryptType");
        QTest::addColumn<QString>("key");
        QTest::newRow("unknown type 4") << QStringLiteral("AAAA") << 4 << QStringLiteral("BwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwc=");
        QTest::newRow("negative type") << QStringLiteral("AAAA") << -1 << QString();
        QTest::newRow("gcm blob under 48 bytes") << QStringLiteral("AAAAAAAAAAAAAAAAAAAAAA==") << 2
                                                 << QStringLiteral("BwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwc=");
        QTest::newRow("gcm without key") << QStringLiteral("AQEBAQEBAQEBAQEBAQEBAQICAgICAgICAgICAgICAgLlPG8RpxlrlL5m1hl7n06USc6evCDWDZiY3JRt7ii6b") << 2 << QString();
        QTest::newRow("zlib type 1 garbage") << QStringLiteral("AAAA") << 1 << QString();
    }

    void eventDataRejectsMalformed() {
        QFETCH(QString, data);
        QFETCH(int, encryptType);
        QFETCH(QString, key);
        bool ok = true;
        ZaloCrypto::decodeEventData(data, encryptType, key, &ok);
        QVERIFY(!ok);
    }

    void eventDataPlainAndZlibTypes() {
        const QByteArray json = R"({"ok":true,"msg":"xin chào"})";
        const QByteArray zlibStream = qCompress(json).mid(4);
        bool ok = false;
        QCOMPARE(ZaloCrypto::decodeEventData(QString::fromLatin1(zlibStream.toBase64()), 1, QString(), &ok), json);
        QVERIFY(ok);

        QCOMPARE(ZaloCrypto::decodeEventData(QString::fromUtf8(json), 0, QString(), &ok), json);
        QVERIFY(ok);
    }

    void imeiFormat() {
        const QString ua = "Mozilla/5.0 Test";
        const QString imei = ZaloCrypto::generateImei(ua);
        QVERIFY(imei.endsWith("-" + ZaloCrypto::md5Hex(ua.toUtf8())));
        QCOMPARE(imei.size(), 36 + 1 + 32);
    }

    void userAgentFollowsReleaseCadence() {
        namespace UA = Zalos::Core::UserAgent;
        const QDate anchor(UA::kAnchorYear, UA::kAnchorMonth, UA::kAnchorDay);
        const int floor = UA::kAnchorChromeMajor - UA::kSafetyLag;
        QCOMPARE(UA::estimatedChromeMajor(anchor), floor);
        QCOMPARE(UA::estimatedChromeMajor(anchor.addDays(-400)), floor);
        QCOMPARE(UA::estimatedChromeMajor(QDate()), floor);
        QCOMPARE(UA::estimatedChromeMajor(anchor.addDays(UA::kReleaseIntervalDays - 1)), floor);
        QCOMPARE(UA::estimatedChromeMajor(anchor.addDays(UA::kReleaseIntervalDays)), floor + 1);
        QCOMPARE(UA::estimatedChromeMajor(anchor.addDays(UA::kReleaseIntervalDays * 10)), floor + 10);

        const QString ua = UA::forDate(anchor.addDays(UA::kReleaseIntervalDays));
        QCOMPARE(ua, QStringLiteral("Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/%1.0.0.0 "
                                    "Safari/537.36")
                         .arg(floor + 1));
        QVERIFY(!ua.contains(QLatin1String("Windows")));
        QVERIFY(UA::secChUa(floor).contains("v=\"" + QByteArray::number(floor) + "\""));

        QNetworkRequest image;
        UA::applyImageHeaders(image);
        QCOMPARE(image.header(QNetworkRequest::UserAgentHeader).toString(), UA::current());
        QCOMPARE(image.rawHeader("Referer"), QByteArray("https://chat.zalo.me/"));
        QVERIFY(image.rawHeader("Accept").startsWith("image/"));
    }

    void userAgentReadsBrowserVersionFile() {
        namespace UA = Zalos::Core::UserAgent;
        const QDate anchor(UA::kAnchorYear, UA::kAnchorMonth, UA::kAnchorDay);
        QCOMPARE(UA::chromeMajorFromVersionFile("150.0.1234.56\n", anchor), 150);
        QCOMPARE(UA::chromeMajorFromVersionFile("7.6.3797.52", anchor), 0);
        QCOMPARE(UA::chromeMajorFromVersionFile("999.0.0.0", anchor), 0);
        QCOMPARE(UA::chromeMajorFromVersionFile("", anchor), 0);
        QCOMPARE(UA::chromeMajorFromVersionFile("abc", anchor), 0);
    }
};

QTEST_MAIN(TestProtocol)
#include "test_protocol.moc"
