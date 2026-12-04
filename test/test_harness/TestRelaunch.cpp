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
#include "SnapshotMode.inc"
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
static bool releaseModuleDuringShell;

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
    if (releaseModuleDuringShell) { Path_GetModuleFilePath(nullptr); }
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

static bool snapshotSaveSuccess = true;
static bool snapshotLaunchSuccess = true;
static bool snapshotTempSuccess = true;
#if STANDARD_ELEVATED_SNAPSHOT
static bool snapshotReservationSuccess = true;
#endif
static int snapshotSaves;
static int snapshotLaunches;
static int saveDone;
static int deletedFiles;
static int deletedSnapshots;
#if STANDARD_ELEVATED_SNAPSHOT
static int snapshotReservations;
#endif
static std::wstring snapshotArgs;
static std::wstring snapshotPath;
static bool SaveAllSettings(bool) { return true; }
static bool IsAppClosing() { return false; }
static DocPos SciCall_GetCurrentPos() { return 12; }
static DocLn SciCall_LineFromPosition(DocPos) { return 2; }
static DocPos SciCall_GetColumn(DocPos) { return 4; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return { 1, 2, 300, 400, false, 100, 96 }; }
static int Encoding_GetCurrent() { return 0; }
static int Encoding_GetNameW(int, LPWSTR output, size_t capacity) {
    return SUCCEEDED(StringCchCopyW(output, capacity, L"UTF-8")) ? 5 : 0;
}
static bool FileIO(bool, LPCWSTR path, EditFileIOStatus*, FileLoadFlags, FileSaveFlags, bool) {
    ++snapshotSaves;
    snapshotPath = path ? path : L"";
    if (!snapshotSaveSuccess) { Globals.dwLastError = ERROR_WRITE_FAULT; }
    return snapshotSaveSuccess;
}
static bool TestRelaunch(LPCWSTR args) {
    ++snapshotLaunches;
    snapshotArgs = args ? args : L"";
    if (!snapshotLaunchSuccess) { SetLastError(ERROR_CANCELLED); }
    return snapshotLaunchSuccess;
}
static void SetSaveDone() { ++saveDone; }
static DWORD WINAPI TestGetTempPathW(DWORD size, LPWSTR output) {
    if (!snapshotTempSuccess) { SetLastError(ERROR_PATH_NOT_FOUND); return 0; }
    StringCchCopyW(output, size, L"C:\\Temp\\");
    return 8;
}
static UINT WINAPI TestGetTempFileNameW(LPCWSTR, LPCWSTR, UINT, LPWSTR output) {
    StringCchCopyW(output, MAX_PATH, L"C:\\Temp\\NP3A123.tmp");
    return 1;
}
#if !STANDARD_ELEVATED_SNAPSHOT
static BOOL TestPathIsExistingFile(LPCWSTR) { return FALSE; }
#endif
static BOOL WINAPI TestDeleteFileW(LPCWSTR) { ++deletedFiles; return TRUE; }
#if SNAPSHOT_FILE_TEXT
static HANDLE TestSnapshotCreateFile(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) {
    ++snapshotReservations;
    if (!snapshotReservationSuccess) { SetLastError(ERROR_FILE_EXISTS); return INVALID_HANDLE_VALUE; }
    return reinterpret_cast<HANDLE>(1);
}
static bool TestSnapshotDeleteFile(LPCWSTR) { ++deletedSnapshots; return true; }
static BOOL WINAPI TestCloseHandle(HANDLE) { return TRUE; }
#elif STANDARD_ELEVATED_SNAPSHOT
static HANDLE TestSnapshotCreateFile(HPATHL, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) {
    ++snapshotReservations;
    if (!snapshotReservationSuccess) { SetLastError(ERROR_FILE_EXISTS); return INVALID_HANDLE_VALUE; }
    return reinterpret_cast<HANDLE>(1);
}
static bool TestSnapshotDeleteFile(HPATHL) { ++deletedSnapshots; return true; }
static BOOL WINAPI TestCloseHandle(HANDLE) { return TRUE; }
#endif
#undef GetTempPathW
#undef GetTempFileNameW
#undef DeleteFileW
#define GetTempPathW TestGetTempPathW
#define GetTempFileNameW TestGetTempFileNameW
#define DeleteFileW TestDeleteFileW
#if !STANDARD_ELEVATED_SNAPSHOT
#define PathIsExistingFile TestPathIsExistingFile
#endif
#define RelaunchElevated TestRelaunch
#define RELAUNCH_ELEVATED_BUF_ARG L"tmpfbuf="
#if SNAPSHOT_FILE_TEXT
#undef CloseHandle
#define Path_CreateFilePath TestSnapshotCreateFile
#define Path_DeleteFilePath TestSnapshotDeleteFile
#define CloseHandle TestCloseHandle
#elif STANDARD_ELEVATED_SNAPSHOT
#undef CloseHandle
#define Path_CreateFile TestSnapshotCreateFile
#define Path_DeleteFile TestSnapshotDeleteFile
#define CloseHandle TestCloseHandle
#endif
#include "DoElevatedRelaunch.inc"
#undef RelaunchElevated

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Flags.bDoRelaunchElevated = true;
    Paths.IniFile = L"C:\\Config\\settings.ini";
    commandLine = L"\"C:\\Program Files\\Notepad3.exe\" /u /n \"file.txt\"";
    shellSuccess = true;
    CHECK(RelaunchElevated(nullptr));
    CHECK(launches == 1 && launchedArguments == L"/f \"C:\\Config\\settings.ini\" /n \"file.txt\" ");
    CHECK(!launchedFile.empty());
    CHECK(RelaunchElevated(L"/f \"C:\\other.ini\" -u /x"));
    CHECK(launchedArguments == L"/f \"C:\\other.ini\" /x ");
    CHECK(RelaunchElevated(L"/f \"C:\\folder /u name.ini\""));
    CHECK(launchedArguments == L"/f \"C:\\folder name.ini\" ");
    std::wstring const expectedExecutable = launchedFile;
    releaseModuleDuringShell = true;
    CHECK(RelaunchElevated(L"/f x"));
    releaseModuleDuringShell = false;
    CHECK(launchedFile == expectedExecutable);
    CHECK(RelaunchElevated(L"/f x"));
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
#if RELAUNCH_MODULE_TEXT
    failNew = true;
    CHECK(!RelaunchElevated(L"/f x"));
    CHECK(!failNew && GetLastError() == ERROR_OUTOFMEMORY && launches == beforeFailures);
    failLength = true;
    CHECK(!RelaunchElevated(L"/f x"));
    CHECK(!failLength && GetLastError() == ERROR_INSUFFICIENT_BUFFER && launches == beforeFailures);
    Path_GetModuleFilePath(nullptr);
    failHeapAt = 1;
    CHECK(!RelaunchElevated(L"/f x"));
    CHECK(!failHeapAt && GetLastError() == ERROR_GEN_FAILURE && launches == beforeFailures);
#else
    failHeapAt = 1;
    CHECK(!RelaunchElevated(L"/x"));
    CHECK(!failHeapAt && GetLastError() == ERROR_OUTOFMEMORY && launches == beforeFailures);
    Path_GetModuleFilePath(nullptr);
    failHeapAt = 2;
    CHECK(!RelaunchElevated(L"/x"));
    CHECK(!failHeapAt && GetLastError() == ERROR_GEN_FAILURE && launches == beforeFailures);
#endif
    Paths.IniFile.clear();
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
    Path_GetModuleFilePath(nullptr);
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    EditFileIOStatus status{};
    CHECK(DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1);
    CHECK(snapshotPath == L"C:\\Temp\\NP3A123.txt");
    CHECK(snapshotArgs == L"/QS /UTF-8 /pos 1,2,300,400,96,0 /g 3,5 /tmpfbuf=\"C:\\Temp\\NP3A123.txt\"  \"C:\\Work\\document.txt\"");
    CHECK(snapshotArgs.find(L"/QS ") != std::wstring::npos);
    CHECK(snapshotArgs.find(L"/tmpfbuf=\"C:\\Temp\\NP3A123.txt\"") != std::wstring::npos);
    CHECK(snapshotArgs.find(L"\"C:\\Work\\document.txt\"") != std::wstring::npos);
#if STANDARD_ELEVATED_SNAPSHOT
    snapshotTempSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_PATH_NOT_FOUND);
    snapshotTempSuccess = true;
    snapshotReservationSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 1 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_FILE_EXISTS);
    CHECK(deletedFiles == 1 && deletedSnapshots == 0);
    snapshotReservationSuccess = true;
    snapshotSaveSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 2 && snapshotLaunches == 1 && saveDone == 1 && Globals.dwLastError == ERROR_WRITE_FAULT);
    CHECK(deletedFiles == 2 && deletedSnapshots == 1);
    snapshotSaveSuccess = true;
    snapshotLaunchSuccess = false;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2 && saveDone == 1 && Globals.dwLastError == ERROR_CANCELLED);
    CHECK(deletedFiles == 3 && deletedSnapshots == 2);
    snapshotLaunchSuccess = true;
    CHECK(!DoElevatedRelaunch(nullptr, true));
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2 && Globals.dwLastError == ERROR_INVALID_PARAMETER);
    int const beforeDeleted = deletedFiles;
    failNew = true;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(!failNew && Globals.dwLastError == ERROR_OUTOFMEMORY && deletedFiles == beforeDeleted + 1);
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2);
#if !SNAPSHOT_FILE_TEXT
    failHeapAt = 1;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(!failHeapAt && Globals.dwLastError == ERROR_OUTOFMEMORY && deletedFiles == beforeDeleted + 2);
    CHECK(snapshotSaves == 3 && snapshotLaunches == 2);
#endif
    Paths.CurrentFile = L"C:\\Work\\document.tmp";
    int const previousReservations = snapshotReservations;
    snapshotSaveSuccess = false;
    int const previousSnapshotDeletes = deletedSnapshots;
    int const previousGuardDeletes = deletedFiles;
    CHECK(!DoElevatedRelaunch(&status, true));
    CHECK(snapshotReservations == previousReservations && snapshotPath == L"C:\\Temp\\NP3A123.tmp");
    CHECK(deletedSnapshots == previousSnapshotDeletes && deletedFiles == previousGuardDeletes + 1);
    snapshotSaveSuccess = true;
#endif
    std::printf("Elevated relaunch checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
