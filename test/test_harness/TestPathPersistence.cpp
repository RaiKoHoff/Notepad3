#include <cstdio>
#include <cwchar>
#include <memory>
#include <new>
#include <stdexcept>
#include <shlobj.h>
#include "Config\Config.h"
#include "Encoding.h"
#include "Helpers.h"

SETTINGS_T Settings = {};
SETTINGS_T Defaults = {};
SETTINGS2_T Settings2 = {};
FLAGS_T Flags = {};
PATHS_T Paths = {};
extern "C" void TestSetPersistenceMode(int);
extern "C" void TestSetExpandMode(int);
extern "C" void TestFailHeap(int);
extern "C" bool TestHeapFailed();
extern "C" void TestFailNew(int);
extern "C" bool TestNewFailed();

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static int failDuplicate;
static LPWSTR Duplicate(LPCWSTR text)
{
    if (failDuplicate && --failDuplicate == 0) { return nullptr; }
    size_t const bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    LPWSTR const copy = static_cast<LPWSTR>(LocalAlloc(LMEM_FIXED, bytes));
    if (copy) { memcpy(copy, text, bytes); }
    return copy;
}

static WCHAR savedValue[1024];
static int saves;
static int deletes;
static WCHAR savedKey[64];
static WCHAR deletedKey[64];
static LPCWSTR settingValue;
static LPCWSTR redirectValue;
static struct { LPCWSTR Settings2_Section = L"Settings2"; } testConstants;
#define Constants testConstants
size_t IniFileGetString(LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    StringCchCopyW(output, capacity, redirectValue ? redirectValue : fallback);
    return wcslen(output);
}
static struct TestIni {
    LPCWSTR GetValue(LPCWSTR, LPCWSTR, LPCWSTR fallback) const {
        return settingValue ? settingValue : fallback;
    }
} s_INI;
bool IniSectionSetString(LPCWSTR, LPCWSTR key, LPCWSTR value)
{
    ++saves;
    StringCchCopyW(savedKey, ARRAYSIZE(savedKey), key);
    return SUCCEEDED(StringCchCopyW(savedValue, ARRAYSIZE(savedValue), value));
}
bool IniSectionDelete(LPCWSTR, LPCWSTR key, bool)
{
    ++deletes;
    return SUCCEEDED(StringCchCopyW(deletedKey, ARRAYSIZE(deletedKey), key));
}
static int diagnostics;
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static MRULIST base;
static MRULIST diskList;
static MRULIST savedList;
static int mergeSaves;
static void Clear(MRULIST& list)
{
    for (int i = 0; i < list.iSize; ++i) {
        if (list.pszItems[i]) { LocalFree(list.pszItems[i]); }
        if (list.pszBookMarks[i]) { LocalFree(list.pszBookMarks[i]); }
    }
    list = {};
}
static void CopyList(MRULIST& dst, const MRULIST& src)
{
    Clear(dst);
    dst = src;
    for (int i = 0; i < src.iSize; ++i) {
        dst.pszItems[i] = src.pszItems[i] ? Duplicate(src.pszItems[i]) : nullptr;
        dst.pszBookMarks[i] = src.pszBookMarks[i] ? Duplicate(src.pszBookMarks[i]) : nullptr;
    }
}
bool OpenSettingsFile(LPCSTR) { return true; }
bool CloseSettingsFile(LPCSTR, bool) { return true; }
LPMRULIST MRU_Create(LPCWSTR, int, int size) { base.iSize = size; return &base; }
bool MRU_Empty(LPMRULIST list, bool, bool)
{
    int const size = list->iSize;
    Clear(*list);
    list->iSize = size;
    return true;
}
size_t IniSectionGetString(LPCWSTR, LPCWSTR key, LPCWSTR fallback, LPWSTR output, size_t capacity)
{
    bool const bookmark = wcsncmp(key, L"BMRK", 4) == 0;
    int const index = _wtoi(key + (bookmark ? 4 : 0)) - 1;
    LPCWSTR value = fallback;
    if (index >= 0 && index < diskList.iSize) {
        LPCWSTR const stored = bookmark ? diskList.pszBookMarks[index] : diskList.pszItems[index];
        if (stored) { value = stored; }
    }
    return SUCCEEDED(StringCchCopyW(output, capacity, value)) ? wcslen(value) : 0;
}
int IniSectionGetInt(LPCWSTR, LPCWSTR key, int fallback)
{
    int const index = _wtoi(key + 3) - 1;
    if (index < 0 || index >= diskList.iSize) { return fallback; }
    if (wcsncmp(key, L"POS", 3) == 0) { return static_cast<int>(diskList.iCaretPos[index]); }
    if (wcsncmp(key, L"ANC", 3) == 0) { return static_cast<int>(diskList.iSelAnchPos[index]); }
    return diskList.iEncoding[index];
}
int Encoding_MapIniSetting(bool, int value) { return value; }
void MRU_Save(LPMRULIST list) { ++mergeSaves; CopyList(savedList, *list); }
bool MRU_Destroy(LPMRULIST list) { Clear(*list); return true; }
bool MRU_Add(LPMRULIST, LPCWSTR, cpi_enc_t, DocPos, DocPos, LPCWSTR) { return false; }

static int recentDocs;
static std::wstring recentPath;
static void TestAddToRecentDocs(UINT, LPCVOID path)
{
    ++recentDocs;
    recentPath = path ? static_cast<LPCWSTR>(path) : L"<null>";
}

#define StrDupW Duplicate
#define SHAddToRecentDocs TestAddToRecentDocs
#include "Persistence.inc"
#undef SHAddToRecentDocs
#undef StrDupW
#if INI_PATH_TEXT
static void _LoadRedirectDefaultDirectory(HPATHL ini) { _LoadRedirectDefaultDirectory(Path_Get(ini)); }
#endif
static void SaveDirectorySettings()
{
    LPCWSTR const IniSecSettings = L"test";
#include "DirectorySettingsSave.inc"
}

int main()
{
    TestSetPersistenceMode(1);
    Settings.PreserveCaretPos = true;
    Paths.ModuleDirectory = L"D:\\app";
    HPATHL path = Path_Allocate(L"D:\\app\\first.txt");
    CHECK(!Paths.ModuleDirectory.empty() && path);
    std::wstring setting = L"previous", defaultSetting = L"old-default";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"D:\\users\\desktop" && defaultSetting == L"D:\\users\\desktop");
    settingValue = L"\"child\\..\\folder\"";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting == L"D:\\app\\folder" && defaultSetting == L"D:\\users\\favorites");
    settingValue = L"";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.ModuleDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting.empty() && defaultSetting == L"D:\\users\\favorites");
    setting = L"previous"; defaultSetting = L"old-default";
    TestSetPersistenceMode(2);
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"D:\\app" && defaultSetting == L"old-default");
    Paths.WorkingDirectory = L"E:\\working";
    CHECK(_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Favorites, Paths.WorkingDirectory.c_str(), L"test", L"Favorites"));
    CHECK(setting == L"E:\\working" && defaultSetting == L"old-default");
    setting = L"previous";
    TestSetPersistenceMode(3);
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");
    TestSetPersistenceMode(1);
    settingValue = L"relative\\folder";
    for (int fault = 1; fault <= 32; ++fault) {
        TestFailNew(fault);
        bool const loaded = _LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir");
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(loaded);
            setting = L"previous";
            defaultSetting = L"old-default";
            break;
        }
        CHECK(!loaded && setting == L"previous" && defaultSetting == L"old-default");
    }
    TestSetExpandMode(1);
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");
    TestSetExpandMode(0);
    TestFailNew(1);
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(TestNewFailed() && setting == L"previous" && defaultSetting == L"old-default");
    std::wstring oversized(PATHLONG_MAX_CCH, L'x');
    settingValue = oversized.c_str();
    CHECK(!_LoadDirectorySetting(setting, defaultSetting, FOLDERID_Desktop, Paths.ModuleDirectory.c_str(), L"test", L"OpenWithDir"));
    CHECK(setting == L"previous" && defaultSetting == L"old-default");

    SetEnvironmentVariableW(L"NP3_TOOL_TEST", L"D:\\Tools");
    for (LPCWSTR input : { L"", L"\"\"C:\\Program Files\\browser.exe\"\"",
            L"\"%NP3_TOOL_TEST%\\browser.exe\" /option", L"%CSIDL:DESKTOP%\\browser.exe",
            L"'''quoted.exe'''" }) {
        std::wstring expected(input);
        if (!expected.empty()) {
            StrTrimW(expected.data(), L"\"'");
            expected.resize(wcslen(expected.c_str()));
        }
        HPATHL legacy = Path_Allocate(expected.c_str());
        CHECK(Path_ExpandEnvStringsChecked(legacy));
        settingValue = input;
        CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
        CHECK(Path_Get(legacy) && setting == Path_Get(legacy));
        Path_Release(legacy);
    }
    SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
    TestSetPersistenceMode(2);
    settingValue = L"%CSIDL:DESKTOP%\\tool.exe";
    HPATHL legacyFallback = Path_Allocate(settingValue);
    CHECK(Path_ExpandEnvStringsChecked(legacyFallback));
    CHECK(_LoadToolSetting(setting, L"test", L"filebrowser.exe"));
    CHECK(Path_Get(legacyFallback) && setting == Path_Get(legacyFallback));
    Path_Release(legacyFallback);
    setting = L"previous";
    TestSetPersistenceMode(3);
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    TestSetPersistenceMode(1);
    settingValue = oversized.c_str();
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    settingValue = L"long enough to require allocation for the tool setting";
    TestFailNew(1);
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && TestNewFailed() && setting == L"previous");
    TestSetExpandMode(1);
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    TestSetExpandMode(0);
    std::wstring largeEnv(PATHLONG_MAX_CCH - 10, L'x');
    CHECK(SetEnvironmentVariableW(L"NP3_TOOL_TEST", largeEnv.c_str()));
    settingValue = L"%NP3_TOOL_TEST%\\browser.exe";
    CHECK(!_LoadToolSetting(setting, L"test", L"filebrowser.exe") && setting == L"previous");
    SetEnvironmentVariableW(L"NP3_TOOL_TEST", nullptr);
    settingValue = nullptr;
    std::wstring directorySetting = L"previous";
    CHECK(_PrepareDefaultDirectory(directorySetting, L"\"relative\\folder\"", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"relative\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"relative\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"\"child\\..\\folder\"", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting == L"D:\\app\\folder");
    CHECK(_PrepareDefaultDirectory(directorySetting, L"", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting.empty());
    directorySetting = L"previous";
    int const logsBeforeOversized = diagnostics;
    CHECK(!_PrepareDefaultDirectory(directorySetting, oversized.c_str(), L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"previous" && diagnostics == logsBeforeOversized + 1);
    for (int fault = 1; fault <= 32; ++fault) {
        TestFailNew(fault);
        bool const prepared = _PrepareDefaultDirectory(directorySetting, L"child\\folder", L"DefaultDirectoryOverride", true, true, false);
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(prepared);
            directorySetting = L"previous";
            break;
        }
        CHECK(!prepared && directorySetting == L"previous");
    }
    TestSetExpandMode(1);
    CHECK(!_PrepareDefaultDirectory(directorySetting, L"child\\folder", L"DefaultDirectoryOverride", true, true, false));
    CHECK(directorySetting == L"previous");
    CHECK(!_PrepareDefaultDirectory(directorySetting, L"%UNKNOWN%\\folder", L"DefaultDirectory", true, false, true));
    CHECK(directorySetting == L"previous");
    TestSetExpandMode(0);
    TestFailNew(1);
    CHECK(!_PrepareDefaultDirectory(directorySetting, L"a sufficiently long directory setting to require allocation", L"DefaultDirectory", true, false, true));
    CHECK(TestNewFailed() && directorySetting == L"previous");
    Settings2.DefaultDirectory = L"previous";
    redirectValue = L"\"first\\directory\"";
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory == L"first\\directory");
    for (LPCWSTR input : { L"\"'mixed quotes'\"", L"%CSIDL:DESKTOP%\\folder" }) {
        HPATHL legacy = Path_Allocate(input);
        CHECK(Path_ExpandEnvStringsChecked(legacy));
        redirectValue = input;
        _LoadRedirectDefaultDirectory(path);
        CHECK(Path_Get(legacy) && Settings2.DefaultDirectory == Path_Get(legacy));
        Path_Release(legacy);
    }
    redirectValue = L"second\\directory";
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = L"";
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = nullptr;
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = L"\"\"";
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory.empty());
    Settings2.DefaultDirectory = L"second\\directory";
    redirectValue = oversized.c_str();
    _LoadRedirectDefaultDirectory(path);
    CHECK(Settings2.DefaultDirectory == L"second\\directory");
    TestFailNew(1);
    _LoadRedirectDefaultDirectory(path);
    CHECK(TestNewFailed() && Settings2.DefaultDirectory == L"second\\directory");
    redirectValue = nullptr;
    Settings.OpenWithDir = L"D:\\app\\other";
    Defaults.OpenWithDir = L"D:\\users\\desktop";
    Settings.FavoritesDir = Defaults.FavoritesDir = L"D:\\users\\favorites";
    SaveDirectorySettings();
    CHECK(saves == 1 && wcscmp(savedKey, L"OpenWithDir") == 0 && wcscmp(savedValue, L"other\\") == 0);
    CHECK(deletes == 2 && wcscmp(deletedKey, L"DefaultDirectoryOverride") == 0);
    Settings.OpenWithDir = Defaults.OpenWithDir;
    Settings.FavoritesDir = L"D:\\app\\favorites";
    SaveDirectorySettings();
    CHECK(saves == 2 && wcscmp(savedKey, L"Favorites") == 0 && wcscmp(savedValue, L"favorites\\") == 0);
    CHECK(deletes == 4 && wcscmp(deletedKey, L"DefaultDirectoryOverride") == 0);
    Settings.OpenWithDir = Defaults.OpenWithDir;
    Settings.FavoritesDir = Defaults.FavoritesDir;
    Settings.DefaultDirectoryOverride = L"child\\..\\folder";
    SaveDirectorySettings();
    CHECK(saves == 3 && wcscmp(savedKey, L"DefaultDirectoryOverride") == 0 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    Settings.DefaultDirectoryOverride.clear();
    saves = 0;
    CHECK(_SavePathSettingText(L"test", L"path", Path_Get(path), true));
    CHECK(saves == 1 && wcscmp(savedValue, L"first.txt\\") == 0);
    CHECK(_SavePathSettingText(L"test", L"path", L"D:\\app\\first.txt", true));
    CHECK(saves == 2 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(3);
    CHECK(!_SavePathSettingText(L"test", L"path", Path_Get(path), true));
    CHECK(saves == 2 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(1);
    CHECK(Path_Reset(path, L"child\\..\\folder") > 0);
    CHECK(_SavePathSettingText(L"test", L"path", Path_Get(path), false));
    CHECK(saves == 3 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(1);
    CHECK(!_SavePathSettingText(L"test", L"path", Path_Get(path), false));
    CHECK(saves == 3 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(0);
    CHECK(Path_Reset(path, L"D:\\app\\first.txt") > 0);

    MRULIST list = {};
    list.iSize = 3;
    bool already = true;
    CHECK(MRU_AddPathChecked(&list, Path_Get(path), false, false, 1, 10, 11, L"first", &already));
    CHECK(!already && wcscmp(list.pszItems[0], L"D:\\app\\first.txt") == 0);
    CHECK(Path_Reset(path, L"D:\\app\\second.txt") > 0);
    CHECK(MRU_AddPathChecked(&list, Path_Get(path), false, false, 2, 20, 21, L"second", &already));
    CHECK(!already && wcscmp(list.pszBookMarks[1], L"first") == 0);
    CHECK(Path_Reset(path, L"D:\\app\\first.txt") > 0);
    CHECK(MRU_AddPathChecked(&list, Path_Get(path), false, false, 3, 30, 31, list.pszBookMarks[1], &already));
    CHECK(already && wcscmp(list.pszBookMarks[0], L"first") == 0);
    CHECK(wcscmp(list.pszItems[1], L"D:\\app\\second.txt") == 0);
    for (int fault = 1; fault <= 2; ++fault) {
        LPWSTR const oldItem = list.pszItems[0];
        LPWSTR const oldMarks = list.pszBookMarks[0];
        failDuplicate = fault;
        CHECK(!MRU_AddPathChecked(&list, Path_Get(path), false, false, 4, 40, 41, oldMarks, &already));
        CHECK(failDuplicate == 0);
        CHECK(list.pszItems[0] == oldItem && list.pszBookMarks[0] == oldMarks);
        CHECK(list.iCaretPos[0] == 30 && wcscmp(list.pszItems[1], L"D:\\app\\second.txt") == 0);
    }
    TestFailNew(1);
    CHECK(!MRU_AddPathChecked(&list, Path_Get(path), false, false, 4, 40, 41, list.pszBookMarks[0], &already));
    CHECK(TestNewFailed());
    CHECK(list.iCaretPos[0] == 30 && wcscmp(list.pszBookMarks[0], L"first") == 0);
    int index = -1;
    CHECK(!MRU_AddPathChecked(&list, NULL, false, false, 5, 50, 51, NULL, &already));
    CHECK(!already && list.iCaretPos[0] == 30 && wcscmp(list.pszItems[0], L"D:\\app\\first.txt") == 0);
    CHECK(!MRU_FindPath(&list, NULL, &index));
    CHECK(MRU_FindPath(&list, L"D:\\app\\second.txt", &index) && index == 1);

    Flags.ShellUseSystemMRU = true;
    AddFilePathToRecentDocs(L"D:\\app\\sub\\..\\first.txt");
    CHECK(recentDocs == 1 && recentPath == L"D:\\app\\first.txt");
    AddFilePathToRecentDocs(L"");
    AddFilePathToRecentDocs(NULL);
    CHECK(recentDocs == 1);
    // A null path would clear the user's whole recent-documents list.
    for (int fault = 1; fault <= 32; ++fault) {
        int const logs = diagnostics;
        TestFailNew(fault);
        AddFilePathToRecentDocs(L"D:\\app\\first.txt");
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(recentDocs == 2);
            break;
        }
        CHECK(recentDocs == 1 && diagnostics == logs + 1);
    }
    Flags.ShellUseSystemMRU = false;

    CopyList(diskList, list);
    list.iCaretPos[0] = 50;
    list.bDirty[0] = false;
    list.iCaretPos[1] = 60;
    list.bDirty[1] = true;
    CHECK(MRU_MergeSave(&list, true, false, false));
    CHECK(wcscmp(savedList.pszItems[0], L"D:\\app\\first.txt") == 0);
    CHECK(savedList.iCaretPos[0] == 30 && savedList.iCaretPos[1] == 60);
    CHECK(wcscmp(savedList.pszBookMarks[0], L"first") == 0);
    for (int fault : {3, 4}) {
        failDuplicate = fault;
        CHECK(!MRU_MergeSave(&list, true, false, false));
        CHECK(failDuplicate == 0 && mergeSaves == 1);
    }
    CopyList(diskList, list);
    MRULIST incoming = {};
    incoming.iSize = 3;
    incoming.pszItems[0] = Duplicate(L"%CSIDL:DESKTOP%\\failed.txt");
    incoming.bDirty[0] = true;
    TestSetPersistenceMode(3);
    CHECK(MRU_MergeSave(&incoming, true, true, true));
    CHECK(wcscmp(savedList.pszItems[0], L"D:\\app\\first.txt") == 0);
    CHECK(wcscmp(savedList.pszItems[1], L"D:\\app\\second.txt") == 0);
    TestSetPersistenceMode(1);
    Clear(incoming);
    Clear(list);
    Clear(diskList);
    Clear(savedList);
    Path_Release(path);
    std::printf("Persistence checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
