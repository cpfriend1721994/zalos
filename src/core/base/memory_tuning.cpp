#include "core/base/memory_tuning.h"
#include "core/base/zstd_util.h"

#include <QByteArray>
#include <QFile>
#include <QStringList>
#include <QThread>
#include <QThreadPool>
#include <QtEnvironmentVariables>

#include <iterator>

#if defined(__linux__) && defined(__ELF__)
#include <mimalloc.h>

#pragma weak mi_option_set_default
#pragma weak mi_option_get
#pragma weak mi_collect
#pragma weak mi_process_info
#endif

namespace Zalos::Core {

#if defined(__linux__) && defined(__ELF__)
namespace {

bool allocatorLinked() {
    return mi_option_set_default != nullptr && mi_option_get != nullptr;
}

QString mebibytes(size_t bytes) {
    return QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1);
}

QString transparentHugePagesState() {
    QFile status(QStringLiteral("/proc/self/status"));
    if (!status.open(QIODevice::ReadOnly)) return QStringLiteral("?");
    const QByteArray key("THP_enabled:");
    for (const QByteArray& line : status.readAll().split('\n')) {
        if (line.startsWith(key)) return QString::fromLatin1(line.mid(key.size()).trimmed());
    }
    return QStringLiteral("?");
}

}
#endif

void configureAllocator() {
#if defined(__linux__) && defined(__ELF__)
    if (!allocatorLinked()) return;
    mi_option_set_default(mi_option_purge_delay, 0);
    mi_option_set_default(mi_option_arena_purge_mult, 1);
    mi_option_set_default(mi_option_page_commit_on_demand, 1);
#endif
}

void configureThreadPool() {
    const int cores = qMax(1, QThread::idealThreadCount());
    QThreadPool::globalInstance()->setMaxThreadCount(qBound(2, cores, 4));
    QThreadPool::globalInstance()->setExpiryTimeout(10000);
}

QString allocatorReport() {
#if defined(__linux__) && defined(__ELF__)
    if (!allocatorLinked()) return {};
    struct Entry {
        const char* name;
        mi_option_t option;
    };
    static constexpr Entry kEntries[] = {
        {"arena_eager_commit", mi_option_arena_eager_commit},
        {"allow_large_os_pages", mi_option_allow_large_os_pages},
        {"arena_reserve", mi_option_arena_reserve},
        {"page_full_retain", mi_option_page_full_retain},
        {"allow_thp", mi_option_allow_thp},
        {"pagemap_commit", mi_option_pagemap_commit},
        {"purge_decommits", mi_option_purge_decommits},
        {"purge_delay", mi_option_purge_delay},
        {"arena_purge_mult", mi_option_arena_purge_mult},
        {"page_commit_on_demand", mi_option_page_commit_on_demand},
    };
    QStringList parts;
    parts.reserve(static_cast<qsizetype>(std::size(kEntries)) + 1);
    for (const Entry& entry : kEntries) {
        parts.append(QStringLiteral("%1=%2").arg(QLatin1String(entry.name)).arg(mi_option_get(entry.option)));
    }
    parts.append(QStringLiteral("thp_enabled=%1").arg(transparentHugePagesState()));
    return parts.join(QLatin1Char(' '));
#else
    return {};
#endif
}

QString allocatorUsage() {
#if defined(__linux__) && defined(__ELF__)
    if (!mi_process_info) return {};
    size_t currentRss = 0;
    size_t peakRss = 0;
    size_t currentCommit = 0;
    size_t peakCommit = 0;
    mi_process_info(nullptr, nullptr, nullptr, &currentRss, &peakRss, &currentCommit, &peakCommit, nullptr);
    return QStringLiteral("rss=%1MiB peak_rss=%2MiB commit=%3MiB peak_commit=%4MiB")
        .arg(mebibytes(currentRss), mebibytes(peakRss), mebibytes(currentCommit), mebibytes(peakCommit));
#else
    return {};
#endif
}

void configureJsHeapLimit() {
    if (qEnvironmentVariableIsEmpty("QV4_GC_MAX_HEAP_SIZE")) {
        qputenv("QV4_GC_MAX_HEAP_SIZE", QByteArrayLiteral("32"));
    }
}

void decayProcessHeap() {
#if defined(__linux__) && defined(__ELF__)
    if (mi_collect) mi_collect(false);
#endif
}

void releaseThreadHeap() {
    ZstdUtil::releaseThreadZstdContexts();
#if defined(__linux__) && defined(__ELF__)
    if (mi_collect) mi_collect(false);
#endif
}

void trimProcessHeap() {
    ZstdUtil::releaseThreadZstdContexts();
#if defined(__linux__) && defined(__ELF__)
    if (mi_collect) mi_collect(true);
#endif
}

}
