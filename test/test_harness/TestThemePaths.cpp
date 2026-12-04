#include <windows.h>
#include <shlwapi.h>
#include <pathcch.h>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Styles.h"
GLOBALS_T Globals{};
SETTINGS_T Settings{};
FLAGS_T Flags{};
PATHS_T Paths{};
}

#define IDM_THEMES_STD_CFG 37002

static bool failNew;
static int failNewAt;
static int failHeapAt;
static int diagnostics, errors, resets, imports, exports, findClosed, findPosition;
static bool directoryExists = true;
static bool fileExists = true;
static bool failSecondTheme;
static bool failExportPreparation;
static bool failImportPreparation;
static int cacheReads;
static int themeCount = 2;
static std::wstring imported, exported;
static DWORD creationDisposition;
static bool concurrentFileTruncated;

void* operator new(size_t size) {
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failHeapAt && --failHeapAt == 0) { return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes) {
    return HeapReAlloc(heap, flags, memory, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory) {
    return HeapFree(heap, flags, memory);
}
extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }

[[maybe_unused]] static bool TestFileExists(HPATHL) { return fileExists; }
static DWORD TestFileAttributes(LPCWSTR path) {
    size_t const length = wcslen(path);
    if (length >= 7 && wcscmp(path + length - 7, L"\\themes") == 0) {
        return directoryExists ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
    }
    return fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
static std::wstring searchPattern;
static HANDLE TestFindFirst(LPCWSTR pattern, LPWIN32_FIND_DATAW data) {
    searchPattern = pattern;
    findPosition = 0;
    if (!themeCount) { return INVALID_HANDLE_VALUE; }
    wcscpy_s(data->cFileName, L"First.ini");
    return reinterpret_cast<HANDLE>(1);
}
static BOOL TestFindNext(HANDLE, LPWIN32_FIND_DATAW data) {
    ++findPosition;
    if (findPosition >= themeCount) { return FALSE; }
    if (failSecondTheme) { failNew = true; }
    wcscpy_s(data->cFileName, L"Second.ini");
    return TRUE;
}
static BOOL TestFindClose(HANDLE) { ++findClosed; return TRUE; }
static void TestGetLngString(int, LPWSTR text, int capacity) { StringCchCopyW(text, capacity, L"Standard Config"); }
static bool TestCreateIniFile(LPCWSTR, DWORD*) { return true; }
static bool TestImport(LPCWSTR path) {
    ++imports;
    imported = *path ? path : L"factory";
    return true;
}
static bool TestImportChecked(LPCWSTR path, bool* preparationFailed) {
    *preparationFailed = failImportPreparation;
    return failImportPreparation ? false : TestImport(path);
}
static bool TestExport(LPCWSTR path, bool) {
    ++exports;
    exported = path;
    return true;
}
static bool TestExportChecked(LPCWSTR path, bool force, bool* preparationFailed) {
    *preparationFailed = failExportPreparation;
    return failExportPreparation ? false : TestExport(path, force);
}
static bool TestResetCache() { ++resets; return true; }
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; return error; }
static BOOL TestIsWindow(HWND) { return FALSE; }
static BOOL TestCheckMenu(HMENU, UINT, UINT, UINT, UINT) { return TRUE; }
static void TestResetLexer(HWND) {}
static void TestUpdateMargins(bool) {}
static void TestUpdateUI(HWND) {}
[[maybe_unused]] static int TestComparePaths(HPATHL, LPCWSTR, LPCWSTR, bool) { return 1; }
[[maybe_unused]] static int TestComparePaths(LPCWSTR, LPCWSTR, LPCWSTR, bool) { return 1; }
[[maybe_unused]] static size_t TestNormalizePath(HPATHL path, LPCWSTR, bool, bool) { return Path_GetLength(path); }
[[maybe_unused]] static bool TestNormalizeText(std::wstring&, LPCWSTR, bool, bool) { return true; }
static HANDLE TestCreateFileText(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE) {
    creationDisposition = disposition;
    concurrentFileTruncated = disposition == CREATE_ALWAYS;
    return reinterpret_cast<HANDLE>(1);
}
[[maybe_unused]] static HANDLE TestCreateFile(HPATHL, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE templateFile) {
    return TestCreateFileText(nullptr, access, share, sa, disposition, flags, templateFile);
}
static BOOL TestCloseHandle(HANDLE) { return TRUE; }
static bool TestOpenSettings(LPCSTR) { return true; }
static bool TestCloseSettings(LPCSTR, bool) { return true; }
static bool TestLoadCache(LPCWSTR) { return true; }
static bool TestSaveCache(LPCWSTR) { return true; }
static bool TestStyleToIni(bool) { return true; }
static void TestFileExtToIni(bool) {}
static int TestInfoBox(UINT, LPCWSTR, UINT) { return 0; }
static void _ReadFromIniCache() { ++cacheReads; }

#define Path_IsExistingFile TestFileExists
#define Path_GetFileAttributesPath TestFileAttributes
#define Path_FindFirstFilePath TestFindFirst
#define FindNextFileW TestFindNext
#define FindClose TestFindClose
#define GetLngString TestGetLngString
#define CreateIniFile TestCreateIniFile
#define Style_ImportFromFile TestImport
#define _Style_ImportFromFile TestImportChecked
#define Style_ExportToFile TestExport
#define _Style_ExportToFile TestExportChecked
#define ResetIniFileCache TestResetCache
#define InfoBoxLastError TestError
#define IsWindow TestIsWindow
#define CheckMenuRadioItem TestCheckMenu
#define Style_ResetCurrentLexer TestResetLexer
#define UpdateMargins TestUpdateMargins
#define UpdateUI TestUpdateUI
#define Path_StrgComparePathText TestComparePaths
#define Path_NormalizeExText TestNormalizePath
#define Path_NormalizeText TestNormalizeText
#define Path_CreateFile TestCreateFile
#define Path_CreateFilePath TestCreateFileText
#define CloseHandle TestCloseHandle
#define OpenSettingsFile TestOpenSettings
#define CloseSettingsFile TestCloseSettings
#define LoadIniFileCache TestLoadCache
#define SaveIniFileCache TestSaveCache
#define Style_ToIniSection TestStyleToIni
#define Style_FileExtToIniSection TestFileExtToIni
#define InfoBoxLng TestInfoBox
#define IDS_MUI_SETTINGSNOTSAVED 1
#include "ThemePaths.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";
    StringCchCopyW(Settings.CurrentThemeName, COUNTOF(Settings.CurrentThemeName), L"Second");
    _FillThemesMenuTable();
    CHECK(Theme_Files[0].styleFilePath == L"C:\\App\\Notepad3.ini");
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].styleFilePath == L"C:\\App\\themes\\Second.ini");
    CHECK(Globals.uCurrentThemeIndex == 2 && ThemesItems_MaxIndex() == 2 && findClosed == 1);
    CHECK(searchPattern == L"C:\\App\\themes\\*.ini");

    themeCount = 1;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 1 && Theme_Files[2].styleFilePath.empty());
    CHECK(Globals.uCurrentThemeIndex == 0);
    Paths.IniFile.clear();
    _FillThemesMenuTable();
    CHECK(Theme_Files[0].styleFilePath.empty());
    CHECK(Theme_Files[1].styleFilePath == L"C:\\Fallback\\themes\\First.ini");
    failNewAt = 2; // the join inside Path_AppendText
    int const beforeFallbackFailure = diagnostics;
    _FillThemesMenuTable();
    CHECK(!failNewAt && diagnostics == beforeFallbackFailure + 1 && ThemesItems_MaxIndex() == 0);
    Paths.IniFileDefault.clear();
    int const beforeEmptyFallback = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == beforeEmptyFallback && ThemesItems_MaxIndex() == 0);
    Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";

    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    themeCount = 2;
    failSecondTheme = true;
    int const oldLogs = diagnostics;
    _FillThemesMenuTable();
    CHECK(!failNew && diagnostics == oldLogs + 1 && ThemesItems_MaxIndex() == 1);
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].rid == 0 && Globals.uCurrentThemeIndex == 0);
    failSecondTheme = false;
    directoryExists = false;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 0 && Theme_Files[1].styleFilePath.empty());
    directoryExists = true;
    failNewAt = 2; // the join inside Path_AppendText
    int const beforeDirectoryFailure = diagnostics;
    _FillThemesMenuTable();
    CHECK(!failNewAt && diagnostics == beforeDirectoryFailure + 1 && ThemesItems_MaxIndex() == 0);
    _FillThemesMenuTable();

    Settings.SaveSettings = true;
    Globals.uCurrentThemeIndex = 1;
    failExportPreparation = true;
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 1 && resets == 0 && imports == 0 && exports == 0 && Globals.uCurrentThemeIndex == 1);
    failExportPreparation = false;
    failImportPreparation = true;
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 2 && resets == 1 && imports == 0 && exports == 1 && Globals.uCurrentThemeIndex == 1);
    failImportPreparation = false;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(imported == L"C:\\App\\themes\\Second.ini" && exported == L"C:\\App\\themes\\First.ini");
    CHECK(Globals.uCurrentThemeIndex == 2 && resets == 2);

    int const oldExports = exports;
    exported.clear();
    Style_SaveSettings(false);
    CHECK(exports == oldExports + 1 && exported == L"C:\\App\\themes\\Second.ini");
    CHECK(Style_ImportTheme(1) && imported == L"C:\\App\\themes\\First.ini");
    CHECK(Style_ImportTheme(-1) && imported == L"factory");
    fileExists = false;
    int const oldImports = imports;
    CHECK(!Style_ImportTheme(1) && imports == oldImports);
    fileExists = true;
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG - 1));
    CHECK(Globals.uCurrentThemeIndex == 0 && imported == L"factory");
    int const beforeStandardFailure = errors;
    int const beforeStandardExport = exports;
    failExportPreparation = true;
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(errors == beforeStandardFailure + 1 && exports == beforeStandardExport);
    failExportPreparation = false;
    CHECK(Globals.uCurrentThemeIndex == 0);
    CHECK(Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 1));
    CHECK(exports == beforeStandardExport + 1 && exported == L"C:\\App\\Notepad3.ini");
    CHECK(Globals.uCurrentThemeIndex == 1);

    LPCWSTR const exportPath = L"C:\\App\\themes\\new.ini";
    fileExists = false;
    bool preparationFailed = true;
    CHECK(TestRealExport(exportPath, false, &preparationFailed) && !preparationFailed);
    CHECK(creationDisposition == OPEN_ALWAYS && !concurrentFileTruncated);
    int const beforeExportFailure = diagnostics;
#if THEME_PATH_TEXT
    failNew = true;
    CHECK(!TestRealExport(exportPath, false, &preparationFailed));
    CHECK(preparationFailed && !failNew && diagnostics == beforeExportFailure + 1);
#else
    failHeapAt = 1;
    CHECK(!TestRealExport(exportPath, false, &preparationFailed));
    CHECK(preparationFailed && !failHeapAt && diagnostics == beforeExportFailure + 1);
#endif
    creationDisposition = 0;
    CHECK(!TestRealExport(L"", false, &preparationFailed) && !preparationFailed && creationDisposition == 0);

    preparationFailed = true;
    CHECK(TestRealImport(L"", &preparationFailed) && !preparationFailed && cacheReads == 1);
    CHECK(TestRealImport(exportPath, &preparationFailed) && !preparationFailed && cacheReads == 2);
#if !THEME_PATH_TEXT
    int const beforeImportFailure = diagnostics;
    failHeapAt = 1;
    CHECK(!TestRealImport(exportPath, &preparationFailed));
    CHECK(preparationFailed && !failHeapAt && diagnostics == beforeImportFailure + 1 && cacheReads == 2);
#endif

    ThemesItems_Release();
    std::printf("Theme path checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
