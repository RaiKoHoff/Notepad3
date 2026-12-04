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
}

static IShellLinkWVtbl linkVtbl{};
static IPersistFileVtbl persistVtbl{};
static IShellLinkW link{ &linkVtbl };
static IPersistFile persist{ &persistVtbl };
static WCHAR arguments[1024];
static WCHAR executablePath[1024];
static WCHAR shortcutFilename[1024];
static int saves;
static int linkCreates;
static int linkReleases;
static int persistReleases;
static int failSetter;
static bool failModule;
static bool mutateModuleDuringQuery;
static std::wstring moduleText = L"C:\\Notepad3\\Notepad3.exe";
static bool failSave;
static bool failNewLink;
static bool unterminatedLink;
static bool maxLengthLink;

static HRESULT STDMETHODCALLTYPE TestQueryInterface(IShellLinkW*, REFIID, void** result) {
    if (mutateModuleDuringQuery) { moduleText = L"D:\\changed\\Notepad3.exe"; }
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
static bool TestDesktopFolderText(REFKNOWNFOLDERID, std::wstring& output) {
    output = L"C:\\Desktop";
    return true;
}
static bool TestModuleFilePathText(std::wstring& output) {
    if (failModule) { return false; }
    output = moduleText;
    return true;
}
static BOOL WINAPI TestNewLinkInfo(LPCWSTR, LPCWSTR, LPWSTR output, BOOL*, UINT) {
    if (failNewLink) { return FALSE; }
    if (unterminatedLink) {
        wmemset(output, L'x', MAX_PATH);
        return TRUE;
    }
    if (maxLengthLink) {
        wmemset(output, L'x', MAX_PATH - 1);
        output[MAX_PATH - 1] = L'\0';
        return TRUE;
    }
    return SUCCEEDED(StringCchCopyW(output, MAX_PATH, L"C:\\Desktop\\test.lnk"));
}
static HRESULT WINAPI TestCoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID* result) {
    ++linkCreates;
    *result = &link;
    return S_OK;
}
#define Path_GetKnownFolderText TestDesktopFolderText
#define Path_GetModuleFilePathText TestModuleFilePathText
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

    LPCWSTR const document = L"C:\\Work Folder\\document.txt";
    CHECK(Path_CreateDeskLnk(document, L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
    CHECK(wcscmp(shortcutFilename, L"C:\\Desktop\\test.lnk") == 0);
    CHECK(saves == 1 && linkReleases == 1 && persistReleases == 1);
    LPCWSTR const quoted = L"\"C:\\Work Folder\\document.txt\"";
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    CHECK(wcscmp(arguments, L"-n \"C:\\Work Folder\\document.txt\"") == 0);
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    failNewLink = false;
    unterminatedLink = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 2 && linkReleases == 2 && persistReleases == 2);
    unterminatedLink = false;
    failSave = true;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == 3 && linkReleases == 3 && persistReleases == 3);
    failSave = false;
    maxLengthLink = true;
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    CHECK(wcslen(shortcutFilename) == MAX_PATH - 1);
    maxLengthLink = false;
    for (int setter = 1; setter <= 3; ++setter) {
        int const before = saves;
        int const beforeLinks = linkReleases;
        int const beforePersist = persistReleases;
        failSetter = setter;
        CHECK(!Path_CreateDeskLnk(quoted, L"description"));
        CHECK(saves == before && linkReleases == beforeLinks + 1 && persistReleases == beforePersist + 1);
    }
    failSetter = 0;
    failModule = true;
    int const before = saves;
    int const beforeModuleLinks = linkReleases;
    int const beforeModulePersist = persistReleases;
    CHECK(!Path_CreateDeskLnk(quoted, L"description"));
    CHECK(saves == before && linkReleases == beforeModuleLinks + 1 && persistReleases == beforeModulePersist);
    failModule = false;
    // Every allocation failure releases what was created and saves nothing.
    bool reachedEnd = false;
    for (int failure = 0; failure <= 16 && !reachedEnd; ++failure) {
        int const beforeCreates = linkCreates;
        int const beforeLinks = linkReleases;
        int const beforePersist = persistReleases;
        if (failure == 0) { TestFailLength(); }
        else { TestFailNew(failure); }
        bool const created = Path_CreateDeskLnk(quoted, L"description");
        bool const consumed = failure == 0 ? TestLengthFailed() : TestNewFailed();
        TestFailNew(0);
        CHECK(failure > 0 || consumed);
        CHECK(linkReleases - beforeLinks == linkCreates - beforeCreates);
        CHECK(consumed ? !created && saves == before && persistReleases == beforePersist
            : created && saves == before + 1 && persistReleases == beforePersist + 1);
        reachedEnd = failure > 0 && !consumed;
    }
    CHECK(reachedEnd);
    mutateModuleDuringQuery = true;
    CHECK(Path_CreateDeskLnk(quoted, L"description"));
    mutateModuleDuringQuery = false;
    CHECK(wcscmp(executablePath, L"C:\\Notepad3\\Notepad3.exe") == 0);
    int const beforeEmpty = saves;
    CHECK(Path_CreateDeskLnk(L"", L"description") && saves == beforeEmpty);
    std::printf("Desktop shortcut checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
