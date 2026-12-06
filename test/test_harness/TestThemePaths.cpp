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
#include <vector>

#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Styles.h"
GLOBALS_T Globals{};
SETTINGS_T Settings{};
FLAGS_T Flags{};
PATHS_T Paths{};

#define IDM_THEMES_STD_CFG 37002

static bool failNew;
static int failNewAt;
static int diagnostics, errors, resets, imports, exports;
static bool directoryExists = true;
static bool fileExists = true;
static bool failThemeListing;
static bool failExportPreparation;
static bool failLengthNew;
static int cacheReads;
static int themeCount = 2;
static std::wstring imported, exported;
static DWORD creationDisposition;
static bool concurrentFileTruncated;

void* operator new(size_t size) {
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (failLengthNew) { failLengthNew = false; throw std::length_error("injected"); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static DWORD TestFileAttributes(LPCWSTR path) {
    size_t const length = wcslen(path);
    if (length >= 7 && wcscmp(path + length - 7, L"\\themes") == 0) {
        return directoryExists ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
    }
    return fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
static std::wstring failQueryPath;
static DWORD reportedError;
static DWORD TestQueryAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data) {
    *data = {};
    if (failQueryPath == path) { return ERROR_ACCESS_DENIED; }
    data->dwFileAttributes = TestFileAttributes(path);
    return ERROR_SUCCESS;
}
static std::wstring listedDirectory;
// a listing failure keeps the names listed before it, as Path_ListFilesText does
static DWORD TestListFiles(LPCWSTR directory, std::vector<std::wstring>& names) {
    listedDirectory = directory;
    if (themeCount >= 1) { names.emplace_back(L"First.ini"); }
    names.emplace_back(L"notes.txt");
    if (failThemeListing) { return ERROR_ACCESS_DENIED; }
    if (themeCount >= 2) { names.emplace_back(L"Second.ini"); }
    if (themeCount >= 3) { names.emplace_back(L"Third.INI"); } // the extension matches case-insensitively
    return ERROR_SUCCESS;
}
static void TestGetLngString(int, LPWSTR text, int capacity) { StringCchCopyW(text, capacity, L"Standard Config"); }
static bool TestCreateIniFile(LPCWSTR, DWORD*) { return true; }
static bool TestImport(LPCWSTR path) {
    ++imports;
    imported = *path ? path : L"factory";
    return true;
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
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static BOOL TestIsWindow(HWND) { return FALSE; }
static BOOL TestCheckMenu(HMENU, UINT, UINT, UINT, UINT) { return TRUE; }
static void TestResetLexer(HWND) {}
static void TestUpdateMargins(bool) {}
static void TestUpdateUI(HWND) {}
static int TestComparePaths(LPCWSTR, LPCWSTR, LPCWSTR, bool, bool) { return 1; }
static DWORD TestNormalizeText(std::wstring&, LPCWSTR, bool, bool, bool) { return ERROR_SUCCESS; }
static HANDLE TestCreateFileText(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD disposition, DWORD, HANDLE) {
    creationDisposition = disposition;
    concurrentFileTruncated = disposition == CREATE_ALWAYS;
    return reinterpret_cast<HANDLE>(1);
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

#define Path_GetFileAttributesPath TestFileAttributes
#define Path_QueryAttributesPath TestQueryAttributes
#define Path_ListFilesText TestListFiles
#define GetLngString TestGetLngString
#define CreateIniFile TestCreateIniFile
#define Style_ImportFromFile TestImport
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
#define Path_NormalizeText TestNormalizeText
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
    Paths.IniFile = L"C:\\App\\Notepad3.ini";
    Paths.IniFileDefault = L"C:\\Fallback\\Notepad3.ini";
    StringCchCopyW(Settings.CurrentThemeName, COUNTOF(Settings.CurrentThemeName), L"Second");
    _FillThemesMenuTable();
    CHECK(Theme_Files[0].styleFilePath == L"C:\\App\\Notepad3.ini");
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].styleFilePath == L"C:\\App\\themes\\Second.ini");
    CHECK(Globals.uCurrentThemeIndex == 2 && ThemesItems_MaxIndex() == 2);
    CHECK(listedDirectory == L"C:\\App\\themes");

    themeCount = 3;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 3 && Theme_Files[3].styleFilePath == L"C:\\App\\themes\\Third.INI");
    CHECK(wcscmp(Theme_Files[3].szName, L"Third") == 0);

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
    failThemeListing = true;
    int const oldLogs = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == oldLogs + 1 && ThemesItems_MaxIndex() == 1);
    CHECK(Theme_Files[1].styleFilePath == L"C:\\App\\themes\\First.ini");
    CHECK(Theme_Files[2].rid == 0 && Globals.uCurrentThemeIndex == 0);
    failThemeListing = false;
    directoryExists = false;
    _FillThemesMenuTable();
    CHECK(ThemesItems_MaxIndex() == 0 && Theme_Files[1].styleFilePath.empty());
    directoryExists = true;
    failQueryPath = L"C:\\App\\themes";
    int const beforeDirectoryQuery = diagnostics;
    _FillThemesMenuTable();
    CHECK(diagnostics == beforeDirectoryQuery + 1 && ThemesItems_MaxIndex() == 0);
    failQueryPath.clear();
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
    // A failed query abandons the switch: of the selected theme after saving, of the current one before.
    failQueryPath = L"C:\\App\\themes\\Second.ini";
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 2 && reportedError == ERROR_ACCESS_DENIED && resets == 1 && imports == 0 && exports == 1 && Globals.uCurrentThemeIndex == 1);
    failQueryPath = L"C:\\App\\themes\\First.ini";
    CHECK(!Style_DynamicThemesMenuCmd(IDM_THEMES_STD_CFG + 2));
    CHECK(errors == 3 && reportedError == ERROR_ACCESS_DENIED && resets == 1 && exports == 1 && Globals.uCurrentThemeIndex == 1);
    failQueryPath.clear();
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
    failQueryPath = L"C:\\App\\themes\\First.ini";
    int const beforeImportQuery = errors;
    CHECK(!Style_ImportTheme(1) && imports == oldImports && errors == beforeImportQuery + 1 && reportedError == ERROR_ACCESS_DENIED);
    failQueryPath.clear();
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
    failNew = true;
    CHECK(!TestRealExport(exportPath, false, &preparationFailed));
    CHECK(preparationFailed && !failNew && diagnostics == beforeExportFailure + 1);
    failLengthNew = true;
    CHECK(!TestRealExport(exportPath, false, &preparationFailed));
    CHECK(preparationFailed && !failLengthNew && diagnostics == beforeExportFailure + 2);
    creationDisposition = 0;
    CHECK(!TestRealExport(L"", false, &preparationFailed) && !preparationFailed && creationDisposition == 0);

    CHECK(TestRealImport(L"") && cacheReads == 1);
    CHECK(TestRealImport(exportPath) && cacheReads == 2);

    ThemesItems_Release();
    std::printf("Theme path checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
