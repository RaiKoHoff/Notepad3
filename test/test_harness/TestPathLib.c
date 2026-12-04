#include <stdio.h>
#include <wchar.h>
#include <shlobj.h>
#include <shlwapi.h>
#include "PathLib.h"

void TestSetResolveToUNCPaths(bool value);
bool TestKnownFolderCpp(HPATHL path);
bool TestExpandPathChecked(HPATHL path);
bool TestCanonicalizeText(HPATHL path, LPCWSTR base);
size_t TestNormalizeText(HPATHL path, LPCWSTR base, bool realPath, bool search);
int TestCompareText(HPATHL first, HPATHL second, LPCWSTR base, bool normalize);
bool TestAbsolutePathChecked(HPATHL path, bool expand);
bool TestRelativePathChecked(HPATHL path, bool isFile, bool unexpandEnv, bool unexpandDocs);
void TestSetEnvMode(int mode);
void TestSetSearchMode(int mode);
void TestSetFinalMode(int mode);
int TestSearchCalls(void);
int TestFinalCalls(void);
void TestSetLongPathMode(int mode);
int TestLongPathCalls(void);
void TestSetShortPathMode(int mode);
int TestShortPathCalls(void);
void TestSetExpandMode(int mode);
int TestExpandReads(void);
void TestSetPersistenceMode(int mode);
void TestSetCacheMode(int mode);
int TestModuleCalls(void);
int TestCurrentCalls(void);
void TestFailNew(int at);
void TestFailLargeNew(void);
bool TestNewFailed(void);
void TestFailLength(void);
void TestFailLargeLength(void);
bool TestLengthFailed(void);
int TestDiagnosticCount(void);
void TestFailRealloc(void);
bool TestReallocFailed(void);
void TestFailHeap(int at);
bool TestHeapFailed(void);
#if HAS_MODULE_TEXT
bool TestModulePathText(HPATHL path);
#endif
#if HAS_APP_DIRECTORY_TEXT
bool TestAppDirectoryText(HPATHL path);
#endif
#if HAS_CURRENT_DIRECTORY_TEXT
bool TestCurrentDirectoryText(HPATHL path);
#endif
#if HAS_RELATIVE_PATH_TEXT
bool TestRelativePathText(void);
#endif
#if HAS_APPEND_TEXT
bool TestAppendText(void);
#endif
#if HAS_TRANSFORM_TEXT
bool TestTransformText(void);
#endif
#if HAS_INI_PATH_TEXT
bool TestIniPathText(void);
#endif
#if HAS_KNOWN_FOLDER_FAILURE
bool TestKnownFolderText(void);
#endif
void TestObservePath(LPCWSTR path, LPCWSTR expected);
int TestObservedPathCalls(void);
int TestObservedPathChanges(void);
void TestSetShellMode(int mode);
int TestShellSaves(void);
int TestShellLoads(void);
int TestShellLinkReleases(void);
int TestShellPersistReleases(void);
int TestShellPathCapacity(void);
void TestShellSetResult(LPCWSTR path);
LPCWSTR TestShellSavePath(void);
LPCWSTR TestShellTarget(void);
#if HAS_RAW_ATTRIBUTES
void TestSetAttributeMode(int mode);
LPCWSTR TestAttributePath(void);
bool TestRawAttributes(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data);
#endif
#if HAS_MRU_PATHS
bool TestRawUNC(LPCWSTR path);
LPCWSTR TestRawFileName(LPCWSTR path);
DWORD TestRawBasicAttributes(LPCWSTR path);
void TestSetBasicAttributeMode(int mode);
#endif
#if HAS_EXTENSION_TEXT
LPCWSTR TestRawExtension(LPCWSTR path);
int TestCompareRawText(HPATHL first, LPCWSTR second, LPCWSTR base, bool normalize);
#endif
#if HAS_DROP_PATH_TEXT
int TestComparePathTexts(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize);
bool TestDeletePath(LPCWSTR path);
#endif

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main(void)
{
    HPATHL path = Path_Allocate(L"C:\\work\\folder");
    HPATHL other = Path_Allocate(L"c:\\WORK\\folder");
    HPATHL empty = Path_Allocate(L"");
    CHECK(path && other && empty);
    if (!path || !other || !empty) return 1;

#if HAS_MRU_PATHS
    LPCWSTR const mruPaths[] = {
        L"", L"name.txt", L"C:", L"C:relative.txt", L"C:\\",
        L"C:\\dir\\file.txt", L"C:\\dir\\", L"C:/dir/file.txt",
        L"\\\\server\\share", L"\\\\server\\share\\",
        L"\\\\server\\share\\dir\\file.txt", L"\\\\?\\UNC\\server\\share\\dir\\file.txt",
        L"\\\\?\\C:\\dir\\file.txt", L"\\\\.\\device\\file.txt",
        L"\\\\server\\\\file.txt", L"/relative/file.txt", L"file.\U0001F600"
    };
    CHECK(!TestRawUNC(NULL) && TestRawFileName(NULL) == NULL);
    for (size_t i = 0; i < ARRAYSIZE(mruPaths); ++i) {
        HPATHL const original = Path_Allocate(mruPaths[i]);
        CHECK(original != NULL);
        if (!original) continue;
        LPCWSTR const rawName = TestRawFileName(mruPaths[i]);
        LPCWSTR const oldName = Path_FindFileName(original);
        CHECK(TestRawUNC(mruPaths[i]) == Path_IsValidUNC(original));
        CHECK(rawName && oldName && wcscmp(rawName, oldName) == 0);
        CHECK(rawName && oldName && rawName - mruPaths[i] == oldName - Path_Get(original));
        Path_Release(original);
    }
    TestSetBasicAttributeMode(1);
    CHECK(Path_Reset(path, L"C:\\folder\\file.txt") > 0);
    CHECK(Path_GetFileAttributes(path) == FILE_ATTRIBUTE_HIDDEN);
    CHECK(TestRawBasicAttributes(Path_Get(path)) == FILE_ATTRIBUTE_HIDDEN);
    CHECK(wcscmp(TestAttributePath(), Path_Get(path)) == 0);
    TestSetBasicAttributeMode(2);
    CHECK(Path_GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES);
    CHECK(TestRawBasicAttributes(Path_Get(path)) == INVALID_FILE_ATTRIBUTES);
    TestSetBasicAttributeMode(0);
#endif

#if HAS_RAW_ATTRIBUTES
    WCHAR attributeInputs[7][320] = {
        L"C:\\folder\\file.txt", L"C:\\", L"C:\\", L"C:\\", L"\\\\server\\share\\",
        L"\\\\?\\C:\\", L"\\\\.\\device\\"
    };
    for (int input = 1; input < 7; ++input) {
        size_t const start = wcslen(attributeInputs[input]);
        size_t const length = input == 1 ? 259 : input == 2 ? 260 : 300;
        for (size_t i = start; i < length; ++i) attributeInputs[input][i] = L'a';
        attributeInputs[input][length] = L'\0';
    }
    TestSetAttributeMode(1);
    for (int input = 0; input < 7; ++input) {
        HPATHL const original = Path_Allocate(attributeInputs[input]);
        CHECK(original != NULL);
        if (!original) continue;
        WIN32_FILE_ATTRIBUTE_DATA rawData = { 0 }, handleData = { 0 };
        CHECK(Path_GetFileAttributesEx(original, GetFileExInfoStandard, &handleData));
        WCHAR expected[340];
        CHECK(SUCCEEDED(StringCchCopyW(expected, ARRAYSIZE(expected), TestAttributePath())));
        CHECK(TestRawAttributes(attributeInputs[input], &rawData));
        CHECK(wcscmp(TestAttributePath(), expected) == 0);
        CHECK(rawData.nFileSizeLow == 17 && handleData.nFileSizeLow == 17);
        CHECK(wcscmp(Path_Get(original), attributeInputs[input]) == 0);
        if (input <= 1 || input >= 5) {
            CHECK(wcscmp(expected, attributeInputs[input]) == 0);
        } else if (input <= 3) {
            CHECK(wcscmp(expected, attributeInputs[input]) == 0 ||
                (wcsncmp(expected, L"\\\\?\\", 4) == 0 && wcscmp(expected + 4, attributeInputs[input]) == 0));
        } else {
            CHECK(wcscmp(expected, attributeInputs[input]) == 0 ||
                (wcsncmp(expected, L"\\\\?\\UNC\\", 8) == 0 && wcscmp(expected + 8, attributeInputs[input] + 2) == 0));
        }
        TestSetAttributeMode(2);
        CHECK(!TestRawAttributes(attributeInputs[input], &rawData));
        CHECK(!Path_GetFileAttributesEx(original, GetFileExInfoStandard, &handleData));
        TestSetAttributeMode(1);
        Path_Release(original);
    }
    WIN32_FILE_ATTRIBUTE_DATA failedData = { 0 };
    TestFailHeap(1);
    CHECK(!TestRawAttributes(L"C:\\file", &failedData) && TestHeapFailed());
    TestSetAttributeMode(0);
#endif

    TestSetCacheMode(3);
    Path_GetModuleFilePath(path);
    CHECK(Path_IsEmpty(path) && TestModuleCalls() == 1);
    CHECK(Path_Reset(path, L"retain-app") > 0);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"retain-app") == 0 && TestModuleCalls() == 2);
    CHECK(Path_Reset(path, L"retain-current") > 0);
    CHECK(!Path_GetCurrentDirectory(path));
    CHECK(GetLastError() == ERROR_ACCESS_DENIED);
    CHECK(wcscmp(Path_Get(path), L"retain-current") == 0 && TestCurrentCalls() == 1);
    TestSetCacheMode(4);
    Path_GetModuleFilePath(path);
    CHECK(Path_IsEmpty(path) && TestModuleCalls() == 1);
    CHECK(Path_Reset(path, L"retain-current") > 0);
    CHECK(!Path_GetCurrentDirectory(path));
    CHECK(GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(wcscmp(Path_Get(path), L"retain-current") == 0 && TestCurrentCalls() == 1);
    TestSetCacheMode(1);
    TestFailNew(1);
    Path_GetModuleFilePath(path);
    CHECK(TestNewFailed() && Path_IsEmpty(path));
    CHECK(Path_Reset(path, L"retain-current") > 0);
    TestFailNew(1);
    CHECK(!Path_GetCurrentDirectory(path));
    CHECK(GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
    CHECK(TestNewFailed() && wcscmp(Path_Get(path), L"retain-current") == 0);
    Path_GetModuleFilePath(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first\\Notepad3.exe") == 0 && TestModuleCalls() == 1);
    TestFailHeap(1);
    Path_GetModuleFilePath(path);
    CHECK(TestHeapFailed() && Path_IsEmpty(path) && TestModuleCalls() == 1);
    CHECK(Path_Reset(path, L"retain-app") > 0);
    TestFailNew(1);
    Path_GetAppDirectory(path);
    CHECK(TestNewFailed() && wcscmp(Path_Get(path), L"retain-app") == 0);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first") == 0 && TestModuleCalls() == 1);
    CHECK(Path_Reset(path, L"retain-app") > 0);
    TestFailHeap(1);
    Path_GetAppDirectory(path);
    CHECK(TestHeapFailed() && wcscmp(Path_Get(path), L"retain-app") == 0);
    CHECK(Path_GetCurrentDirectory(path));
    CHECK(wcscmp(Path_Get(path), L"D:\\first\\working") == 0 && TestCurrentCalls() == 1);
    CHECK(Path_Reset(path, L"retain-current") > 0);
    TestFailHeap(1);
    CHECK(!Path_GetCurrentDirectory(path));
    CHECK(GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
    CHECK(TestHeapFailed() && wcscmp(Path_Get(path), L"retain-current") == 0 && TestCurrentCalls() == 1);
    TestSetCacheMode(2);
    Path_GetModuleFilePath(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first\\Notepad3.exe") == 0 && TestModuleCalls() == 0);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first") == 0);
    CHECK(Path_GetCurrentDirectory(path));
    CHECK(wcscmp(Path_Get(path), L"D:\\first\\working") == 0 && TestCurrentCalls() == 0);
    Path_GetModuleFilePath(NULL);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first") == 0 && TestModuleCalls() == 0);
    Path_GetModuleFilePath(path);
    CHECK(wcscmp(Path_Get(path), L"E:\\second\\Notepad3.exe") == 0 && TestModuleCalls() == 1);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\first") == 0 && TestModuleCalls() == 1);
    Path_GetModuleFilePath(NULL);
    Path_GetAppDirectory(NULL);
    CHECK(Path_GetCurrentDirectory(NULL));
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"E:\\second") == 0 && TestModuleCalls() == 2);
    CHECK(Path_GetCurrentDirectory(path));
    CHECK(wcscmp(Path_Get(path), L"E:\\second\\working") == 0 && TestCurrentCalls() == 1);
    Path_GetModuleFilePath(NULL);
    Path_GetAppDirectory(NULL);
    CHECK(Path_GetCurrentDirectory(NULL));
    TestSetCacheMode(5);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\") == 0 && TestModuleCalls() == 1);
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(6);
    Path_GetAppDirectory(path);
    CHECK(wcscmp(Path_Get(path), L"\\\\server\\share") == 0 && TestModuleCalls() == 1);
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetCacheMode(0);
#if HAS_MODULE_TEXT
    CHECK(TestModulePathText(path));
#endif
#if HAS_APP_DIRECTORY_TEXT
    CHECK(TestAppDirectoryText(path));
#endif
#if HAS_CURRENT_DIRECTORY_TEXT
    CHECK(TestCurrentDirectoryText(path));
#endif
#if HAS_RELATIVE_PATH_TEXT
    CHECK(TestRelativePathText());
#endif
#if HAS_APPEND_TEXT
    CHECK(TestAppendText());
#endif
#if HAS_TRANSFORM_TEXT
    CHECK(TestTransformText());
#endif
#if HAS_INI_PATH_TEXT
    CHECK(TestIniPathText());
#endif

    TestSetPersistenceMode(1);
#if HAS_KNOWN_FOLDER_FAILURE
    CHECK(TestKnownFolderText());
#endif
    CHECK(Path_Reset(path, L"docs\\item.txt") > 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), L"D:\\app\\docs\\item.txt") == 0);
    WCHAR smallOutput[12] = L"docs\\a.txt";
    PathAbsoluteFromApp(smallOutput, ARRAYSIZE(smallOutput), false);
    CHECK(wcscmp(smallOutput, L"docs\\a.txt") == 0);
    Path_RelativeToApp(path, true, false, false);
    CHECK(wcscmp(Path_Get(path), L"docs\\item.txt") == 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), L"D:\\app\\docs\\item.txt") == 0);
    CHECK(Path_Reset(path, L"D:\\users\\documents\\item.txt") > 0);
    Path_RelativeToApp(path, true, false, true);
    CHECK(wcscmp(Path_Get(path), L"%CSIDL:MYDOCUMENTS%\\item.txt") == 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), L"D:\\users\\documents\\item.txt") == 0);
    CHECK(Path_Reset(path, L"%CSIDL:DESKTOP%\\one\\%CSIDL:DESKTOP%") > 0);
    Path_ExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"D:\\users\\desktop\\one\\D:\\users\\desktop") == 0);
    CHECK(Path_Reset(path, L"D:\\prefix\\%CSIDL:DESKTOP%") > 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), L"D:\\prefix\\%CSIDL:DESKTOP%") == 0);
    TestSetPersistenceMode(2);
    CHECK(Path_Reset(path, L"%CSIDL:DESKTOP%\\item.txt") > 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), L"D:\\app\\item.txt") == 0);
    WCHAR persistenceCwd[MAX_PATH];
    DWORD const persistenceCwdLen = GetCurrentDirectoryW(ARRAYSIZE(persistenceCwd), persistenceCwd);
    CHECK(persistenceCwdLen > 0 && persistenceCwdLen < ARRAYSIZE(persistenceCwd));
    CHECK(Path_Reset(path, L"%CSIDL:MYDOCUMENTS%") > 0);
    Path_AbsoluteFromApp(path, false);
    CHECK(wcscmp(Path_Get(path), persistenceCwd) == 0);
    CHECK(Path_Reset(path, L"retain-current") > 0);
    TestFailHeap(1);
    CHECK(!Path_GetCurrentDirectory(path));
    CHECK(TestHeapFailed() && wcscmp(Path_Get(path), L"retain-current") == 0);
    CHECK(GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
    CHECK(Path_Reset(path, L"retain-app") > 0);
    TestFailHeap(1);
    Path_GetAppDirectory(path);
    CHECK(TestHeapFailed() && wcscmp(Path_Get(path), L"retain-app") == 0);
    TestSetPersistenceMode(3);
    CHECK(Path_Reset(path, L"%CSIDL:DESKTOP%\\item.txt") > 0);
    CHECK(!TestExpandPathChecked(path));
    CHECK(wcscmp(Path_Get(path), L"%CSIDL:DESKTOP%\\item.txt") == 0);
    CHECK(!TestAbsolutePathChecked(path, true));
    CHECK(wcscmp(Path_Get(path), L"%CSIDL:DESKTOP%\\item.txt") == 0);
    CHECK(Path_Reset(path, L"D:\\users\\documents\\item.txt") > 0);
    CHECK(!TestRelativePathChecked(path, true, true, true));
    CHECK(wcscmp(Path_Get(path), L"D:\\users\\documents\\item.txt") == 0);
    TestSetPersistenceMode(1);
    CHECK(Path_Reset(path, L"\"%CSIDL:DESKTOP%\\item.txt\"") > 0);
    TestSetExpandMode(1);
    CHECK(!TestExpandPathChecked(path));
    CHECK(wcscmp(Path_Get(path), L"\"%CSIDL:DESKTOP%\\item.txt\"") == 0);
    TestSetExpandMode(0);
    for (int kind = 0; kind < 3; ++kind) {
        LPCWSTR const source = kind == 0 ? L"%CSIDL:DESKTOP%\\item.txt"
            : kind == 1 ? L"long-relative-directory\\item.txt" : L"D:\\users\\documents\\item.txt";
        bool reachedEnd = false;
        for (int failure = 1; failure <= 128; ++failure) {
            CHECK(Path_Reset(path, source) > 0);
            TestFailHeap(failure);
            bool const complete = kind == 0 ? TestExpandPathChecked(path)
                : kind == 1 ? TestAbsolutePathChecked(path, true)
                : TestRelativePathChecked(path, true, true, true);
            bool const consumed = TestHeapFailed();
            TestFailHeap(0);
            if (!consumed) {
                CHECK(complete);
                reachedEnd = true;
                break;
            }
            CHECK(!complete);
            CHECK(wcscmp(Path_Get(path), source) == 0);
        }
        CHECK(reachedEnd);
    }
    for (int kind = 0; kind < 3; ++kind) {
        LPCWSTR const source = kind == 0 ? L"%CSIDL:DESKTOP%\\long-fixture-item.txt"
            : kind == 1 ? L"long-relative-directory\\item.txt" : L"D:\\users\\documents\\item.txt";
        bool reachedEnd = false;
        for (int failure = 1; failure <= 64; ++failure) {
            CHECK(Path_Reset(path, source) > 0);
            TestFailNew(failure);
            bool const complete = kind == 0 ? TestExpandPathChecked(path)
                : kind == 1 ? TestAbsolutePathChecked(path, true)
                : TestRelativePathChecked(path, true, true, true);
            bool const consumed = TestNewFailed();
            TestFailNew(0);
            if (!consumed) {
                CHECK(complete);
                reachedEnd = true;
                break;
            }
            CHECK(!complete);
            CHECK(wcscmp(Path_Get(path), source) == 0);
        }
        CHECK(reachedEnd);
    }
    Path_GetCurrentDirectory(NULL);
    Path_GetAppDirectory(NULL);
    Path_GetModuleFilePath(NULL);
    TestSetPersistenceMode(0);

    CHECK(Path_Reset(path, L"C:\\work\\folder") > 0);
    CHECK(Path_StrgComparePath(path, other, NULL, false) == 0);
    CHECK(Path_StrgComparePath(empty, empty, NULL, false) == -1);
    CHECK(Path_StrgComparePath(path, empty, NULL, false) == 1);
    struct PrefixCase { LPCWSTR prefix; LPCWSTR target; bool result; } const prefixCases[] = {
        { L"C:\\folder", L"c:\\FOLDER\\child", true },
        { L"C:\\folder", L"C:\\folder2", true },
        { L"C:\\folder\\..\\item", L"C:\\item\\child", true },
        { L"C:/folder", L"C:\\folder\\child", true },
        { L"C:\\longer", L"C:\\long", false },
        { L"", L"C:\\folder", false },
        { L"\\\\server\\share", L"\\\\SERVER\\share\\file", true }
    };
    for (size_t i = 0; i < ARRAYSIZE(prefixCases); ++i) {
        CHECK(Path_Reset(path, prefixCases[i].prefix) > 0);
        CHECK(Path_Reset(other, prefixCases[i].target) > 0);
        CHECK(Path_IsPrefix(path, other) == prefixCases[i].result);
    }
    struct CommonCase { LPCWSTR first; LPCWSTR second; LPCWSTR result; } const commonCases[] = {
        { L"C:\\Folder\\one", L"c:\\folder\\two", L"C:\\Folder\\" },
        { L"C:\\folder", L"C:\\folder2", L"C:\\folder" },
        { L"C:/folder", L"C:\\folder", L"C:" },
        { L"abc", L"ABC", L"abc" },
        { L"", L"abc", L"" },
        { L"X:\\a", L"Y:\\a", L"" }
    };
    for (size_t i = 0; i < ARRAYSIZE(commonCases); ++i) {
        CHECK(Path_Reset(path, commonCases[i].first) > 0);
        CHECK(Path_Reset(other, commonCases[i].second) > 0);
        CHECK(Path_Reset(empty, L"old result") > 0);
        size_t const expected = wcslen(commonCases[i].result);
        CHECK(Path_CommonPrefix(path, other, NULL) == expected);
        CHECK(Path_CommonPrefix(path, other, empty) == expected);
        CHECK(wcscmp(Path_Get(empty), commonCases[i].result) == 0);
        CHECK(Path_CommonPrefix(path, other, path) == expected);
        CHECK(wcscmp(Path_Get(path), commonCases[i].result) == 0);
        CHECK(Path_Reset(path, commonCases[i].first) > 0);
        CHECK(Path_CommonPrefix(path, other, other) == expected);
        CHECK(wcscmp(Path_Get(other), commonCases[i].result) == 0);
    }
    HPATHL const lazyPrefix = Path_Allocate(NULL);
    CHECK(lazyPrefix != NULL);
    CHECK(!Path_IsPrefix(lazyPrefix, path));
    CHECK(!Path_IsPrefix(NULL, path));
    CHECK(Path_CommonPrefix(lazyPrefix, NULL, empty) == 0 && Path_IsEmpty(empty));
    Path_Release(lazyPrefix);
    CHECK(Path_Reset(path, L"C:\\long-prefix-directory\\one") > 0);
    CHECK(Path_Reset(other, L"c:\\LONG-PREFIX-DIRECTORY\\two") > 0);
    LPCWSTR const commonSource = L"C:\\long-prefix-directory\\one";
    size_t const commonLength = wcslen(L"C:\\long-prefix-directory\\");
    TestFailNew(1);
    CHECK(Path_CommonPrefix(path, other, NULL) == commonLength);
    CHECK(!TestNewFailed());
    TestFailNew(0);
    for (int kind = 0; kind < 3; ++kind) {
        CHECK(Path_Reset(path, commonSource) > 0);
        CHECK(Path_Reset(empty, L"unchanged") > 0);
        HPATHL const destination = kind == 0 ? empty : kind == 1 ? path : other;
        LPCWSTR const original = kind == 0 ? L"unchanged" : kind == 1 ? commonSource : L"c:\\LONG-PREFIX-DIRECTORY\\two";
        TestFailNew(1);
        CHECK(Path_CommonPrefix(path, other, destination) == 0);
        CHECK(TestNewFailed());
        CHECK(wcscmp(Path_Get(destination), original) == 0);
        TestFailLength();
        CHECK(Path_CommonPrefix(path, other, destination) == 0);
        CHECK(TestLengthFailed());
        CHECK(wcscmp(Path_Get(destination), original) == 0);
        for (int failure = 1; failure <= 2; ++failure) {
            TestFailHeap(failure);
            CHECK(Path_CommonPrefix(path, other, destination) == 0);
            CHECK(TestHeapFailed());
            CHECK(wcscmp(Path_Get(destination), original) == 0);
        }
    }
    for (int failure = 1; failure <= 4; ++failure) {
        TestFailHeap(failure);
        CHECK(!Path_IsPrefix(path, path));
        CHECK(TestHeapFailed());
        CHECK(wcscmp(Path_Get(path), commonSource) == 0);
    }
    CHECK(Path_IsPrefix(path, path));
    CHECK(Path_Reset(empty, L"") > 0);
    CHECK(Path_Reset(path, L"C:\\work\\folder") > 0);
    CHECK(Path_Append(path, L"..\\file name.txt"));
    CHECK(wcscmp(Path_Get(path), L"C:\\work\\file name.txt") == 0);
    CHECK(wcscmp(Path_FindFileName(path), L"file name.txt") == 0);
    CHECK(wcscmp(Path_FindExtension(path), L".txt") == 0);
    CHECK(Path_QuoteSpaces(path, false));
    CHECK(wcscmp(Path_Get(path), L"\"C:\\work\\file name.txt\"") == 0);
    Path_UnQuoteSpaces(path);
    CHECK(wcscmp(Path_Get(path), L"C:\\work\\file name.txt") == 0);

    struct RemoveSpecCase { LPCWSTR input; LPCWSTR result; } const removeSpecCases[] = {
        { L"", L"" },
        { L"filename.txt", L"filename.txt" },
        { L"C:\\", L"C:\\" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\", L"\\\\?\\C:\\" },
        { L"\\\\?\\C:\\file.txt", L"\\\\?\\C:\\" },
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\folder\\", L"C:\\folder" },
        { L"C:\\\x03a9\\file.txt", L"C:\\\x03a9" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"folder \\file.txt", L"folder" }
    };
    for (size_t i = 0; i < ARRAYSIZE(removeSpecCases); ++i) {
        CHECK(Path_Reset(path, removeSpecCases[i].input) > 0);
        CHECK(Path_RemoveFileSpec(path));
        CHECK(wcscmp(Path_Get(path), removeSpecCases[i].result) == 0);
    }
    struct StripCase { LPCWSTR input; bool changed; LPCWSTR result; } const stripCases[] = {
        { L"", false, L"" },
        { L"filename.txt", false, L"filename.txt" },
        { L"C:\\", true, L"" },
        { L"C:\\file.txt", true, L"file.txt" },
        { L"C:relative.txt", true, L"" },
        { L"folder/file.txt", true, L"file.txt" },
        { L"folder\\", true, L"" }
    };
    for (size_t i = 0; i < ARRAYSIZE(stripCases); ++i) {
        CHECK(Path_Reset(path, stripCases[i].input) > 0);
        CHECK(Path_StripPath(path) == stripCases[i].changed);
        CHECK(wcscmp(Path_Get(path), stripCases[i].result) == 0);
    }
    struct QuoteCase { LPCWSTR input; bool force; bool found; LPCWSTR quoted; LPCWSTR unquoted; } const quoteCases[] = {
        { L"", false, false, L"", L"" },
        { L"", true, true, L"\"\"", L"" },
        { L"simple", false, false, L"simple", L"simple" },
        { L"simple", true, true, L"\"simple\"", L"simple" },
        { L"two words", false, true, L"\"two words\"", L"two words" },
        { L"two\twords", false, false, L"two\twords", L"two\twords" },
        { L"\"already quoted", false, true, L"\"already quoted", L"already quoted" },
        { L"\"\x03a9\"", false, false, L"\"\x03a9\"", L"\x03a9" },
        { L"\x3000\"name\"\x3000", false, false, L"\x3000\"name\"\x3000", L"\x3000\"name\"\x3000" },
        { L" \"\" spaced \"\" ", false, true, L"\" \"\" spaced \"\" \"", L"spaced" }
    };
    for (size_t i = 0; i < ARRAYSIZE(quoteCases); ++i) {
        CHECK(Path_Reset(path, quoteCases[i].input) > 0);
        CHECK(Path_QuoteSpaces(path, quoteCases[i].force) == quoteCases[i].found);
        CHECK(wcscmp(Path_Get(path), quoteCases[i].quoted) == 0);
        Path_UnQuoteSpaces(path);
        CHECK(wcscmp(Path_Get(path), quoteCases[i].unquoted) == 0);
    }
    HPATHL const lazyComponent = Path_Allocate(NULL);
    CHECK(lazyComponent && !Path_Get(lazyComponent));
    TestFailHeap(1);
    CHECK(Path_RemoveFileSpec(lazyComponent));
    CHECK(!Path_StripPath(lazyComponent));
    Path_UnQuoteSpaces(lazyComponent);
    CHECK(!Path_Get(lazyComponent) && !TestHeapFailed());
    CHECK(!Path_QuoteSpaces(lazyComponent, true) && TestHeapFailed());
    CHECK(!Path_Get(lazyComponent));
    TestFailHeap(0);
    CHECK(Path_QuoteSpaces(lazyComponent, true));
    CHECK(wcscmp(Path_Get(lazyComponent), L"\"\"") == 0);
    Path_Release(lazyComponent);
    LPCWSTR const quoteSource = L"C:\\long fixture directory\\long filename.txt";
    CHECK(Path_Reset(path, quoteSource) > 0);
    TestFailLength();
    CHECK(!Path_QuoteSpaces(path, false) && TestLengthFailed());
    CHECK(wcscmp(Path_Get(path), quoteSource) == 0);
    for (int kind = 0; kind < 2; ++kind) {
        bool reachedEnd = false;
        for (int failure = 1; failure <= 8; ++failure) {
            CHECK(Path_Reset(path, quoteSource) > 0);
            if (kind) { TestFailHeap(failure); }
            else { TestFailNew(failure); }
            bool const complete = Path_QuoteSpaces(path, false);
            bool const consumed = kind ? TestHeapFailed() : TestNewFailed();
            if (kind) { TestFailHeap(0); }
            else { TestFailNew(0); }
            if (!consumed) {
                CHECK(complete && wcscmp(Path_Get(path), L"\"C:\\long fixture directory\\long filename.txt\"") == 0);
                reachedEnd = true;
                break;
            }
            CHECK(!complete && wcscmp(Path_Get(path), quoteSource) == 0);
        }
        CHECK(reachedEnd);
    }

    struct AppendCase { LPCWSTR base; LPCWSTR suffix; LPCWSTR result; } const appendCases[] = {
        { L"C:\\base", L"child\\..\\file", L"C:\\base\\file" },
        { L"C:\\base\\", L"child", L"C:\\base\\child" },
        { L"C:\\base", L"\\child", L"C:\\base\\child" },
        { L"", L"child", L"child" },
        { L"C:\\base\\..", L"", L"C:\\base\\.." },
        { L"C:\\base", NULL, L"C:\\base" },
        { L"\\\\server\\share\\folder", L"..\\file", L"\\\\server\\share\\file" }
    };
    for (size_t i = 0; i < ARRAYSIZE(appendCases); ++i) {
        CHECK(Path_Reset(path, appendCases[i].base) > 0);
        CHECK(Path_Append(path, appendCases[i].suffix));
        CHECK(wcscmp(Path_Get(path), appendCases[i].result) == 0);
    }
    struct ExtensionCase { LPCWSTR base; LPCWSTR extension; LPCWSTR result; } const extensionCases[] = {
        { L"C:\\folder.name\\file.txt", L"ini", L"C:\\folder.name\\file.ini" },
        { L"C:\\folder\\file", L".log", L"C:\\folder\\file.log" },
        { L"C:\\folder\\file.old", NULL, L"C:\\folder\\file" },
        { L"C:\\folder\\file.old", L"", L"C:\\folder\\file" },
        { L"C:\\folder\\.hidden", L"txt", L"C:\\folder\\.txt" },
        { L"C:\\folder\\file", L".", L"C:\\folder\\file." }
    };
    for (size_t i = 0; i < ARRAYSIZE(extensionCases); ++i) {
        CHECK(Path_Reset(path, extensionCases[i].base) > 0);
        CHECK(Path_RenameExtension(path, extensionCases[i].extension));
        CHECK(wcscmp(Path_Get(path), extensionCases[i].result) == 0);
    }
    CHECK(Path_Reset(path, L"C:\\base\\folder") > 0);
    CHECK(Path_Append(path, Path_FindFileName(path)));
    CHECK(wcscmp(Path_Get(path), L"C:\\base\\folder\\folder") == 0);
    CHECK(Path_Reset(path, L"C:\\folder\\name.longextension") > 0);
    CHECK(Path_RenameExtension(path, Path_FindExtension(path)));
    CHECK(wcscmp(Path_Get(path), L"C:\\folder\\name.longextension") == 0);
    HPATHL const lazyMutation = Path_Allocate(NULL);
    CHECK(lazyMutation != NULL);
    CHECK(Path_Append(lazyMutation, NULL));
    CHECK(Path_RenameExtension(lazyMutation, L"txt"));
    CHECK(wcscmp(Path_Get(lazyMutation), L".txt") == 0);
    Path_Release(lazyMutation);
    for (int kind = 0; kind < 2; ++kind) {
        LPCWSTR const source = L"C:\\long-fixture-directory\\long-fixture-name.oldextension";
        CHECK(Path_Reset(path, source) > 0);
        TestFailLength();
        bool const lengthComplete = kind == 0
            ? Path_Append(path, L"long-appended-fixture-name")
            : Path_RenameExtension(path, L"long-replacement-extension");
        CHECK(TestLengthFailed() && !lengthComplete);
        CHECK(wcscmp(Path_Get(path), source) == 0);
        for (int heapFault = 0; heapFault < 2; ++heapFault) {
            bool reachedEnd = false;
            for (int failure = 1; failure <= 32; ++failure) {
                CHECK(Path_Reset(path, source) > 0);
                if (heapFault) { TestFailHeap(failure); }
                else { TestFailNew(failure); }
                bool const complete = kind == 0
                    ? Path_Append(path, L"long-appended-fixture-name")
                    : Path_RenameExtension(path, L"long-replacement-extension");
                bool const consumed = heapFault ? TestHeapFailed() : TestNewFailed();
                if (heapFault) { TestFailHeap(0); }
                else { TestFailNew(0); }
                if (!consumed) {
                    CHECK(complete);
                    reachedEnd = true;
                    break;
                }
                CHECK(!complete);
                CHECK(wcscmp(Path_Get(path), source) == 0);
            }
            CHECK(reachedEnd);
        }
    }

    CHECK(Path_Reset(path, L"..\\child\\..\\name") > 0);
    CHECK(Path_IsRelative(path));
    CHECK(Path_Canonicalize(path));
    CHECK(wcscmp(Path_Get(path), L"..\\name") == 0);
    CHECK(Path_Reset(path, L" \t\"C:/folder/../name\" \r\n") > 0);
    CHECK(Path_Canonicalize(path));
    CHECK(wcscmp(Path_Get(path), L"C:\\name") == 0);
    CHECK(Path_Reset(path, L" \"C:\\folder\\\u3000\U0001f600\" ") > 0);
    CHECK(Path_Canonicalize(path));
    CHECK(wcscmp(Path_Get(path), L"C:\\folder\\\u3000\U0001f600") == 0);
    HPATHL const lazyCanonical = Path_Allocate(NULL);
    CHECK(lazyCanonical != NULL);
    if (lazyCanonical) {
        int const before = TestDiagnosticCount();
        TestFailHeap(1);
        CHECK(!Path_Canonicalize(lazyCanonical) && TestHeapFailed());
        CHECK(!Path_Get(lazyCanonical) && TestDiagnosticCount() == before + 1);
        CHECK(Path_Canonicalize(lazyCanonical));
        Path_Release(lazyCanonical);
    }
    CHECK(Path_Reset(path, L"\\\\server\\share\\folder") > 0);
    CHECK(Path_IsUNC(path) && Path_IsValidUNC(path));
    CHECK(!Path_IsRelative(path));
    CHECK(Path_Reset(path, L"C:\\") > 0 && Path_IsRoot(path));
    CHECK(Path_Reset(path, L"folder/no-space") > 0);
    CHECK(Path_FixBackslashes(path));
    CHECK(wcscmp(Path_Get(path), L"folder\\no-space") == 0);
    CHECK(!Path_QuoteSpaces(path, false));

    struct NameCase { LPCWSTR input; LPCWSTR file; LPCWSTR ext; } const nameCases[] = {
        { L"", L"", L"" },
        { L"C:", L"", L"" },
        { L"C:relative.txt", L"", L"" },
        { L"C:\\", L"", L"" },
        { L"C:\\a.b\\file.txt", L"file.txt", L".txt" },
        { L"C:/folder/name.ext", L"", L"" },
        { L"folder/child\\file.ext", L"file.ext", L".ext" },
        { L"folder\\", L"", L"" },
        { L".hidden", L".hidden", L".hidden" },
        { L"\\\\server\\share", L"", L"" },
        { L"\\\\server\\share\\", L"", L"" },
        { L"\\\\server/share\\file.txt", L"", L"" },
        { L"\\\\server\\share\\file.txt", L"file.txt", L".txt" },
        { L"\\\\?\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\.\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\?\\C:\\folder\\item.txt", L"item.txt", L".txt" }
    };
    for (size_t i = 0; i < ARRAYSIZE(nameCases); ++i) {
        CHECK(Path_Reset(path, nameCases[i].input) > 0);
        LPCWSTR const file = Path_FindFileName(path);
        LPCWSTR const ext = Path_FindExtension(path);
        CHECK(file && wcscmp(file, nameCases[i].file) == 0);
        CHECK(ext && wcscmp(ext, nameCases[i].ext) == 0);
        CHECK(file == Path_Get(path) + Path_GetLength(path) - wcslen(nameCases[i].file));
        CHECK(ext == Path_Get(path) + Path_GetLength(path) - wcslen(nameCases[i].ext));
        CHECK(wcscmp(Path_Get(path), nameCases[i].input) == 0);
    }

    struct RootCase { LPCWSTR input; bool validUNC; bool stripped; LPCWSTR result; } const rootCases[] = {
        { L"relative\\file", false, false, L"relative\\file" },
        { L"C:relative.txt", false, true, L"C:relative.txt" },
        { L"C:\\folder\\file", false, true, L"C:\\" },
        { L"\\\\server\\share", false, true, L"\\\\server\\share" },
        { L"\\\\server\\share\\folder", true, true, L"\\\\server\\share\\" },
        { L"\\\\?\\UNC\\server\\share\\folder", true, true, L"\\\\?\\UNC\\server\\share\\" },
        { L"\\\\.\\UNC\\server\\share\\folder", true, true, L"\\\\.\\UNC\\server\\share\\" }
    };
    for (size_t i = 0; i < ARRAYSIZE(rootCases); ++i) {
        CHECK(Path_Reset(path, rootCases[i].input) > 0);
        CHECK(Path_IsValidUNC(path) == rootCases[i].validUNC);
        CHECK(Path_StripToRoot(path) == rootCases[i].stripped);
        CHECK(wcscmp(Path_Get(path), rootCases[i].result) == 0);
    }

    struct LongRootCase { LPCWSTR prefix; size_t skip; } const longRootCases[] = {
        { L"C:\\", 0 }, { L"relative\\", 0 }, { L"\\\\?\\C:\\", 4 },
        { L"\\\\?\\UNC\\server\\share\\", 7 }
    };
    for (size_t j = 0; j < ARRAYSIZE(longRootCases); ++j) {
        WCHAR longRootPath[280];
        WCHAR truncatedPath[261];
        for (size_t length = 259; length <= 261; ++length) {
            size_t const prefixLength = wcslen(longRootCases[j].prefix);
            wmemcpy(longRootPath, longRootCases[j].prefix, prefixLength);
            for (size_t i = prefixLength; i < length; ++i) { longRootPath[i] = L'a'; }
            longRootPath[length] = L'\0';
            size_t const truncatedLength = length < 260 ? length : 260;
            wmemcpy(truncatedPath, longRootPath, truncatedLength);
            truncatedPath[truncatedLength] = L'\0';
            CHECK(Path_Reset(path, longRootPath) > 0);
            TestObservePath(Path_Get(path), longRootPath);
            CHECK(Path_IsRoot(path) == (PathIsRootW(truncatedPath) != FALSE));
            CHECK(Path_IsRelative(path) == (PathIsRelativeW(truncatedPath + longRootCases[j].skip) != FALSE));
            CHECK(TestObservedPathCalls() == 2 && TestObservedPathChanges() == 0);
            TestObservePath(NULL, NULL);
            CHECK(wcscmp(Path_Get(path), longRootPath) == 0);
        }
    }
    HPATHL const lazyName = Path_Allocate(NULL);
    CHECK(lazyName && !Path_Get(lazyName));
    CHECK(Path_IsRelative(lazyName));
    CHECK(Path_FindFileName(lazyName) == NULL);
    LPCWSTR const lazyExtension = Path_FindExtension(lazyName);
    CHECK(lazyExtension && lazyExtension == Path_Get(lazyName));
    Path_Release(lazyName);
    HPATHL const failedName = Path_Allocate(NULL);
    CHECK(failedName && !Path_Get(failedName));
    TestFailHeap(1);
    CHECK(Path_FindExtension(failedName) == NULL);
    CHECK(TestHeapFailed() && !Path_Get(failedName));
    TestFailHeap(0);
    LPCWSTR const retriedExtension = Path_FindExtension(failedName);
    CHECK(retriedExtension && retriedExtension == Path_Get(failedName));
    Path_Release(failedName);
    CHECK(Path_FindFileName(NULL) == NULL && Path_FindExtension(NULL) == NULL);
#if HAS_EXTENSION_TEXT
    CHECK(TestRawExtension(NULL) == NULL);
    LPCWSTR const rawExtensionCases[] = {
        L"", L"name", L"name.txt", L"archive.tar.gz", L".hidden", L"C:\\dir.name\\file",
        L"C:\\dir\\file.txt", L"C:/dir/file.md", L"\\\\server\\share.ext", L"\\\\?\\C:\\dir\\file.log",
    };
    for (size_t i = 0; i < ARRAYSIZE(rawExtensionCases); ++i) {
        CHECK(Path_Reset(other, rawExtensionCases[i]) > 0);
        LPCWSTR const rawExtension = TestRawExtension(rawExtensionCases[i]);
        CHECK(rawExtension && wcscmp(rawExtension, Path_FindExtension(other)) == 0);
        CHECK(rawExtension && rawExtension - rawExtensionCases[i] == Path_FindExtension(other) - Path_Get(other));
    }
#endif

    TestSetShellMode(1);
    CHECK(Path_Reset(path, L"C:\\shortcut.lnk") > 0);
    CHECK(Path_Reset(other, L"unchanged") > 0);
    CHECK(Path_GetLnkPath(path, other));
    CHECK(wcscmp(Path_Get(other), L"C:\\target\\file.txt") == 0);
    CHECK(TestShellPathCapacity() == PATHLONG_MAX_CCH);
    CHECK(wcscmp(Path_Get(path), L"C:\\shortcut.lnk") == 0);
    CHECK(Path_GetLnkPath(path, path));
    CHECK(wcscmp(Path_Get(path), L"C:\\target\\file.txt") == 0);
    CHECK(TestShellLoads() == 2 && TestShellLinkReleases() == 2 && TestShellPersistReleases() == 2);
    WCHAR longShellTarget[301];
    longShellTarget[0] = L'C'; longShellTarget[1] = L':'; longShellTarget[2] = L'\\';
    for (size_t i = 3; i < ARRAYSIZE(longShellTarget) - 1; ++i) { longShellTarget[i] = L'x'; }
    longShellTarget[150] = 0x03a9;
    longShellTarget[ARRAYSIZE(longShellTarget) - 1] = L'\0';
    TestShellSetResult(longShellTarget);
    CHECK(Path_GetLnkPath(path, other));
    CHECK(wcsstr(Path_Get(other), longShellTarget) != NULL);
    TestSetShellMode(2);
    CHECK(Path_Reset(path, L"C:\\shortcut.lnk") > 0);
    CHECK(Path_Reset(other, L"unchanged") > 0);
    CHECK(!Path_GetLnkPath(path, other));
    CHECK(wcscmp(Path_Get(other), L"unchanged") == 0);
    TestSetShellMode(3);
    CHECK(!Path_GetLnkPath(path, other));
    CHECK(wcscmp(Path_Get(other), L"unchanged") == 0);
    TestSetShellMode(4);
    CHECK(Path_GetLnkPath(path, NULL));
    CHECK(!Path_GetLnkPath(path, other) && wcscmp(Path_Get(other), L"unchanged") == 0);
    TestSetShellMode(7);
    CHECK(!Path_GetLnkPath(path, other) && wcscmp(Path_Get(other), L"unchanged") == 0);
    TestSetShellMode(1);
    TestFailNew(1);
    CHECK(!Path_GetLnkPath(path, path) && TestNewFailed());
    CHECK(wcscmp(Path_Get(path), L"C:\\shortcut.lnk") == 0);
    CHECK(TestShellLinkReleases() == 1 && TestShellPersistReleases() == 1);
    TestFailLength();
    CHECK(!Path_GetLnkPath(path, other) && TestLengthFailed());
    CHECK(wcscmp(Path_Get(other), L"unchanged") == 0);
    for (int failure = 1; failure <= 2; ++failure) {
        TestFailHeap(failure);
        CHECK(!Path_GetLnkPath(path, other) && TestHeapFailed());
        CHECK(wcscmp(Path_Get(other), L"unchanged") == 0);
        TestFailHeap(0);
    }
    HPATHL const lazyLink = Path_Allocate(NULL);
    CHECK(lazyLink && !Path_Get(lazyLink));
    TestFailHeap(1);
    CHECK(!Path_IsLnkFile(lazyLink) && TestHeapFailed());
    CHECK(!Path_Get(lazyLink));
    TestFailHeap(0);
    Path_Release(lazyLink);
    TestSetShellMode(8);
    CHECK(Path_IsLnkFile(path));
    CHECK(Path_IsLnkToDirectory(path, other));
    CHECK(wcscmp(Path_Get(other), L"C:\\target\\file.txt") == 0);
    CHECK(TestShellLoads() == 3);
    CHECK(Path_IsLnkToDirectory(path, path));
    CHECK(wcscmp(Path_Get(path), L"C:\\target\\file.txt") == 0);
    TestSetShellMode(1);
    CHECK(Path_Reset(path, L"C:\\target\\file.txt") > 0);
    CHECK(Path_Reset(other, L"C:\\favorites") > 0);
    CHECK(Path_CreateFavLnk(L"sample", path, other));
    CHECK(TestShellSaves() == 1);
    CHECK(wcscmp(TestShellSavePath(), L"C:\\favorites\\sample.lnk") == 0);
    CHECK(wcscmp(TestShellTarget(), L"C:\\target\\file.txt") == 0);
    CHECK(Path_CreateFavLnk(L"", path, other) && TestShellSaves() == 1);
    TestSetShellMode(9);
    CHECK(!Path_CreateFavLnk(L"sample", path, other) && TestShellSaves() == 0);
    TestSetShellMode(5);
    CHECK(!Path_CreateFavLnk(L"sample", path, other) && TestShellSaves() == 0);
    TestSetShellMode(6);
    CHECK(!Path_CreateFavLnk(L"sample", path, other) && TestShellSaves() == 1);
    for (int kind = 0; kind < 2; ++kind) {
        bool reachedEnd = false;
        for (int failure = 1; failure <= 32; ++failure) {
            TestSetShellMode(1);
            if (kind) { TestFailHeap(failure); }
            else { TestFailNew(failure); }
            bool const complete = Path_CreateFavLnk(L"long-favorite-name", path, other);
            bool const consumed = kind ? TestHeapFailed() : TestNewFailed();
            if (kind) { TestFailHeap(0); }
            else { TestFailNew(0); }
            if (!consumed) {
                CHECK(complete && TestShellSaves() == 1);
                reachedEnd = true;
                break;
            }
            CHECK(!complete && TestShellSaves() == 0);
        }
        CHECK(reachedEnd);
    }
    TestSetShellMode(0);

    struct DisplayCase {
        LPCWSTR source;
        LPCWSTR replacement;
        DWORD capacity;
        bool stripPath;
        LPCWSTR result;
    } const displayCases[] = {
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, 25, true, L"abcdefghijklmnopqrst.txt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, 16, true, L"abc ... txt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, 13, true, L"a ... xt" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, 12, true, L"abcdefghijk" },
        { L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, 16, false, L"C:\\ ... txt" },
        { L"C:\\folder\\", NULL, 16, true, L"" },
        { L"", L"fallback", 16, true, L"fallback" },
        { L"", NULL, 16, true, L"unchanged" },
        { L"C:\\file", NULL, 0, true, L"unchanged" }
    };
    for (size_t i = 0; i < ARRAYSIZE(displayCases); ++i) {
        WCHAR display[64] = L"unchanged";
        CHECK(Path_Reset(path, displayCases[i].source) > 0);
        Path_GetDisplayName(display, displayCases[i].capacity, path, displayCases[i].replacement, displayCases[i].stripPath);
        CHECK(wcscmp(display, displayCases[i].result) == 0);
    }
    WCHAR const surrogateName[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', 0xD83D, 0xDE00, L'x', L'\0' };
    WCHAR truncated[12] = { 0 };
    CHECK(Path_Reset(path, surrogateName) > 0);
    Path_GetDisplayName(truncated, ARRAYSIZE(truncated), path, NULL, false);
    CHECK(truncated[10] == 0xD83D && truncated[11] == L'\0');
    CHECK(Path_Reset(path, L"C:\\folder\\abcdefghijklmnopqrst.txt") > 0);
    LPWSTR const displayAlias = Path_WriteAccessBuf(path, 0);
    Path_GetDisplayName(displayAlias, 16, path, NULL, true);
    CHECK(wcscmp(displayAlias, L"abc ... txt") == 0);
    for (int failure = 0; failure < 2; ++failure) {
        WCHAR display[64] = L"unchanged";
        CHECK(Path_Reset(path, L"C:\\folder\\abcdefghijklmnopqrst.txt") > 0);
        int const before = TestDiagnosticCount();
        if (failure == 0) TestFailNew(1);
        else TestFailLength();
        Path_GetDisplayName(display, ARRAYSIZE(display), path, NULL, true);
        CHECK((failure ? TestLengthFailed() : TestNewFailed()) && TestDiagnosticCount() == before + 1);
        CHECK(wcscmp(display, L"unchanged") == 0);
    }
    CHECK(Path_Reset(path, L"C:\\folder\\abcdefghijklmnopqrst.txt") > 0);
    LPWSTR const failedDisplayAlias = Path_WriteAccessBuf(path, 0);
    int const displayBefore = TestDiagnosticCount();
    TestFailNew(1);
    Path_GetDisplayName(failedDisplayAlias, 16, path, NULL, true);
    CHECK(TestNewFailed() && TestDiagnosticCount() == displayBefore + 1);
    CHECK(wcscmp(failedDisplayAlias, L"C:\\folder\\abcdefghijklmnopqrst.txt") == 0);

    WCHAR temp[MAX_PATH];
    WCHAR base[MAX_PATH];
    WCHAR expected[MAX_PATH];
    DWORD tempLength = GetTempPathW(ARRAYSIZE(temp), temp);
    CHECK(tempLength > 0 && tempLength < ARRAYSIZE(temp));
    if (!tempLength || tempLength >= ARRAYSIZE(temp)) return 1;
    CHECK(SUCCEEDED(StringCchPrintfW(base, ARRAYSIZE(base), L"%snp3-pathlib-%lu-%llu", temp,
        GetCurrentProcessId(), GetTickCount64())));
    CHECK(SUCCEEDED(StringCchPrintfW(expected, ARRAYSIZE(expected), L"%s\\two.txt", base)));
    CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
    CHECK(Path_Reset(other, base) > 0);
    CHECK(Path_CanonicalizeEx(path, other));
    CHECK(wcscmp(Path_Get(path), expected) == 0);
    CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
    CHECK(TestCanonicalizeText(path, base));
    CHECK(wcscmp(Path_Get(path), expected) == 0);
    CHECK(Path_Reset(path, L"relative\\item.txt") > 0);
    CHECK(Path_Reset(other, Path_Get(path)) > 0);
    CHECK(TestCanonicalizeText(path, Path_Get(path)) == Path_CanonicalizeEx(other, other));
    CHECK(wcscmp(Path_Get(path), Path_Get(other)) == 0);
    CHECK(Path_Reset(other, base) > 0);
    bool canonicalizeReachedEnd = false;
    for (int failure = 1; failure <= 32; ++failure) {
        CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
        TestFailHeap(failure);
        bool const complete = TestCanonicalizeText(path, base);
        bool const failed = TestHeapFailed();
        TestFailHeap(0);
        if (!failed) {
            CHECK(complete && wcscmp(Path_Get(path), expected) == 0);
            canonicalizeReachedEnd = true;
            break;
        }
        CHECK(!complete && wcscmp(Path_Get(path), L"one\\..\\two.txt") == 0);
    }
    CHECK(canonicalizeReachedEnd);
    CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
    CHECK(Path_NormalizeEx(path, other, false, false) > 0);
    CHECK(wcscmp(Path_Get(path), expected) == 0);
    CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
    CHECK(TestNormalizeText(path, base, false, false) > 0);
    CHECK(wcscmp(Path_Get(path), expected) == 0);
    CHECK(Path_Reset(path, L"one\\..\\two.txt") > 0);
    CHECK(Path_Reset(empty, expected) > 0);
    CHECK(TestCompareText(path, empty, base, true) == Path_StrgComparePath(path, empty, other, true));
#if HAS_DROP_PATH_TEXT
    CHECK(TestComparePathTexts(Path_Get(path), Path_Get(empty), base, true) == Path_StrgComparePath(path, empty, other, true));
    CHECK(TestComparePathTexts(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", NULL, false) == 0);
    CHECK(TestComparePathTexts(L"C:\\Work\\File.txt", L"", NULL, false) > 0);
#endif
#if HAS_EXTENSION_TEXT
    CHECK(TestCompareRawText(path, Path_Get(empty), base, true) == Path_StrgComparePath(path, empty, other, true));
    CHECK(Path_Reset(empty, L"") > 0);
    LPCWSTR const exactCases[] = { L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", L"C:\\Work\\Other.txt", L"" };
    for (size_t i = 0; i < ARRAYSIZE(exactCases); ++i) {
        CHECK(Path_Reset(other, exactCases[i]) > 0);
        CHECK(Path_Reset(path, L"C:\\Work\\File.txt") > 0);
        CHECK(TestCompareRawText(path, exactCases[i], NULL, false) == Path_StrgComparePath(path, other, NULL, false));
        CHECK(TestCompareRawText(empty, exactCases[i], NULL, false) == Path_StrgComparePath(empty, other, NULL, false));
        CHECK(TestCompareRawText(path, NULL, NULL, false) > 0);
    }
    // An exact match must not allocate, so it survives allocation failure.
    TestFailHeap(1);
    CHECK(TestCompareRawText(path, L"c:\\work\\file.TXT", NULL, false) == 0);
    CHECK(!TestHeapFailed());
    TestFailHeap(0);
#endif
    CHECK(Path_Reset(empty, L"") > 0);
    CHECK(Path_Reset(path, L"%TEMP%\\subdir\\..\\item.txt") > 0);
    CHECK(Path_Reset(other, Path_Get(path)) > 0);
    CHECK(Path_NormalizeEx(path, path, false, false) > 0);
    CHECK(TestNormalizeText(other, Path_Get(other), false, false) > 0);
    CHECK(wcscmp(Path_Get(path), Path_Get(other)) == 0);
    struct TextBaseCase { LPCWSTR input; LPCWSTR base; } const textBaseCases[] = {
        { L"relative\\..\\item.txt", L"C:\\module" },
        { L"relative\\item.txt", L"D:\\working" },
        { L"C:\\absolute\\..\\item.txt", L"D:\\working" },
        { L"relative\\item.txt", L"" },
        { L"relative\\item.txt", NULL },
        { L"", L"C:\\module" }
    };
    for (size_t i = 0; i < ARRAYSIZE(textBaseCases); ++i) {
        HPATHL const baseHandle = textBaseCases[i].base ? Path_Allocate(textBaseCases[i].base) : NULL;
        CHECK(!textBaseCases[i].base || baseHandle);
        CHECK(Path_Reset(path, textBaseCases[i].input) > 0);
        CHECK(Path_Reset(other, textBaseCases[i].input) > 0);
        bool const handleResult = Path_CanonicalizeEx(path, baseHandle);
        bool const textResult = TestCanonicalizeText(other, textBaseCases[i].base);
        CHECK(handleResult == textResult && wcscmp(Path_Get(path), Path_Get(other)) == 0);
        CHECK(Path_Reset(path, textBaseCases[i].input) > 0);
        CHECK(Path_Reset(other, textBaseCases[i].input) > 0);
        size_t const handleLength = Path_NormalizeEx(path, baseHandle, false, false);
        size_t const textLength = TestNormalizeText(other, textBaseCases[i].base, false, false);
        CHECK(handleLength == textLength && wcscmp(Path_Get(path), Path_Get(other)) == 0);
        Path_Release(baseHandle);
    }

    struct RelativeCase {
        LPCWSTR from;
        DWORD fromAttributes;
        LPCWSTR to;
        DWORD toAttributes;
        bool sameRoot;
        LPCWSTR result;
    } const relativeCases[] = {
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\dir\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"file.txt" },
        { L"C:\\base\\source.txt", FILE_ATTRIBUTE_NORMAL, L"C:\\base\\target.txt", FILE_ATTRIBUTE_NORMAL, true, L"target.txt" },
        { L"C:\\base\\one\\file.txt", FILE_ATTRIBUTE_NORMAL, L"C:\\base\\two\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"..\\two\\file.txt" },
        { L"C:\\base\\alpha", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\beta", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\beta\\" },
        { L"C:\\base\\alpha\\\\", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\beta\\", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\beta\\" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, true, L"" },
        { L"C:\\", FILE_ATTRIBUTE_DIRECTORY, L"C:\\base\\file.txt", FILE_ATTRIBUTE_NORMAL, true, L"base\\file.txt" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"D:\\other\\dir\\", FILE_ATTRIBUTE_DIRECTORY, false, L"D:\\other\\dir\\" },
        { L"\\\\server\\share\\one\\", FILE_ATTRIBUTE_DIRECTORY, L"\\\\server\\share\\two\\", FILE_ATTRIBUTE_DIRECTORY, true, L"..\\two\\" },
        { L"C:\\base\\dir", FILE_ATTRIBUTE_DIRECTORY, L"D:\\other\\file.txt", FILE_ATTRIBUTE_NORMAL, false, L"D:\\other\\file.txt" },
        { L"\\\\server\\share\\one\\file", FILE_ATTRIBUTE_NORMAL, L"\\\\server\\share\\two\\file", FILE_ATTRIBUTE_NORMAL, true, L"..\\two\\file" },
        { L"relative\\one", FILE_ATTRIBUTE_NORMAL, L"relative\\two", FILE_ATTRIBUTE_NORMAL, false, L"relative\\two" }
    };
    HPATHL const relative = Path_Allocate(L"previous");
    CHECK(relative != NULL);
    if (relative) {
        for (size_t i = 0; i < ARRAYSIZE(relativeCases); ++i) {
            CHECK(Path_Reset(path, relativeCases[i].from) > 0);
            CHECK(Path_Reset(other, relativeCases[i].to) > 0);
            CHECK(Path_RelativePathTo(relative, path, relativeCases[i].fromAttributes,
                other, relativeCases[i].toAttributes) == relativeCases[i].sameRoot);
            CHECK(StrgGet((HSTRINGW)relative) && wcscmp(Path_Get(relative), relativeCases[i].result) == 0);
        }
        CHECK(Path_Reset(path, L"C:\\base\\dir") > 0);
        CHECK(Path_Reset(other, L"C:\\base\\dir\\file.txt") > 0);
        CHECK(Path_RelativePathTo(path, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(wcscmp(Path_Get(path), L"file.txt") == 0);
        CHECK(Path_Reset(path, L"C:\\base\\dir") > 0);
        CHECK(Path_RelativePathTo(other, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(wcscmp(Path_Get(other), L"file.txt") == 0);
        CHECK(Path_Reset(path, L"C:\\base\\dir") > 0);
        CHECK(Path_Reset(other, L"D:\\other\\file.txt") > 0);
        CHECK(!Path_RelativePathTo(path, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(wcscmp(Path_Get(path), L"D:\\other\\file.txt") == 0);
        CHECK(Path_Reset(path, L"C:\\base\\dir") > 0);
        CHECK(!Path_RelativePathTo(other, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(wcscmp(Path_Get(other), L"D:\\other\\file.txt") == 0);
        CHECK(Path_RelativePathTo(path, path, FILE_ATTRIBUTE_DIRECTORY, path, FILE_ATTRIBUTE_DIRECTORY));
        CHECK(wcscmp(Path_Get(path), L"") == 0);

        CHECK(Path_Reset(relative, L"previous") > 0);
        CHECK(!Path_RelativePathTo(relative, empty, FILE_ATTRIBUTE_NORMAL, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_NORMAL, NULL, FILE_ATTRIBUTE_NORMAL));
        CHECK(Path_Reset(path, L"\"\"") > 0);
        CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_NORMAL, other, FILE_ATTRIBUTE_NORMAL));
        CHECK(!Path_RelativePathTo(relative, other, FILE_ATTRIBUTE_NORMAL, path, FILE_ATTRIBUTE_NORMAL));
        CHECK(wcscmp(Path_Get(relative), L"previous") == 0);

        CHECK(Path_Reset(path, L"C:\\source\\file.txt") > 0);
        CHECK(Path_Reset(other, L"C:\\target\\a-long-destination-name.txt") > 0);
        for (int failure = 1; failure <= 6; ++failure) {
            CHECK(Path_Reset(relative, L"previous") > 0);
            int const before = TestDiagnosticCount();
            TestFailHeap(failure);
            CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_NORMAL, other, FILE_ATTRIBUTE_NORMAL));
            CHECK(TestHeapFailed() && TestDiagnosticCount() == before + 1);
            CHECK(wcscmp(Path_Get(relative), L"previous") == 0);
        }
        for (int failure = 0; failure < 2; ++failure) {
            CHECK(Path_Reset(relative, L"previous") > 0);
            int const before = TestDiagnosticCount();
            if (failure == 0) TestFailNew(1);
            else TestFailLength();
            CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_NORMAL, other, FILE_ATTRIBUTE_NORMAL));
            CHECK((failure ? TestLengthFailed() : TestNewFailed()) && TestDiagnosticCount() == before + 1);
            CHECK(wcscmp(Path_Get(relative), L"previous") == 0);
        }
        for (int failure = 1; failure <= 2; ++failure) {
            CHECK(Path_Reset(relative, L"previous") > 0);
            int const before = TestDiagnosticCount();
            TestFailNew(failure);
            CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_DIRECTORY));
            CHECK(TestNewFailed() && TestDiagnosticCount() == before + 1);
            CHECK(wcscmp(Path_Get(relative), L"previous") == 0);
        }
        CHECK(Path_Reset(other, L"D:\\target\\a-long-destination-name.txt") > 0);
        CHECK(Path_Reset(relative, L"previous") > 0);
        int const before = TestDiagnosticCount();
        TestFailRealloc();
        CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_NORMAL, other, FILE_ATTRIBUTE_DIRECTORY));
        CHECK(TestReallocFailed() && TestDiagnosticCount() == before + 1);
        CHECK(wcscmp(Path_Get(relative), L"previous") == 0);

        CHECK(Path_Reset(path, L"C:\\1234") > 0);
        CHECK(Path_Reset(other, L"D:\\5678") > 0);
        for (int failure = 1; failure <= 2; ++failure) {
            CHECK(Path_Reset(relative, L"previous") > 0);
            int const beforeGrowth = TestDiagnosticCount();
            TestFailNew(failure);
            CHECK(!Path_RelativePathTo(relative, path, FILE_ATTRIBUTE_DIRECTORY, other, FILE_ATTRIBUTE_DIRECTORY));
            CHECK(TestNewFailed() && TestDiagnosticCount() == beforeGrowth + 1);
            CHECK(wcscmp(Path_Get(relative), L"previous") == 0);
        }
        Path_Release(relative);
    }
    CHECK(Path_Reset(other, base) > 0);

    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", L"C:\\fixture folder"));
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_UNKNOWN", NULL));
    HSTRINGW const expansion = StrgCreate(L"  \"%NP3_PATHLIB_EXPAND_TEST%\\child\"  ");
    CHECK(expansion != NULL);
    if (expansion) {
        ExpandEnvironmentStrgs(expansion, true);
        CHECK(wcscmp(StrgGet(expansion), L"C:\\fixture folder\\child") == 0);
        CHECK(StrgReset(expansion, L" \"\u3000value\U0001f600\" ") > 0);
        ExpandEnvironmentStrgs(expansion, true);
        CHECK(wcscmp(StrgGet(expansion), L"\u3000value\U0001f600") == 0);
        CHECK(StrgReset(expansion, L" \t\" '%NP3_PATHLIB_EXPAND_TEST%\\child' \" \r\n") > 0);
        ExpandEnvironmentStrgs(expansion, true);
        CHECK(wcscmp(StrgGet(expansion), L"C:\\fixture folder\\child") == 0);
        CHECK(StrgReset(expansion, L"\"%NP3_PATHLIB_EXPAND_TEST%\"") > 0);
        ExpandEnvironmentStrgs(expansion, false);
        CHECK(wcscmp(StrgGet(expansion), L"\"C:\\fixture folder\"") == 0);
        CHECK(StrgReset(expansion, L"%NP3_PATHLIB_EXPAND_UNKNOWN%\\file") > 0);
        ExpandEnvironmentStrgs(expansion, false);
        CHECK(wcscmp(StrgGet(expansion), L"%NP3_PATHLIB_EXPAND_UNKNOWN%\\file") == 0);
        CHECK(StrgReset(expansion, L"") > 0);
        ExpandEnvironmentStrgs(expansion, true);
        CHECK(StrgIsEmpty(expansion));

        TestSetExpandMode(3);
        CHECK(StrgReset(expansion, L"%NP3_PATHLIB_EXPAND_TEST%") > 0);
        ExpandEnvironmentStrgs(expansion, false);
        CHECK(TestExpandReads() == 2 && wcscmp(StrgGet(expansion), L"C:\\fixture folder") == 0);

        for (int failure = 0; failure < 7; ++failure) {
            int const mode = failure == 0 ? 1 : failure == 1 ? 2 : failure == 2 ? 4
                : failure >= 5 ? failure : 0;
            TestSetExpandMode(mode);
            CHECK(StrgReset(expansion, L"\"%NP3_PATHLIB_EXPAND_TEST%\"") > 0);
            int const before = TestDiagnosticCount();
            if (failure == 3) TestFailNew(1);
            if (failure == 4) TestFailLength();
            ExpandEnvironmentStrgs(expansion, true);
            CHECK(TestDiagnosticCount() == before + 1);
            CHECK(wcscmp(StrgGet(expansion), L"%NP3_PATHLIB_EXPAND_TEST%") == 0);
            CHECK(failure != 2 || TestExpandReads() == 3);
            CHECK(failure != 3 || TestNewFailed());
            CHECK(failure != 4 || TestLengthFailed());
            CHECK(failure < 5 || TestHeapFailed());
        }
        TestSetExpandMode(1);
        CHECK(StrgReset(expansion, L"\"%NP3_PATHLIB_EXPAND_TEST%\"") > 0);
        ExpandEnvironmentStrgs(expansion, false);
        CHECK(wcscmp(StrgGet(expansion), L"\"%NP3_PATHLIB_EXPAND_TEST%\"") == 0);
        TestSetExpandMode(0);
        StrgDestroy(expansion);
    }
    HSTRINGW const lazyExpansion = StrgCreate(NULL);
    CHECK(lazyExpansion != NULL);
    if (lazyExpansion) {
        int const before = TestDiagnosticCount();
        TestFailHeap(1);
        ExpandEnvironmentStrgs(lazyExpansion, true);
        CHECK(TestHeapFailed() && !StrgGet(lazyExpansion) && TestDiagnosticCount() == before + 1);
        ExpandEnvironmentStrgs(lazyExpansion, true);
        CHECK(StrgGet(lazyExpansion) && StrgIsEmpty(lazyExpansion));
        ExpandEnvironmentStrgs(lazyExpansion, false);
        CHECK(StrgGet(lazyExpansion) && StrgIsEmpty(lazyExpansion));
        StrgDestroy(lazyExpansion);
    }
    CHECK(Path_Reset(path, L"\"%NP3_PATHLIB_EXPAND_TEST%\\child\"") > 0);
    Path_ExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"C:\\fixture folder\\child") == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", NULL));

    HPATHL const shortPath = Path_Allocate(L"C:\\fixture\\name");
    CHECK(shortPath != NULL);
    if (shortPath) {
        TestSetLongPathMode(1);
        CHECK(Path_GetLongPathNameEx(shortPath) == wcslen(L"C:\\fixture folder\\long-file-name.txt"));
        CHECK(TestLongPathCalls() == 2 && wcscmp(Path_Get(shortPath), L"C:\\fixture folder\\long-file-name.txt") == 0);
        TestSetLongPathMode(8);
        CHECK(Path_GetLongPathNameEx(shortPath) == wcslen(L"\\\\server\\share\\very-long-name.txt"));
        CHECK(wcscmp(Path_Get(shortPath), L"\\\\server\\share\\very-long-name.txt") == 0);
        TestSetLongPathMode(9);
        CHECK(Path_GetLongPathNameEx(shortPath) == 2);
        CHECK(wcscmp(Path_Get(shortPath), L"a:") == 0);
        CHECK(Path_Reset(shortPath, L"C:\\fixture\\name") > 0);
        TestSetLongPathMode(2);
        int const beforeQuery = TestDiagnosticCount();
        CHECK(Path_GetLongPathNameEx(shortPath) == 0);
        CHECK(TestLongPathCalls() == 1 && wcscmp(Path_Get(shortPath), L"C:\\fixture\\name") == 0);
        CHECK(TestDiagnosticCount() == beforeQuery);
        int const longFailureModes[] = { 3, 4, 5, 6, 7, 1, 1 };
        for (int failure = 0; failure < 7; ++failure) {
            CHECK(Path_Reset(shortPath, L"C:\\fixture\\name") > 0);
            TestSetLongPathMode(longFailureModes[failure]);
            int const before = TestDiagnosticCount();
            if (failure == 5) TestFailNew(1);
            if (failure == 6) TestFailLength();
            CHECK(Path_GetLongPathNameEx(shortPath) == 0);
            CHECK(TestDiagnosticCount() == before + 1);
            CHECK(TestLongPathCalls() == (failure >= 5 ? 1 : 2));
            CHECK(failure != 5 || TestNewFailed());
            CHECK(failure != 6 || TestLengthFailed());
            CHECK((failure != 2 && failure != 3) || TestHeapFailed());
            CHECK(wcscmp(Path_Get(shortPath), L"C:\\fixture\\name") == 0);
        }
        WCHAR prefixInput[320] = L"C:\\";
        for (size_t i = 3; i < 300; ++i) prefixInput[i] = L'a';
        prefixInput[300] = L'\0';
        CHECK(Path_Reset(shortPath, prefixInput) > 0);
        TestSetLongPathMode(2);
        CHECK(Path_GetLongPathNameEx(shortPath) == 0);
        WCHAR postPrefix[340];
        CHECK(SUCCEEDED(StringCchCopyW(postPrefix, ARRAYSIZE(postPrefix), Path_Get(shortPath))));
        CHECK(wcscmp(postPrefix, prefixInput) == 0 ||
            (wcsncmp(postPrefix, L"\\\\?\\", 4) == 0 && wcscmp(postPrefix + 4, prefixInput) == 0));
        CHECK(Path_Reset(shortPath, prefixInput) > 0);
        TestSetLongPathMode(1);
        TestFailNew(1);
        CHECK(Path_GetLongPathNameEx(shortPath) == 0 && TestNewFailed());
        CHECK(wcscmp(Path_Get(shortPath), postPrefix) == 0);
        TestSetLongPathMode(0);
        TestSetShortPathMode(1);
        CHECK(Path_ToShortPathName(shortPath) == wcslen(L"C:\\FIXTUR~1\\LONGNAME.TXT"));
        CHECK(TestShortPathCalls() == 2 && wcscmp(Path_Get(shortPath), L"C:\\FIXTUR~1\\LONGNAME.TXT") == 0);
        int const shortFailureModes[] = { 2, 3, 4, 5, 6, 7, 1, 1 };
        for (int failure = 0; failure < 8; ++failure) {
            CHECK(Path_Reset(shortPath, L"C:\\fixture\\name") > 0);
            TestSetShortPathMode(shortFailureModes[failure]);
            int const beforeShort = TestDiagnosticCount();
            if (failure == 6) TestFailNew(1);
            if (failure == 7) TestFailLength();
            CHECK(Path_ToShortPathName(shortPath) == 0);
            CHECK(TestDiagnosticCount() == beforeShort + 1);
            CHECK(TestShortPathCalls() == (failure == 0 || failure >= 6 ? 1 : 2));
            CHECK(failure != 6 || TestNewFailed());
            CHECK(failure != 7 || TestLengthFailed());
            CHECK((failure != 3 && failure != 4) || TestHeapFailed());
            CHECK(wcscmp(Path_Get(shortPath), L"C:\\fixture\\name") == 0);
        }
        TestSetShortPathMode(0);
        Path_Release(shortPath);
    }

    for (int mode = 1; mode <= 3; mode += 2) {
        TestSetSearchMode(mode);
        CHECK(Path_Reset(path, L"needle.txt") > 0);
        CHECK(Path_NormalizeEx(path, other, false, true) > 0);
        CHECK(TestSearchCalls() == 1);
        CHECK(wcscmp(Path_Get(path), mode == 1 ? L"C:\\resolved\\needle.txt" : L"needle.txt") == 0);
    }
    for (int failure = 0; failure < 5; ++failure) {
        TestSetSearchMode(failure == 0 ? 2 : failure >= 3 ? failure + 1 : 1);
        CHECK(Path_Reset(path, L"needle.txt") > 0);
        int const before = TestDiagnosticCount();
        if (failure == 1) TestFailLargeNew();
        if (failure == 2) TestFailLargeLength();
        CHECK(Path_NormalizeEx(path, other, false, true) > 0);
        CHECK(TestDiagnosticCount() == before + 1);
        CHECK(TestSearchCalls() == (failure == 1 || failure == 2 ? 0 : 1));
        CHECK((failure != 1 || TestNewFailed()) && (failure != 2 || TestLengthFailed()));
        CHECK(failure < 3 || TestHeapFailed());
        CHECK(wcscmp(Path_Get(path), L"needle.txt") == 0);
    }
    TestSetSearchMode(0);

    WCHAR tempFile[MAX_PATH];
    UINT const created = GetTempFileNameW(temp, L"np3", 0, tempFile);
    CHECK(created != 0);
    if (created) {
        WCHAR shortExpected[MAX_PATH];
        DWORD const shortLength = GetShortPathNameW(tempFile, shortExpected, ARRAYSIZE(shortExpected));
        CHECK(shortLength > 0 && shortLength < ARRAYSIZE(shortExpected));
        CHECK(Path_Reset(path, tempFile) > 0);
        if (shortLength > 0 && shortLength < ARRAYSIZE(shortExpected)) {
            CHECK(Path_ToShortPathName(path) == shortLength);
            CHECK(wcscmp(Path_Get(path), shortExpected) == 0);
            WCHAR longExpected[MAX_PATH];
            DWORD const longLength = GetLongPathNameW(shortExpected, longExpected, ARRAYSIZE(longExpected));
            CHECK(longLength > 0 && longLength < ARRAYSIZE(longExpected));
            if (longLength > 0 && longLength < ARRAYSIZE(longExpected)) {
                LPWSTR const colon = wcschr(longExpected, L':');
                if (longLength > 2 && colon && colon > longExpected) CharUpperBuffW(colon - 1, 1);
                CHECK(Path_Reset(path, shortExpected) > 0);
                CHECK(Path_GetLongPathNameEx(path) == longLength);
                CHECK(wcscmp(Path_Get(path), longExpected) == 0);
            }
        }
        CHECK(Path_Reset(path, expected) > 0);
        CHECK(Path_ToShortPathName(path) == 0);
        CHECK(wcscmp(Path_Get(path), expected) == 0);
        int const reset = Path_Reset(path, tempFile);
        CHECK(reset > 0);
        if (reset > 0) {
            DWORD const dispositions[] = { OPEN_ALWAYS, CREATE_ALWAYS };
            for (size_t i = 0; i < ARRAYSIZE(dispositions); ++i) {
                HANDLE const file = Path_CreateFile(path, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                                    dispositions[i], FILE_ATTRIBUTE_NORMAL, NULL);
                DWORD const error = GetLastError();
                CHECK(file != INVALID_HANDLE_VALUE && error == ERROR_ALREADY_EXISTS);
                if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
            }
            TestSetResolveToUNCPaths(true);
            CHECK(Path_Reset(path, tempFile) > 0);
            CHECK(Path_NormalizeEx(path, other, false, false) > 0);
            WCHAR normalized[MAX_PATH];
            CHECK(SUCCEEDED(StringCchCopyW(normalized, ARRAYSIZE(normalized), Path_Get(path))));
            TestSetFinalMode(1);
            CHECK(Path_NormalizeEx(path, other, true, false) > 0);
            CHECK(TestFinalCalls() == 1 && wcscmp(Path_Get(path), L"C:\\resolved\\final.txt") == 0);
            for (int mode = 6; mode <= 7; ++mode) {
                CHECK(Path_Reset(path, tempFile) > 0);
                TestSetFinalMode(mode);
                CHECK(Path_NormalizeEx(path, other, true, false) > 0);
                CHECK(TestFinalCalls() == 1 && wcscmp(Path_Get(path), L"\\\\server\\share\\file.txt") == 0);
            }
            for (int failure = 0; failure < 6; ++failure) {
                CHECK(Path_Reset(path, tempFile) > 0);
                TestSetFinalMode(failure == 0 ? 2 : failure == 1 ? 3 : failure >= 4 ? failure : 1);
                int const before = TestDiagnosticCount();
                if (failure == 2) TestFailLargeNew();
                if (failure == 3) TestFailLargeLength();
                CHECK(Path_NormalizeEx(path, other, true, false) > 0);
                CHECK(TestDiagnosticCount() == before + 1);
                CHECK(TestFinalCalls() == (failure == 2 || failure == 3 ? 0 : 1));
                CHECK((failure != 2 || TestNewFailed()) && (failure != 3 || TestLengthFailed()));
                CHECK(failure < 4 || TestHeapFailed());
                CHECK(wcscmp(Path_Get(path), normalized) == 0);
            }
            CHECK(Path_Reset(path, tempFile) > 0);
            TestSetFinalMode(0);
            CHECK(Path_NormalizeEx(path, other, true, false) > 0);
            CHECK(TestFinalCalls() == 1 && GetFileAttributesW(Path_Get(path)) != INVALID_FILE_ATTRIBUTES);
            TestSetResolveToUNCPaths(false);
            TestSetFinalMode(0);
        }
#if HAS_DROP_PATH_TEXT
        CHECK(TestDeletePath(tempFile) && !TestDeletePath(tempFile));
#else
        CHECK(DeleteFileW(tempFile));
#endif
    }

    WCHAR longPath[320] = L"C:\\";
    for (size_t i = 3; i < 300; ++i) longPath[i] = L'a';
    longPath[300] = L'\0';
    CHECK(Path_Reset(path, longPath) > 0);
    CHECK(Path_Canonicalize(path));
    LPCWSTR result = Path_Get(path);
    CHECK(result && (wcscmp(result, longPath) == 0 ||
        (wcsncmp(result, L"\\\\?\\", 4) == 0 && wcscmp(result + 4, longPath) == 0)));

    CHECK(Path_GetKnownFolder(&FOLDERID_Profile, other));
    CHECK(!Path_IsEmpty(other));
    CHECK(TestKnownFolderCpp(path));
    CHECK(wcscmp(Path_Get(path), Path_Get(other)) == 0);

    CHECK(Path_Reset(path, L"C:\\fixture\\dir\\C:\\fixture") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"%ALLUSERSPROFILE%\\dir\\%ALLUSERSPROFILE%") == 0);
    CHECK(Path_Reset(path, L"D:\\fixture\\file") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"%APPDATA%\\file") == 0);
    CHECK(Path_Reset(path, L"c:\\fixture\\file") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"c:\\fixture\\file") == 0);
    CHECK(Path_Reset(path, L"C:\\fixture") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"C:\\fixture") == 0);
    CHECK(Path_Reset(path, L"C:\\fixtureX\\C:\\fixture") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"%ALLUSERSPROFILE%X\\%ALLUSERSPROFILE%") == 0);
    CHECK(Path_Reset(path, L"prefix\\C:\\fixture") > 0);
    Path_UnExpandEnvStrings(path);
    CHECK(wcscmp(Path_Get(path), L"prefix\\C:\\fixture") == 0);

    for (int mode = 1; mode <= 2; ++mode) {
        TestSetEnvMode(mode);
        CHECK(Path_Reset(path, L"C:\\fixture\\file") > 0);
        Path_UnExpandEnvStrings(path);
        CHECK(wcscmp(Path_Get(path), L"C:\\fixture\\file") == 0);
        CHECK(Path_Reset(path, L"D:\\fixture\\file") > 0);
        Path_UnExpandEnvStrings(path);
        CHECK(wcscmp(Path_Get(path), L"%APPDATA%\\file") == 0);
    }
    TestSetEnvMode(0);
    CHECK(Path_Reset(path, L"C:\\fixture\\file") > 0);
    int const previousDiagnostics = TestDiagnosticCount();
    TestFailNew(1);
    SetLastError(ERROR_ACCESS_DENIED);
    Path_UnExpandEnvStrings(path);
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 1);
    CHECK(GetLastError() == ERROR_ACCESS_DENIED);
    CHECK(wcscmp(Path_Get(path), L"C:\\fixture\\file") == 0);
    TestFailNew(2);
    Path_UnExpandEnvStrings(path);
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 2);
    CHECK(wcscmp(Path_Get(path), L"C:\\fixture\\file") == 0);
    TestFailNew(4);
    Path_UnExpandEnvStrings(path);
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 3);
    CHECK(wcscmp(Path_Get(path), L"%ALLUSERSPROFILE%\\file") == 0);

    HPATHL const replacement = Path_Allocate(L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture");
    CHECK(replacement != NULL);
    if (replacement) {
        TestFailLength();
        Path_UnExpandEnvStrings(replacement);
        CHECK(TestLengthFailed() && TestDiagnosticCount() == previousDiagnostics + 4);
        CHECK(wcscmp(Path_Get(replacement), L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture") == 0);
        for (int failure = 1; failure <= 2; ++failure) {
            TestFailHeap(failure);
            Path_UnExpandEnvStrings(replacement);
            CHECK(TestHeapFailed() && TestDiagnosticCount() == previousDiagnostics + 4 + failure);
            CHECK(wcscmp(Path_Get(replacement), L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture") == 0);
        }
        Path_UnExpandEnvStrings(replacement);
        CHECK(wcscmp(Path_Get(replacement), L"%ALLUSERSPROFILE%\\%ALLUSERSPROFILE%\\%ALLUSERSPROFILE%\\%ALLUSERSPROFILE%") == 0);
        Path_Release(replacement);
    }

    Path_Release(empty);
    Path_Release(other);
    Path_Release(path);
    if (failures) return 1;
    puts("PathLib C-caller tests passed.");
    return 0;
}
