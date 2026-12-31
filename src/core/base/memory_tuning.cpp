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
#include <mimalloc-stats.h>

#pragma weak mi_option_set_default
#pragma weak mi_option_get
#pragma weak mi_collect
#pragma weak mi_stats_get
#pragma weak mi_stats_get_bin_size
#pragma weak mi_theap_get_default
#pragma weak mi_theap_stats_merge_to_heap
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

QString allocatorBlocks() {
#if defined(__linux__) && defined(__ELF__)
    if (!mi_stats_get || !mi_stats_get_bin_size || !mi_theap_get_default || !mi_theap_stats_merge_to_heap) return {};
    mi_theap_stats_merge_to_heap(mi_theap_get_default());
    mi_stats_t_decl(stats);
    if (!mi_stats_get(&stats)) return {};
    size_t small = 0;
    size_t medium = 0;
    size_t large = static_cast<size_t>(qMax<int64_t>(0, stats.malloc_huge.current));
    for (size_t bin = 0; bin < MI_BIN_SINGLETON; ++bin) {
        const size_t blockSize = mi_stats_get_bin_size(bin);
        const size_t bytes = static_cast<size_t>(qMax<int64_t>(0, stats.malloc_bins[bin].current)) * blockSize;
        if (blockSize <= 1024) small += bytes;
        else if (blockSize <= 32 * 1024) medium += bytes;
        else large += bytes;
    }
    const size_t held = static_cast<size_t>(qMax<int64_t>(0, stats.page_committed.current));
    return QStringLiteral("used=%1MiB held=%2MiB up_to_1K=%3MiB up_to_32K=%4MiB larger=%5MiB pages=%6 abandoned=%7 threads=%8")
        .arg(mebibytes(small + medium + large), mebibytes(held), mebibytes(small), mebibytes(medium), mebibytes(large))
        .arg(stats.pages.current).arg(stats.pages_abandoned.current).arg(stats.threads.current);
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
