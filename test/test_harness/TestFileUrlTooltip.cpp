#include <windows.h>
#include <shlwapi.h>
#include <wininet.h>
#include <algorithm>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
extern "C" {
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};
}

static int failHeapAt;
static int failNewAt;
static int failLengthAt;
void* operator new(size_t size) {
    if (failLengthAt && --failLengthAt == 0) { throw std::length_error("injected"); }
    if (failNewAt && --failNewAt == 0) { throw std::bad_alloc(); }
    if (void* memory = std::malloc(size ? size : 1)) { return memory; }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
extern "C" LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes) {
    return (failHeapAt && --failHeapAt == 0) ? nullptr : HeapAlloc(heap, flags, bytes);
}
extern "C" LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID ptr, SIZE_T bytes) {
    return (failHeapAt && --failHeapAt == 0) ? nullptr : HeapReAlloc(heap, flags, ptr, bytes);
}
extern "C" BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID ptr) { return HeapFree(heap, flags, ptr); }
static int diagnostics;
extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static WCHAR checkedPath[PATHLONG_MAX_CCH];
static char lastTip[512];
static size_t lastHighlight;
static int classification;
#if TEXT_FILE_URL_TOOLTIP
static DWORD TestFileAttributes(LPCWSTR path) {
    StringCchCopyW(checkedPath, COUNTOF(checkedPath), path);
    return classification == 1 ? FILE_ATTRIBUTE_NORMAL : classification == 2 ? FILE_ATTRIBUTE_DIRECTORY : INVALID_FILE_ATTRIBUTES;
}
#define Path_GetFileAttributesPath TestFileAttributes
#else
static bool TestExistingFile(HPATHL path) {
    StringCchCopyW(checkedPath, COUNTOF(checkedPath), Path_Get(path));
    return classification == 1;
}
[[maybe_unused]] static bool TestExistingDirectory(HPATHL) { return classification == 2; }
#define Path_IsExistingFile TestExistingFile
#define Path_IsExistingDirectory TestExistingDirectory
#endif
[[maybe_unused]] static void GetLngStringW2MB(int id, char* output, int capacity) {
    StringCchPrintfA(output, capacity, "%d", id);
}
#define IDS_MUI_URL_FILE_EXISTS 1
#define IDS_MUI_URL_DIR_EXISTS 2
#define IDS_MUI_URL_PATH_NOT_FOUND 3
#define IDS_MUI_URL_OPEN_FILE 4
static constexpr UINT Encoding_SciCP = CP_UTF8;
static bool failUrlConversion;
static bool unterminatedUrlResult;
static int failTextConversionAt;
static int TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH text, int length, LPWSTR output, int capacity) {
    if (failTextConversionAt && --failTextConversionAt == 0) { return 0; }
    return MultiByteToWideChar(codePage, flags, text, length, output, capacity);
}
#define MultiByteToWideChar TestMultiByteToWideChar
static HRESULT TestPathCreateFromUrl(LPCWSTR url, LPWSTR path, DWORD* length, DWORD flags) {
    if (unterminatedUrlResult) {
        std::fill_n(path, *length, L'x');
        return S_OK;
    }
    return failUrlConversion ? E_FAIL : PathCreateFromUrlW(url, path, length, flags);
}
#define PathCreateFromUrlW TestPathCreateFromUrl
static bool failNormalize;
static bool TestNormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative)
{
    if (failNormalize) { failNormalize = false; return false; }
    return Path_NormalizeText(path, base, realPath, searchPathIfRelative);
}
#define Path_NormalizeText TestNormalizeText

#include "FileUrlTooltip.inc"

[[maybe_unused]] static bool IsSet(HPATHL path) { return path != nullptr; }
[[maybe_unused]] static bool IsSet(const std::wstring& path) { return !path.empty(); }
[[maybe_unused]] static size_t OutputLength(HPATHL path) { return Path_GetLength(path); }
[[maybe_unused]] static size_t OutputLength(const std::wstring& path) { return path.size(); }
[[maybe_unused]] static void ResetOutput(HPATHL& path) { Path_Release(path); path = nullptr; }
[[maybe_unused]] static void ResetOutput(std::wstring& path) { path.clear(); }

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.WorkingDirectory = L"C:\\startup";
    classification = 1;
    TestFileUrl("file:///C:/test%20file.txt:42");
    CHECK(wcscmp(checkedPath, L"C:\\test file.txt") == 0);
    CHECK(strcmp(lastTip, "14") == 0 && lastHighlight == 1);
    classification = 2;
    TestFileUrl("file:///C:/folder");
    CHECK(wcscmp(checkedPath, L"C:\\folder") == 0);
    CHECK(strcmp(lastTip, "24") == 0 && lastHighlight == 1);
    classification = 0;
    TestFileUrl("file:///C:/missing");
    CHECK(wcscmp(checkedPath, L"C:\\missing") == 0);
    CHECK(strcmp(lastTip, "3") == 0 && lastHighlight == 0);
    failUrlConversion = true;
    TestFileUrl("file:///C:/fallback.txt:42");
    CHECK(wcscmp(checkedPath, L"C:\\startup\\file://\\C:\\fallback.txt") == 0);
#if STANDARD_FILE_URL_TOOLTIP
    failUrlConversion = false;
    char const* const url = "file:///C:/a-long-tooltip-path.txt";
#if TEXT_FILE_URL_TOOLTIP
    std::wstring path;
#define OUTPUT path
#else
    HPATHL path = nullptr;
#define OUTPUT &path
#endif
    lastTip[0] = '\0';
    int const oldDiagnostics = diagnostics;
    failNewAt = 1;
    TestFileUrl(url);
    CHECK(!failNewAt && lastTip[0] == '\0' && diagnostics == oldDiagnostics + 1);
    for (int failure = 1; failure <= 2; ++failure) {
        failNewAt = failure;
        CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_OUTOFMEMORY && !failNewAt && !IsSet(path));
        failLengthAt = failure;
        CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_INSUFFICIENT_BUFFER && !failLengthAt && !IsSet(path));
    }
    failNormalize = true;
    CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_OUTOFMEMORY && !failNormalize && !IsSet(path));
    unterminatedUrlResult = true;
    CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_INVALID_DATA && !IsSet(path));
    unterminatedUrlResult = false;
    CHECK(_PrepareFileUrlTooltip(nullptr, 1, OUTPUT) == ERROR_INVALID_DATA && !IsSet(path));
    CHECK(_PrepareFileUrlTooltip(url, 0, OUTPUT) == ERROR_INVALID_DATA && !IsSet(path));
#if defined(_WIN64)
    CHECK(_PrepareFileUrlTooltip(url, (DocPos)INT_MAX + 1, OUTPUT) == ERROR_INVALID_DATA && !IsSet(path));
#endif
    for (int failure = 1; failure <= 2; ++failure) {
        failTextConversionAt = failure;
        CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_INVALID_DATA && !failTextConversionAt && !IsSet(path));
    }
    std::string boundaryUrl = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH - 11, 'a');
    CHECK(boundaryUrl.size() == INTERNET_MAX_URL_LENGTH);
    CHECK(_PrepareFileUrlTooltip(boundaryUrl.data(), (DocPos)boundaryUrl.size(), OUTPUT) == ERROR_SUCCESS && IsSet(path));
#if TEXT_FILE_URL_TOOLTIP
    std::wstring const prepared = path;
    failNewAt = 1;
    CHECK(_PrepareFileUrlTooltip(url, strlen(url), OUTPUT) == ERROR_OUTOFMEMORY && path == prepared);
#endif
    ResetOutput(path);
    std::string longUrl = "file:///C:/" + std::string(INTERNET_MAX_URL_LENGTH, 'a');
    failUrlConversion = true;
    CHECK(_PrepareFileUrlTooltip(longUrl.data(), (DocPos)longUrl.size(), OUTPUT) == ERROR_SUCCESS && IsSet(path));
    CHECK(OutputLength(path) > INTERNET_MAX_URL_LENGTH);
    ResetOutput(path);
    failUrlConversion = false;
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    char* const pages = static_cast<char*>(VirtualAlloc(nullptr, info.dwPageSize * 2, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    CHECK(pages != nullptr);
    if (pages) {
        DWORD oldProtect = 0;
        CHECK(VirtualProtect(pages + info.dwPageSize, info.dwPageSize, PAGE_NOACCESS, &oldProtect));
        char* const edge = pages + info.dwPageSize - 5;
        memcpy(edge, "FiLe:", 5);
        CHECK(_IsFileUrlForTooltip(edge, 5));
        CHECK(!_IsFileUrlForTooltip(edge + 1, 4));
        CHECK(!_IsFileUrlForTooltip(nullptr, 5));
        CHECK(VirtualFree(pages, 0, MEM_RELEASE));
    }
#endif
    std::printf("File URL tooltip characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
