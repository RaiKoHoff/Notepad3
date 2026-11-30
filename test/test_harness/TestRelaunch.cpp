#include <windows.h>
#include <shellapi.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
}

#include "RelaunchMode.inc"
#include "RelaunchHelpers.inc"
static bool s_bIsProcessElevated;
static bool s_IsThisAnElevatedRelaunch;
static bool s_bIsRunAsAdmin;
static bool s_flagDisplayHelp;
static std::wstring commandLine;
static std::wstring launchedArguments;
static std::wstring launchedFile;
static bool shellSuccess;
static int launches;
static bool failNew;
static bool failLength;
static int failHeapAt;
static bool clobberLastErrorOnFree;

void* operator new(size_t size) {
    if (failLength) { failLength = false; throw std::length_error("injected"); }
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failHeapAt && --failHeapAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes) {
    return HeapReAlloc(heap, flags, ptr, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) {
    BOOL const result = HeapFree(heap, flags, ptr);
    if (clobberLastErrorOnFree) { SetLastError(ERROR_INVALID_HANDLE); }
    return result;
}
static LPWSTR TestGetCommandLine() { return commandLine.data(); }
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    ++launches;
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedFile = info->lpFile ? info->lpFile : L"";
    if (!shellSuccess) { SetLastError(ERROR_CANCELLED); }
    return shellSuccess;
}
static HWND TestGetForegroundWindow() { return nullptr; }
static HMONITOR TestMonitorFromWindow(HWND, DWORD) { return nullptr; }
#undef GetCommandLine
#define GetCommandLine TestGetCommandLine
#undef ShellExecuteExW
#define ShellExecuteExW TestShellExecuteExW
#undef GetForegroundWindow
#define GetForegroundWindow TestGetForegroundWindow
#undef MonitorFromWindow
#define MonitorFromWindow TestMonitorFromWindow
#include "RelaunchElevated.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Flags.bDoRelaunchElevated = true;
    Paths.IniFile = Path_Allocate(L"C:\\Config\\settings.ini");
    commandLine = L"\"C:\\Program Files\\Notepad3.exe\" /u /n \"file.txt\"";
    shellSuccess = true;
    CHECK(RelaunchElevated(nullptr));
    CHECK(launches == 1 && launchedArguments == L"/f \"C:\\Config\\settings.ini\" /n \"file.txt\" ");
    CHECK(!launchedFile.empty());
    CHECK(RelaunchElevated(L"/f \"C:\\other.ini\" -u /x"));
    CHECK(launchedArguments == L"/f \"C:\\other.ini\" /x ");
    CHECK(RelaunchElevated(L"/f \"C:\\folder /u name.ini\""));
    CHECK(launchedArguments == L"/f \"C:\\folder name.ini\" ");
    shellSuccess = false;
    clobberLastErrorOnFree = true;
    CHECK(!RelaunchElevated(L"/x"));
#if STANDARD_RELAUNCH
    CHECK(GetLastError() == ERROR_CANCELLED);
    clobberLastErrorOnFree = false;
    shellSuccess = true;
    std::wstring const longArguments(CMDLN_LENGTH_LIMIT + 1, L'x');
    int const beforeFailures = launches;
    CHECK(!RelaunchElevated(longArguments.c_str()));
    CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeFailures);
    failNew = true;
    CHECK(!RelaunchElevated(L"/a sufficiently long argument that must allocate"));
    CHECK(!failNew && GetLastError() == ERROR_OUTOFMEMORY && launches == beforeFailures);
    failLength = true;
    CHECK(!RelaunchElevated(L"/a sufficiently long argument that must allocate"));
    CHECK(!failLength && GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeFailures);
    failHeapAt = 1;
    CHECK(!RelaunchElevated(L"/x"));
    CHECK(!failHeapAt && GetLastError() == ERROR_OUTOFMEMORY && launches == beforeFailures);
    Path_GetModuleFilePath(nullptr);
    failHeapAt = 2;
    CHECK(!RelaunchElevated(L"/x"));
    CHECK(!failHeapAt && GetLastError() == ERROR_GEN_FAILURE && launches == beforeFailures);
    Path_Release(Paths.IniFile);
    Paths.IniFile = nullptr;
    int const beforeEmpty = launches;
    CHECK(!RelaunchElevated(L"/u") && launches == beforeEmpty);
    std::wstring const limitArguments(CMDLN_LENGTH_LIMIT - 1, L'x');
    CHECK(RelaunchElevated(limitArguments.c_str()));
    CHECK(launchedArguments.size() == CMDLN_LENGTH_LIMIT);
    std::wstring const tooLong(CMDLN_LENGTH_LIMIT, L'x');
    int const beforeTooLong = launches;
    CHECK(!RelaunchElevated(tooLong.c_str()));
    CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeTooLong);
#endif
    s_bIsProcessElevated = true;
    int const previousLaunches = launches;
    CHECK(!RelaunchElevated(nullptr) && launches == previousLaunches);
    Path_Release(Paths.IniFile);
    Path_GetModuleFilePath(nullptr);
    std::printf("Elevated relaunch checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
