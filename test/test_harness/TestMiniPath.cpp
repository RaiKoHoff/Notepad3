#define NOMINMAX 1
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <commctrl.h>
#include <strsafe.h>
#include <pathcch.h>
#include <cstdio>
#include <string>
#include <string_view>
#include "Dlapi.h"
#include "Dialogs.h"
#include "minipath.h"
#include "Config.h"  // includes Helpers.h, which has no include guard

static int failures;
static int messageBoxes;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
#define CHECK_STR(actual, expected) CheckStr(__LINE__, (actual), (expected))

static void CheckStr(int line, std::wstring_view actual, std::wstring_view expected)
{
    if (actual != expected) {
        std::fwprintf(stderr, L"line %d: got \"%.*ls\", expected \"%.*ls\"\n", line,
                      static_cast<int>(actual.size()), actual.data(), static_cast<int>(expected.size()), expected.data());
        ++failures;
    }
}

// ---- MiniPath globals and the functions of units the harness does not compile ----

HINSTANCE g_hInstance = nullptr;
HMODULE g_hLngResContainer = nullptr;
WCHAR g_UsedLngLocaleName[LOCALE_NAME_MAX_LENGTH] = L"";
WCHAR g_wchIniFile[MAX_PATH] = L"";
WCHAR g_wchIniFile2[MAX_PATH] = L"";
WCHAR g_wchNP3IniFile[MAX_PATH] = L"";
SETTINGS_T Settings;
SETTINGS_T Defaults;
SETTINGS2_T Settings2;
int flagNoReuseWindow = 0;
int flagPortableMyDocs = 0;
int flagNoFadeHidden = 0;
int flagToolbarLook = 0;
int flagPosParam = 0;
HWND hwndMain = nullptr;
LPWSTR lpFilterArg = nullptr;

int DirList_GetItem(HWND, int, LPDLITEM) { return -1; }
LANGID GetLangIdByLocaleName(LPCWSTR) { return 0; }
bool GetUserPreferredLanguage(LPWSTR pszPrefLocaleName_out, int cchBuffer)
{
    if (cchBuffer > 0) { *pszPrefLocaleName_out = L'\0'; }
    return false;
}
DWORD MsgBoxLastError(LPCWSTR, DWORD) { ++messageBoxes; return 0; }

// ---- Fakes for TestMiniPathFaults.h ----

static std::wstring s_module;
static std::wstring s_windows;
static std::wstring s_documents;
static std::wstring s_appData;
static std::wstring s_profile;
static std::wstring s_desktop;

DWORD WINAPI TestMpGetModuleFileNameW(HMODULE, LPWSTR buffer, DWORD cch)
{
    if (s_module.size() >= cch) { return 0; }
    StringCchCopyW(buffer, cch, s_module.c_str());
    return static_cast<DWORD>(s_module.size());
}

UINT WINAPI TestMpGetWindowsDirectoryW(LPWSTR buffer, UINT cch)
{
    if (s_windows.size() >= cch) { return static_cast<UINT>(s_windows.size() + 1); }
    StringCchCopyW(buffer, cch, s_windows.c_str());
    return static_cast<UINT>(s_windows.size());
}

HRESULT WINAPI TestMpGetKnownFolderPath(REFKNOWNFOLDERID id, DWORD, HANDLE, PWSTR* path)
{
    *path = nullptr;
    std::wstring const* value = nullptr;
    if (id == FOLDERID_Documents) { value = &s_documents; }
    else if (id == FOLDERID_RoamingAppData) { value = &s_appData; }
    else if (id == FOLDERID_Profile) { value = &s_profile; }
    else if (id == FOLDERID_Desktop) { value = &s_desktop; }
    if (!value || value->empty()) { return E_FAIL; }
    size_t const bytes = (value->size() + 1) * sizeof(wchar_t);
    *path = static_cast<PWSTR>(CoTaskMemAlloc(bytes));
    if (!*path) { return E_OUTOFMEMORY; }
    CopyMemory(*path, value->c_str(), bytes);
    return S_OK;
}

// ---- Helpers ----

static std::wstring s_base;  // per-run root below the test executable
static std::wstring s_app;   // directory of the faked module

static void SetApp(std::wstring const& dir, LPCWSTR exeName = L"minipath.exe")
{
    s_app = dir;
    s_module = dir + L"\\" + exeName;
    SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
}

static void MakeDir(std::wstring const& dir) { SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr); }

static bool Exists(std::wstring const& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

static void WriteText(std::wstring const& path, char const* text)
{
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { std::fwprintf(stderr, L"cannot write %ls\n", path.c_str()); ++failures; return; }
    DWORD written = 0;
    WriteFile(file, text, static_cast<DWORD>(strlen(text)), &written, nullptr);
    CloseHandle(file);
}

static std::string ReadText(std::wstring const& path)
{
    std::string text;
    HANDLE const file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) { return text; }
    char buffer[4096];
    DWORD read = 0;
    while (ReadFile(file, buffer, sizeof(buffer), &read, nullptr) && read) { text.append(buffer, read); }
    CloseHandle(file);
    return text;
}

static std::wstring IniGet(std::wstring const& file, LPCWSTR section, LPCWSTR key)
{
    WCHAR value[MAX_PATH];
    IniFileGetString(file.c_str(), section, key, L"<none>", value, COUNTOF(value));
    return value;
}

static std::wstring Absolute(LPCWSTR src, bool expandEnv = false)
{
    WCHAR buffer[MAX_PATH];
    StringCchCopyW(buffer, COUNTOF(buffer), src);
    PathAbsoluteFromApp(buffer, nullptr, COUNTOF(buffer), expandEnv);
    return buffer;
}

static std::wstring Relative(std::wstring const& src, bool srcIsFile, bool unexpandEnv = false, bool unexpandMyDocs = false)
{
    WCHAR source[MAX_PATH];
    WCHAR result[MAX_PATH] = L"";
    StringCchCopyW(source, COUNTOF(source), src.c_str());
    PathRelativeToApp(source, result, COUNTOF(result), srcIsFile, unexpandEnv, unexpandMyDocs);
    return result;
}

// ---- Path functions ----

static void TestPathAbsoluteFromApp()
{
    SetApp(s_base + L"\\app");
    CHECK_STR(Absolute(L"sub\\file.txt"), s_app + L"\\sub\\file.txt");
    CHECK_STR(Absolute(L".\\sub\\..\\file.txt"), s_app + L"\\file.txt");
    CHECK_STR(Absolute(L"..\\other"), s_base + L"\\other");
    CHECK_STR(Absolute(L"c:\\foo\\.\\bar"), L"C:\\foo\\bar");
    CHECK_STR(Absolute(L"%CSIDL:MYDOCUMENTS%\\notes"), s_documents + L"\\notes");
    CHECK_STR(Absolute(L"%csidl:mydocuments%\\notes"), s_documents + L"\\notes");

    SetEnvironmentVariableW(L"MPTEST_DIR", (s_base + L"\\env").c_str());
    CHECK_STR(Absolute(L"%MPTEST_DIR%\\a", true), s_base + L"\\env\\a");
    CHECK_STR(Absolute(L"%MPTEST_DIR%\\a", false), s_app + L"\\%MPTEST_DIR%\\a");

    // A separate destination leaves the source unchanged.
    WCHAR source[MAX_PATH] = L"sub";
    WCHAR dest[MAX_PATH] = L"";
    PathAbsoluteFromApp(source, dest, COUNTOF(dest), false);
    CHECK_STR(source, L"sub");
    CHECK_STR(dest, s_app + L"\\sub");

    // A result over MAX_PATH fails to append, and canonicalizing the emptied buffer gives the root.
    std::wstring const longName(300, L'x');
    CHECK_STR(Absolute(longName.c_str()), L"\\");
}

static void TestPathRelativeToApp()
{
    SetApp(s_base + L"\\app");
    CHECK_STR(Relative(s_app + L"\\sub\\f.txt", true), L".\\sub\\f.txt");
    CHECK_STR(Relative(s_app + L"\\sub", false), L".\\sub");
    CHECK_STR(Relative(s_base + L"\\other\\f.txt", true), L"..\\other\\f.txt");
    CHECK_STR(Relative(L"sub\\f.txt", true), L"sub\\f.txt");

    // Another drive than the application's stays absolute.
    std::wstring const otherDrive = std::wstring(1, s_base[0] == L'Y' ? L'Z' : L'Y') + L":\\x\\f.txt";
    CHECK_STR(Relative(otherDrive, true), otherDrive);

    // The application on the Windows drive: nothing becomes relative.
    std::wstring const windows = s_windows;
    s_windows = s_base.substr(0, 2) + L"\\Windows";
    CHECK_STR(Relative(s_app + L"\\sub\\f.txt", true), s_app + L"\\sub\\f.txt");
    s_windows = windows;

    // Documents outside the application directory become %CSIDL:MYDOCUMENTS%.
    CHECK_STR(Relative(s_documents + L"\\notes\\a.txt", true, false, true), L"%CSIDL:MYDOCUMENTS%\\notes\\a.txt");
    CHECK_STR(Relative(s_documents + L"\\notes\\a.txt", true, false, false), L"..\\docs\\notes\\a.txt");
    CHECK_STR(Absolute(L"%CSIDL:MYDOCUMENTS%\\notes\\a.txt"), s_documents + L"\\notes\\a.txt");
    // ... but not when the application lies inside Documents.
    std::wstring const documents = s_documents;
    s_documents = s_base;
    CHECK_STR(Relative(s_base + L"\\other\\a.txt", true, false, true), L"..\\other\\a.txt");
    s_documents = documents;

    // In place when the destination is null.
    WCHAR inPlace[MAX_PATH];
    StringCchCopyW(inPlace, COUNTOF(inPlace), (s_app + L"\\x.txt").c_str());
    PathRelativeToApp(inPlace, nullptr, COUNTOF(inPlace), true, false, false);
    CHECK_STR(inPlace, L".\\x.txt");
}

static void TestStringHelpers()
{
    WCHAR canonical[MAX_PATH] = L"C:\\a\\.\\b\\..\\c";
    PathCanonicalizeEx(canonical);
    CHECK_STR(canonical, L"C:\\a\\c");

    WCHAR expand[MAX_PATH] = L"%MPTEST_DIR%\\x";
    ExpandEnvironmentStringsEx(expand, COUNTOF(expand));
    CHECK_STR(expand, s_base + L"\\env\\x");

    WCHAR arg1[MAX_PATH];
    WCHAR arg2[MAX_PATH];
    CHECK(ExtractFirstArgument(L"  \"C:\\a b\\x.exe\"  -p 1 ", arg1, arg2));
    CHECK_STR(arg1, L"C:\\a b\\x.exe");
    CHECK_STR(arg2, L"-p 1");
    CHECK(ExtractFirstArgument(L"x.exe arg", arg1, arg2));
    CHECK_STR(arg1, L"x.exe");
    CHECK_STR(arg2, L"arg");
    CHECK(ExtractFirstArgument(L"x.exe", arg1, arg2));
    CHECK_STR(arg2, L"");
    CHECK(ExtractFirstArgument(L"x.exe y", arg1, nullptr));
    CHECK_STR(arg1, L"x.exe");
    CHECK(!ExtractFirstArgument(L"", arg1, arg2));
    CHECK(ExtractFirstArgument(L"   ", arg1, arg2));
    CHECK_STR(arg1, L"");

    WCHAR quoted[MAX_PATH] = L"C:\\a b\\c.txt";
    CHECK_STR(QuotateFilenameStr(quoted), L"\"C:\\a b\\c.txt\"");
    WCHAR plain[MAX_PATH] = L"C:\\ab\\c.txt";
    CHECK_STR(QuotateFilenameStr(plain), L"C:\\ab\\c.txt");

    WCHAR file[MAX_PATH] = L"C:\\a\\b.txt";
    CHECK(GetFilenameStr(file) == file + 5);
    WCHAR bare[MAX_PATH] = L"b.txt";
    CHECK(GetFilenameStr(bare) == bare);

    WCHAR filter[MAX_PATH] = L"a\nb\n";
    PrepareFilterStr(filter);
    CHECK(filter[0] == L'a' && filter[1] == L'\0' && filter[2] == L'b' && filter[3] == L'\0');

    WCHAR trim[MAX_PATH] = L"  a b \t ";
    CHECK(TrimStringW(trim));
    CHECK_STR(trim, L"a b \t");
    WCHAR empty[MAX_PATH] = L"";
    CHECK(!TrimStringW(empty));

    WCHAR tabs[MAX_PATH] = L"a\tb\t";
    StrTab2Space(tabs);
    CHECK_STR(tabs, L"a b ");
}

static void TestLinks()
{
    std::wstring const dir = s_base + L"\\links";
    MakeDir(dir + L"\\target dir");
    WriteText(dir + L"\\target.txt", "x");
    CHECK(!PathIsLnkFile(L""));
    CHECK(!PathIsLnkFile((dir + L"\\target.txt").c_str()));
    CHECK(!PathIsLnkFile((dir + L"\\missing.lnk").c_str()));

    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target.txt").c_str()));
    CHECK(PathCreateLnk(dir.c_str(), (dir + L"\\target dir").c_str()));
    WIN32_FIND_DATAW data;
    HANDLE const find = FindFirstFileW((dir + L"\\*.lnk").c_str(), &data);
    CHECK(find != INVALID_HANDLE_VALUE);
    int links = 0;
    if (find != INVALID_HANDLE_VALUE) {
        do {
            std::wstring const link = dir + L"\\" + data.cFileName;
            ++links;
            CHECK(PathIsLnkFile(link.c_str()));
            WCHAR target[MAX_PATH] = L"";
            CHECK(PathGetLnkPath(link.c_str(), target, COUNTOF(target)));
            WCHAR directory[MAX_PATH] = L"";
            bool const toDirectory = PathIsLnkToDirectory(link.c_str(), directory, COUNTOF(directory));
            if (std::wstring_view(target).ends_with(L"target dir")) {
                CHECK_STR(target, dir + L"\\target dir");
                CHECK(toDirectory);
                CHECK_STR(directory, dir + L"\\target dir");
            } else {
                CHECK_STR(target, dir + L"\\target.txt");
                CHECK(!toDirectory);
            }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    CHECK(links == 2);
}

static void TestSearchPathEx()
{
    std::wstring const current = s_base + L"\\cur";
    std::wstring const favorites = s_base + L"\\fav";
    MakeDir(current);
    MakeDir(favorites);
    WriteText(current + L"\\a.txt", "a");
    WriteText(favorites + L"\\b.txt", "b");
    StringCchCopyW(Settings.szCurDir, COUNTOF(Settings.szCurDir), current.c_str());
    StringCchCopyW(Settings.tchFavoritesDir, COUNTOF(Settings.tchFavoritesDir), favorites.c_str());

    WCHAR found[MAX_PATH];
    CHECK(SearchPathEx(L"a.txt", COUNTOF(found), found));
    CHECK_STR(found, current + L"\\a.txt");
    CHECK(SearchPathEx(L"b.txt", COUNTOF(found), found));
    CHECK_STR(found, favorites + L"\\b.txt");
    CHECK(!SearchPathEx(L"missing.txt", COUNTOF(found), found));
    CHECK(SearchPathEx(L"..", COUNTOF(found), found));
    CHECK_STR(found, s_base);

    StringCchCopyW(Settings.szCurDir, COUNTOF(Settings.szCurDir), s_base.substr(0, 3).c_str());
    CHECK(SearchPathEx(L"..", COUNTOF(found), found));
    CHECK_STR(found, L"*.*");
}

// ---- History and MRU ----

static void TestHistory()
{
    HISTORY history;
    CHECK(History_Init(&history));
    CHECK(!History_CanBack(&history));
    CHECK(History_Add(&history, L"C:\\a"));
    CHECK(History_Add(&history, L"C:\\b"));
    CHECK(!History_Add(&history, L"c:\\B"));
    CHECK(History_Add(&history, L"C:\\c"));

    WCHAR item[MAX_PATH];
    CHECK(History_Back(&history, item, COUNTOF(item)));
    CHECK_STR(item, L"C:\\b");
    CHECK(History_CanForward(&history));
    CHECK(History_Back(&history, item, COUNTOF(item)));
    CHECK_STR(item, L"C:\\a");
    CHECK(!History_Back(&history, item, COUNTOF(item)));
    CHECK(History_Forward(&history, item, COUNTOF(item)));
    CHECK_STR(item, L"C:\\b");

    // Adding after going back drops the forward entries.
    CHECK(History_Add(&history, L"C:\\d"));
    CHECK(!History_CanForward(&history));
    CHECK(History_Back(&history, item, COUNTOF(item)));
    CHECK_STR(item, L"C:\\b");

    // A full history drops the oldest entry.
    CHECK(History_Init(&history));
    for (int i = 0; i < HISTORY_ITEMS + 1; ++i) {
        CHECK(History_Add(&history, (L"C:\\" + std::to_wstring(i)).c_str()));
    }
    CHECK(history.iCurItem == HISTORY_ITEMS - 1);
    CHECK_STR(history.psz[0], L"C:\\1");
    CHECK_STR(history.psz[HISTORY_ITEMS - 1], L"C:\\" + std::to_wstring(HISTORY_ITEMS));
    CHECK(!History_Add(nullptr, L"C:\\x"));
}

static void TestMru()
{
    LPMRULIST mru = MRU_Create(L"Test MRU", MRU_NOCASE, 3);
    CHECK(mru && mru->iSize == 3);
    MRU_Add(mru, L"C:\\a");
    MRU_Add(mru, L"C:\\b");
    MRU_Add(mru, L"c:\\A");
    CHECK(MRU_Count(mru) == 2);
    CHECK_STR(MRU_Enum(mru, 0), L"c:\\A");
    CHECK_STR(MRU_Enum(mru, 1), L"C:\\b");
    MRU_Add(mru, L"C:\\c");
    MRU_Add(mru, L"C:\\d");
    CHECK(MRU_Count(mru) == 3);
    CHECK_STR(MRU_Enum(mru, 2), L"c:\\A");
    CHECK_STR(MRU_Enum(mru, 3), L"");
    CHECK(MRU_Delete(mru, 0));
    CHECK_STR(MRU_Enum(mru, 0), L"C:\\c");
    CHECK(MRU_Count(mru) == 2);
    CHECK(!MRU_Delete(mru, 3));
    MRU_Destroy(mru);

    LPMRULIST const exact = MRU_Create(L"Test MRU", 0, MRU_MAXITEMS + 5);
    CHECK(exact->iSize == MRU_MAXITEMS);
    MRU_Add(exact, L"C:\\a");
    MRU_Add(exact, L"c:\\A");
    CHECK(MRU_Count(exact) == 2);
    MRU_Destroy(exact);

    // Saved values are quoted; loading strips the quotes and skips empty entries.
    std::wstring const ini = s_base + L"\\mru.ini";
    WriteText(ini, "[Copy/Move MRU]\r\n01=\"C:\\old\"\r\n02=\r\n03=C:\\unquoted\r\n");
    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), ini.c_str());
    MRU_AddOneItem(L"Copy/Move MRU", L"C:\\new dir");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"01"), L"\"C:\\new dir\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"02"), L"\"C:\\old\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"03"), L"\"C:\\unquoted\"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"04"), L"<none>");
    LPMRULIST const loaded = MRU_Create(L"Copy/Move MRU", MRU_NOCASE, 8);
    CHECK(MRU_Load(loaded));
    CHECK(MRU_Count(loaded) == 3);
    CHECK_STR(MRU_Enum(loaded, 0), L"C:\\new dir");
    MRU_Destroy(loaded);
    MRU_AddOneItem(L"Copy/Move MRU", L"");
    CHECK_STR(IniGet(ini, L"Copy/Move MRU", L"01"), L"\"C:\\new dir\"");
    g_wchIniFile[0] = L'\0';
    CHECK(!IsIniFileCached());
}

// ---- INI access ----

static void TestIniCache()
{
    std::wstring const ini = s_base + L"\\cache.ini";
    CHECK(!LoadIniFileCache(L""));
    CHECK(!LoadIniFileCache((s_base + L"\\missing.ini").c_str()));
    CHECK(!IsIniFileCached());
    CHECK(!SaveIniFileCache(ini.c_str()));
    CHECK(!Exists(ini));

    WriteText(ini, "[S]\r\ntext=value\r\nnumber=42\r\nflag=true\r\n[Other]\r\nk=v\r\n");
    CHECK(LoadIniFileCache(ini.c_str()));
    CHECK(IsIniFileCached());
    WCHAR value[MAX_PATH];
    CHECK(IniSectionGetString(L"S", L"text", L"def", value, COUNTOF(value)) == 5);
    CHECK_STR(value, L"value");
    CHECK(IniSectionGetString(L"S", L"missing", L"def", value, COUNTOF(value)) == 3);
    CHECK(IniSectionGetInt(L"S", L"number", 0) == 42);
    CHECK(IniSectionGetInt(L"S", L"missing", -7) == -7);
    CHECK(IniSectionGetBool(L"S", L"flag", false));
    CHECK(IniSectionGetString(L"S", L"text", L"", value, 3) == 2);
    CHECK_STR(value, L"va");

    CHECK(IniSectionSetString(L"S", L"path", L"C:\\a b"));
    CHECK(IniSectionSetInt(L"S", L"int", -5));
    CHECK(IniSectionSetHex(L"S", L"hex", 255));
    CHECK(IniSectionSetBool(L"S", L"bool", false));
    CHECK(IniSectionDelete(L"S", L"text", false));
    CHECK(IniSectionClear(L"Other", false));
    CHECK(SaveIniFileCache(ini.c_str()));
    CHECK(ResetIniFileCache());
    CHECK(!IsIniFileCached());

    std::string const text = ReadText(ini);
    CHECK(text.starts_with("\xEF\xBB\xBF"));
    CHECK(text.find("[Other]") != std::string::npos);
    CHECK(text.find("k=") == std::string::npos);
    CHECK_STR(IniGet(ini, L"S", L"path"), L"C:\\a b");
    CHECK_STR(IniGet(ini, L"S", L"int"), L"-5");
    CHECK_STR(IniGet(ini, L"S", L"hex"), L"0xff");
    CHECK_STR(IniGet(ini, L"S", L"bool"), L"false");
    CHECK_STR(IniGet(ini, L"S", L"text"), L"<none>");

    {
        IniCacheSaveGuard const guard(ini.c_str());
        CHECK(LoadIniFileCache(ini.c_str()));
        CHECK(IniSectionSetString(L"S", L"guarded", L"1"));
    }
    CHECK_STR(IniGet(ini, L"S", L"guarded"), L"1");
    {
        IniCacheResetGuard const guard;
        CHECK(LoadIniFileCache(ini.c_str()));
    }
    CHECK(!IsIniFileCached());
}

static void CALLBACK CollectKey(LPCWSTR key, LPCWSTR value);
static std::wstring s_collected;
static void CALLBACK CollectKey(LPCWSTR key, LPCWSTR value) { s_collected += std::wstring(key) + L"=" + value + L";"; }

static void TestIniFileAccess()
{
    std::wstring const ini = s_base + L"\\file.ini";
    WCHAR value[MAX_PATH];
    CHECK(IniFileGetString(L"", L"S", L"k", L"def", value, COUNTOF(value)) == 3);
    int const boxes = messageBoxes;
    CHECK(IniFileGetString(ini.c_str(), L"S", L"k", L"def", value, COUNTOF(value)) == 3);
    CHECK(messageBoxes == boxes + 1);  // a missing file reports an error
    CHECK(!IniFileSetString(L"", L"S", L"k", L"v"));

    CHECK(IniFileSetString(ini.c_str(), L"S", L"b", L"2"));
    CHECK(IniFileSetString(ini.c_str(), L"S", L"a", L"1"));
    CHECK(IniFileSetInt(ini.c_str(), L"S", L"n", 7));
    CHECK(IniFileSetBool(ini.c_str(), L"S", L"f", true));
    CHECK(IniFileGetInt(ini.c_str(), L"S", L"n", 0) == 7);
    CHECK(IniFileGetBool(ini.c_str(), L"S", L"f", false));
    CHECK(IniFileGetInt(L"", L"S", L"n", 3) == 3);
    CHECK(IniFileDelete(ini.c_str(), L"S", L"f", false));
    CHECK(!IniFileGetBool(ini.c_str(), L"S", L"f", false));
    s_collected.clear();
    CHECK(IniFileIterateSection(ini.c_str(), L"S", CollectKey));
    CHECK_STR(s_collected, L"b=2;a=1;n=7;");
    CHECK(ReadText(ini).starts_with("\xEF\xBB\xBF"));
}

// ---- INI file discovery ----

static void TestCheckIniFile()
{
    SetApp(s_base + L"\\find1");
    WriteText(s_app + L"\\minipath.ini", "[Settings]\r\n");
    MakeDir(s_appData + L"\\Rizonesoft\\Notepad3");
    MakeDir(s_profile);
    WriteText(s_appData + L"\\Rizonesoft\\Notepad3\\only_appdata.ini", "");
    WriteText(s_profile + L"\\only_home.ini", "");

    WCHAR file[MAX_PATH] = L"minipath.ini";
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\minipath.ini");
    StringCchCopyW(file, COUNTOF(file), L"only_appdata.ini");
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_appData + L"\\Rizonesoft\\Notepad3\\only_appdata.ini");
    StringCchCopyW(file, COUNTOF(file), L"only_home.ini");
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_profile + L"\\only_home.ini");
    StringCchCopyW(file, COUNTOF(file), L"nowhere.ini");
    CHECK(CheckIniFile(file, s_module.c_str()) == 0);
    CHECK_STR(file, L"nowhere.ini");
    SetEnvironmentVariableW(L"MPTEST_APP", s_app.c_str());
    StringCchCopyW(file, COUNTOF(file), L"%MPTEST_APP%\\minipath.ini");
    CHECK(CheckIniFile(file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\minipath.ini");
    StringCchCopyW(file, COUNTOF(file), (s_app + L"\\absent.ini").c_str());
    CHECK(CheckIniFile(file, s_module.c_str()) == 0);

    // Redirection: an existing target replaces the file; a missing one is created with a [minipath] section.
    WriteText(s_app + L"\\redirect.ini", "");
    WriteText(s_app + L"\\admin.ini", "[minipath]\r\nminipath.ini=redirect.ini\r\n");
    StringCchCopyW(file, COUNTOF(file), (s_app + L"\\admin.ini").c_str());
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\redirect.ini");
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 0);
    CHECK_STR(file, s_app + L"\\redirect.ini");
    WriteText(s_app + L"\\admin.ini", "[minipath]\r\nminipath.ini=created\\new.ini\r\n");
    StringCchCopyW(file, COUNTOF(file), (s_app + L"\\admin.ini").c_str());
    CHECK(CheckIniFileRedirect(L"minipath", L"minipath.ini", file, s_module.c_str()) == 1);
    CHECK_STR(file, s_app + L"\\created\\new.ini");
    CHECK(ReadText(s_app + L"\\created\\new.ini").find("[minipath]") != std::string::npos);
}

static void TestFindIniFile()
{
    SetApp(s_base + L"\\find2");
    WriteText(s_app + L"\\minipath.ini", "");
    WriteText(s_app + L"\\Notepad3.ini", "");
    g_wchIniFile[0] = L'\0';
    CHECK(FindIniFile() == 1);
    CHECK_STR(g_wchIniFile, s_app + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, s_app + L"\\Notepad3.ini");

    SetApp(s_base + L"\\find3");
    g_wchIniFile[0] = L'\0';
    CHECK(FindIniFile() == 0);
    CHECK_STR(g_wchIniFile, s_app + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, s_app + L"\\Notepad3.ini");

    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), L"*?");
    CHECK(FindIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"*?");

    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), L"rel\\x.ini");
    CHECK(FindIniFile() == 1);
    CHECK_STR(g_wchIniFile, s_app + L"\\rel\\x.ini");
}

static void TestTestIniFile()
{
    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), L"*?");
    StringCchCopyW(g_wchIniFile2, COUNTOF(g_wchIniFile2), L"x");
    CHECK(TestIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"");
    CHECK_STR(g_wchIniFile2, L"");

    // A directory gets the module's INI name, then minipath.ini.
    SetApp(s_base + L"\\find4", L"mp64.exe");
    std::wstring const dir = s_base + L"\\inidir";
    MakeDir(dir);
    WriteText(dir + L"\\minipath.ini", "");
    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), dir.c_str());
    g_wchNP3IniFile[0] = L'\0';
    CHECK(TestIniFile() == 1);
    CHECK_STR(g_wchIniFile, dir + L"\\minipath.ini");
    CHECK_STR(g_wchNP3IniFile, L"");

    std::wstring const empty = s_base + L"\\emptydir\\";
    MakeDir(empty);
    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), empty.c_str());
    CHECK(TestIniFile() == 0);
    CHECK_STR(g_wchIniFile, L"");
    CHECK_STR(g_wchIniFile2, empty + L"mp64.ini");
}

// ---- Settings ----

static void LoadFrom(std::wstring const& ini, std::wstring const& np3Ini)
{
    StringCchCopyW(g_wchIniFile, COUNTOF(g_wchIniFile), ini.c_str());
    StringCchCopyW(g_wchNP3IniFile, COUNTOF(g_wchNP3IniFile), np3Ini.c_str());
    Settings = SETTINGS_T{};
    Defaults = SETTINGS_T{};
    InitDefaultSettings();
    LoadSettings();
}

static void TestSettings()
{
    SetApp(s_base + L"\\settings");
    std::wstring const ini = s_app + L"\\minipath.ini";
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\nQuikview.exe=qv\\viewer.exe\r\nQuikviewParams=-x\r\n"
                   "OpenWithDir=%MPTEST_DIR%\\ow\r\nFileFilter=*.txt\r\n[Toolbar Images]\r\nBitmapDefault=tb.bmp\r\n");
    LoadFrom(ini, L"");
    CHECK_STR(Settings.tchFavoritesDir, s_app + L"\\fav");
    CHECK(!Settings.bNP3sFavoritesSettings);
    CHECK_STR(Settings.szQuickview, s_app + L"\\qv\\viewer.exe");
    CHECK(!Settings.bHasQuickview);
    CHECK_STR(Settings.szQuickviewParams, L"-x");
    CHECK_STR(Settings.tchOpenWithDir, s_base + L"\\env\\ow");
    CHECK_STR(Settings.tchFilter, L"*.txt");
    CHECK_STR(Settings.tchToolbarBitmap, L"tb.bmp");
    CHECK(!IsIniFileCached());

    // Saving makes the paths application-relative again; the Quick View parameters overwrite the Quick View path key.
    SaveSettings(false);
    CHECK(IsIniFileCached());  // the save guard does not reset the cache
    CHECK_STR(IniGet(ini, L"Settings", L"Favorites"), L".\\fav");
    CHECK_STR(IniGet(ini, L"Settings", L"Quikview.exe"), L"-x");
    CHECK_STR(IniGet(ini, L"Settings", L"QuikviewParams"), L"-x");
    CHECK_STR(IniGet(ini, L"Settings", L"OpenWithDir"), L"..\\env\\ow");
    CHECK_STR(IniGet(ini, L"Settings", L"FileFilter"), L"*.txt");
    CHECK_STR(IniGet(ini, L"Settings", L"SaveSettings"), L"<none>");
    // ... and empty parameters delete it.
    Settings.szQuickviewParams[0] = L'\0';
    SaveSettings(false);
    CHECK_STR(IniGet(ini, L"Settings", L"Quikview.exe"), L"<none>");

    // Missing values: known folders and the system viewer.
    WriteText(ini, "[Settings]\r\n");
    LoadFrom(ini, L"");
    CHECK_STR(Settings.tchFavoritesDir, s_documents);
    WCHAR viewer[MAX_PATH];
    GetSystemDirectoryW(viewer, COUNTOF(viewer));
    CHECK_STR(Settings.szQuickview, std::wstring(viewer) + L"\\Viewers\\Quikview.exe");
    CHECK_STR(Settings.tchOpenWithDir, s_desktop);
    CHECK_STR(Settings.tchFilter, L"*.*");

    // Notepad3's INI supplies missing favorites and Open With directories.
    std::wstring const np3Ini = s_app + L"\\Notepad3.ini";
    WriteText(np3Ini, "[Settings]\r\nFavorites=Q:\\np3fav\r\nOpenWithDir=np3ow\r\n");
    LoadFrom(ini, np3Ini);
    CHECK(Settings.bNP3sFavoritesSettings);
    CHECK_STR(Settings.tchFavoritesDir, L"Q:\\np3fav");
    CHECK_STR(Settings.tchOpenWithDir, s_app + L"\\np3ow");
    int const boxes = messageBoxes;
    LoadFrom(ini, s_app + L"\\absent.ini");
    CHECK(messageBoxes == boxes + 2);
    CHECK_STR(Settings.tchFavoritesDir, s_documents);

    // Without SaveSettings only that flag (and the MRU directory) is written.
    WriteText(ini, "[Settings]\r\nFavorites=.\\fav\r\n");
    LoadFrom(ini, L"");
    Settings.bSaveSettings = false;
    Settings.iStartupDir = 1;
    StringCchCopyW(Settings.szCurDir, COUNTOF(Settings.szCurDir), L"C:\\cur");
    StringCchCopyW(Settings.tchFavoritesDir, COUNTOF(Settings.tchFavoritesDir), L"C:\\changed");
    SaveSettings(false);
    CHECK_STR(IniGet(ini, L"Settings", L"SaveSettings"), L"false");
    CHECK_STR(IniGet(ini, L"Settings", L"MRUDirectory"), L"C:\\cur");
    CHECK_STR(IniGet(ini, L"Settings", L"Favorites"), L".\\fav");

    g_wchIniFile[0] = L'\0';
    SaveSettings(true);  // no INI file: nothing to do
}

int wmain()
{
    WCHAR exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, COUNTOF(exe));
    PathRemoveFileSpecW(exe);
    s_base = std::wstring(exe) + L"\\mp";
    s_base[0] = static_cast<wchar_t>(towupper(s_base[0]));
    s_documents = s_base + L"\\docs";
    s_appData = s_base + L"\\appdata";
    s_profile = s_base + L"\\home";
    s_desktop = s_base + L"\\desktop";
    s_windows = std::wstring(1, s_base[0] == L'W' ? L'V' : L'W') + L":\\Windows";
    MakeDir(s_base);

    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) { return 2; }
    TestPathAbsoluteFromApp();
    TestPathRelativeToApp();
    TestStringHelpers();
    TestLinks();
    TestSearchPathEx();
    TestHistory();
    TestMru();
    TestIniCache();
    TestIniFileAccess();
    TestCheckIniFile();
    TestFindIniFile();
    TestTestIniFile();
    TestSettings();
    CoUninitialize();

    std::printf("MiniPath checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
