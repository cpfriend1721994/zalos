#include "core/base/memory_tuning.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QProcess>
#include <QProcessEnvironment>
#include <QThreadPool>
#include <QTest>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <vector>

namespace {

using Report = QHash<QString, QString>;

Report runReportChild(const QHash<QString, QString>& overrides) {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    for (const QString& key : env.keys()) {
        if (key.startsWith(QLatin1String("MIMALLOC_"))) env.remove(key);
    }
    for (auto it = overrides.cbegin(); it != overrides.cend(); ++it) env.insert(it.key(), it.value());
    QProcess child;
    child.setProcessEnvironment(env);
    child.start(QCoreApplication::applicationFilePath(), {QStringLiteral("--report")});
    if (!child.waitForFinished(10000) || child.exitCode() != 0) return {};
    Report report;
    const QString line = QString::fromUtf8(child.readAllStandardOutput()).trimmed();
    for (const QString& part : line.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const qsizetype eq = part.indexOf(QLatin1Char('='));
        if (eq > 0) report.insert(part.left(eq), part.mid(eq + 1));
    }
    return report;
}

qint64 residentBytes() {
    QFile statm(QStringLiteral("/proc/self/statm"));
    if (!statm.open(QIODevice::ReadOnly)) return -1;
    const QList<QByteArray> fields = statm.readAll().simplified().split(' ');
    if (fields.size() < 2) return -1;
    return fields.at(1).toLongLong() * static_cast<qint64>(::sysconf(_SC_PAGESIZE));
}

}

class TestAllocator : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        if (Zalos::Core::allocatorReport().isEmpty()) QSKIP("allocator not linked");
        Zalos::Core::configureAllocator();
    }

    void testProfileApplied() {
        const Report report = runReportChild({});
        QVERIFY2(!report.isEmpty(), "report child failed");
        const QHash<QString, QString> expected = {
            {QStringLiteral("arena_eager_commit"), QStringLiteral("0")},
            {QStringLiteral("allow_large_os_pages"), QStringLiteral("0")},
            {QStringLiteral("arena_reserve"), QStringLiteral("32768")},
            {QStringLiteral("page_full_retain"), QStringLiteral("0")},
            {QStringLiteral("allow_thp"), QStringLiteral("0")},
            {QStringLiteral("pagemap_commit"), QStringLiteral("0")},
            {QStringLiteral("purge_decommits"), QStringLiteral("1")},
            {QStringLiteral("purge_delay"), QStringLiteral("0")},
            {QStringLiteral("arena_purge_mult"), QStringLiteral("1")},
            {QStringLiteral("page_commit_on_demand"), QStringLiteral("1")},
        };
        for (auto it = expected.cbegin(); it != expected.cend(); ++it) {
            QVERIFY2(report.contains(it.key()), qPrintable(it.key()));
            QCOMPARE(report.value(it.key()), it.value());
        }
    }

    void testThpDisabled() {
        const Report report = runReportChild({});
        QVERIFY2(!report.isEmpty(), "report child failed");
        const QString thp = report.value(QStringLiteral("thp_enabled"));
        if (thp == QLatin1String("?")) QSKIP("kernel does not expose THP_enabled");
        QCOMPARE(thp, QStringLiteral("0"));
    }

    void testEnvOverrideWins() {
        const Report report = runReportChild({
            {QStringLiteral("MIMALLOC_PURGE_DELAY"), QStringLiteral("50")},
            {QStringLiteral("MIMALLOC_ALLOW_THP"), QStringLiteral("1")},
            {QStringLiteral("MIMALLOC_PAGE_FULL_RETAIN"), QStringLiteral("3")},
        });
        QVERIFY2(!report.isEmpty(), "report child failed");
        QCOMPARE(report.value(QStringLiteral("purge_delay")), QStringLiteral("50"));
        QCOMPARE(report.value(QStringLiteral("allow_thp")), QStringLiteral("1"));
        QCOMPARE(report.value(QStringLiteral("page_full_retain")), QStringLiteral("3"));
        QCOMPARE(report.value(QStringLiteral("arena_purge_mult")), QStringLiteral("1"));
    }

    void testBlocksAreCountedBySize() {
        const auto valueOf = [](const QString& report, const QString& key) {
            return report.section(QLatin1Char(' ') + key + QLatin1Char('='), 1).section(QLatin1String("MiB"), 0, 0).toDouble();
        };
        const auto blocks = []() { return QLatin1Char(' ') + Zalos::Core::allocatorBlocks(); };
        const QString before = blocks();
        QVERIFY2(before.startsWith(QLatin1String(" used=")), qPrintable(before));
        QVERIFY2(valueOf(before, QStringLiteral("held")) > 0.0, qPrintable(before));
        std::vector<void*> small(16 * 1024);
        for (void*& block : small) block = std::malloc(512);
        void* big = std::malloc(4 * 1024 * 1024);
        std::memset(big, 1, 4 * 1024 * 1024);
        const QString during = blocks();
        std::free(big);
        for (void* block : small) std::free(block);
        const QString after = blocks();
        const QString all = before + during + after;
        QVERIFY2(valueOf(during, QStringLiteral("up_to_1K")) - valueOf(before, QStringLiteral("up_to_1K")) > 6.0, qPrintable(all));
        QVERIFY2(valueOf(during, QStringLiteral("larger")) - valueOf(before, QStringLiteral("larger")) > 3.5, qPrintable(all));
        QVERIFY2(valueOf(during, QStringLiteral("used")) - valueOf(after, QStringLiteral("used")) > 9.0, qPrintable(all));
    }

    void testWorkerCollectReturnsMemory() {
        constexpr size_t kBlockSize = 64;
        constexpr size_t kBlockCount = 1u << 20;
        qint64 grown = -1;
        qint64 kept = -1;
        QThreadPool pool;
        pool.setMaxThreadCount(1);
        pool.start([&grown, &kept]() {
            const qint64 base = residentBytes();
            std::vector<void*> blocks(kBlockCount);
            for (void*& block : blocks) {
                block = std::malloc(kBlockSize);
                std::memset(block, 0x5a, kBlockSize);
            }
            grown = residentBytes() - base;
            {
                const Zalos::Core::ThreadHeapRelease release;
                for (void* block : blocks) std::free(block);
            }
            kept = residentBytes() - base;
        });
        QVERIFY(pool.waitForDone(30000));
        QVERIFY2(grown >= static_cast<qint64>(kBlockSize * kBlockCount / 2), qPrintable(QString::number(grown)));
        QVERIFY2(kept * 2 <= grown, qPrintable(QStringLiteral("grown=%1 kept=%2").arg(grown).arg(kept)));
    }
};

int main(int argc, char* argv[]) {
    if (argc > 1 && std::strcmp(argv[1], "--report") == 0) {
        Zalos::Core::configureAllocator();
        std::puts(Zalos::Core::allocatorReport().toUtf8().constData());
        return 0;
    }
    QCoreApplication app(argc, argv);
    TestAllocator test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_allocator.moc"
