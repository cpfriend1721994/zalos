#include <QTest>
#include "network/qr_encoder.h"

#include <array>
#include <utility>

using namespace Zalos::Core::Network::QrEncoder;

namespace {

constexpr std::array<int, 40> kByteCapacityM{
    14, 26, 42, 62, 84, 106, 122, 152, 180, 213, 251, 287, 331, 362, 412, 450, 504, 560, 624, 666,
    711, 779, 857, 911, 997, 1059, 1125, 1190, 1264, 1370, 1452, 1538, 1628, 1722, 1809, 1911, 1989, 2099, 2213, 2331};

constexpr std::array<int, 40> kByteCapacityH{
    7, 14, 24, 34, 44, 58, 64, 84, 98, 119, 137, 155, 177, 194, 220, 250, 280, 310, 338, 382,
    403, 439, 461, 511, 535, 593, 625, 658, 698, 742, 790, 842, 898, 958, 983, 1051, 1093, 1139, 1219, 1273};

int sideFor(int version)
{
    return version * 4 + 17;
}

}

class TestQrEncoder : public QObject {
    Q_OBJECT

private slots:
    void capacityThresholds();
    void capacityThresholdsHigh();
    void rejectsOversizedInput();
    void finderTimingAndDarkModule();
    void alignmentPatternPresent();
    void formatInfoIsValid();
    void formatInfoIsValidHigh();
};

void TestQrEncoder::capacityThresholds()
{
    for (int version = 1; version <= 40; ++version) {
        const int capacity = kByteCapacityM[static_cast<size_t>(version - 1)];
        const auto fit = encodeBytes(QByteArray(capacity, 'A'));
        QVERIFY(fit.has_value());
        QCOMPARE(fit->size, sideFor(version));
        QCOMPARE(static_cast<int>(fit->modules.size()), fit->size * fit->size);
        if (version < 40) {
            const auto next = encodeBytes(QByteArray(capacity + 1, 'A'));
            QVERIFY(next.has_value());
            QCOMPARE(next->size, sideFor(version + 1));
        }
    }
}

void TestQrEncoder::capacityThresholdsHigh()
{
    for (int version = 1; version <= 40; ++version) {
        const int capacity = kByteCapacityH[static_cast<size_t>(version - 1)];
        const auto fit = encodeBytes(QByteArray(capacity, 'A'), Ecc::High);
        QVERIFY(fit.has_value());
        QCOMPARE(fit->size, sideFor(version));
        QCOMPARE(static_cast<int>(fit->modules.size()), fit->size * fit->size);
        if (version < 40) {
            const auto next = encodeBytes(QByteArray(capacity + 1, 'A'), Ecc::High);
            QVERIFY(next.has_value());
            QCOMPARE(next->size, sideFor(version + 1));
        }
    }
    QVERIFY(!encodeBytes(QByteArray(1274, 'A'), Ecc::High).has_value());
}

void TestQrEncoder::rejectsOversizedInput()
{
    QVERIFY(!encodeBytes(QByteArray(2332, 'A')).has_value());
}

void TestQrEncoder::finderTimingAndDarkModule()
{
    const auto qr = encodeBytes(QByteArray("https://zalo.me/v/video/1000000000000000001"));
    QVERIFY(qr.has_value());
    const int n = qr->size;
    const auto at = [&](int x, int y) { return qr->modules[static_cast<size_t>(y * n + x)] != 0; };

    QVERIFY(at(0, 0));
    QVERIFY(at(3, 3));
    QVERIFY(!at(1, 1));
    QVERIFY(!at(7, 3));
    QVERIFY(at(n - 1, 0));
    QVERIFY(at(0, n - 1));
    QVERIFY(at(6, 8));
    QVERIFY(!at(6, 9));
    QVERIFY(at(8, 6));
    QVERIFY(!at(9, 6));
    QVERIFY(at(8, n - 8));
}

void TestQrEncoder::alignmentPatternPresent()
{
    const auto qr = encodeBytes(QByteArray("https://zalo.me/v/video/1000000000000000001"));
    QVERIFY(qr.has_value());
    const int n = qr->size;
    QVERIFY(n > 21);
    const auto at = [&](int x, int y) { return qr->modules[static_cast<size_t>(y * n + x)] != 0; };
    QVERIFY(at(n - 7, n - 7));
    QVERIFY(!at(n - 8, n - 7));
    QVERIFY(at(n - 9, n - 7));
}

void TestQrEncoder::formatInfoIsValid()
{
    const auto qr = encodeBytes(QByteArray("https://zalo.me/v/video/1000000000000000001"));
    QVERIFY(qr.has_value());
    const int n = qr->size;
    const auto at = [&](int x, int y) { return qr->modules[static_cast<size_t>(y * n + x)] != 0 ? 1 : 0; };

    std::array<std::pair<int, int>, 15> copyOne{};
    for (int i = 0; i < 6; ++i)
        copyOne[static_cast<size_t>(i)] = {8, i};
    copyOne[6] = {8, 7};
    copyOne[7] = {8, 8};
    copyOne[8] = {7, 8};
    for (int i = 9; i < 15; ++i)
        copyOne[static_cast<size_t>(i)] = {14 - i, 8};

    std::array<std::pair<int, int>, 15> copyTwo{};
    for (int i = 0; i < 8; ++i)
        copyTwo[static_cast<size_t>(i)] = {n - 1 - i, 8};
    for (int i = 8; i < 15; ++i)
        copyTwo[static_cast<size_t>(i)] = {8, n - 15 + i};

    int one = 0;
    int two = 0;
    for (int i = 0; i < 15; ++i) {
        const auto& a = copyOne[static_cast<size_t>(i)];
        const auto& b = copyTwo[static_cast<size_t>(i)];
        one |= at(a.first, a.second) << i;
        two |= at(b.first, b.second) << i;
    }
    QCOMPARE(one, two);

    int codeword = one ^ 0x5412;
    QCOMPARE(codeword >> 13, 0);
    for (int bit = 14; bit >= 10; --bit)
        if ((codeword >> bit) & 1)
            codeword ^= 0x537 << (bit - 10);
    QCOMPARE(codeword, 0);
}

void TestQrEncoder::formatInfoIsValidHigh()
{
    const auto qr = encodeBytes(QByteArray("00020101021138540010A00000072701240006970436011001234567890208QRIBFTTA53037045802VN6304ABCD"), Ecc::High);
    QVERIFY(qr.has_value());
    const int n = qr->size;
    const auto at = [&](int x, int y) { return qr->modules[static_cast<size_t>(y * n + x)] != 0 ? 1 : 0; };

    std::array<std::pair<int, int>, 15> copyOne{};
    for (int i = 0; i < 6; ++i)
        copyOne[static_cast<size_t>(i)] = {8, i};
    copyOne[6] = {8, 7};
    copyOne[7] = {8, 8};
    copyOne[8] = {7, 8};
    for (int i = 9; i < 15; ++i)
        copyOne[static_cast<size_t>(i)] = {14 - i, 8};

    std::array<std::pair<int, int>, 15> copyTwo{};
    for (int i = 0; i < 8; ++i)
        copyTwo[static_cast<size_t>(i)] = {n - 1 - i, 8};
    for (int i = 8; i < 15; ++i)
        copyTwo[static_cast<size_t>(i)] = {8, n - 15 + i};

    int one = 0;
    int two = 0;
    for (int i = 0; i < 15; ++i) {
        const auto& a = copyOne[static_cast<size_t>(i)];
        const auto& b = copyTwo[static_cast<size_t>(i)];
        one |= at(a.first, a.second) << i;
        two |= at(b.first, b.second) << i;
    }
    QCOMPARE(one, two);

    int codeword = one ^ 0x5412;
    QCOMPARE(codeword >> 13, 2);
    for (int bit = 14; bit >= 10; --bit)
        if ((codeword >> bit) & 1)
            codeword ^= 0x537 << (bit - 10);
    QCOMPARE(codeword, 0);
}

QTEST_MAIN(TestQrEncoder)
#include "test_qr_encoder.moc"
