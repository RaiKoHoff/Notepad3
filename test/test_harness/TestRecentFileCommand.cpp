#include <windows.h>
#include <cassert>
#include <cstdio>
#include <string>

struct FakePath { std::wstring text; bool missingBuffer; };
using HPATHL = FakePath*;
using FileLoadFlags = unsigned;
constexpr int IDM_FILE_RECENT = 1;
constexpr int FSF_Ask = 1;
constexpr FileLoadFlags FLF_None = 0, FLF_DontSave = 1, FLF_SkipUnicodeDetect = 2, FLF_SkipANSICPDetection = 4;
static struct { void* pFileMRU; } Globals;
static struct { bool SkipUnicodeDetection, SkipANSICodePageDetection; } Settings;
static int count = 1, dialogCalls, loads, errors, livePaths, allocationFailure;
static bool saveResult = true, dialogResult = true;
static FileLoadFlags loadFlags;
static std::wstring selected = L"C:\\long path\\recent.txt", loaded;

static int MRU_Count(void*) { return count; }
static bool FileSave(int) { return saveResult; }
static bool FileMRUDlg(HWND, std::wstring& result) {
    ++dialogCalls;
    if (dialogResult) { result = selected; }
    return dialogResult;
}
[[maybe_unused]] static HPATHL Path_Allocate(LPCWSTR text) {
    if (allocationFailure == 1) { return nullptr; }
    ++livePaths;
    if (allocationFailure == 2) { return new FakePath{ L"", true }; }
    if (allocationFailure == 3) { return new FakePath{ L"wrong", false }; }
    return new FakePath{ text, false };
}
[[maybe_unused]] static LPCWSTR Path_Get(HPATHL path) { return path && !path->missingBuffer ? path->text.c_str() : nullptr; }
[[maybe_unused]] static void Path_Release(HPATHL path) { if (path) { --livePaths; delete path; } }
[[maybe_unused]] static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { if (error == ERROR_OUTOFMEMORY) { ++errors; } return error; }
static bool FileLoad(LPCWSTR path, FileLoadFlags flags, int, int) {
    ++loads; loaded = path ? path : L""; loadFlags = flags; return true;
}

#include "RecentFileCommand.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)
int main() {
    count = 0;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 0 && loads == 0 && livePaths == 0);
    count = 1;
    saveResult = false;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 0 && loads == 0 && livePaths == 0);
    saveResult = true;
    dialogResult = false;
    TestRecentFileCommand(nullptr);
    CHECK(dialogCalls == 1 && loads == 0 && errors == 0 && livePaths == 0);
    dialogResult = true;
#if RECENT_PATH_TEXT
    int const expectedErrors = 0;
#else
    int const expectedErrors = 3;
    for (allocationFailure = 1; allocationFailure <= 3; ++allocationFailure) {
        TestRecentFileCommand(nullptr);
        CHECK(loads == 0 && errors == allocationFailure && livePaths == 0);
    }
    allocationFailure = 0;
#endif
    Settings.SkipUnicodeDetection = true;
    Settings.SkipANSICodePageDetection = true;
    TestRecentFileCommand(nullptr);
    CHECK(loads == 1 && loaded == selected && loadFlags == (FLF_DontSave | FLF_SkipUnicodeDetect | FLF_SkipANSICPDetection));
    CHECK(errors == expectedErrors && livePaths == 0);
    return failures ? 1 : 0;
}
