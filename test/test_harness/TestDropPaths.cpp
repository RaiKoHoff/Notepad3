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

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};
}

static bool failNew;
static int failNewAt;
static int failHeapAt;
void* operator new(size_t size)
{
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes)
{
    if (failHeapAt && --failHeapAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes)
{
    if (failHeapAt && --failHeapAt == 0) { return nullptr; }
    return HeapReAlloc(heap, flags, ptr, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) { return HeapFree(heap, flags, ptr); }
extern "C" void DiagLog(const wchar_t*, ...) {}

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
#if DROP_DISPATCH_TEXT
    failNewAt = failAfterFinish;
#else
    failHeapAt = failAfterFinish;
#endif
    failAfterFinish = 0;
}
static DWORD TestGetTempPath(DWORD capacity, LPWSTR output)
{
    LPCWSTR const path = L"C:\\Temp\\";
    if (FAILED(StringCchCopyW(output, capacity, path))) { return capacity + 1; }
    return static_cast<DWORD>(wcslen(path));
}
[[maybe_unused]] static bool TestKnownFolder(REFKNOWNFOLDERID, HPATHL path, bool* failed)
{
    *failed = false;
    return Path_Reset(path, L"C:\\Users\\Me\\AppData\\Local") > 0;
}
[[maybe_unused]] static bool TestKnownFolderText(REFKNOWNFOLDERID, std::wstring& path, bool* failed)
{
    *failed = false;
    path = L"C:\\Users\\Me\\AppData\\Local";
    return true;
}
static DWORD TestAttributesPath(LPCWSTR text)
{
    if (wcsstr(text, L"missing")) { return INVALID_FILE_ATTRIBUTES; }
    return wcsstr(text, L"folder-drop") ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
static HRESULT TestCreateDirectory(LPCWSTR) { return S_OK; }
static BOOL TestCopyFile(LPCWSTR source, LPCWSTR destination, BOOL failIfExists)
{
    copiedSource = source;
    copiedDestination = destination;
    copyFailIfExists = failIfExists != FALSE;
    if (copyError) { SetLastError(copyError); return FALSE; }
    return TRUE;
}
[[maybe_unused]] static bool TestDeleteFile(HPATHL path) { deleted.emplace_back(Path_Get(path)); return true; }
[[maybe_unused]] static bool TestDeleteFilePath(LPCWSTR path) { deleted.emplace_back(path); return true; }
[[maybe_unused]] static int TestCompare(LPCWSTR a, LPCWSTR b, LPCWSTR, bool normalize)
{
    if (normalize && failNormalizedCompare) { return -1; }
    return CompareStringOrdinal(a, -1, b, -1, TRUE) - CSTR_EQUAL;
}
[[maybe_unused]] static int TestCompare(HPATHL a, LPCWSTR b, LPCWSTR base, bool normalize)
{
    return TestCompare(Path_Get(a), b, base, normalize);
}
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
static bool IsFileChangedFlagSet() { return false; }
static bool IsFileDeletedFlagSet() { return false; }
static void SetFileObservationData(bool, void*) {}
#if DROP_DISPATCH_TEXT
static LRESULT _OnDropOneFile(HWND, LPCWSTR, WININFO*) { ++opened; return 0; }
#else
static LRESULT _OnDropOneFile(HWND, HPATHL, WININFO*) { ++opened; return 0; }
#endif
enum class InstanceLookupResult { NotFound, Found, Failed };
template <typename Path> // HPATHL or LPCWSTR, depending on the source's lookup interface
static InstanceLookupResult FindOtherInstance(HWND*, Path) { return InstanceLookupResult::NotFound; }
static BOOL TestForeground(HWND) { ++foreground; return TRUE; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return {}; }
static bool DialogNewWindow(HWND, bool, LPCWSTR, WININFO*) { ++launched; return true; }
static void UpdateToolbar_Now(HWND) {}

#define DragQueryFileW TestDragQueryFile
#define DragFinish TestDragFinish
#define GetTempPathW TestGetTempPath
#define Path_GetKnownFolderChecked TestKnownFolder
#define Path_GetKnownFolderText TestKnownFolderText
#define Path_CreateDirectoryExPath TestCreateDirectory
#define CopyFileW TestCopyFile
#define Path_DeleteFile TestDeleteFile
#define Path_DeleteFilePath TestDeleteFilePath
#define Path_StrgComparePathText TestCompare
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

    HPATHL current = Path_Allocate(snapshot.eff.c_str());
    Paths.CurrentFile = snapshot.eff;
    CHECK(_RegisterDropSnapshot(Path_Get(current)) && _RegisterDropSnapshot(Path_Get(current)) && s_dropSnapshots.size() == 1);
    failNormalizedCompare = true;
    _CleanupDropSnapshots(false);
    CHECK(deleted.empty() && s_dropSnapshots.size() == 1);
    failNormalizedCompare = false;
#if !DROP_DISPATCH_TEXT
    failHeapAt = 1;
    _CleanupDropSnapshots(false);
    CHECK(!failHeapAt && deleted.empty() && s_dropSnapshots.size() == 1);
#endif
    _CleanupDropSnapshots(false);
    CHECK(deleted.empty() && s_dropSnapshots.size() == 1);
    _CleanupDropSnapshots(true);
    CHECK(deleted.size() == 1 && s_dropSnapshots.empty());
    Path_Release(current);
    Paths.CurrentFile.clear();

    HPATHL orphan = Path_Allocate(snapshot.eff.c_str());
    deleted.clear();
    finished = true;
#if DROP_DISPATCH_TEXT
    failNew = true;
    CHECK(!_RegisterDropForDispatch(Path_Get(orphan), true));
    CHECK(!failNew && deleted.size() == 1 && reports == 1 && lastReport == ERROR_OUTOFMEMORY);
#else
    failHeapAt = 1;
    CHECK(!_RegisterDropForDispatch(orphan, true));
    CHECK(!failHeapAt && deleted.size() == 1 && reports == 1 && lastReport == ERROR_OUTOFMEMORY);
#endif
    Path_Release(orphan);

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
#if DROP_DISPATCH_TEXT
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
#else
    finished = false;
    failAfterFinish = 1;
    deleted.clear();
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(finishCount == 3 && reports == 3 && lastReport == ERROR_OUTOFMEMORY && !reportBeforeFinish);
    CHECK(deleted.size() == 1 && opened == 1 && launched == 1);

    finished = false;
    failAfterFinish = 5;
    deleted.clear();
    MsgDropFiles(nullptr, reinterpret_cast<WPARAM>(drop), 0);
    CHECK(!failHeapAt && finishCount == 4 && reports == 4 && lastReport == ERROR_OUTOFMEMORY && !reportBeforeFinish);
    CHECK(deleted.size() == 1 && opened == 1 && launched == 1 && s_dropSnapshots.empty());
#endif

    std::printf("Drop path checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
