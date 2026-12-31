#include "memory_map.h"

#include <QCoreApplication>
#include <QFile>

namespace Zalos::Core::Platform {

namespace {

bool isMappingHeader(const QByteArray& line) {
    const char first = line.isEmpty() ? '\0' : line.front();
    return (first >= '0' && first <= '9') || (first >= 'a' && first <= 'f');
}

QByteArray mappingName(const QByteArray& line) {
    qsizetype at = 0;
    for (int field = 0; field < 5; ++field) {
        at = line.indexOf(' ', at);
        if (at < 0) return {};
        while (at < line.size() && line.at(at) == ' ') ++at;
    }
    return line.mid(at).trimmed();
}

bool isFont(const QByteArray& name) {
    return name.endsWith(".ttf") || name.endsWith(".otf") || name.endsWith(".ttc");
}

qint64 MemoryMap::* fieldFor(const QByteArray& name, const QByteArray& appPath) {
    if (name.isEmpty() || name == "[heap]") return &MemoryMap::heapKb;
    if (name.startsWith("[stack")) return &MemoryMap::stackKb;
    if (name.startsWith("[anon")) return &MemoryMap::heapKb;
    if (name.contains("wayland-shm")) return &MemoryMap::windowBuffersKb;
    if (name == appPath) return &MemoryMap::appKb;
    if (name.contains(".so")) return &MemoryMap::librariesKb;
    if (isFont(name)) return &MemoryMap::fontsKb;
    return &MemoryMap::otherKb;
}

qint64 kilobytes(const QByteArray& line, qsizetype keyLength) {
    QByteArray value = line.mid(keyLength).trimmed();
    value.truncate(value.indexOf(' '));
    return value.toLongLong();
}

QString mebibytes(qint64 kb) { return QString::number(double(kb) / 1024.0, 'f', 1); }

}

MemoryMap MemoryMap::parse(const QByteArray& smaps, const QByteArray& appPath) {
    MemoryMap map;
    qint64 MemoryMap::* field = &MemoryMap::otherKb;
    for (const QByteArray& line : smaps.split('\n')) {
        if (isMappingHeader(line)) {
            field = fieldFor(mappingName(line), appPath);
            ++map.mappings;
        } else if (line.startsWith("Rss:")) {
            map.*field += kilobytes(line, 4);
        } else if (line.startsWith("Anonymous:") && (field == &MemoryMap::appKb || field == &MemoryMap::librariesKb)) {
            map.writtenPagesKb += kilobytes(line, 10);
        }
    }
    return map;
}

MemoryMap MemoryMap::ofThisProcess() {
    QFile smaps(QStringLiteral("/proc/self/smaps"));
    if (!smaps.open(QIODevice::ReadOnly)) return {};
    return parse(smaps.readAll(), QFile::encodeName(QCoreApplication::applicationFilePath()));
}

QString MemoryMap::report() const {
    if (mappings == 0) return {};
    return QStringLiteral("total=%1MiB heap=%2MiB window_buffers=%3MiB app=%4MiB libraries=%5MiB (written=%6MiB) fonts=%7MiB "
                          "stacks=%8MiB other=%9MiB mappings=%10")
        .arg(mebibytes(totalKb()), mebibytes(heapKb), mebibytes(windowBuffersKb), mebibytes(appKb), mebibytes(librariesKb),
             mebibytes(writtenPagesKb), mebibytes(fontsKb), mebibytes(stackKb), mebibytes(otherKb))
        .arg(mappings);
}

}
