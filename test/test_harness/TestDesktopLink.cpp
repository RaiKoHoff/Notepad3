#define CINTERFACE
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <cstdio>
#include <string>
#include <new>
#include <stdexcept>
extern "C" {
#include "PathLib.h"
SETTINGS_T Settings{};
void TestFailNew(int at);
bool TestNewFailed();
void TestFailLength();
bool TestLengthFailed();
void TestFailHeap(int at);
bool TestHeapFailed();
}

#include "DesktopLinkMode.inc"
static IShellLinkWVtbl linkVtbl{};
static IPersistFileVtbl persistVtbl{};
static IShellLinkW link{ &linkVtbl };
static IPersistFile persist{ &persistVtbl };
static WCHAR arguments[1024];
static WCHAR executablePath[1024];
static WCHAR shortcutFilename[1024];
static int saves;
static int linkReleases;
static int persistReleases;
static int failSetter;
static bool failModule;
#if DESKTOP_MODULE_TEXT
static bool mutateModuleDuringQuery;
static std::wstring moduleText = L"C:\\Notepad3\\Notepad3.exe";
#endif
static bool failSave;
static bool failNewLink;
#if STANDARD_DESKTOP_FILENAME
static bool unterminatedLink;
static bool maxLengthLink;
#endif

static HRESULT STDMETHODCALLTYPE TestQueryInterface(IShellLinkW*, REFIID, void** result) {
#if DESKTOP_MODULE_TEXT
    if (mutateModuleDuringQuery) { moduleText = L"D:\\changed\\Notepad3.exe"; }
#endif
    *result = &persist;
    return S_OK;
}
static ULONG STDMETHODCALLTYPE TestLinkRelease(IShellLinkW*) { ++linkReleases; return 0; }
static ULONG STDMETHODCALLTYPE TestPersistRelease(IPersistFile*) { ++persistReleases; return 0; }
static HRESULT STDMETHODCALLTYPE TestSetPath(IShellLinkW*, LPCWSTR text) {
    if (text) { StringCchCopyW(executablePath, ARRAYSIZE(executablePath), text); }
    return failSetter == 1 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE TestSetArguments(IShellLinkW*, LPCWSTR text) {
    if (text) { StringCchCopyW(arguments, ARRAYSIZE(arguments), text); }
    return failSetter == 2 ? E_FAIL : S_OK;
}
static HRESULT STDMETHODCALLTYPE TestSetDescription(IShellLinkW*, LPCWSTR) { return failSetter == 3 ? E_FAIL : S_OK; }
static HRESULT STDMETHODCALLTYPE TestSave(IPersistFile*, LPCOLESTR filename, BOOL) {
    ++saves;
    if (filename) { StringCchCopyW(shortcutFilename, ARRAYSIZE(shortcutFilename), filename); }
    return failSave ? E_FAIL : S_OK;
}
static bool TestDesktopFolder(REFKNOWNFOLDERID, HPATHL path) {
    return Path_Reset(path, L"C:\\Desktop") > 0;
}
#if !DESKTOP_MODULE_TEXT
static void TestModuleFilePath(HPATHL path) {
    if (!failModule) { Path_Reset(path, L"C:\\Notepad3\\Notepad3.exe"); }
}
#endif
#if DESKTOP_MODULE_TEXT
static bool TestModuleFilePathText(std::wstring& output) {
    if (failModule) { return false; }
    output = moduleText;
    return true;
}
#endif
static BOOL WINAPI TestNewLinkInfo(LPCWSTR, LPCWSTR, LPWSTR output, BOOL*, UINT) {
    if (failNewLink) { return FALSE; }
#if STANDARD_DESKTOP_FILENAME
    if (unterminatedLink) {
        wmemset(output, L'x', MAX_PATH);
        return TRUE;
    }
    if (maxLengthLink) {
        wmemset(output, L'x', MAX_PATH - 1);
        output[MAX_PATH - 1] = L'\0';
        return TRUE;
    }
#endif
    return SUCCEEDED(StringCchCopyW(output, MAX_PATH, L"C:\\Desktop\\test.lnk"));
}
static HRESULT WINAPI TestCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* result) {
    *result = &link;
    return S_OK;
}
#define Path_GetKnownFolder TestDesktopFolder
#define Path_GetModuleFilePath TestModuleFilePath
#if DESKTOP_MODULE_TEXT
#define Path_GetModuleFilePathText TestModuleFilePathText
#endif
#define SHGetNewLinkInfoW TestNewLinkInfo
#define CoCreateInstance TestCoCreateInstance
static bool StrIsEmptyW(LPCWSTR text) { return !text || !*text; }
#define Path_CreateDeskLnk TestCreateDeskLnk
#include "DesktopLink.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    linkVtbl.QueryInterface = TestQueryInterface;
    linkVtbl.Release = TestLinkRelease;
    linkVtbl.SetPath = TestSetPath;
    linkVtbl.SetArguments = TestSetArguments;
    linkVtbl.SetDescription = TestSetDescription;
    persistVtbl.Release = TestPersistRelease;
    persistVtbl.Save = TestSave;

    HPATHL path = Path_Allocate(L"C:\\Work Folder\\document.txt");
    CHECK(path && Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
    CHECK(wcscmp(shortcutFilename, L"C:\\Desktop\\test.lnk") == 0);
    CHECK(saves == 1 && linkReleases == 1 && persistReleases == 1);
    CHECK(Path_Reset(path, L"\"C:\\Work Folder\\document.txt\"") > 0);
    CHECK(Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = true;
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = false;
#if STANDARD_DESKTOP_FILENAME
    unterminatedLink = true;
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    unterminatedLink = false;
#endif
    failSave = true;
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(saves == 3 && linkReleases == 3 && persistReleases == 3);
#if STANDARD_DESKTOP_LINK
    failSave = false;
#if STANDARD_DESKTOP_FILENAME
    maxLengthLink = true;
    CHECK(Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(wcslen(shortcutFilename) == MAX_PATH - 1);
    maxLengthLink = false;
#endif
    for (int setter = 1; setter <= 3; ++setter) {
        int const before = saves;
        int const beforeLinks = linkReleases;
        int const beforePersist = persistReleases;
        failSetter = setter;
        CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
        CHECK(saves == before && linkReleases == beforeLinks + 1 && persistReleases == beforePersist + 1);
    }
    failSetter = 0;
    failModule = true;
    int const before = saves;
    int const beforeModuleLinks = linkReleases;
    int const beforeModulePersist = persistReleases;
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(saves == before && linkReleases == beforeModuleLinks + 1 && persistReleases == beforeModulePersist);
    failModule = false;
    int const beforeAllocLinks = linkReleases;
    int const beforeAllocPersist = persistReleases;
    TestFailNew(1);
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
#if STANDARD_DESKTOP_FILENAME
    CHECK(TestNewFailed() && saves == before && linkReleases == beforeAllocLinks && persistReleases == beforeAllocPersist);
    TestFailNew(2);
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
#endif
    CHECK(TestNewFailed() && saves == before && linkReleases == beforeAllocLinks + 1 && persistReleases == beforeAllocPersist);
#if DESKTOP_MODULE_TEXT
    TestFailNew(3);
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(TestNewFailed() && saves == before && linkReleases == beforeAllocLinks + 2 && persistReleases == beforeAllocPersist);
#endif
    TestFailLength();
    CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
    CHECK(TestLengthFailed() && saves == before);
    for (int failure = 1; failure <= (DESKTOP_MODULE_TEXT ? 2 : (STANDARD_DESKTOP_FILENAME ? 4 : 6)); ++failure) {
        TestFailHeap(failure);
        CHECK(!Path_CreateDeskLnk(Path_Get(path), L"description"));
        CHECK(TestHeapFailed() && saves == before);
    }
#if DESKTOP_MODULE_TEXT
    mutateModuleDuringQuery = true;
    CHECK(Path_CreateDeskLnk(Path_Get(path), L"description"));
    mutateModuleDuringQuery = false;
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
#endif
#endif
    Path_Release(path);
    HPATHL empty = Path_Allocate(L"");
    int const beforeEmpty = saves;
    CHECK(Path_CreateDeskLnk(Path_Get(empty), L"description") && saves == beforeEmpty);
    Path_Release(empty);
    std::printf("Desktop shortcut checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
