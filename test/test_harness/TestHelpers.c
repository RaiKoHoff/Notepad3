#include <stdio.h>
#include <stdlib.h>
#if defined(BACKGROUND_WORKER)
#include <setjmp.h>
#endif
#include <wchar.h>
#include <shlwapi.h>
#include <wininet.h>
#include "Helpers.h"
#include "PathLib.h"

GLOBALS_T Globals;
bool TestSetCurrentFile(LPCWSTR text);
bool TestSetWorkingDirectory(LPCWSTR text);
HANDLE g_hndlScintilla;
void TestFailNextNew(void);
void TestFailNewAt(int at);
bool TestNewFailed(void);
#if defined(BACKGROUND_WORKER)
int TestBackgroundWorker(void);
#endif
bool TestExtractSelection(WCHAR* output, size_t capacity);
HPATHL TestResolveSelectionForOpen(int* line, bool* isDir);
bool TestResolveSelectionToPath(LPCWSTR token, HPATHL output, bool* isDir);
#define ResolveSelectionToPath TestResolveSelectionToPath
bool TestDirectoryView(HPATHL path, LPCWSTR expected);
bool TestRemoveFileSpec(HPATHL path);
bool TestCanonicalizeEx(HPATHL path, LPCWSTR base);
int TestComparePaths(HPATHL first, HPATHL second, LPCWSTR base, bool normalize);
bool TestHyperlinkPathPreparation(LPCWSTR path, bool* prepared);
#if !DOC_ANCHOR_HANDLE
bool TestCanonicalizeWithDocAnchor(HPATHL path);
#define Path_CanonicalizeWithDocAnchor TestCanonicalizeWithDocAnchor
#endif

#define UNEXPECTED() do { fprintf(stderr, "Unexpected application stub: %s\n", __func__); abort(); } while (0)
static bool allowPathDiagnostics;
void WINAPI TestOutputDebugStringW(LPCWSTR message) { (void)message; if (!allowPathDiagnostics) UNEXPECTED(); }
int timsort(void* base, size_t count, size_t width, int (*compare)(const void*, const void*))
{ (void)base; (void)count; (void)width; (void)compare; UNEXPECTED(); }
static int reportedErrors;
static DWORD reportedError;
static SIZE_T failHeapSize;
LPVOID WINAPI TestHeapAlloc(HANDLE heap, DWORD flags, SIZE_T bytes)
{
    if (failHeapSize && bytes >= failHeapSize) {
        failHeapSize = 0;
        return NULL;
    }
    return HeapAlloc(heap, flags, bytes);
}
LPVOID WINAPI TestHeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T bytes)
{
    if (failHeapSize && bytes >= failHeapSize) {
        failHeapSize = 0;
        return NULL;
    }
    return HeapReAlloc(heap, flags, memory, bytes);
}
BOOL WINAPI TestHeapFree(HANDLE heap, DWORD flags, LPVOID memory)
{
    return HeapFree(heap, flags, memory);
}
DWORD InfoBoxLastError(LPCWSTR message, DWORD error)
{
    if (!message || (wcscmp(message, L"ResolveSelectionToPath") != 0 &&
                     wcscmp(message, L"Path_CanonicalizeWithDocAnchor") != 0 &&
                     wcscmp(message, L"Hyperlink") != 0 &&
                     wcscmp(message, L"ExtractSelectionOrTokenAtCaret") != 0)) UNEXPECTED();
    ++reportedErrors;
    reportedError = error;
    return error;
}
DWORD GetWindowsBuildNumber(LPDWORD major, LPDWORD minor)
{ (void)major; (void)minor; UNEXPECTED(); }
static const char* document;
static DocPos documentLength;
static DocPos selectionStart;
static DocPos selectionEnd;
static DocPos caret;
static bool failRange;
static int failConversionCall;
static int conversionCalls;
int WINAPI TestMultiByteToWideChar(UINT codePage, DWORD flags, LPCCH input, int inputLength,
                                   LPWSTR output, int outputLength)
{
    if (++conversionCalls == failConversionCall) {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return 0;
    }
    return MultiByteToWideChar(codePage, flags, input, inputLength, output, outputLength);
}
LRESULT WINAPI Scintilla_DirectFunction(HANDLE handle, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void)handle;
    switch (message) {
    case SCI_GETSELECTIONEMPTY: return selectionStart == selectionEnd;
    case SCI_GETSELECTIONSTART: return selectionStart;
    case SCI_GETSELECTIONEND: return selectionEnd;
    case SCI_GETCURRENTPOS: return caret;
    case SCI_LINEFROMPOSITION: return 0;
    case SCI_POSITIONFROMLINE: return 0;
    case SCI_GETLINEENDPOSITION: return documentLength;
    case SCI_GETCHARAT:
        if ((DocPos)wparam >= 0 && (DocPos)wparam < documentLength) return (unsigned char)document[wparam];
        UNEXPECTED();
    case SCI_GETRANGEPOINTER:
        if (failRange) return 0;
        if ((DocPos)wparam >= 0 && lparam >= 0 && (DocPos)wparam + lparam <= documentLength)
            return (LRESULT)(document + wparam);
        UNEXPECTED();
    default: UNEXPECTED();
    }
}

static int failures;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

#if defined(BACKGROUND_WORKER)
static volatile LONG failThreadWait;
static jmp_buf failFastTarget;
static unsigned int failFastCode;

DWORD WINAPI TestWaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
    if (InterlockedExchange(&failThreadWait, 0)) {
        SetLastError(ERROR_INVALID_HANDLE);
        return WAIT_FAILED;
    }
    return WaitForSingleObject(handle, milliseconds);
}

__declspec(noreturn) void TestFastFail(unsigned int code)
{
    failFastCode = code;
    longjmp(failFastTarget, 1);
}

bool TestWaitFailure(void (*cancel)(void*), void* worker)
{
    InterlockedExchange(&failThreadWait, 1);
    failFastCode = 0;
    if (setjmp(failFastTarget) == 0) {
        cancel(worker);
        return false;
    }
    return failFastCode == FAST_FAIL_FATAL_APP_EXIT;
}
#endif

static void CheckExtraction(const char* input, DocPos length, DocPos start, DocPos end,
                            DocPos pos, LPCWSTR expected)
{
    document = input;
    documentLength = length;
    selectionStart = start;
    selectionEnd = end;
    caret = pos;
    WCHAR token[256];
    CHECK(TestExtractSelection(token, ARRAYSIZE(token)));
    CHECK(wcscmp(token, expected) == 0);
}

// Fails each operator new of run in turn: every failure reports once, and one fails inside PathLib canonicalization.
static bool NewFaultsReportOnce(bool (*run)(void))
{
    bool canonicalizationFailed = false;
    bool reportedOnce = true;
    allowPathDiagnostics = true;
    for (int at = 1; at < 100; ++at) {
        reportedErrors = 0;
        TestFailNewAt(at);
        bool const ok = run();
        if (!TestNewFailed()) {
            allowPathDiagnostics = false;
            reportedErrors = 0;
            return ok && reportedOnce && canonicalizationFailed;
        }
        reportedOnce = reportedOnce && !ok && reportedErrors == 1 &&
                       (reportedError == ERROR_OUTOFMEMORY || reportedError == ERROR_INVALID_DATA);
        canonicalizationFailed = canonicalizationFailed || reportedError == ERROR_INVALID_DATA;
    }
    allowPathDiagnostics = false;
    return false;
}

#if SELECTION_PATH_TEXT
static bool RunSelectionForOpen(void)
{
    int line = -1;
    bool isDir = true;
    HPATHL const selected = TestResolveSelectionForOpen(&line, &isDir);
    if (!selected) {
        return false;
    }
    Path_Release(selected);
    return true;
}

static LPCWSTR resolveToken;
static bool RunResolveSelection(void)
{
    HPATHL const path = Path_Allocate(NULL);
    bool isDir = true;
    bool const ok = ResolveSelectionToPath(resolveToken, path, &isDir);
    CHECK(ok || !isDir);
    Path_Release(path);
    return ok;
}
#endif

#if HYPERLINK_PATH_TEXT
static bool RunHyperlinkPreparation(void)
{
    bool prepared = false;
    return TestHyperlinkPathPreparation(L"file.txt", &prepared) && prepared;
}
#endif

static bool RunDocAnchor(void)
{
    HPATHL const path = Path_Allocate(L"relative.txt");
    bool const ok = Path_CanonicalizeWithDocAnchor(path);
    CHECK(ok || wcscmp(Path_Get(path), L"relative.txt") == 0);
    Path_Release(path);
    return ok;
}

int main(void)
{
    Globals.hndlProcessHeap = GetProcessHeap();
    CheckExtraction("  '<some path.txt>'  \nignored", 29, 0, 29, 0, L"some path.txt");
    CheckExtraction("abc\tdef", 7, 0, 7, 0, L"abc");
    CheckExtraction("a\0b", 3, 0, 3, 0, L"a");
    CheckExtraction("a\xc3\xa4.txt", 7, 0, 7, 0, L"a\u00e4.txt");
    CheckExtraction("before file.c:42, after", 23, 0, 0, 10, L"file.c:42");
    CheckExtraction("[x](path with (x).txt)", 22, 0, 0, 6, L"path with (x).txt");
    CheckExtraction(" , ", 3, 0, 0, 1, L"");
    document = "long selection for allocation failure";
    documentLength = selectionEnd = (DocPos)strlen(document);
    selectionStart = 0;
    WCHAR extracted[256];
    TestFailNextNew();
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    failRange = true;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 2 && reportedError == ERROR_INVALID_DATA);
    failRange = false;
    conversionCalls = 0;
    failConversionCall = 1;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 3 && reportedError == ERROR_NO_UNICODE_TRANSLATION);
    conversionCalls = 0;
    failConversionCall = 2;
    CHECK(!TestExtractSelection(extracted, ARRAYSIZE(extracted)));
    CHECK(extracted[0] == L'\0' && reportedErrors == 4 && reportedError == ERROR_NO_UNICODE_TRANSLATION);
    failConversionCall = 0;
    reportedErrors = 0;
    WCHAR path[128] = L"C:\\folder\\name.c:42:7";
    int line = 0;
    int column = 0;
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c") == 0 && line == 42 && column == 7);
    CHECK(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c(25)")));
    CHECK(SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c") == 0 && line == 25 && column == -1);
    CHECK(SUCCEEDED(StringCchCopyW(path, ARRAYSIZE(path), L"C:\\folder\\name.c:42+1")));
    CHECK(!SplitFilePathLineColNum(path, &line, &column));
    CHECK(wcscmp(path, L"C:\\folder\\name.c:42+1") == 0);

    WCHAR first[128];
    WCHAR rest[128];
    CHECK(ExtractFirstArgument(L" \"quoted file.txt\"  --next value", first, rest, ARRAYSIZE(first)));
    CHECK(wcscmp(first, L"quoted file.txt") == 0 && wcscmp(rest, L"--next value") == 0);
    CHECK(!ExtractFirstArgument(L"", first, rest, ARRAYSIZE(first)));
    WCHAR inPlace[128] = L"\\\"\" --next";
    CHECK(ExtractFirstArgument(inPlace + 1, inPlace + 1, rest, ARRAYSIZE(inPlace) - 1));
    CHECK(inPlace[0] == L'\\' && inPlace[1] == L'\0' && wcscmp(rest, L"--next") == 0);

    WCHAR escaped[128];
    CHECK(SlashCtrlW(escaped, ARRAYSIZE(escaped), L"a\nb\tc") == 7);
    CHECK(wcscmp(escaped, L"a\\nb\\tc") == 0);
    CHECK(UnSlashCtrlW(escaped) == 5 && wcscmp(escaped, L"a\nb\tc") == 0);
    WCHAR text[32] = L"oneXXtwoXX";
    CHECK(StrCutIW(text, L"xx") == text && wcscmp(text, L"onetwo") == 0);

    LPWSTR replaced = StrReplaceAll(L"alpha beta alpha", L"alpha", L"x");
    CHECK(replaced && wcscmp(replaced, L"x beta x") == 0);
    FreeMem(replaced);
    replaced = StrReplaceAll(L"unchanged", L"missing", L"x");
    CHECK(replaced && wcscmp(replaced, L"unchanged") == 0);
    FreeMem(replaced);
    CHECK(StrReplaceAll(L"unchanged", L"", L"x") == NULL);

    WCHAR exePath[MAX_PATH];
    CHECK(GetModuleFileNameW(NULL, exePath, ARRAYSIZE(exePath)) > 0);
    HPATHL currentFile = Path_Allocate(exePath);
    CHECK(TestSetCurrentFile(exePath));
    HPATHL workingDirectory = Path_Copy(currentFile);
    CHECK(TestRemoveFileSpec(workingDirectory));
    CHECK(TestSetWorkingDirectory(Path_Get(workingDirectory)));
    HPATHL resolved = Path_Allocate(NULL);
    char selectedPath[MAX_PATH * 4 + 8];
    CHECK(WideCharToMultiByte(CP_UTF8, 0, exePath, -1, selectedPath, ARRAYSIZE(selectedPath), NULL, NULL) > 0);
    CHECK(SUCCEEDED(StringCchCatA(selectedPath, ARRAYSIZE(selectedPath), ":42")));
    document = selectedPath;
    documentLength = selectionEnd = (DocPos)strlen(selectedPath);
    selectionStart = 0;
    int selectedLine = -1;
    bool selectedIsDir = true;
    HPATHL selected = TestResolveSelectionForOpen(&selectedLine, &selectedIsDir);
    CHECK(selected && selectedLine == 42 && !selectedIsDir);
    CHECK(TestComparePaths(selected, currentFile, Path_Get(workingDirectory), true) == 0);
    Path_Release(selected);
    failRange = true;
    CHECK(!TestResolveSelectionForOpen(&selectedLine, &selectedIsDir));
    CHECK(selectedLine == -1 && reportedErrors == 1 && reportedError == ERROR_INVALID_DATA);
    failRange = false;
    reportedErrors = 0;
#if SELECTION_PATH_TEXT
    CHECK(NewFaultsReportOnce(RunSelectionForOpen));
#else
    failHeapSize = 1;
    CHECK(!TestResolveSelectionForOpen(&selectedLine, &selectedIsDir));
    CHECK(!failHeapSize && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#endif
    reportedErrors = 0;
    bool isDir = true;
    CHECK(ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    isDir = true;
    CHECK(ResolveSelectionToPath(PathFindFileNameW(Path_Get(currentFile)), resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    WCHAR wrapped[MAX_PATH + 16];
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L" \t\"%s\"\t ", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L"\v'<%s>'\f", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    WCHAR url[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlLength = ARRAYSIZE(url);
    CHECK(SUCCEEDED(UrlCreateFromPathW(exePath, url, &urlLength, 0)));
    isDir = true;
    CHECK(ResolveSelectionToPath(url, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    WCHAR longUrl[INTERNET_MAX_URL_LENGTH + 32];
    CHECK(SUCCEEDED(StringCchCopyW(longUrl, ARRAYSIZE(longUrl), L"file:///")));
    for (size_t i = 8; i < ARRAYSIZE(longUrl) - 1; ++i) longUrl[i] = L'a';
    longUrl[ARRAYSIZE(longUrl) - 1] = L'\0';
    WCHAR urlPath[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlPathLength = ARRAYSIZE(urlPath);
    CHECK(FAILED(PathCreateFromUrlW(longUrl, urlPath, &urlPathLength, 0)));
    HPATHL fallback = Path_Allocate(NULL);
    CHECK(!ResolveSelectionToPath(longUrl + 8, fallback, NULL));
    CHECK(!ResolveSelectionToPath(longUrl, resolved, NULL));
    CHECK(TestComparePaths(resolved, fallback, Path_Get(workingDirectory), true) == 0);
    Path_Release(fallback);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", exePath));
    CHECK(ResolveSelectionToPath(L"%NP3_HELPERS_TEST_EXE_PATH%", resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", NULL));
    CHECK(TestSetWorkingDirectory(L"C:\\different-working-directory"));
    HPATHL documentAnchor = Path_Copy(currentFile);
    CHECK(TestRemoveFileSpec(documentAnchor) && Path_Append(documentAnchor, L"relative.txt"));
    CHECK(Path_Reset(resolved, L"relative.txt") > 0);
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(TestComparePaths(resolved, documentAnchor, NULL, false) == 0);
    CHECK(TestSetCurrentFile(NULL));
    CHECK(Path_Reset(resolved, L"relative.txt") > 0);
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(Path_Get(resolved), L"C:\\different-working-directory\\relative.txt") == 0);
    CHECK(TestSetCurrentFile(Path_Get(currentFile)));
    CHECK(TestSetWorkingDirectory(Path_Get(workingDirectory)));
    Path_Release(documentAnchor);
    struct DirectoryViewCase { LPCWSTR input; LPCWSTR expected; } const directoryCases[] = {
        { L"", L"" },
        { L"filename.txt", L"filename.txt" },
        { L"C:\\", L"C:\\" },
        { L"C:\\file.txt", L"C:\\" },
        { L"\\\\?\\C:\\file.txt", L"\\\\?\\C:\\" },
        { L"C:\\folder\\file.txt", L"C:\\folder" },
        { L"C:\\folder\\", L"C:\\folder" },
        { L"folder\\/file.txt", L"folder\\" },
        { L"folder \\file.txt", L"folder" },
        { L"\\\\server\\share\\folder\\file.txt", L"\\\\server\\share\\folder" }
    };
    for (size_t i = 0; i < ARRAYSIZE(directoryCases); ++i) {
        HPATHL directoryPath = Path_Allocate(directoryCases[i].input);
        CHECK(directoryPath && TestDirectoryView(directoryPath, directoryCases[i].expected));
        Path_Release(directoryPath);
    }
    HPATHL alias = Path_Allocate(L"C:\\a-long-document-directory\\file.txt");
    CHECK(TestSetCurrentFile(Path_Get(alias)));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(Path_Get(alias), L"C:\\a-long-document-directory\\file.txt") == 0);
    CHECK(Path_Reset(alias, L"folder\\file.txt") > 0 && TestSetCurrentFile(Path_Get(alias)));
    HPATHL legacyAlias = Path_Copy(alias);
    HPATHL legacyAnchor = Path_Copy(alias);
    CHECK(TestRemoveFileSpec(legacyAnchor) && TestCanonicalizeEx(legacyAlias, Path_Get(legacyAnchor)));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(Path_Get(alias), Path_Get(legacyAlias)) == 0);
    Path_Release(legacyAlias);
    Path_Release(legacyAnchor);
    CHECK(Path_Reset(alias, L"\\file.txt") > 0 && TestSetCurrentFile(Path_Get(alias)));
    CHECK(TestSetWorkingDirectory(L"C:\\fallback"));
    CHECK(Path_Reset(resolved, L"relative.txt") > 0);
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(Path_Get(resolved), L"C:\\fallback\\relative.txt") == 0);
    CHECK(TestSetWorkingDirectory(Path_Get(workingDirectory)));
    CHECK(Path_Reset(alias, L"C:\\a-long-document-directory\\file.txt") > 0 && TestSetCurrentFile(Path_Get(alias)));
    CHECK(Path_Reset(resolved, L"relative.txt") > 0);
    reportedErrors = 0;
    TestFailNextNew();
    CHECK(!Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(Path_Get(resolved), L"relative.txt") == 0);
    reportedErrors = 0;
    TestFailNextNew();
    CHECK(!ResolveSelectionToPath(L"x", resolved, &isDir));
    CHECK(!isDir && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(Path_Get(resolved), L"x") == 0);
    bool prepared = false;
    reportedErrors = 0;
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && prepared && reportedErrors == 0);
    TestFailNextNew();
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && !prepared);
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    reportedErrors = 0;
#if HYPERLINK_PATH_TEXT
    CHECK(NewFaultsReportOnce(RunHyperlinkPreparation));
#else
    failHeapSize = 1;
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && !prepared);
    CHECK(!failHeapSize && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#endif
    CHECK(Path_Reset(alias, L"C:\\d\\file.txt") > 0 && TestSetCurrentFile(Path_Get(alias)));
    CHECK(NewFaultsReportOnce(RunDocAnchor));
    Path_Release(alias);
    CHECK(TestSetCurrentFile(NULL));
    CHECK(ResolveSelectionToPath(PathFindFileNameW(Path_Get(currentFile)), resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, Path_Get(workingDirectory), true) == 0);
    CHECK(TestSetCurrentFile(Path_Get(currentFile)));
    isDir = false;
    CHECK(ResolveSelectionToPath(Path_Get(workingDirectory), resolved, &isDir) && isDir);
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"np3-test-file-that-does-not-exist", resolved, &isDir));
    CHECK(!isDir && Path_IsNotEmpty(resolved));
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"", resolved, &isDir) && !isDir && Path_IsEmpty(resolved));
    Path_Reset(resolved, L"previous output");
    isDir = true;
    TestFailNextNew();
    CHECK(!ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!isDir && Path_IsEmpty(resolved));
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#if SELECTION_PATH_TEXT
    resolveToken = exePath;
    CHECK(NewFaultsReportOnce(RunResolveSelection));
#else
    failHeapSize = (wcslen(exePath) + 1) * sizeof(WCHAR);
    CHECK(!ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!failHeapSize && !isDir && Path_IsEmpty(resolved));
    CHECK(reportedErrors == 2 && reportedError == ERROR_OUTOFMEMORY);
#endif
    Path_Release(resolved);
    Path_Release(workingDirectory);
    Path_Release(currentFile);
    CHECK(TestSetCurrentFile(NULL));

#if defined(BACKGROUND_WORKER)
    CHECK(TestBackgroundWorker() == 0);
#endif

    if (failures) return 1;
    puts("Helpers C-caller tests passed.");
    return 0;
}
