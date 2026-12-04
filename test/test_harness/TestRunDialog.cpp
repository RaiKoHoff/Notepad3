#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <new>
#include <stdexcept>
#include <climits>
extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\VersionEx.h"
}

extern "C" {
SETTINGS_T Settings{};
GLOBALS_T Globals{};
PATHS_T Paths{};
SETTINGS2_T Settings2{};
}

#include "RunHelpers.inc"
#include "RunFilter.inc"
#include "RunExecuteMode.inc"
#include "RunBrowseMode.inc"
static std::wstring runCommand;
static std::wstring browseInitial;
static std::wstring browseSelected;
static bool browseSuccess;
static int browses;
static bool failFilter;
static bool failSetText;
static std::wstring launchedFile;
static std::wstring launchedArguments;
static std::wstring launchedDirectory;
static bool launchedDirectoryNull;
static ULONG launchedMask;
static bool shellSuccess;
static bool changeCurrentDuringShell;
static bool releaseModuleDuringShell;
static int launches;
static int closed;
static int refocused;
static int diagnostics;
static int failAllocationAt;
static int failNewAt;
// Armed by the grepWin wrappers around the extracted code only; their own copies must not fail.
static int grepFailNewAt;
static bool grepFailUnused;
static int failExpansionAt;
static bool failKnownFolder;
static bool fallbackKnownFolder;
static bool browserKnownFolder;
static bool growExpansion;
static int failCurrentDirectory;
static bool failModuleFileName;
static bool failLength;
static int failLengthAt;
static int toolErrors;
static DWORD toolError;
static int browserWarnings;
static int exploreCommands;
static int adminSearchMode;
static int adminSearchCalls;
static bool grepExecutableExists;
static bool grepAppdataExists;
static int grepExecutableChecks;
static bool browserExistsOverride;
static bool browserExistsResult;
static std::wstring browserCandidate;
static std::wstring grepExecutable;
static std::wstring grepDirectory;
static std::wstring grepPreparedOptions;
static struct {
    LPCWSTR FileBrowserMiniPath = L"minipath.exe";
    LPCWSTR FileSearchGrepWin = L"grepWin.exe";
    struct { LPCWSTR NoAdminTool = L"NoAdminTool"; } SuppressKey;
} testConstants;
#define Constants testConstants

void* operator new(size_t size) {
    if (failLength || (failLengthAt && --failLengthAt == 0)) {
        failLength = false;
        throw std::length_error("injected length failure");
    }
    if (failNewAt && --failNewAt == 0) {
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failAllocationAt && --failAllocationAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes) {
    return HeapReAlloc(heap, flags, memory, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory) {
    return HeapFree(heap, flags, memory);
}
extern "C" DWORD WINAPI TestRunExpandEnvironmentStringsW(LPCWSTR input, LPWSTR output, DWORD size) {
    if (failExpansionAt && --failExpansionAt == 0) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    if (growExpansion && output) {
        growExpansion = false;
        return size + 1;
    }
    return ExpandEnvironmentStringsW(input, output, size);
}
extern "C" HRESULT WINAPI TestRunGetKnownFolderPath(REFKNOWNFOLDERID folder, DWORD flags, HANDLE token, PWSTR* output) {
    if (failKnownFolder) {
        *output = nullptr;
        return E_OUTOFMEMORY;
    }
    if (fallbackKnownFolder) {
        *output = nullptr;
        return E_FAIL;
    }
    if (browserKnownFolder) {
        LPCWSTR const value = L"D:\\Desktop";
        size_t const bytes = (wcslen(value) + 1) * sizeof(WCHAR);
        *output = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
        if (!*output) { return E_OUTOFMEMORY; }
        CopyMemory(*output, value, bytes);
        return S_OK;
    }
    return SHGetKnownFolderPath(folder, flags, token, output);
}
extern "C" DWORD WINAPI TestRunGetCurrentDirectoryW(DWORD size, LPWSTR output) {
    if (failCurrentDirectory) {
        SetLastError(failCurrentDirectory == 1 ? ERROR_OUTOFMEMORY : ERROR_PATH_NOT_FOUND);
        return 0;
    }
    return GetCurrentDirectoryW(size, output);
}
extern "C" DWORD WINAPI TestRunGetModuleFileNameW(HMODULE module, LPWSTR output, DWORD size) {
    if (failModuleFileName) {
        SetLastError(ERROR_OUTOFMEMORY);
        return 0;
    }
    return GetModuleFileNameW(module, output, size);
}
extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static UINT TestGetDlgItemText(HWND, int, LPWSTR output, int capacity) {
    StringCchCopyW(output, capacity, runCommand.c_str());
    return static_cast<UINT>(wcslen(output));
}
static BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    ++launches;
    if (changeCurrentDuringShell) { Paths.CurrentFile = L"D:\\changed\\replacement.txt"; }
    if (releaseModuleDuringShell) { Path_GetModuleFilePath(nullptr); }
    launchedFile = info->lpFile ? info->lpFile : L"";
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedDirectoryNull = info->lpDirectory == nullptr;
    launchedDirectory = info->lpDirectory ? info->lpDirectory : L"";
    launchedMask = info->fMask;
    info->hInstApp = reinterpret_cast<HINSTANCE>(static_cast<INT_PTR>(shellSuccess ? 33 : 0));
    return shellSuccess;
}
static BOOL TestEndDialog(HWND, INT_PTR) { ++closed; return TRUE; }
static BOOL TestPostMessage(HWND, UINT, WPARAM, LPARAM) { ++refocused; return TRUE; }
static HWND TestGetDlgItem(HWND, int) { return nullptr; }
static int TestGetWindowTextLength(HWND) { return static_cast<int>(runCommand.size()); }
static BOOL TestSetDlgItemText(HWND, int, LPCWSTR text) {
    if (failSetText) { return FALSE; }
    runCommand = text;
    return TRUE;
}
static int GetLngString(UINT, LPWSTR output, int size) {
    if (failFilter) { return 0; }
    return SUCCEEDED(StringCchCopyW(output, size, L"Programs|*.exe|All|*.*|")) ? 25 : 0;
}
static bool FileOpenDlg(HWND,
#if RUN_BROWSE_TEXT_DIALOG
    std::wstring& path,
#else
    HPATHL path,
#endif
    LPCWSTR initial, LPCWSTR filter, LPCWSTR, DWORD) {
#if RUN_BROWSE_TEXT_DIALOG
    if (!initial) { std::abort(); }
#else
    (void)initial;
#endif
    ++browses;
#if RUN_BROWSE_TEXT_DIALOG
    browseInitial = path;
#else
    browseInitial = Path_Get(path) ? Path_Get(path) : L"";
#endif
    if (wcscmp(filter, L"Programs") != 0 || wcscmp(filter + 9, L"*.exe") != 0) {
        std::abort();
    }
    if (browseSuccess) {
#if RUN_BROWSE_TEXT_DIALOG
        path = browseSelected;
#else
        Path_Reset(path, browseSelected.c_str());
#endif
    }
    return browseSuccess;
}

#undef GetDlgItemText
#undef ShellExecuteExW
#undef EndDialog
#undef PostMessage
#undef GetDlgItem
#undef GetWindowTextLength
#undef SetDlgItemText
#define GetDlgItemText TestGetDlgItemText
#define ShellExecuteExW TestShellExecuteExW
#define EndDialog TestEndDialog
#define PostMessage TestPostMessage
#define GetDlgItem TestGetDlgItem
#define GetWindowTextLength TestGetWindowTextLength
#define SetDlgItemText TestSetDlgItemText
#define IDC_COMMANDLINE 1
#define IDC_SEARCHEXE 2
#define IDS_MUI_FILTER_EXE 3
#if RUN_USES_PARENT_DIR
#include "RunParentDir.inc"
#endif
static void ExecuteRunCommand() {
    HWND hwnd = nullptr;
    switch (IDOK) {
#include "RunExecute.inc"
    }
}
static void BrowseRunCommand() {
    HWND hwnd = nullptr;
    switch (IDC_SEARCHEXE) {
#include "RunBrowse.inc"
    }
}

#include "GrepWinArgs.inc"
#include "GrepWinMode.inc"
static int modulePathCalls;
#if GREP_MODULE_TEXT
static std::wstring grepModulePath = L"C:\\Notepad3\\Notepad3.exe";
static bool grepModuleMissing;
static bool TestGrepModulePathText(std::wstring& output) {
    ++modulePathCalls;
    if (grepModuleMissing) { return false; }
    output = grepModulePath;
    return true;
}
#define Path_GetModuleFilePathText TestGrepModulePathText
#else
static void TestGrepModulePath(HPATHL path) {
    ++modulePathCalls;
    if (path) { Path_Reset(path, L"C:\\Notepad3\\Notepad3.exe"); }
}
#define Path_GetModuleFilePath TestGrepModulePath
#endif
#include "GrepWinHelpers.inc"
static DWORD InfoBoxLastError(LPCWSTR, DWORD);
static std::wstring languageSetting;
static std::wstring writtenLanguage;
static bool languageSettingPresent;
static int languageDeletes, languageWrites, languageResets;
static size_t TestLanguageGet(LPCWSTR, LPCWSTR, LPCWSTR fallback, LPWSTR output, size_t count) {
    LPCWSTR const value = languageSettingPresent ? languageSetting.c_str() : fallback;
    size_t const length = wcslen(value);
    size_t copied = length < count - 1 ? length : count - 1;
    if (copied && value[copied - 1] >= 0xD800 && value[copied - 1] <= 0xDBFF) { --copied; }
    memcpy(output, value, copied * sizeof(WCHAR));
    output[copied] = L'\0';
    return copied;
}
static bool TestLanguageDelete(LPCWSTR, LPCWSTR, bool) { ++languageDeletes; return true; }
static bool TestLanguageSet(LPCWSTR, LPCWSTR, LPCWSTR value) { ++languageWrites; writtenLanguage = value; return true; }
static bool TestLanguageReset() { ++languageResets; return true; }
static struct { LPCWSTR localename; } grepWinLangFileName[] = { { L"de-DE" } }, grepWinLangFileNamePortableApps[] = { { L"de-DE" } };
#define IniSectionGetString TestLanguageGet
#define IniSectionDelete TestLanguageDelete
#define IniSectionSetString TestLanguageSet
#define ResetIniFileCache TestLanguageReset
#if GREP_LANGUAGE_TEXT
#include "GrepWinLanguage.inc"
static DWORD TestGrepLanguage(bool known, bool portable) {
    return _UpdateGrepWinLanguage(L"global", known ? L"de-DE" : nullptr, L"C:\\grepWin", portable);
}
static bool TestGrepLanguageCaller(bool known, bool portable) {
#if !DIALOG_PATH_TEXT
    HPATHL hGrepWinIniPath = nullptr;
#endif
    LPCWSTR const globalSection = L"global";
    std::wstring const grepWinDir = L"C:\\grepWin";
    bool const bIsPortableApps = portable;
    int const lngIdx = known ? 0 : -1;
    bool continued = false;
    [&]() {
#include "GrepWinLanguageCall.inc"
        continued = true;
    }();
    return continued;
}
#else
static DWORD TestGrepLanguage(bool known, bool portable) {
    int const previousErrors = toolErrors;
    HPATHL hGrepWinIniPath = nullptr;
    LPCWSTR const globalSection = L"global";
    std::wstring const grepWinDir = L"C:\\grepWin";
    bool const bIsPortableApps = portable;
    int const lngIdx = known ? 0 : -1;
    [&]() {
#include "GrepWinLanguage.inc"
        Path_Release(hLngFilePath);
    }();
    return toolErrors == previousErrors ? ERROR_SUCCESS : toolError;
}
#endif
#undef ResetIniFileCache
#undef IniSectionGetString
#undef IniSectionDelete
#undef IniSectionSetString
static bool TestGrepEditorModule(std::wstring& result) {
#include "GrepWinEditorModule.inc"
    if (editorReady) { result.swap(editorcmd); }
    return editorReady;
}
#undef Path_GetModuleFilePath
#undef Path_GetModuleFilePathText
static bool TestGrepOptions(std::wstring& options) {
    bool optionsReady = true;
#include "GrepWinOptions.inc"
    return optionsReady;
}
static bool grepIniExists;
#if DIALOG_PATH_TEXT
static DWORD TestGrepIniAttributes(LPCWSTR) { return grepIniExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES; }
#define Path_GetFileAttributesPath TestGrepIniAttributes
#else
static bool TestGrepIniExists(HPATHL) { return grepIniExists; }
#define Path_IsExistingFile TestGrepIniExists
#endif
static int TestGrepInfoBox(UINT, LPCWSTR, UINT) { return 0; }
#define InfoBoxLng TestGrepInfoBox
#define IDS_MUI_ERR_GREPWIN_PORTAPPS 4
#define IDS_MUI_ERR_GREPWIN 5
static void TestGrepLaunch(bool optionsReady, bool failSearchAllocation = false) {
    HWND hwnd = nullptr;
    bool bIsPortableApps = false;
    LPCWSTR searchPattern = L"pattern";
    std::wstring options = L"/custom";
#if DIALOG_PATH_TEXT
    static const std::wstring grepWinIniPath = L"C:\\grepWin\\grepwin.ini";
#else
    HPATHL hGrepWinIniPath = Path_Allocate(L"C:\\grepWin\\grepwin.ini");
#endif
#if GREP_EXE_TEXT
    static const std::wstring exe = L"C:\\grepWin\\grepWin.exe";
#else
    HPATHL hExeFilePath = Path_Allocate(L"C:\\grepWin\\grepWin.exe");
#endif
#if GREP_DIRECTORY_TEXT
    static const std::wstring grepWinDir = L"C:\\grepWin";
#else
    HPATHL hGrepWinDir = Path_Allocate(L"C:\\grepWin");
#endif
    if (failSearchAllocation) { failAllocationAt = 1; }
#include "GrepWinLaunch.inc"
#if !DIALOG_PATH_TEXT
    Path_Release(hGrepWinIniPath);
#endif
#if !GREP_EXE_TEXT
    Path_Release(hExeFilePath);
#endif
#if !GREP_DIRECTORY_TEXT
    Path_Release(hGrepWinDir);
#endif
}
#undef Path_IsExistingFile
#undef Path_GetFileAttributesPath
#undef InfoBoxLng
static std::wstring TestGrepArguments(bool bIsPortableApps, bool iniExists, LPCWSTR searchPattern) {
    std::wstring result;
    if (!_PrepareGrepWinArguments(bIsPortableApps, iniExists, L"/custom", searchPattern,
            L"C:\\grepWin\\grepwin.ini", L"C:\\Search Folder", result)) {
        std::abort();
    }
    return result;
}

static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++toolErrors; toolError = error; return error; }
static int InfoBoxLng(UINT, LPCWSTR, UINT, ...) { ++browserWarnings; return IDCANCEL; }
#include "BackupFolderMode.inc"
#if HAS_BACKUP_DIRECTORY_TEXT
static DWORD folderBrowseResult;
static int folderBrowseCalls;
static std::wstring folderBrowseInitial;
static DWORD TestBrowseDirectoryText(HWND, LPCWSTR, std::wstring& directory)
{
    ++folderBrowseCalls;
    folderBrowseInitial = directory;
    if (folderBrowseResult == ERROR_SUCCESS) { directory = L"D:\\chosen"; }
    return folderBrowseResult;
}
#define IDS_MUI_FAVORITES 6
#define IDS_MUI_LOADFILE 7
#define Path_BrowseDirectoryText TestBrowseDirectoryText
#include "BackupFolder.inc"
#undef Path_BrowseDirectoryText
#endif
static bool IsYesOkay(INT_PTR answer) { return LOWORD(answer) == IDOK || LOWORD(answer) == IDYES; }
static void TestSendWMCommand(HWND, int) { ++exploreCommands; }
#undef SendWMCommand
#define SendWMCommand TestSendWMCommand
static DWORD TestAdminSearchPath(LPCWSTR, LPCWSTR, LPCWSTR, DWORD capacity, LPWSTR output, LPWSTR*) {
    ++adminSearchCalls;
    if (adminSearchMode == 1) { return 0; }
    if (adminSearchMode == 2) { return capacity + 1; }
    StringCchCopyW(output, capacity, L"C:\\Tools\\admin.exe");
    return static_cast<DWORD>(wcslen(output));
}
#define IDS_MUI_ERR_BROWSE 6
#define IDS_MUI_ERR_ADMINEXE 7
#define IDM_FILE_EXPLORE_DIR 8
#define SearchPathW TestAdminSearchPath
#include "FileBrowserMode.inc"
#if DIALOG_PATH_TEXT
static DWORD TestBrowserAttributes(LPCWSTR path) {
    if (!browserExistsOverride) { return Path_GetFileAttributesPath(path); }
    browserCandidate = path;
    return browserExistsResult ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
#define Path_GetFileAttributesPath TestBrowserAttributes
#include "DialogFileBrowse.inc"
#undef Path_GetFileAttributesPath
#else
static bool TestBrowserExists(HPATHL path) {
    if (!browserExistsOverride) { return Path_IsExistingFile(path); }
    browserCandidate = Path_Get(path) ? Path_Get(path) : L"";
    return browserExistsResult;
}
#define Path_IsExistingFile TestBrowserExists
#include "DialogFileBrowse.inc"
#undef Path_IsExistingFile
#endif
#include "DialogAdminExe.inc"
#undef SearchPathW
static bool TestGrepExecutableExists(HPATHL) {
    return ++grepExecutableChecks == 1 ? grepExecutableExists : grepAppdataExists;
}
#if GREP_EXE_TEXT
static DWORD TestGrepExecutableAttributes(LPCWSTR) {
    return TestGrepExecutableExists(nullptr) ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
#define Path_GetFileAttributesPath TestGrepExecutableAttributes
#endif
#define Path_IsExistingFile TestGrepExecutableExists
static void TestGrepPrepare() {
    grepExecutableChecks = 0;
    bool const armed = grepFailNewAt != 0;
    if (armed) { failNewAt = grepFailNewAt; grepFailNewAt = 0; }
#include "GrepWinPrepare.inc"
    if (armed) { grepFailUnused = failNewAt != 0; failNewAt = 0; }
#if GREP_EXE_TEXT
    grepExecutable = exe;
#else
    grepExecutable = Path_Get(hExeFilePath) ? Path_Get(hExeFilePath) : L"";
#endif
#if GREP_DIRECTORY_TEXT
    grepDirectory = grepWinDir;
#else
    grepDirectory = Path_Get(hGrepWinDir) ? Path_Get(hGrepWinDir) : L"";
#endif
    grepPreparedOptions = options;
#if !GREP_EXE_TEXT
    Path_Release(hExeFilePath);
#endif
#if !GREP_DIRECTORY_TEXT
    Path_Release(hGrepWinDir);
#endif
}
#if GREP_EXE_TEXT
static std::wstring grepIniPath;
static bool grepPortable;
#define InfoBoxLng TestGrepInfoBox
static void TestGrepIni(LPCWSTR executable) {
    std::wstring exe = executable;
    std::wstring grepWinDir(Path_DirectoryViewText(exe.c_str()));
    grepExecutableChecks = 0;
    grepIniPath.clear();
    grepPortable = false;
    bool const armed = grepFailNewAt != 0;
    if (armed) { failNewAt = grepFailNewAt; grepFailNewAt = 0; }
#include "GrepWinIni.inc"
        if (armed) { grepFailUnused = failNewAt != 0; failNewAt = 0; }
#if DIALOG_PATH_TEXT
        grepIniPath = grepWinIniPath;
        grepPortable = bIsPortableApps;
#else
        grepIniPath = Path_Get(hGrepWinIniPath);
        grepPortable = bIsPortableApps;
        Path_Release(hGrepWinIniPath);
#endif
    }
}
#undef InfoBoxLng
#undef Path_GetFileAttributesPath
#endif
#undef Path_IsExistingFile

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.ModuleDirectory = L"C:\\Notepad3";
    Paths.WorkingDirectory = L"C:\\Work";
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
#if HAS_BACKUP_DIRECTORY_TEXT
    folderBrowseResult = ERROR_SUCCESS;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 1 && folderBrowseInitial == L"C:\\Work" && browserWarnings == 1 && toolErrors == 0);
    CHECK(Paths.WorkingDirectory == L"C:\\Work");
    folderBrowseResult = ERROR_CANCELLED;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 2 && browserWarnings == 1 && toolErrors == 0);
    folderBrowseResult = ERROR_ACCESS_DENIED;
    TestBackupFolder(nullptr);
    CHECK(folderBrowseCalls == 3 && toolErrors == 1 && toolError == ERROR_ACCESS_DENIED);
    Paths.WorkingDirectory = L"C:\\working-directory-long-enough-to-allocate";
    failNewAt = 1;
    TestBackupFolder(nullptr);
    CHECK(!failNewAt && folderBrowseCalls == 3 && toolErrors == 2 && toolError == ERROR_OUTOFMEMORY);
    Paths.WorkingDirectory = L"C:\\Work";
    browserWarnings = toolErrors = 0;
#endif
    shellSuccess = true;
    Settings2.FileBrowserPath = L"\"C:\\Tools\\browser.exe\" /flag";
    DialogFileBrowse(nullptr);
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\browser.exe");
    CHECK(launchedArguments == L"/flag \"C:\\Docs\\current file.txt\"" && toolErrors == 0);
    Paths.CurrentFile = L"\"already quoted";
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"already quoted");
    Paths.CurrentFile = L"C:\\plain.txt";
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"C:\\plain.txt\"");
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
    changeCurrentDuringShell = true;
    DialogFileBrowse(nullptr);
    CHECK(launchedArguments == L"/flag \"C:\\Docs\\current file.txt\"");
    changeCurrentDuringShell = false;
    Paths.CurrentFile = L"C:\\Docs\\current file.txt";
    launches = 1;
    Settings2.FileBrowserPath = L"explorer.exe";
    DialogFileBrowse(nullptr);
    CHECK(exploreCommands == 1 && launches == 1);
    Settings2.FileBrowserPath.clear();
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && launchedFile == L"minipath.exe");
    Settings2.FileBrowserPath.assign(PATHLONG_MAX_CCH, L'x');
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_INSUFFICIENT_BUFFER);
    Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe";
#if FILE_BROWSER_TEXT
    Settings2.FileBrowserPath = L"browser.exe";
    bool browserReachedEnd = false;
    for (int failure = 1; failure <= 32 && !browserReachedEnd; ++failure) {
        failNewAt = failure;
        DialogFileBrowse(nullptr);
        browserReachedEnd = failNewAt != 0;
        failNewAt = 0;
        CHECK(browserReachedEnd ? launches == 3 : launches == 2 && toolError == ERROR_OUTOFMEMORY);
    }
    CHECK(browserReachedEnd);
    launches = 2;
#else
    failAllocationAt = 1;
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_OUTOFMEMORY && !failAllocationAt);
#endif
    Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe";
    failNewAt = 1;
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_OUTOFMEMORY && !failNewAt);
    failLength = true;
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_INSUFFICIENT_BUFFER && !failLength);
    Settings2.FileBrowserPath = L"C:\\Tools\\browser.exe " + std::wstring(PATHLONG_MAX_CCH - 26, L'x');
    DialogFileBrowse(nullptr);
    CHECK(launches == 2 && toolError == ERROR_INSUFFICIENT_BUFFER);
    int const browserStart = launches;
    browserExistsOverride = true;
    browserExistsResult = false;
    Settings2.FileBrowserPath = L"folder\\..\\browser.exe /arg";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 1 && launchedFile == L"folder\\..\\browser.exe");
    CHECK(browserCandidate == L"C:\\Notepad3\\browser.exe" && launchedArguments == L"/arg \"C:\\Docs\\current file.txt\"");
    browserExistsResult = true;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 2 && launchedFile == L"C:\\Notepad3\\browser.exe");
    CHECK(SetEnvironmentVariableW(L"NP3_BROWSER_TEST", L"D:\\Program Files"));
    Settings2.FileBrowserPath = L"\"%NP3_BROWSER_TEST%\\browser.exe\" /env";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 3 && launchedFile == L"D:\\Program Files\\browser.exe");
    CHECK(launchedArguments == L"/env \"C:\\Docs\\current file.txt\"");
    CHECK(SetEnvironmentVariableW(L"NP3_BROWSER_TEST", nullptr));
    failExpansionAt = 1;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 3 && toolError == ERROR_INVALID_DATA && !failExpansionAt);
    browserKnownFolder = true;
    Settings2.FileBrowserPath = L"%CSIDL:DESKTOP%\\browser.exe";
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 4 && launchedFile == L"D:\\Desktop\\browser.exe");
    failKnownFolder = true;
    DialogFileBrowse(nullptr);
    CHECK(launches == browserStart + 4 && toolError == ERROR_INVALID_DATA);
    failKnownFolder = browserKnownFolder = false;
    browserExistsOverride = false;
    launches = toolErrors = 0;
    Settings2.AdministrationTool = L"admin.exe";
    DialogAdminExe(nullptr, true);
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\admin.exe" && adminSearchCalls == 1);
    adminSearchMode = 2;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 1 && toolError == ERROR_INSUFFICIENT_BUFFER);
    adminSearchMode = 1;
    DialogAdminExe(nullptr, true);
    CHECK(launches == 2 && launchedFile.find(L"admin.exe") != std::wstring::npos);
    bool adminReachedEnd = false;
    for (int failure = 1; failure <= 32 && !adminReachedEnd; ++failure) {
        failNewAt = failure;
        DialogAdminExe(nullptr, true);
        adminReachedEnd = failNewAt != 0;
        failNewAt = 0;
        CHECK(adminReachedEnd ? launches == 3 : launches == 2 && toolError == ERROR_OUTOFMEMORY);
    }
    CHECK(adminReachedEnd);
    launches = 2;
    int const searchesBefore = adminSearchCalls;
    DialogAdminExe(nullptr, false);
    CHECK(launches == 3 && adminSearchCalls == searchesBefore);
    Settings2.AdministrationTool.clear();
    DialogAdminExe(nullptr, true);
    CHECK(launches == 3);
    adminSearchMode = 0;
    Settings2.GrepWinPath = L"\"C:\\Tools\\grepWin.exe\" /custom";
    grepExecutableExists = true;
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\Tools\\grepWin.exe" && grepDirectory == L"C:\\Tools" && grepPreparedOptions == L"/custom");
    Settings2.GrepWinPath.clear();
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\Notepad3\\grepWin\\grepWin.exe" && grepDirectory == L"C:\\Notepad3\\grepWin");
    Settings2.GrepWinPath = L"C:\\grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\grepWin.exe" && grepDirectory == L"C:\\");
    Settings2.GrepWinPath = L"grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"grepWin.exe" && grepDirectory == L"grepWin.exe");
    Settings2.GrepWinPath = L"\\\\server\\share\\grepWin.exe";
    TestGrepPrepare();
    CHECK(grepExecutable == L"\\\\server\\share\\grepWin.exe" && grepDirectory == L"\\\\server\\share");
    Settings2.GrepWinPath = L"C:\\missing\\grepWin.exe /custom";
    grepExecutableExists = false;
    browserKnownFolder = true;
    grepAppdataExists = true;
    TestGrepPrepare();
    CHECK(grepExecutable == L"D:\\Desktop\\Rizonesoft\\Notepad3\\grepWin\\grepWin.exe");
    CHECK(grepDirectory == L"D:\\Desktop\\Rizonesoft\\Notepad3\\grepWin" && grepPreparedOptions == L"/custom");
    grepAppdataExists = false;
    TestGrepPrepare();
    CHECK(grepExecutable == L"C:\\missing\\grepWin.exe" && grepPreparedOptions == L"/custom");
    browserKnownFolder = false;
    grepExecutableExists = true;
    Settings2.GrepWinPath.assign(PATHLONG_MAX_CCH, L'x');
    toolErrors = 0;
    TestGrepPrepare();
    CHECK(toolErrors == 1 && toolError == ERROR_INSUFFICIENT_BUFFER);
#if GREP_EXE_TEXT
    Settings2.GrepWinPath.clear();
    bool grepDefaultReachedEnd = false;
    for (int failure = 1; failure <= 32 && !grepDefaultReachedEnd; ++failure) {
        toolErrors = 0;
        grepFailNewAt = failure;
        grepFailUnused = false;
        TestGrepPrepare();
        grepDefaultReachedEnd = grepFailUnused;
        CHECK(grepDefaultReachedEnd ? toolErrors == 0 : toolErrors == 1 && toolError == ERROR_OUTOFMEMORY);
    }
    CHECK(grepDefaultReachedEnd);
    Settings2.GrepWinPath = L"C:\\a-directory-long-enough-to-allocate\\grepWin.exe";
    for (int failure = 1; failure <= 3; ++failure) {
        toolErrors = 0;
        failNewAt = failure;
        TestGrepPrepare();
        CHECK(toolErrors == 1 && toolError == ERROR_OUTOFMEMORY && !failNewAt);
    }
    for (int failure = 1; failure <= 3; ++failure) {
        toolErrors = 0;
        failLengthAt = failure;
        TestGrepPrepare();
        CHECK(toolErrors == 1 && toolError == static_cast<DWORD>(failure <= 2 ? ERROR_INSUFFICIENT_BUFFER : ERROR_OUTOFMEMORY) && !failLengthAt);
    }
    toolErrors = 0;
    grepExecutableExists = false;
    failKnownFolder = true;
    TestGrepPrepare();
    CHECK(toolErrors == 1 && toolError == ERROR_OUTOFMEMORY);
    failKnownFolder = false;
    browserKnownFolder = true;
    bool grepFolderReachedEnd = false;
    for (int failure = 1; failure <= 32 && !grepFolderReachedEnd; ++failure) {
        toolErrors = 0;
        grepFailNewAt = failure;
        grepFailUnused = false;
        TestGrepPrepare();
        grepFolderReachedEnd = grepFailUnused;
        CHECK(grepFolderReachedEnd ? toolErrors == 0 : toolErrors == 1 && toolError == ERROR_OUTOFMEMORY);
    }
    CHECK(grepFolderReachedEnd);
    browserKnownFolder = false;
    grepExecutableExists = true;
    TestGrepIni(L"C:\\grepWin\\grepWin.exe");
    CHECK(!grepPortable && grepIniPath == L"C:\\grepWin\\grepwin.ini");
    TestGrepIni(L"C:\\Apps\\GREPWINPORTABLE.EXE");
    CHECK(grepPortable && grepIniPath == L"C:\\Apps\\Data\\settings\\grepwin.ini");
    TestGrepIni(L"grepWin.exe");
    CHECK(!grepPortable && grepIniPath == L"grepWin.exe\\grepwin.ini");
    bool grepIniReachedEnd = false;
    for (int failure = 1; failure <= 32 && !grepIniReachedEnd; ++failure) {
        toolErrors = 0;
        grepFailNewAt = failure;
        grepFailUnused = false;
        TestGrepIni(L"C:\\grepWin\\grepWin.exe");
        grepIniReachedEnd = grepFailUnused;
        CHECK(grepIniReachedEnd ? toolErrors == 0 : toolErrors == 1 && toolError == ERROR_OUTOFMEMORY);
    }
    CHECK(grepIniReachedEnd);
#else
    Settings2.GrepWinPath = L"C:\\missing\\grepWin.exe /custom";
    failAllocationAt = 1;
    TestGrepPrepare();
    CHECK(toolErrors == 2 && toolError == ERROR_OUTOFMEMORY && !failAllocationAt);
    failAllocationAt = 2;
    TestGrepPrepare();
    CHECK(toolErrors == 3 && toolError == ERROR_OUTOFMEMORY && !failAllocationAt);
#if GREP_DIRECTORY_TEXT
    Settings2.GrepWinPath = L"C:\\a-directory-long-enough-to-allocate\\grepWin.exe";
    failNewAt = 2;
    TestGrepPrepare();
    CHECK(toolErrors == 4 && toolError == ERROR_OUTOFMEMORY && !failNewAt);
    failLengthAt = 2;
    TestGrepPrepare();
    CHECK(toolErrors == 5 && toolError == ERROR_OUTOFMEMORY && !failLengthAt);
#else
    for (int failure = 3; failure <= 4; ++failure) {
        failAllocationAt = failure;
        TestGrepPrepare();
        CHECK(toolError == ERROR_OUTOFMEMORY && !failAllocationAt);
    }
#endif
    grepExecutableExists = false;
    failKnownFolder = true;
    TestGrepPrepare();
    CHECK(toolErrors == 6 && toolError == ERROR_OUTOFMEMORY);
    failKnownFolder = false;
#endif
    Paths.CurrentFile.clear();
    launches = browserWarnings = toolErrors = 0;
#if DIALOG_PATH_TEXT
    std::wstring language = L"language.ini";
    CHECK(_PrepareGrepWinLanguagePath(language, L"C:\\grepWin", false) && language == L"C:\\grepWin\\language.ini");
    language = L"language.ini";
    CHECK(_PrepareGrepWinLanguagePath(language, L"C:\\grepWin", true) && language == L"C:\\grepWin\\App\\GrepWin\\language.ini");
    language = L"language.ini";
    // After the base copy, PathLib catches every failure and leaves language unchanged.
    for (int failure = 2;; ++failure) {
        failNewAt = failure;
        bool const prepared = _PrepareGrepWinLanguagePath(language, L"C:\\grepWin", true);
        bool const reachedEnd = failNewAt != 0;
        failNewAt = 0;
        if (reachedEnd) {
            CHECK(prepared);
            language = L"language.ini";
            break;
        }
        CHECK(!prepared && language == L"language.ini");
    }
    failNewAt = 1;
    try {
        _PrepareGrepWinLanguagePath(language, L"C:\\a-directory-long-enough-to-allocate", true);
        CHECK(false);
    }
    catch (const std::bad_alloc&) {
        CHECK(!failNewAt && language == L"language.ini");
    }
    CHECK(!_PrepareGrepWinLanguagePath(language, nullptr, false) && language == L"language.ini");
#else
    HPATHL language = Path_Allocate(L"language.ini");
    HPATHL languageDir = Path_Allocate(L"C:\\grepWin");
#if GREP_DIRECTORY_TEXT
    CHECK(_PrepareGrepWinLanguagePath(language, Path_Get(languageDir), false));
#else
    CHECK(_PrepareGrepWinLanguagePath(language, languageDir, false));
#endif
    CHECK(wcscmp(Path_Get(language), L"C:\\grepWin\\language.ini") == 0);
    Path_Reset(language, L"language.ini");
#if GREP_DIRECTORY_TEXT
    CHECK(_PrepareGrepWinLanguagePath(language, Path_Get(languageDir), true));
#else
    CHECK(_PrepareGrepWinLanguagePath(language, languageDir, true));
#endif
    CHECK(wcscmp(Path_Get(language), L"C:\\grepWin\\App\\GrepWin\\language.ini") == 0);
    Path_Reset(language, L"language.ini");
    failAllocationAt = 1;
#if GREP_DIRECTORY_TEXT
    CHECK(!_PrepareGrepWinLanguagePath(language, Path_Get(languageDir), true) && !failAllocationAt);
#else
    CHECK(!_PrepareGrepWinLanguagePath(language, languageDir, true) && !failAllocationAt);
#endif
    CHECK(wcscmp(Path_Get(language), L"language.ini") == 0);
    Path_Release(language);
    Path_Release(languageDir);
#endif
    languageSettingPresent = false;
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(true, false) == ERROR_SUCCESS);
    CHECK(languageWrites == 1 && writtenLanguage == L"C:\\grepWin\\de-DE" && languageDeletes == 0);
    languageSettingPresent = true;
    languageSetting = L"language.ini";
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(true, true) == ERROR_SUCCESS);
    CHECK(languageWrites == 1 && writtenLanguage == L"C:\\grepWin\\App\\GrepWin\\language.ini" && languageDeletes == 0);
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageWrites == 0 && languageDeletes == 0);
    languageSetting.clear();
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageDeletes == 1 && languageWrites == 0);
    languageDeletes = 0;
    CHECK(TestGrepLanguage(true, false) == ERROR_SUCCESS && languageDeletes == 1 && languageWrites == 0);
#if GREP_LANGUAGE_TEXT
    languageSetting.assign(PATHLONG_MAX_CCH - 2, L'x');
    languageWrites = languageDeletes = 0;
    CHECK(TestGrepLanguage(false, false) == ERROR_SUCCESS && languageWrites == 0 && languageDeletes == 0);
    languageSetting.push_back(L'x');
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    languageSetting.push_back(static_cast<WCHAR>(0xD800));
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    languageSetting.assign(PATHLONG_MAX_CCH + 10, L'x');
    languageSetting[PATHLONG_MAX_CCH - 1] = static_cast<WCHAR>(0xD800);
    CHECK(TestGrepLanguage(false, false) == ERROR_INSUFFICIENT_BUFFER);
    CHECK(languageWrites == 0 && languageDeletes == 0);
    CHECK(!TestGrepLanguageCaller(false, false));
    CHECK(toolErrors == 1 && toolError == ERROR_INSUFFICIENT_BUFFER && languageResets == 1);
    languageSetting = L"language.ini";
    failLength = true;
    CHECK(TestGrepLanguage(true, false) == ERROR_OUTOFMEMORY && !failLength);
    CHECK(languageWrites == 0 && languageDeletes == 0);
    // The last failure can land in the write fake, after it counted the write.
    for (int failure = 1;; ++failure) {
        failNewAt = failure;
        DWORD const result = TestGrepLanguage(true, false);
        bool const reachedEnd = failNewAt != 0;
        failNewAt = 0;
        if (reachedEnd) {
            CHECK(result == ERROR_SUCCESS && failure > 2);
            break;
        }
        CHECK(result == ERROR_OUTOFMEMORY);
    }
    languageWrites = 0;
    CHECK(TestGrepLanguageCaller(true, false) && languageWrites == 1);
    toolErrors = 0;
#endif
    std::wstring editorcmd = L"previous";
    std::wstring longModule(400, L'a');
#if GREP_MODULE_TEXT
    grepModulePath = longModule;
    CHECK(_PrepareGrepWinEditorCommand(editorcmd));
    CHECK(editorcmd == longModule + L" /g %line% - %path%");
    for (int failure = 1; failure <= 2; ++failure) {
        editorcmd = L"previous";
        failNewAt = failure;
        CHECK(!_PrepareGrepWinEditorCommand(editorcmd) && !failNewAt && editorcmd == L"previous");
    }
    failLength = true;
    CHECK(!_PrepareGrepWinEditorCommand(editorcmd) && !failLength && editorcmd == L"previous");
    grepModuleMissing = true;
    CHECK(!_PrepareGrepWinEditorCommand(editorcmd) && editorcmd == L"previous");
    grepModuleMissing = false;
    grepModulePath = L"C:\\Notepad3\\Notepad3.exe";
    modulePathCalls = 0;
    CHECK(TestGrepEditorModule(editorcmd) && modulePathCalls == 1 &&
          editorcmd == L"C:\\Notepad3\\Notepad3.exe /g %line% - %path%");
    grepModuleMissing = true;
    CHECK(!TestGrepEditorModule(editorcmd) && modulePathCalls == 2 &&
          editorcmd == L"C:\\Notepad3\\Notepad3.exe /g %line% - %path%");
    grepModuleMissing = false;
#else
    CHECK(_PrepareGrepWinEditorCommand(longModule.c_str(), editorcmd));
    CHECK(editorcmd == longModule + L" /g %line% - %path%");
    editorcmd = L"previous";
    failNewAt = 1;
    CHECK(!_PrepareGrepWinEditorCommand(longModule.c_str(), editorcmd) && !failNewAt && editorcmd == L"previous");
    CHECK(!_PrepareGrepWinEditorCommand(nullptr, editorcmd) && editorcmd == L"previous");
    CHECK(TestGrepEditorModule(editorcmd) && modulePathCalls == 1 &&
          editorcmd == L"C:\\Notepad3\\Notepad3.exe /g %line% - %path%");
    failAllocationAt = 1;
    CHECK(!TestGrepEditorModule(editorcmd) && !failAllocationAt && modulePathCalls == 1);
#endif
    CHECK(TestGrepArguments(false, true, L"ignored") == L"/portable /content /custom /searchini:\"C:\\grepWin\\grepwin.ini\" /name:\"np3cmds\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(false, false, L"a\"b\\") == L"/portable /content /custom /searchfor:\"a\\\"b\\\\\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, true, L"a\"b\\") == L"/content /custom /searchfor:\"a\\\"b\\\\\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, false, L"") == L"/content /custom /searchfor:\"\" /searchpath:\"C:\\Search Folder\"");
    CHECK(TestGrepArguments(true, false, nullptr) == TestGrepArguments(true, false, L""));
    for (LPCWSTR pattern : { L"", L"space and \"quotes\"", L"C:\\folder\\", L"before\\\"after",
                             L"plain", L"\\", L"\\\\\"", L"\\a\\", L"\"\"\\\\", L"\u03a9\U0001f600" }) {
        std::wstring const arguments = TestGrepArguments(true, false, pattern);
        std::wstring const command = L"runner " + arguments;
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(command.c_str(), &argc);
        CHECK(argv && argc == 5);
        if (argv) {
            if (argc == 5) { CHECK(std::wstring(argv[3]) == std::wstring(L"/searchfor:") + pattern); }
            LocalFree(argv);
        }
    }
    std::wstring failedArgs = L"unchanged";
    failNewAt = 1;
    CHECK(!_PrepareGrepWinArguments(true, false, L"options", L"search", L"ini", L"directory", failedArgs));
    CHECK(!failNewAt && failedArgs == L"unchanged");
    failLength = true;
    CHECK(!_PrepareGrepWinArguments(true, false, L"options", L"search", L"ini", L"directory", failedArgs));
    CHECK(!failLength && failedArgs == L"unchanged");
    std::wstring grepOptions = L"/custom";
    CHECK(TestGrepOptions(grepOptions));
    CHECK(grepOptions == L"/custom /i:yes /n:no /wholewords:no /regex:no");
    grepOptions.assign(100, L'x');
    grepOptions.shrink_to_fit();
    failNewAt = 1;
    CHECK(!TestGrepOptions(grepOptions) && !failNewAt && grepOptions.empty());
    Paths.WorkingDirectory = L"C:\\Search Folder";
    launches = diagnostics = 0;
    TestGrepLaunch(false);
    CHECK(launches == 0 && toolErrors == 1);
    toolErrors = 0;
    launches = diagnostics = 0;
    shellSuccess = true;
    TestGrepLaunch(true);
    CHECK(launches == 1 && toolErrors == 0);
    CHECK(launchedFile == L"C:\\grepWin\\grepWin.exe");
    CHECK(!launchedDirectoryNull && launchedDirectory == L"C:\\grepWin");
    CHECK(launchedArguments.find(L"/searchpath:\"C:\\Search Folder\"") != std::wstring::npos);
    Paths.CurrentFile = L"D:\\current folder\\file.txt";
    launches = toolErrors = 0;
    TestGrepLaunch(true);
    CHECK(launches == 1 && toolErrors == 0);
    CHECK(launchedArguments.find(L"/searchpath:\"D:\\current folder\"") != std::wstring::npos);
    Paths.CurrentFile = L"D:\\file.txt";
    TestGrepLaunch(true);
    CHECK(launchedArguments.find(L"/searchpath:\"D:\\\"") != std::wstring::npos);
    {
        std::wstring const command = L"runner " + launchedArguments;
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(command.c_str(), &argc);
        CHECK(argv && argc == 6);
        if (argv) {
            if (argc == 6) { CHECK(std::wstring(argv[5]) == L"/searchpath:D:\""); }
            LocalFree(argv);
        }
    }
    Paths.CurrentFile = L"file.txt";
    TestGrepLaunch(true);
    CHECK(launchedArguments.find(L"/searchpath:\"file.txt\"") != std::wstring::npos);
    Paths.CurrentFile.clear();
    Paths.WorkingDirectory.clear();
    TestGrepLaunch(true);
    CHECK(launchedArguments.find(L"/searchpath:\"\"") != std::wstring::npos);
    Paths.WorkingDirectory.assign(L"C:\\dir\0ignored", 14);
    TestGrepLaunch(true);
    CHECK(launchedArguments.find(L"/searchpath:\"C:\\dir\"") != std::wstring::npos);
    Paths.WorkingDirectory = L"C:\\Search Folder";
    launches = toolErrors = 0;
    TestGrepLaunch(true, true);
    CHECK(failAllocationAt && launches == 1 && toolErrors == 0);
    failAllocationAt = 0;
    launches = diagnostics = 0;
    toolErrors = 0;
    failNewAt = 1;
    TestGrepLaunch(true);
    CHECK(!failNewAt && launches == 0 && toolErrors == 1);
    browseSuccess = true;
    browseSelected = L"C:\\Program Files\\chosen.exe";
    runCommand = L"\"C:\\Old Folder\\old.exe\" /argument";
    BrowseRunCommand();
    CHECK(browses == 1 && browseInitial == L"C:\\Old Folder\\old.exe");
    CHECK(runCommand == L"\"C:\\Program Files\\chosen.exe\" /argument");
    browseSuccess = false;
    runCommand = L"notepad.exe /unchanged";
    BrowseRunCommand();
    CHECK(browses == 2 && runCommand == L"notepad.exe /unchanged");
    browseSuccess = true;
    SetEnvironmentVariableW(L"NP3_RUN_BROWSE", L"C:\\Tools");
    runCommand = L"%NP3_RUN_BROWSE%\\old.exe /test";
    BrowseRunCommand();
    CHECK(browseInitial == L"C:\\Tools\\old.exe" && runCommand == L"\"C:\\Program Files\\chosen.exe\" /test");
    SetEnvironmentVariableW(L"NP3_RUN_BROWSE", nullptr);
    runCommand = L"%CSIDL:DESKTOP%\\old.exe /test";
    BrowseRunCommand();
    CHECK(browseInitial == L"%CSIDL:DESKTOP%\\old.exe");

#if STANDARD_RUN_BROWSE
    runCommand = L"notepad.exe /test";
    for (int failure = 1; failure <= 2; ++failure) {
        int const previousBrowses = browses;
        int const previousDiagnostics = diagnostics;
        failExpansionAt = failure;
        BrowseRunCommand();
        CHECK(!failExpansionAt && browses == previousBrowses && diagnostics == previousDiagnostics + 1);
        CHECK(runCommand == L"notepad.exe /test");
    }
#if RUN_BROWSE_TEXT_DIALOG
    {
        int const previousBrowses = browses;
        failAllocationAt = 1;
        BrowseRunCommand();
        CHECK(failAllocationAt == 1 && browses == previousBrowses + 1);
        failAllocationAt = 0;
        runCommand = L"notepad.exe /test";
    }
#else
    for (int failure = 1; failure <= 2; ++failure) {
        int const previousBrowses = browses;
        int const previousDiagnostics = diagnostics;
        failAllocationAt = failure;
        BrowseRunCommand();
        CHECK(!failAllocationAt && browses == previousBrowses && diagnostics == previousDiagnostics + 1);
        CHECK(runCommand == L"notepad.exe /test");
    }
#endif
    int previousBrowses = browses;
    int previousDiagnostics = diagnostics;
    failNewAt = 1;
    BrowseRunCommand();
    CHECK(!failNewAt && browses == previousBrowses && diagnostics == previousDiagnostics + 1);
    CHECK(runCommand == L"notepad.exe /test");
    previousDiagnostics = diagnostics;
    failLength = true;
    BrowseRunCommand();
    CHECK(!failLength && browses == previousBrowses && diagnostics == previousDiagnostics + 1);
    previousDiagnostics = diagnostics;
    failFilter = true;
    BrowseRunCommand();
    failFilter = false;
    CHECK(browses == previousBrowses && diagnostics == previousDiagnostics + 1);

    runCommand.assign(CMDLN_LENGTH_LIMIT + 1, L'x');
    previousDiagnostics = diagnostics;
    BrowseRunCommand();
    CHECK(browses == previousBrowses && diagnostics == previousDiagnostics + 1);
    CHECK(runCommand.size() == CMDLN_LENGTH_LIMIT + 1);
    runCommand = L"old.exe " + std::wstring(CMDLN_LENGTH_LIMIT - 8, L'x');
    std::wstring const original = runCommand;
    previousDiagnostics = diagnostics;
    BrowseRunCommand();
    CHECK(browses == previousBrowses + 1 && diagnostics == previousDiagnostics + 1 && runCommand == original);
    previousBrowses = browses;
    previousDiagnostics = diagnostics;
    runCommand = L"notepad.exe /test";
    failSetText = true;
    BrowseRunCommand();
    failSetText = false;
    CHECK(browses == previousBrowses + 1 && diagnostics == previousDiagnostics + 1 && runCommand == L"notepad.exe /test");
#endif

    refocused = 0;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    shellSuccess = true;
    runCommand = L"notepad.exe /a";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && refocused == 0);
    CHECK(launchedFile == L"notepad.exe" && launchedArguments == L"/a" && launchedDirectory == L"C:\\Work");
    CHECK(launchedMask == SEE_MASK_DEFAULT);

    launches = closed = refocused = 0;
    shellSuccess = false;
    runCommand = L"notepad.exe /a";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 0 && refocused == 1);

    launches = closed = refocused = 0;
    runCommand = L"Notepad3 /test";
    ExecuteRunCommand();
#if STANDARD_RUN_EXECUTE
    CHECK(launches == 1 && closed == 0 && refocused == 1);
#else
    CHECK(launches == 1 && closed == 1 && refocused == 0);
#endif
    CHECK(launchedArguments == L"/test" && (launchedMask & SEE_MASK_NOZONECHECKS));

    launches = closed = refocused = 0;
    shellSuccess = true;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && refocused == 0);

    launches = closed = refocused = 0;
    shellSuccess = true;
    runCommand = L"\"C:\\Program Files\\app.exe\" /argument";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
#if STANDARD_RUN_EXECUTE
    CHECK(launchedFile == L"C:\\Program Files\\app.exe" && launchedArguments == L"/argument");
#else
    CHECK(launchedFile == L"C:\\Program" && launchedArguments == L"Files\\app.exe\" /argument");
#endif

    launches = closed = refocused = 0;
    SetEnvironmentVariableW(L"NP3_RUN_TEST", L"C:\\Tools");
    runCommand = L"%NP3_RUN_TEST%\\app.exe /test";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"C:\\Tools\\app.exe" && launchedArguments == L"/test");
#if STANDARD_RUN_EXECUTE
    SetEnvironmentVariableW(L"NP3_RUN_TEST", L"C:\\Program Files");
    launches = closed = refocused = 0;
    runCommand = L"\"%NP3_RUN_TEST%\\app.exe\" /argument";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"C:\\Program Files\\app.exe" && launchedArguments == L"/argument");
#endif
    SetEnvironmentVariableW(L"NP3_RUN_TEST", nullptr);

#if STANDARD_RUN_EXECUTE
    struct DirectoryCase { LPCWSTR file; LPCWSTR directory; bool isNull; };
    for (DirectoryCase const& entry : {
        DirectoryCase{ L"C:\\Work\\document.txt", L"C:\\Work", false },
        DirectoryCase{ L"C:\\document.txt", L"C:\\", false },
        DirectoryCase{ L"C:", L"C:\\", false },
        DirectoryCase{ L"1:\\document.txt", L"1:\\", false },
        DirectoryCase{ L"filename.txt", L"filename.txt", false },
        DirectoryCase{ L"\\", L"", false },
        DirectoryCase{ L"", L"", true }
    }) {
        Paths.CurrentFile = entry.file;
        launches = closed = 0;
        runCommand = L"notepad.exe";
        ExecuteRunCommand();
        CHECK(launches == 1 && closed == 1 && launchedDirectory == entry.directory && launchedDirectoryNull == entry.isNull);
    }

    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    changeCurrentDuringShell = true;
    launches = closed = 0;
    ExecuteRunCommand();
    changeCurrentDuringShell = false;
    CHECK(launches == 1 && closed == 1 && launchedDirectory == L"C:\\a-directory-long-enough-to-allocate");

    Paths.CurrentFile.clear();
    launches = closed = 0;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && launchedDirectoryNull);

    Paths.CurrentFile = L"C:\\document.txt";
    launches = closed = 0;
    runCommand = L"notepad.exe";
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1 && launchedDirectory == L"C:\\");

    for (LPCWSTR invalid : { L"\"\" /argument", L"''", L" \t " }) {
        launches = closed = diagnostics = 0;
        runCommand = invalid;
        ExecuteRunCommand();
        CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    }

    launches = closed = refocused = 0;
    runCommand = L"'notepad.exe'";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedFile == L"notepad.exe");

    launches = closed = refocused = 0;
    runCommand = L"notepad.exe /retry";
    growExpansion = true;
    ExecuteRunCommand();
    CHECK(!growExpansion && launches == 1 && launchedArguments == L"/retry");

    std::wstring longArgument(9000, L'x');
    SetEnvironmentVariableW(L"NP3_RUN_TEST", longArgument.c_str());
    launches = closed = refocused = 0;
    runCommand = L"notepad.exe %NP3_RUN_TEST%";
    ExecuteRunCommand();
    CHECK(launches == 1 && launchedArguments == longArgument);
    SetEnvironmentVariableW(L"NP3_RUN_TEST", nullptr);

    launches = closed = diagnostics = 0;
    runCommand.assign(CMDLN_LENGTH_LIMIT + 1, L'x');
    ExecuteRunCommand();
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);

    launches = closed = diagnostics = 0;
    runCommand = L"Notepad3 /test";
    Path_GetModuleFilePath(nullptr);
    failAllocationAt = 1;
    ExecuteRunCommand();
    CHECK(failAllocationAt == 0 && launches == 0 && closed == 0 && diagnostics == 1);
    launches = closed = diagnostics = 0;
    failModuleFileName = true;
    ExecuteRunCommand();
    failModuleFileName = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
#if RUN_MODULE_TEXT
    std::wstring const expectedModule = launchedFile;
    launches = closed = diagnostics = 0;
    releaseModuleDuringShell = true;
    ExecuteRunCommand();
    releaseModuleDuringShell = false;
    CHECK(launches == 1 && closed == 1 && launchedFile == expectedModule);
    launches = closed = diagnostics = 0;
    ExecuteRunCommand();
    CHECK(launches == 1 && closed == 1);
    launches = closed = diagnostics = 0;
    failNewAt = 5;
    ExecuteRunCommand();
    CHECK(failNewAt == 0 && launches == 0 && closed == 0 && diagnostics == 1);
#endif
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    runCommand = L"notepad.exe /test";
    for (int failure = 1; failure <= 5; ++failure) {
        launches = closed = diagnostics = 0;
        failNewAt = failure;
        ExecuteRunCommand();
        CHECK(failNewAt == 0 && launches == 0 && closed == 0 && diagnostics == 1);
    }
    launches = closed = diagnostics = 0;
    failLength = true;
    ExecuteRunCommand();
    CHECK(!failLength && launches == 0 && closed == 0 && diagnostics == 1);

    for (int failure = 1; failure <= 2; ++failure) {
        launches = closed = diagnostics = 0;
        failExpansionAt = failure;
        ExecuteRunCommand();
        CHECK(failExpansionAt == 0 && launches == 0 && closed == 0 && diagnostics == 1);
    }

    launches = closed = diagnostics = 0;
    runCommand = L"%CSIDL:DESKTOP%\\app.exe";
    failKnownFolder = true;
    ExecuteRunCommand();
    failKnownFolder = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);

    std::wstring unchanged = L"%CSIDL:DESKTOP%\\app.exe";
    failKnownFolder = true;
    CHECK(Path_ExpandCommandLine(unchanged) == ERROR_OUTOFMEMORY);
    failKnownFolder = false;
    CHECK(unchanged == L"%CSIDL:DESKTOP%\\app.exe");

    PWSTR desktop = nullptr;
    HRESULT const desktopResult = SHGetKnownFolderPath(FOLDERID_Desktop, KF_FLAG_NO_ALIAS, nullptr, &desktop);
    if (SUCCEEDED(desktopResult) && desktop) {
        std::wstring resolved = L"%CSIDL:DESKTOP%\\app.exe %CSIDL:DESKTOP%";
        CHECK(Path_ExpandCommandLine(resolved) == ERROR_SUCCESS);
        CHECK(resolved == std::wstring(desktop) + L"\\app.exe " + desktop);
    }
    CoTaskMemFree(desktop);

    WCHAR currentDirectory[PATHLONG_MAX_CCH];
    DWORD const directoryLength = GetCurrentDirectoryW(PATHLONG_MAX_CCH, currentDirectory);
    CHECK(directoryLength && directoryLength < PATHLONG_MAX_CCH);
    fallbackKnownFolder = true;
    std::wstring fallback = L"%CSIDL:MYDOCUMENTS%\\app.exe";
    CHECK(Path_ExpandCommandLine(fallback) == ERROR_SUCCESS);
    CHECK(fallback == std::wstring(currentDirectory) + L"\\app.exe");
    fallback = L"%CSIDL:DESKTOP%\\app.exe";
    CHECK(Path_ExpandCommandLine(fallback) == ERROR_SUCCESS);
    WCHAR module[PATHLONG_MAX_CCH];
    DWORD const moduleLength = GetModuleFileNameW(nullptr, module, PATHLONG_MAX_CCH);
    CHECK(moduleLength && moduleLength < PATHLONG_MAX_CCH);
    std::wstring moduleDirectory(module);
    moduleDirectory.resize(moduleDirectory.find_last_of(L"\\/"));
    CHECK(fallback == moduleDirectory + L"\\app.exe");

    launches = closed = diagnostics = 0;
    runCommand = L"%CSIDL:MYDOCUMENTS%\\app.exe";
    failCurrentDirectory = 1;
    ExecuteRunCommand();
    failCurrentDirectory = 0;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    launches = closed = diagnostics = 0;
    failCurrentDirectory = 2;
    failModuleFileName = true;
    ExecuteRunCommand();
    failCurrentDirectory = 0;
    failModuleFileName = false;
    CHECK(launches == 0 && closed == 0 && diagnostics == 1);
    fallbackKnownFolder = false;
#endif

    std::printf("Run dialog checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
