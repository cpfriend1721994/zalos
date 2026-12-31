#pragma once

#include <QString>

namespace Zalos::Core {

void configureAllocator();
void configureThreadPool();
QString allocatorReport();
QString allocatorBlocks();
void configureJsHeapLimit();
void decayProcessHeap();
void releaseThreadHeap();
void trimProcessHeap();

class ThreadHeapRelease {
public:
    ThreadHeapRelease() = default;
    ~ThreadHeapRelease() { releaseThreadHeap(); }
    ThreadHeapRelease(const ThreadHeapRelease&) = delete;
    ThreadHeapRelease& operator=(const ThreadHeapRelease&) = delete;
};

}
