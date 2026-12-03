#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <new>
#include <stdexcept>
extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Dialogs.h"
#include "..\..\src\VersionEx.h"
SETTINGS2_T Settings2{};
GLOBALS_T Globals{};
PATHS_T Paths{};
}

#include "TitleInfoMode.inc"
static bool failNew;
static bool failLength;
static bool failHeap;
static int diagnostics;
static int updates;
static WCHAR title[MIDSZ_BUFFER];

void* operator new(size_t size) {
    if (failLength) {
        failLength = false;
        throw std::length_error("injected length failure");
    }
    if (failNew) {
        failNew = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    if (failHeap) { failHeap = false; return nullptr; }
    return HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes) {
    return HeapReAlloc(heap, flags, memory, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory) {
    return HeapFree(heap, flags, memory);
}

extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }
static int GetLngString(UINT id, LPWSTR output, int size) {
    LPCWSTR value = id == 1 ? L"Untitled" : id == 2 ? L"\"%s\"" : L"Locked";
    return SUCCEEDED(StringCchCopyW(output, size, value)) ? static_cast<int>(wcslen(output)) : 0;
}
static int FormatLngStringW(LPWSTR output, int size, UINT, ...) {
    return SUCCEEDED(StringCchCopyW(output, size, L"Notepad3")) ? 8 : 0;
}
static BOOL TestSetWindowText(HWND, LPCWSTR text) {
    ++updates;
    StringCchCopyW(title, COUNTOF(title), text);
    return TRUE;
}
#define IDS_MUI_UNTITLED 1
#define IDS_MUI_TITLEEXCERPT 2
#define IDS_MUI_FILELOCKED 3
#define IDS_MUI_APPTITLE_PASTEBOARD 4
#define IDS_MUI_APPTITLE_ELEVATED 5
#undef SetWindowText
#define SetWindowText TestSetWindowText
bool s_bFreezeAppTitle = false;
#include "TitleInfo.inc"
#include "TitleWindow.inc"
#include "TitleInfoCleanup.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::printf("Failed at line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    WCHAR excerpt[MIDSZ_BUFFER]{};
    TITLEPROPS_T props{};
    HPATHL path = Path_Allocate(L"C:\\Notes\\some file.txt");
    HPATHL sameCase = Path_Allocate(L"c:\\NOTES\\SOME FILE.TXT");
    HPATHL other = Path_Allocate(L"C:\\Elsewhere\\other.txt");
    HPATHL empty = Path_Allocate(L"");
    CHECK(path && sameCase && other && empty);
    if (!path || !sameCase || !other || !empty) { return 1; }

    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    CHECK(updates == 1 && wcsstr(title, L"some file.txt") != nullptr);
    SetWindowTitle(nullptr, Path_Get(sameCase), props, excerpt, false);
    CHECK(updates == 1);
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    CHECK(updates == 2 && wcsstr(title, L"other.txt") != nullptr);
    props.iFormat = 1;
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    CHECK(updates == 3 && wcsstr(title, L"other.txt [C:\\Elsewhere]") != nullptr);
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    SetWindowTitle(nullptr, Path_Get(sameCase), props, excerpt, true);
    CHECK(wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
#if STANDARD_TITLE_DIRECTORY_VIEW
    failHeap = true;
    SetWindowTitle(nullptr, Path_Get(sameCase), props, excerpt, true);
    CHECK(failHeap && wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
    failHeap = false;
#endif
    int const priorUpdates = updates;
    props.iFormat = 2;
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    CHECK(updates == priorUpdates + 1 && wcsstr(title, L"C:\\Notes\\some file.txt") != nullptr);
    SetWindowTitle(nullptr, Path_Get(empty), props, excerpt, false);
    CHECK(updates == priorUpdates + 2 && wcsstr(title, L"Untitled") != nullptr);
    SetWindowTitle(nullptr, Path_Get(empty), props, excerpt, false);
    CHECK(updates == priorUpdates + 3);
    s_bFreezeAppTitle = true;
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, true);
    CHECK(updates == priorUpdates + 3);
    s_bFreezeAppTitle = false;

#if STANDARD_TITLE_CACHE
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    props.iFormat = 0;
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    CHECK(wcsstr(title, L"some file.txt") != nullptr);
    StringCchCopyW(excerpt, COUNTOF(excerpt), L"Excerpt");
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    excerpt[0] = L'\0';
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    CHECK(wcsstr(title, L"other.txt") != nullptr);

    CleanupDlgResources();
    props.iFormat = 1;
    HPATHL shortPath = Path_Allocate(L"C:\\a");
    CHECK(shortPath != nullptr);
    if (!shortPath) { return 1; }
    SetWindowTitle(nullptr, Path_Get(shortPath), props, excerpt, false);
    const int beforeFailure = updates;
    failNew = true;
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    CHECK(!failNew && diagnostics == 1 && updates == beforeFailure + 1);
    CHECK(wcsstr(title, L"some file.txt [C:\\Notes]") != nullptr);
    SetWindowTitle(nullptr, Path_Get(shortPath), props, excerpt, false);
    CHECK(updates == beforeFailure + 2 && wcsstr(title, L"a [C:\\]") != nullptr);
    SetWindowTitle(nullptr, Path_Get(path), props, excerpt, false);
    CHECK(updates == beforeFailure + 3);
    SetWindowTitle(nullptr, Path_Get(sameCase), props, excerpt, false);
    CHECK(updates == beforeFailure + 3);
    Path_Release(shortPath);

    CleanupDlgResources();
    failLength = true;
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    CHECK(!failLength && diagnostics == 2);
    CHECK(wcsstr(title, L"other.txt [C:\\Elsewhere]") != nullptr);
    const int beforeRetry = updates;
    SetWindowTitle(nullptr, Path_Get(other), props, excerpt, false);
    CHECK(updates == beforeRetry + 1);

    struct DirectoryCase { LPCWSTR path; LPCWSTR directory; } const cases[] = {
        { L"C:\\file.txt", L"C:\\" },
        { L"C:\\folder \\file.txt", L"C:\\folder" },
        { L"\\\\server\\share\\file.txt", L"\\\\server\\share" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"file.txt", L"file.txt" },
    };
#if STANDARD_TITLE_DIRECTORY_VIEW
    CHECK(Path_DirectoryViewText(nullptr).empty());
#endif
    for (auto const& test : cases) {
#if STANDARD_TITLE_DIRECTORY_VIEW
        std::wstring_view const view = Path_DirectoryViewText(test.path);
        CHECK(view.data() == test.path && view == test.directory);
#endif
        HPATHL const input = Path_Allocate(test.path);
        CHECK(input != nullptr);
        if (input) {
            SetWindowTitle(nullptr, Path_Get(input), props, excerpt, true);
            std::wstring const expected = std::wstring(L" [") + test.directory + L"]";
            CHECK(wcsstr(title, expected.c_str()) != nullptr);
            Path_Release(input);
        }
    }

    std::wstring longPath = L"C:\\" + std::wstring(MIDSZ_BUFFER + 32, L'x') + L"\\file.txt";
    HPATHL const longInput = Path_Allocate(longPath.c_str());
    CHECK(longInput != nullptr);
    if (longInput) {
        SetWindowTitle(nullptr, Path_Get(longInput), props, excerpt, true);
        CHECK(wcslen(title) == COUNTOF(title) - 1 && title[COUNTOF(title) - 2] == L'x');
        Path_Release(longInput);
    }
#endif

    CleanupDlgResources();
    Path_Release(empty);
    Path_Release(other);
    Path_Release(sameCase);
    Path_Release(path);
    if (failures) { return 1; }
    std::puts("Window title tests passed");
    return 0;
}
