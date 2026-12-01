#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
}

static bool failNew;
static bool failLength;
static int logs;
void* operator new(size_t size)
{
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failLength) { failLength = false; throw std::length_error("injected"); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" void DiagLog(const wchar_t*, ...) { ++logs; }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) { return HeapAlloc(heap, flags, bytes); }
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes) { return HeapReAlloc(heap, flags, ptr, bytes); }
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) { return HeapFree(heap, flags, ptr); }

#include "SaveCopyDirectory.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.CurrentFile = Path_Allocate(L"C:\\work\\document.txt");
    HPATHL directory = Path_Allocate(NULL);
    HPATHL file = Path_Allocate(L"C:\\copies\\copy.txt");
    CHECK(Paths.CurrentFile && directory && file);
    if (!Paths.CurrentFile || !directory || !file) return 1;

    std::wstring lastCopyDirectory;
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, true);
    CHECK(wcscmp(Path_Get(directory), L"C:\\work") == 0);
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, true);
    CHECK(wcscmp(Path_Get(directory), L"C:\\copies") == 0);
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, false);
    CHECK(wcscmp(Path_Get(directory), L"C:\\work") == 0);

    Path_Reset(file, L"C:\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"C:\\");
    Path_Reset(file, L"\\\\?\\C:\\folder\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"\\\\?\\C:\\folder");
    Path_Reset(file, L"\\\\server\\share\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"\\\\server\\share");

    std::wstring longFile = L"C:\\" + std::wstring(200, L'x') + L"\\file.txt";
    Path_Reset(file, longFile.c_str());
    std::wstring const previous = lastCopyDirectory;
    failNew = true;
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(!failNew && lastCopyDirectory == previous && logs == 1);
    Path_Reset(file, longFile.c_str());
    failLength = true;
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(!failLength && lastCopyDirectory == previous && logs == 2);
    Path_Reset(file, longFile.c_str());
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == longFile.substr(0, longFile.size() - 9));

    Path_Release(file);
    Path_Release(directory);
    Path_Release(Paths.CurrentFile);
    std::printf("Save Copy directory checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
