#include <cstdio>
#include <cwchar>
#include <new>
#include <stdexcept>
#include <string>
#include <shlobj.h>
#include <shlwapi.h>
#include "PathLib.h"

void TestSetEnvMode(int mode);
void TestSetSearchMode(int mode);
void TestSetFinalMode(int mode);
int TestSearchCalls();
int TestFinalCalls();
void TestSetLongPathMode(int mode);
int TestLongPathCalls();
void TestSetExpandMode(int mode);
void TestSetPersistenceMode(int mode);
void TestSetCacheMode(int mode);
int TestModuleCalls();
int TestCurrentCalls();
void TestFailNew(int at);
void TestFailLargeNew();
bool TestNewFailed();
void TestFailLength();
void TestFailLargeLength();
bool TestLengthFailed();
int TestDiagnosticCount();
bool TestModulePathText();
bool TestAppDirectoryText();
bool TestCurrentDirectoryText();
bool TestRelativePathText();
bool TestAppendText();
bool TestIniPathText();
bool TestKnownFolderText();
bool TestIsPrefixFaults();
bool TestRelativePathToFaults();
bool TestLongPathPrefix();
void TestObservePath(LPCWSTR path, LPCWSTR expected);
int TestObservedPathCalls();
int TestObservedPathChanges();
void TestSetShellMode(int mode);
int TestShellSaves();
int TestShellLoads();
int TestShellLinkReleases();
int TestShellPersistReleases();
int TestShellPathCapacity();
void TestShellSetResult(LPCWSTR path);
LPCWSTR TestShellSavePath();
LPCWSTR TestShellTarget();
void TestSetAttributeMode(int mode);
LPCWSTR TestAttributePath();
void TestSetBasicAttributeMode(int mode);

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static bool QuoteText(LPCWSTR input, bool force, LPCWSTR quoted, LPCWSTR unquoted)
{
    std::wstring result;
    Path_AppendQuotedSpaces(result, input, force);
    return result == quoted && Path_UnQuoteSpacesView(result) == unquoted;
}

static size_t LongPathName(std::wstring& path, int failNew, bool failLength)
{
    if (failNew) { TestFailNew(failNew); }
    if (failLength) { TestFailLength(); }
    return Path_GetLongPathNameText(path) == ERROR_SUCCESS ? path.length() : 0;
}

static void UnExpandText(std::wstring& path, int failNew, bool failLength)
{
    if (failNew) { TestFailNew(failNew); }
    if (failLength) { TestFailLength(); }
    Path_UnExpandEnvStringsText(path);
}

int main()
{
    std::wstring path;
    std::wstring other;
    std::wstring empty;

    struct NameCase { LPCWSTR input; LPCWSTR file; LPCWSTR ext; } const nameCases[] = {
        { L"", L"", L"" },
        { L"name.txt", L"name.txt", L".txt" },
        { L"name", L"name", L"" },
        { L"archive.tar.gz", L"archive.tar.gz", L".gz" },
        { L"C:", L"", L"" },
        { L"C:relative.txt", L"relative.txt", L".txt" },
        { L"C:sub\\name.ext", L"name.ext", L".ext" },
        { L"\\\\?\\C:relative.txt", L"relative.txt", L".txt" },
        { L"C:\\", L"", L"" },
        { L"C:\\a.b\\file.txt", L"file.txt", L".txt" },
        { L"C:\\dir.name\\file", L"file", L"" },
        { L"C:\\dir\\", L"", L"" },
        { L"C:/folder/name.ext", L"name.ext", L".ext" },
        { L"C:/", L"", L"" },
        { L"folder/child\\file.ext", L"file.ext", L".ext" },
        { L"/relative/file.txt", L"file.txt", L".txt" },
        { L"folder\\", L"", L"" },
        { L".hidden", L".hidden", L".hidden" },
        { L"\\\\server\\share", L"", L"" },
        { L"\\\\server\\share\\", L"", L"" },
        { L"\\\\server\\share.ext", L"", L"" },
        { L"\\\\server\\\\file.txt", L"", L"" },
        { L"\\\\server/share\\file.txt", L"file.txt", L".txt" },
        { L"\\\\server/share/file.txt", L"file.txt", L".txt" },
        { L"\\\\server\\share\\file.txt", L"file.txt", L".txt" },
        { L"\\\\?\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\.\\UNC\\server\\share\\dir\\item.txt", L"item.txt", L".txt" },
        { L"\\\\?\\C:\\folder\\item.txt", L"item.txt", L".txt" },
        { L"\\\\.\\device\\file.txt", L"file.txt", L".txt" },
        { L"file.\U0001F600", L"file.\U0001F600", L".\U0001F600" }
    };
    CHECK(!Path_IsValidUNCPath(NULL) && Path_FindFileNamePath(NULL) == NULL && Path_FindExtensionPath(NULL) == NULL);
    for (const auto& c : nameCases) {
        size_t const length = wcslen(c.input);
        LPCWSTR const file = Path_FindFileNamePath(c.input);
        LPCWSTR const ext = Path_FindExtensionPath(c.input);
        CHECK(file && wcscmp(file, c.file) == 0);
        CHECK(ext && wcscmp(ext, c.ext) == 0);
        CHECK(file == c.input + length - wcslen(c.file));
        CHECK(ext == c.input + length - wcslen(c.ext));
    }

    TestSetBasicAttributeMode(1);
    CHECK(Path_GetFileAttributesPath(L"C:\\folder\\file.txt") == FILE_ATTRIBUTE_HIDDEN);
    CHECK(wcscmp(TestAttributePath(), L"C:\\folder\\file.txt") == 0);
    TestSetBasicAttributeMode(2);
    CHECK(Path_GetFileAttributesPath(L"C:\\folder\\file.txt") == INVALID_FILE_ATTRIBUTES);
    TestSetBasicAttributeMode(0);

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
        WIN32_FILE_ATTRIBUTE_DATA rawData = {};
        CHECK(Path_GetFileAttributesExPath(attributeInputs[input], GetFileExInfoStandard, &rawData));
        WCHAR expected[340];
        CHECK(SUCCEEDED(StringCchCopyW(expected, ARRAYSIZE(expected), TestAttributePath())));
        CHECK(rawData.nFileSizeLow == 17);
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
        CHECK(!Path_GetFileAttributesExPath(attributeInputs[input], GetFileExInfoStandard, &rawData));
        TestSetAttributeMode(1);
        // Only a long-path prefix allocates; its failure skips the call.
        WIN32_FILE_ATTRIBUTE_DATA faultData = {};
        int const before = TestDiagnosticCount();
        TestFailNew(1);
        bool const faulted = Path_GetFileAttributesExPath(attributeInputs[input], GetFileExInfoStandard, &faultData);
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        bool const prefixed = wcscmp(expected, attributeInputs[input]) != 0;
        CHECK(consumed == prefixed);
        CHECK(consumed ? !faulted && GetLastError() == ERROR_NOT_ENOUGH_MEMORY && faultData.nFileSizeLow == 0 &&
            TestDiagnosticCount() == before + 1 : faulted && faultData.nFileSizeLow == 17);
        TestFailNew(1);
        DWORD const queried = Path_QueryAttributesPath(attributeInputs[input], &faultData);
        TestFailNew(0);
        CHECK(prefixed ? queried == ERROR_OUTOFMEMORY : queried == ERROR_SUCCESS);
    }
    TestSetAttributeMode(0);

    WIN32_FILE_ATTRIBUTE_DATA queryData = {};
    WCHAR queryDirectory[MAX_PATH];
    DWORD const queryDirectoryLength = GetTempPathW(ARRAYSIZE(queryDirectory), queryDirectory);
    CHECK(queryDirectoryLength > 0 && queryDirectoryLength < ARRAYSIZE(queryDirectory));
    CHECK(Path_QueryAttributesPath(queryDirectory, &queryData) == ERROR_SUCCESS &&
        IsExistingDirectory(queryData.dwFileAttributes));
    std::wstring missing = std::wstring(queryDirectory) + L"np3-missing-7f3a\\file.txt";
    CHECK(Path_QueryAttributesPath(missing.c_str(), &queryData) == ERROR_SUCCESS &&
        queryData.dwFileAttributes == INVALID_FILE_ATTRIBUTES);
    missing.resize(missing.size() - wcslen(L"\\file.txt"));
    CHECK(Path_QueryAttributesPath(missing.c_str(), &queryData) == ERROR_SUCCESS &&
        queryData.dwFileAttributes == INVALID_FILE_ATTRIBUTES);
    CHECK(Path_QueryAttributesPath(L"C:\\invalid<name", &queryData) == ERROR_INVALID_NAME);

    Path_ReleaseCaches();
    std::wstring cached = L"retained";
    TestSetCacheMode(3);
    CHECK(!Path_GetAppDirectoryText(cached) && cached == L"retained" && TestModuleCalls() == 1);
    CHECK(!Path_GetAppDirectoryText(cached) && cached == L"retained" && TestModuleCalls() == 2);
    TestSetCacheMode(1);
    CHECK(Path_GetModuleFilePathText(cached) && cached == L"D:\\first\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached) && cached == L"D:\\first");
    CHECK(Path_GetCurrentDirectoryText(cached) && cached == L"D:\\first\\working");
    CHECK(TestModuleCalls() == 1 && TestCurrentCalls() == 1);
    TestSetCacheMode(2);
    CHECK(Path_GetModuleFilePathText(cached) && cached == L"D:\\first\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached) && cached == L"D:\\first");
    CHECK(Path_GetCurrentDirectoryText(cached) && cached == L"D:\\first\\working");
    CHECK(TestModuleCalls() == 0 && TestCurrentCalls() == 0);
    Path_ReleaseCaches();
    CHECK(Path_GetAppDirectoryText(cached) && cached == L"E:\\second");
    CHECK(Path_GetModuleFilePathText(cached) && cached == L"E:\\second\\Notepad3.exe");
    CHECK(Path_GetCurrentDirectoryText(cached) && cached == L"E:\\second\\working");
    CHECK(TestModuleCalls() == 1 && TestCurrentCalls() == 1);
    Path_ReleaseCaches();
    TestSetCacheMode(5);
    CHECK(Path_GetAppDirectoryText(cached) && cached == L"D:\\" && TestModuleCalls() == 1);
    Path_ReleaseCaches();
    TestSetCacheMode(6);
    CHECK(Path_GetAppDirectoryText(cached) && cached == L"\\\\server\\share" && TestModuleCalls() == 1);
    Path_ReleaseCaches();
    // a long module path is canonicalized but stays unprefixed
    TestSetCacheMode(7);
    std::wstring const longAppDirectory = L"D:\\" + std::wstring(250, L'b');
    CHECK(Path_GetModuleFilePathText(cached) && cached == longAppDirectory + L"\\Notepad3.exe");
    CHECK(Path_GetAppDirectoryText(cached) && cached == longAppDirectory);
    Path_ReleaseCaches();
    TestSetCacheMode(0);
    CHECK(TestModulePathText());
    CHECK(TestAppDirectoryText());
    CHECK(TestCurrentDirectoryText());
    CHECK(TestRelativePathText());
    CHECK(TestAppendText());
    CHECK(TestIniPathText());

    TestSetPersistenceMode(1);
    CHECK(TestKnownFolderText());
    path = L"docs\\item.txt";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\app\\docs\\item.txt");
    CHECK(Path_RelativeToAppText(path, true, false, false) == ERROR_SUCCESS);
    CHECK(path == L"docs\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\app\\docs\\item.txt");
    path = L"D:\\users\\documents\\item.txt";
    CHECK(Path_RelativeToAppText(path, true, false, true) == ERROR_SUCCESS);
    CHECK(path == L"%CSIDL:MYDOCUMENTS%\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\users\\documents\\item.txt");
    path = L"D:\\users\\documents-old\\item.txt";
    CHECK(Path_RelativeToAppText(path, true, false, true) == ERROR_SUCCESS);
    CHECK(path == L"..\\users\\documents-old\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\users\\documents-old\\item.txt");
    path = L"%CSIDL:DESKTOP%\\one\\%CSIDL:DESKTOP%";
    CHECK(Path_ExpandEnvStringsText(path));
    CHECK(path == L"D:\\users\\desktop\\one\\D:\\users\\desktop");
    path = L"D:\\prefix\\%CSIDL:DESKTOP%";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\prefix\\%CSIDL:DESKTOP%");
    TestSetPersistenceMode(2);
    path = L"%CSIDL:DESKTOP%\\item.txt";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == L"D:\\app\\item.txt");
    WCHAR persistenceCwd[MAX_PATH];
    DWORD const persistenceCwdLen = GetCurrentDirectoryW(ARRAYSIZE(persistenceCwd), persistenceCwd);
    CHECK(persistenceCwdLen > 0 && persistenceCwdLen < ARRAYSIZE(persistenceCwd));
    path = L"%CSIDL:MYDOCUMENTS%";
    CHECK(Path_AbsoluteFromAppText(path, false) == ERROR_SUCCESS);
    CHECK(path == persistenceCwd);
    TestSetPersistenceMode(3);
    path = L"%CSIDL:DESKTOP%\\item.txt";
    CHECK(!Path_ExpandEnvStringsText(path));
    CHECK(path == L"%CSIDL:DESKTOP%\\item.txt");
    CHECK(Path_AbsoluteFromAppText(path, true) == ERROR_OUTOFMEMORY);
    CHECK(path == L"%CSIDL:DESKTOP%\\item.txt");
    path = L"D:\\users\\documents\\item.txt";
    CHECK(Path_RelativeToAppText(path, true, true, true) == ERROR_OUTOFMEMORY);
    CHECK(path == L"D:\\users\\documents\\item.txt");
    TestSetPersistenceMode(1);
    path = L"\"%CSIDL:DESKTOP%\\item.txt\"";
    TestSetExpandMode(1);
    CHECK(!Path_ExpandEnvStringsText(path));
    CHECK(path == L"\"%CSIDL:DESKTOP%\\item.txt\"");
    TestSetExpandMode(0);
    for (int kind = 0; kind < 3; ++kind) {
        LPCWSTR const source = kind == 0 ? L"%CSIDL:DESKTOP%\\long-fixture-item.txt"
            : kind == 1 ? L"long-relative-directory\\item.txt" : L"D:\\users\\documents\\item.txt";
        bool reachedEnd = false;
        for (int failure = 1; failure <= 64; ++failure) {
            path = source;
            TestFailNew(failure);
            bool const complete = kind == 0 ? Path_ExpandEnvStringsText(path)
                : kind == 1 ? Path_AbsoluteFromAppText(path, true) == ERROR_SUCCESS
                : Path_RelativeToAppText(path, true, true, true) == ERROR_SUCCESS;
            bool const consumed = TestNewFailed();
            TestFailNew(0);
            if (!consumed) {
                CHECK(complete);
                reachedEnd = true;
                break;
            }
            CHECK(!complete);
            CHECK(path == source);
        }
        CHECK(reachedEnd);
    }
    Path_ReleaseCaches();
    TestSetPersistenceMode(0);

    path = L"C:\\work\\folder";
    other = L"c:\\WORK\\folder";
    CHECK(Path_StrgComparePathText(path.c_str(), other.c_str(), NULL, false, false) == 0);
    CHECK(Path_StrgComparePathText(empty.c_str(), empty.c_str(), NULL, false, false) == -1);
    CHECK(Path_StrgComparePathText(path.c_str(), empty.c_str(), NULL, false, false) == 1);
    struct PrefixCase { LPCWSTR prefix; LPCWSTR target; bool result; } const prefixCases[] = {
        { L"C:\\folder", L"c:\\FOLDER\\child", true },
        { L"C:\\folder", L"C:\\folder2", false },
        { L"C:\\folder", L"C:\\folder", true },
        { L"C:\\folder\\", L"C:\\folder\\child", true },
        { L"C:\\", L"C:\\folder", true },
        { L"C:\\\u00C4rger", L"C:\\\u00E4rger\\child", true },
        { L"C:\\folder\\..\\item", L"C:\\item\\child", true },
        { L"C:/folder", L"C:\\folder\\child", true },
        { L"C:\\longer", L"C:\\long", false },
        { L"", L"C:\\folder", false },
        { L"\\\\server\\share", L"\\\\SERVER\\share\\file", true }
    };
    for (const auto& c : prefixCases) {
        bool result = !c.result;
        CHECK(Path_IsPrefixText(c.prefix, c.target, &result) == ERROR_SUCCESS && result == c.result);
    }
    CHECK(TestIsPrefixFaults());
    path = L"C:\\work\\folder";
    CHECK(Path_AppendText(path, L"..\\file name.txt"));
    CHECK(path == L"C:\\work\\file name.txt");
    CHECK(wcscmp(Path_FindFileNamePath(path.c_str()), L"file name.txt") == 0);
    CHECK(wcscmp(Path_FindExtensionPath(path.c_str()), L".txt") == 0);
    CHECK(QuoteText(path.c_str(), false, L"\"C:\\work\\file name.txt\"", L"C:\\work\\file name.txt"));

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
    for (const auto& c : removeSpecCases) {
        CHECK(Path_DirectoryViewText(c.input) == c.result);
    }
    struct QuoteCase { LPCWSTR input; bool force; LPCWSTR quoted; LPCWSTR unquoted; } const quoteCases[] = {
        { L"", false, L"", L"" },
        { L"", true, L"\"\"", L"" },
        { L"simple", false, L"simple", L"simple" },
        { L"simple", true, L"\"simple\"", L"simple" },
        { L"two words", false, L"\"two words\"", L"two words" },
        { L"two\twords", false, L"two\twords", L"two\twords" },
        { L"\"already quoted", false, L"\"already quoted", L"already quoted" },
        { L"\"\x03a9\"", false, L"\"\x03a9\"", L"\x03a9" },
        { L"\x3000\"name\"\x3000", false, L"\x3000\"name\"\x3000", L"\x3000\"name\"\x3000" },
        { L" \"\" spaced \"\" ", false, L"\" \"\" spaced \"\" \"", L"spaced" }
    };
    for (const auto& c : quoteCases) {
        CHECK(QuoteText(c.input, c.force, c.quoted, c.unquoted));
    }

    struct ExtensionCase { LPCWSTR base; LPCWSTR extension; LPCWSTR result; } const extensionCases[] = {
        { L"C:\\folder.name\\file.txt", L"ini", L"C:\\folder.name\\file.ini" },
        { L"C:\\folder\\file", L".log", L"C:\\folder\\file.log" },
        { L"C:\\folder\\file.old", NULL, L"C:\\folder\\file" },
        { L"C:\\folder\\file.old", L"", L"C:\\folder\\file" },
        { L"C:\\folder\\.hidden", L"txt", L"C:\\folder\\.txt" },
        { L"C:\\folder\\file", L".", L"C:\\folder\\file." },
        { L"", L"txt", L".txt" }
    };
    for (const auto& c : extensionCases) {
        path = c.base;
        Path_RenameExtensionText(path, c.extension);
        CHECK(path == c.result);
    }
    path = L"C:\\base\\folder";
    CHECK(Path_AppendText(path, Path_FindFileNamePath(path.c_str())));
    CHECK(path == L"C:\\base\\folder\\folder");
    path = L"C:\\folder\\name.longextension";
    Path_RenameExtensionText(path, Path_FindExtensionPath(path.c_str()));
    CHECK(path == L"C:\\folder\\name.longextension");
    path.clear();
    CHECK(Path_AppendText(path, NULL) && path.empty());
    for (int kind = 0; kind < 2; ++kind) {
        LPCWSTR const source = L"C:\\long-fixture-directory\\long-fixture-name.oldextension";
        bool reachedEnd = false;
        for (int failure = 0; failure <= 32; ++failure) {
            path = source;
            if (failure == 0) { TestFailLength(); }
            else { TestFailNew(failure); }
            bool complete = false;
            try {
                if (kind == 0) { complete = Path_AppendText(path, L"long-appended-fixture-name"); }
                else { Path_RenameExtensionText(path, L"long-replacement-extension"); complete = true; }
            }
            catch (const std::bad_alloc&) {}
            catch (const std::length_error&) {}
            bool const consumed = failure == 0 ? TestLengthFailed() : TestNewFailed();
            TestFailNew(0);
            if (!consumed) {
                CHECK(failure > 0 && complete);
                reachedEnd = true;
                break;
            }
            CHECK(!complete);
            CHECK(path == source);
        }
        CHECK(reachedEnd);
    }

    path = L"..\\child\\..\\name";
    CHECK(Path_IsRelativePath(path.c_str()));
    CHECK(Path_CanonicalizeText(path, NULL) == ERROR_SUCCESS);
    CHECK(path == L"..\\name");
    path = L" \t\"C:/folder/../name\" \r\n";
    CHECK(Path_CanonicalizeText(path, NULL) == ERROR_SUCCESS);
    CHECK(path == L"C:\\name");
    path = L" \"C:\\folder\\\u3000\U0001f600\" ";
    CHECK(Path_CanonicalizeText(path, NULL) == ERROR_SUCCESS);
    CHECK(path == L"C:\\folder\\\u3000\U0001f600");
    struct CanonicalCase { LPCWSTR input; LPCWSTR result; } const canonicalCases[] = {
        { L"C:\\a\\..", L"C:\\" },
        { L"C:\\..\\x", L"C:\\x" },
        { L"C:\\a\\..\\..\\x", L"C:\\x" },
        { L"C:\\.", L"C:\\" },
        { L"C:\\a\\b\\..\\c", L"C:\\a\\c" },
        { L"\\\\server\\share\\..\\x", L"\\\\server\\share\\x" },
        { L"\\\\server\\share\\a\\..\\..\\x", L"\\\\server\\share\\x" },
        { L"\\\\?\\C:\\..\\x", L"\\\\?\\C:\\x" },
        { L"\\\\?\\UNC\\server\\share\\..\\x", L"\\\\?\\UNC\\server\\share\\x" },
        { L"\\..\\x", L"\\x" },
        { L"..\\x", L"..\\x" }
    };
    for (const auto& c : canonicalCases) {
        path = c.input;
        CHECK(Path_CanonicalizeText(path, NULL) == ERROR_SUCCESS);
        CHECK(path == c.result);
    }
    path = L"\\\\server\\share\\folder";
    CHECK(Path_IsValidUNCPath(path.c_str()));
    CHECK(!Path_IsRelativePath(path.c_str()));

    struct RootCase { LPCWSTR input; bool validUNC; bool stripped; LPCWSTR result; } const rootCases[] = {
        { L"relative\\file", false, false, L"relative\\file" },
        { L"C:relative.txt", false, true, L"C:relative.txt" },
        { L"C:\\folder\\file", false, true, L"C:\\" },
        { L"C:/folder/file", false, true, L"C:/" },
        { L"\\\\server", false, true, L"\\\\server" },
        { L"\\\\server\\share", true, true, L"\\\\server\\share" },
        { L"\\\\server/share/folder", true, true, L"\\\\server/share/" },
        { L"\\\\server\\share\\folder", true, true, L"\\\\server\\share\\" },
        { L"\\\\?\\UNC\\server\\share\\folder", true, true, L"\\\\?\\UNC\\server\\share\\" },
        { L"\\\\.\\UNC\\server\\share\\folder", true, true, L"\\\\.\\UNC\\server\\share\\" }
    };
    for (const auto& c : rootCases) {
        CHECK(Path_IsValidUNCPath(c.input) == c.validUNC);
        CHECK(Path_RootViewText(c.input) == (c.stripped ? c.result : L""));
    }

    struct LongRootCase { LPCWSTR prefix; size_t skip; } const longRootCases[] = {
        { L"C:\\", 0 }, { L"relative\\", 0 }, { L"\\\\?\\C:\\", 4 },
        { L"\\\\?\\UNC\\server\\share\\", 7 }
    };
    for (const auto& c : longRootCases) {
        WCHAR longRootPath[280];
        WCHAR truncatedPath[261];
        for (size_t length = 259; length <= 261; ++length) {
            size_t const prefixLength = wcslen(c.prefix);
            wmemcpy(longRootPath, c.prefix, prefixLength);
            for (size_t i = prefixLength; i < length; ++i) { longRootPath[i] = L'a'; }
            longRootPath[length] = L'\0';
            size_t const truncatedLength = length < 260 ? length : 260;
            wmemcpy(truncatedPath, longRootPath, truncatedLength);
            truncatedPath[truncatedLength] = L'\0';
            path = longRootPath;
            TestObservePath(path.c_str(), longRootPath);
            CHECK(Path_IsRelativePath(path.c_str()) == (PathIsRelativeW(truncatedPath + c.skip) != FALSE));
            CHECK(TestObservedPathCalls() == (c.skip ? 0 : 1) && TestObservedPathChanges() == 0); // a \\?\ path is absolute without asking
            TestObservePath(NULL, NULL);
            CHECK(path == longRootPath);
        }
    }

    TestSetShellMode(1);
    path = L"C:\\shortcut.lnk";
    other = L"unchanged";
    CHECK(Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other == L"C:\\target\\file.txt");
    CHECK(TestShellPathCapacity() == PATHLONG_MAX_CCH);
    CHECK(path == L"C:\\shortcut.lnk");
    CHECK(Path_GetLnkPathText(path.c_str(), &path));
    CHECK(path == L"C:\\target\\file.txt");
    CHECK(TestShellLoads() == 2 && TestShellLinkReleases() == 2 && TestShellPersistReleases() == 2);
    WCHAR longShellTarget[301];
    longShellTarget[0] = L'C'; longShellTarget[1] = L':'; longShellTarget[2] = L'\\';
    for (size_t i = 3; i < ARRAYSIZE(longShellTarget) - 1; ++i) { longShellTarget[i] = L'x'; }
    longShellTarget[150] = 0x03a9;
    longShellTarget[ARRAYSIZE(longShellTarget) - 1] = L'\0';
    TestShellSetResult(longShellTarget);
    CHECK(Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other.find(longShellTarget) != std::wstring::npos);
    TestSetShellMode(2);
    path = L"C:\\shortcut.lnk";
    other = L"unchanged";
    CHECK(!Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other == L"unchanged");
    TestSetShellMode(3);
    CHECK(!Path_GetLnkPathText(path.c_str(), &other));
    CHECK(other == L"unchanged");
    TestSetShellMode(4);
    CHECK(Path_GetLnkPathText(path.c_str(), NULL));
    CHECK(!Path_GetLnkPathText(path.c_str(), &other) && other == L"unchanged");
    TestSetShellMode(7);
    CHECK(!Path_GetLnkPathText(path.c_str(), &other) && other == L"unchanged");
    TestSetShellMode(1);
    TestFailNew(1);
    CHECK(!Path_GetLnkPathText(path.c_str(), &path) && TestNewFailed());
    CHECK(path == L"C:\\shortcut.lnk");
    CHECK(TestShellLinkReleases() == 1 && TestShellPersistReleases() == 1);
    TestFailLength();
    CHECK(!Path_GetLnkPathText(path.c_str(), &other) && TestLengthFailed());
    CHECK(other == L"unchanged");
    TestSetShellMode(8);
    CHECK(Path_GetLnkPathText(path.c_str(), NULL));
    TestSetShellMode(1);
    path = L"C:\\target\\file.txt";
    other = L"C:\\favorites";
    CHECK(Path_CreateFavLnkPath(L"sample", path.c_str(), other.c_str()));
    CHECK(TestShellSaves() == 1);
    CHECK(wcscmp(TestShellSavePath(), L"C:\\favorites\\sample.lnk") == 0);
    CHECK(wcscmp(TestShellTarget(), L"C:\\target\\file.txt") == 0);
    CHECK(Path_CreateFavLnkPath(L"", path.c_str(), other.c_str()) && TestShellSaves() == 1);
    TestSetShellMode(9);
    CHECK(!Path_CreateFavLnkPath(L"sample", path.c_str(), other.c_str()) && TestShellSaves() == 0);
    // A failed existence query must not let Save overwrite an existing link.
    TestSetShellMode(11);
    CHECK(!Path_CreateFavLnkPath(L"sample", path.c_str(), other.c_str()) && TestShellSaves() == 0);
    TestSetShellMode(5);
    CHECK(!Path_CreateFavLnkPath(L"sample", path.c_str(), other.c_str()) && TestShellSaves() == 0);
    TestSetShellMode(6);
    CHECK(!Path_CreateFavLnkPath(L"sample", path.c_str(), other.c_str()) && TestShellSaves() == 1);
    bool favoriteReachedEnd = false;
    for (int failure = 1; failure <= 32; ++failure) {
        TestSetShellMode(1);
        TestFailNew(failure);
        bool const complete = Path_CreateFavLnkPath(L"long-favorite-name", path.c_str(), other.c_str());
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(complete && TestShellSaves() == 1);
            favoriteReachedEnd = true;
            break;
        }
        CHECK(!complete && TestShellSaves() == 0);
    }
    CHECK(favoriteReachedEnd);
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
    for (const auto& c : displayCases) {
        WCHAR display[64] = L"unchanged";
        Path_GetDisplayNamePath(display, c.capacity, c.source, c.replacement, c.stripPath);
        CHECK(wcscmp(display, c.result) == 0);
    }
    WCHAR const surrogateName[] = { L'0', L'1', L'2', L'3', L'4', L'5', L'6', L'7', L'8', L'9', 0xD83D, 0xDE00, L'x', L'\0' };
    WCHAR truncated[12] = {};
    Path_GetDisplayNamePath(truncated, ARRAYSIZE(truncated), surrogateName, NULL, false);
    CHECK(wcscmp(truncated, L"0123456789") == 0);
    // the abbreviation keeps a pair whole before and after the infix
    WCHAR const pairBeforeInfix[] = L"ab\U0001F600cdefghijklmnopqrstuvwxyz";
    WCHAR const pairAfterInfix[] = L"abcdefghijklmnopqrstuvwx\U0001F600yz";
    WCHAR abbreviated[16] = {};
    Path_GetDisplayNamePath(abbreviated, ARRAYSIZE(abbreviated), pairBeforeInfix, NULL, false);
    CHECK(wcscmp(abbreviated, L"ab ... wxyz") == 0);
    Path_GetDisplayNamePath(abbreviated, ARRAYSIZE(abbreviated), pairAfterInfix, NULL, false);
    CHECK(wcscmp(abbreviated, L"abc ... yz") == 0);
    WCHAR displayAlias[64] = L"C:\\folder\\abcdefghijklmnopqrst.txt";
    Path_GetDisplayNamePath(displayAlias, 16, displayAlias, NULL, true);
    CHECK(wcscmp(displayAlias, L"abc ... txt") == 0);
    // a failure leaves the checked form's output unchanged; the void form writes the plain name instead
    for (int failure = 0; failure < 4; ++failure) {
        WCHAR display[64] = L"unchanged";
        bool const checked = failure < 2;
        int const before = TestDiagnosticCount();
        if (failure % 2 == 0) TestFailNew(1);
        else TestFailLength();
        if (checked) {
            CHECK(!Path_GetDisplayNamePathChecked(display, ARRAYSIZE(display), L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, true));
        }
        else {
            Path_GetDisplayNamePath(display, ARRAYSIZE(display), L"C:\\folder\\abcdefghijklmnopqrst.txt", NULL, true);
        }
        CHECK((failure % 2 ? TestLengthFailed() : TestNewFailed()) && TestDiagnosticCount() == before + 1);
        CHECK(wcscmp(display, checked ? L"unchanged" : L"abcdefghijklmnopqrst.txt") == 0);
    }
    WCHAR failedDisplayAlias[64] = L"C:\\folder\\abcdefghijklmnopqrst.txt";
    int const displayBefore = TestDiagnosticCount();
    TestFailNew(1);
    Path_GetDisplayNamePath(failedDisplayAlias, 16, failedDisplayAlias, NULL, true);
    CHECK(TestNewFailed() && TestDiagnosticCount() == displayBefore + 1);
    CHECK(wcscmp(failedDisplayAlias, L"abcdefghijklmno") == 0);
    WCHAR failedSurrogate[12] = {};
    TestFailNew(1);
    Path_GetDisplayNamePath(failedSurrogate, ARRAYSIZE(failedSurrogate), surrogateName, NULL, false);
    CHECK(TestNewFailed() && wcscmp(failedSurrogate, L"0123456789") == 0);

    WCHAR temp[MAX_PATH];
    WCHAR base[MAX_PATH];
    WCHAR expected[MAX_PATH];
    DWORD tempLength = GetTempPathW(ARRAYSIZE(temp), temp);
    CHECK(tempLength > 0 && tempLength < ARRAYSIZE(temp));
    if (!tempLength || tempLength >= ARRAYSIZE(temp)) return 1;
    CHECK(SUCCEEDED(StringCchPrintfW(base, ARRAYSIZE(base), L"%snp3-pathlib-%lu-%llu", temp,
        GetCurrentProcessId(), GetTickCount64())));
    CHECK(SUCCEEDED(StringCchPrintfW(expected, ARRAYSIZE(expected), L"%s\\two.txt", base)));
    path = L"one\\..\\two.txt";
    CHECK(Path_CanonicalizeText(path, base) == ERROR_SUCCESS);
    CHECK(path == expected);
    path = L"relative\\item.txt";
    other = path;
    CHECK(Path_CanonicalizeText(path, path.c_str()) == Path_CanonicalizeText(other, L"relative\\item.txt"));
    CHECK(path == other);
    bool canonicalizeReachedEnd = false;
    for (int failure = 1; failure <= 32; ++failure) {
        path = L"one\\..\\two.txt";
        TestFailNew(failure);
        DWORD const error = Path_CanonicalizeText(path, base);
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(error == ERROR_SUCCESS && path == expected);
            canonicalizeReachedEnd = true;
            break;
        }
        CHECK(error == ERROR_OUTOFMEMORY && path == L"one\\..\\two.txt");
    }
    CHECK(canonicalizeReachedEnd);
    path = L"one\\..\\two.txt";
    CHECK(Path_NormalizeText(path, base, false, false, false) == ERROR_SUCCESS);
    CHECK(path == expected);
    // every allocation failure, also inside a step, is reported and leaves the path unchanged
    bool normalizeReachedEnd = false;
    for (int failure = 1; failure <= 64; ++failure) {
        path = L"one\\..\\two.txt";
        TestFailNew(failure);
        DWORD const error = Path_NormalizeText(path, base, false, false, false);
        bool const consumed = TestNewFailed();
        TestFailNew(0);
        if (!consumed) {
            CHECK(error == ERROR_SUCCESS && path == expected);
            normalizeReachedEnd = true;
            break;
        }
        CHECK(error == ERROR_OUTOFMEMORY && path == L"one\\..\\two.txt");
    }
    CHECK(normalizeReachedEnd);
    path = L"one\\..\\two.txt";
    CHECK(Path_StrgComparePathText(path.c_str(), expected, base, true, false) == 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", NULL, false, false) == 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"C:\\Work\\Other.txt", NULL, false, false) < 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"", NULL, false, false) > 0);
    CHECK(Path_StrgComparePathText(L"", L"C:\\Work\\File.txt", NULL, false, false) < 0);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT") == 0);
    // An exact match must not allocate, so it survives allocation failure.
    TestFailNew(1);
    CHECK(Path_StrgComparePathText(L"C:\\Work\\File.txt", L"c:\\work\\file.TXT", NULL, false, false) == 0);
    CHECK(!TestNewFailed());
    TestFailNew(0);
    int order = 1;
    path = L"one\\..\\two.txt";
    CHECK(Path_ComparePathText(path.c_str(), expected, base, false, &order) == ERROR_SUCCESS && order == 0);
    CHECK(Path_ComparePathText(path.c_str(), L"C:\\Work\\Other.txt", base, false, &order) == ERROR_SUCCESS && order != 0);
    CHECK(Path_ComparePathText(L"", L"C:\\Work\\File.txt", base, false, &order) == ERROR_SUCCESS && order < 0);
    // A failed normalization must not read as unequal; the unchecked form then compares as given.
    order = 7;
    TestFailNew(1);
    CHECK(Path_ComparePathText(path.c_str(), expected, base, false, &order) == ERROR_OUTOFMEMORY && order == 7);
    CHECK(TestNewFailed());
    TestFailNew(1);
    CHECK(Path_StrgComparePathText(path.c_str(), expected, base, true, false) != 0);
    TestFailNew(0);
    path = L"%TEMP%\\subdir\\..\\item.txt";
    other = path;
    CHECK(Path_NormalizeText(path, path.c_str(), false, false, false) == ERROR_SUCCESS && !path.empty());
    CHECK(Path_NormalizeText(other, L"%TEMP%\\subdir\\..\\item.txt", false, false, false) == ERROR_SUCCESS && !other.empty());
    CHECK(path == other);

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
        { L"relative\\one", FILE_ATTRIBUTE_NORMAL, L"relative\\two", FILE_ATTRIBUTE_NORMAL, false, L"relative\\two" },
        { L"C:\\a\\b", FILE_ATTRIBUTE_DIRECTORY, L"C:\\a\\b2\\f.txt", FILE_ATTRIBUTE_NORMAL, true, L"..\\b2\\f.txt" },
        { L"C:\\a\\b\\c", FILE_ATTRIBUTE_DIRECTORY, L"C:\\a\\b", FILE_ATTRIBUTE_NORMAL, true, L"..\\..\\b" },
        { L"C:\\\u00C4rger", FILE_ATTRIBUTE_DIRECTORY, L"C:\\\u00E4rger\\f.txt", FILE_ATTRIBUTE_NORMAL, true, L"f.txt" }
    };
    std::wstring relative = L"previous";
    bool sameRoot = false;
    for (const auto& c : relativeCases) {
        CHECK(Path_RelativePathToText(relative, c.from, c.fromAttributes, c.to, c.toAttributes, &sameRoot) == ERROR_SUCCESS);
        CHECK(sameRoot == c.sameRoot && relative == c.result);
    }
    // The receiver may alias either input.
    path = L"C:\\base\\dir";
    other = L"C:\\base\\dir\\file.txt";
    CHECK(Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_SUCCESS && sameRoot);
    CHECK(path == L"file.txt");
    path = L"C:\\base\\dir";
    CHECK(Path_RelativePathToText(other, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_SUCCESS && sameRoot);
    CHECK(other == L"file.txt");
    path = L"C:\\base\\dir";
    other = L"D:\\other\\file.txt";
    CHECK(Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_SUCCESS && !sameRoot);
    CHECK(path == L"D:\\other\\file.txt");
    path = L"C:\\base\\dir";
    CHECK(Path_RelativePathToText(other, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_SUCCESS && !sameRoot);
    CHECK(other == L"D:\\other\\file.txt");
    CHECK(Path_RelativePathToText(path, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, path.c_str(), FILE_ATTRIBUTE_DIRECTORY, &sameRoot) == ERROR_SUCCESS && sameRoot);
    CHECK(path.empty());

    relative = L"previous";
    CHECK(Path_RelativePathToText(relative, L"", FILE_ATTRIBUTE_NORMAL, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_INVALID_PARAMETER);
    CHECK(Path_RelativePathToText(relative, path.c_str(), FILE_ATTRIBUTE_NORMAL, L"", FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_INVALID_PARAMETER);
    path = L"\"\"";
    CHECK(Path_RelativePathToText(relative, path.c_str(), FILE_ATTRIBUTE_NORMAL, other.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_INVALID_PARAMETER);
    CHECK(Path_RelativePathToText(relative, other.c_str(), FILE_ATTRIBUTE_NORMAL, path.c_str(), FILE_ATTRIBUTE_NORMAL, &sameRoot) == ERROR_INVALID_PARAMETER);
    CHECK(relative == L"previous");
    CHECK(TestRelativePathToFaults());
    CHECK(TestLongPathPrefix());
    other = base;

    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", L"C:\\fixture folder"));
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_UNKNOWN", NULL));
    path = L"\"%NP3_PATHLIB_EXPAND_TEST%\\child\"";
    CHECK(Path_ExpandEnvStringsText(path));
    CHECK(path == L"C:\\fixture folder\\child");
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", NULL));

    std::wstring shortPath = L"C:\\fixture\\name";
    TestSetLongPathMode(1);
    CHECK(LongPathName(shortPath, 0, false) == wcslen(L"C:\\fixture folder\\long-file-name.txt"));
    CHECK(TestLongPathCalls() == 2 && shortPath == L"C:\\fixture folder\\long-file-name.txt");
    TestSetLongPathMode(8);
    CHECK(LongPathName(shortPath, 0, false) == wcslen(L"\\\\server\\share\\very-long-name.txt"));
    CHECK(shortPath == L"\\\\server\\share\\very-long-name.txt");
    TestSetLongPathMode(9);
    CHECK(LongPathName(shortPath, 0, false) == 2);
    CHECK(shortPath == L"A:");
    shortPath = L"C:\\fixture\\name";
    TestSetLongPathMode(2);
    int const beforeQuery = TestDiagnosticCount();
    CHECK(LongPathName(shortPath, 0, false) == 0);
    CHECK(TestLongPathCalls() == 1 && shortPath == L"C:\\fixture\\name");
    CHECK(TestDiagnosticCount() == beforeQuery);
    int const longFailureModes[] = { 3, 4, 7, 1, 1 };
    for (int failure = 0; failure < 5; ++failure) {
        shortPath = L"C:\\fixture\\name";
        TestSetLongPathMode(longFailureModes[failure]);
        int const before = TestDiagnosticCount();
        CHECK(LongPathName(shortPath, failure == 3 ? 1 : 0, failure == 4) == 0);
        CHECK(TestDiagnosticCount() == before + 1);
        CHECK(TestLongPathCalls() == (failure >= 3 ? 1 : 2));
        CHECK(failure != 3 || TestNewFailed());
        CHECK(failure != 4 || TestLengthFailed());
        CHECK(shortPath == L"C:\\fixture\\name");
    }
    std::wstring const prefixInput = L"C:\\" + std::wstring(297, L'a');
    shortPath = prefixInput;
    TestSetLongPathMode(2);
    CHECK(LongPathName(shortPath, 0, false) == 0);
    std::wstring const postPrefix = shortPath;
    CHECK(postPrefix == prefixInput || postPrefix == L"\\\\?\\" + prefixInput);
    std::wstring exactPath(prefixInput);
    TestSetLongPathMode(1);
    // A prefixed path allocates the resolved path and its prefixed copy before the result buffer.
    CHECK(LongPathName(exactPath, postPrefix == prefixInput ? 1 : 3, false) == 0 && TestNewFailed());
    CHECK(exactPath == postPrefix);
    TestSetLongPathMode(0);

    for (int mode = 1; mode <= 3; mode += 2) {
        TestSetSearchMode(mode);
        path = L"needle.txt";
        CHECK(Path_NormalizeText(path, other.c_str(), false, true, false) == ERROR_SUCCESS && !path.empty());
        CHECK(TestSearchCalls() == 1);
        CHECK(path == (mode == 1 ? L"C:\\resolved\\needle.txt" : L"needle.txt"));
    }
    for (int failure = 0; failure < 4; ++failure) {
        TestSetSearchMode(failure == 0 ? 2 : failure == 3 ? 4 : 1);
        path = L"needle.txt";
        int const before = TestDiagnosticCount();
        if (failure == 1) TestFailLargeNew();
        if (failure == 2) TestFailLargeLength();
        // a failed search allocation is reported; a search that finds nothing is not
        DWORD const searchError = failure == 0 ? ERROR_SUCCESS : failure == 2 ? ERROR_INSUFFICIENT_BUFFER : ERROR_OUTOFMEMORY;
        CHECK(Path_NormalizeText(path, other.c_str(), false, true, false) == searchError);
        CHECK(TestDiagnosticCount() == before + 1);
        CHECK(TestSearchCalls() == (failure == 1 || failure == 2 ? 0 : 1));
        CHECK((failure != 1 || TestNewFailed()) && (failure != 2 || TestLengthFailed()));
        CHECK(failure < 3 || TestNewFailed());
        CHECK(path == L"needle.txt");
    }
    TestSetSearchMode(0);

    {
        WCHAR probePattern[MAX_PATH];
        swprintf_s(probePattern, ARRAYSIZE(probePattern), L"%sNP3%08lX*.tmp", temp, GetCurrentProcessId());
        auto const probeLeft = [&probePattern]() {
            WIN32_FIND_DATAW data;
            HANDLE const find = FindFirstFileW(probePattern, &data);
            if (find == INVALID_HANDLE_VALUE) return false;
            FindClose(find);
            return true;
        };
        CHECK(Path_IsDirectoryWritablePath(temp) && !probeLeft());
        CHECK(!Path_IsDirectoryWritablePath(L""));
        std::wstring const missingDir = std::wstring(temp) + L"np3-missing-" + std::to_wstring(GetCurrentProcessId());
        CHECK(!Path_IsDirectoryWritablePath(missingDir.c_str()));
        std::wstring const longRoot = std::wstring(temp) + L"np3-long-" + std::to_wstring(GetCurrentProcessId());
        std::wstring longDir = longRoot;
        while (longDir.size() < 300) longDir += L"\\long-component-name";
        CHECK(Path_CreateDirectoryExPath(longDir.c_str()) == S_OK);
        CHECK(Path_IsDirectoryWritablePath(longDir.c_str()));
        for (std::wstring dir = longDir; dir.size() > longRoot.size(); dir.resize(dir.find_last_of(L'\\'))) {
            CHECK(RemoveDirectoryW((L"\\\\?\\" + dir).c_str()));
        }
        CHECK(RemoveDirectoryW(longRoot.c_str()));
    }

    {
        CHECK(SetEnvironmentVariableW(L"NP3_TEST_TOOLS", L"C:\\tools"));
        std::wstring text = L"%NP3_TEST_TOOLS%\\app.exe %NP3_TEST_UNDEFINED%";
        CHECK(Path_ExpandEnvironment(text) == ERROR_SUCCESS && text == L"C:\\tools\\app.exe %NP3_TEST_UNDEFINED%");
        text = L"\"'%NP3_TEST_TOOLS%\\app.exe'\"";
        CHECK(Path_ExpandToolSetting(text) == ERROR_SUCCESS && text == L"C:\\tools\\app.exe");
        std::wstring desktop;
        CHECK(Path_GetKnownFolderText(FOLDERID_Desktop, desktop) == ERROR_SUCCESS);
        text = L"\"%CSIDL:DESKTOP%\\%NP3_TEST_TOOLS:~3%\"";
        CHECK(Path_ExpandToolSetting(text) == ERROR_SUCCESS && text == desktop + L"\\%NP3_TEST_TOOLS:~3%");
        text = L"'\"%NP3_TEST_TOOLS%\\app.exe\" %CSIDL:DESKTOP%'";
        CHECK(Path_ExpandCommandLine(text) == ERROR_SUCCESS && text == L"\"C:\\tools\\app.exe\" " + desktop);
        CHECK(SetEnvironmentVariableW(L"NP3_TEST_TOOLS", NULL));
    }

    {
        std::wstring const replaced = std::wstring(temp) + L"np3-replaced-" + std::to_wstring(GetCurrentProcessId()) + L".txt";
        std::wstring const replacement = replaced + L".new";
        auto const writeText = [](const std::wstring& file, const char* content) {
            HANDLE const handle = CreateFileW(file.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (handle == INVALID_HANDLE_VALUE) return false;
            DWORD written = 0;
            BOOL const ok = WriteFile(handle, content, static_cast<DWORD>(strlen(content)), &written, NULL);
            CloseHandle(handle);
            return ok && written == strlen(content);
        };
        auto const readText = [](const std::wstring& file) {
            char buffer[16] = {};
            DWORD read = 0;
            HANDLE const handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
            if (handle == INVALID_HANDLE_VALUE) return std::string();
            BOOL const ok = ReadFile(handle, buffer, sizeof(buffer) - 1, &read, NULL);
            CloseHandle(handle);
            return ok ? std::string(buffer, read) : std::string();
        };
        CHECK(writeText(replaced, "old") && writeText(replacement, "new"));
        CHECK(Path_ReplaceFilePath(replaced.c_str(), replacement.c_str()));
        CHECK(readText(replaced) == "new" && GetFileAttributesW(replacement.c_str()) == INVALID_FILE_ATTRIBUTES);
        SetLastError(ERROR_SUCCESS);
        CHECK(!Path_ReplaceFilePath(replaced.c_str(), replacement.c_str()) && GetLastError() != ERROR_SUCCESS);
        CHECK(readText(replaced) == "new");
        CHECK(DeleteFileW(replaced.c_str()));
    }

    WCHAR tempFile[MAX_PATH];
    UINT const created = GetTempFileNameW(temp, L"np3", 0, tempFile);
    CHECK(created != 0);
    if (created) {
        WCHAR shortExpected[MAX_PATH];
        DWORD const shortLength = GetShortPathNameW(tempFile, shortExpected, ARRAYSIZE(shortExpected));
        CHECK(shortLength > 0 && shortLength < ARRAYSIZE(shortExpected));
        if (shortLength > 0 && shortLength < ARRAYSIZE(shortExpected)) {
            WCHAR longExpected[MAX_PATH];
            DWORD const longLength = GetLongPathNameW(shortExpected, longExpected, ARRAYSIZE(longExpected));
            CHECK(longLength > 0 && longLength < ARRAYSIZE(longExpected));
            if (longLength > 0 && longLength < ARRAYSIZE(longExpected)) {
                LPWSTR const colon = wcschr(longExpected, L':');
                if (longLength > 2 && colon && colon > longExpected) CharUpperBuffW(colon - 1, 1);
                path = shortExpected;
                CHECK(LongPathName(path, 0, false) == longLength);
                CHECK(path == longExpected);
            }
        }
        DWORD const dispositions[] = { OPEN_ALWAYS, CREATE_ALWAYS };
        for (DWORD const disposition : dispositions) {
            HANDLE const file = Path_CreateFilePath(tempFile, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                                   disposition, FILE_ATTRIBUTE_NORMAL, NULL);
            DWORD const error = GetLastError();
            CHECK(file != INVALID_HANDLE_VALUE && error == ERROR_ALREADY_EXISTS);
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        }
        path = tempFile;
        CHECK(Path_NormalizeText(path, other.c_str(), false, false, true) == ERROR_SUCCESS && !path.empty());
        std::wstring const normalized = path;
        TestSetFinalMode(1);
        CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == ERROR_SUCCESS && !path.empty());
        CHECK(TestFinalCalls() == 1 && path == L"C:\\resolved\\final.txt");
        for (int mode = 6; mode <= 7; ++mode) {
            path = tempFile;
            TestSetFinalMode(mode);
            CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == ERROR_SUCCESS && !path.empty());
            CHECK(TestFinalCalls() == 1 && path == L"\\\\server\\share\\file.txt");
        }
        for (int failure = 0; failure < 4; ++failure) {
            path = tempFile;
            TestSetFinalMode(failure == 0 ? 2 : failure == 1 ? 3 : 1);
            int const before = TestDiagnosticCount();
            if (failure == 2) TestFailLargeNew();
            if (failure == 3) TestFailLargeLength();
            // an unavailable final path keeps the normalized path; a failed buffer allocation is reported
            DWORD const finalError = failure < 2 ? ERROR_SUCCESS : failure == 2 ? ERROR_OUTOFMEMORY : ERROR_INSUFFICIENT_BUFFER;
            CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == finalError);
            CHECK(TestDiagnosticCount() == before + 1);
            CHECK(TestFinalCalls() == (failure == 2 || failure == 3 ? 0 : 1));
            CHECK((failure != 2 || TestNewFailed()) && (failure != 3 || TestLengthFailed()));
            CHECK(path == (failure < 2 ? normalized : std::wstring(tempFile)));
        }
        path = tempFile;
        TestSetFinalMode(0);
        CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == ERROR_SUCCESS && !path.empty());
        CHECK(TestFinalCalls() == 1 && GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES);
        path = tempFile;
        TestSetFinalMode(1);
        CHECK(Path_NormalizeText(path, other.c_str(), true, false, false) == ERROR_SUCCESS);
        CHECK(TestFinalCalls() == 0 && path == normalized);
        HANDLE const held = CreateFileW(tempFile, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        CHECK(held != INVALID_HANDLE_VALUE);
        path = tempFile;
        TestSetFinalMode(1);
        CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == ERROR_SUCCESS);
        CHECK(TestFinalCalls() == 1 && path == L"C:\\resolved\\final.txt");
        if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
        path = normalized.substr(0, normalized.find_last_of(L'\\'));
        TestSetFinalMode(1);
        CHECK(Path_NormalizeText(path, other.c_str(), true, false, true) == ERROR_SUCCESS);
        CHECK(TestFinalCalls() == 1 && path == L"C:\\resolved\\final.txt");
        TestSetFinalMode(0);
        std::wstring const copyFile = std::wstring(tempFile) + L".copy";
        CHECK(Path_CopyFilePath(tempFile, copyFile.c_str(), true));
        SetLastError(ERROR_SUCCESS);
        CHECK(!Path_CopyFilePath(tempFile, copyFile.c_str(), true) && GetLastError() == ERROR_FILE_EXISTS);
        CHECK(Path_CopyFilePath(tempFile, copyFile.c_str(), false));
        CHECK(Path_DeleteFilePath(copyFile.c_str()));
        // Only a long-path prefix allocates; its failure skips the copy.
        std::wstring const longCopy = std::wstring(temp) + std::wstring(MAX_PATH, L'c');
        TestFailNew(1);
        CHECK(!Path_CopyFilePath(tempFile, longCopy.c_str(), true) && GetLastError() == ERROR_NOT_ENOUGH_MEMORY);
        CHECK(TestNewFailed());
        TestFailNew(0);
        CHECK(Path_DeleteFilePath(tempFile) && !Path_DeleteFilePath(tempFile));
    }

    std::wstring const longPath = L"C:\\" + std::wstring(297, L'a');
    path = longPath;
    CHECK(Path_CanonicalizeText(path, NULL) == ERROR_SUCCESS);
    CHECK(path == longPath || path == L"\\\\?\\" + longPath);

    PWSTR profile = NULL;
    CHECK(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, KF_FLAG_NO_ALIAS, NULL, &profile)) && profile);
    CHECK(Path_GetKnownFolderText(FOLDERID_Profile, other) == ERROR_SUCCESS);
    CHECK(profile && other == profile);
    CoTaskMemFree(profile);

    // only a leading value is replaced
    path = L"C:\\fixture\\dir\\C:\\fixture";
    UnExpandText(path, 0, false);
    CHECK(path == L"%ALLUSERSPROFILE%\\dir\\C:\\fixture");
    path = L"D:\\fixture\\file";
    UnExpandText(path, 0, false);
    CHECK(path == L"%APPDATA%\\file");
    path = L"c:\\fixture\\file";
    UnExpandText(path, 0, false);
    CHECK(path == L"%ALLUSERSPROFILE%\\file");
    path = L"c:\\FIXTURE\\dir\\C:\\Fixture";
    UnExpandText(path, 0, false);
    CHECK(path == L"%ALLUSERSPROFILE%\\dir\\C:\\Fixture");
    path = L"C:\\fixture";
    UnExpandText(path, 0, false);
    CHECK(path == L"%ALLUSERSPROFILE%");
    path = L"C:\\fixtureX\\C:\\fixture";
    UnExpandText(path, 0, false);
    CHECK(path == L"C:\\fixtureX\\C:\\fixture"); // the value must end a component
    path = L"C:\\fixture/file";
    UnExpandText(path, 0, false);
    CHECK(path == L"%ALLUSERSPROFILE%/file");
    path = L"prefix\\C:\\fixture";
    UnExpandText(path, 0, false);
    CHECK(path == L"prefix\\C:\\fixture");

    for (int mode = 1; mode <= 2; ++mode) {
        TestSetEnvMode(mode);
        path = L"C:\\fixture\\file";
        UnExpandText(path, 0, false);
        CHECK(path == L"C:\\fixture\\file");
        path = L"D:\\fixture\\file";
        UnExpandText(path, 0, false);
        CHECK(path == L"%APPDATA%\\file");
    }
    TestSetEnvMode(0);
    path = L"C:\\fixture\\file";
    int const previousDiagnostics = TestDiagnosticCount();
    SetLastError(ERROR_ACCESS_DENIED);
    UnExpandText(path, 1, false);
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 1);
    CHECK(GetLastError() == ERROR_ACCESS_DENIED);
    CHECK(path == L"C:\\fixture\\file");
    UnExpandText(path, 2, false);
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 2);
    CHECK(path == L"C:\\fixture\\file");
    UnExpandText(path, 3, false); // the next variable's value, after the first replacement
    CHECK(TestNewFailed() && TestDiagnosticCount() == previousDiagnostics + 3);
    CHECK(path == L"%ALLUSERSPROFILE%\\file");

    std::wstring replacement = L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture";
    UnExpandText(replacement, 0, true);
    CHECK(TestLengthFailed() && TestDiagnosticCount() == previousDiagnostics + 4);
    CHECK(replacement == L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture");
    UnExpandText(replacement, 0, false);
    CHECK(replacement == L"%ALLUSERSPROFILE%\\C:\\fixture\\C:\\fixture\\C:\\fixture");

    if (failures) return 1;
    std::puts("PathLib tests passed.");
    return 0;
}
