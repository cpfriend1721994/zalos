#pragma once

namespace Zalos::Core::Platform {

void configureAllocator();
void configureJsHeapLimit();
void decayProcessHeap();
void trimProcessHeap();

}
