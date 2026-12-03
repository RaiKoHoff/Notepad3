#include <windows.h>
#include <shobjidl.h>
#include <string>
#include <new>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include "..\..\src\TypeDefs.h"
extern "C" {
#include "..\..\src\DynStrg.h"
}
#include "ThemeDialogsMode.inc"

GLOBALS_T Globals{};
static bool failNextNew;
void* operator new(size_t size) {
    if (failNextNew) {
        failNextNew = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

static int failures, pathsAllocated, pathsReleased, opens, saves, imports, exports, errors;
static DWORD reportedError;
static bool dialogResult, operationResult, themesExist;
static bool failPathCopy;
static bool maximumFilter;
static bool filterCorrect;
static int flagsSeen;
#if TEXT_THEME_DIALOG
static WCHAR operationPath[32];
#endif
struct FakePath { WCHAR text[32]; };
static FakePath paths[2];
#define IDS_MUI_FILTER_INI 1
#define IDS_MUI_EXPORT_FAIL 2
[[maybe_unused]] static HPATHL Path_Allocate(LPCWSTR) {
    return reinterpret_cast<HPATHL>(&paths[pathsAllocated++]);
}
[[maybe_unused]] static void Path_Release(HPATHL) { ++pathsReleased; }
[[maybe_unused]] static LPCWSTR Path_Get(HPATHL path) { return reinterpret_cast<FakePath*>(path)->text; }
#if !TEXT_THEME_DIALOG
static void Path_Sanitize(HPATHL) {}
static LPCWSTR Path_FindFileName(HPATHL) { return L"theme.ini"; }
#else
static LPCWSTR Path_FindFileNamePath(LPCWSTR) { return L"theme.ini"; }
#endif
#if TEXT_THEME_DIRECTORY
static void _EnsureThemesDirectory(std::wstring& directory) {
    if (themesExist) { directory = L"C:\\Themes"; }
}
#else
static bool _EnsureThemesDirectory(HPATHL path) {
    wcscpy_s(reinterpret_cast<FakePath*>(path)->text, L"C:\\Themes");
    return themesExist;
}
#endif
static bool ExpectedInitial(LPCWSTR initial) {
#if TEXT_THEME_DIRECTORY
    return initial && wcscmp(initial, themesExist ? L"C:\\Themes" : L"") == 0;
#else
    return themesExist ? initial && wcscmp(initial, L"C:\\Themes") == 0 : !initial;
#endif
}
static void GetLngString(int, LPWSTR output, int size) {
    if (maximumFilter) {
        output[0] = L'X';
        output[1] = L'|';
        for (int i = 2; i < size - 1; ++i) { output[i] = L'x'; }
        output[size - 1] = L'\0';
        return;
    }
    wcscpy_s(output, size, L"INI files|*.ini|All files|*.*|");
}
static void PrepareFilterStr(LPWSTR text) {
    for (; *text; ++text) { if (*text == L'|') { *text = L'\0'; } }
}
static bool CheckFilter(LPCWSTR filter) {
    if (maximumFilter) {
        return filter[0] == L'X' && filter[1] == L'\0' &&
            wcslen(filter + 2) == EXTENSIONS_FILTER_BUFFER - 2 &&
            filter[EXTENSIONS_FILTER_BUFFER + 1] == L'\0';
    }
    static const WCHAR expected[] = L"INI files\0*.ini\0All files\0*.*\0";
    return memcmp(filter, expected, sizeof(expected)) == 0;
}
static bool FileOpenDlg(HWND,
#if TEXT_THEME_DIALOG
    std::wstring& path,
#else
    HPATHL,
#endif
    LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, int flags) {
    ++opens;
    filterCorrect = CheckFilter(filter) && wcscmp(extension, L"ini") == 0 && ExpectedInitial(initial);
    flagsSeen = flags;
#if TEXT_THEME_DIALOG
    if (dialogResult) { path = L"C:\\Themes\\theme.ini"; }
#endif
    return dialogResult;
}
static bool FileSaveDlg(HWND,
#if TEXT_THEME_DIALOG
    std::wstring& path,
#else
    HPATHL,
#endif
    LPCWSTR initial, LPCWSTR filter, LPCWSTR extension, int flags) {
    ++saves;
    filterCorrect = CheckFilter(filter) && wcscmp(extension, L"ini") == 0 && ExpectedInitial(initial);
    flagsSeen = flags;
#if TEXT_THEME_DIALOG
    if (dialogResult) { path = L"C:\\Themes\\theme.ini"; }
#endif
    return dialogResult;
}
#if TEXT_THEME_DIALOG
static bool _Style_ImportFromFile(LPCWSTR path, bool* preparationFailed) {
    *preparationFailed = failPathCopy;
    if (failPathCopy) { return false; }
    wcscpy_s(operationPath, path);
    ++imports;
    return operationResult;
}
static bool _Style_ExportToFile(LPCWSTR path, bool, bool* preparationFailed) {
    *preparationFailed = failPathCopy;
    if (failPathCopy) { return false; }
    wcscpy_s(operationPath, path);
    ++exports;
    return operationResult;
}
#else
static bool Style_ImportFromFile(HPATHL) {
    ++imports;
    return operationResult;
}
static bool Style_ExportToFile(HPATHL, bool) {
    ++exports;
    return operationResult;
}
#endif
DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; reportedError = error; return error; }
static int InfoBoxLng(UINT, LPCWSTR, int, ...) { ++errors; return 0; }
#include "ThemeDialogs.inc"

#define CHECK(expr) do { if (!(expr)) { std::printf("line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
static void Reset() {
    pathsAllocated = pathsReleased = opens = saves = imports = exports = errors = flagsSeen = 0;
    reportedError = 0;
    filterCorrect = maximumFilter = false;
    dialogResult = operationResult = themesExist = true;
    failPathCopy = false;
}
int main() {
    Globals.hndlProcessHeap = GetProcessHeap();
    Reset();
    CHECK(Style_Import(nullptr));
    CHECK(opens == 1 && imports == 1 && filterCorrect && pathsAllocated == pathsReleased);
#if TEXT_THEME_DIALOG
    CHECK(wcscmp(operationPath, L"C:\\Themes\\theme.ini") == 0);
#endif
    CHECK(flagsSeen == (FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));
    Reset();
    themesExist = false;
    dialogResult = false;
    CHECK(!Style_Import(nullptr));
    CHECK(opens == 1 && imports == 0 && filterCorrect && pathsAllocated == pathsReleased);
    Reset();
    CHECK(Style_Export(nullptr));
    CHECK(saves == 1 && exports == 1 && filterCorrect && pathsAllocated == pathsReleased);
#if TEXT_THEME_DIALOG
    CHECK(wcscmp(operationPath, L"C:\\Themes\\theme.ini") == 0);
#endif
    CHECK(flagsSeen == (FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT | FOS_SHAREAWARE));
    Reset();
    operationResult = false;
    CHECK(!Style_Export(nullptr));
    CHECK(saves == 1 && exports == 1 && errors == 1 && pathsAllocated == pathsReleased);
#if TEXT_THEME_DIALOG
    for (bool save : { false, true }) {
        Reset();
        failPathCopy = true;
        CHECK(!(save ? Style_Export(nullptr) : Style_Import(nullptr)));
        CHECK(opens + saves == 1 && imports == 0 && exports == 0 && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
        CHECK(pathsAllocated == pathsReleased);
    }
#endif
#if STANDARD_THEME_FILTER
    Reset();
    maximumFilter = true;
    CHECK(Style_Import(nullptr));
    CHECK(filterCorrect && pathsAllocated == pathsReleased);
    for (int action = 0; action < 2; ++action) {
        Reset();
        failNextNew = true;
        CHECK(!(action ? Style_Export(nullptr) : Style_Import(nullptr)));
        CHECK(!failNextNew && errors == 1 && reportedError == ERROR_OUTOFMEMORY);
        CHECK(opens == 0 && saves == 0 && imports == 0 && exports == 0);
        CHECK(pathsAllocated == pathsReleased);
    }
#endif
    std::printf("Theme dialog checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
