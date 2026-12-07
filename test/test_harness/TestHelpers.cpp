#include <stdio.h>
#include <stdlib.h>
#if defined(BACKGROUND_WORKER)
#include <setjmp.h>
#endif
#include <wchar.h>
#include <shlwapi.h>
#include <wininet.h>
#include <process.h>
#include <new>
#include <stdexcept>
#include "Helpers.h"
#include "PathLib.h"

GLOBALS_T Globals;
bool TestSetCurrentFile(LPCWSTR text);
bool TestSetWorkingDirectory(LPCWSTR text);
HANDLE g_hndlScintilla = nullptr;
void TestFailNextNew(void);
void TestFailNewAt(int at);
bool TestNewFailed(void);
#if defined(BACKGROUND_WORKER)
int TestBackgroundWorker(void);
#endif
bool TestExtractSelection(WCHAR* output, size_t capacity);
bool TestResolveSelectionForOpen(WCHAR* output, size_t capacity, int* line, bool* isDir);
bool TestResolveSelectionToPath(LPCWSTR token, WCHAR* output, size_t capacity, bool* isDir);
#define ResolveSelectionToPath(token, output, isDir) TestResolveSelectionToPath((token), (output), ARRAYSIZE(output), (isDir))
bool TestDirectoryView(LPCWSTR path, LPCWSTR expected);
bool TestRemoveFileSpec(WCHAR* path, size_t capacity);
bool TestCanonicalizeEx(WCHAR* path, size_t capacity, LPCWSTR base);
int TestComparePaths(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize);
bool TestHyperlinkPathPreparation(LPCWSTR path, bool* prepared);
bool TestCanonicalizeWithDocAnchor(WCHAR* path, size_t capacity);
#define Path_CanonicalizeWithDocAnchor(path) TestCanonicalizeWithDocAnchor((path), ARRAYSIZE(path))

#define UNEXPECTED() do { fprintf(stderr, "Unexpected application stub: %s\n", __func__); abort(); } while (0)
static bool allowPathDiagnostics;
void WINAPI TestOutputDebugStringW(LPCWSTR message) { (void)message; if (!allowPathDiagnostics) UNEXPECTED(); }
static int reportedErrors;
static DWORD reportedError;
static DWORD queryError;
DWORD TestQueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    if (queryError) { *data = {}; return queryError; }
    return Path_QueryAttributesPath(path, data);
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
extern "C" LRESULT WINAPI Scintilla_DirectFunction(HANDLE handle, UINT message, WPARAM wparam, LPARAM lparam)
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

// FatalTerminateHandler runs in a child process; its message selects the exit code.
static LPCWSTR fatalText;
int WINAPI TestMessageBoxW(HWND, LPCWSTR text, LPCWSTR caption, UINT type)
{
    fatalText = (wcscmp(caption, L"Notepad3") == 0 && (type & MB_ICONERROR)) ? text : nullptr;
    return IDOK;
}
VOID WINAPI TestRaiseFailFastException(PEXCEPTION_RECORD, PCONTEXT, DWORD)
{
    UINT code = 1;
    if (fatalText && wcsstr(fatalText, L"out of memory")) { code = 42; }
    else if (fatalText && wcsstr(fatalText, L"internal error")) { code = 43; }
    ExitProcess(code);
}
// Conditional, so the optimizer cannot treat the code after a call as unreachable.
static void ThrowOutOfMemory() { if (GetCurrentProcessId()) { throw std::bad_alloc(); } }
static void ThrowLengthError() { if (GetCurrentProcessId()) { throw std::length_error("fatal"); } }
static void CallNoexcept(void (*call)()) noexcept { call(); }
static unsigned int WINAPI FatalWorker(LPVOID) noexcept
{
    std::set_terminate(FatalTerminateHandler);
    CallNoexcept(ThrowOutOfMemory);
    return 0;
}
static int RunFatalMode(LPCWSTR mode)
{
    if (wcscmp(mode, L"thread") == 0) {
        HANDLE const thread = reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, FatalWorker, NULL, 0, NULL));
        if (thread) { WaitForSingleObject(thread, INFINITE); }
        return 2;
    }
    std::set_terminate(FatalTerminateHandler);
    if (wcscmp(mode, L"oom") == 0) { CallNoexcept(ThrowOutOfMemory); }
    if (wcscmp(mode, L"length") == 0) { CallNoexcept(ThrowLengthError); }
    if (wcscmp(mode, L"direct") == 0) { std::terminate(); }
    return 3;
}
static DWORD RunFatalChild(LPCWSTR mode)
{
    WCHAR module[MAX_PATH];
    WCHAR command[MAX_PATH + 32];
    if (!GetModuleFileNameW(NULL, module, ARRAYSIZE(module)) ||
        FAILED(StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" --fatal %s", module, mode))) {
        return 0;
    }
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(module, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) { return 0; }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}
#define SET_PATH(buffer, text) CHECK(SUCCEEDED(StringCchCopyW((buffer), ARRAYSIZE(buffer), (text))))
static WCHAR resolved[PATHLONG_MAX_CCH];
static WCHAR fallback[PATHLONG_MAX_CCH];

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

static bool RunSelectionForOpen(void)
{
    WCHAR selected[MAX_PATH];
    int line = -1;
    bool isDir = true;
    return TestResolveSelectionForOpen(selected, ARRAYSIZE(selected), &line, &isDir);
}

static LPCWSTR resolveToken;
static bool RunResolveSelection(void)
{
    WCHAR path[MAX_PATH];
    bool isDir = true;
    bool const ok = ResolveSelectionToPath(resolveToken, path, &isDir);
    CHECK(ok || !isDir);
    return ok;
}

static bool RunHyperlinkPreparation(void)
{
    bool prepared = false;
    return TestHyperlinkPathPreparation(L"file.txt", &prepared) && prepared;
}

static bool RunDocAnchor(void)
{
    WCHAR path[MAX_PATH] = L"relative.txt";
    bool const ok = Path_CanonicalizeWithDocAnchor(path);
    CHECK(ok || wcscmp(path, L"relative.txt") == 0);
    return ok;
}

int main(void)
{
    int argc = 0;
    LPWSTR* const argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc == 3 && wcscmp(argv[1], L"--fatal") == 0) {
        return RunFatalMode(argv[2]);
    }
    LocalFree(argv);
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
    WCHAR cutTail[] = { L'a', L'X', L'X', L'b', L'\0', L'S', L'T' };
    CHECK(wcscmp(StrCutIW(cutTail, L"xx"), L"ab") == 0);
    CHECK(cutTail[3] != L'S'); // nothing is read past the original terminator

    WCHAR exePath[MAX_PATH];
    CHECK(GetModuleFileNameW(NULL, exePath, ARRAYSIZE(exePath)) > 0);
    LPCWSTR const currentFile = exePath;
    CHECK(TestSetCurrentFile(exePath));
    WCHAR workingDirectory[MAX_PATH];
    SET_PATH(workingDirectory, currentFile);
    CHECK(TestRemoveFileSpec(workingDirectory, ARRAYSIZE(workingDirectory)));
    CHECK(TestSetWorkingDirectory(workingDirectory));
    char selectedPath[MAX_PATH * 4 + 8];
    CHECK(WideCharToMultiByte(CP_UTF8, 0, exePath, -1, selectedPath, ARRAYSIZE(selectedPath), NULL, NULL) > 0);
    CHECK(SUCCEEDED(StringCchCatA(selectedPath, ARRAYSIZE(selectedPath), ":42")));
    document = selectedPath;
    documentLength = selectionEnd = (DocPos)strlen(selectedPath);
    selectionStart = 0;
    int selectedLine = -1;
    bool selectedIsDir = true;
    WCHAR selected[MAX_PATH];
    CHECK(TestResolveSelectionForOpen(selected, ARRAYSIZE(selected), &selectedLine, &selectedIsDir));
    CHECK(selectedLine == 42 && !selectedIsDir);
    CHECK(TestComparePaths(selected, currentFile, workingDirectory, true) == 0);
    failRange = true;
    CHECK(!TestResolveSelectionForOpen(selected, ARRAYSIZE(selected), &selectedLine, &selectedIsDir));
    CHECK(selectedLine == -1 && reportedErrors == 1 && reportedError == ERROR_INVALID_DATA);
    failRange = false;
    reportedErrors = 0;
    CHECK(NewFaultsReportOnce(RunSelectionForOpen));
    reportedErrors = 0;
    bool isDir = true;
    CHECK(ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    isDir = true;
    CHECK(ResolveSelectionToPath(PathFindFileNameW(currentFile), resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR wrapped[MAX_PATH + 16];
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L" \t\"%s\"\t ", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(SUCCEEDED(StringCchPrintfW(wrapped, ARRAYSIZE(wrapped), L"\v'<%s>'\f", exePath)));
    CHECK(ResolveSelectionToPath(wrapped, resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR url[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlLength = ARRAYSIZE(url);
    CHECK(SUCCEEDED(UrlCreateFromPathW(exePath, url, &urlLength, 0)));
    isDir = true;
    CHECK(ResolveSelectionToPath(url, resolved, &isDir));
    CHECK(!isDir && TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    WCHAR longUrl[INTERNET_MAX_URL_LENGTH + 32];
    CHECK(SUCCEEDED(StringCchCopyW(longUrl, ARRAYSIZE(longUrl), L"file:///")));
    for (size_t i = 8; i < ARRAYSIZE(longUrl) - 1; ++i) longUrl[i] = L'a';
    longUrl[ARRAYSIZE(longUrl) - 1] = L'\0';
    WCHAR urlPath[INTERNET_MAX_URL_LENGTH + 1];
    DWORD urlPathLength = ARRAYSIZE(urlPath);
    CHECK(FAILED(PathCreateFromUrlW(longUrl, urlPath, &urlPathLength, 0)));
    CHECK(!ResolveSelectionToPath(longUrl + 8, fallback, NULL));
    CHECK(!ResolveSelectionToPath(longUrl, resolved, NULL));
    CHECK(TestComparePaths(resolved, fallback, workingDirectory, true) == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", exePath));
    CHECK(ResolveSelectionToPath(L"%NP3_HELPERS_TEST_EXE_PATH%", resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(SetEnvironmentVariableW(L"NP3_HELPERS_TEST_EXE_PATH", NULL));
    CHECK(TestSetWorkingDirectory(L"C:\\different-working-directory"));
    WCHAR documentAnchor[MAX_PATH];
    SET_PATH(documentAnchor, currentFile);
    CHECK(TestRemoveFileSpec(documentAnchor, ARRAYSIZE(documentAnchor)));
    CHECK(SUCCEEDED(StringCchCatW(documentAnchor, ARRAYSIZE(documentAnchor), L"\\relative.txt")));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(TestComparePaths(resolved, documentAnchor, NULL, false) == 0);
    CHECK(TestSetCurrentFile(NULL));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(resolved, L"C:\\different-working-directory\\relative.txt") == 0);
    CHECK(TestSetCurrentFile(currentFile));
    CHECK(TestSetWorkingDirectory(workingDirectory));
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
        CHECK(TestDirectoryView(directoryCases[i].input, directoryCases[i].expected));
    }
    WCHAR alias[MAX_PATH] = L"C:\\a-long-document-directory\\file.txt";
    CHECK(TestSetCurrentFile(alias));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(alias, L"C:\\a-long-document-directory\\file.txt") == 0);
    SET_PATH(alias, L"folder\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    WCHAR legacyAlias[MAX_PATH];
    WCHAR legacyAnchor[MAX_PATH];
    SET_PATH(legacyAlias, alias);
    SET_PATH(legacyAnchor, alias);
    CHECK(TestRemoveFileSpec(legacyAnchor, ARRAYSIZE(legacyAnchor)));
    CHECK(TestCanonicalizeEx(legacyAlias, ARRAYSIZE(legacyAlias), legacyAnchor));
    CHECK(Path_CanonicalizeWithDocAnchor(alias));
    CHECK(wcscmp(alias, legacyAlias) == 0);
    SET_PATH(alias, L"\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    CHECK(TestSetWorkingDirectory(L"C:\\fallback"));
    SET_PATH(resolved, L"relative.txt");
    CHECK(Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(wcscmp(resolved, L"C:\\fallback\\relative.txt") == 0);
    CHECK(TestSetWorkingDirectory(workingDirectory));
    SET_PATH(alias, L"C:\\a-long-document-directory\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    SET_PATH(resolved, L"relative.txt");
    reportedErrors = 0;
    TestFailNextNew();
    CHECK(!Path_CanonicalizeWithDocAnchor(resolved));
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(resolved, L"relative.txt") == 0);
    reportedErrors = 0;
    TestFailNextNew();
    CHECK(!ResolveSelectionToPath(L"x", resolved, &isDir));
    CHECK(!isDir && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    CHECK(wcscmp(resolved, L"x") == 0);
    bool prepared = false;
    reportedErrors = 0;
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && prepared && reportedErrors == 0);
    TestFailNextNew();
    CHECK(TestHyperlinkPathPreparation(L"file.txt", &prepared) && !prepared);
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    reportedErrors = 0;
    CHECK(NewFaultsReportOnce(RunHyperlinkPreparation));
    SET_PATH(alias, L"C:\\d\\file.txt");
    CHECK(TestSetCurrentFile(alias));
    CHECK(NewFaultsReportOnce(RunDocAnchor));
    CHECK(TestSetCurrentFile(NULL));
    CHECK(ResolveSelectionToPath(PathFindFileNameW(currentFile), resolved, NULL));
    CHECK(TestComparePaths(resolved, currentFile, workingDirectory, true) == 0);
    CHECK(TestSetCurrentFile(currentFile));
    isDir = false;
    CHECK(ResolveSelectionToPath(workingDirectory, resolved, &isDir) && isDir);
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"np3-test-file-that-does-not-exist", resolved, &isDir));
    CHECK(!isDir && resolved[0] != L'\0');
    isDir = true;
    CHECK(!ResolveSelectionToPath(L"", resolved, &isDir) && !isDir && resolved[0] == L'\0');
    SET_PATH(resolved, L"previous output");
    isDir = true;
    TestFailNextNew();
    CHECK(!ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(!isDir && resolved[0] == L'\0');
    CHECK(reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    // A failed query reports its error instead of reading as a missing path.
    queryError = ERROR_ACCESS_DENIED;
    CHECK(!ResolveSelectionToPath(exePath, resolved, &isDir));
    CHECK(reportedErrors == 2 && reportedError == ERROR_ACCESS_DENIED);
    queryError = 0;
    resolveToken = exePath;
    CHECK(NewFaultsReportOnce(RunResolveSelection));
    CHECK(TestSetCurrentFile(NULL));

#if defined(BACKGROUND_WORKER)
    CHECK(TestBackgroundWorker() == 0);
#endif

    // A bad_alloc reports out of memory; anything else, also no exception, an internal error.
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::bad_alloc())), L"out of memory"));
    CHECK(wcsstr(FatalExceptionMessage(std::make_exception_ptr(std::length_error("x"))), L"internal error"));
    CHECK(wcsstr(FatalExceptionMessage(nullptr), L"internal error"));
    // An exception leaving a noexcept function reaches the handler, also on a thread that installed it.
    CHECK(RunFatalChild(L"oom") == 42);
    CHECK(RunFatalChild(L"length") == 43);
    CHECK(RunFatalChild(L"direct") == 43);
    CHECK(RunFatalChild(L"thread") == 42);

    if (failures) return 1;
    puts("Helpers C-caller tests passed.");
    return 0;
}
