#include "core/platform/memory_tuning.h"

#include <QByteArray>
#include <QtEnvironmentVariables>

#if defined(__linux__) && defined(__ELF__)
extern "C" {
void mi_option_set_default(int option, long value) __attribute__((weak));
void mi_collect(bool force) __attribute__((weak));
}
#endif

namespace Zalos::Core::Platform {

#if defined(__linux__) && defined(__ELF__)
namespace {

constexpr int kMiOptionArenaEagerCommit = 4;
constexpr int kMiOptionPurgeDecommits = 5;
constexpr int kMiOptionAllowLargeOsPages = 6;
constexpr int kMiOptionPurgeDelay = 15;
constexpr int kMiOptionArenaReserve = 23;
constexpr int kMiOptionArenaPurgeMult = 24;
constexpr int kMiOptionPageFullRetain = 35;
constexpr int kMiOptionPageCommitOnDemand = 39;
constexpr int kMiOptionAllowThp = 42;

}
#endif

void configureAllocator() {
#if defined(__linux__) && defined(__ELF__)
    if (!mi_option_set_default) return;
    mi_option_set_default(kMiOptionArenaEagerCommit, 0);
    mi_option_set_default(kMiOptionPurgeDecommits, 1);
    mi_option_set_default(kMiOptionAllowLargeOsPages, 0);
    mi_option_set_default(kMiOptionPurgeDelay, 0);
    mi_option_set_default(kMiOptionArenaReserve, 32768);
    mi_option_set_default(kMiOptionArenaPurgeMult, 1);
    mi_option_set_default(kMiOptionPageFullRetain, 0);
    mi_option_set_default(kMiOptionPageCommitOnDemand, 1);
    mi_option_set_default(kMiOptionAllowThp, 0);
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

void trimProcessHeap() {
#if defined(__linux__) && defined(__ELF__)
    if (mi_collect) mi_collect(true);
#endif
}

}
