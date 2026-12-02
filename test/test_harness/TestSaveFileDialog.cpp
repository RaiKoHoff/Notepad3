#define CINTERFACE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
SETTINGS2_T Settings2{};
}

static bool failHeap;
static int failHeapAfter;
static bool failRealloc;
static bool injectCopyFailure;
static bool failNew;
static int errors;
static DWORD reportedError;
static int dialogReleases;
static int itemReleases;
static int showMode;
static int openShows;
static DWORD resolveError;
static WCHAR capturedFile[512];
static WCHAR initialDirectory[512];
static WCHAR resolvedDirectory[512];
static LPCWSTR const expectedPath = L"D:\\selected long directory\\selected file.txt";

void* operator new(size_t size) {
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T size) {
    if (failHeap) { failHeap = false; return nullptr; }
    if (failHeapAfter && --failHeapAfter == 0) { return nullptr; }
    return HeapAlloc(heap, flags, size);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID p, SIZE_T size) {
    if (failRealloc) { failRealloc = false; return nullptr; }
    return HeapReAlloc(heap, flags, p, size);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID p) { return HeapFree(heap, flags, p); }
extern "C" void DiagLog(const wchar_t*, ...) {}
DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static int _ConvertFilterStrToSpec(LPCWSTR, COMDLG_FILTERSPEC** spec) { *spec = nullptr; return 0; }
static void TestFreeMem(void*) {}
void _CanonicalizeInitialDir(HPATHL directory, bool writable) {
    if (!writable) { std::abort(); }
    StringCchCopyW(resolvedDirectory, ARRAYSIZE(resolvedDirectory), Path_Get(directory));
    if (Path_IsEmpty(directory)) { Path_Reset(directory, L"C:\\fallback"); }
}
bool Style_GetFileFilterStr(LPWSTR filter, int, LPWSTR extension, int, bool save) {
    (void)save;
    filter[0] = extension[0] = L'\0';
    return true;
}
DWORD _ResolveOpenInitialDir(HPATHL directory) {
    StringCchCopyW(resolvedDirectory, ARRAYSIZE(resolvedDirectory), Path_Get(directory));
    if (resolveError) { return resolveError; }
    if (Path_IsEmpty(directory)) { Path_Reset(directory, L"C:\\fallback"); }
    return ERROR_SUCCESS;
}

static IFileSaveDialogVtbl dialogVtbl{};
static IFileOpenDialogVtbl openDialogVtbl{};
static IShellItemVtbl itemVtbl{};
static IFileSaveDialog dialog{ &dialogVtbl };
static IFileOpenDialog openDialog{ &openDialogVtbl };
static IShellItem item{ &itemVtbl };
static ULONG STDMETHODCALLTYPE DialogRelease(IFileSaveDialog*) { ++dialogReleases; return 0; }
static HRESULT STDMETHODCALLTYPE GetOptions(IFileSaveDialog*, DWORD* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE SetOptions(IFileSaveDialog*, DWORD) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFileTypes(IFileSaveDialog*, UINT, const COMDLG_FILTERSPEC*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetDefaultExtension(IFileSaveDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFolder(IFileSaveDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE SetFileName(IFileSaveDialog*, LPCWSTR name) {
    StringCchCopyW(capturedFile, ARRAYSIZE(capturedFile), name);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE Show(IFileSaveDialog*, HWND) {
    return showMode == 1 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE GetResult(IFileSaveDialog*, IShellItem** output) {
    *output = (showMode == 3 || showMode == 4) ? nullptr : &item;
    return showMode == 3 ? E_OUTOFMEMORY : S_OK;
}
static ULONG STDMETHODCALLTYPE OpenRelease(IFileOpenDialog*) { ++dialogReleases; return 0; }
static HRESULT STDMETHODCALLTYPE OpenGetOptions(IFileOpenDialog*, DWORD* options) { *options = 0; return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetOptions(IFileOpenDialog*, DWORD) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFileTypes(IFileOpenDialog*, UINT, const COMDLG_FILTERSPEC*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetDefaultExtension(IFileOpenDialog*, LPCWSTR) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFolder(IFileOpenDialog*, IShellItem*) { return S_OK; }
static HRESULT STDMETHODCALLTYPE OpenSetFileName(IFileOpenDialog*, LPCWSTR name) {
    StringCchCopyW(capturedFile, ARRAYSIZE(capturedFile), name);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE OpenShow(IFileOpenDialog*, HWND) {
    ++openShows;
    return showMode == 1 ? HRESULT_FROM_WIN32(ERROR_CANCELLED) : S_OK;
}
static HRESULT STDMETHODCALLTYPE OpenGetResult(IFileOpenDialog*, IShellItem** output) {
    *output = (showMode == 3 || showMode == 4) ? nullptr : &item;
    return showMode == 3 ? E_OUTOFMEMORY : S_OK;
}
static ULONG STDMETHODCALLTYPE ItemRelease(IShellItem*) { ++itemReleases; return 0; }
static HRESULT STDMETHODCALLTYPE GetDisplayName(IShellItem*, SIGDN, LPWSTR* output) {
    if (showMode == 5) { *output = nullptr; return E_OUTOFMEMORY; }
    size_t const bytes = (wcslen(expectedPath) + 1) * sizeof(WCHAR);
    *output = static_cast<LPWSTR>(CoTaskMemAlloc(bytes));
    if (!*output) { return E_OUTOFMEMORY; }
    memcpy(*output, expectedPath, bytes);
    if (injectCopyFailure) {
        if (!failHeapAfter) { failHeap = true; }
        failRealloc = true;
    }
    if (showMode == 2) { failNew = true; }
    return S_OK;
}
static HRESULT WINAPI TestCoCreateInstance(REFCLSID clsid, LPUNKNOWN, DWORD, REFIID, LPVOID* output) {
    *output = IsEqualCLSID(clsid, CLSID_FileOpenDialog) ? static_cast<void*>(&openDialog) : static_cast<void*>(&dialog);
    return S_OK;
}
static HRESULT WINAPI TestCreateItem(LPCWSTR name, IBindCtx*, REFIID, void** output) {
    StringCchCopyW(initialDirectory, ARRAYSIZE(initialDirectory), name);
    *output = &item;
    return S_OK;
}
#define CoCreateInstance TestCoCreateInstance
#define SHCreateItemFromParsingName TestCreateItem
#define FreeMem TestFreeMem
#include "SaveFileDialog.inc"
#undef CoCreateInstance
#undef SHCreateItemFromParsingName
#undef FreeMem

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    dialogVtbl.Release = DialogRelease;
    dialogVtbl.GetOptions = GetOptions;
    dialogVtbl.SetOptions = SetOptions;
    dialogVtbl.SetFileTypes = SetFileTypes;
    dialogVtbl.SetDefaultExtension = SetDefaultExtension;
    dialogVtbl.SetFolder = SetFolder;
    dialogVtbl.SetFileName = SetFileName;
    dialogVtbl.Show = Show;
    dialogVtbl.GetResult = GetResult;
    openDialogVtbl.Release = OpenRelease;
    openDialogVtbl.GetOptions = OpenGetOptions;
    openDialogVtbl.SetOptions = OpenSetOptions;
    openDialogVtbl.SetFileTypes = OpenSetFileTypes;
    openDialogVtbl.SetDefaultExtension = OpenSetDefaultExtension;
    openDialogVtbl.SetFolder = OpenSetFolder;
    openDialogVtbl.SetFileName = OpenSetFileName;
    openDialogVtbl.Show = OpenShow;
    openDialogVtbl.GetResult = OpenGetResult;
    itemVtbl.Release = ItemRelease;
    itemVtbl.GetDisplayName = GetDisplayName;
    HPATHL path = nullptr;
#if HAS_HANDLE_SAVE_DIALOG
    path = Path_Allocate(L"C:\\old\\file.txt");
    CHECK(path != nullptr);
    CHECK(FileSaveDlg(nullptr, path, L"C:\\initial", nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), expectedPath) == 0);
    CHECK(wcscmp(capturedFile, L"file.txt") == 0 && wcscmp(initialDirectory, L"C:\\initial") == 0);
    CHECK(dialogReleases == 1 && itemReleases == 2);
#if STANDARD_SAVE_DIALOG_TEXT
    HPATHL const lazyPath = Path_Allocate(nullptr);
    capturedFile[0] = L'\0';
    CHECK(lazyPath && FileSaveDlg(nullptr, lazyPath, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(lazyPath), expectedPath) == 0 && capturedFile[0] == L'\0');
    Path_Release(lazyPath);
#endif
    CHECK(Path_Reset(path, L"old") > 0);
    showMode = 1;
    CHECK(!FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 0);
    Path_Release(path);
    path = Path_Allocate(L"old");
    CHECK(path != nullptr);
    showMode = 0;
    injectCopyFailure = true;
#if STANDARD_SAVE_DIALOG_TEXT
    CHECK(!FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
#else
    CHECK(FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), expectedPath) != 0 && errors == 0);
#endif
    failHeap = failRealloc = injectCopyFailure = false;
#if STANDARD_SAVE_DIALOG_TEXT
    showMode = 2;
    CHECK(!FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 2 && !failNew);
    showMode = 0;
    injectCopyFailure = true;
    failHeapAfter = 2;
    CHECK(!FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 3 && !failHeapAfter);
    failHeap = failRealloc = injectCopyFailure = false;
    for (showMode = 3; showMode <= 5; ++showMode) {
        CHECK(!FileSaveDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
        CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == showMode + 1);
        CHECK(reportedError == static_cast<DWORD>(showMode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
    }
#endif
    Path_Release(path);
#endif
#if STANDARD_SAVE_DIALOG_TEXT
    showMode = 0;
    errors = 0;
    std::wstring appPath = L"file.txt";
    CHECK(SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == expectedPath && wcscmp(resolvedDirectory, L"C:\\initial") == 0);
    CHECK(wcscmp(initialDirectory, L"C:\\initial") == 0);
    appPath = L"file.txt";
    CHECK(SaveFileDlg(nullptr, appPath, L""));
    CHECK(appPath == expectedPath && resolvedDirectory[0] == L'\0');
    CHECK(wcscmp(initialDirectory, L"C:\\fallback") == 0);
    appPath = L"file.txt";
    showMode = 1;
    CHECK(!SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == L"file.txt" && errors == 0);
    showMode = 0;
    failHeap = true;
    CHECK(!SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == L"file.txt" && errors == 1 && !failHeap);
    failHeapAfter = 2;
    CHECK(!SaveFileDlg(nullptr, appPath, L"C:\\initial"));
    CHECK(appPath == L"file.txt" && errors == 2 && !failHeapAfter);
#endif

    errors = 0;
    path = Path_Allocate(L"C:\\old\\file.txt");
    CHECK(path && FileOpenDlg(nullptr, path, L"C:\\initial", nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), expectedPath) == 0);
    CHECK(wcscmp(capturedFile, L"file.txt") == 0 && wcscmp(initialDirectory, L"C:\\initial") == 0);
    CHECK(Path_Reset(path, L"C:\\directory") > 0);
    showMode = 1;
    CHECK(!OpenFileDlg(nullptr, path, path));
    CHECK(Path_IsEmpty(path) && wcscmp(resolvedDirectory, L"C:\\directory") == 0 && errors == 0);
    CHECK(Path_Reset(path, L"old") > 0);
    CHECK(!FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 0);
    Path_Release(path);
    path = Path_Allocate(L"old");
    showMode = 0;
    injectCopyFailure = true;
#if STANDARD_OPEN_DIALOG_TEXT
    CHECK(!FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
#else
    CHECK(FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), expectedPath) != 0 && errors == 0);
#endif
    failHeap = failRealloc = injectCopyFailure = false;
#if STANDARD_OPEN_DIALOG_TEXT
    showMode = 2;
    CHECK(!FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 2 && !failNew);
    showMode = 0;
    injectCopyFailure = true;
    failHeapAfter = 2;
    CHECK(!FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
    CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == 3 && !failHeapAfter);
    failHeap = failRealloc = injectCopyFailure = false;
    for (showMode = 3; showMode <= 5; ++showMode) {
        CHECK(!FileOpenDlg(nullptr, path, nullptr, nullptr, nullptr, 0));
        CHECK(wcscmp(Path_Get(path), L"old") == 0 && errors == showMode + 1);
        CHECK(reportedError == static_cast<DWORD>(showMode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
    }
    showMode = 0;
    CHECK(Path_Reset(path, L"C:\\directory") > 0);
    CHECK(OpenFileDlg(nullptr, path, path));
    CHECK(wcscmp(Path_Get(path), expectedPath) == 0 && wcscmp(resolvedDirectory, L"C:\\directory") == 0);
    CHECK(Path_Reset(path, L"C:\\directory") > 0);
    injectCopyFailure = true;
    CHECK(!OpenFileDlg(nullptr, path, path));
    CHECK(Path_IsEmpty(path) && errors == 7 && reportedError == ERROR_OUTOFMEMORY);
    failHeap = failRealloc = injectCopyFailure = false;
    CHECK(Path_Reset(path, L"C:\\directory") > 0);
    failHeapAfter = 1;
    CHECK(!OpenFileDlg(nullptr, path, path));
    CHECK(wcscmp(Path_Get(path), L"C:\\directory") == 0 && errors == 8 && !failHeapAfter);
    failHeapAfter = 2;
    CHECK(!OpenFileDlg(nullptr, path, path));
    CHECK(wcscmp(Path_Get(path), L"C:\\directory") == 0 && errors == 9 && !failHeapAfter);
    showMode = 1;
    CHECK(Path_Reset(path, L"file.txt") > 0);
    CHECK(!OpenFileDlg(nullptr, path, nullptr));
    CHECK(wcscmp(Path_Get(path), L"file.txt") == 0 && errors == 9);
    showMode = 0;
#endif
#if STANDARD_OPEN_DIRECTORY_ERROR
    int const previousShows = openShows;
    int const previousErrors = errors;
    resolveError = ERROR_INSUFFICIENT_BUFFER;
    CHECK(!OpenFileDlg(nullptr, path, nullptr));
    CHECK(wcscmp(Path_Get(path), L"file.txt") == 0 && openShows == previousShows);
    CHECK(errors == previousErrors + 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    resolveError = ERROR_SUCCESS;
#endif
    Path_Release(path);
#if HAS_TEXT_FILE_DIALOGS
    for (bool save : { false, true }) {
        std::wstring empty;
        capturedFile[0] = L'\0';
        int const previousDialogs = dialogReleases;
        int const previousItems = itemReleases;
        showMode = 0;
        CHECK(save ? FileSaveDlg(nullptr, empty, L"C:\\initial", nullptr, nullptr, 0)
                   : FileOpenDlg(nullptr, empty, L"C:\\initial", nullptr, nullptr, 0));
        CHECK(empty == expectedPath && capturedFile[0] == L'\0');
        CHECK(dialogReleases == previousDialogs + 1 && itemReleases == previousItems + 2);
        std::wstring selected = L"C:\\old\\file.txt";
        errors = 0;
        showMode = 0;
        failHeap = true;
        bool const accepted = save ? FileSaveDlg(nullptr, selected, L"C:\\initial", nullptr, nullptr, 0)
                                   : FileOpenDlg(nullptr, selected, L"C:\\initial", nullptr, nullptr, 0);
        CHECK(accepted && selected == expectedPath && failHeap && errors == 0);
        failHeap = false;
        CHECK(wcscmp(capturedFile, L"file.txt") == 0 && wcscmp(initialDirectory, L"C:\\initial") == 0);
        showMode = 1;
        CHECK(!(save ? FileSaveDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)
                     : FileOpenDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)));
        CHECK(selected == expectedPath && errors == 0);
        for (showMode = 2; showMode <= 5; ++showMode) {
            CHECK(!(save ? FileSaveDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)
                         : FileOpenDlg(nullptr, selected, nullptr, nullptr, nullptr, 0)));
            CHECK(selected == expectedPath && errors == showMode - 1);
            CHECK(reportedError == static_cast<DWORD>(showMode == 4 ? ERROR_GEN_FAILURE : ERROR_OUTOFMEMORY));
        }
    }
#endif
    if (failures) { return 1; }
    std::puts("File dialog checks passed");
    return 0;
}
