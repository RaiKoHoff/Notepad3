#define CINTERFACE
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <cstdlib>
#include <new>
#include <stdexcept>

extern "C" {
#include "PathLib.h"

static int envMode;
static int failNewAt;
static bool failLength;
static size_t failNewMinimum;
static int failHeapAt;
static bool failRealloc;
static int diagnostics;
static int searchMode;
static int finalMode;
static int searchCalls;
static int finalCalls;
static int longPathMode;
static int longPathCalls;
static int expandMode;
static int expandReads;
static int persistenceMode;
static int cacheMode;
static int moduleCalls;
static int currentCalls;
static LPCWSTR observedPath;
static LPCWSTR expectedPath;
static int observedPathCalls;
static int observedPathChanges;
static int shellMode;
static int shellSaves;
static int shellLoads;
static int shellLinkReleases;
static int shellPersistReleases;
static WCHAR shellSavePath[PATHLONG_MAX_CCH];
static WCHAR shellTarget[PATHLONG_MAX_CCH];
static WCHAR shellResult[PATHLONG_MAX_CCH];
static int shellPathCapacity;
static int attributeMode;
static int basicAttributeMode;
static WCHAR attributePath[PATHLONG_MAX_CCH + 16];
static IShellLinkWVtbl shellLinkVtbl{};
static IPersistFileVtbl shellPersistVtbl{};
static IShellLinkW shellLink{ &shellLinkVtbl };
static IPersistFile shellPersist{ &shellPersistVtbl };
static int browseMode;
static int browseShowCount;
static int browseDialogReleases;
static int browseItemReleases;
static WCHAR browseInitial[PATHLONG_MAX_CCH];
static WCHAR browseResult[PATHLONG_MAX_CCH];
static IFileOpenDialogVtbl browseVtbl{};
static IShellItemVtbl browseItemVtbl{};
static IFileOpenDialog browseDialog{ &browseVtbl };
static IShellItem browseItem{ &browseItemVtbl };

static ULONG STDMETHODCALLTYPE BrowseRelease(IFileOpenDialog*) { ++browseDialogReleases; return 0; }
static ULONG STDMETHODCALLTYPE BrowseItemRelease(IShellItem*) { ++browseItemReleases; return 0; }
static HRESULT STDMETHODCALLTYPE BrowseGetOptions(IFileOpenDialog*, FILEOPENDIALOGOPTIONS* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetOptions(IFileOpenDialog*, FILEOPENDIALOGOPTIONS) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetTitle(IFileOpenDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseSetFolder(IFileOpenDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE BrowseShow(IFileOpenDialog*, HWND) {
    ++browseShowCount;
    return browseMode == 2 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE BrowseGetResult(IFileOpenDialog*, IShellItem** item) {
    if (browseMode == 3) { return E_OUTOFMEMORY; }
    if (browseMode == 6) { *item = nullptr; return S_OK; }
    *item = &browseItem;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE BrowseGetDisplayName(IShellItem*, SIGDN, LPWSTR* output) {
    if (browseMode == 4) { *output = nullptr; return E_FAIL; }
    if (browseMode == 8) { *output = nullptr; return S_OK; }
    size_t const bytes = (wcslen(browseResult) + 1) * sizeof(WCHAR);
    *output = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, browseResult, bytes);
    if (browseMode == 5) { failNewAt = 1; failNewMinimum = 0; }
    return S_OK;
}
void TestSetBrowseMode(int mode) {
    browseMode = mode;
    browseShowCount = browseDialogReleases = browseItemReleases = 0;
    browseInitial[0] = L'\0';
    StringCchCopyW(browseResult, ARRAYSIZE(browseResult), L"D:\\selected\\directory-long-enough-to-allocate");
    browseVtbl.Release = BrowseRelease;
    browseVtbl.GetOptions = BrowseGetOptions;
    browseVtbl.SetOptions = BrowseSetOptions;
    browseVtbl.SetTitle = BrowseSetTitle;
    browseVtbl.SetFolder = BrowseSetFolder;
    browseVtbl.Show = BrowseShow;
    browseVtbl.GetResult = BrowseGetResult;
    browseItemVtbl.Release = BrowseItemRelease;
    browseItemVtbl.GetDisplayName = BrowseGetDisplayName;
}
int TestBrowseShows() { return browseShowCount; }
int TestBrowseDialogReleases() { return browseDialogReleases; }
int TestBrowseItemReleases() { return browseItemReleases; }
LPCWSTR TestBrowseInitial() { return browseInitial; }
HRESULT WINAPI TestPathCreateItem(LPCWSTR name, IBindCtx* bind, REFIID iid, void** result) {
    if (!browseMode) { return SHCreateItemFromParsingName(name, bind, iid, result); }
    StringCchCopyW(browseInitial, ARRAYSIZE(browseInitial), name);
    *result = &browseItem;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE ShellQuery(IShellLinkW*, REFIID, void** out) {
    *out = &shellPersist;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE ShellLinkRelease(IShellLinkW*) { ++shellLinkReleases; return 0; }
static ULONG STDMETHODCALLTYPE ShellPersistRelease(IPersistFile*) { ++shellPersistReleases; return 0; }
static HRESULT STDMETHODCALLTYPE ShellLoad(IPersistFile*, LPCOLESTR, DWORD) {
    ++shellLoads;
    return shellMode == 2 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE ShellGetPath(IShellLinkW*, LPWSTR out, int size, WIN32_FIND_DATAW*, DWORD) {
    shellPathCapacity = size;
    if (shellMode == 3 || (shellMode == 10 && shellLoads > 1)) { return E_FAIL; }
    if (shellMode == 7) { wmemset(out, L'x', static_cast<size_t>(size)); return S_OK; }
    return StringCchCopyW(out, static_cast<size_t>(size), shellMode == 4 ? L"" : shellResult);
}
static HRESULT STDMETHODCALLTYPE ShellSetPath(IShellLinkW*, LPCWSTR path) {
    if (path) { StringCchCopyW(shellTarget, ARRAYSIZE(shellTarget), path); }
    return shellMode == 5 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE ShellSave(IPersistFile*, LPCOLESTR path, BOOL) {
    ++shellSaves;
    if (path) { StringCchCopyW(shellSavePath, ARRAYSIZE(shellSavePath), path); }
    return shellMode == 6 ? E_FAIL : S_OK;
}
void TestSetShellMode(int mode) {
    shellMode = mode;
    shellSaves = shellLoads = shellLinkReleases = shellPersistReleases = 0;
    shellPathCapacity = 0;
    shellSavePath[0] = shellTarget[0] = L'\0';
    StringCchCopyW(shellResult, ARRAYSIZE(shellResult), L"C:\\target\\file.txt");
    shellLinkVtbl.QueryInterface = ShellQuery;
    shellLinkVtbl.Release = ShellLinkRelease;
    shellLinkVtbl.GetPath = ShellGetPath;
    shellLinkVtbl.SetPath = ShellSetPath;
    shellPersistVtbl.Release = ShellPersistRelease;
    shellPersistVtbl.Load = ShellLoad;
    shellPersistVtbl.Save = ShellSave;
}
int TestShellSaves() { return shellSaves; }
int TestShellLoads() { return shellLoads; }
int TestShellLinkReleases() { return shellLinkReleases; }
int TestShellPersistReleases() { return shellPersistReleases; }
int TestShellPathCapacity() { return shellPathCapacity; }
void TestShellSetResult(LPCWSTR path) { StringCchCopyW(shellResult, ARRAYSIZE(shellResult), path); }
LPCWSTR TestShellSavePath() { return shellSavePath; }
LPCWSTR TestShellTarget() { return shellTarget; }
HRESULT WINAPI TestPathCoCreateInstance(REFCLSID clsid, LPUNKNOWN outer, DWORD context, REFIID iid, LPVOID* out) {
    if (browseMode && IsEqualGUID(clsid, CLSID_FileOpenDialog)) {
        *out = browseMode == 7 ? nullptr : &browseDialog;
        return S_OK;
    }
    if (!shellMode) { return CoCreateInstance(clsid, outer, context, iid, out); }
    *out = &shellLink;
    return S_OK;
}
DWORD WINAPI TestPathGetFileAttributesW(LPCWSTR path) {
    if (basicAttributeMode) {
        attributePath[0] = L'\0';
        if (path) { StringCchCopyW(attributePath, ARRAYSIZE(attributePath), path); }
        return path && basicAttributeMode == 1 ? FILE_ATTRIBUTE_HIDDEN : INVALID_FILE_ATTRIBUTES;
    }
    if (shellMode == 8) { return FILE_ATTRIBUTE_DIRECTORY; }
    if (shellMode == 9) { return FILE_ATTRIBUTE_NORMAL; }
    if (shellMode) { SetLastError(ERROR_FILE_NOT_FOUND); return INVALID_FILE_ATTRIBUTES; }
    return GetFileAttributesW(path);
}
BOOL WINAPI TestPathGetFileAttributesExW(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID data) {
    if (!attributeMode) { return GetFileAttributesExW(path, level, data); }
    attributePath[0] = L'\0';
    if (path) { StringCchCopyW(attributePath, ARRAYSIZE(attributePath), path); }
    if (!path || attributeMode == 2) { return FALSE; }
    static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(data)->nFileSizeLow = 17;
    return TRUE;
}
void TestSetAttributeMode(int mode) { attributeMode = mode; }
LPCWSTR TestAttributePath() { return attributePath; }
void TestSetBasicAttributeMode(int mode) { basicAttributeMode = mode; }
bool TestRawUNC(LPCWSTR path) { return Path_IsValidUNCPath(path); }
#if defined(HAS_MRU_PATHS) && HAS_MRU_PATHS
LPCWSTR TestRawFileName(LPCWSTR path) { return Path_FindFileNamePath(path); }
DWORD TestRawBasicAttributes(LPCWSTR path) { return Path_GetFileAttributesPath(path); }
#endif
#if defined(HAS_EXTENSION_TEXT) && HAS_EXTENSION_TEXT
LPCWSTR TestRawExtension(LPCWSTR path) { return Path_FindExtensionPath(path); }
int TestCompareRawText(HPATHL first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    return Path_StrgComparePathText(first, second, base, normalize);
}
#endif
#if defined(HAS_RAW_ATTRIBUTES) && HAS_RAW_ATTRIBUTES
bool TestRawAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    return Path_GetFileAttributesExPath(path, GetFileExInfoStandard, data);
}
#endif

void TestSetEnvMode(int mode) { envMode = mode; }
void TestSetSearchMode(int mode) { searchMode = mode; searchCalls = 0; }
void TestSetFinalMode(int mode) { finalMode = mode; finalCalls = 0; }
int TestSearchCalls() { return searchCalls; }
int TestFinalCalls() { return finalCalls; }
void TestSetLongPathMode(int mode) { longPathMode = mode; longPathCalls = 0; }
int TestLongPathCalls() { return longPathCalls; }
void TestSetExpandMode(int mode) { expandMode = mode; expandReads = 0; }
int TestExpandReads() { return expandReads; }
void TestSetPersistenceMode(int mode) { persistenceMode = mode; }
void TestSetCacheMode(int mode) { cacheMode = mode; moduleCalls = currentCalls = 0; }
int TestModuleCalls() { return moduleCalls; }
int TestCurrentCalls() { return currentCalls; }
void TestObservePath(LPCWSTR path, LPCWSTR expected) {
    observedPath = path; expectedPath = expected; observedPathCalls = observedPathChanges = 0;
}
int TestObservedPathCalls() { return observedPathCalls; }
int TestObservedPathChanges() { return observedPathChanges; }
static void ObservePath() {
    if (observedPath) {
        ++observedPathCalls;
        if (wcscmp(observedPath, expectedPath) != 0) { ++observedPathChanges; }
    }
}
BOOL WINAPI TestPathIsRelativeW(LPCWSTR path) { ObservePath(); return PathIsRelativeW(path); }
void TestFailNew(int at) { failNewAt = at; failNewMinimum = 0; }
void TestFailLargeNew() { failNewAt = 1; failNewMinimum = PATHLONG_MAX_CCH * sizeof(wchar_t); }
bool TestNewFailed() { return !failNewAt; }
void TestFailLength() { failLength = true; failNewMinimum = 0; }
void TestFailLargeLength() { failLength = true; failNewMinimum = PATHLONG_MAX_CCH * sizeof(wchar_t); }
bool TestLengthFailed() { return !failLength; }
int TestDiagnosticCount() { return diagnostics; }
void TestFailRealloc() { failRealloc = true; }
bool TestReallocFailed() { return !failRealloc; }
void TestFailHeap(int at) { failHeapAt = at; }
bool TestHeapFailed() { return !failHeapAt; }
#if HAS_MODULE_TEXT
bool TestModulePathText(HPATHL path) {
    std::wstring output = L"retained";
    TestSetCacheMode(3);
    if (Path_GetModuleFilePathText(output) || output != L"retained" || TestModuleCalls() != 1) { return false; }
    TestSetCacheMode(1);
    TestFailHeap(1);
    if (Path_GetModuleFilePathText(output) || !TestHeapFailed() || output != L"retained") { return false; }
    if (!Path_GetModuleFilePathText(output) || output != L"D:\\first\\Notepad3.exe" || TestModuleCalls() != 2) { return false; }
    Path_GetModuleFilePath(path);
    if (wcscmp(Path_Get(path), output.c_str()) != 0 || TestModuleCalls() != 2) { return false; }
    std::wstring snapshot(output);
    TestSetCacheMode(2);
    TestFailNew(1);
    bool threw = false;
    try { Path_GetModuleFilePathText(output); }
    catch (const std::bad_alloc&) { threw = true; }
    if (!threw || !TestNewFailed() || output != snapshot || TestModuleCalls() != 0) { return false; }
    TestFailLength();
    threw = false;
    try { Path_GetModuleFilePathText(output); }
    catch (const std::length_error&) { threw = true; }
    if (!threw || !TestLengthFailed() || output != snapshot || TestModuleCalls() != 0) { return false; }
    Path_GetModuleFilePath(NULL);
    if (!Path_GetModuleFilePathText(output) || output != L"E:\\second\\Notepad3.exe" ||
        snapshot != L"D:\\first\\Notepad3.exe" || TestModuleCalls() != 1) { return false; }
    Path_GetModuleFilePath(path);
    if (wcscmp(Path_Get(path), output.c_str()) != 0 || TestModuleCalls() != 1) { return false; }
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(0);
    return true;
}
#endif
#if HAS_APP_DIRECTORY_TEXT
bool TestAppDirectoryText(HPATHL path) {
    std::wstring output = L"retained";
    TestSetCacheMode(3);
    if (Path_GetAppDirectoryText(output) || output != L"retained" || TestModuleCalls() != 1) { return false; }
    TestSetCacheMode(1);
    Path_GetModuleFilePath(path);
    TestFailNew(1);
    if (Path_GetAppDirectoryText(output) || !TestNewFailed() || output != L"retained" || TestModuleCalls() != 1) { return false; }
    if (!Path_GetAppDirectoryText(output) || output != L"D:\\first" || TestModuleCalls() != 1) { return false; }
    Path_GetAppDirectory(path);
    if (wcscmp(Path_Get(path), output.c_str()) != 0 || TestModuleCalls() != 1) { return false; }
    std::wstring snapshot(output);
    TestSetCacheMode(2);
    TestFailNew(1);
    bool threw = false;
    try { Path_GetAppDirectoryText(output); }
    catch (const std::bad_alloc&) { threw = true; }
    if (!threw || !TestNewFailed() || output != snapshot || TestModuleCalls() != 0) { return false; }
    TestFailLength();
    threw = false;
    try { Path_GetAppDirectoryText(output); }
    catch (const std::length_error&) { threw = true; }
    if (!threw || !TestLengthFailed() || output != snapshot || TestModuleCalls() != 0) { return false; }
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    if (!Path_GetAppDirectoryText(output) || output != L"E:\\second" ||
        snapshot != L"D:\\first" || TestModuleCalls() != 1) { return false; }
    Path_GetAppDirectory(path);
    if (wcscmp(Path_Get(path), output.c_str()) != 0 || TestModuleCalls() != 1) { return false; }
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(0);
    return true;
}
#endif
#if HAS_CURRENT_DIRECTORY_TEXT
bool TestCurrentDirectoryText(HPATHL path) {
    std::wstring output = L"retained";
    TestSetCacheMode(3);
    if (Path_GetCurrentDirectoryText(output) || GetLastError() != ERROR_ACCESS_DENIED ||
        output != L"retained" || TestCurrentCalls() != 1) { return false; }
    TestSetCacheMode(4);
    if (Path_GetCurrentDirectoryText(output) || GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
        output != L"retained" || TestCurrentCalls() != 1) { return false; }
    TestSetCacheMode(1);
    TestFailNew(1);
    if (Path_GetCurrentDirectoryText(output) || GetLastError() != ERROR_NOT_ENOUGH_MEMORY ||
        !TestNewFailed() || output != L"retained") { return false; }
    TestFailLength();
    if (Path_GetCurrentDirectoryText(output) || GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
        !TestLengthFailed() || output != L"retained") { return false; }
    if (!Path_GetCurrentDirectoryText(output) || output != L"D:\\first\\working" || TestCurrentCalls() != 1) { return false; }
    if (!Path_GetCurrentDirectory(path) || wcscmp(Path_Get(path), output.c_str()) != 0 || TestCurrentCalls() != 1) { return false; }
    std::wstring snapshot(output);
    TestSetCacheMode(2);
    TestFailNew(1);
    bool threw = false;
    try { Path_GetCurrentDirectoryText(output); }
    catch (const std::bad_alloc&) { threw = true; }
    if (!threw || !TestNewFailed() || output != snapshot || TestCurrentCalls() != 0) { return false; }
    TestFailLength();
    threw = false;
    try { Path_GetCurrentDirectoryText(output); }
    catch (const std::length_error&) { threw = true; }
    if (!threw || !TestLengthFailed() || output != snapshot || TestCurrentCalls() != 0) { return false; }
    if (!Path_GetCurrentDirectory(NULL) || !Path_GetCurrentDirectory(path) ||
        wcscmp(Path_Get(path), L"E:\\second\\working") != 0 || TestCurrentCalls() != 1) { return false; }
    if (!Path_GetCurrentDirectoryText(output) || output != L"E:\\second\\working" ||
        snapshot != L"D:\\first\\working" || TestCurrentCalls() != 1) { return false; }
    if (!Path_GetCurrentDirectory(NULL)) { return false; }
    TestSetCacheMode(0);
    return true;
}
#endif
#if HAS_RELATIVE_PATH_TEXT
bool TestRelativePathText() {
    if (!Path_IsRelativePath(nullptr)) { return false; }
    struct Case { LPCWSTR input; bool relative; bool rootRelative; };
    for (Case const& c : std::initializer_list<Case>{
            { L"", true, false }, { L"file.exe", true, false }, { L"..\\file.exe", true, false },
            { L"C:file.exe", false, false }, { L"C:\\file.exe", false, false }, { L"\\rooted", false, true },
            { L"\\\\server\\share", false, false }, { L"\\\\server\\share\\file", false, false },
            { L"\\\\?\\C:\\file", false, false }, { L"\\\\?\\UNC\\server\\share\\file", false, false },
            { L"\\\\.\\UNC\\server\\share\\file", false, false }, { L"\\\\.\\device\\file", false, true },
            { L":\\file", true, false }, { L"0:\\file", true, false }, { L"@:\\file", true, false },
            { L"\"C:\\one.txt\" \"C:\\two.txt\"", true, false } }) {
        if (Path_IsRelativePath(c.input) != c.relative) { return false; }
#if HAS_ROOT_RELATIVE_PATH_TEXT
        if (Path_IsRootRelativePath(c.input) != c.rootRelative) { return false; }
#endif
    }
    struct LongCase { LPCWSTR prefix; bool relative; };
    for (LongCase const& c : std::initializer_list<LongCase>{
            { L"relative\\", true }, { L"C:\\", false }, { L"\\\\server\\share\\", false },
            { L"\\\\?\\C:\\", false }, { L"\\\\?\\UNC\\server\\share\\", false } }) {
        std::wstring const input = std::wstring(c.prefix) + std::wstring(MAX_PATH_EXPLICIT + 5, L'x');
        if (Path_IsRelativePath(input.c_str()) != c.relative) { return false; }
#if HAS_ROOT_RELATIVE_PATH_TEXT
        if (Path_IsRootRelativePath(input.c_str())) { return false; }
#endif
    }
    return true;
}
#endif
#if HAS_DROP_PATH_TEXT
int TestComparePathTexts(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    return Path_StrgComparePathText(first, second, base, normalize);
}
bool TestDeletePath(LPCWSTR path) { return Path_DeleteFilePath(path); }
#endif
#if HAS_APPEND_TEXT
bool TestAppendText() {
    struct { LPCWSTR base; LPCWSTR more; LPCWSTR result; } const cases[] = {
        { L"C:\\base", L"child\\..\\file", L"C:\\base\\file" },
        { L"C:\\base\\", L"child", L"C:\\base\\child" },
        { L"C:\\base", L"\\child", L"C:\\base\\child" },
        { L"", L"child", L"child" },
        { L"C:\\base\\..", L"", L"C:\\base\\.." },
        { L"C:\\base", nullptr, L"C:\\base" },
        { L"\\\\server\\share\\folder", L"..\\file", L"\\\\server\\share\\file" }
    };
    for (const auto& c : cases) {
        std::wstring text(c.base);
        if (!Path_AppendText(text, c.more) || text != c.result) { return false; }
    }
    std::wstring const source = L"C:\\long-fixture-directory\\long-fixture-name";
    for (int heapFault = 0; heapFault < 2; ++heapFault) {
        bool reachedEnd = false;
        for (int failure = 1; failure <= 32 && !reachedEnd; ++failure) {
            std::wstring text = source;
            if (heapFault) { TestFailHeap(failure); }
            else { TestFailNew(failure); }
            bool complete = false;
            try { complete = Path_AppendText(text, L"child"); }
            catch (const std::bad_alloc&) {}
            bool const consumed = heapFault ? TestHeapFailed() : TestNewFailed();
            if (heapFault) { TestFailHeap(0); }
            else { TestFailNew(0); }
            if (consumed ? (complete || text != source) : (!complete || text != source + L"\\child")) { return false; }
            reachedEnd = !consumed;
        }
        if (!reachedEnd) { return false; }
    }
    return true;
}
#endif
#if HAS_TRANSFORM_TEXT
static bool _ApplyTransform(int kind, HPATHL handle, std::wstring& text, bool* handleOk) {
    switch (kind) {
    case 0:
        *handleOk = Path_CanonicalizeExText(handle, L"C:\\base");
        return Path_CanonicalizeText(text, L"C:\\base");
    case 1:
        Path_NormalizeExText(handle, L"C:\\base", true, false);
        *handleOk = true;
        return Path_NormalizeText(text, L"C:\\base", true, false);
    case 2:
        *handleOk = Path_AbsoluteFromAppChecked(handle, true);
        return Path_AbsoluteFromAppText(text, true);
    default:
        *handleOk = Path_RelativeToAppChecked(handle, true, true, true);
        return Path_RelativeToAppText(text, true, true, true);
    }
}
bool TestTransformText() {
    for (LPCWSTR input : { L"", L"file.txt", L"..\\dir\\file.txt", L"C:\\a\\..\\b\\file.txt",
            L"%SystemRoot%\\x.txt", L"\\\\server\\share\\x\\..\\y" }) {
        for (int kind = 0; kind < 4; ++kind) {
            HPATHL const handle = Path_Allocate(input);
            std::wstring text(input);
            bool handleOk = false;
            bool const textOk = handle && _ApplyTransform(kind, handle, text, &handleOk);
            bool const same = handle && textOk == handleOk &&
                (!textOk || text == (Path_Get(handle) ? Path_Get(handle) : L""));
            Path_Release(handle);
            if (!same) { return false; }
        }
    }
    std::wstring const source = L"C:\\long-fixture-directory\\..\\long-fixture-name.txt";
    for (int kind = 0; kind < 4; ++kind) {
        bool reachedEnd = false;
        for (int failure = 1; failure <= 64 && !reachedEnd; ++failure) {
            std::wstring text = source;
            TestFailHeap(failure);
            bool const complete = kind == 0 ? Path_CanonicalizeText(text, L"C:\\base")
                : kind == 1 ? Path_NormalizeText(text, L"C:\\base", true, false)
                : kind == 2 ? Path_AbsoluteFromAppText(text, true)
                : Path_RelativeToAppText(text, true, true, true);
            bool const consumed = TestHeapFailed();
            TestFailHeap(0);
            if (!complete && text != source) { return false; }
            reachedEnd = !consumed;
        }
        if (!reachedEnd) { return false; }
    }
    // The app-relative transforms fill the module caches; later cases expect them empty.
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    return true;
}
#endif
#if HAS_INI_PATH_TEXT
bool TestIniPathText() {
    for (LPCWSTR input : { L"", L"name", L"C:\\folder.name\\file.txt", L"C:\\folder\\.hidden", L"%SystemRoot%\\x.ini" }) {
        for (LPCWSTR extension : { (LPCWSTR)nullptr, L"", L"ini", L".log", L"." }) {
            HPATHL const handle = Path_Allocate(input);
            std::wstring text(input);
            bool const handleOk = handle && Path_RenameExtension(handle, extension);
            Path_RenameExtensionText(text, extension);
            bool const same = handleOk && text == (Path_Get(handle) ? Path_Get(handle) : L"");
            Path_Release(handle);
            if (!same) { return false; }
        }
        HPATHL const handle = Path_Allocate(input);
        std::wstring text(input);
        bool const handleOk = handle && Path_ExpandEnvStringsChecked(handle);
        bool const same = handle && Path_ExpandEnvStringsText(text) == handleOk &&
            text == (Path_Get(handle) ? Path_Get(handle) : L"");
        Path_Release(handle);
        if (!same) { return false; }
    }
    std::wstring const source = L"%SystemRoot%\\long-fixture-name.txt";
    bool reachedEnd = false;
    for (int failure = 1; failure <= 64 && !reachedEnd; ++failure) {
        std::wstring text = source;
        TestFailHeap(failure);
        bool const complete = Path_ExpandEnvStringsText(text);
        bool const consumed = TestHeapFailed();
        TestFailHeap(0);
        if (!complete && text != source) { return false; }
        reachedEnd = !consumed;
    }
    return reachedEnd;
}
#endif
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

DWORD WINAPI TestPathGetModuleFileNameW(HMODULE module, LPWSTR output, DWORD size)
{
    ++moduleCalls;
    if (cacheMode == 3) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (cacheMode == 4) { SetLastError(ERROR_INSUFFICIENT_BUFFER); return size; }
    if (cacheMode == 1 || cacheMode == 2 || cacheMode == 5 || cacheMode == 6) {
        LPCWSTR const value = cacheMode == 1 ? L"D:\\first\\Notepad3.exe" :
            cacheMode == 2 ? L"E:\\second\\Notepad3.exe" :
            cacheMode == 5 ? L"D:\\Notepad3.exe" : L"\\\\server\\share\\Notepad3.exe";
        if (FAILED(StringCchCopyW(output, size, value))) { return size; }
        return static_cast<DWORD>(wcslen(value));
    }
    if (!persistenceMode) { return GetModuleFileNameW(module, output, size); }
    LPCWSTR const value = L"D:\\app\\Notepad3.exe";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestPathGetCurrentDirectoryW(DWORD size, LPWSTR output)
{
    ++currentCalls;
    if (cacheMode == 3) { SetLastError(ERROR_ACCESS_DENIED); return 0; }
    if (cacheMode == 4) { return size + 1; }
    if (cacheMode == 1 || cacheMode == 2) {
        LPCWSTR const value = cacheMode == 1 ? L"D:\\first\\working" : L"E:\\second\\working";
        if (FAILED(StringCchCopyW(output, size, value))) { return size + 1; }
        return static_cast<DWORD>(wcslen(value));
    }
    return GetCurrentDirectoryW(size, output);
}

HRESULT WINAPI TestPathGetKnownFolderPath(REFKNOWNFOLDERID folder, DWORD flags, HANDLE token, PWSTR* output)
{
    if (!persistenceMode) { return SHGetKnownFolderPath(folder, flags, token, output); }
    *output = nullptr;
    if (persistenceMode == 2) { return E_FAIL; }
    if (persistenceMode == 3) { return E_OUTOFMEMORY; }
    LPCWSTR value = nullptr;
    if (IsEqualGUID(folder, FOLDERID_Documents)) { value = L"D:\\users\\documents"; }
    else if (IsEqualGUID(folder, FOLDERID_Desktop)) { value = L"D:\\users\\desktop"; }
    else if (IsEqualGUID(folder, FOLDERID_Favorites)) { value = L"D:\\users\\favorites"; }
    else if (IsEqualGUID(folder, FOLDERID_ProgramFiles) || IsEqualGUID(folder, FOLDERID_ProgramFilesX86)) { value = L"C:\\Program Files"; }
    if (!value) { return E_FAIL; }
    size_t const bytes = (wcslen(value) + 1) * sizeof(wchar_t);
    *output = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, value, bytes);
    return S_OK;
}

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

DWORD WINAPI TestSearchPathW(LPCWSTR path, LPCWSTR file, LPCWSTR extension, DWORD size, LPWSTR output, LPWSTR* part)
{
    ++searchCalls;
    if (!searchMode) { return SearchPathW(path, file, extension, size, output, part); }
    if (searchMode == 2) { return size; }
    if (searchMode == 3) { return 0; }
    LPCWSTR const value = L"C:\\resolved\\needle.txt";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    if (searchMode >= 4 && searchMode <= 5) { failHeapAt = searchMode - 3; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestFinalPathW(HANDLE file, LPWSTR output, DWORD size, DWORD flags)
{
    ++finalCalls;
    if (!finalMode) { return GetFinalPathNameByHandleW(file, output, size, flags); }
    if (finalMode == 2) { return size; }
    if (finalMode == 3) { return 0; }
    LPCWSTR const value = finalMode == 6 ? L"\\\\?\\UNC\\server\\share\\file.txt"
        : finalMode == 7 ? L"\\\\.\\UNC\\server\\share\\file.txt" : L"\\\\?\\C:\\resolved\\final.txt";
    if (FAILED(StringCchCopyW(output, size, value))) { return size; }
    if (finalMode >= 4 && finalMode <= 5) { failHeapAt = finalMode - 3; }
    return static_cast<DWORD>(wcslen(value));
}

DWORD WINAPI TestLongPathW(LPCWSTR input, LPWSTR output, DWORD size)
{
    ++longPathCalls;
    if (!longPathMode) { return GetLongPathNameW(input, output, size); }
    if (!output && longPathMode == 2) { SetLastError(ERROR_FILE_NOT_FOUND); return 0; }
    LPCWSTR const value = longPathMode == 8 ? L"\\\\server\\share\\very-long-name.txt"
        : longPathMode == 9 ? L"a:" : L"c:\\fixture folder\\long-file-name.txt";
    DWORD const length = static_cast<DWORD>(wcslen(value));
    if (!output) { return length + 1; }
    if (longPathMode == 3) { output[0] = L'X'; return 0; }
    if (longPathMode == 4) { output[0] = L'X'; return size + 1; }
    if (FAILED(StringCchCopyW(output, size, value))) { return length + 1; }
    if (longPathMode == 7) { output[2] = L'\0'; }
    if (longPathMode >= 5 && longPathMode <= 6) { failHeapAt = longPathMode - 4; }
    return length;
}

DWORD WINAPI TestExpandEnvironmentStringsW(LPCWSTR input, LPWSTR output, DWORD size)
{
    if ((!output && expandMode == 1) || (output && expandMode == 2)) {
        SetLastError(ERROR_ACCESS_DENIED);
        if (output) { ++expandReads; }
        return 0;
    }
    if (output) {
        ++expandReads;
        if (expandMode == 4 || (expandMode == 3 && expandReads == 1)) { return size + 8; }
    }
    DWORD const result = ExpandEnvironmentStringsW(input, output, size);
    if (output && result && result <= size && expandMode >= 5 && expandMode <= 6) {
        failHeapAt = expandMode - 4;
    }
    return result;
}

bool TestKnownFolderCpp(HPATHL path)
{
    return Path_GetKnownFolder(FOLDERID_Profile, path);
}
#if HAS_KNOWN_FOLDER_FAILURE
// Runs under persistence mode 1 and restores it.
bool TestKnownFolderText()
{
    std::wstring folder = L"unchanged";
    bool failed = true;
    bool const found = Path_GetKnownFolderText(FOLDERID_Documents, folder, &failed) && !failed &&
        folder == L"D:\\users\\documents";
    folder = L"unchanged";
    TestSetPersistenceMode(2);
    bool const unavailable = !Path_GetKnownFolderText(FOLDERID_Documents, folder, &failed) && !failed &&
        folder == L"unchanged";
    TestSetPersistenceMode(3);
    bool const outOfMemory = !Path_GetKnownFolderText(FOLDERID_Documents, folder, &failed) && failed &&
        folder == L"unchanged";
    TestSetPersistenceMode(1);
    return found && unavailable && outOfMemory && Path_GetKnownFolderText(FOLDERID_Documents, folder);
}
#endif
bool TestExpandPathChecked(HPATHL path) { return Path_ExpandEnvStringsChecked(path); }
bool TestCanonicalizeText(HPATHL path, LPCWSTR base) { return Path_CanonicalizeExText(path, base); }
size_t TestNormalizeText(HPATHL path, LPCWSTR base, bool realPath, bool search) { return Path_NormalizeExText(path, base, realPath, search); }
int TestCompareText(HPATHL first, HPATHL second, LPCWSTR base, bool normalize) { return Path_StrgComparePathText(first, second, base, normalize); }
bool TestRelativeText(LPCWSTR path) { return Path_IsRelativePath(path); }
bool TestDirectoryText(LPCWSTR path, LPCWSTR expected) { return Path_DirectoryViewText(path) == expected; }
bool TestRootText(LPCWSTR path, LPCWSTR expected) { return Path_RootViewText(path) == expected; }
bool TestQuoteText(LPCWSTR input, bool force, LPCWSTR quoted, LPCWSTR unquoted) {
    std::wstring result;
    Path_AppendQuotedSpaces(result, input, force);
    return result == quoted && Path_UnQuoteSpacesView(result) == unquoted;
}
bool TestCreateFavLnkText(LPCWSTR name, LPCWSTR target, LPCWSTR directory) {
    return Path_CreateFavLnkPath(name, target, directory);
}
void TestDisplayNameText(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR replacement, bool stripPath) {
    Path_GetDisplayNamePath(display, capacity, path, replacement, stripPath);
}
HANDLE TestCreateFileText(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                          DWORD creation, DWORD attributes, HANDLE templateFile) {
    return Path_CreateFilePath(path, access, share, sa, creation, attributes, templateFile);
}
bool TestAbsolutePathChecked(HPATHL path, bool expand) { return Path_AbsoluteFromAppChecked(path, expand); }
bool TestRelativePathChecked(HPATHL path, bool isFile, bool unexpandEnv, bool unexpandDocs)
{
    return Path_RelativeToAppChecked(path, isFile, unexpandEnv, unexpandDocs);
}
int TestIsPrefixText(LPCWSTR prefix, LPCWSTR path)
{
    bool result = false;
    return Path_IsPrefixText(prefix ? prefix : L"", path ? path : L"", &result) ? result : -1;
}
bool TestIsPrefixFaults()
{
    std::wstring const path(L"C:\\long-prefix-directory\\one");
    bool reachedEnd = false;
    for (int failure = 1; failure <= 32 && !reachedEnd; ++failure) {
        bool result = false;
        int const before = diagnostics;
        TestFailNew(failure);
        bool const complete = Path_IsPrefixText(path.c_str(), path.c_str(), &result);
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (consumed ? complete || diagnostics != before + 1 : !complete || !result) { return false; }
        reachedEnd = !consumed;
    }
    return reachedEnd;
}
// Writes the result back unless the call failed; recv may alias from or to.
bool TestRelativePathTo(HPATHL recv, LPCWSTR from, DWORD fromAttributes, LPCWSTR to, DWORD toAttributes)
{
    std::wstring text(Path_Get(recv) ? Path_Get(recv) : L"");
    bool failed = false;
    bool const sameRoot = Path_RelativePathToText(text, from ? from : L"", fromAttributes, to ? to : L"", toAttributes, &failed);
    if (!failed) { Path_Reset(recv, text.c_str()); }
    return sameRoot;
}
// Each injected failure leaves the receiver unchanged and emits one diagnostic.
bool TestRelativePathToFaults()
{
    struct { LPCWSTR from; DWORD fromAttributes; LPCWSTR to; DWORD toAttributes; } const cases[] = {
        { L"C:\\source\\file.txt", FILE_ATTRIBUTE_NORMAL, L"C:\\target\\a-long-destination-name.txt", FILE_ATTRIBUTE_NORMAL },
        { L"C:\\source\\file.txt", FILE_ATTRIBUTE_DIRECTORY, L"C:\\target\\a-long-destination-name.txt", FILE_ATTRIBUTE_DIRECTORY },
        { L"C:\\source\\file.txt", FILE_ATTRIBUTE_NORMAL, L"D:\\target\\a-long-destination-name.txt", FILE_ATTRIBUTE_DIRECTORY },
        { L"C:\\1234", FILE_ATTRIBUTE_DIRECTORY, L"D:\\5678", FILE_ATTRIBUTE_DIRECTORY }
    };
    for (const auto& c : cases) {
        bool reachedEnd = false;
        for (int failure = 0; failure <= 32 && !reachedEnd; ++failure) {
            std::wstring recv(L"previous");
            bool failed = false;
            int const before = diagnostics;
            if (failure == 0) { TestFailLength(); }
            else { TestFailNew(failure); }
            bool const sameRoot = Path_RelativePathToText(recv, c.from, c.fromAttributes, c.to, c.toAttributes, &failed);
            bool const consumed = failure == 0 ? TestLengthFailed() : TestNewFailed();
            failLength = false;
            TestFailNew(0);
            if (consumed && (sameRoot || !failed || recv != L"previous" || diagnostics != before + 1)) { return false; }
            if (!consumed && failed) { return false; }
            reachedEnd = failure > 0 && !consumed;
        }
        if (!reachedEnd) { return false; }
    }
    return true;
}
// Arms the injected failure after the shim's own copy; partial replacements are written back.
void TestUnExpandText(HPATHL path, int failNew, bool failLengthNext)
{
    std::wstring text(Path_Get(path) ? Path_Get(path) : L"");
    if (failNew) { TestFailNew(failNew); }
    if (failLengthNext) { TestFailLength(); }
    Path_UnExpandEnvStringsText(text);
    Path_Reset(path, text.c_str());
}
}

void* operator new(size_t size)
{
    if (failLength && size >= failNewMinimum) { failLength = false; failNewMinimum = 0; throw std::length_error("injected"); }
    if (failNewAt && size >= failNewMinimum && --failNewAt == 0) { failNewMinimum = 0; throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
