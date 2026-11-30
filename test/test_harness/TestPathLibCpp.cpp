#include <shlobj.h>
#include <cstdlib>
#include <new>
#include <stdexcept>

extern "C" {
#include "PathLib.h"

static int envMode;
static int failNewAt;
static bool failLength;
static int failHeapAt;
static bool failRealloc;
static int diagnostics;

void TestSetEnvMode(int mode) { envMode = mode; }
void TestFailNew(int at) { failNewAt = at; }
bool TestNewFailed() { return !failNewAt; }
void TestFailLength() { failLength = true; }
bool TestLengthFailed() { return !failLength; }
int TestDiagnosticCount() { return diagnostics; }
void TestFailRealloc() { failRealloc = true; }
bool TestReallocFailed() { return !failRealloc; }
void TestFailHeap(int at) { failHeapAt = at; }
bool TestHeapFailed() { return !failHeapAt; }
LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T size) {
    if (failHeapAt && --failHeapAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, size);
}
LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T size) {
    if (failRealloc) { failRealloc = false; return nullptr; }
    return HeapReAlloc(heap, flags, memory, size);
}
BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory) { return HeapFree(heap, flags, memory); }
void WINAPI TestPathOutputDebugStringW(LPCWSTR) { ++diagnostics; SetLastError(ERROR_INVALID_FUNCTION); }

DWORD WINAPI TestPathGetEnvironmentVariableW(LPCWSTR name, LPWSTR output, DWORD size)
{
    LPCWSTR value = nullptr;
    if (wcscmp(name, L"ALLUSERSPROFILE") == 0) { value = L"C:\\fixture"; }
    if (wcscmp(name, L"APPDATA") == 0) { value = L"D:\\fixture"; }
    if (!value) { return 0; }
    DWORD const length = static_cast<DWORD>(wcslen(value));
    if (!output) { return length + 1; }
    if (wcscmp(name, L"ALLUSERSPROFILE") == 0) {
        if (envMode == 1) { return size + 1; }
        if (envMode == 2) { return 0; }
    }
    if (size <= length) { return length + 1; }
    if (FAILED(StringCchCopyW(output, size, value))) { return 0; }
    return length;
}

bool TestKnownFolderCpp(HPATHL path)
{
    return Path_GetKnownFolder(FOLDERID_Profile, path);
}
}

void* operator new(size_t size)
{
    if (failLength) { failLength = false; throw std::length_error("injected"); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
