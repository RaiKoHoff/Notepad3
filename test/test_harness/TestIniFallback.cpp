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
static bool TestExists(HPATHL) { return exists; }
static bool TestCheck(HPATHL) { ++iniCheckCalls; return checkSuccess; }
static void TestLoadRedirect(HPATHL) {}
static size_t TestReadRedirect(HPATHL, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR output, size_t count)
{
    LPCWSTR value = (redirectReads++ && secondRedirectValue) ? secondRedirectValue : redirectValue;
    StringCchCopyW(output, count, value);
    return wcslen(output);
}
static bool TestExpand(HPATHL) { return expandSuccess; }
static bool TestRelative(HPATHL) { return relative; }
static bool TestRelativeToApp(HPATHL, bool, bool, bool) { return relativeSuccess; }
static bool TestCanonicalize(HPATHL, LPCWSTR) { return true; }
static size_t TestNormalize(HPATHL path, LPCWSTR, bool, bool) { return Path_GetLength(path); }
static bool TestCreateIni(HPATHL path, DWORD* size)
{
    ++creates;
    createdPath = Path_Get(path) ? Path_Get(path) : L"";
    if (failNewOnCreate) { failNewOnCreate = false; TestFailNew(1); }
    if (size) { *size = 0; }
    return createSuccess;
}
static DWORD TestAttributes(HPATHL) { return FILE_ATTRIBUTE_NORMAL; }
static bool TestSetAttributes(HPATHL, DWORD) { return true; }
static bool TestAccess(HPATHL, DWORD) { return true; }
static bool TestSave(bool) { ++saves; return true; }
static LONG TestMessage(UINT, LPCWSTR, UINT, ...) { ++warnings; return IDYES; }
static bool TestYes(LONG answer) { return LOWORD(answer) == IDYES; }
static DWORD TestError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }

#define Path_IsExistingFile TestExists
#define _CheckAndSetIniFile TestCheck
#define _LoadRedirectDefaultDirectory TestLoadRedirect
#define IniFileGetString TestReadRedirect
#define Path_ExpandEnvStringsChecked TestExpand
#define Path_IsRelative TestRelative
#define Path_RelativeToAppChecked TestRelativeToApp
#define Path_CanonicalizeExText TestCanonicalize
#define Path_NormalizeExText TestNormalize
#define CreateIniFile TestCreateIni
#define Path_GetFileAttributes TestAttributes
#define Path_SetFileAttributes TestSetAttributes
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
    Paths.IniFile = Path_Allocate(L"");
#if !STANDARD_INI_FALLBACK
    Paths.IniFileDefault = Path_Allocate(L"");
#endif

    TestSetCacheMode(1);
    HPATHL const appDirectory = Path_Allocate(NULL);
    CHECK(appDirectory != nullptr);
    Path_GetAppDirectory(appDirectory);
    CHECK(Path_IsNotEmpty(appDirectory));
    if (Path_Get(appDirectory)) { Paths.ModuleDirectory = Path_Get(appDirectory); }
    Path_Release(appDirectory);
    CHECK(Path_Reset(Paths.IniFile, L"*?") > 0);
    CHECK(!FindIniFile() && moduleEnvCalls == 1 && !moduleEnvNull);
    CHECK(wcscmp(moduleEnvValue, L"D:\\first") == 0);
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CHECK(!FindIniFile());
#if INI_MODULE_DIRECTORY_TEXT
        CHECK(!TestHeapFailed() && !moduleEnvNull && wcscmp(moduleEnvValue, L"D:\\first") == 0);
        TestFailHeap(0);
#else
        CHECK(TestHeapFailed() && moduleEnvNull);
#endif
    }
    CHECK(moduleEnvCalls == 3 && wcscmp(Path_Get(Paths.IniFile), L"*?") == 0);
    CHECK(iniCheckCalls == 0);
    CHECK(Path_Reset(Paths.IniFile, L"C:\\chosen.ini") > 0);
    checkSuccess = true;
    CHECK(FindIniFile() && iniCheckCalls == 1 && wcscmp(Path_Get(Paths.IniFile), L"C:\\chosen.ini") == 0);
    checkSuccess = false;
    Path_Empty(Paths.IniFile, false);
    CHECK(!FindIniFile() && iniCheckCalls == 3);
    CHECK(wcscmp(Path_Get(Paths.IniFile), L"D:\\first\\Notepad3.ini") == 0);
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(0);
    Paths.ModuleDirectory = L"C:\\App";

    SetFallback(L"C:\\old.ini");
    Path_Reset(Paths.IniFile, L"*?");
    CHECK(!TestIniFile() && Path_IsEmpty(Paths.IniFile) && !*GetFallback());

    Path_Reset(Paths.IniFile, L"C:\\missing.ini");
    exists = false;
    CHECK(!TestIniFile() && Path_IsEmpty(Paths.IniFile));
    CHECK(wcscmp(GetFallback(), L"C:\\missing.ini") == 0);

    Path_Reset(Paths.IniFile, L"C:\\admin.ini");
    exists = true;
    createSuccess = false;
    creates = 0;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    CHECK(creates == 1 && createdPath == redirectValue);
    CHECK(wcscmp(GetFallback(), redirectValue) == 0);
    CHECK(wcscmp(Path_Get(Paths.IniFile), L"C:\\admin.ini") == 0);
    Globals.bCanSaveIniFile = true;
    saves = 0;
    CmdSaveSettingsNow();
    CHECK(creates == 1 && saves == 1 && wcscmp(GetFallback(), redirectValue) == 0);

    Path_Empty(Paths.IniFile, false);
    createSuccess = false;
    CmdSaveSettingsNow();
    CHECK(creates == 2 && Path_IsEmpty(Paths.IniFile) && wcscmp(GetFallback(), redirectValue) == 0);
    createSuccess = true;
    CmdSaveSettingsNow();
    CHECK(creates == 3 && createdPath == redirectValue && !*GetFallback());
    CHECK(wcscmp(Path_Get(Paths.IniFile), redirectValue) == 0 && Globals.bIniFileFromScratch);

#if STANDARD_INI_FALLBACK
    SetFallback(L"C:\\previous\\fallback.ini");
    Path_Reset(Paths.IniFile, L"C:\\long-missing-settings-directory\\Notepad3.ini");
    exists = false;
    int const beforeMissingFailure = diagnostics;
    TestFailNew(1);
    CHECK(!TestIniFile() && TestNewFailed());
    CHECK(Path_IsEmpty(Paths.IniFile) && !*GetFallback() && diagnostics == beforeMissingFailure + 1);

    SetFallback(L"C:\\previous\\fallback.ini");
    Path_Reset(Paths.IniFile, L"C:\\admin.ini");
    redirectValue = L"C:\\long-redirect-settings-directory\\Notepad3.ini";
    exists = true;
    createSuccess = false;
    int const beforeRedirectFailure = diagnostics;
    failNewOnCreate = true;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    CHECK(TestNewFailed() && !*GetFallback() && diagnostics == beforeRedirectFailure + 1);
    CHECK(wcscmp(Path_Get(Paths.IniFile), L"C:\\admin.ini") == 0);

    SetFallback(redirectValue);
    Path_Empty(Paths.IniFile, false);
    int const beforeCreates = creates;
    int const beforeErrors = errors;
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CmdSaveSettingsNow();
        CHECK(TestHeapFailed() && creates == beforeCreates && errors == beforeErrors + failure);
        CHECK(Path_IsEmpty(Paths.IniFile) && wcscmp(GetFallback(), redirectValue) == 0);
    }
    Path_Release(Paths.IniFile);
    Paths.IniFile = nullptr;
    CmdSaveSettingsNow();
    CHECK(reportedError == ERROR_INVALID_HANDLE && creates == beforeCreates);
    CHECK(wcscmp(GetFallback(), redirectValue) == 0);
#endif

    Paths.IniFile = Paths.IniFile ? Paths.IniFile : Path_Allocate(L"");
    Path_Reset(Paths.IniFile, L"C:\\admin.ini");
    exists = true;
    createSuccess = false;
    std::wstring boundary(PATHLONG_MAX_CCH - 1, L'x');
    redirectValue = boundary.c_str();
    int const beforeBoundary = creates;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    CHECK(creates == beforeBoundary + 1 && createdPath == boundary);
    SetFallback(L"C:\\existing-fallback.ini");
    std::wstring oversized(PATHLONG_MAX_CCH, L'x');
    redirectValue = oversized.c_str();
    int const beforeOversized = creates;
    int const beforeOversizedDiagnostics = diagnostics;
    bool const redirected = _HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1);
    CHECK(!redirected && creates == beforeOversized);
    CHECK(diagnostics == beforeOversizedDiagnostics + 1);
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);
    CHECK(wcscmp(Path_Get(Paths.IniFile), L"C:\\admin.ini") == 0);

    redirectValue = L"";
    int const beforeEmpty = diagnostics;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    CHECK(creates == beforeOversized && diagnostics == beforeEmpty);

    redirectValue = L"C:\\long-redirect-settings-directory\\Notepad3.ini";
    int const beforePreparation = creates;
    int const beforeDiagnostics = diagnostics;
    TestFailNew(1);
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1) && TestNewFailed());
    TestFailLength();
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1) && TestLengthFailed());
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1) && TestHeapFailed());
    }
    expandSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    expandSuccess = true;
    relative = true;
    relativeSuccess = false;
    CHECK(!_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 1));
    relative = false;
    relativeSuccess = true;
    CHECK(creates == beforePreparation && diagnostics == beforeDiagnostics + 6);
    CHECK(wcscmp(Path_Get(Paths.IniFile), L"C:\\admin.ini") == 0);
    CHECK(wcscmp(GetFallback(), L"C:\\existing-fallback.ini") == 0);

    checkSuccess = true;
    redirectReads = 0;
    secondRedirectValue = oversized.c_str();
    int const beforeChain = diagnostics;
    CHECK(_HandleIniFileRedirect(L"Notepad3", L"Notepad3.ini", Paths.IniFile, 2));
    CHECK(wcscmp(Path_Get(Paths.IniFile), redirectValue) == 0);
    CHECK(creates == beforePreparation && diagnostics == beforeChain + 1);
    Path_Release(Paths.IniFile);
#if !STANDARD_INI_FALLBACK
    Path_Release(Paths.IniFileDefault);
#endif
    std::printf("INI fallback characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
