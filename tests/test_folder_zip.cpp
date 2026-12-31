#include "base/folder_message.h"
#include "fs/folder_zip.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <vector>

#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace Zalos::Core;
using Fs::FolderError;

namespace {

struct ZipEntry {
    QByteArray name{};
    QByteArray data{};
    quint32 mode{0100644};
    quint16 method{0};
    quint16 flags{0x0800};
    quint32 crcMask{0};
    qint64 claimedSize{-1};
    qint64 offset{-1};
    QByteArray localName{};
};

void put16(QByteArray& out, quint16 value) {
    char bytes[2];
    qToLittleEndian(value, bytes);
    out.append(bytes, 2);
}

void put32(QByteArray& out, quint32 value) {
    char bytes[4];
    qToLittleEndian(value, bytes);
    out.append(bytes, 4);
}

QByteArray deflated(const QByteArray& data) {
    z_stream stream{};
    if (deflateInit2(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) return {};
    QByteArray out(qsizetype(deflateBound(&stream, uLong(data.size()))), '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.constData()));
    stream.avail_in = uInt(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = uInt(out.size());
    const int state = deflate(&stream, Z_FINISH);
    out.truncate(qsizetype(stream.total_out));
    deflateEnd(&stream);
    return state == Z_STREAM_END ? out : QByteArray();
}

struct EntryBytes {
    QByteArray local;
    QByteArray central;
};

EntryBytes bytesOf(const ZipEntry& entry, quint32 offset) {
    const QByteArray packed = entry.method == 8 ? deflated(entry.data) : entry.data;
    const quint32 crc = quint32(crc32(crc32(0L, Z_NULL, 0), reinterpret_cast<const Bytef*>(entry.data.constData()),
                                      uInt(entry.data.size()))) ^ entry.crcMask;
    const quint32 size = quint32(entry.claimedSize >= 0 ? entry.claimedSize : entry.data.size());
    const bool streamed = (entry.flags & 0x0008) != 0;
    const QByteArray localName = entry.localName.isEmpty() ? entry.name : entry.localName;
    EntryBytes out;
    put32(out.local, 0x04034b50);
    put16(out.local, 20);
    put16(out.local, entry.flags);
    put16(out.local, entry.method);
    put32(out.local, 0x00210000);
    put32(out.local, streamed ? 0 : crc);
    put32(out.local, streamed ? 0 : quint32(packed.size()));
    put32(out.local, streamed ? 0 : size);
    put16(out.local, quint16(localName.size()));
    put16(out.local, 0);
    out.local += localName + packed;
    if (streamed) {
        put32(out.local, 0x08074b50);
        put32(out.local, crc);
        put32(out.local, quint32(packed.size()));
        put32(out.local, size);
    }
    put32(out.central, 0x02014b50);
    put16(out.central, (3 << 8) | 20);
    put16(out.central, 20);
    put16(out.central, entry.flags);
    put16(out.central, entry.method);
    put32(out.central, 0x00210000);
    put32(out.central, crc);
    put32(out.central, quint32(packed.size()));
    put32(out.central, size);
    put16(out.central, quint16(entry.name.size()));
    put16(out.central, 0);
    put16(out.central, 0);
    put16(out.central, 0);
    put16(out.central, 0);
    put32(out.central, entry.mode << 16);
    put32(out.central, entry.offset >= 0 ? quint32(entry.offset) : offset);
    out.central += entry.name;
    return out;
}

QByteArray zipOf(const std::vector<ZipEntry>& entries) {
    QByteArray out;
    QByteArray directory;
    for (const ZipEntry& entry : entries) {
        const EntryBytes bytes = bytesOf(entry, quint32(out.size()));
        directory += bytes.central;
        if (entry.offset < 0) out += bytes.local;
    }
    const qsizetype start = out.size();
    out += directory;
    put32(out, 0x06054b50);
    put32(out, 0);
    put16(out, quint16(entries.size()));
    put16(out, quint16(entries.size()));
    put32(out, quint32(directory.size()));
    put32(out, quint32(start));
    put16(out, 0);
    return out;
}

bool writeFile(const QString& path, const QByteArray& bytes) {
    if (!QDir().mkpath(QFileInfo(path).path())) return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("missing");
}

QStringList contentsOf(const QString& folder) {
    QStringList out;
    QDirIterator it(folder, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) out.append(QDir(folder).relativeFilePath(it.next()));
    out.sort();
    return out;
}

struct Bench {
    QTemporaryDir dir;
    QString zip{dir.filePath(QStringLiteral("in.zip"))};
    QString down{dir.filePath(QStringLiteral("down"))};
    std::atomic_bool stop{false};

    Fs::UnpackedFolder unpack(const QByteArray& bytes, const Fs::UnpackLimits& limits = {}, const QString& title = QStringLiteral("Fixture")) {
        if (!writeFile(zip, bytes) || !QDir().mkpath(down)) return {FolderError::Unreadable, {}, 0};
        return Fs::unpackFolder(zip, down, title, stop, {}, limits);
    }
};

}

class TestFolderZip : public QObject {
    Q_OBJECT

private slots:
    void folderKeepsNamesAndContentsBothWays() {
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("Hồ sơ mẫu"));
        QVERIFY(writeFile(source + QStringLiteral("/Ảnh/một.JPG"), "photo"));
        QVERIFY(writeFile(source + QStringLiteral("/ghi chú.txt"), "words"));
        QVERIFY(writeFile(source + QStringLiteral("/rỗng.txt"), ""));
        QVERIFY(writeFile(source + QStringLiteral("/run.sh"), "echo fixture"));
        QVERIFY(QFile::setPermissions(source + QStringLiteral("/run.sh"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(QDir().mkpath(source + QStringLiteral("/trống")));

        const Fs::FolderListing listing = Fs::listFolder(source + QLatin1Char('/'), bench.stop);
        QCOMPARE(listing.error, FolderError::None);
        QCOMPARE(listing.files, 4);
        QCOMPARE(listing.photos, 1);
        QCOMPARE(listing.bytes, 22);
        QCOMPARE(listing.skippedLinks, 0);
        QCOMPARE(listing.entries.front().name, QStringLiteral("Hồ sơ mẫu/"));

        QList<double> shown;
        const Fs::FolderPack pack = Fs::packFolder(listing, bench.zip, bench.stop, [&shown](double share) { shown.append(share); });
        QCOMPARE(pack.error, FolderError::None);
        QCOMPARE(pack.size, QFileInfo(bench.zip).size());
        QVERIFY(!shown.isEmpty() && std::is_sorted(shown.cbegin(), shown.cend()));
        QCOMPARE(shown.last(), 1.0);
        QVERIFY(readFile(bench.zip).startsWith("PK\x03\x04"));

        const Fs::UnpackedFolder folder = Fs::unpackFolder(bench.zip, bench.down, QStringLiteral("Hồ sơ mẫu"), bench.stop);
        QCOMPARE(folder.error, FolderError::None);
        QCOMPARE(folder.files, 4);
        QCOMPARE(folder.path, QDir(bench.down).filePath(QStringLiteral("Hồ sơ mẫu")));
        QCOMPARE(contentsOf(folder.path), contentsOf(source));
        QCOMPARE(readFile(folder.path + QStringLiteral("/Ảnh/một.JPG")), QByteArray("photo"));
        QVERIFY(!(QFile::permissions(folder.path + QStringLiteral("/run.sh"))
                  & (QFile::ExeOwner | QFile::ExeUser | QFile::ExeGroup | QFile::ExeOther)));
        QCOMPARE(QDir(bench.down).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot).size(), 1);
    }

    void unusualNamesStayDistinct() {
#ifndef Q_OS_UNIX
        QSKIP("needs a case-sensitive file system");
#else
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("names"));
        QVERIFY(writeFile(source + QStringLiteral("/Doc.txt"), "upper"));
        QVERIFY(writeFile(source + QStringLiteral("/doc.txt"), "lower"));
        QVERIFY(writeFile(source + QStringLiteral("/a\\b.txt"), "slash"));
        const QByteArray raw = QFile::encodeName(source) + "/caf\xe9.txt";
        const int handle = ::open(raw.constData(), O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
        if (handle < 0) QSKIP("the file system refuses names that are not UTF-8");
        QCOMPARE(::write(handle, "raw", 3), ssize_t(3));
        ::close(handle);

        const Fs::FolderListing listing = Fs::listFolder(source, bench.stop);
        QCOMPARE(listing.error, FolderError::None);
        QCOMPARE(listing.files, 4);
        QCOMPARE(Fs::packFolder(listing, bench.zip, bench.stop).error, FolderError::None);
        const Fs::UnpackedFolder folder = Fs::unpackFolder(bench.zip, bench.down, QStringLiteral("names"), bench.stop);
        QCOMPARE(folder.error, FolderError::None);
        QCOMPARE(folder.files, 4);
        QCOMPARE(readFile(folder.path + QStringLiteral("/Doc.txt")), QByteArray("upper"));
        QCOMPARE(readFile(folder.path + QStringLiteral("/doc (2).txt")), QByteArray("lower"));
        QCOMPARE(readFile(folder.path + QStringLiteral("/a_b.txt")), QByteArray("slash"));
        QCOMPARE(readFile(folder.path + QStringLiteral("/caf_.txt")), QByteArray("raw"));
#endif
    }

    void linksAndSpecialFilesAreLeftOut() {
#ifndef Q_OS_UNIX
        QSKIP("needs symbolic links");
#else
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("links"));
        const QString outside = bench.dir.filePath(QStringLiteral("outside"));
        QVERIFY(writeFile(outside + QStringLiteral("/private.txt"), "private"));
        QVERIFY(writeFile(source + QStringLiteral("/kept.txt"), "kept"));
        QVERIFY(QFile::link(outside + QStringLiteral("/private.txt"), source + QStringLiteral("/file-link.txt")));
        QVERIFY(QFile::link(outside, source + QStringLiteral("/folder-link")));
        QVERIFY(QFile::link(source, source + QStringLiteral("/loop")));
        QCOMPARE(::mkfifo(QFile::encodeName(source + QStringLiteral("/pipe")).constData(), 0600), 0);

        const Fs::FolderListing listing = Fs::listFolder(source, bench.stop);
        QCOMPARE(listing.error, FolderError::None);
        QCOMPARE(listing.files, 1);
        QCOMPARE(listing.skippedLinks, 4);
        QCOMPARE(listing.entries.size(), size_t(2));

        QVERIFY(QFile::remove(source + QStringLiteral("/kept.txt")));
        QVERIFY(QFile::link(outside + QStringLiteral("/private.txt"), source + QStringLiteral("/kept.txt")));
        QCOMPARE(Fs::packFolder(listing, bench.zip, bench.stop).error, FolderError::Unreadable);
        QVERIFY(!QFileInfo::exists(bench.zip));
        QCOMPARE(Fs::listFolder(source, bench.stop).error, FolderError::Empty);
#endif
    }

    void foldersThatCannotBeSentAreRefused() {
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("source"));
        QVERIFY(QDir().mkpath(source + QStringLiteral("/inner")));
        QCOMPARE(Fs::listFolder(source, bench.stop).error, FolderError::Empty);
        QCOMPARE(Fs::listFolder(bench.dir.filePath(QStringLiteral("missing")), bench.stop).error, FolderError::Unreadable);

        QVERIFY(writeFile(source + QStringLiteral("/one.txt"), "12345"));
        QVERIFY(writeFile(source + QStringLiteral("/two.txt"), "12345"));
        QCOMPARE(Fs::listFolder(source, bench.stop, 10).error, FolderError::None);
        QCOMPARE(Fs::listFolder(source, bench.stop, 9).error, FolderError::TooLarge);
        QCOMPARE(Fs::listFolder(source, bench.stop, 10, 2).error, FolderError::TooMany);

        const Fs::FolderListing listing = Fs::listFolder(source, bench.stop);
        QCOMPARE(Fs::packFolder(listing, bench.zip, bench.stop, {}, 9).error, FolderError::TooLarge);
        QVERIFY(!QFileInfo::exists(bench.zip));
        QVERIFY(QFile::remove(source + QStringLiteral("/two.txt")));
        const Fs::FolderPack gone = Fs::packFolder(listing, bench.zip, bench.stop);
        QCOMPARE(gone.error, FolderError::Unreadable);
        QCOMPARE(gone.culprit, QStringLiteral("two.txt"));
        QVERIFY(!QFileInfo::exists(bench.zip));
    }

    void unreadableFileIsNamed() {
#ifdef Q_OS_UNIX
        if (::geteuid() == 0) QSKIP("root reads every file");
#endif
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("locked"));
        QVERIFY(writeFile(source + QStringLiteral("/closed.txt"), "closed"));
        QVERIFY(QFile::setPermissions(source + QStringLiteral("/closed.txt"), QFileDevice::Permissions()));
        const Fs::FolderListing listing = Fs::listFolder(source, bench.stop);
        QCOMPARE(listing.error, FolderError::Unreadable);
        QCOMPARE(listing.culprit, QStringLiteral("closed.txt"));
        QVERIFY(listing.entries.empty());
    }

    void cancellingLeavesNothing() {
        Bench bench;
        const QString source = bench.dir.filePath(QStringLiteral("source"));
        for (int i = 0; i < 4; ++i) QVERIFY(writeFile(source + QStringLiteral("/%1.bin").arg(i), QByteArray(300000, char('a' + i))));
        const Fs::FolderListing listing = Fs::listFolder(source, bench.stop);
        const auto stopAtHalf = [&bench](double share) {
            if (share >= 0.5) bench.stop = true;
        };
        QCOMPARE(Fs::packFolder(listing, bench.zip, bench.stop, stopAtHalf).error, FolderError::Cancelled);
        QVERIFY(!QFileInfo::exists(bench.zip));
        QCOMPARE(Fs::listFolder(source, bench.stop).error, FolderError::Cancelled);

        bench.stop = false;
        QCOMPARE(Fs::packFolder(listing, bench.zip, bench.stop).error, FolderError::None);
        const Fs::UnpackedFolder folder = Fs::unpackFolder(bench.zip, bench.down, QStringLiteral("source"), bench.stop, stopAtHalf);
        QCOMPARE(folder.error, FolderError::Cancelled);
        QVERIFY(folder.path.isEmpty());
        QCOMPARE(contentsOf(bench.down), QStringList());
    }

    void harmfulArchivesLeaveNothing_data() {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<int>("expected");
        const ZipEntry good{.name = "good.txt", .data = "good"};
        const auto row = [&good](const char* title, const ZipEntry& bad, FolderError expected) {
            QTest::newRow(title) << zipOf({good, bad}) << int(expected);
        };
        for (const char* name : {"/tmp/zalos-fixture.txt", "../escape.txt", "a/../../escape.txt", "a/..", "./a.txt", "a//b.txt",
                                 "..\\escape.txt", "a\\b.txt", "\\\\host\\share", "C:/a.txt", "C:a.txt"}) {
            row(name, {.name = name, .data = "bad"}, FolderError::Unsafe);
        }
        row("null byte", {.name = QByteArray("a\0b.txt", 7), .data = "bad"}, FolderError::Unsafe);
        row("link to a file", {.name = "link", .data = "/etc/hostname", .mode = 0120777}, FolderError::Unsafe);
        row("pipe", {.name = "pipe", .mode = 0010644}, FolderError::Unsafe);
        row("device", {.name = "device", .mode = 0020644}, FolderError::Unsafe);
        row("folder marked as file", {.name = "folder", .mode = 0040755}, FolderError::Unsafe);
        row("file used as folder", {.name = "good.txt/inner.txt", .data = "bad"}, FolderError::Unsafe);
        row("other name inside", {.name = "seen.txt", .data = "bad", .localName = "real.txt"}, FolderError::Unsafe);
        row("wrong checksum", {.name = "bad.txt", .data = "bad", .crcMask = 1}, FolderError::Broken);
        row("locked entry", {.name = "bad.txt", .data = "bad", .flags = 0x0801}, FolderError::Broken);
        row("unknown packing", {.name = "bad.txt", .data = "bad", .method = 12}, FolderError::Broken);
        row("stored size differs", {.name = "bad.txt", .data = "bad", .claimedSize = 2}, FolderError::Broken);
        row("more bytes than announced", {.name = "bad.txt", .data = QByteArray(5000, 'x'), .method = 8, .claimedSize = 10},
            FolderError::Broken);
        row("fewer bytes than announced", {.name = "bad.txt", .data = QByteArray(50, 'x'), .method = 8, .claimedSize = 60},
            FolderError::Broken);

        QTest::newRow("folder then file") << zipOf({{.name = "a/b.txt", .data = "one"}, {.name = "A", .data = "two"}})
                                          << int(FolderError::Unsafe);
        const ZipEntry inner{.name = "inner.txt", .data = "xx"};
        const ZipEntry outer{.name = "outer.txt", .data = bytesOf(inner, 0).local};
        QTest::newRow("shared bytes") << zipOf({outer, {.name = "inner.txt", .data = "xx", .offset = 30 + outer.name.size()}})
                                      << int(FolderError::Unsafe);
        QTest::newRow("cut short") << zipOf({good}).chopped(5) << int(FolderError::Broken);
        QTest::newRow("not an archive") << QByteArray(400, 'n') << int(FolderError::Broken);
        QTest::newRow("nothing") << QByteArray() << int(FolderError::Broken);
        QTest::newRow("no entries") << zipOf({}) << int(FolderError::Empty);
    }

    void harmfulArchivesLeaveNothing() {
        QFETCH(QByteArray, bytes);
        QFETCH(int, expected);
        Bench bench;
        const Fs::UnpackedFolder folder = bench.unpack(bytes);
        QCOMPARE(int(folder.error), expected);
        QVERIFY(folder.path.isEmpty());
        QCOMPARE(contentsOf(bench.dir.path()), (QStringList{QStringLiteral("down"), QStringLiteral("in.zip")}));
    }

    void limitsStopLargeArchives() {
        Bench bench;
        const QByteArray three = zipOf({{.name = "a", .data = QByteArray(100, 'a')}, {.name = "b", .data = QByteArray(100, 'b')},
                                        {.name = "c", .data = QByteArray(100, 'c')}});
        Fs::UnpackLimits limits;
        limits.entries = 2;
        QCOMPARE(bench.unpack(three, limits).error, FolderError::TooMany);
        limits = {};
        limits.entryBytes = 99;
        QCOMPARE(bench.unpack(three, limits).error, FolderError::TooLarge);
        limits = {};
        limits.totalBytes = 299;
        QCOMPARE(bench.unpack(three, limits).error, FolderError::TooLarge);
        QCOMPARE(contentsOf(bench.down), QStringList());
        limits.totalBytes = 300;
        QCOMPARE(bench.unpack(three, limits).error, FolderError::None);

        const QByteArray deep = zipOf({{.name = "a/b/c/d.txt", .data = "d"}});
        limits = {};
        limits.entries = 2;
        QCOMPARE(bench.unpack(deep, limits).error, FolderError::TooMany);
        limits.entries = 3;
        QCOMPARE(bench.unpack(deep, limits).error, FolderError::None);
    }

    void awkwardNamesStillUnpack() {
        Bench bench;
        const QByteArray wide = QByteArray("\xe1\xbb\x87").repeated(120);
        const Fs::UnpackedFolder folder = bench.unpack(zipOf({
            {.name = "note.txt", .data = "1"},
            {.name = "NOTE.TXT", .data = "2"},
            {.name = "note (2).txt", .data = "3"},
            {.name = "note.txt", .data = "4"},
            {.name = "\xc3\xa1.txt", .data = "5"},
            {.name = "a\xcc\x81.txt", .data = "6"},
            {.name = wide + ".txt", .data = "7"},
            {.name = wide + "x.txt", .data = "8"},
            {.name = wide + "/in.txt", .data = "9"},
        }));
        QCOMPARE(folder.error, FolderError::None);
        QCOMPARE(folder.files, 9);
        const auto at = [&folder](const QString& name) { return readFile(folder.path + QLatin1Char('/') + name); };
        QCOMPARE(at(QStringLiteral("note.txt")), QByteArray("1"));
        QCOMPARE(at(QStringLiteral("NOTE (2).TXT")), QByteArray("2"));
        QCOMPARE(at(QStringLiteral("note (2) (2).txt")), QByteArray("3"));
        QCOMPARE(at(QStringLiteral("note (3).txt")), QByteArray("4"));
        QCOMPARE(at(QStringLiteral("\u00e1.txt")), QByteArray("5"));
        QCOMPARE(at(QStringLiteral("\u00e1 (2).txt")), QByteArray("6"));
        QCOMPARE(at(QString(83, QChar(u'\u1ec7')) + QStringLiteral(".txt")), QByteArray("7"));
        QCOMPARE(at(QString(78, QChar(u'\u1ec7')) + QStringLiteral(" (2).txt")), QByteArray("8"));
        QCOMPARE(at(QString(85, QChar(u'\u1ec7')) + QStringLiteral("/in.txt")), QByteArray("9"));
    }

    void tightlyPackedFilesAreAccepted() {
        Bench bench;
        const Fs::UnpackedFolder folder = bench.unpack(zipOf({{.name = "log.txt", .data = QByteArray(20 * 1024 * 1024, '\0'), .method = 8}}));
        QCOMPARE(folder.error, FolderError::None);
        QCOMPARE(QFileInfo(folder.path + QStringLiteral("/log.txt")).size(), 20 * 1024 * 1024);
    }

    void ordinaryArchivesAreAccepted() {
        Bench bench;
        const QByteArray text(4000, 't');
        const Fs::UnpackedFolder folder = bench.unpack(zipOf({
            {.name = "Sent/", .mode = 0040755},
            {.name = "Sent/plain.txt", .data = "plain", .flags = 0x0808},
            {.name = "Sent/packed.txt", .data = text, .mode = 0100755, .method = 8},
            {.name = "Sent/empty/", .mode = 0},
        }));
        QCOMPARE(folder.error, FolderError::None);
        QCOMPARE(folder.files, 2);
        QCOMPARE(contentsOf(folder.path), (QStringList{QStringLiteral("empty"), QStringLiteral("packed.txt"), QStringLiteral("plain.txt")}));
        QCOMPARE(readFile(folder.path + QStringLiteral("/packed.txt")), text);
        QVERIFY(!(QFile::permissions(folder.path + QStringLiteral("/packed.txt")) & QFile::ExeOwner));

        const Fs::UnpackedFolder loose = bench.unpack(zipOf({{.name = "one/a.txt", .data = "a"}, {.name = "two.txt", .data = "b"}}), {},
                                                      QStringLiteral("../../Loose"));
        QCOMPARE(loose.error, FolderError::None);
        QCOMPARE(QFileInfo(loose.path).absolutePath(), QFileInfo(bench.down).absoluteFilePath());
        QCOMPARE(contentsOf(loose.path), (QStringList{QStringLiteral("one"), QStringLiteral("one/a.txt"), QStringLiteral("two.txt")}));
    }

    void existingFoldersAreNeverTouched() {
        Bench bench;
        QVERIFY(writeFile(bench.down + QStringLiteral("/Fixture/mine.txt"), "mine"));
        QVERIFY(writeFile(bench.down + QStringLiteral("/Fixture (1)"), "a file"));
        const QByteArray bytes = zipOf({{.name = "Fixture/mine.txt", .data = "theirs"}});
        QCOMPARE(bench.unpack(bytes).path, QDir(bench.down).filePath(QStringLiteral("Fixture (2)")));
        QCOMPARE(bench.unpack(bytes).path, QDir(bench.down).filePath(QStringLiteral("Fixture (3)")));
        QCOMPARE(readFile(bench.down + QStringLiteral("/Fixture/mine.txt")), QByteArray("mine"));
        QCOMPARE(readFile(bench.down + QStringLiteral("/Fixture (1)")), QByteArray("a file"));
        QCOMPARE(readFile(bench.down + QStringLiteral("/Fixture (2)/mine.txt")), QByteArray("theirs"));
    }

    void messageNamesAndDetails() {
        QCOMPARE(FolderMessage::titleOf(QStringLiteral("Ảnh.zip")), QStringLiteral("Ảnh"));
        QCOMPARE(FolderMessage::titleOf(QStringLiteral("Ảnh[ZaloPC_Folder].zip")), QStringLiteral("Ảnh"));
        QCOMPARE(FolderMessage::titleOf(QStringLiteral("Ảnh[fromZaloPC].zip")), QStringLiteral("Ảnh"));
        QCOMPARE(FolderMessage::titleOf(QStringLiteral(".zip")), QStringLiteral(".zip"));
        QCOMPARE(FolderMessage::archiveName(QStringLiteral("a/b")), QStringLiteral("a_b.zip"));
        QCOMPARE(FolderMessage::archiveName(QString()), QStringLiteral("folder.zip"));
        QVERIFY(FolderMessage::archiveName(QString(400, QChar(u'\u1ec7'))).toUtf8().size() <= 204);
        const auto type = [](int files, int photos) {
            return QJsonDocument::fromJson(FolderMessage::dataOf(files, photos).toUtf8()).object().value(QStringLiteral("type")).toInt();
        };
        QCOMPARE(type(10, 8), 1);
        QCOMPARE(type(10, 9), 2);
        QCOMPARE(type(500, 51), 2);
    }
};

QTEST_GUILESS_MAIN(TestFolderZip)
#include "test_folder_zip.moc"
