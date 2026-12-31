#pragma once

#include <QByteArray>
#include <QString>

namespace Zalos::Core::Platform {

struct MemoryMap {
    qint64 heapKb{0};
    qint64 stackKb{0};
    qint64 windowBuffersKb{0};
    qint64 appKb{0};
    qint64 librariesKb{0};
    qint64 writtenPagesKb{0};
    qint64 fontsKb{0};
    qint64 otherKb{0};
    int mappings{0};

    qint64 totalKb() const { return heapKb + stackKb + windowBuffersKb + appKb + librariesKb + fontsKb + otherKb; }
    QString report() const;

    static MemoryMap parse(const QByteArray& smaps, const QByteArray& appPath);
    static MemoryMap ofThisProcess();
};

}
