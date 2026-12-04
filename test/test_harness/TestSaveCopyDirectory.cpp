#include <windows.h>
#include <shellapi.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <new>
#include <stdexcept>
#include <string>
#include "..\..\language\common_res.h"

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
}

static bool failNew;
static int failNewAfter;
static bool failLength;
static bool failHeap;
static int failHeapAfter;
static int logs;
void* operator new(size_t size)
{
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAfter && --failNewAfter == 0) { throw std::bad_alloc(); }
    if (failLength) { failLength = false; throw std::length_error("injected"); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" void DiagLog(const wchar_t*, ...) { ++logs; }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failHeap) { failHeap = false; return nullptr; }
    if (failHeapAfter && --failHeapAfter == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes) { return HeapReAlloc(heap, flags, ptr, bytes); }
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) { return HeapFree(heap, flags, ptr); }

#include "SaveCopyDirectory.inc"
#if SAVE_COPY_DIRECTORY_TEXT
static void _RememberSaveCopyDirectory(std::wstring& lastCopyDirectory, HPATHL file)
{
    _RememberSaveCopyDirectory(lastCopyDirectory, Path_Get(file));
}
#endif

static int saves;
static bool saveResult;
static LPCWSTR savedFile;
static bool clearFileAfterSave;
static int launches;
static WCHAR launchedFile[1024];
static WCHAR launchedDirectory[1024];
static bool nullFile;
static bool nullDirectory;
static bool changeDuringLaunch;
static int errors;
static DWORD reportedError;
static bool FileSave(FileSaveFlags flags)
{
    ++saves;
    if (flags != FSF_Ask) { std::abort(); }
    if (clearFileAfterSave) {
        Paths.CurrentFile.clear();
    } else if (savedFile) {
        Paths.CurrentFile = savedFile;
    }
    return saveResult;
}
DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info)
{
    ++launches;
    nullFile = !info->lpFile;
    nullDirectory = !info->lpDirectory;
    if (changeDuringLaunch) { Paths.CurrentFile = L"D:\\changed-during-launch\\replacement.txt"; }
    StringCchCopyW(launchedFile, ARRAYSIZE(launchedFile), info->lpFile ? info->lpFile : L"");
    StringCchCopyW(launchedDirectory, ARRAYSIZE(launchedDirectory), info->lpDirectory ? info->lpDirectory : L"");
    return TRUE;
}
#define ShellExecuteExW TestShellExecuteExW
#include "FileLaunchCommand.inc"
#undef ShellExecuteExW

static int runDialogs;
static bool runNull;
static bool changeDuringRun;
static WCHAR runDefault[1024];
static INT_PTR RunDlg(HWND, LPCWSTR text)
{
    ++runDialogs;
    runNull = !text;
    if (changeDuringRun) { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; }
    StringCchCopyW(runDefault, ARRAYSIZE(runDefault), text ? text : L"");
    return 0;
}
#include "FileRunCommand.inc"

static WCHAR clipboardText[1024];
static int clipboardCalls;
static bool mutateAfterCopy;
static WCHAR trayText[128];
static int trayUpdates;
static bool modified;
static bool changed;
static bool deleted;
static WCHAR s_wchTitleExcerpt[128];
static bool TestClipboardText(HWND, LPCWSTR text, size_t length)
{
    ++clipboardCalls;
    if (!text || wcslen(text) != length) { std::abort(); }
    StringCchCopyW(clipboardText, ARRAYSIZE(clipboardText), text);
    if (mutateAfterCopy) { Paths.CurrentFile = L"D:\\changed\\other.txt"; }
    return true;
}
static void GetLngString(int id, LPWSTR output, size_t capacity)
{
    StringCchCopyW(output, capacity, id == IDS_MUI_UNTITLED ? L"Untitled" : L"[%s]");
}
static WCHAR savePrompt[XHUGE_BUFFER];
#include "SavePrompt.inc"

static int tempCalls;
static HPATHL atomicPath;
static bool tempSucceeds;
static bool mutateDuringTemp;
static WCHAR tempDirectory[1024];
static UINT WINAPI TestGetTempFileNameW(LPCWSTR directory, LPCWSTR prefix, UINT unique, LPWSTR output)
{
    ++tempCalls;
    if (wcscmp(prefix, L"NP3") != 0 || unique != 0) { std::abort(); }
    if (mutateDuringTemp) { Path_Reset(atomicPath, L"D:\\changed\\replacement.txt"); }
    StringCchCopyW(tempDirectory, COUNTOF(tempDirectory), directory);
    if (tempSucceeds) { StringCchCopyW(output, MAX_PATH_EXPLICIT + 1, L"C:\\temp.tmp"); }
    return tempSucceeds ? 1 : 0;
}
#define GetTempFileNameW TestGetTempFileNameW
#include "AtomicDirectory.inc"
#undef GetTempFileNameW

static bool IsSaveNeeded() { return modified; }
static bool IsFileChangedFlagSet() { return changed; }
static bool IsFileDeletedFlagSet() { return deleted; }
static BOOL TestIsWindow(HWND) { return TRUE; }
static BOOL TestNotifyIcon(DWORD, NOTIFYICONDATAW* data)
{
    ++trayUpdates;
    StringCchCopyW(trayText, ARRAYSIZE(trayText), data->szTip);
    return TRUE;
}
#define SetClipboardText TestClipboardText
#define IsWindow TestIsWindow
#undef Shell_NotifyIcon
#define Shell_NotifyIcon TestNotifyIcon
#include "CurrentFileDisplay.inc"
#undef SetClipboardText
#undef IsWindow
#undef Shell_NotifyIcon

static int editLoads;
static int editSaves;
static std::wstring editPath;
static int openDialogs;
static LPCWSTR openDialogChoice;
[[maybe_unused]] static bool EditLoadFile(HWND, LPCWSTR path, EditFileIOStatus*, FileLoadFlags, bool)
{
    ++editLoads;
    editPath = path;
    return true;
}
[[maybe_unused]] static bool EditSaveFile(HWND, LPCWSTR path, EditFileIOStatus*, FileSaveFlags, bool)
{
    ++editSaves;
    editPath = path;
    return true;
}
[[maybe_unused]] static void UpdateDocumentReadOnlyState() {}
[[maybe_unused]] static bool MRU_FindPath(LPMRULIST, LPCWSTR, int*) { return false; }
[[maybe_unused]] static bool IsFileVarLogFile() { return false; }
[[maybe_unused]] static DocPos SciCall_GetCurrentPos() { return 0; }
[[maybe_unused]] static DocPos SciCall_GetAnchor() { return 0; }
[[maybe_unused]] static void EditGetBookmarkList(HWND, LPWSTR, int) {}
[[maybe_unused]] static bool OpenFileDlg(HWND, std::wstring& output, LPCWSTR initialDir)
{
    ++openDialogs;
    if (!openDialogChoice || *initialDir) { return false; }
    output = openDialogChoice;
    return true;
}
DEFINE_ENUM_FLAG_OPERATORS(FileLoadFlags) // as in Notepad3.cpp
static bool failNormalize;
static bool TestNormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative)
{
    if (failNormalize) { failNormalize = false; return false; }
    return Path_NormalizeText(path, base, realPath, searchPathIfRelative);
}
#define Path_NormalizeText TestNormalizeText
#include "FileLoadPath.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.CurrentFile = L"C:\\work\\document.txt";
    HPATHL directory = Path_Allocate(NULL);
    HPATHL file = Path_Allocate(L"C:\\copies\\copy.txt");
    atomicPath = Path_Allocate(L"");
    CHECK(directory && file && atomicPath);
    if (!directory || !file || !atomicPath) return 1;

    saveResult = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && saves == 0 && !nullFile && !nullDirectory);
    CHECK(wcscmp(launchedFile, L"C:\\work\\document.txt") == 0);
    CHECK(wcscmp(launchedDirectory, L"C:\\work") == 0);
    Paths.CurrentFile = L"C:\\file.txt";
    launches = 0;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && wcscmp(launchedDirectory, L"C:\\") == 0);
    Paths.CurrentFile.clear();
    launches = 0;
    TestFileLaunch(nullptr);
    CHECK(launches == 0 && saves == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    launches = 0;
    Settings.SaveBeforeRunningTools = true;
    savedFile = L"D:\\saved\\renamed.txt";
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && saves == 1 && wcscmp(launchedFile, savedFile) == 0);
    CHECK(wcscmp(launchedDirectory, L"D:\\saved") == 0);
    launches = 0;
    saveResult = false;
    TestFileLaunch(nullptr);
    CHECK(launches == 0 && saves == 2);
    saveResult = true;
    savedFile = L"";
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && !nullFile && !nullDirectory && !*launchedFile && !*launchedDirectory);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    launches = 0;
    savedFile = nullptr;
    clearFileAfterSave = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && !nullFile && !nullDirectory && !*launchedFile && !*launchedDirectory);
    clearFileAfterSave = false;
    Paths.CurrentFile = L"C:\\work\\document.txt";
    Settings.SaveBeforeRunningTools = false;

#if STANDARD_FILE_LAUNCH
    launches = 0;
    changeDuringLaunch = true;
    TestFileLaunch(nullptr);
    CHECK(launches == 1 && wcscmp(launchedFile, L"C:\\work\\document.txt") == 0);
    CHECK(wcscmp(launchedDirectory, L"C:\\work") == 0);
    changeDuringLaunch = false;
    LPCWSTR const longLaunchFile = L"C:\\a-long-directory-for-the-launch-test\\a-long-filename.txt";
    Paths.CurrentFile = longLaunchFile;
    for (int failAt = 1; failAt <= 2; ++failAt) {
        launches = errors = 0;
        failNewAfter = failAt;
        TestFileLaunch(nullptr);
        CHECK(!failNewAfter && launches == 0 && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
        CHECK(wcscmp(Paths.CurrentFile.c_str(), longLaunchFile) == 0);
    }
    launches = errors = 0;
    failLength = true;
    TestFileLaunch(nullptr);
    CHECK(!failLength && launches == 0 && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
    Paths.CurrentFile = L"C:\\work\\document.txt";
#endif

    struct RunCase { LPCWSTR input; LPCWSTR expected; } const runCases[] = {
        { L"C:\\simple.txt", L"C:\\simple.txt" },
        { L"C:\\folder\\file name.txt", L"\"C:\\folder\\file name.txt\"" },
        { L"C:\\folder\\file\tname.txt", L"C:\\folder\\file\tname.txt" },
        { L"\"already quoted", L"\"already quoted" },
        { L"C:\\\x03a9\\file name.txt", L"\"C:\\\x03a9\\file name.txt\"" },
        { L"", L"" },
    };
    for (auto const& test : runCases) {
        Paths.CurrentFile = test.input;
        TestFileRun(nullptr);
        CHECK(!runNull && wcscmp(runDefault, test.expected) == 0);
    }
    Paths.CurrentFile = L"C:\\before\\file name.txt";
    changeDuringRun = true;
    TestFileRun(nullptr);
    CHECK(wcscmp(runDefault, L"\"C:\\before\\file name.txt\"") == 0);
    changeDuringRun = false;
    Settings.SaveBeforeRunningTools = true;
    saveResult = false;
    int const beforeRun = runDialogs;
    TestFileRun(nullptr);
    CHECK(runDialogs == beforeRun);
    saveResult = true;
    savedFile = L"D:\\after save\\file.txt";
    TestFileRun(nullptr);
    CHECK(runDialogs == beforeRun + 1 && wcscmp(runDefault, L"\"D:\\after save\\file.txt\"") == 0);
    savedFile = nullptr;
    clearFileAfterSave = true;
    TestFileRun(nullptr);
    CHECK(!runNull && !*runDefault);
    clearFileAfterSave = false;
    Paths.CurrentFile.clear();
    Settings.SaveBeforeRunningTools = false;

    struct SaveDirectoryCase { LPCWSTR input; LPCWSTR directory; } const saveCases[] = {
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"file.txt", L"file.txt" },
    };
    tempSucceeds = true;
    for (auto const& test : saveCases) {
        Paths.CurrentFile = test.input;
        CHECK(Path_Reset(atomicPath, test.input) > 0);
        CHECK(TestSavePromptText());
        std::wstring const expected = std::wstring(L"[") + test.directory + L"]";
        CHECK(wcsstr(savePrompt, expected.c_str()) != nullptr);
        int const previousCalls = tempCalls;
        CHECK(TestAtomicDirectory(atomicPath));
        CHECK(tempCalls == previousCalls + 1 && wcscmp(tempDirectory, test.directory) == 0);
    }
    tempSucceeds = false;
    CHECK(!TestAtomicDirectory(atomicPath));
    Paths.CurrentFile.clear();
    CHECK(Path_Reset(atomicPath, L"") > 0);
    int const previousCalls = tempCalls;
    CHECK(!TestAtomicDirectory(atomicPath) && tempCalls == previousCalls);
    CHECK(TestSavePromptText() && wcscmp(savePrompt, L"Untitled") == 0);

#if STANDARD_SAVE_PROMPT && STANDARD_ATOMIC_DIRECTORY
    LPCWSTR const longSavePath = L"C:\\long directory name for save\\long filename for save.txt";
    Paths.CurrentFile = longSavePath;
    CHECK(Path_Reset(atomicPath, longSavePath) > 0);
    for (int failAt = 1; failAt <= 3; ++failAt) {
        errors = 0;
        failNewAfter = failAt;
        CHECK(!TestSavePromptText());
        CHECK(!failNewAfter && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
    }
    for (int kind = 0; kind < 2; ++kind) {
        errors = 0;
        if (kind == 0) { failNew = true; } else { failLength = true; }
        CHECK(!TestSavePromptText());
        CHECK(!failNew && !failLength && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
        int const callsBeforeFailure = tempCalls;
        int const logsBeforeFailure = logs;
        if (kind == 0) { failNew = true; } else { failLength = true; }
        CHECK(!TestAtomicDirectory(atomicPath));
        CHECK(!failNew && !failLength && tempCalls == callsBeforeFailure && logs == logsBeforeFailure + 1);
    }
    tempSucceeds = true;
    mutateDuringTemp = true;
    CHECK(TestAtomicDirectory(atomicPath));
    CHECK(wcscmp(tempDirectory, L"C:\\long directory name for save") == 0);
    mutateDuringTemp = false;
#endif

#if STANDARD_FILE_RUN
    Paths.CurrentFile = L"C:\\long directory name\\long filename.txt";
    for (int kind = 0; kind < 2; ++kind) {
        int const previousDialogs = runDialogs;
        errors = 0;
        if (kind == 0) { failNew = true; } else { failLength = true; }
        TestFileRun(nullptr);
        CHECK(!failNew && !failLength && runDialogs == previousDialogs && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
    }
    failHeap = true;
    TestFileRun(nullptr);
    CHECK(failHeap && wcscmp(runDefault, L"\"C:\\long directory name\\long filename.txt\"") == 0);
    failHeap = false;
#endif

    Paths.CurrentFile = L"C:\\work\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(clipboardCalls == 1 && wcscmp(clipboardText, L"document.txt") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(clipboardCalls == 2 && wcscmp(clipboardText, L"C:\\work") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_PATHNAME);
    CHECK(clipboardCalls == 3 && wcscmp(clipboardText, L"C:\\work\\document.txt") == 0);
    Paths.CurrentFile = L"C:\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"C:\\") == 0);
    Paths.CurrentFile = L"\\\\?\\C:\\folder\\\x03a9.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(wcscmp(clipboardText, L"\x03a9.txt") == 0);
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"\\\\?\\C:\\folder") == 0);
    Paths.CurrentFile = L"\\document.txt";
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(!*clipboardText);
    Paths.CurrentFile.clear();
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(wcscmp(clipboardText, L"Untitled") == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 1 && wcscmp(trayText, L"document.txt") == 0);
    modified = true;
    changed = true;
    StringCchCopyW(Settings2.FileChangedIndicator, ARRAYSIZE(Settings2.FileChangedIndicator), L"changed");
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 2 && wcscmp(trayText, L"* changed document.txt") == 0);
    modified = changed = false;
    Paths.CurrentFile.clear();
    SetNotifyIconTitle(nullptr);
    CHECK(trayUpdates == 3 && wcscmp(trayText, L"Untitled") == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";

#if STANDARD_CLIPBOARD_PATH
    failHeap = true;
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_FILENAME);
    CHECK(failHeap && wcscmp(clipboardText, L"document.txt") == 0);
    SetNotifyIconTitle(nullptr);
    CHECK(failHeap && wcscmp(trayText, L"document.txt") == 0);
    failHeap = false;
    mutateAfterCopy = true;
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(wcscmp(clipboardText, L"C:\\work") == 0);
    CHECK(wcscmp(Paths.CurrentFile.c_str(), L"D:\\changed\\other.txt") == 0);
    mutateAfterCopy = false;
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\file.txt";
    int const previousClipboardCalls = clipboardCalls;
    WCHAR previousClipboard[ARRAYSIZE(clipboardText)];
    StringCchCopyW(previousClipboard, ARRAYSIZE(previousClipboard), clipboardText);
    errors = 0;
    failNew = true;
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(!failNew && clipboardCalls == previousClipboardCalls && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(clipboardText, previousClipboard) == 0);
    failLength = true;
    TestPathClipboard(nullptr, IDM_EDIT_INSERT_DIRNAME);
    CHECK(!failLength && clipboardCalls == previousClipboardCalls && errors == 2 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(clipboardText, previousClipboard) == 0);
    Paths.CurrentFile = L"C:\\work\\document.txt";
#endif

    std::wstring lastCopyDirectory;
#if STANDARD_SAVE_DIALOG_TEXT
    std::wstring dialogDirectory;
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, true);
    CHECK(dialogDirectory == L"C:\\work");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, true);
    CHECK(dialogDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, false);
    CHECK(dialogDirectory == L"C:\\work");
#if !SAVE_COPY_DIRECTORY_TEXT
    const std::wstring selectedPath = L"D:\\selected long directory\\selected file.txt";
    HPATHL selected = _SaveDialogSelectedPath(selectedPath);
    CHECK(selected && wcscmp(Path_Get(selected), selectedPath.c_str()) == 0);
    Path_Release(selected);
    failHeapAfter = 1;
    CHECK(!_SaveDialogSelectedPath(selectedPath) && failHeapAfter == 0);
    failHeapAfter = 2;
    CHECK(!_SaveDialogSelectedPath(selectedPath) && failHeapAfter == 0);
#endif
    Paths.CurrentFile = L"C:\\";
    _PrepareSaveDialogDirectory(dialogDirectory, lastCopyDirectory, false);
    CHECK(dialogDirectory == L"C:\\");
    Paths.CurrentFile = L"C:\\work\\document.txt";
    struct DirectoryCase { LPCWSTR input; LPCWSTR directory; } const directoryCases[] = {
        { L"C:\\file.txt", L"C:\\" }, { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" }, { L"file.txt", L"file.txt" },
        { L"file://D:\\folder\\file.txt", L"file://D:\\folder" }
    };
    for (DirectoryCase const& c : directoryCases) {
        CHECK(Path_DirectoryViewText(c.input) == c.directory);
    }
#else
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, true);
    CHECK(wcscmp(Path_Get(directory), L"C:\\work") == 0);
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"C:\\copies");
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, true);
    CHECK(wcscmp(Path_Get(directory), L"C:\\copies") == 0);
    _PrepareSaveDialogDirectory(directory, lastCopyDirectory, false);
    CHECK(wcscmp(Path_Get(directory), L"C:\\work") == 0);
#endif

    Path_Reset(file, L"C:\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"C:\\");
#if STANDARD_DIRECTORY_CACHE
    CHECK(wcscmp(Path_Get(file), L"C:\\file.txt") == 0);
#endif
    Path_Reset(file, L"\\\\?\\C:\\folder\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"\\\\?\\C:\\folder");
    Path_Reset(file, L"\\\\server\\share\\file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"\\\\server\\share");
    Path_Reset(file, L"folder\\/file.txt");
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == L"folder\\");
#if SAVE_COPY_DIRECTORY_TEXT
    lastCopyDirectory = L"previous";
    _RememberSaveCopyDirectory(lastCopyDirectory, L"");
    CHECK(lastCopyDirectory.empty());
#else
    HPATHL const lazyFile = Path_Allocate(NULL);
    CHECK(lazyFile);
    lastCopyDirectory = L"previous";
    _RememberSaveCopyDirectory(lastCopyDirectory, nullptr);
    CHECK(lastCopyDirectory == L"previous");
    _RememberSaveCopyDirectory(lastCopyDirectory, lazyFile);
    CHECK(lastCopyDirectory.empty());
    Path_Release(lazyFile);
#endif

    std::wstring longFile = L"C:\\" + std::wstring(200, L'x') + L"\\file.txt";
    Path_Reset(file, longFile.c_str());
    std::wstring const previous = lastCopyDirectory;
    logs = 0;
    failNew = true;
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(!failNew && lastCopyDirectory == previous && logs == 1);
#if STANDARD_DIRECTORY_CACHE
    CHECK(wcscmp(Path_Get(file), longFile.c_str()) == 0);
#endif
    Path_Reset(file, longFile.c_str());
    failLength = true;
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(!failLength && lastCopyDirectory == previous && logs == 2);
    Path_Reset(file, longFile.c_str());
    _RememberSaveCopyDirectory(lastCopyDirectory, file);
    CHECK(lastCopyDirectory == longFile.substr(0, longFile.size() - 9));

#if HAS_DEFAULT_DIRECTORY_HELPER
    std::wstring overrideDirectory = L"previous";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"C:\\work");
    Paths.CurrentFile = L"C:\\file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"C:\\");
    Paths.CurrentFile = L"folder\\/file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory == L"folder\\");
    Paths.CurrentFile = L"\\file.txt";
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(overrideDirectory.empty());
    Paths.CurrentFile = L"C:\\work\\document.txt";
    overrideDirectory = L"previous";
    failHeap = true;
#if STANDARD_DIRECTORY_CACHE
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_SUCCESS);
    CHECK(failHeap && overrideDirectory == L"C:\\work");
    failHeap = false;
    overrideDirectory = L"previous";
#else
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_OUTOFMEMORY);
    CHECK(!failHeap && overrideDirectory == L"previous");
#endif
    Paths.CurrentFile = longFile.c_str();
    failNew = true;
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_OUTOFMEMORY);
    CHECK(!failNew && overrideDirectory == L"previous");
    failLength = true;
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_INSUFFICIENT_BUFFER);
    CHECK(!failLength && overrideDirectory == L"previous");
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, nullptr) == ERROR_INVALID_DATA);
    CHECK(overrideDirectory == L"previous");
    Paths.CurrentFile.clear();
    CHECK(_SetDefaultDirectoryFromFile(overrideDirectory, Paths.CurrentFile.c_str()) == ERROR_INVALID_DATA);
    CHECK(overrideDirectory == L"previous");
#endif

#if STANDARD_FILE_LOAD_TEXT
    EditFileIOStatus status = {};
    CHECK(FileIO(true, L"C:\\work\\loaded.txt", &status, FLF_None, FSF_None, true));
    CHECK(editLoads == 1 && editPath == L"C:\\work\\loaded.txt");
    CHECK(FileIO(false, L"C:\\work\\saved.txt", &status, FLF_None, FSF_None, true));
    CHECK(editSaves == 1 && editPath == L"C:\\work\\saved.txt");
    {
        // FileIO hands the text through without allocating a path.
        failHeap = true;
        CHECK(FileIO(false, L"C:\\work\\saved.txt", &status, FLF_None, FSF_None, true));
        CHECK(failHeap && editSaves == 2);
        failHeap = false;
    }
    {
        // A NULL path is a caller error, not an allocation failure.
        int const logsBefore = logs;
        CHECK(!FileIO(true, nullptr, &status, FLF_None, FSF_None, true) && editLoads == 1);
        CHECK(Globals.dwLastError == ERROR_INVALID_PARAMETER && logs == logsBefore + 1);
    }

    Paths.CurrentFile = L"C:\\work\\document.txt";
    saves = 0;
    saveResult = true;
    clearFileAfterSave = false;
    savedFile = L"C:\\saved\\renamed.txt";
    CHECK(FileReload(FLF_None, 0, 0));
    CHECK(saves == 1 && testLoadedPath == L"C:\\saved\\renamed.txt");
    savedFile = nullptr;
    // An untitled reload shows the Open dialog, no error.
    Paths.CurrentFile.clear();
    errors = 0;
    openDialogChoice = L"C:\\work\\chosen.txt";
    CHECK(FileReload(FLF_DontSave, 0, 0));
    CHECK(openDialogs == 1 && errors == 0 && testLoadedPath == L"C:\\work\\chosen.txt");
    openDialogChoice = nullptr;
    {
        int const logsBefore = logs;
        CHECK(!FileLoad(nullptr, FLF_None, 0, 0));
        CHECK(!FileLoad(L"C:\\other.txt", FLF_Reload, 0, 0));
        CHECK(saves == 1 && openDialogs == 1 && logs == logsBefore + 2);
    }
    CHECK(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(testLoadedPath == L"C:\\work\\next.txt" && openDialogs == 1);
    openDialogChoice = L"C:\\work\\chosen.txt";
    CHECK(FileLoad(L"", FLF_DontSave, 0, 0));
    CHECK(openDialogs == 2 && testLoadedPath == L"C:\\work\\chosen.txt");
    errors = 0;
#if OPEN_PATH_TEXT
    failNewAfter = 2; // after the loaded-path reservation: the selection's copy
#else
    failHeapAfter = 3; // after the empty load path's handle and buffer: the selection's copy
#endif
    CHECK(!FileLoad(L"", FLF_DontSave, 0, 0));
    CHECK(openDialogs == 3 && errors == 1 && reportedError == ERROR_OUTOFMEMORY && !failHeapAfter && !failNewAfter);
    openDialogChoice = nullptr;
    saveResult = false;
    CHECK(!FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0) && saves == 2);
    saveResult = true;
    errors = 0;
#if OPEN_PATH_TEXT
    failNewAfter = 2;
    CHECK(!FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(!failNewAfter && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
    // Normalization is best-effort: a failed normalization loads the path as given.
    errors = 0;
    failNormalize = true;
    CHECK(FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(!failNormalize && errors == 0 && testLoadedPath == L"C:\\work\\next.txt");
#else
    failHeap = true;
    CHECK(!FileLoad(L"C:\\work\\next.txt", FLF_DontSave, 0, 0));
    CHECK(!failHeap && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
#endif
    CHECK(testReservedCapacity >= PATHLONG_MAX_CCH);
    {
        // A failed reservation aborts before the save prompt.
        int const savesBefore = saves;
        errors = 0;
        failNew = true;
        CHECK(!FileLoad(L"C:\\work\\next.txt", FLF_None, 0, 0));
        CHECK(!failNew && saves == savesBefore && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
        failNew = true;
        CHECK(!FileReload(FLF_None, 0, 0));
        CHECK(!failNew && saves == savesBefore && errors == 2);
    }
    {
        // Storing into reserved text does not allocate, so it cannot fail after file I/O.
        std::wstring reserved;
        CHECK(_ReservePathText(reserved));
        errors = 0;
        failNew = true;
        _SetCurrentFile(reserved, L"C:\\work\\stored after loading.txt");
        CHECK(failNew && errors == 0 && Paths.CurrentFile == L"C:\\work\\stored after loading.txt");
        CHECK(!_ReservePathText(reserved) && !failNew);
        // Without a reservation, a failed store leaves the document untitled and reports it.
        std::wstring unreserved;
        failNew = true;
        _SetCurrentFile(unreserved, L"C:\\work\\stored without reservation.txt");
        CHECK(!failNew && errors == 1 && reportedError == ERROR_OUTOFMEMORY && Paths.CurrentFile.empty());
    }
#endif

    Path_Release(file);
    Path_Release(directory);
    Path_Release(atomicPath);
    std::printf("Save Copy directory checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
