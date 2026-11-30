#include <cstdio>
#include <cwchar>
#include <shlobj.h>
#include "Config\Config.h"
#include "Encoding.h"

SETTINGS_T Settings = {};
FLAGS_T Flags = {};
PATHS_T Paths = {};
extern "C" void TestSetPersistenceMode(int);
extern "C" void TestSetExpandMode(int);
extern "C" void TestFailHeap(int);
extern "C" bool TestHeapFailed();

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
bool IniSectionSetString(LPCWSTR, LPCWSTR, LPCWSTR value)
{
    ++saves;
    return SUCCEEDED(StringCchCopyW(savedValue, ARRAYSIZE(savedValue), value));
}
void DiagLog(const wchar_t*, ...) {}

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

#define StrDupW Duplicate
#include "Persistence.inc"
#undef StrDupW

int main()
{
    TestSetPersistenceMode(1);
    Settings.PreserveCaretPos = true;
    Paths.ModuleDirectory = Path_Allocate(L"D:\\app");
    HPATHL path = Path_Allocate(L"D:\\app\\first.txt");
    CHECK(Paths.ModuleDirectory && path);
    CHECK(_SavePathSetting(L"test", L"path", path, true));
    CHECK(saves == 1 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(3);
    CHECK(!_SavePathSetting(L"test", L"path", path, true));
    CHECK(saves == 1 && wcscmp(savedValue, L"first.txt\\") == 0);
    TestSetPersistenceMode(1);
    CHECK(Path_Reset(path, L"child\\..\\folder") > 0);
    CHECK(_SavePathSetting(L"test", L"path", path, false));
    CHECK(saves == 2 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(1);
    CHECK(!_SavePathSetting(L"test", L"path", path, false));
    CHECK(saves == 2 && wcscmp(savedValue, L"D:\\app\\folder") == 0);
    TestSetExpandMode(0);
    CHECK(Path_Reset(path, L"D:\\app\\first.txt") > 0);

    MRULIST list = {};
    list.iSize = 3;
    bool already = true;
    CHECK(MRU_AddPathChecked(&list, path, false, false, 1, 10, 11, L"first", &already));
    CHECK(!already && wcscmp(list.pszItems[0], L"D:\\app\\first.txt") == 0);
    CHECK(Path_Reset(path, L"D:\\app\\second.txt") > 0);
    CHECK(MRU_AddPathChecked(&list, path, false, false, 2, 20, 21, L"second", &already));
    CHECK(!already && wcscmp(list.pszBookMarks[1], L"first") == 0);
    CHECK(Path_Reset(path, L"D:\\app\\first.txt") > 0);
    CHECK(MRU_AddPathChecked(&list, path, false, false, 3, 30, 31, list.pszBookMarks[1], &already));
    CHECK(already && wcscmp(list.pszBookMarks[0], L"first") == 0);
    CHECK(wcscmp(list.pszItems[1], L"D:\\app\\second.txt") == 0);
    for (int fault = 1; fault <= 2; ++fault) {
        LPWSTR const oldItem = list.pszItems[0];
        LPWSTR const oldMarks = list.pszBookMarks[0];
        failDuplicate = fault;
        CHECK(!MRU_AddPathChecked(&list, path, false, false, 4, 40, 41, oldMarks, &already));
        CHECK(failDuplicate == 0);
        CHECK(list.pszItems[0] == oldItem && list.pszBookMarks[0] == oldMarks);
        CHECK(list.iCaretPos[0] == 30 && wcscmp(list.pszItems[1], L"D:\\app\\second.txt") == 0);
    }
    TestFailHeap(1);
    CHECK(!MRU_AddPathChecked(&list, path, false, false, 4, 40, 41, list.pszBookMarks[0], &already));
    CHECK(TestHeapFailed());
    CHECK(list.iCaretPos[0] == 30 && wcscmp(list.pszBookMarks[0], L"first") == 0);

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
    Path_Release(Paths.ModuleDirectory);
    std::printf("Persistence checks: %d failures\n", failures);
    return failures ? 1 : 0;
}
