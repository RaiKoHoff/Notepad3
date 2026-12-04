#include <windows.h>
#include <wininet.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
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
CONSTANTS_T const Constants{};
}

static int failHeapAt;
static int heapFrees;
static int failNewAt;
void* operator new(size_t size)
{
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* memory = std::malloc(size)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes)
{
    if (failHeapAt && --failHeapAt == 0) return nullptr;
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes)
{
    if (failHeapAt && --failHeapAt == 0) return nullptr;
    return HeapReAlloc(heap, flags, ptr, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) { ++heapFrees; return HeapFree(heap, flags, ptr); }

static WCHAR const s_wchWndClass[] = L"Notepad3Test";
static bool failNormalize;
static bool TestNormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative)
{
    if (failNormalize) { failNormalize = false; return false; }
    return Path_NormalizeText(path, base, realPath, searchPathIfRelative);
}
#define Path_NormalizeText TestNormalizeText
#include "InstanceLookupMode.inc"
#if !SCOPED_INSTANCE_LOOKUP
static HPATHL s_pthCheckFilePath;
#endif
static HPATHL nestedPath;
static bool triggerNested;
static bool nestedFound;
static HWND nestedWindow;
static bool failFirstWindow;
#if SCOPED_INSTANCE_LOOKUP
static int errors;
static DWORD lastError;
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; lastError = error; return error; }
#endif
static HWND const firstWindow = reinterpret_cast<HWND>(1);
static HWND const secondWindow = reinterpret_cast<HWND>(2);
static LPCWSTR firstWindowPath = L"C:\\lookup\\inner.txt";
static LPCWSTR secondWindowPath = L"C:\\lookup\\outer.txt";
#define IDC_FILENAME 123

static int TestGetClassName(HWND, LPWSTR output, int capacity)
{
    return SUCCEEDED(StringCchCopyW(output, capacity, s_wchWndClass)) ? 12 : 0;
}
static HWND TestGetDlgItem(HWND hwnd, int) { return hwnd; }
static LRESULT TestSendMessageTimeout(HWND hwnd, UINT, WPARAM capacity, LPARAM buffer, UINT, UINT, PDWORD_PTR result);
static BOOL TestEnumWindows(WNDENUMPROC callback, LPARAM context)
{
    if (!callback(firstWindow, context)) return FALSE;
    return callback(secondWindow, context);
}
#undef GetClassName
#undef GetDlgItem
#undef SendMessageTimeout
#undef EnumWindows
#define GetClassName TestGetClassName
#define GetDlgItem TestGetDlgItem
#define SendMessageTimeout TestSendMessageTimeout
#define EnumWindows TestEnumWindows

#include "InstanceLookup.inc"
#if INSTANCE_LOOKUP_TEXT
static InstanceLookupResult FindOtherInstance(HWND* window, HPATHL path) { return FindOtherInstance(window, Path_Get(path)); }
#endif

static LRESULT TestSendMessageTimeout(HWND hwnd, UINT, WPARAM capacity, LPARAM buffer, UINT, UINT, PDWORD_PTR result)
{
    if (triggerNested) {
        triggerNested = false;
#if SCOPED_INSTANCE_LOOKUP
        nestedFound = FindOtherInstance(&nestedWindow, nestedPath) == InstanceLookupResult::Found;
#else
        nestedFound = FindOtherInstance(&nestedWindow, nestedPath);
#endif
    }
    if (hwnd == firstWindow && failFirstWindow) return 0;
    LPCWSTR const path = hwnd == firstWindow ? firstWindowPath : secondWindowPath;
    StringCchCopyW(reinterpret_cast<LPWSTR>(buffer), capacity, path);
    *result = wcslen(reinterpret_cast<LPCWSTR>(buffer));
    return 1;
}

#if SCOPED_INSTANCE_LOOKUP
static int registeredSnapshots, openedDrops, launchedDrops, focusedWindows;
#if DROP_LOOKUP_TEXT
struct DropEntry { std::wstring eff; std::wstring orig; bool snapshot = false; };
static bool _RegisterDropForDispatch(LPCWSTR, bool) { ++registeredSnapshots; return true; }
static LRESULT _OnDropOneFile(HWND, LPCWSTR, WININFO*) { ++openedDrops; return 0; }
#else
struct DropEntry { HPATHL eff; HPATHL orig; };
static bool _RegisterDropForDispatch(HPATHL, bool) { ++registeredSnapshots; return true; }
static LRESULT _OnDropOneFile(HWND, HPATHL, WININFO*) { ++openedDrops; return 0; }
#endif
static BOOL TestSetForegroundWindow(HWND) { ++focusedWindows; return TRUE; }
static LONG InfoBoxLng(UINT, LPCWSTR, UINT, ...) { return 0; }
static WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) { return {}; }
static bool DialogNewWindow(HWND, bool, LPCWSTR, WININFO*) { ++launchedDrops; return true; }
#undef SetForegroundWindow
#define SetForegroundWindow TestSetForegroundWindow
#ifndef IDS_MUI_DROP_CAP_EXCEEDED
#define IDS_MUI_DROP_CAP_EXCEEDED 1
#endif
#include "InstanceCallers.inc"
#endif

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.WorkingDirectory = L"C:\\lookup";
#if !SCOPED_INSTANCE_LOOKUP
    s_pthCheckFilePath = Path_Allocate(NULL);
#endif
    nestedPath = Path_Allocate(L"C:\\lookup\\inner.txt");
    HPATHL outerPath = Path_Allocate(L"C:\\lookup\\outer.txt");
    HPATHL missingPath = Path_Allocate(L"C:\\lookup\\missing.txt");
    HPATHL emptyPath = Path_Allocate(L"");
    CHECK(!Paths.WorkingDirectory.empty() && nestedPath && outerPath && missingPath && emptyPath);
    HWND found = nullptr;
#if SCOPED_INSTANCE_LOOKUP
    CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Found && found == secondWindow);
    CHECK(FindOtherInstance(&found, missingPath) == InstanceLookupResult::NotFound && !found);
    CHECK(FindOtherInstance(&found, emptyPath) == InstanceLookupResult::NotFound && !found);
    HPATHL upperPath = Path_Allocate(L"C:\\LOOKUP\\OUTER.TXT");
    CHECK(FindOtherInstance(&found, upperPath) == InstanceLookupResult::Found && found == secondWindow);
    Path_Release(upperPath);
    HPATHL dottedPath = Path_Allocate(L"C:\\lookup\\folder\\..\\outer.txt");
    CHECK(Path_StrgComparePathText(Path_Get(dottedPath), Path_Get(outerPath), Paths.WorkingDirectory.c_str(), true) == 0);
    CHECK(FindOtherInstance(&found, dottedPath) == InstanceLookupResult::Found && found == secondWindow);
    Path_Release(dottedPath);
    failFirstWindow = true;
    CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Found && found == secondWindow);
    failFirstWindow = false;
    triggerNested = true;
    CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Found);
    CHECK(nestedFound && nestedWindow == firstWindow && found == secondWindow);

    std::wstring boundary = L"C:\\lookup\\";
    boundary.resize(INTERNET_MAX_URL_LENGTH - 1, L'x');
    std::wstring longer = boundary + L"x";
    HPATHL boundaryPath = Path_Allocate(boundary.c_str());
    HPATHL longerPath = Path_Allocate(longer.c_str());
    secondWindowPath = boundary.c_str();
    CHECK(FindOtherInstance(&found, boundaryPath) == InstanceLookupResult::Found && found == secondWindow);
    secondWindowPath = longer.c_str();
#if STANDARD_INSTANCE_TEXT
    CHECK(FindOtherInstance(&found, boundaryPath) == InstanceLookupResult::NotFound && !found);
    CHECK(FindOtherInstance(&found, longerPath) == InstanceLookupResult::Found && found == secondWindow);
    std::wstring maxPath = L"C:\\lookup\\";
    maxPath.resize(PATHLONG_MAX_CCH - 1, L'x');
    std::wstring tooLong = maxPath + L"x";
    HPATHL maxHandle = Path_Allocate(maxPath.c_str());
    secondWindowPath = maxPath.c_str();
    CHECK(FindOtherInstance(&found, maxHandle) == InstanceLookupResult::Found && found == secondWindow);
    secondWindowPath = tooLong.c_str();
    int const beforeOversized = errors;
    CHECK(FindOtherInstance(&found, maxHandle) == InstanceLookupResult::Failed && !found);
    CHECK(errors == beforeOversized + 1 && lastError == ERROR_INSUFFICIENT_BUFFER);
    firstWindowPath = tooLong.c_str();
    secondWindowPath = L"C:\\lookup\\outer.txt";
    CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Failed && !found);
    CHECK(errors == beforeOversized + 2 && lastError == ERROR_INSUFFICIENT_BUFFER);
    firstWindowPath = L"C:\\lookup\\inner.txt";
    Path_Release(maxHandle);
#else
    CHECK(FindOtherInstance(&found, boundaryPath) == InstanceLookupResult::Found && found == secondWindow);
    CHECK(FindOtherInstance(&found, longerPath) == InstanceLookupResult::NotFound && !found);
#endif
    secondWindowPath = L"C:\\lookup\\outer.txt";
    Path_Release(boundaryPath);
    Path_Release(longerPath);

#if INSTANCE_LOOKUP_TEXT
    // Normalization is best-effort, so an injected failure either fails the lookup or still finds the window.
    int failed = 0;
    bool reachedEnd = false;
    for (int failure = 1; failure <= 64 && !reachedEnd; ++failure) {
        failNewAt = failure;
        int const previousErrors = errors;
        found = firstWindow;
        InstanceLookupResult const result = FindOtherInstance(&found, outerPath);
        reachedEnd = failNewAt;
        failNewAt = 0;
        if (result == InstanceLookupResult::Failed) {
            CHECK(!found && errors == previousErrors + 1 && lastError == ERROR_OUTOFMEMORY);
            ++failed;
        }
        else {
            CHECK(result == InstanceLookupResult::Found && found == secondWindow && errors == previousErrors);
        }
    }
    CHECK(reachedEnd && failed > 0);
#else
    for (int failure = 1; failure <= (STANDARD_INSTANCE_TEXT ? 4 : 6); ++failure) {
        failHeapAt = failure;
        int const previousErrors = errors;
        found = firstWindow;
        CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Failed);
        CHECK(!failHeapAt && !found && errors == previousErrors + 1 && lastError == ERROR_OUTOFMEMORY);
    }
#if STANDARD_INSTANCE_TEXT
    for (int failure = 1; failure <= 2; ++failure) {
        failNewAt = failure;
        int const previousErrors = errors;
        found = firstWindow;
        CHECK(FindOtherInstance(&found, outerPath) == InstanceLookupResult::Failed);
        CHECK(!failNewAt && !found && errors == previousErrors + 1 && lastError == ERROR_OUTOFMEMORY);
    }
#endif
    CHECK(FindOtherInstance(&found, nullptr) == InstanceLookupResult::Failed && lastError == ERROR_INVALID_PARAMETER);
#endif

    HPATHL loadPath = Path_Copy(outerPath);
    [[maybe_unused]] int const previousFrees = heapFrees;
    failNormalize = true;
    CHECK(!TestLoadLookup(loadPath));
#if OPEN_LOOKUP_TEXT
    CHECK(!failNormalize);
    Path_Release(loadPath);
#else
    CHECK(!failNormalize && heapFrees >= previousFrees + 2);
#endif
    failNormalize = true;
    CHECK(TestStartupLookup(outerPath) && !failNormalize);
    Flags.bSingleFileInstance = true;
#if DROP_LOOKUP_TEXT
    DropEntry entry{ Path_Get(outerPath), Path_Get(outerPath) };
#define DROP_ENTRY entry
#else
    DropEntry entry{ outerPath, outerPath };
#define DROP_ENTRY &entry
#endif
    failNormalize = true;
    TestDropLookup(DROP_ENTRY, false);
    CHECK(!failNormalize && registeredSnapshots == 1 && openedDrops == 0 && launchedDrops == 0 && focusedWindows == 0);
    TestDropLookup(DROP_ENTRY, false);
    CHECK(focusedWindows == 1 && registeredSnapshots == 2 && openedDrops == 0 && launchedDrops == 0);
#if DROP_LOOKUP_TEXT
    entry.orig = Path_Get(missingPath);
#else
    entry.orig = missingPath;
#endif
    TestDropLookup(DROP_ENTRY, false);
    CHECK(openedDrops == 1 && registeredSnapshots == 3 && launchedDrops == 0);
    TestDropLookup(DROP_ENTRY, true);
    CHECK(launchedDrops == 1);
#else
    CHECK(FindOtherInstance(&found, outerPath) && found == secondWindow);
    CHECK(!FindOtherInstance(&found, missingPath) && !found);
    failFirstWindow = true;
    CHECK(FindOtherInstance(&found, outerPath) && found == secondWindow);
    failFirstWindow = false;
    triggerNested = true;
    CHECK(FindOtherInstance(&found, outerPath));
    CHECK(nestedFound && nestedWindow == firstWindow);
    CHECK(found == firstWindow); // Characterize the legacy global being overwritten.
#endif
    Path_Release(emptyPath);
    Path_Release(missingPath);
    Path_Release(outerPath);
    Path_Release(nestedPath);
#if !SCOPED_INSTANCE_LOOKUP
    Path_Release(s_pthCheckFilePath);
#endif
    std::printf("Instance lookup checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
