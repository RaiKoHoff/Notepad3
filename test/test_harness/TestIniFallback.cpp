#include <windows.h>
#include <shlobj.h>
#include <strsafe.h>
#include <cstdio>
#include <new>
#include <stdexcept>
#include <string>

extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
FLAGS_T Flags{};
PATHS_T Paths{};
CONSTANTS_T const Constants{};
}

static bool exists;
static bool createSuccess;
static bool failNewOnCreate;
static bool checkSuccess;
static bool expandSuccess = true;
static bool relative;
static bool relativeSuccess = true;
static int creates, saves, warnings, diagnostics, errors;
static DWORD reportedError;
static std::wstring createdPath;
static LPCWSTR redirectValue = L"C:\\User\\Notepad3.ini";
static LPCWSTR secondRedirectValue;
static int redirectReads;
extern "C" void TestFailHeap(int);
extern "C" bool TestHeapFailed();
extern "C" void TestFailNew(int);
extern "C" bool TestNewFailed();
extern "C" void TestFailLength();
extern "C" bool TestLengthFailed();
extern "C" void TestSetCacheMode(int);

extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }
static int moduleEnvCalls;
static bool moduleEnvNull;
static WCHAR moduleEnvValue[PATHLONG_MAX_CCH];
static int iniCheckCalls;
static BOOL WINAPI TestSetEnvironmentVariable(LPCWSTR name, LPCWSTR value)
{
    ++moduleEnvCalls;
    moduleEnvNull = !value;
    if (wcscmp(name, NOTEPAD3_MODULE_DIR_ENV_VAR) != 0) { return FALSE; }
    StringCchCopyW(moduleEnvValue, ARRAYSIZE(moduleEnvValue), value ? value : L"");
    return TRUE;
}
#if INI_PATH_TEXT
static bool TestCheck(std::wstring&) { ++iniCheckCalls; return checkSuccess; }
static void TestLoadRedirect(LPCWSTR) {}
static bool TestExpandText(std::wstring&) { return expandSuccess; }
static bool TestRelativeText(LPCWSTR) { return relative; }
static bool TestRelativeToAppText(std::wstring&, bool, bool, bool) { return relativeSuccess; }
static bool TestCanonicalizeText(std::wstring&, LPCWSTR) { return true; }
static LPCWSTR normalizedValue;
static bool TestNormalizeText(std::wstring& path, LPCWSTR, bool, bool)
{
    if (normalizedValue) { path = normalizedValue; }
    return true;
}
#else
static bool TestExists(HPATHL) { return exists; }
static bool TestCheck(HPATHL) { ++iniCheckCalls; return checkSuccess; }
static void TestLoadRedirect(HPATHL) {}
#endif
static size_t TestReadRedirect(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR output, size_t count)
{
    LPCWSTR value = (redirectReads++ && secondRedirectValue) ? secondRedirectValue : redirectValue;
    StringCchCopyW(output, count, value);
    return wcslen(output);
}
#if !INI_PATH_TEXT
static bool TestExpand(HPATHL) { return expandSuccess; }
static bool TestRelative(HPATHL) { return relative; }
static bool TestRelativeToApp(HPATHL, bool, bool, bool) { return relativeSuccess; }
static bool TestCanonicalize(HPATHL, LPCWSTR) { return true; }
static LPCWSTR normalizedValue;
static size_t TestNormalize(HPATHL path, LPCWSTR, bool, bool)
{
    if (normalizedValue) { Path_Reset(path, normalizedValue); }
    return Path_GetLength(path);
}
#endif
static bool TestCreateIni(LPCWSTR path, DWORD* size)
{
    ++creates;
    createdPath = path ? path : L"";
    if (failNewOnCreate) { failNewOnCreate = false; TestFailNew(1); }
    if (size) { *size = 0; }
    return createSuccess;
}
#if INI_PATH_TEXT
static DWORD TestAttributes(LPCWSTR) { return exists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES; }
#else
static DWORD TestAttributes(LPCWSTR) { return FILE_ATTRIBUTE_NORMAL; }
#endif
static bool TestSetAttributes(LPCWSTR, DWORD) { return true; }
static bool TestAccess(LPCWSTR, DWORD) { return true; }
static bool TestSave(bool) { ++saves; return true; }
static LONG TestMessage(UINT, LPCWSTR, UINT, ...) { ++warnings; return IDYES; }
static bool TestYes(LONG answer) { return LOWORD(answer) == IDYES; }
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }

#define _CheckAndSetIniFile TestCheck
#define _LoadRedirectDefaultDirectory TestLoadRedirect
#define IniFileGetString TestReadRedirect
#if INI_PATH_TEXT
#define Path_ExpandEnvStringsText TestExpandText
#define Path_IsRelativePath TestRelativeText
#define Path_RelativeToAppText TestRelativeToAppText
#define Path_CanonicalizeText TestCanonicalizeText
#define Path_NormalizeText TestNormalizeText
#else
#define Path_IsExistingFile TestExists
#define Path_ExpandEnvStringsChecked TestExpand
#define Path_IsRelative TestRelative
#define Path_RelativeToAppChecked TestRelativeToApp
#define Path_CanonicalizeExText TestCanonicalize
#define Path_NormalizeExText TestNormalize
#endif
#define CreateIniFile TestCreateIni
#define Path_GetFileAttributesPath TestAttributes
#define Path_SetFileAttributesPath TestSetAttributes
#define CanAccessPath TestAccess
#define SaveAllSettings TestSave
#define InfoBoxLng TestMessage
#define IsYesOkay TestYes
#define InfoBoxLastError TestError
#define SetEnvironmentVariableW TestSetEnvironmentVariable
#define IDS_MUI_CREATEINI_FAIL 1
#define IDS_MUI_INIFILE_READONLY 2
#define IDS_MUI_SAVEDSETTINGS 3
#define IDS_MUI_WRITEINI_FAIL 4
#define SAPPNAME "Notepad3"
#include "IniFallback.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
#if INI_PATH_TEXT
static LPCWSTR Path_Get(const std::wstring& path) { return path.c_str(); }
static void Path_Reset(std::wstring& path, LPCWSTR text) { path = text; }
#endif

static void SetFallback(LPCWSTR text)
{
#if STANDARD_INI_FALLBACK
    Paths.IniFileDefault = text;
#else
    Path_Reset(Paths.IniFileDefault, text);
#endif
}
static LPCWSTR GetFallback()
{
#if STANDARD_INI_FALLBACK
    return Paths.IniFileDefault.c_str();
#else
    LPCWSTR text = Path_Get(Paths.IniFileDefault);
    return text ? text : L"";
#endif
}

int main()
{
    Paths.ModuleDirectory = L"C:\\App";
    createdPath.reserve(512);
#if !STANDARD_INI_FALLBACK
    Paths.IniFileDefault = Path_Allocate(L"");
#endif
    bool found = false;
    bool present = false;

    TestSetCacheMode(1);
    HPATHL const appDirectory = Path_Allocate(NULL);
    CHECK(appDirectory != nullptr);
    Path_GetAppDirectory(appDirectory);
    CHECK(Path_IsNotEmpty(appDirectory));
    if (Path_Get(appDirectory)) { Paths.ModuleDirectory = Path_Get(appDirectory); }
    Path_Release(appDirectory);
    Paths.IniFile = L"*?";
    CHECK(FindIniFile(&found) == ERROR_SUCCESS && !found && moduleEnvCalls == 1 && !moduleEnvNull);
    CHECK(wcscmp(moduleEnvValue, L"D:\\first") == 0);
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CHECK(FindIniFile(&found) == ERROR_SUCCESS && !found);
#if INI_MODULE_DIRECTORY_TEXT
        CHECK(!TestHeapFailed() && !moduleEnvNull && wcscmp(moduleEnvValue, L"D:\\first") == 0);
        TestFailHeap(0);
#else
        CHECK(TestHeapFailed() && moduleEnvNull);
#endif
    }
    CHECK(moduleEnvCalls == 3 && Paths.IniFile == L"*?");
    CHECK(iniCheckCalls == 0);
    Paths.IniFile = L"C:\\chosen.ini";
    checkSuccess = true;
    CHECK(FindIniFile(&found) == ERROR_SUCCESS && found && iniCheckCalls == 1 && Paths.IniFile == L"C:\\chosen.ini");
    checkSuccess = false;
    Paths.IniFile.clear();
    CHECK(FindIniFile(&found) == ERROR_SUCCESS && !found && iniCheckCalls == 3);
    CHECK(Paths.IniFile == L"D:\\first\\Notepad3.ini");
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(0);
    Paths.ModuleDirectory = L"C:\\App";

    // The resolved path is published only after a complete copy-in and store.
    checkSuccess = true;
    normalizedValue = L"C:\\normalized\\Notepad3.ini";
#if !INI_PATH_TEXT
    for (int failure = 1; failure <= 2; ++failure) {
        Paths.IniFile = std::wstring(L"C:\\a.ini");
        TestFailHeap(failure);
        CHECK(FindIniFile(&found) == ERROR_OUTOFMEMORY && TestHeapFailed() && !found && Paths.IniFile == L"C:\\a.ini");
        TestFailHeap(failure);
        CHECK(TestIniFile(&present) == ERROR_OUTOFMEMORY && TestHeapFailed() && !present && Paths.IniFile == L"C:\\a.ini");
    }
#endif
    Paths.IniFile = std::wstring(L"C:\\a.ini"); // drop capacity so storing must allocate
    TestFailNew(1);
    CHECK(FindIniFile(&found) == ERROR_OUTOFMEMORY && TestNewFailed() && !found && Paths.IniFile == L"C:\\a.ini");
    TestFailLength();
    CHECK(FindIniFile(&found) == ERROR_INSUFFICIENT_BUFFER && TestLengthFailed() && !found && Paths.IniFile == L"C:\\a.ini");
    exists = true;
    TestFailNew(1);
    CHECK(TestIniFile(&present) == ERROR_OUTOFMEMORY && TestNewFailed() && !present && Paths.IniFile == L"C:\\a.ini");
    CHECK(TestIniFile(&present) == ERROR_SUCCESS && present && Paths.IniFile == L"C:\\normalized\\Notepad3.ini");
    Paths.IniFile = std::wstring(L"C:\\a.ini");
    CHECK(FindIniFile(&found) == ERROR_SUCCESS && found && Paths.IniFile == L"C:\\normalized\\Notepad3.ini");
    normalizedValue = nullptr;
    checkSuccess = false;

    SetFallback(L"C:\\old.ini");
    Paths.IniFile = L"*?";
    CHECK(TestIniFile(&present) == ERROR_SUCCESS && !present && Paths.IniFile.empty() && !*GetFallback());

    Paths.IniFile = L"C:\\missing.ini";
    exists = false;
    CHECK(TestIniFile(&present) == ERROR_SUCCESS && !present && Paths.IniFile.empty());
    CHECK(wcscmp(GetFallback(), L"C:\\missing.ini") == 0);

#if INI_PATH_TEXT
    std::wstring admin(L"C:\\admin.ini");
#else
    HPATHL const admin = Path_Allocate(L"C:\\admin.ini");
#endif
    exists = true;
    createSuccess = false;
    creates = 0;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == 1 && createdPath == redirectValue);
    CHECK(wcscmp(GetFallback(), redirectValue) == 0);
    CHECK(wcscmp(Path_Get(admin), L"C:\\admin.ini") == 0);
    Paths.IniFile = L"C:\\admin.ini";
    Globals.bCanSaveIniFile = true;
    saves = 0;
    CmdSaveSettingsNow();
    CHECK(creates == 1 && saves == 1 && wcscmp(GetFallback(), redirectValue) == 0);

    Paths.IniFile.clear();
    createSuccess = false;
    CmdSaveSettingsNow();
    CHECK(creates == 2 && Paths.IniFile.empty() && wcscmp(GetFallback(), redirectValue) == 0);
    createSuccess = true;
    CmdSaveSettingsNow();
    CHECK(creates == 3 && createdPath == redirectValue && !*GetFallback());
    CHECK(Paths.IniFile == redirectValue && Globals.bIniFileFromScratch);

#if STANDARD_INI_FALLBACK
    SetFallback(L"C:\\previous\\fallback.ini");
    Paths.IniFile = L"C:\\long-missing-settings-directory\\Notepad3.ini";
    exists = false;
    int const beforeMissingFailure = diagnostics;
    TestFailNew(INI_PATH_TEXT ? 2 : 1); // after the text copy of the INI path: the fallback copy
    CHECK(TestIniFile(&present) == ERROR_SUCCESS && !present && TestNewFailed());
    CHECK(Paths.IniFile.empty() && !*GetFallback() && diagnostics == beforeMissingFailure + 1);

    SetFallback(L"C:\\previous\\fallback.ini");
    Path_Reset(admin, L"C:\\admin.ini");
    redirectValue = L"C:\\long-redirect-settings-directory\\Notepad3.ini";
    exists = true;
    createSuccess = false;
    int const beforeRedirectFailure = diagnostics;
    failNewOnCreate = true;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(TestNewFailed() && !*GetFallback() && diagnostics == beforeRedirectFailure + 1);
    CHECK(wcscmp(Path_Get(admin), L"C:\\admin.ini") == 0);

    SetFallback(redirectValue);
    Paths.IniFile.clear();
    int const beforeCreates = creates;
    int const beforeErrors = errors;
    TestFailNew(1);
    CmdSaveSettingsNow();
    CHECK(TestNewFailed() && creates == beforeCreates && errors == beforeErrors + 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(Paths.IniFile.empty() && wcscmp(GetFallback(), redirectValue) == 0);
    TestFailLength();
    CmdSaveSettingsNow();
    CHECK(TestLengthFailed() && creates == beforeCreates && errors == beforeErrors + 2 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    CHECK(Paths.IniFile.empty() && wcscmp(GetFallback(), redirectValue) == 0);
#endif

    Path_Reset(admin, L"C:\\admin.ini");
    exists = true;
    createSuccess = false;
    std::wstring boundary(PATHLONG_MAX_CCH - 1, L'x');
    redirectValue = boundary.c_str();
    int const beforeBoundary = creates;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == beforeBoundary + 1 && createdPath == boundary);
    SetFallback(L"C:\\existing-fallback.ini");
    std::wstring oversized(PATHLONG_MAX_CCH, L'x');
    redirectValue = oversized.c_str();
    int const beforeOversized = creates;
    int const beforeOversizedDiagnostics = diagnostics;
    bool const redirected = _HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1);
    CHECK(!redirected && creates == beforeOversized);
    CHECK(diagnostics == beforeOversizedDiagnostics + 1);
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);
    CHECK(wcscmp(Path_Get(admin), L"C:\\admin.ini") == 0);

    redirectValue = L"";
    int const beforeEmpty = diagnostics;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    CHECK(creates == beforeOversized && diagnostics == beforeEmpty);

    redirectValue = L"C:\\long-redirect-settings-directory\\Notepad3.ini";
    int const beforePreparation = creates;
    int const beforeDiagnostics = diagnostics;
    TestFailNew(1);
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1) && TestNewFailed());
    TestFailLength();
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1) && TestLengthFailed());
#if !INI_PATH_TEXT
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1) && TestHeapFailed());
    }
#endif
    expandSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    expandSuccess = true;
    relative = true;
    relativeSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 1));
    relative = false;
    relativeSuccess = true;
    CHECK(creates == beforePreparation && diagnostics == beforeDiagnostics + (INI_PATH_TEXT ? 4 : 6));
    CHECK(wcscmp(Path_Get(admin), L"C:\\admin.ini") == 0);
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);

    checkSuccess = true;
    redirectReads = 0;
    secondRedirectValue = oversized.c_str();
    int const beforeChain = diagnostics;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", admin, 2));
    CHECK(wcscmp(Path_Get(admin), redirectValue) == 0);
    CHECK(creates == beforePreparation && diagnostics == beforeChain + 1);
#if !INI_PATH_TEXT
    Path_Release(admin);
#endif
#if !STANDARD_INI_FALLBACK
    Path_Release(Paths.IniFileDefault);
#endif
    std::printf("INI fallback characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
