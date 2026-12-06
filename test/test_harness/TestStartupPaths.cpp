#include <windows.h>
#include <shlwapi.h>
#include <cassert>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <vector>
#include "..\..\src\Helpers.h"
#include "..\..\src\PathLib.h"
#include "..\..\src\Encoding.h"
#include "..\..\src\Config\Config.h"
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
CONSTANTS_T const Constants{};

static bool failNew;
static int failNewAt;
static bool failLength;
static int failLengthAt;
void* operator new(size_t size) {
    if (failLength) { failLength = false; throw std::length_error("injected"); }
    if (failLengthAt && --failLengthAt == 0) throw std::length_error("injected");
    if (failNew) { failNew = false; throw std::bad_alloc(); }
    if (failNewAt && --failNewAt == 0) throw std::bad_alloc();
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }
static int diagnostics;
void DiagLog(const wchar_t*, ...) { ++diagnostics; }

static std::wstring commandLine;
static std::wstring recentFile;
static int mruReads;
static int failAppAllocAt;
static LPVOID TestAllocMem(size_t bytes, DWORD flags) {
    if (failAppAllocAt && --failAppAllocAt == 0) return nullptr;
    return HeapAlloc(Globals.hndlProcessHeap, flags | DEFAULT_ALLOC_FLAGS, bytes);
}
#define AllocMem TestAllocMem
static LPWSTR TestGetCommandLine() { return commandLine.data(); }
static int TestMruEnum(LPMRULIST, int, LPWSTR output, int capacity)
{
    if (!output || !capacity) return recentFile.empty() ? 0 : 1;
    ++mruReads;
    StringCchCopyW(output, capacity, recentFile.c_str());
    return static_cast<int>(wcslen(output));
}
#undef GetCommandLine
#define GetCommandLine TestGetCommandLine
#undef MRU_Enum
#define MRU_Enum TestMruEnum
static bool failNormalize;
static DWORD TestNormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative, bool resolveUNC)
{
    if (failNormalize) { failNormalize = false; return ERROR_OUTOFMEMORY; }
    return Path_NormalizeText(path, base, realPath, searchPathIfRelative, resolveUNC);
}
#define Path_NormalizeText TestNormalizeText

#define FILE_LIST_SIZE 32
static std::wstring s_argFilePath;
static std::wstring s_relaunchElevatedFile;
static std::wstring s_fileList[FILE_LIST_SIZE];
static int errors;
static DWORD lastError;
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; lastError = error; return error; }
#include "StartupParams.inc"
static DWORD ParseCmdLnOption(LPWSTR, LPWSTR, size_t);
static int s_cFileList;
static int s_cchiFileList;
static cpi_enc_t s_flagSetEncoding;

#include "RelaunchHelpers.inc"
#include "StartupHelpers.inc"
#include "StartupPaths.inc"

static bool s_IsThisAnElevatedRelaunch;
enum class InstanceLookupResult { Failed, NotFound, Found };
static int lookups;
static InstanceLookupResult FindOtherInstance(HWND*, LPCWSTR path) {
    if (*path) ++lookups;
    return InstanceLookupResult::NotFound;
}
static bool formatFails;
static int earlyMessages;
static WCHAR earlyMessage[512];
static DWORD WINAPI TestFormatMessage(DWORD, LPCVOID, DWORD, DWORD, LPWSTR output, DWORD size, va_list*) {
    if (formatFails) return 0;
    StringCchCopyW(output, size, L"localized system error");
    return 22;
}
static int WINAPI TestMessageBox(HWND, LPCWSTR message, LPCWSTR, UINT) {
    ++earlyMessages;
    StringCchCopyW(earlyMessage, COUNTOF(earlyMessage), message);
    return IDOK;
}
#undef FormatMessageW
#undef MessageBoxW
#define FormatMessageW TestFormatMessage
#define MessageBoxW TestMessageBox
#define SAPPNAME "Notepad3"
#define RELAUNCH_ELEVATED_BUF_ARG L"tmpfbuf="
static DWORD findIniError;
static DWORD testIniError;
static int findIniCalls, testIniCalls, oleUninits, comUninits;
static DWORD TestFindIniFile(bool*) { ++findIniCalls; return findIniError; }
static DWORD TestTestIniFile(bool*) { ++testIniCalls; return testIniError; }
static void TestOleUninitialize() { ++oleUninits; }
static void TestCoUninitialize() { ++comUninits; }
#define FindIniFile TestFindIniFile
#define TestIniFile TestTestIniFile
#define OleUninitialize TestOleUninitialize
#define CoUninitialize TestCoUninitialize
#include "StartupCallers.inc"
#undef FindIniFile
#undef TestIniFile
#undef OleUninitialize
#undef CoUninitialize
static DWORD ParseCmdLnOption(LPWSTR option, LPWSTR, size_t) { return TestElevatedOption(option); }

static bool failModuleLookup;
static bool failWorkingLookup;
static bool failWorkingAssignment;
static bool failWorkingLength;
static bool emptyWorking;
static int workingLookups;
static int setDirectoryCalls;
static WCHAR processDirectory[128];
static bool TestGetAppDirectoryText(std::wstring& output)
{
    if (failModuleLookup) { return false; }
    output = L"C:\\long-module-directory";
    return true;
}
#define Path_GetAppDirectoryText TestGetAppDirectoryText
static bool TestGetWorkingDirectoryText(std::wstring& output)
{
    ++workingLookups;
    if (failWorkingLength) { failLength = true; }
    if (failWorkingAssignment) { failNew = true; }
    if (failWorkingLookup) { return false; }
    if (!emptyWorking) { output = L"D:\\long-working-directory"; }
    return true;
}
#define Path_GetCurrentDirectoryText TestGetWorkingDirectoryText
static BOOL WINAPI TestSetCurrentDirectory(LPCWSTR path)
{
    ++setDirectoryCalls;
    StringCchCopyW(processDirectory, COUNTOF(processDirectory), path);
    return TRUE;
}
#define SetCurrentDirectoryW TestSetCurrentDirectory
#include "StartupDirectories.inc"
#undef Path_GetAppDirectory
#undef Path_GetAppDirectoryText
#undef Path_GetCurrentDirectory
#undef Path_GetCurrentDirectoryText
#undef SetCurrentDirectoryW

WININFO g_IniWinInfo{};
static std::vector<std::wstring> launched;
static BOOL TestCreateProcess(LPCWSTR, LPWSTR command, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
                              BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info) {
    launched.emplace_back(command);
    info->hProcess = reinterpret_cast<HANDLE>(1);
    info->hThread = reinterpret_cast<HANDLE>(2);
    return TRUE;
}
static DWORD TestWaitForSingleObject(HANDLE, DWORD) { return WAIT_OBJECT_0; }
static BOOL TestCloseHandle(HANDLE) { return TRUE; }
#undef CreateProcessW
#undef WaitForSingleObject
#undef CloseHandle
#define CreateProcessW TestCreateProcess
#define WaitForSingleObject TestWaitForSingleObject
#define CloseHandle TestCloseHandle
#include "StartupMulti.inc"

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

static void ResetArguments()
{
    for (int i = 0; i < s_cFileList; ++i) {
        s_fileList[i].clear();
    }
    s_cFileList = 0;
    Globals.CmdLnFlag_MultiFileArg = 0;
}

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    Paths.ModuleDirectory = L"previous-module-directory";
    Paths.WorkingDirectory = L"previous-working-directory";
    failModuleLookup = true;
    CHECK(TestDirectoryStart() == 1 && earlyMessages == 1 && workingLookups == 0 && setDirectoryCalls == 0);
    CHECK(Paths.ModuleDirectory == L"previous-module-directory" && Paths.WorkingDirectory == L"previous-working-directory");
    failModuleLookup = false;
    failWorkingLookup = true;
    CHECK(TestDirectoryStart() == 0 && setDirectoryCalls == 1);
    CHECK(wcscmp(processDirectory, L"C:\\long-module-directory") == 0);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == Paths.ModuleDirectory);
    failWorkingLookup = false;
    emptyWorking = true;
    CHECK(_InitializeStartupDirectories() == ERROR_SUCCESS && Paths.WorkingDirectory == Paths.ModuleDirectory);
    emptyWorking = false;
    CHECK(_InitializeStartupDirectories() == ERROR_SUCCESS);
    CHECK(Paths.WorkingDirectory == L"D:\\long-working-directory");
    failNew = true;
    CHECK(_InitializeStartupDirectories() == ERROR_OUTOFMEMORY && !failNew);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == L"D:\\long-working-directory");
    failLength = true;
    CHECK(_InitializeStartupDirectories() == ERROR_INSUFFICIENT_BUFFER && !failLength);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == L"D:\\long-working-directory");
    failWorkingAssignment = true;
    CHECK(_InitializeStartupDirectories() == ERROR_OUTOFMEMORY && !failNew);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == L"D:\\long-working-directory");
    failWorkingAssignment = false;
    failWorkingLength = true;
    CHECK(_InitializeStartupDirectories() == ERROR_INSUFFICIENT_BUFFER && !failLength);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == L"D:\\long-working-directory");
    failWorkingLength = false;
    failWorkingAssignment = true;
    failWorkingLookup = true;
    CHECK(_InitializeStartupDirectories() == ERROR_OUTOFMEMORY && !failNew);
    CHECK(Paths.ModuleDirectory == L"C:\\long-module-directory" && Paths.WorkingDirectory == L"D:\\long-working-directory");
    failWorkingLookup = false;
    failWorkingAssignment = false;
    earlyMessages = 0;
    Paths.WorkingDirectory = L"C:\\startup";
    Paths.ModuleDirectory = L"C:\\startup";
    CHECK(!Paths.WorkingDirectory.empty() && !Paths.ModuleDirectory.empty());

    commandLine = L"notepad3.exe \"C:\\some folder\\file.txt\"";
    ParseCommandLine();
    CHECK(s_argFilePath == L"\"C:\\some folder\\file.txt\"");
    CHECK(s_fileList[0] == L"\"C:\\some folder\\file.txt\"");
    CHECK(s_cFileList == 1);
    ResetArguments();

    commandLine = L"notepad3.exe\t-\t\"C:\\one folder\\one.txt\"\t\"C:\\two.txt\"";
    ParseCommandLine();
    CHECK(Globals.CmdLnFlag_MultiFileArg == 1 && s_cFileList == 2);
    CHECK(s_fileList[0] == L"\"C:\\one folder\\one.txt\"" && s_fileList[1] == L"C:\\two.txt");
    ResetArguments();

    commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\"";
    ParseCommandLine();
    CHECK(Globals.CmdLnFlag_MultiFileArg == 1 && s_cFileList == 2);
    CHECK(s_argFilePath == L"\"C:\\one.txt\" \"C:\\two.txt\"");
    CHECK(s_fileList[0] == L"C:\\one.txt" && s_fileList[1] == L"C:\\two.txt");
    ResetArguments();

    s_argFilePath.clear();
    recentFile = L"\"C:\\startup\\recent.txt\"";
    Settings.AutoLoadMRUFile = true;
    CHECK(CheckAutoLoadMostRecent());
    CHECK(s_argFilePath == L"C:\\startup\\recent.txt");
    CHECK(!CheckAutoLoadMostRecent());

    s_argFilePath.clear();
    int const oldDiagnostics = diagnostics;
    failNew = true;
    CHECK(!CheckAutoLoadMostRecent() && !failNew && s_argFilePath.empty());
    CHECK(diagnostics == oldDiagnostics + 1);
    for (int failure = 2;; ++failure) {
        int const before = diagnostics;
        failNewAt = failure;
        bool const loaded = CheckAutoLoadMostRecent();
        bool const reachedEnd = failNewAt != 0;
        failNewAt = 0;
        if (reachedEnd) {
            CHECK(loaded);
            s_argFilePath.clear();
            break;
        }
        CHECK(!loaded && s_argFilePath.empty() && diagnostics == before + 1);
    }
    recentFile.assign(PATHLONG_MAX_CCH, L'x');
    int const previousReads = mruReads;
    int const longDiagnostics = diagnostics;
    failNewAt = 3; // after the buffer and its growth
    CHECK(!CheckAutoLoadMostRecent() && s_argFilePath.empty());
    CHECK(!failNewAt && diagnostics == longDiagnostics + 1 && mruReads == previousReads + 2);
    recentFile = L"\"C:\\startup\\recent.txt\"";
    Globals.CmdLnFlag_SingleFileInstance = 1;
    CHECK(!CheckAutoLoadMostRecent() && s_argFilePath.empty());
    Globals.CmdLnFlag_SingleFileInstance = 0;

    s_argFilePath = L"previous";
    failNew = true;
    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_OUTOFMEMORY && !failNew);
    CHECK(s_argFilePath == L"previous");
    failLength = true;
    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_INSUFFICIENT_BUFFER && !failLength);
    CHECK(s_argFilePath == L"previous");
    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\long path\\file.txt");
    CHECK(_PrepareStartupArgument(L"\\folder\\file.txt") == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\folder\\file.txt");
    failNew = true;
    CHECK(_PrepareStartupArgument(L"\\a-directory-long-enough-to-allocate\\file.txt") == ERROR_OUTOFMEMORY && !failNew);
    CHECK(s_argFilePath == L"C:\\folder\\file.txt");
    failLength = true;
    CHECK(_PrepareStartupArgument(L"\\a-directory-long-enough-to-allocate\\file.txt") == ERROR_OUTOFMEMORY && !failLength);
    CHECK(s_argFilePath == L"C:\\folder\\file.txt");
    failNewAt = 2;
    CHECK(_PrepareStartupArgument(L"\\a-directory-long-enough-to-allocate\\file.txt") == ERROR_OUTOFMEMORY && !failNewAt);
    CHECK(s_argFilePath == L"C:\\folder\\file.txt");
    for (LPCWSTR input : { L"relative\\file.txt", L"C:relative.txt", L"\\\\server\\share",
                           L"\\\\server\\share\\file.txt", L"\\\\?\\C:\\long\\file.txt",
                           L"\\\\?\\UNC\\server\\share\\file.txt", L"\\\\.\\UNC\\server\\share\\file.txt",
                           L"\"C:\\one.txt\" \"C:\\two.txt\"" }) {
        CHECK(_PrepareStartupArgument(input) == ERROR_SUCCESS);
        CHECK(s_argFilePath == input);
    }
    s_argFilePath = L"C:\\a-long-aliased-startup-argument.txt";
    CHECK(_PrepareStartupArgument(s_argFilePath.c_str()) == ERROR_SUCCESS);
    CHECK(s_argFilePath == L"C:\\a-long-aliased-startup-argument.txt");
    CHECK(_PrepareStartupArgument(L"C:\\long path\\file.txt") == ERROR_SUCCESS);

    s_relaunchElevatedFile = L"old";
    failNormalize = true;
    CHECK(_PrepareElevatedStartupPath(L"C:\\startup\\recovery.tmp") == ERROR_OUTOFMEMORY && !failNormalize);
    CHECK(s_relaunchElevatedFile == L"old");
    CHECK(_PrepareElevatedStartupPath(L"C:\\startup\\recovery.tmp") == ERROR_SUCCESS);
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");

    commandLine = L"notepad3.exe C:\\startup\\file.txt";
    failNormalize = true;
    CHECK(ParseCommandLine() == ERROR_OUTOFMEMORY && !failNormalize);
    CHECK(s_argFilePath == L"C:\\startup\\file.txt" && s_cFileList == 0);
    for (int failure = 1; failure <= 4; ++failure) {
        failNewAt = failure;
        CHECK(ParseCommandLine() == ERROR_OUTOFMEMORY && !failNewAt);
        CHECK(s_argFilePath.empty() && s_cFileList == 0);
    }
    for (int failure = 1; failure <= 4; ++failure) {
        failLengthAt = failure;
        CHECK(ParseCommandLine() == ERROR_INSUFFICIENT_BUFFER && !failLengthAt);
        CHECK(s_argFilePath.empty() && s_cFileList == 0);
    }
    commandLine = L"notepad3.exe - \"C:\\one.txt\" \"C:\\two.txt\"";
    failNewAt = 4;
    CHECK(ParseCommandLine() == ERROR_OUTOFMEMORY && !failNewAt);
    CHECK(Globals.CmdLnFlag_MultiFileArg == 1 && s_argFilePath.empty() && s_cFileList == 0);
    ResetArguments();
    commandLine = L"notepad3.exe C:\\startup\\file.txt";
    failNew = true;
    CHECK(TestEarlyParse() == 1 && earlyMessages == 1 && wcscmp(earlyMessage, L"localized system error") == 0);
    formatFails = true;
    failNew = true;
    CHECK(TestEarlyParse() == 1 && earlyMessages == 2 && wcscmp(earlyMessage, L"0x0000000E") == 0);
    formatFails = false;

    commandLine = L"notepad3.exe /tmpfbuf=C:\\startup\\recovery.tmp";
    failNormalize = true;
    CHECK(ParseCommandLine() == ERROR_OUTOFMEMORY && !failNormalize);
    CHECK(!s_IsThisAnElevatedRelaunch);
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_IsThisAnElevatedRelaunch);
    CHECK(s_relaunchElevatedFile == L"C:\\startup\\recovery.tmp");
    s_IsThisAnElevatedRelaunch = false;

    {
        size_t const len = 8192;
        std::vector<WCHAR> option(len), rest(len);
        std::wstring const longIni = L"C:\\" + std::wstring(4000, L'i') + L"\\Notepad3.ini";
        std::wstring const quotedLongIni = L"\"" + longIni + L"\" file.txt";
        auto const runIniOption = [&](LPCWSTR name, LPCWSTR arguments) {
            StringCchCopyW(option.data(), len, name);
            StringCchCopyW(rest.data(), len, arguments);
            return TestIniFileOption(option.data(), rest.data(), len);
        };
        Paths.IniFile = L"previous.ini";
        CHECK(runIniOption(L"f0", L"") == ERROR_SUCCESS && Globals.CmdLnFlag_NoIniFile && Paths.IniFile.empty());
        CHECK(runIniOption(L"f", quotedLongIni.c_str()) == ERROR_SUCCESS && Paths.IniFile == L"\\\\?\\" + longIni);
        CHECK(!Globals.CmdLnFlag_NoIniFile);
        CHECK(wcscmp(rest.data(), L"file.txt") == 0);
        Paths.IniFile = L"previous.ini";
        failNormalize = true;
        CHECK(runIniOption(L"f", L"C:\\config\\Notepad3.ini") == ERROR_OUTOFMEMORY && !failNormalize);
        CHECK(Paths.IniFile == L"previous.ini");
        int storeFailures = 0;
        for (int failure = 1; failure <= 32; ++failure) {
            Paths.IniFile = std::wstring(L"previous.ini"); // drop capacity so storing must allocate
            failNewAt = failure;
            DWORD const error = runIniOption(L"f", L"C:\\config\\Notepad3.ini");
            failNewAt = 0;
            CHECK(error == ERROR_SUCCESS || (error == ERROR_OUTOFMEMORY && Paths.IniFile == L"previous.ini"));
            if (error == ERROR_OUTOFMEMORY) { ++storeFailures; }
        }
        CHECK(storeFailures > 0);
        CHECK(runIniOption(L"f", L"C:\\config\\Notepad3.ini") == ERROR_SUCCESS && Paths.IniFile == L"C:\\config\\Notepad3.ini");

        int const beforeMessages = earlyMessages;
        findIniError = ERROR_OUTOFMEMORY;
        CHECK(TestIniStartup() == 1 && findIniCalls == 1 && testIniCalls == 0);
        CHECK(earlyMessages == beforeMessages + 1 && oleUninits == 1 && comUninits == 1);
        findIniError = ERROR_SUCCESS;
        testIniError = ERROR_INSUFFICIENT_BUFFER;
        CHECK(TestIniStartup() == 1 && findIniCalls == 2 && testIniCalls == 1);
        CHECK(earlyMessages == beforeMessages + 2 && oleUninits == 2 && comUninits == 2);
        testIniError = ERROR_SUCCESS;
        CHECK(TestIniStartup() == 0 && findIniCalls == 3 && testIniCalls == 2);
        CHECK(earlyMessages == beforeMessages + 2 && oleUninits == 2);
        Paths.IniFile.clear();
    }

    s_argFilePath = L"C:\\startup\\file.txt";
    Flags.bSingleFileInstance = true;
    int const oldErrors = errors;
    failNormalize = true;
    CHECK(TestStartupNormalize(true) && !failNormalize && errors == oldErrors + 1 && lastError == ERROR_OUTOFMEMORY);
    CHECK(s_argFilePath == L"C:\\startup\\file.txt" && lookups == 0);
    int const beforeMruError = diagnostics;
    failNormalize = true;
    CHECK(!TestStartupNormalize(false) && !failNormalize && s_argFilePath.empty());
    CHECK(diagnostics == beforeMruError + 1 && errors == oldErrors + 1 && lookups == 0);
    s_argFilePath = L"C:\\startup\\file.txt";
    CHECK(!TestStartupNormalize(true) && lookups == 1);

    s_argFilePath.clear();

    failAppAllocAt = 1;
    CHECK(!_AllocateStartupParams(sizeof(np3params), true) && !failAppAllocAt && errors == oldErrors + 2);
    int const beforeMruHandoff = diagnostics;
    failAppAllocAt = 1;
    CHECK(!_AllocateStartupParams(sizeof(np3params), false) && !failAppAllocAt && diagnostics == beforeMruHandoff + 1);
    LPnp3params const params = _AllocateStartupParams(sizeof(np3params), true);
    CHECK(params && !params->flagFileSpecified && !params->wchData);
    FreeMem(params);
    int const handoffErrors = errors;
    failAppAllocAt = 1;
    CHECK(TestHandoffWithoutFile(true) && !failAppAllocAt && errors == handoffErrors + 1);
    WCHAR handedOff[128]{};
    s_argFilePath = L"\"C:\\startup\\some file.txt\"";
    failAppAllocAt = 1;
    CHECK(TestHandoffWithFile(true, handedOff, COUNTOF(handedOff)) && !failAppAllocAt && errors == handoffErrors + 2);
    CHECK(!TestHandoffWithFile(true, handedOff, COUNTOF(handedOff)));
    CHECK(wcscmp(handedOff, s_argFilePath.c_str()) == 0);

    commandLine = L"notepad3.exe - \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    Flags.MultiFileArg = true;
    int const originalFileListOffset = s_cchiFileList;
    for (int failure = 1; failure <= 2; ++failure) {
        failNewAt = failure;
        CHECK(RelaunchMultiInst() && !failNewAt && launched.empty() && errors == handoffErrors + 2 + failure);
        CHECK(s_cchiFileList == originalFileListOffset);
        CHECK(s_fileList[0] == L"\"C:\\some folder\\one.txt\"" && s_fileList[1] == L"C:\\two.txt");
    }
    failLength = true;
    CHECK(RelaunchMultiInst() && !failLength && launched.empty() && errors == handoffErrors + 5);
    CHECK(s_cchiFileList == originalFileListOffset);
    s_cchiFileList = -1;
    CHECK(RelaunchMultiInst() && launched.empty() && lastError == ERROR_INVALID_DATA);
    CHECK(s_fileList[0] == L"\"C:\\some folder\\one.txt\"" && s_fileList[1] == L"C:\\two.txt");
    s_cchiFileList = originalFileListOffset;
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    CHECK(launched[0].find(L"\"C:\\some folder\\one.txt\"") != std::wstring::npos);
    CHECK(launched[1].find(L"C:\\two.txt") != std::wstring::npos);
    CHECK(s_argFilePath.empty() && s_fileList[0].empty() && s_fileList[1].empty());
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = true;
    commandLine = L"notepad3.exe + \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        CHECK(launched[0] == L"notepad3.exe    /n - \"C:\\some folder\\one.txt\"");
        CHECK(launched[1] == L"notepad3.exe    /n - C:\\two.txt");
    }
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = false;
    commandLine = L"notepad3.exe \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(launched[0].c_str(), &argc);
        CHECK(argv && argc == 6);
        if (argv) {
            if (argc == 6) {
                CHECK(wcscmp(argv[1], L"-pos") == 0);
                CHECK(wcscmp(argv[3], L"/n") == 0 && wcscmp(argv[4], L"-") == 0);
                CHECK(wcscmp(argv[5], L"C:\\some folder\\one.txt") == 0);
            }
            LocalFree(argv);
        }
    }
    ResetArguments();

    launched.clear();
    Globals.CmdLnFlag_PosParam = true;
    commandLine = L"notepad3.exe \"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
    CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
    CHECK(RelaunchMultiInst() && launched.size() == 2);
    if (launched.size() == 2) {
        CHECK(launched[0] == L"notepad3.exe  /n - \"C:\\some folder\\one.txt\"");
        CHECK(launched[1] == L"notepad3.exe  /n - C:\\two.txt");
    }
    ResetArguments();

    for (LPCWSTR spacing : { L"  ", L"   ", L"\t  " }) {
        launched.clear();
        commandLine = std::wstring(L"notepad3.exe") + spacing + L"\"C:\\some folder\\one.txt\" \"C:\\two.txt\"";
        CHECK(ParseCommandLine() == ERROR_SUCCESS && s_cFileList == 2);
        CHECK(RelaunchMultiInst() && launched.size() == 2);
        if (launched.size() == 2) {
            int argc = 0;
            LPWSTR* argv = CommandLineToArgvW(launched[0].c_str(), &argc);
            CHECK(argv && argc == 4);
            if (argv) {
                if (argc == 4) {
                    CHECK(wcscmp(argv[1], L"/n") == 0 && wcscmp(argv[2], L"-") == 0);
                    CHECK(wcscmp(argv[3], L"C:\\some folder\\one.txt") == 0);
                }
                LocalFree(argv);
            }
        }
        ResetArguments();
    }
    std::printf("Startup path characterization: %d failures\n", failures);
    return failures ? 1 : 0;
}
