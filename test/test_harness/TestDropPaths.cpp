#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <shlobj.h>
#include <strsafe.h>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};

static bool failNew;
static int failNewAt;
void* operator new(size_t size)
{
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void DiagLog(const wchar_t*, ...) {}

static std::vector<std::wstring> sources;
static std::vector<std::wstring> deleted;
static bool finished;
static int finishCount, reports, missing, opened, launched, watcherOff, watcherOn, foreground;
static int badRead = -1;
static DWORD copyError;
static bool copyFailIfExists;
static bool failNormalizedCompare;
static int failAfterFinish;
static DWORD lastReport;
static bool reportBeforeFinish;
static std::wstring copiedSource, copiedDestination;

static UINT TestDragQueryFile(HDROP, UINT index, LPWSTR output, UINT capacity)
{
    if (index == UINT_MAX) { return static_cast<UINT>(sources.size()); }
    if (index >= sources.size()) { return 0; }
    UINT const length = static_cast<UINT>(sources[index].size());
    if (!output) { return length; }
    if (static_cast<int>(index) == badRead) { return 0; }
    if (capacity <= length) { return 0; }
    StringCchCopyW(output, capacity, sources[index].c_str());
    return length;
}
static void TestDragFinish(HDROP)
{
    finished = true;
    ++finishCount;
    failNewAt = failAfterFinish;
    failAfterFinish = 0;
}
static DWORD TestGetTempPath(DWORD capacity, LPWSTR output)
{
    LPCWSTR const path = L"C:\\Temp\\";
    if (FAILED(StringCchCopyW(output, capacity, path))) { return capacity + 1; }
    return static_cast<DWORD>(wcslen(path));
}
static DWORD TestKnownFolderText(REFKNOWNFOLDERID, std::wstring& path)
{
    path = L"C:\\Users\\Me\\AppData\\Local";
    return ERROR_SUCCESS;
}
static bool dropsDirectoryExists;
static DWORD TestAttributesPath(LPCWSTR text)
{
    if (wcsstr(text, L"missing")) { return INVALID_FILE_ATTRIBUTES; }
    if (dropsDirectoryExists && wcsstr(text, L"\\drops")) { return FILE_ATTRIBUTE_DIRECTORY; }
    return wcsstr(text, L"folder-drop") ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
static DWORD queryError;
static DWORD TestQueryAttributes(LPCWSTR text, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    *data = {};
    if (queryError) { return queryError; }
    data->dwFileAttributes = TestAttributesPath(text);
    return ERROR_SUCCESS;
}
static HRESULT TestCreateDirectory(LPCWSTR) { return S_OK; }
static bool TestCopyFile(LPCWSTR source, LPCWSTR destination, bool failIfExists)
{
    copiedSource = source;
    copiedDestination = destination;
    copyFailIfExists = failIfExists;
    if (copyError) { SetLastError(copyError); return false; }
    return true;
}
static bool TestDeleteFilePath(LPCWSTR path) { deleted.emplace_back(path); return true; }
static int TestCompare(LPCWSTR a, LPCWSTR b, LPCWSTR, bool, bool)
{
    return CompareStringOrdinal(a, -1, b, -1, TRUE) - CSTR_EQUAL;
}
static DWORD TestComparePaths(LPCWSTR a, LPCWSTR b, LPCWSTR, bool, int* order)
{
    if (failNormalizedCompare) { return ERROR_OUTOFMEMORY; }
    *order = CompareStringOrdinal(a, -1, b, -1, TRUE) - CSTR_EQUAL;
    return ERROR_SUCCESS;
}
static std::vector<std::wstring> pruneFiles;
static size_t pruneIndex;
static HANDLE TestFindFirstPath(LPCWSTR, LPWIN32_FIND_DATAW data)
{
    pruneIndex = 0;
    if (pruneFiles.empty()) { return INVALID_HANDLE_VALUE; }
    *data = {};
    wcscpy_s(data->cFileName, pruneFiles[0].c_str());
    return reinterpret_cast<HANDLE>(1);
}
static BOOL TestFindNext(HANDLE, LPWIN32_FIND_DATAW data)
{
    if (++pruneIndex >= pruneFiles.size()) { return FALSE; }
    *data = {};
    wcscpy_s(data->cFileName, pruneFiles[pruneIndex].c_str());
    return TRUE;
}
static BOOL TestFindClose(HANDLE) { return TRUE; }
static bool _IsProcessAlive(DWORD) { return false; }
static void TestReport(LPCWSTR, DWORD error)
{
    ++reports;
    lastReport = error;
    reportBeforeFinish = reportBeforeFinish || !finished;
}
static LONG TestInfoBox(UINT, LPCWSTR, UINT, ...) { ++missing; return 0; }
static bool TestIsKeyDown(int) { return false; }
static bool IsSaveNeeded() { return false; }
static void _PruneOldDropSnapshots(DWORD) {}
static void InstallFileWatching(bool enable) { enable ? ++watcherOn : ++watcherOff; }
static bool fileChanged;
static int discards;
static bool IsFileChangedFlagSet() { return fileChanged; }
static bool IsFileDeletedFlagSet() { return false; }
static void SetFileObservationData(bool, void* data) { if (!data) { ++discards; } }
static LRESULT _OnDropOneFile(HWND, LPCWSTR, WININFO*) { ++opened; return 0; }
enum class InstanceLookupResult { NotFound, Found, Failed };
static InstanceLookupResult FindOtherInstance(HWND*, LPCWSTR) { return InstanceLookupResult::NotFound; }
static BOOL TestForeground(HWND) { ++foreground; return TRUE; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return {}; }
static bool DialogNewWindow(HWND, bool, LPCWSTR, WININFO*) { ++launched; return true; }
static void UpdateToolbar_Now(HWND) {}

#define DragQueryFileW TestDragQueryFile
#define DragFinish TestDragFinish
#define GetTempPathW TestGetTempPath
#define Path_GetKnownFolderText TestKnownFolderText
#define Path_CreateDirectoryExPath TestCreateDirectory
#define Path_CopyFilePath TestCopyFile
#define Path_DeleteFilePath TestDeleteFilePath
#define Path_StrgComparePathText TestCompare
#define Path_ComparePathText TestComparePaths
#define Path_QueryAttributesPath TestQueryAttributes
#define Path_FindFirstFilePath TestFindFirstPath
#define FindNextFileW TestFindNext
#define FindClose TestFindClose
#define InfoBoxLastError TestReport
#define InfoBoxLng TestInfoBox
#define IsKeyDown TestIsKeyDown
#define Path_GetFileAttributesPath TestAttributesPath
#define SetForegroundWindow TestForeground
#define IDS_MUI_DROP_NO_FILE 1
#define IDS_MUI_DROP_CAP_EXCEEDED 2
#include "DropPaths.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.ModuleDirectory = L"C:\\App";
    Settings2.MaxFileDropInstances = 5;
    HDROP const drop = reinterpret_cast<HDROP>(1);

    sources = { L"C:\\folder\\" + std::wstring(2200, L'a') + L"\\file.txt" };
    DropEntry longEntry;
    CHECK(_PrepareDropEntry(drop, 0, longEntry) == ERROR_SUCCESS);
    CHECK(longEntry.isOk && !longEntry.snapshot && longEntry.orig == sources[0] && longEntry.eff == sources[0]);
    badRead = 0;
    DropEntry truncated;
    CHECK(_PrepareDropEntry(drop, 0, truncated) == ERROR_INVALID_DATA && !truncated.isOk);
    badRead = -1;
    failNew = true;
    DropEntry allocation;
    CHECK(_PrepareDropEntry(drop, 0, allocation) == ERROR_OUTOFMEMORY && !allocation.isOk);
    sources = { std::wstring(PATHLONG_MAX_CCH, L'a') };
    DropEntry oversized;
    CHECK(_PrepareDropEntry(drop, 0, oversized) == ERROR_INSUFFICIENT_BUFFER && !oversized.isOk);

    sources = { L"C:\\Temp\\archive.txt" };
    copyError = ERROR_ACCESS_DENIED;
    DropEntry denied;
    CHECK(_PrepareDropEntry(drop, 0, denied) == ERROR_ACCESS_DENIED && !denied.isOk && !denied.snapshot);
    CHECK(copyFailIfExists && copiedSource == sources[0]);
    copyError = ERROR_FILE_EXISTS;
    DropEntry collision;
    CHECK(_PrepareDropEntry(drop, 0, collision) == ERROR_FILE_EXISTS && !collision.isOk && deleted.empty());
    copyError = 0;
    DropEntry snapshot;
    CHECK(_PrepareDropEntry(drop, 0, snapshot) == ERROR_SUCCESS && snapshot.isOk && snapshot.snapshot);
    CHECK(snapshot.eff == copiedDestination && snapshot.eff != snapshot.orig);
    sources = { L"C:\\Temp\\" + std::wstring(MAX_PATH_EXPLICIT, L'a') };
    DropEntry longLeaf;
    CHECK(_PrepareDropEntry(drop, 0, longLeaf) == ERROR_INSUFFICIENT_BUFFER && !longLeaf.isOk);
    sources = { L"C:\\work\\other.txt" };
    queryError = ERROR_ACCESS_DENIED;
    DropEntry unqueried;
    CHECK(_PrepareDropEntry(drop, 0, unqueried) == ERROR_ACCESS_DENIED && !unqueried.isOk);
    queryError = 0;

    Paths.CurrentFile = snapshot.eff;
    CHECK(_RegisterDropSnapshot(snapshot.eff.c_str()) && _RegisterDropSnapshot(snapshot.eff.c_str()) && s_dropSnapshots.size() == 1);
    failNormalizedCompare = true;
    _CleanupDropSnapshots(false);
    CHECK(deleted.empty() && s_dropSnapshots.size() == 1);
    failNormalizedCompare = false;
    _CleanupDropSnapshots(false);
    CHECK(deleted.empty() && s_dropSnapshots.size() == 1);
    _CleanupDropSnapshots(true);
    CHECK(deleted.size() == 1 && s_dropSnapshots.empty());

    // A failed comparison keeps a snapshot that may be the loaded document under another spelling.
    deleted.clear();
    CHECK(_RegisterDropSnapshot(snapshot.eff.c_str()));
    Paths.CurrentFile = L"C:\\Other\\alias.txt";
    failNormalizedCompare = true;
    _CleanupDropSnapshots(false);
    CHECK(deleted.empty() && s_dropSnapshots.size() == 1);
    SetLastError(ERROR_SUCCESS);
    CHECK(!_RegisterDropSnapshot(snapshot.eff.c_str()) && GetLastError() == ERROR_OUTOFMEMORY && s_dropSnapshots.size() == 1);
    failNormalizedCompare = false;
    _CleanupDropSnapshots(false);
    CHECK(deleted.size() == 1 && s_dropSnapshots.empty());

    // Pruning likewise keeps a stale snapshot whose comparison fails; a future tick marks it stale.
    std::wstring const stale = L"np3drop-" + std::to_wstring(GetCurrentProcessId()) + L"-18446744073709551000-0-a.txt";
    pruneFiles = { stale };
    dropsDirectoryExists = true;
    deleted.clear();
    failNormalizedCompare = true;
    TestRealPrune(0);
    CHECK(deleted.empty());
    failNormalizedCompare = false;
    TestRealPrune(0);
    CHECK(deleted.size() == 1 && deleted[0].ends_with(stale));
    pruneFiles.clear();
    dropsDirectoryExists = false;
    Paths.CurrentFile.clear();

    deleted.clear();
    finished = true;
    failNew = true;
    CHECK(!_RegisterDropForDispatch(snapshot.eff.c_str(), true));
    CHECK(!failNew && deleted.size() == 1 && reports == 1 && lastReport == ERROR_OUTOFMEMORY);

    reports = 0;
    deleted.clear();
    sources = { L"C:\\Temp\\archive.txt", L"C:\\work\\other.txt", L"C:\\folder-drop" };
    copyError = ERROR_ACCESS_DENIED;
    finished = false;
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(finishCount == 1 && reports == 1 && lastReport == ERROR_ACCESS_DENIED && !reportBeforeFinish);
    CHECK(launched == 1 && opened == 1 && watcherOff == 1 && watcherOn == 1);
    CHECK(deleted.empty());

    sources = { L"C:\\work\\other.txt" };
    finished = false;
    failNew = true;
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(!failNew && finishCount == 2 && reports == 2 && lastReport == ERROR_OUTOFMEMORY && !reportBeforeFinish);
    CHECK(launched == 1 && opened == 1 && watcherOff == 1 && watcherOn == 1);

    sources = { L"C:\\Temp\\archive.txt" };
    copyError = 0;
    // Allocations 1-5 after DragFinish belong to snapshot registration; the next one is the deletion fake's.
    for (int failure = 1; failure <= 5; ++failure) {
        int const finishesBefore = finishCount;
        int const reportsBefore = reports;
        finished = false;
        failAfterFinish = failure;
        deleted.clear();
        MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
        CHECK(!failNewAt && finishCount == finishesBefore + 1 && !reportBeforeFinish);
        CHECK(reports == reportsBefore + 1 && lastReport == ERROR_OUTOFMEMORY);
        CHECK(deleted.size() == 1 && opened == 1 && launched == 1 && s_dropSnapshots.empty());
    }

    // A clean, changed document is discarded only when its query finds it missing.
    Paths.CurrentFile = L"C:\\work\\missing-current.txt";
    fileChanged = true;
    sources = { L"C:\\work\\other.txt" };
    queryError = ERROR_ACCESS_DENIED;
    finished = false;
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(discards == 0);
    queryError = 0;
    finished = false;
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(discards == 1);
    fileChanged = false;
    Paths.CurrentFile.clear();

    std::printf("Drop path checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
