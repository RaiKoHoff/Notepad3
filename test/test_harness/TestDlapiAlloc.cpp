#include <new>
#include <cstdlib>
#include <windows.h>

static volatile LONG failNextAllocation;

extern "C" void TestFailNextCppAllocation(void)
{
    InterlockedExchange(&failNextAllocation, 1);
}

void* operator new(size_t size)
{
    if (InterlockedExchange(&failNextAllocation, 0)) { throw std::bad_alloc(); }
    if (void* const memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
