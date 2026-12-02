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
static int creates, saves, warnings, diagnostics, errors;
static DWORD reportedError;
static std::wstring createdPath;
static LPCWSTR redirectValue = L"C:\\User\\Notepad3.ini";
extern "C" void TestFailHeap(int);
extern "C" bool TestHeapFailed();
extern "C" void TestFailNew(int);
extern "C" bool TestNewFailed();

extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }
static bool TestExists(HPATHL) { return exists; }
static bool TestCheck(HPATHL) { return false; }
static void TestLoadRedirect(HPATHL) {}
static size_t TestReadRedirect(HPATHL, LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR output, size_t count)
{
    return SUCCEEDED(StringCchCopyW(output, count, redirectValue)) ? wcslen(output) : 0;
}
static void TestExpand(HPATHL) {}
static bool TestRelative(HPATHL) { return false; }
static void TestRelativeToApp(HPATHL, bool, bool, bool) {}
static bool TestCanonicalize(HPATHL, LPCWSTR) { return true; }
static size_t TestNormalize(HPATHL path, LPCWSTR, bool, bool) { return Path_GetLength(path); }
static bool TestCreateIni(HPATHL path, DWORD* size)
{
    ++creates;
    createdPath = Path_Get(path) ? Path_Get(path) : L"";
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
#define Path_ExpandEnvStrings TestExpand
#define Path_IsRelative TestRelative
#define Path_RelativeToApp TestRelativeToApp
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
#define IDS_MUI_CREATEINI_FAIL 1
#define IDS_MUI_INIFILE_READONLY 2
#define IDS_MUI_SAVEDSETTINGS 3
#define IDS_MUI_WRITEINI_FAIL 4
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
    TestFailNew(1);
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

    Path_Release(Paths.IniFile);
#if !STANDARD_INI_FALLBACK
    Path_Release(Paths.IniFileDefault);
#endif
    std::printf("INI fallback characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
