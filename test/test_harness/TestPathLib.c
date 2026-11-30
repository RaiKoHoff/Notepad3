#include <stdio.h>
#include <wchar.h>
#include <shlobj.h>
#include "PathLib.h"

SETTINGS_T Settings = { 0 };
bool TestKnownFolderCpp(HPATHL path);
void TestSetEnvMode(int mode);
void TestSetSearchMode(int mode);
void TestSetFinalMode(int mode);
int TestSearchCalls(void);
int TestFinalCalls(void);
void TestSetLongPathMode(int mode);
int TestLongPathCalls(void);
void TestSetExpandMode(int mode);
int TestExpandReads(void);
void TestFailNew(int at);
void TestFailLargeNew(void);
bool TestNewFailed(void);
void TestFailLength(void);
void TestFailLargeLength(void);
bool TestLengthFailed(void);
int TestDiagnosticCount(void);
void TestFailRealloc(void);
bool TestReallocFailed(void);
bool TestHeapFailed(void);

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main(void)
{
    HPATHL path = Path_Allocate(L"C:\\work\\folder");
    HPATHL other = Path_Allocate(L"c:\\WORK\\folder");
    HPATHL empty = Path_Allocate(L"");
    CHECK(path && other && empty);
    if (!path || !other || !empty) return 1;

    CHECK(Path_StrgComparePath(path, other, NULL, false) == 0);
    CHECK(Path_StrgComparePath(empty, empty, NULL, false) == -1);
    CHECK(Path_StrgComparePath(path, empty, NULL, false) == 1);
    CHECK(Path_Append(path, L"..\\file name.txt"));
    CHECK(wcscmp(Path_Get(path), L"C:\\work\\file name.txt") == 0);
    CHECK(wcscmp(Path_FindFileName(path), L"file name.txt") == 0);
    CHECK(wcscmp(Path_FindExtension(path), L".txt") == 0);
    CHECK(Path_QuoteSpaces(path, false));
    CHECK(wcscmp(Path_Get(path), L"\"C:\\work\\file name.txt\"") == 0);
    Path_UnQuoteSpaces(path);
    CHECK(wcscmp(Path_Get(path), L"C:\\work\\file name.txt") == 0);

    CHECK(Path_Reset(path, L"..\\child\\..\\name") > 0);
    CHECK(Path_IsRelative(path));
    CHECK(Path_Canonicalize(path));
    CHECK(wcscmp(Path_Get(path), L"..\\name") == 0);
    CHECK(Path_Reset(path, L"\\\\server\\share\\folder") > 0);
    CHECK(Path_IsUNC(path) && Path_IsValidUNC(path));
    CHECK(!Path_IsRelative(path));
    CHECK(Path_Reset(path, L"C:\\") > 0 && Path_IsRoot(path));
    CHECK(Path_Reset(path, L"folder/no-space") > 0);
    CHECK(Path_FixBackslashes(path));
    CHECK(wcscmp(Path_Get(path), L"folder\\no-space") == 0);
    CHECK(!Path_QuoteSpaces(path, false));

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
    CHECK(Path_NormalizeEx(path, other, false, false) > 0);
    CHECK(wcscmp(Path_Get(path), expected) == 0);

    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_TEST", L"C:\\fixture folder"));
    CHECK(SetEnvironmentVariableW(L"NP3_PATHLIB_EXPAND_UNKNOWN", NULL));
    HSTRINGW const expansion = StrgCreate(L"  \"%NP3_PATHLIB_EXPAND_TEST%\\child\"  ");
    CHECK(expansion != NULL);
    if (expansion) {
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
        int const before = TestDiagnosticCount();
        CHECK(Path_GetLongPathNameEx(shortPath) == 0);
        CHECK(TestReallocFailed() && TestLongPathCalls() == 1 && TestDiagnosticCount() == before + 1);
        CHECK(wcscmp(Path_Get(shortPath), L"C:\\fixture\\name") == 0);
        TestSetLongPathMode(0);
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
            Settings.ResolveToUNCPaths = true;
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
            Settings.ResolveToUNCPaths = false;
            TestSetFinalMode(0);
        }
        CHECK(DeleteFileW(tempFile));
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
    CHECK(wcscmp(Path_Get(path), L"%ALLUSERSPROFILE%\\file") == 0);

    HPATHL const replacement = Path_Allocate(L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture");
    CHECK(replacement != NULL);
    if (replacement) {
        TestFailRealloc();
        Path_UnExpandEnvStrings(replacement);
        CHECK(TestReallocFailed() && TestDiagnosticCount() == previousDiagnostics + 3);
        CHECK(wcscmp(Path_Get(replacement), L"C:\\fixture\\C:\\fixture\\C:\\fixture\\C:\\fixture") == 0);
        Path_Release(replacement);
    }

    Path_Release(empty);
    Path_Release(other);
    Path_Release(path);
    if (failures) return 1;
    puts("PathLib C-caller tests passed.");
    return 0;
}
