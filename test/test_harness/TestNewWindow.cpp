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
extern "C" {
#include "..\..\src\DynStrg.h"
#include "..\..\src\Dlapi.h"
}
#include "TitleInfoMode.inc"
#include "RunCommandLineMode.inc"

#define COUNTOF(value) _countof(value)
constexpr size_t PATHLONG_MAX_CCH = 0x8000;
struct TestPath { std::wstring text; };
PATHS_T Paths{};
SETTINGS2_T Settings2{};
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
static HPATHL failOnPath;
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
    if (path && path == failOnPath) { failNextNew = true; }
    return path ? AsPath(path)->text.c_str() : nullptr;
}
bool Path_IsNotEmpty(HPATHL path) { return path && !AsPath(path)->text.empty(); }
void Path_GetModuleFilePath(HPATHL path) {
    AsPath(path)->text = L"C:\\Program Files\\Notepad3.exe";
    if (injectArgumentFailure) { failNextNew = true; }
}
bool FileSave(FileSaveFlags) { ++saves; return saveResult; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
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
static int favoriteBufferFailure;
static int favoriteDialogOpens;
static wchar_t* Path_WriteAccessBuf(HPATHL path, size_t length) {
    if (!path || favoriteBufferFailure == 1) { return nullptr; }
    if (favoriteBufferFailure == 2) {
        AsPath(path)->text.resize(4, L'\0');
        return AsPath(path)->text.data();
    }
    AsPath(path)->text.resize(length + 1, L'\0');
    return AsPath(path)->text.data();
}
[[maybe_unused]] static size_t Path_GetBufCount(HPATHL path) {
    return path ? AsPath(path)->text.size() : 0;
}
static void Path_Sanitize(HPATHL path) {
    auto& text = AsPath(path)->text;
    text.resize(wcslen(text.c_str()));
}
static void Path_Swap(HPATHL left, HPATHL right) {
    AsPath(left)->text.swap(AsPath(right)->text);
}
static bool TestOpenWithPreparation(LPCWSTR lpstrFile) {
    DLITEM dliOpenWith = {};
#include "OpenWithPrepare.inc"
    Path_Release(hpthFileName);
    return true;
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
static INT_PTR ThemedDialogBoxParam(HINSTANCE, LPCWSTR, HWND hwnd, DLGPROC proc, LPARAM parameter) {
    ++favoriteDialogOpens;
    favoriteItem = reinterpret_cast<DLITEM*>(parameter);
    favoriteResult = IDCANCEL;
    if (!favoriteCancel && !failPathAllocation && !favoriteBufferFailure) {
        proc(hwnd, WM_COMMAND, IDOK, 0);
    }
    return favoriteResult;
}
#include "FavoritesDlg.inc"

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
void _RegisterDropSnapshot(HPATHL) { ++registeredSnapshots; }
void RunDroppedFile(HPATHL path, int& spawned) {
    struct DropEntry { HPATHL eff; } entry{ path };
    DropEntry* e = &entry;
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
    TestPath ini{ L"C:\\Settings Folder\\Notepad3.ini" };
    TestPath work{ L"C:\\Work" };
    TestPath file{ L"C:\\Notes\\some file.txt" };
    Paths.IniFile = reinterpret_cast<HPATHL>(&ini);
    Paths.WorkingDirectory = reinterpret_cast<HPATHL>(&work);
    HPATHL const filePath = reinterpret_cast<HPATHL>(&file);
    Paths.CurrentFile = filePath;
    StringCchCopyW(Settings2.AppUserModelID, COUNTOF(Settings2.AppUserModelID), L"NP3.Test");
    saveResult = true;

    CHECK(DialogNewWindow(nullptr, false, filePath, nullptr));
    CHECK(launches == 1 && saves == 0);
    CHECK(launchedFile == L"C:\\Program Files\\Notepad3.exe");
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"C:\\Settings Folder\\Notepad3.ini\" -n -pos 10,20,800,600,96,0,110 \"C:\\Notes\\some file.txt\"");
    CHECK(launchedDirectory == L"C:\\Work" && launchedMask == (SEE_MASK_NOASYNC | SEE_MASK_NOZONECHECKS)
        && launchedShow == SW_SHOWNORMAL);
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = 0;
    Flags.bStickyWindowPosition = true;
    ini.text.clear();
    injectArgumentFailure = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    injectArgumentFailure = false;
    CHECK(launches == 0 && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"DialogNewWindow") == 0);
    CHECK(allocatedPaths == releasedPaths);

    launches = reportedErrors = 0;
    failPathAllocation = true;
    CHECK(!DialogNewWindow(nullptr, false, nullptr, nullptr));
    failPathAllocation = false;
    CHECK(launches == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(allocatedPaths == releasedPaths);

    launches = reportedErrors = 0;
    file.text = L"C:\\Notes\\a-long-filename-that-requires-reallocation.txt";
    failOnPath = filePath;
    CHECK(!DialogNewWindow(nullptr, false, filePath, nullptr));
    failOnPath = nullptr;
    CHECK(launches == 0 && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(allocatedPaths == releasedPaths);

    launches = reportedErrors = 0;
    ini.text = L"\"already quoted.ini\"";
    file.text = L"\"already quoted.txt\"";
    CHECK(DialogNewWindow(nullptr, false, filePath, nullptr));
    CHECK(launches == 1 && launchedArguments ==
        L"-appid=\"NP3.Test\" -sysmru=\"0\" -f \"already quoted.ini\" -n \"already quoted.txt\"");
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = 0;
    Flags.bSingleFileInstance = true;
    Flags.bStickyWindowPosition = true;
    Flags.ShellUseSystemMRU = true;
    ini.text.clear();
    CHECK(DialogNewWindow(nullptr, true, nullptr, nullptr));
    CHECK(launches == 1 && saves == 1);
    CHECK(launchedArguments == L"-appid=\"NP3.Test\" -sysmru=\"1\" -f0 -ns");
    CHECK(allocatedPaths == releasedPaths);

    launches = saves = 0;
    saveResult = false;
    CHECK(!DialogNewWindow(nullptr, true, filePath, nullptr));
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

    TestPath favorite{ L"C:\\original.txt" };
    HPATHL const favoritePath = reinterpret_cast<HPATHL>(&favorite);
    favoriteSelectionType = DLE_FILE;
    CHECK(FavoritesDlg(nullptr, favoritePath));
    CHECK(favorite.text == L"C:\\Favorites\\example.txt");
    CHECK(favoriteMask == (DLI_FILENAME | DLI_TYPE));
    CHECK(allocatedPaths == releasedPaths);
    favorite.text = L"C:\\original.txt";
    favoriteSelectionType = DLE_NONE;
    CHECK(!FavoritesDlg(nullptr, favoritePath));
    CHECK(favorite.text == L"C:\\original.txt" && favoriteBeeps == 1);
    favoriteCancel = true;
    CHECK(!FavoritesDlg(nullptr, favoritePath));
    CHECK(favorite.text == L"C:\\original.txt" && allocatedPaths == releasedPaths);

    favoriteCancel = false;
    favoriteSelectionType = DLE_FILE;
    favoriteDialogOpens = reportedErrors = 0;
    failPathAllocation = true;
    CHECK(!FavoritesDlg(nullptr, favoritePath));
    failPathAllocation = false;
    CHECK(favoriteDialogOpens == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(reportedContext && wcscmp(reportedContext, L"FavoritesDlg") == 0);
    CHECK(favorite.text == L"C:\\original.txt" && allocatedPaths == releasedPaths);
    for (int failure = 1; failure <= 2; ++failure) {
        favoriteDialogOpens = reportedErrors = 0;
        favoriteBufferFailure = failure;
        CHECK(!FavoritesDlg(nullptr, favoritePath));
        favoriteBufferFailure = 0;
        CHECK(favoriteDialogOpens == 0 && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
        CHECK(favorite.text == L"C:\\original.txt" && allocatedPaths == releasedPaths);
    }

    CHECK(TestOpenWithPreparation(L"C:\\original.txt"));
    for (int failure = 0; failure != 4; ++failure) {
        reportedErrors = 0;
        failPathAllocation = failure == 0;
        failPathCopy = failure == 1;
        favoriteBufferFailure = failure >= 2 ? failure - 1 : 0;
        CHECK(!TestOpenWithPreparation(L"C:\\original.txt"));
        CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
        CHECK(reportedContext && wcscmp(reportedContext, L"OpenWithDlg") == 0);
        CHECK(allocatedPaths == releasedPaths);
        failPathAllocation = failPathCopy = false;
        favoriteBufferFailure = 0;
    }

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
