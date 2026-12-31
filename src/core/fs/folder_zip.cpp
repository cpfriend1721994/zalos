#include "folder_zip.h"

#include "base/file_name_policy.h"
#include "base/folder_message.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QStorageInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <QtEndian>

#include <zlib.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <system_error>

#ifdef Q_OS_UNIX
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace Zalos::Core::Fs {

namespace {

constexpr quint32 kLocalSignature = 0x04034b50;
constexpr quint32 kCentralSignature = 0x02014b50;
constexpr quint32 kEndSignature = 0x06054b50;
constexpr qint64 kLocalSize = 30;
constexpr qint64 kCentralSize = 46;
constexpr qint64 kEndSize = 22;
constexpr qint64 kMaxCommentSize = 65535;
constexpr qint64 kMaxDirectorySize = 64LL * 1024 * 1024;
constexpr qint64 kSpaceMargin = 64LL * 1024 * 1024;
constexpr qint64 kZipBlock = 256 * 1024;
constexpr int kMaxFolderDepth = 64;
constexpr int kMaxEntryNameChars = 4000;
constexpr qsizetype kMaxNameBytes = 255;
constexpr qsizetype kNumberBytes = 15;
constexpr qsizetype kMaxSuffixBytes = 32;
constexpr quint16 kUtf8Flag = 0x0800;
constexpr quint16 kUnsupportedFlags = 0x2041;
constexpr quint16 kStored = 0;
constexpr quint16 kDeflated = 8;
constexpr quint32 kTypeMask = 0170000;
constexpr quint32 kRegularMode = 0100644;
constexpr quint32 kDirectoryMode = 0040755;
constexpr quint32 kRegularType = 0100000;
constexpr quint32 kDirectoryType = 0040000;
constexpr quint16 kFirstZipDate = 0x21;

void appendLe16(QByteArray& out, quint16 value) {
    char bytes[2];
    qToLittleEndian(value, bytes);
    out.append(bytes, 2);
}

void appendLe32(QByteArray& out, quint32 value) {
    char bytes[4];
    qToLittleEndian(value, bytes);
    out.append(bytes, 4);
}

quint16 le16At(const QByteArray& data, qint64 at) { return qFromLittleEndian<quint16>(data.constData() + at); }
quint32 le32At(const QByteArray& data, qint64 at) { return qFromLittleEndian<quint32>(data.constData() + at); }

QString foldedName(const QString& name) { return name.normalized(QString::NormalizationForm_C).toCaseFolded(); }

QString portableName(const QString& raw) {
    QString name = raw.normalized(QString::NormalizationForm_C);
    name.replace(QChar(QChar::ReplacementCharacter), QChar(u'_'));
    name = FileNamePolicy::sanitize(name);
    return name.isEmpty() ? QStringLiteral("_") : name;
}

QString numberedName(const QString& name, int number, bool directory) {
    const qsizetype dot = directory ? -1 : name.lastIndexOf(QLatin1Char('.'));
    const QString mark = QStringLiteral(" (%1)").arg(number);
    return dot <= 0 ? name + mark : name.first(dot) + mark + name.sliced(dot);
}

QString shortenedName(const QString& name, qsizetype maxBytes) {
    const QByteArray bytes = name.toUtf8();
    if (bytes.size() <= maxBytes) return name;
    const qsizetype dot = bytes.lastIndexOf('.');
    const QByteArray suffix = dot > 0 && bytes.size() - dot <= kMaxSuffixBytes ? bytes.sliced(dot) : QByteArray();
    qsizetype cut = maxBytes - suffix.size();
    while (cut > 0 && (quint8(bytes.at(cut)) & 0xc0) == 0x80) --cut;
    return QString::fromUtf8(bytes.first(cut) + suffix);
}

QString distinctName(const QString& name, bool directory, QSet<QString>& used) {
    QString candidate = name;
    for (int number = 2; used.contains(foldedName(candidate)); ++number) candidate = numberedName(name, number, directory);
    used.insert(foldedName(candidate));
    return candidate;
}

bool isPhotoName(const QString& name) {
    static const QSet<QString> kPhotos{QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                       QStringLiteral("gif"), QStringLiteral("bmp")};
    return kPhotos.contains(name.section(QLatin1Char('.'), -1).toLower());
}

QString shownName(const std::filesystem::path& path) { return QString::fromUtf8(path.filename().string().c_str()); }

bool canRead(const std::filesystem::path& path) {
#ifdef Q_OS_UNIX
    return ::access(path.c_str(), R_OK) == 0;
#else
    Q_UNUSED(path);
    return true;
#endif
}

bool openRegularFile(const std::string& path, QFile& file) {
#ifdef Q_OS_UNIX
    const int handle = ::open(path.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (handle < 0) return false;
    struct stat info{};
    if (::fstat(handle, &info) != 0 || !S_ISREG(info.st_mode)
        || !file.open(handle, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(handle);
        return false;
    }
    return true;
#else
    file.setFileName(QFile::decodeName(path.c_str()));
    return file.open(QIODevice::ReadOnly);
#endif
}

class FolderWalk {
public:
    FolderWalk(FolderListing& out, const std::atomic_bool& stop, qint64 maxBytes, int maxEntries)
        : m_out(out), m_stop(stop), m_maxBytes(maxBytes), m_maxEntries(maxEntries) {}

    bool visit(const std::filesystem::path& folder, const QString& prefix, int depth) {
        if (depth > kMaxFolderDepth) return fail(FolderError::TooMany);
        std::vector<std::filesystem::directory_entry> children;
        std::error_code problem;
        std::filesystem::directory_iterator it(folder, problem);
        if (problem) return fail(FolderError::Unreadable, shownName(folder));
        for (; it != std::filesystem::directory_iterator(); it.increment(problem)) {
            if (problem) break;
            if (m_stop) return fail(FolderError::Cancelled);
            children.push_back(*it);
            if (qint64(m_out.entries.size() + children.size()) > m_maxEntries) return fail(FolderError::TooMany);
        }
        if (problem) return fail(FolderError::Unreadable, shownName(folder));
        std::sort(children.begin(), children.end(), [](const auto& a, const auto& b) { return a.path() < b.path(); });
        QSet<QString> used;
        for (const auto& child : children) {
            if (!add(child, prefix, depth, used)) return false;
        }
        return true;
    }

private:
    bool fail(FolderError error, const QString& culprit = {}) {
        m_out.error = error;
        m_out.culprit = culprit;
        return false;
    }

    bool add(const std::filesystem::directory_entry& child, const QString& prefix, int depth, QSet<QString>& used) {
        if (m_stop) return fail(FolderError::Cancelled);
        std::error_code problem;
        const std::filesystem::file_status status = child.symlink_status(problem);
        if (problem) return fail(FolderError::Unreadable, shownName(child.path()));
        const bool directory = std::filesystem::is_directory(status);
        if (!directory && !std::filesystem::is_regular_file(status)) {
            ++m_out.skippedLinks;
            return true;
        }
        const QString name = prefix + distinctName(portableName(shownName(child.path())), directory, used);
        if (directory) {
            m_out.entries.push_back({child.path().string(), name + QLatin1Char('/'), true});
            return visit(child.path(), name + QLatin1Char('/'), depth + 1);
        }
        const std::uintmax_t size = child.file_size(problem);
        if (problem || !canRead(child.path())) return fail(FolderError::Unreadable, shownName(child.path()));
        if (size > std::uintmax_t(m_maxBytes - m_out.bytes)) return fail(FolderError::TooLarge);
        m_out.bytes += qint64(size);
        ++m_out.files;
        if (isPhotoName(name)) ++m_out.photos;
        m_out.entries.push_back({child.path().string(), name, false});
        return true;
    }

    FolderListing& m_out;
    const std::atomic_bool& m_stop;
    qint64 m_maxBytes;
    int m_maxEntries;
};

class ShareReporter {
public:
    ShareReporter(const FolderProgress& progress, qint64 total) : m_progress(progress), m_total(qMax<qint64>(1, total)) {}

    void add(qint64 bytes) {
        m_done += bytes;
        const int percent = int(qBound(qint64{0}, m_done * 100 / m_total, qint64{100}));
        if (percent <= m_percent) return;
        m_percent = percent;
        if (m_progress) m_progress(percent / 100.0);
    }

private:
    const FolderProgress& m_progress;
    qint64 m_total;
    qint64 m_done{0};
    int m_percent{0};
};

struct ZipStamp {
    quint16 time{0};
    quint16 date{kFirstZipDate};
};

ZipStamp zipStampOf(const QFile& file) {
    const QDateTime changed = file.fileTime(QFileDevice::FileModificationTime);
    const QDate day = changed.date();
    if (!changed.isValid() || day.year() < 1980 || day.year() > 2107) return {};
    const QTime clock = changed.time();
    return {quint16((clock.hour() << 11) | (clock.minute() << 5) | (clock.second() / 2)),
            quint16(((day.year() - 1980) << 9) | (day.month() << 5) | day.day())};
}

struct PackedMember {
    QByteArray name;
    ZipStamp stamp;
    quint32 crc{0};
    quint32 size{0};
    quint32 offset{0};
    bool directory{false};
};

QByteArray localHeader(const PackedMember& member) {
    QByteArray out;
    appendLe32(out, kLocalSignature);
    appendLe16(out, member.directory ? 20 : 10);
    appendLe16(out, kUtf8Flag);
    appendLe16(out, kStored);
    appendLe16(out, member.stamp.time);
    appendLe16(out, member.stamp.date);
    appendLe32(out, member.crc);
    appendLe32(out, member.size);
    appendLe32(out, member.size);
    appendLe16(out, quint16(member.name.size()));
    appendLe16(out, 0);
    out.append(member.name);
    return out;
}

QByteArray centralHeader(const PackedMember& member) {
    QByteArray out;
    appendLe32(out, kCentralSignature);
    appendLe16(out, (3 << 8) | 20);
    appendLe16(out, member.directory ? 20 : 10);
    appendLe16(out, kUtf8Flag);
    appendLe16(out, kStored);
    appendLe16(out, member.stamp.time);
    appendLe16(out, member.stamp.date);
    appendLe32(out, member.crc);
    appendLe32(out, member.size);
    appendLe32(out, member.size);
    appendLe16(out, quint16(member.name.size()));
    appendLe16(out, 0);
    appendLe16(out, 0);
    appendLe16(out, 0);
    appendLe16(out, 0);
    appendLe32(out, member.directory ? (kDirectoryMode << 16) | 0x10 : kRegularMode << 16);
    appendLe32(out, member.offset);
    out.append(member.name);
    return out;
}

QByteArray endRecord(int entries, qint64 directorySize, qint64 directoryStart) {
    QByteArray out;
    appendLe32(out, kEndSignature);
    appendLe16(out, 0);
    appendLe16(out, 0);
    appendLe16(out, quint16(entries));
    appendLe16(out, quint16(entries));
    appendLe32(out, quint32(directorySize));
    appendLe32(out, quint32(directoryStart));
    appendLe16(out, 0);
    return out;
}

bool writeAll(QFile& out, const QByteArray& bytes) { return out.write(bytes) == bytes.size(); }

struct PackRun {
    QFile& out;
    const std::atomic_bool& stop;
    ShareReporter& reporter;
    qint64 budget;
    QByteArray block;
};

FolderError writeMember(PackRun& run, const FolderEntry& entry, PackedMember& member) {
    member.name = entry.name.toUtf8();
    member.directory = entry.directory;
    member.offset = quint32(run.out.pos());
    if (member.name.size() > 0xffff) return FolderError::TooMany;
    if (entry.directory) return writeAll(run.out, localHeader(member)) ? FolderError::None : FolderError::WriteFailed;

    QFile source;
    if (!openRegularFile(entry.source, source)) return FolderError::Unreadable;
    member.stamp = zipStampOf(source);
    if (!writeAll(run.out, localHeader(member))) return FolderError::WriteFailed;
    uLong crc = crc32(0L, Z_NULL, 0);
    qint64 size = 0;
    for (;;) {
        if (run.stop) return FolderError::Cancelled;
        const qint64 got = source.read(run.block.data(), run.block.size());
        if (got < 0) return FolderError::Unreadable;
        if (got == 0) break;
        if (got > run.budget) return FolderError::TooLarge;
        run.budget -= got;
        size += got;
        crc = crc32(crc, reinterpret_cast<const Bytef*>(run.block.constData()), uInt(got));
        if (run.out.write(run.block.constData(), got) != got) return FolderError::WriteFailed;
        run.reporter.add(got);
    }
    member.crc = quint32(crc);
    member.size = quint32(size);
    const qint64 end = run.out.pos();
    const bool patched = run.out.seek(member.offset) && writeAll(run.out, localHeader(member)) && run.out.seek(end);
    return patched ? FolderError::None : FolderError::WriteFailed;
}

struct ZipMember {
    QByteArray rawName;
    QString path;
    qint64 packed{0};
    qint64 size{0};
    qint64 offset{0};
    qint64 dataStart{0};
    quint32 crc{0};
    quint16 method{kStored};
    bool directory{false};
};

QByteArray readAt(QFile& file, qint64 at, qint64 size) {
    if (at < 0 || size < 0 || !file.seek(at)) return {};
    QByteArray out = file.read(size);
    return out.size() == size ? out : QByteArray();
}

QString decodedEntryName(const QByteArray& raw) {
    const QString text = QString::fromUtf8(raw);
    return text.contains(QChar(QChar::ReplacementCharacter)) ? QString::fromLatin1(raw) : text;
}

bool safeParts(const QString& name, QStringList* parts) {
    if (name.isEmpty() || name.size() > kMaxEntryNameChars || name.startsWith(QLatin1Char('/'))
        || name.contains(QLatin1Char('\\')) || name.contains(QChar(u'\0'))) {
        return false;
    }
    if (name.size() > 1 && name.at(1) == QLatin1Char(':') && name.at(0).isLetter()) return false;
    const QString body = name.endsWith(QLatin1Char('/')) ? name.chopped(1) : name;
    *parts = body.split(QLatin1Char('/'));
    if (parts->size() > kMaxFolderDepth + 1) return false;
    for (QString& part : *parts) {
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..")) return false;
        part = shortenedName(portableName(part), kMaxNameBytes);
    }
    return true;
}

class EntryPaths {
public:
    explicit EntryPaths(int limit) : m_limit(limit) {}

    FolderError claim(const QStringList& parts, bool directory, QString* path) {
        const qsizetype folders = directory ? parts.size() : parts.size() - 1;
        QString key;
        QString spelled;
        for (qsizetype i = 0; i < folders; ++i) {
            key += QLatin1Char('/') + foldedName(parts.at(i));
            if (m_files.contains(key)) return FolderError::Unsafe;
            const auto known = m_folders.constFind(key);
            if (known != m_folders.cend()) {
                spelled = *known;
                continue;
            }
            spelled = joined(spelled, parts.at(i));
            m_folders.insert(key, spelled);
            if (full()) return FolderError::TooMany;
        }
        *path = spelled;
        return directory ? FolderError::None : claimFile(key, spelled, parts.last(), path);
    }

private:
    static QString joined(const QString& folder, const QString& name) {
        return folder.isEmpty() ? name : folder + QLatin1Char('/') + name;
    }

    bool full() const { return m_files.size() + m_folders.size() > qsizetype(m_limit) + 1; }

    FolderError claimFile(const QString& folderKey, const QString& folder, const QString& wanted, QString* path) {
        const QString wantedKey = folderKey + QLatin1Char('/') + foldedName(wanted);
        if (m_folders.contains(wantedKey)) return FolderError::Unsafe;
        QString name = wanted;
        QString key = wantedKey;
        while (m_files.contains(key) || m_folders.contains(key)) {
            int& number = m_repeats[wantedKey];
            number = qMax(2, number + 1);
            name = numberedName(shortenedName(wanted, kMaxNameBytes - kNumberBytes), number, false);
            key = folderKey + QLatin1Char('/') + foldedName(name);
        }
        m_files.insert(key);
        *path = joined(folder, name);
        return full() ? FolderError::TooMany : FolderError::None;
    }

    int m_limit;
    QSet<QString> m_files;
    QHash<QString, QString> m_folders;
    QHash<QString, int> m_repeats;
};

class ZipReader {
public:
    ZipReader(QFile& file, const UnpackLimits& limits) : m_file(file), m_limits(limits) {}

    FolderError load() {
        FolderError error = findDirectory();
        if (error == FolderError::None) error = readDirectory();
        if (error == FolderError::None) error = checkLocations();
        if (error == FolderError::None) dropCommonTop();
        return error;
    }

    const std::vector<ZipMember>& members() const { return m_members; }
    qint64 declaredBytes() const { return m_declared; }

private:
    FolderError findDirectory() {
        const qint64 size = m_file.size();
        const qint64 tailSize = qMin(size, kEndSize + kMaxCommentSize);
        const QByteArray tail = readAt(m_file, size - tailSize, tailSize);
        for (qint64 at = tail.size() - kEndSize; at >= 0; --at) {
            if (le32At(tail, at) != kEndSignature || at + kEndSize + le16At(tail, at + 20) != tail.size()) continue;
            m_count = le16At(tail, at + 10);
            m_directorySize = le32At(tail, at + 12);
            m_directoryStart = le32At(tail, at + 16);
            if (le16At(tail, at + 4) != 0 || le16At(tail, at + 6) != 0 || le16At(tail, at + 8) != m_count) return FolderError::Broken;
            if (m_directoryStart + m_directorySize != size - tailSize + at) return FolderError::Broken;
            if (m_count > m_limits.entries) return FolderError::TooMany;
            if (m_directorySize > kMaxDirectorySize) return FolderError::TooMany;
            return m_count == 0 ? FolderError::Empty : FolderError::None;
        }
        return FolderError::Broken;
    }

    FolderError readDirectory() {
        const QByteArray data = readAt(m_file, m_directoryStart, m_directorySize);
        if (data.size() != m_directorySize) return FolderError::Broken;
        EntryPaths paths(m_limits.entries);
        qint64 at = 0;
        m_members.reserve(size_t(m_count));
        for (int i = 0; i < m_count; ++i) {
            if (at + kCentralSize > data.size() || le32At(data, at) != kCentralSignature) return FolderError::Broken;
            const qint64 nameSize = le16At(data, at + 28);
            const qint64 next = at + kCentralSize + nameSize + le16At(data, at + 30) + le16At(data, at + 32);
            if (next > data.size()) return FolderError::Broken;
            ZipMember member;
            member.rawName = data.sliced(at + kCentralSize, nameSize);
            const FolderError error = describe(data, at, paths, &member);
            if (error != FolderError::None) return error;
            m_members.push_back(std::move(member));
            at = next;
        }
        return at == data.size() ? FolderError::None : FolderError::Broken;
    }

    FolderError describe(const QByteArray& data, qint64 at, EntryPaths& paths, ZipMember* member) {
        member->method = le16At(data, at + 10);
        member->crc = le32At(data, at + 16);
        member->packed = le32At(data, at + 20);
        member->size = le32At(data, at + 24);
        member->offset = le32At(data, at + 42);
        const QString name = decodedEntryName(member->rawName);
        member->directory = name.endsWith(QLatin1Char('/'));
        const quint32 kind = (le32At(data, at + 38) >> 16) & kTypeMask;
        if (kind != 0 && kind != (member->directory ? kDirectoryType : kRegularType)) return FolderError::Unsafe;
        QStringList parts;
        if (!safeParts(name, &parts)) return FolderError::Unsafe;
        const FolderError placed = paths.claim(parts, member->directory, &member->path);
        if (placed != FolderError::None) return placed;
        if ((le16At(data, at + 8) & kUnsupportedFlags) != 0) return FolderError::Broken;
        if (member->method != kStored && member->method != kDeflated) return FolderError::Broken;
        if (member->method == kStored && member->packed != member->size) return FolderError::Broken;
        if (member->directory && member->size != 0) return FolderError::Broken;
        if (member->size > m_limits.entryBytes || member->size > m_limits.totalBytes - m_declared) return FolderError::TooLarge;
        m_declared += member->size;
        return FolderError::None;
    }

    FolderError checkLocations() {
        std::vector<std::pair<qint64, qint64>> ranges;
        ranges.reserve(m_members.size());
        for (ZipMember& member : m_members) {
            const QByteArray head = readAt(m_file, member.offset, kLocalSize);
            if (head.size() != kLocalSize || le32At(head, 0) != kLocalSignature) return FolderError::Broken;
            const qint64 nameSize = le16At(head, 26);
            if (le16At(head, 8) != member.method || readAt(m_file, member.offset + kLocalSize, nameSize) != member.rawName) {
                return FolderError::Unsafe;
            }
            member.dataStart = member.offset + kLocalSize + nameSize + le16At(head, 28);
            if (member.dataStart + member.packed > m_directoryStart) return FolderError::Broken;
            ranges.emplace_back(member.offset, member.dataStart + member.packed);
        }
        std::sort(ranges.begin(), ranges.end());
        for (size_t i = 1; i < ranges.size(); ++i) {
            if (ranges.at(i).first < ranges.at(i - 1).second) return FolderError::Unsafe;
        }
        return FolderError::None;
    }

    void dropCommonTop() {
        const QString top = m_members.front().path.section(QLatin1Char('/'), 0, 0);
        const QString inside = top + QLatin1Char('/');
        const bool shared = std::all_of(m_members.cbegin(), m_members.cend(), [&](const ZipMember& member) {
            return member.path.startsWith(inside) || (member.directory && member.path == top);
        });
        if (!shared) return;
        for (ZipMember& member : m_members) member.path = member.path.mid(inside.size());
    }

    QFile& m_file;
    const UnpackLimits& m_limits;
    std::vector<ZipMember> m_members;
    qint64 m_directoryStart{0};
    qint64 m_directorySize{0};
    qint64 m_declared{0};
    int m_count{0};
};

class MemberSink {
public:
    MemberSink(const ZipMember& member, QFile& out, const UnpackLimits& limits, qint64& total, ShareReporter& reporter)
        : m_member(member), m_out(out), m_limits(limits), m_total(total), m_reporter(reporter) {}

    FolderError write(const char* bytes, qint64 size) {
        if (size <= 0) return FolderError::None;
        m_written += size;
        m_total += size;
        if (m_written > m_limits.entryBytes || m_total > m_limits.totalBytes) return FolderError::TooLarge;
        if (m_written > m_member.size) return FolderError::Broken;
        m_crc = crc32(m_crc, reinterpret_cast<const Bytef*>(bytes), uInt(size));
        if (m_out.write(bytes, size) != size) return FolderError::WriteFailed;
        m_reporter.add(size);
        return FolderError::None;
    }

    FolderError finish() const {
        return m_written == m_member.size && quint32(m_crc) == m_member.crc ? FolderError::None : FolderError::Broken;
    }

private:
    const ZipMember& m_member;
    QFile& m_out;
    const UnpackLimits& m_limits;
    qint64& m_total;
    ShareReporter& m_reporter;
    qint64 m_written{0};
    uLong m_crc{crc32(0L, Z_NULL, 0)};
};

FolderError copyStored(QFile& zip, const ZipMember& member, MemberSink& sink, const std::atomic_bool& stop) {
    QByteArray block(kZipBlock, Qt::Uninitialized);
    for (qint64 left = member.packed; left > 0;) {
        if (stop) return FolderError::Cancelled;
        const qint64 got = zip.read(block.data(), qMin(left, kZipBlock));
        if (got <= 0) return FolderError::Broken;
        left -= got;
        const FolderError error = sink.write(block.constData(), got);
        if (error != FolderError::None) return error;
    }
    return FolderError::None;
}

FolderError inflateMember(QFile& zip, const ZipMember& member, MemberSink& sink, const std::atomic_bool& stop) {
    z_stream stream{};
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return FolderError::Broken;
    const std::unique_ptr<z_stream, decltype(&inflateEnd)> closer(&stream, &inflateEnd);
    QByteArray in(kZipBlock, Qt::Uninitialized);
    QByteArray out(kZipBlock, Qt::Uninitialized);
    qint64 left = member.packed;
    int state = Z_OK;
    while (state != Z_STREAM_END) {
        if (stop) return FolderError::Cancelled;
        if (stream.avail_in == 0 && left > 0) {
            const qint64 got = zip.read(in.data(), qMin(left, kZipBlock));
            if (got <= 0) return FolderError::Broken;
            left -= got;
            stream.next_in = reinterpret_cast<Bytef*>(in.data());
            stream.avail_in = uInt(got);
        }
        stream.next_out = reinterpret_cast<Bytef*>(out.data());
        stream.avail_out = uInt(out.size());
        state = inflate(&stream, Z_NO_FLUSH);
        if (state != Z_OK && state != Z_STREAM_END) return FolderError::Broken;
        const FolderError error = sink.write(out.constData(), out.size() - qint64(stream.avail_out));
        if (error != FolderError::None) return error;
    }
    return left == 0 && stream.avail_in == 0 ? FolderError::None : FolderError::Broken;
}

FolderError extractMembers(QFile& zip, const ZipReader& reader, const QString& staging, const std::atomic_bool& stop,
                           const FolderProgress& progress, const UnpackLimits& limits, int* files) {
    const QDir root(staging);
    ShareReporter reporter(progress, reader.declaredBytes());
    qint64 total = 0;
    for (const ZipMember& member : reader.members()) {
        if (stop) return FolderError::Cancelled;
        if (member.path.isEmpty()) continue;
        const QString target = root.filePath(member.path);
        if (!root.mkpath(member.directory ? member.path : QFileInfo(target).path())) return FolderError::WriteFailed;
        if (member.directory) continue;
        QFile out(target);
        if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
            return FolderError::WriteFailed;
        }
        if (!zip.seek(member.dataStart)) return FolderError::Broken;
        MemberSink sink(member, out, limits, total, reporter);
        FolderError error = member.method == kStored ? copyStored(zip, member, sink, stop) : inflateMember(zip, member, sink, stop);
        if (error == FolderError::None) error = sink.finish();
        if (error != FolderError::None) return error;
        if (!out.flush()) return FolderError::WriteFailed;
        ++*files;
    }
    return FolderError::None;
}

QString publishFolder(const QString& staging, const QString& parentDir, const QString& title) {
    const QDir parent(parentDir);
    for (int number = 0; number < 10000; ++number) {
        const QString name = number == 0 ? title : numberedName(title, number, true);
        const QString target = parent.filePath(name);
        if (!parent.mkdir(name)) {
            const QFileInfo taken(target);
            if (taken.exists() || taken.isSymLink()) continue;
            return {};
        }
        std::error_code problem;
        std::filesystem::rename(QFile::encodeName(staging).toStdString(), QFile::encodeName(target).toStdString(), problem);
        if (!problem) return target;
        parent.rmdir(name);
        return {};
    }
    return {};
}

void sweepOldStaging(const QString& parentDir) {
    const QDateTime limit = QDateTime::currentDateTime().addDays(-1);
    const QFileInfoList old = QDir(parentDir).entryInfoList({QStringLiteral(".zalos-folder-*")},
                                                            QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks);
    for (const QFileInfo& info : old) {
        if (info.lastModified() < limit) QDir(info.absoluteFilePath()).removeRecursively();
    }
}

bool lacksSpace(const QString& dir, qint64 bytes) {
    const QStorageInfo storage(dir);
    return storage.isValid() && storage.bytesAvailable() >= 0 && storage.bytesAvailable() < bytes + kSpaceMargin;
}

}

FolderListing listFolder(const QString& folder, const std::atomic_bool& stop, qint64 maxBytes, int maxEntries) {
    FolderListing out;
    const QString root = QFileInfo(folder).canonicalFilePath();
    const QString title = QFileInfo(QDir::cleanPath(folder)).fileName();
    if (root.isEmpty() || title.isEmpty() || !QFileInfo(root).isDir()) {
        out.error = FolderError::Unreadable;
        out.culprit = title;
        return out;
    }
    const QString top = FolderMessage::safeTitle(title) + QLatin1Char('/');
    const std::string source = QFile::encodeName(root).toStdString();
    out.entries.push_back({source, top, true});
    FolderWalk walk(out, stop, maxBytes, maxEntries);
    if (walk.visit(source, top, 1) && out.files == 0) out.error = FolderError::Empty;
    if (out.error != FolderError::None) out.entries.clear();
    return out;
}

FolderPack packFolder(const FolderListing& listing, const QString& zipPath, const std::atomic_bool& stop,
                      const FolderProgress& progress, qint64 maxBytes) {
    FolderPack pack;
    if (listing.error != FolderError::None || listing.entries.empty()) {
        pack.error = listing.error == FolderError::None ? FolderError::Empty : listing.error;
        return pack;
    }
    if (listing.entries.size() >= 0xffff) {
        pack.error = FolderError::TooMany;
        return pack;
    }
    if (lacksSpace(QFileInfo(zipPath).absolutePath(), listing.bytes)) {
        pack.error = FolderError::NoSpace;
        return pack;
    }
    QFile out(zipPath);
    if (!out.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        pack.error = FolderError::WriteFailed;
        return pack;
    }
    ShareReporter reporter(progress, listing.bytes);
    PackRun run{out, stop, reporter, maxBytes, QByteArray(kZipBlock, Qt::Uninitialized)};
    QByteArray directory;
    for (const FolderEntry& entry : listing.entries) {
        PackedMember member;
        pack.error = stop ? FolderError::Cancelled : writeMember(run, entry, member);
        if (pack.error != FolderError::None) {
            pack.culprit = entry.name.section(QLatin1Char('/'), -1);
            break;
        }
        directory.append(centralHeader(member));
    }
    if (pack.error == FolderError::None) {
        const qint64 start = out.pos();
        const bool written = writeAll(out, directory) && writeAll(out, endRecord(int(listing.entries.size()), directory.size(), start))
                             && out.flush();
        if (!written) pack.error = FolderError::WriteFailed;
        pack.size = out.size();
    }
    out.close();
    if (pack.error != FolderError::None) out.remove();
    return pack;
}

UnpackedFolder unpackFolder(const QString& zipPath, const QString& parentDir, const QString& title,
                            const std::atomic_bool& stop, const FolderProgress& progress, const UnpackLimits& limits) {
    UnpackedFolder result;
    QFile zip(zipPath);
    if (!zip.open(QIODevice::ReadOnly)) {
        result.error = FolderError::Unreadable;
        return result;
    }
    ZipReader reader(zip, limits);
    result.error = reader.load();
    if (result.error != FolderError::None) return result;
    if (!QDir().mkpath(parentDir)) {
        result.error = FolderError::WriteFailed;
        return result;
    }
    sweepOldStaging(parentDir);
    if (lacksSpace(parentDir, reader.declaredBytes())) {
        result.error = FolderError::NoSpace;
        return result;
    }
    QTemporaryDir staging(QDir(parentDir).filePath(QStringLiteral(".zalos-folder-XXXXXX")));
    if (!staging.isValid()) {
        result.error = FolderError::WriteFailed;
        return result;
    }
    result.error = extractMembers(zip, reader, staging.path(), stop, progress, limits, &result.files);
    if (result.error == FolderError::None && stop) result.error = FolderError::Cancelled;
    if (result.error != FolderError::None) return result;
    result.path = publishFolder(staging.path(), parentDir, FolderMessage::safeTitle(title));
    if (result.path.isEmpty()) result.error = FolderError::WriteFailed;
    else staging.setAutoRemove(false);
    return result;
}

}
