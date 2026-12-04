#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <new>
#include <stdexcept>
#include "..\..\src\TypeDefs.h"
DEFINE_ENUM_FLAG_OPERATORS(FileLoadFlags)
extern "C" {
#include "..\..\src\DynStrg.h"
#include "..\..\src\Dlapi.h"
}
#include "TitleInfoMode.inc"
#include "RunCommandLineMode.inc"
#include "NewWindowMode.inc"

#define COUNTOF(value) _countof(value)
constexpr size_t PATHLONG_MAX_CCH = 0x8000;
struct TestPath { std::wstring text; };
PATHS_T Paths{};
SETTINGS2_T Settings2{};
SETTINGS_T Settings{};
FLAGS_T Flags{};
GLOBALS_T Globals{};
static int allocatedPaths;
static int releasedPaths;
static int launches;
static int saves;
static bool saveResult;
static bool launchResult = true;
static int closes;
static int registeredSnapshots;
static std::wstring launchedFile;
static std::wstring launchedArguments;
static std::wstring launchedDirectory;
static ULONG launchedMask;
static int launchedShow;
static bool injectArgumentFailure;
static bool failNextNew;
static bool failNextTitleLength;
static bool failPathAllocation;
static bool failPathCopy;
static bool failModuleLookup;
static bool failModuleSnapshot;
static bool changeModuleDuringPlacement;
static std::wstring moduleText = L"C:\\Program Files\\Notepad3.exe";
static LPCWSTR failOnText;
static DWORD reportedError;
static int reportedErrors;
static LPCWSTR reportedContext;

void* operator new(size_t size) {
    if (failNextTitleLength) {
        failNextTitleLength = false;
        throw std::length_error("injected title length failure");
    }
    if (failNextNew) {
        failNextNew = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

static TestPath* AsPath(HPATHL path) { return reinterpret_cast<TestPath*>(path); }
HPATHL Path_Allocate(LPCWSTR text) {
    if (failPathAllocation) { return nullptr; }
    ++allocatedPaths;
    return reinterpret_cast<HPATHL>(new TestPath{ text && !failPathCopy ? text : L"" });
}
void Path_Release(HPATHL path) {
    if (path) { ++releasedPaths; delete AsPath(path); }
}
LPCWSTR Path_Get(HPATHL path) {
    return path ? AsPath(path)->text.c_str() : nullptr;
}
bool Path_IsNotEmpty(HPATHL path) { return path && !AsPath(path)->text.empty(); }
bool StrIsNotEmpty(LPCWSTR text) {
    if (text && text == failOnText) { failNextNew = true; }
    return text && *text;
}
void Path_GetModuleFilePath(HPATHL path) {
    AsPath(path)->text = L"C:\\Program Files\\Notepad3.exe";
    if (injectArgumentFailure) { failNextNew = true; }
}
#if NEW_WINDOW_MODULE_TEXT
bool Path_GetModuleFilePathText(std::wstring& output) {
    if (failModuleLookup) { return false; }
    if (failModuleSnapshot) { throw std::bad_alloc(); }
    output = moduleText;
    if (injectArgumentFailure) { failNextNew = true; }
    return true;
}
#endif
bool FileSave(FileSaveFlags) { ++saves; return saveResult; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
    if (changeModuleDuringPlacement) { moduleText = L"D:\\changed\\Notepad3.exe"; }
    return { 10, 20, 800, 600, false, 110, 96 };
}
BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    failNextNew = false;
    ++launches;
    launchedFile = info->lpFile;
    launchedArguments = info->lpParameters ? info->lpParameters : L"";
    launchedDirectory = info->lpDirectory ? info->lpDirectory : L"";
    launchedMask = info->fMask;
    launchedShow = info->nShow;
    return launchResult ? TRUE : FALSE;
}
DWORD InfoBoxLastError(LPCWSTR context, DWORD error) {
    ++reportedErrors;
    reportedError = error;
    reportedContext = context;
    return error;
}
#define ShellExecuteExW TestShellExecuteExW
#include "NewWindow.inc"

#if STANDARD_TITLE_INFO || STANDARD_RUN_COMMAND_LINE
static int titleDebugMessages;
static WCHAR titleDiagnostic[256];
static void DiagLog(const wchar_t* format, ...) {
    va_list args;
    va_start(args, format);
    vswprintf_s(titleDiagnostic, _countof(titleDiagnostic), format, args);
    va_end(args);
    ++titleDebugMessages;
}
#endif
#include "TitleInfo.inc"
#if STANDARD_TITLE_CACHE
static std::wstring s_wchCachedFilePath;
#else
static HPATHL s_pthCachedFilePath = nullptr;
#endif
#include "TitleInfoCleanup.inc"
static std::wstring RenderTitleInfo() {
    WCHAR szTitle[1024] = L"Notepad3";
    LPCWSTR const pszSep = L" - ";
#include "TitleInfoRender.inc"
    return szTitle;
}

static DLITEM* favoriteItem;
static int favoriteSelectionType;
static int favoriteResult;
static int favoriteBeeps;
static UINT favoriteMask;
static bool favoriteCancel;
static int favoriteDialogOpens;
static bool openWithMode;
static bool resolveFailure;
static bool favoriteIsShortcut;
static bool favoriteResolveResult;
static bool favoriteResolveThrows;
static bool injectQuoteFailure;
static int resolveCalls;
static std::wstring* mutateDuringDialog;
static std::wstring* mutateCurrentDuringDialog;
#if DIALOG_PATH_TEXT
static std::wstring_view Path_DirectoryViewText(LPCWSTR text) {
    std::wstring_view const path(text);
    auto const pos = path.find_last_of(L"\\/");
    return path.substr(0, pos == std::wstring_view::npos ? path.size() : pos);
}
#else
static bool Path_RemoveFileSpec(HPATHL path) {
    if (!path) { return false; }
    auto& text = AsPath(path)->text;
    auto const pos = text.find_last_of(L"\\/");
    text.resize(pos == std::wstring::npos ? text.size() : pos);
    return true;
}
#endif
static void Path_GetDisplayNamePath(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR, bool) {
    StringCchCopyW(display, capacity, path);
}
static bool Path_ResolveShortcutText(std::wstring& path) {
    ++resolveCalls;
    if (injectQuoteFailure && resolveCalls == 2) { failNextNew = true; }
    if (favoriteResolveThrows) { throw std::bad_alloc(); }
    if (favoriteIsShortcut) {
        if (favoriteResolveResult) { path = L"C:\\target.txt"; }
        return favoriteResolveResult;
    }
    return !resolveFailure;
}
static LONG_PTR TestFavoriteGetWindowLongPtr(HWND, int) {
    return reinterpret_cast<LONG_PTR>(favoriteItem);
}
int DirList_GetItem(HWND, int, LPDLITEM item) {
    favoriteMask = item->mask;
    if (favoriteSelectionType != DLE_NONE) {
        StringCchCopyW(item->pthFileName, PATHLONG_MAX_CCH, L"C:\\Favorites\\example.txt");
        item->ntype = favoriteSelectionType;
    }
    return favoriteSelectionType == DLE_NONE ? -1 : 0;
}
static void SimpleBeep() { ++favoriteBeeps; }
static BOOL TestFavoriteEndDialog(HWND, INT_PTR result) {
    favoriteResult = static_cast<int>(result);
    return TRUE;
}
#undef GetWindowLongPtr
#define GetWindowLongPtr TestFavoriteGetWindowLongPtr
#define EndDialog TestFavoriteEndDialog
static INT_PTR CALLBACK FavoritesDlgProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM) {
    HWND hwndLV = nullptr;
    if (message == WM_COMMAND) {
        switch (LOWORD(wParam)) {
#include "FavoritesSelect.inc"
        }
    }
    return FALSE;
}
#undef GetWindowLongPtr
#undef EndDialog
static bool IsYesOkay(INT_PTR answer) {
    return LOWORD(answer) == IDOK || LOWORD(answer) == IDYES;
}
#define IDD_MUI_FAVORITES 1
#define IDD_MUI_OPENWITH 2
static INT_PTR CALLBACK OpenWithDlgProc(HWND, UINT, WPARAM, LPARAM) { return FALSE; }
static INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCWSTR, HWND hwnd, DLGPROC proc, LPARAM parameter) {
    ++favoriteDialogOpens;
    favoriteItem = reinterpret_cast<DLITEM*>(parameter);
    favoriteResult = IDCANCEL;
    if (mutateDuringDialog) { mutateDuringDialog->assign(L"changed during dialog"); }
    if (mutateCurrentDuringDialog) { mutateCurrentDuringDialog->assign(L"D:\\changed\\document.txt"); }
    if (!favoriteCancel) {
        if (openWithMode) {
            StringCchCopyW(favoriteItem->pthFileName, PATHLONG_MAX_CCH, L"C:\\Tools\\editor.exe");
            favoriteResult = IDOK;
        } else {
            proc(hwnd, WM_COMMAND, IDOK, 0);
        }
    }
    return favoriteResult;
}
#include "FavoritesDlg.inc"
#include "OpenWithDlg.inc"

#define IDM_FILE_OPENFAV 11
static bool favoriteIsDirectory;
static bool favoriteBrowseResult;
static int favoriteLoads;
static int favoriteBrowseCalls;
static std::wstring loadedFavorite;
#if FAVORITES_PATH_TEXT
static DWORD Path_GetFileAttributesPath(LPCWSTR) { return favoriteIsDirectory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL; }
static bool IsExistingDirectory(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}
#else
static bool Path_IsLnkFile(HPATHL) { return favoriteIsShortcut; }
static bool Path_GetLnkPath(HPATHL input, HPATHL output) {
    if (favoriteResolveResult && input == output) { AsPath(output)->text = L"C:\\target.txt"; }
    return favoriteResolveResult;
}
static bool Path_IsExistingDirectory(HPATHL) { return favoriteIsDirectory; }
#endif
static std::wstring browsedFavorite;
static void FileLoad(LPCWSTR path, FileLoadFlags, int, int) {
    ++favoriteLoads;
    loadedFavorite = path ? path : L"";
}
static bool _OpenFileInDirectory(LPCWSTR directory, FileLoadFlags flags) {
    ++favoriteBrowseCalls;
    browsedFavorite = directory;
    if (favoriteBrowseResult) { FileLoad(L"C:\\chosen.txt", flags, 0, 0); }
    return favoriteBrowseResult;
}
static void RunFavoriteCommand(HWND hwnd) {
    switch (IDM_FILE_OPENFAV) {
#include "FavoritesCommand.inc"
    }
}

static bool StrIsEmpty(LPCWSTR text) { return !text || !*text; }
static bool TrimSpcW(LPWSTR text) {
    return text && *text && StrTrimW(text, L" \t\v");
}
#include "RunHelpers.inc"
static LPCWSTR runText;
static bool runEnabled;
static int runTextCapacity;
#if CHECKED_RUN_LENGTH
static HWND TestRunGetDlgItem(HWND, int) { return nullptr; }
static int TestRunGetWindowTextLength(HWND) { return static_cast<int>(wcslen(runText)); }
#undef GetDlgItem
#undef GetWindowTextLength
#define GetDlgItem TestRunGetDlgItem
#define GetWindowTextLength TestRunGetWindowTextLength
#endif
static UINT TestRunGetDlgItemText(HWND, int, LPWSTR buffer, int capacity) {
    runTextCapacity = capacity;
    StringCchCopyW(buffer, capacity, runText);
    return static_cast<UINT>(wcslen(buffer));
}
static void DialogEnableControl(HWND, int, bool enabled) { runEnabled = enabled; }
#undef GetDlgItemText
#define GetDlgItemText TestRunGetDlgItemText
#define IDC_COMMANDLINE 1
static void ValidateRunCommandLine(HWND hwnd) {
    switch (IDC_COMMANDLINE) {
#include "RunCommandLine.inc"
    }
}
#undef GetDlgItemText

void CloseApplication() { ++closes; }
void RunNewWindowReload() {
#include "NewWindowReload.inc"
}
bool _RegisterDropForDispatch(HPATHL, bool) { ++registeredSnapshots; return true; }
bool _RegisterDropForDispatch(LPCWSTR, bool) { ++registeredSnapshots; return true; }
void RunDroppedFile(HPATHL path, int& spawned) {
    struct DropEntry { HPATHL eff; } handles{ path };
    [[maybe_unused]] DropEntry* e = &handles;
    [[maybe_unused]] LPCWSTR const effective = Path_Get(path);
    struct { bool snapshot = false; } entry;
    HWND hwnd = nullptr;
    bool sameFile = false;
    WININFO wi{ 10, 20, 800, 600, false, 110, 96 };
#include "NewWindowDrop.inc"
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    TestPath file{ L"C:\\Notes\\some file.txt" };
    Paths.IniFile = L"C:\\Settings Folder\\Notepad3.ini";
    Paths.WorkingDirectory = L"C:\\Work";
    HPATHL const filePath = reinterpret_cast<HPATHL>(&file);
    Paths.CurrentFile = file.text;
    StringCchCopyW(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID), L"NP3.Test");
    saveResult = true;

    CHECK(DialogNewWindow(nullptr, false, file.text.c_str(), nullptr));
    CHECK(launches == 1 && saves == 0);
    CHECK(launchedFile == L"C:\\Program Files\\Notepad3.exe");
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"C:\\Settings Folder\\Notepad3.ini\" -n -pos 10,20,800,600,96,0,110 \"C:\\Notes\\some file.txt\"");
    CHECK(launchedDirectory == L"C:\\Work" && launchedMask == (SEE_MASK_NOASYNC | SEE_MASK_NOZONECHECKS)
        && launchedShow == SW_SHOWNORMAL);
    CHECK(allocatedPaths == releasedPaths);

#if NEW_WINDOW_MODULE_TEXT
    launches = reportedErrors = 0;
    changeModuleDuringPlacement = true;
    CHECK(DialogNewWindow(nullptr, false, file.text.c_str(), nullptr));
    changeModuleDuringPlacement = false;
    CHECK(launches == 1 && launchedFile == L"C:\\Program Files\\Notepad3.exe");
    moduleText = L"C:\\Program Files\\Notepad3.exe";

    launches = reportedErrors = 0;
    failModuleLookup = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    failModuleLookup = false;
    CHECK(launches == 0 && reportedErrors == 1 && reportedError == ERROR_FILE_NOT_FOUND);

    launches = reportedErrors = 0;
    failModuleSnapshot = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    failModuleSnapshot = false;
    CHECK(launches == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    reportedErrors = 0;
#endif
    launches = saves = 0;
    Flags.bStickyWindowPosition = true;
    Paths.IniFile.clear();
    injectArgumentFailure = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    injectArgumentFailure = false;
    CHECK(launches == 0 && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"DialogNewWindow") == 0);
    CHECK(allocatedPaths == releasedPaths);

#if !NEW_WINDOW_MODULE_TEXT
    launches = reportedErrors = 0;
    failPathAllocation = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    failPathAllocation = false;
    CHECK(launches == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(allocatedPaths == releasedPaths);
#endif

    launches = reportedErrors = 0;
    file.text = L"C:\\Notes\\a-long-filename-that-requires-reallocation.txt";
    failOnText = file.text.c_str();
    CHECK(!DialogNewWindow(nullptr, false, file.text.c_str(), nullptr));
    failOnText = nullptr;
    CHECK(launches == 0 && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(allocatedPaths == releasedPaths);

    launches = reportedErrors = 0;
    Paths.IniFile = L"\"already quoted.ini\"";
    file.text = L"\"already quoted.txt\"";
    CHECK(DialogNewWindow(nullptr, false, file.text.c_str(), nullptr));
    CHECK(launches == 1 && launchedArguments ==
        L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"already quoted.ini\" -n \"already quoted.txt\"");
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = 0;
    Flags.bSingleFileInstance = true;
    Flags.bStickyWindowPosition = true;
    Flags.ShellUseSystemMRU = true;
    Paths.IniFile.clear();
    CHECK(DialogNewWindow(nullptr, true, nullptr, nullptr));
    CHECK(launches == 1 && saves == 1);
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns");
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = 0;
    saveResult = false;
    CHECK(!DialogNewWindow(nullptr, true, file.text.c_str(), nullptr));
    CHECK(launches == 0 && saves == 1 && allocatedPaths == releasedPaths);

    launches = saves = 0;
    Flags.bStickyWindowPosition = false;
    WININFO position{ -1, -2, 100, 200, true, 80, 144 };
    CHECK(DialogNewWindow(nullptr, false, nullptr, &position));
    CHECK(launches == 1 && launchedArguments ==
        L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns -pos -1,-2,100,200,144,1,80");
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = closes = reportedErrors = 0;
    saveResult = true;
    Flags.bStickyWindowPosition = true;
    injectArgumentFailure = true;
    RunNewWindowReload();
    injectArgumentFailure = false;
    CHECK(launches == 0 && closes == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = closes = 0;
    saveResult = false;
    RunNewWindowReload();
    CHECK(launches == 0 && closes == 0 && saves == 1);
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = closes = 0;
    saveResult = true;
    launchResult = false;
    RunNewWindowReload();
    CHECK(launches == 1 && closes == 0 && saves == 1);
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = closes = 0;
    launchResult = true;
    RunNewWindowReload();
    CHECK(launches == 1 && closes == 1 && saves == 1);
    CHECK(allocatedPaths == releasedPaths);

    launches = registeredSnapshots = 0;
    int spawned = 0;
    launchResult = false;
    RunDroppedFile(filePath, spawned);
    CHECK(launches == 1 && spawned == 0 && registeredSnapshots == 1);
    CHECK(allocatedPaths == releasedPaths);
    launchResult = true;
    RunDroppedFile(filePath, spawned);
    CHECK(launches == 2 && spawned == 1 && registeredSnapshots == 1);
    CHECK(allocatedPaths == releasedPaths);

    CHECK(RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(L"UTF-8");
    AppendAdditionalTitleInfo(L" - Forced");
    CHECK(RenderTitleInfo() == L"Notepad3 - UTF-8 - Forced");
    SetAdditionalTitleInfo(L"other");
    CHECK(RenderTitleInfo() == L"Notepad3 - other");
    SetAdditionalTitleInfo(L"UTF-8 \U0001F600");
    AppendAdditionalTitleInfo(nullptr);
    CHECK(RenderTitleInfo() == L"Notepad3 - UTF-8 \U0001F600");
    SetAdditionalTitleInfo(L"");
    CHECK(RenderTitleInfo() == L"Notepad3");
#if STANDARD_TITLE_INFO
    SetAdditionalTitleInfo(nullptr);
    CHECK(RenderTitleInfo() == L"Notepad3");
    CleanupDlgResources();
    failNextNew = true;
    SetAdditionalTitleInfo(L"long encoding diagnostic that must allocate string storage");
    CHECK(!failNextNew && titleDebugMessages == 1 && RenderTitleInfo() == L"Notepad3");
    CHECK(wcsstr(titleDiagnostic, L"out of memory") != nullptr);
    AppendAdditionalTitleInfo(L" - ignored after failure");
    CHECK(titleDebugMessages == 1 && RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(L"UTF-8");
    CHECK(RenderTitleInfo() == L"Notepad3 - UTF-8");
    failNextNew = true;
    AppendAdditionalTitleInfo(L" - a long suffix that must allocate string storage");
    CHECK(!failNextNew && titleDebugMessages == 2 && RenderTitleInfo() == L"Notepad3");
    AppendAdditionalTitleInfo(L" - ignored after failure");
    CHECK(titleDebugMessages == 2 && RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(L"reset");
    AppendAdditionalTitleInfo(L" +");
    CHECK(RenderTitleInfo() == L"Notepad3 - reset +");
    CleanupDlgResources();
    failNextTitleLength = true;
    SetAdditionalTitleInfo(L"long encoding diagnostic that must allocate string storage");
    CHECK(!failNextTitleLength && titleDebugMessages == 3 && RenderTitleInfo() == L"Notepad3");
    CHECK(wcsstr(titleDiagnostic, L"length limit exceeded") != nullptr);
    AppendAdditionalTitleInfo(L" - ignored after failure");
    CHECK(titleDebugMessages == 3 && RenderTitleInfo() == L"Notepad3");
    SetAdditionalTitleInfo(L"recovered");
    CHECK(RenderTitleInfo() == L"Notepad3 - recovered");
#endif
    CleanupDlgResources();

    std::wstring favorite = L"C:\\original.txt";
    favoriteSelectionType = DLE_FILE;
    CHECK(FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\Favorites\\example.txt");
    CHECK(favoriteMask == (DLI_FILENAME | DLI_TYPE));
    CHECK(allocatedPaths == releasedPaths);
    favorite = L"C:\\original.txt";
    favoriteSelectionType = DLE_NONE;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\original.txt" && favoriteBeeps == 1);
    favoriteCancel = true;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\original.txt" && allocatedPaths == releasedPaths);

    favoriteCancel = false;
    favoriteSelectionType = DLE_FILE;
    favoriteDialogOpens = reportedErrors = 0;
    failNextNew = true;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favoriteDialogOpens == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"FavoritesDlg") == 0);
    CHECK(favorite == L"C:\\original.txt" && allocatedPaths == releasedPaths);
    failNextTitleLength = true;
    CHECK(!FavoritesDlg(nullptr, favorite));
    CHECK(favorite == L"C:\\original.txt" && reportedErrors == 2);

    openWithMode = true;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
    std::wstring sourceFile = L"C:\\Work\\a document with a long filename.txt";
    mutateDuringDialog = &sourceFile;
    mutateCurrentDuringDialog = &Paths.CurrentFile;
    launches = reportedErrors = resolveCalls = 0;
    CHECK(OpenWithDlg(nullptr, sourceFile.c_str()));
    CHECK(launchedFile == L"C:\\Tools\\editor.exe");
    CHECK(launchedArguments == L"\"C:\\Work\\a document with a long filename.txt\"");
    CHECK(launchedDirectory == L"C:\\Work" && launches == 1 && resolveCalls == 2);
    CHECK(allocatedPaths == releasedPaths);
    mutateDuringDialog = nullptr;
    mutateCurrentDuringDialog = nullptr;
    CHECK(OpenWithDlg(nullptr, L"\"already quoted.txt\""));
    CHECK(launchedArguments == L"\"already quoted.txt\"");
    CHECK(OpenWithDlg(nullptr, nullptr) && launchedArguments == L"\"\"");
    favoriteCancel = true;
    launches = reportedErrors = 0;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedErrors == 0);
    favoriteCancel = false;
    resolveFailure = true;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedError == ERROR_GEN_FAILURE);
    resolveFailure = false;
#if DIALOG_PATH_TEXT
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    CHECK(OpenWithDlg(nullptr, L"\"quoted.txt\"") && launchedDirectory == L"C:\\a-directory-long-enough-to-allocate");
    Paths.CurrentFile.clear();
    CHECK(OpenWithDlg(nullptr, L"\"quoted.txt\"") && launchedDirectory.empty());
    // A quoted argument needs no insertion, so the injected failure hits the directory copy.
    Paths.CurrentFile = L"C:\\a-directory-long-enough-to-allocate\\document.txt";
    injectQuoteFailure = true;
    resolveCalls = 0;
    launches = 0;
    CHECK(!OpenWithDlg(nullptr, L"\"quoted.txt\"") && launches == 0 && reportedError == ERROR_OUTOFMEMORY);
    injectQuoteFailure = false;
    Paths.CurrentFile = L"C:\\Work\\document.txt";
#else
    failPathAllocation = true;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedError == ERROR_OUTOFMEMORY);
    failPathAllocation = false;
    failPathCopy = true;
    CHECK(!OpenWithDlg(nullptr, L"C:\\document.txt") && launches == 0 && reportedError == ERROR_OUTOFMEMORY);
    failPathCopy = false;
#endif
    injectQuoteFailure = true;
    resolveCalls = 0;
    CHECK(!OpenWithDlg(nullptr, L"C:\\a document requiring quoted argument allocation.txt") && launches == 0 && reportedError == ERROR_OUTOFMEMORY);
    injectQuoteFailure = false;
    CHECK(allocatedPaths == releasedPaths);
    Paths.CurrentFile.clear();
    openWithMode = false;

    favoriteLoads = favoriteBrowseCalls = reportedErrors = 0;
    favoriteIsDirectory = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 1 && loadedFavorite == L"C:\\Favorites\\example.txt");
    favoriteIsDirectory = true;
    favoriteBrowseResult = true;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteBrowseCalls == 1 && favoriteLoads == 2 && loadedFavorite == L"C:\\chosen.txt");
    CHECK(browsedFavorite == L"C:\\Favorites\\example.txt");
    favoriteBrowseResult = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteBrowseCalls == 2 && favoriteLoads == 2);
    favoriteIsDirectory = false;
#if FAVORITES_PATH_TEXT
    favoriteResolveThrows = true;
    RunFavoriteCommand(nullptr);
    favoriteResolveThrows = false;
    CHECK(favoriteLoads == 2 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#else
    failPathAllocation = true;
    RunFavoriteCommand(nullptr);
    failPathAllocation = false;
    CHECK(favoriteLoads == 2 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    failPathCopy = true;
    RunFavoriteCommand(nullptr);
    failPathCopy = false;
    CHECK(favoriteLoads == 2 && reportedErrors == 2 && allocatedPaths == releasedPaths);
#endif
    reportedErrors = 0;
    favoriteIsShortcut = true;
    favoriteResolveResult = false;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 2 && reportedErrors == 1 && reportedError == ERROR_GEN_FAILURE);
    favoriteResolveResult = true;
    RunFavoriteCommand(nullptr);
    CHECK(favoriteLoads == 3 && loadedFavorite == L"C:\\target.txt" && allocatedPaths == releasedPaths);
    favoriteIsShortcut = false;

    runText = L"";
    ValidateRunCommandLine(nullptr);
#if CHECKED_RUN_LENGTH
    CHECK(!runEnabled);
#else
    CHECK(!runEnabled && runTextCapacity == CMDLN_LENGTH_LIMIT + 1);
#endif
    runText = L" \t ";
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L"\"\" --argument";
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
    runText = L"\"C:\\Program Files\\app.exe\" /argument";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    runText = L"notepad.exe file.txt";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    std::wstring longRunText(CMDLN_LENGTH_LIMIT, L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled && runTextCapacity == CMDLN_LENGTH_LIMIT + 1);
#if CHECKED_RUN_LENGTH
    longRunText.push_back(L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
#endif
    longRunText.assign(CMDLN_LENGTH_LIMIT, L' ');
    longRunText.push_back(L'x');
    runText = longRunText.c_str();
    ValidateRunCommandLine(nullptr);
    CHECK(!runEnabled);
#if STANDARD_RUN_COMMAND_LINE
    int const previousMessages = titleDebugMessages;
    runText = L"notepad.exe";
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
    failNextNew = true;
    ValidateRunCommandLine(nullptr);
    CHECK(!failNextNew && !runEnabled && titleDebugMessages == previousMessages + 1
        && wcsstr(titleDiagnostic, L"out of memory") != nullptr);
    failNextTitleLength = true;
    ValidateRunCommandLine(nullptr);
    CHECK(!failNextTitleLength && !runEnabled && titleDebugMessages == previousMessages + 2
        && wcsstr(titleDiagnostic, L"length limit exceeded") != nullptr);
    ValidateRunCommandLine(nullptr);
    CHECK(runEnabled);
#endif

    std::printf("New window checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
