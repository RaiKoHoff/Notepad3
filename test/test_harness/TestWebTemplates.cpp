#include <windows.h>
#include <shlwapi.h>
#include <wininet.h>
#include <strsafe.h>
#include "..\..\language\common_res.h"
#include "..\..\src\TypeDefs.h"
extern "C" {
#include "..\..\src\DynStrg.h"
}
#include <cstdlib>
#include <algorithm>
#include <iostream>
#include <map>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "WebTemplateMode.inc"

static bool failNextNew = false;
static bool trackBrowserAllocation = false;
static void* browserAllocation = nullptr;
static size_t browserAllocationSize = 0;
void* operator new(size_t size) {
    if (failNextNew) {
        failNextNew = false;
        trackBrowserAllocation = false;
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) {
        if (trackBrowserAllocation) {
            browserAllocation = memory;
            browserAllocationSize = size;
            trackBrowserAllocation = false;
        }
        return memory;
    }
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

// Extracted settings and commands; INI, editor, paths, saves and launches are stubbed.
struct TestPath {
    std::wstring value;
    bool initialized = true;
};
constexpr size_t PATHLONG_MAX_CCH = 0x8000;
#define COUNTOF(value) _countof(value)

PATHS_T Paths{};
SETTINGS_T Settings{};
SETTINGS2_T Settings2{};
GLOBALS_T Globals{};
std::wstring selection;
struct TestSelectionRange {
    DocPos start;
    DocPos end;
};
std::string selectionDocument;
std::vector<TestSelectionRange> selectionRanges;
bool rectangularSelection = false;
bool multiSelectionAllocationFails = false;
std::wstring savedPath;
bool saveResult = true;
bool reloadDuringSave = false;
bool reloadDuringLaunch = false;
bool changePathDuringLaunch = false;
bool directoryAllocationFails = false;
bool fileExists = true;
bool launchResult = true;
HRESULT conversionError = S_OK;
HRESULT associationError = S_OK;
bool associationFailureOnRead = false;
bool zeroAssociationLength = false;
bool browserQueriesOnly = true;
int associationQueries = 0;
bool bufferGrowthFails = false;
bool browserBufferGrowthFails = false;
bool replacementFails = false;
bool browserArgumentReplacementFails = false;
bool browserArgumentsGrowthFails = false;
bool environmentExpansionFails = false;
bool environmentFailureOnRead = false;
bool environmentBufferGrowthFails = false;
bool encodingBufferGrowthFails = false;
bool selectionBufferGrowthFails = false;
int environmentRetriesRemaining = 0;
int environmentReadCalls = 0;
#if !WEB_TEMPLATE_STD_BROWSER
size_t writableCapacity = 0;
#endif
int oversizedBufferCalls = 0;
int conversionCalls = 0;
std::wstring defaultBrowserClass;
int saves = 0;
DWORD reportedError = 0;
int reportedErrors = 0;
LPCWSTR reportedContext = nullptr;
int pathsAllocated = 0;
int pathsReleased = 0;
bool failNewInstanceAllocation = false;
bool failNewInstanceWithoutFileAllocation = false;
bool mutatePathDuringPlacement = false;
bool failInstanceSnapshot = false;
bool failInstanceModuleLookup = false;
bool failInstanceModuleSnapshot = false;
bool mutateModuleDuringPlacement = false;
std::wstring instanceModule = L"C:\\Program Files\\Notepad3.exe";
int foregroundLocks = 0;
int foregroundRestores = 0;
int foregroundTimers = 0;
bool failUrlConversion = false;
HRESULT urlConversionError = E_FAIL;
bool enabled[CMD_WEBACTION3 + 1]{};
std::map<std::wstring, std::wstring> iniValues;
LPCWSTR failSettingKey = nullptr;
struct Launch {
    std::wstring file;
    std::wstring arguments;
    std::wstring directory;
    std::wstring className;
    ULONG mask;
    int show;
    bool nullDirectory;
};
std::vector<Launch> launches;

bool StrIsNotEmpty(LPCWSTR value) { return value && *value; }
bool StrIsEmpty(LPCWSTR value) { return !value || !*value; }
void StrgReset(std::wstring& value, LPCWSTR text) { value.assign(text); }
LPCWSTR StrgGet(const std::wstring& value) { return value.c_str(); }
#if !WEB_TEMPLATE_STD_BROWSER
LPWSTR TestStrgWriteAccessBuf(HSTRINGW value, size_t count) {
    LPWSTR buffer = browserBufferGrowthFails ? nullptr : StrgWriteAccessBuf(value, count);
    writableCapacity = buffer ? StrgGetAllocLength(value) : 0;
    return buffer;
}
#define StrgWriteAccessBuf TestStrgWriteAccessBuf
#endif
size_t TestStrgReplace(HSTRINGW value, LPCWSTR oldText, LPCWSTR newText) {
    if (replacementFails && wcscmp(oldText, L"${FILE_URL}") == 0) { return 0; }
    if (browserArgumentReplacementFails && wcscmp(oldText, URLPLACEHLDR) == 0) { return 0; }
    return StrgReplace(value, oldText, newText);
}
#define StrgReplace TestStrgReplace
DWORD TestExpandEnvironmentStringsW(LPCWSTR input, LPWSTR output, DWORD size) {
    if (environmentExpansionFails && (!environmentFailureOnRead || output)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return 0;
    }
    if (output) {
        ++environmentReadCalls;
        if (environmentRetriesRemaining > 0) {
            --environmentRetriesRemaining;
            return size + 8;
        }
    }
    DWORD const result = ExpandEnvironmentStringsW(input, output, size);
    if (WEB_TEMPLATE_STD_TARGET && !output && environmentBufferGrowthFails && result) { failNextNew = true; }
    if (output && encodingBufferGrowthFails && result && result <= size) { failNextNew = true; }
    if (WEB_TEMPLATE_STD_ARGS && output && browserArgumentsGrowthFails && result && result <= size) { failNextNew = true; }
    return result;
}
#define ExpandEnvironmentStringsW TestExpandEnvironmentStringsW
std::wstring& PathValue(HPATHL value) { return reinterpret_cast<TestPath*>(value)->value; }
LPCWSTR Path_Get(HPATHL value) { return value && reinterpret_cast<TestPath*>(value)->initialized ? PathValue(value).c_str() : nullptr; }
bool Path_IsEmpty(HPATHL value) { return !Path_Get(value) || PathValue(value).empty(); }
bool Path_IsNotEmpty(HPATHL value) { return !Path_IsEmpty(value); }
size_t Path_GetLength(HPATHL value) { return PathValue(value).size(); }
DWORD Path_GetFileAttributesPath(LPCWSTR) {
    if (bufferGrowthFails) { failNextNew = true; }
    return fileExists ? FILE_ATTRIBUTE_NORMAL : INVALID_FILE_ATTRIBUTES;
}
bool IsExistingFile(DWORD attributes) {
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}
HPATHL Path_Copy(HPATHL value) {
    LPCWSTR const text = Path_Get(value);
    return reinterpret_cast<HPATHL>(new TestPath{ text ? text : L"", text != nullptr });
}
void Path_Release(HPATHL value) { ++pathsReleased; delete reinterpret_cast<TestPath*>(value); }
void Path_RemoveFileSpec(HPATHL value) {
    if (!Path_Get(value) || PathValue(value).empty()) { return; }
    std::wstring& path = PathValue(value);
    const size_t at = path.find_last_of(L'\\');
    if (at != std::wstring::npos) { path.resize(at == 2 ? 3 : at); }
}
std::wstring_view Path_DirectoryView(HPATHL value) {
    LPCWSTR const text = Path_Get(value);
    if (!text) { return {}; }
    std::wstring_view path(text);
    size_t const separator = path.find_last_of(L'\\');
    if (separator != std::wstring_view::npos) {
        path = path.substr(0, separator == 2 ? 3 : separator);
    }
    if (directoryAllocationFails) { failNextNew = true; }
    return path;
}
std::wstring_view Path_DirectoryViewText(LPCWSTR text) {
    if (!text) { return {}; }
    std::wstring_view path(text);
    size_t const separator = path.find_last_of(L'\\');
    if (separator != std::wstring_view::npos) {
        path = path.substr(0, separator == 2 ? 3 : separator);
    }
    if (directoryAllocationFails) { failNextNew = true; }
    return path;
}
HPATHL Path_Allocate(LPCWSTR value) {
    ++pathsAllocated;
    return reinterpret_cast<HPATHL>(new TestPath{ value ? value : L"", value != nullptr });
}
void Path_GetModuleFilePath(HPATHL value) {
    PathValue(value) = L"C:\\Program Files\\Notepad3.exe";
    reinterpret_cast<TestPath*>(value)->initialized = true;
#if STD_INSTANCE_PATH
    if (failNewInstanceWithoutFileAllocation || failInstanceSnapshot) { failNextNew = true; }
#endif
}
#if STD_INSTANCE_MODULE
bool Path_GetModuleFilePathText(std::wstring& output) {
    if (failInstanceModuleLookup) { return false; }
    if (failInstanceModuleSnapshot) { throw std::bad_alloc(); }
    output = instanceModule;
    if (failNewInstanceWithoutFileAllocation || failInstanceSnapshot) { failNextNew = true; }
    return true;
}
#endif
int Path_Reset(HPATHL value, LPCWSTR text) {
    PathValue(value) = text ? text : L"";
    reinterpret_cast<TestPath*>(value)->initialized = true;
    if (failNewInstanceWithoutFileAllocation) { failNextNew = true; }
    return 1;
}
int CountRunningInstances() { return 2; }
WININFO GetMyWindowPlacement(HWND, MONITORINFO*, int, bool) {
    if (failNewInstanceAllocation) { failNextNew = true; }
    if (mutatePathDuringPlacement) { PathValue(Paths.CurrentFile)[0] = L'D'; }
    if (mutateModuleDuringPlacement) { instanceModule = L"D:\\changed\\Notepad3.exe"; }
    return { 10, 20, 800, 600, false, 100, 96 };
}
BOOL TestIsWindow(HWND) { return FALSE; }
size_t EditGetSelectedText(LPWSTR buffer, size_t count) {
    if (selection.size() >= count) { buffer[0] = L'\0'; return 0; }
    wcscpy_s(buffer, count, selection.c_str());
    if (WEB_TEMPLATE_STD_TARGET && selectionBufferGrowthFails) { failNextNew = true; }
    return selection.size() + 1;
}
#define Encoding_SciCP CP_UTF8
DocPosU SciCall_GetSelections() { return selectionRanges.empty() ? 1 : selectionRanges.size(); }
bool SciCall_IsSelectionRectangle() { return rectangularSelection; }
bool SciCall_IsSelectionEmpty() {
    return std::all_of(selectionRanges.begin(), selectionRanges.end(),
        [](const TestSelectionRange& range) { return range.start == range.end; });
}
DocPos SciCall_GetSelectionNStart(DocPosU n) { return selectionRanges[n].start; }
DocPos SciCall_GetSelectionNEnd(DocPosU n) { return selectionRanges[n].end; }
DocPos SciCall_GetSelectionNCaret(DocPosU n) { return selectionRanges[n].end; }
DocPos SciCall_GetSelectionNAnchor(DocPosU n) { return selectionRanges[n].start; }
DocPos SciCall_GetSelectionNCaretVirtualSpace(DocPosU) { return 0; }
DocPos SciCall_GetSelectionNAnchorVirtualSpace(DocPosU) { return 0; }
char* SciCall_GetRangePointer(DocPos start, DocPos) {
    if (multiSelectionAllocationFails || selectionBufferGrowthFails) { failNextNew = true; }
    return selectionDocument.data() + start;
}
bool FileSave(int) {
    ++saves;
    if (saveResult && !savedPath.empty()) { PathValue(Paths.CurrentFile) = savedPath; }
    if (reloadDuringSave) {
        Settings2.WebTemplate3.assign(256, L'x');
        Settings2.HyperlinkShellExURLWithApp.assign(256, L'y');
        Settings2.HyperlinkShellExURLCmdLnArgs.assign(256, L'z');
    }
    return saveResult;
}
DWORD InfoBoxLastError(LPCWSTR context, DWORD error) {
    ++reportedErrors;
    reportedContext = context;
    reportedError = error ? error : GetLastError();
    return reportedError;
}
BOOL TestShellExecuteExW(SHELLEXECUTEINFOW* info) {
    if (reloadDuringLaunch) { Settings2.HyperlinkShellExURLWithApp.assign(256, L'y'); }
    if (changePathDuringLaunch) { PathValue(Paths.CurrentFile).assign(256, L'x'); }
    launches.push_back({ info->lpFile, info->lpParameters ? info->lpParameters : L"",
                        info->lpDirectory ? info->lpDirectory : L"",
                        info->lpClass ? info->lpClass : L"", info->fMask, info->nShow, !info->lpDirectory });
    if (!launchResult) { SetLastError(ERROR_FILE_NOT_FOUND); }
    return launchResult;
}
#define ShellExecuteExW TestShellExecuteExW
HRESULT TestUrlCreateFromPathW(PCWSTR path, PWSTR url, DWORD* count, DWORD flags) {
    ++conversionCalls;
    const DWORD expected = static_cast<DWORD>(wcslen(path) * 3 + COUNTOF(L"file:///"));
    if (*count != expected) { ++oversizedBufferCalls; return E_OUTOFMEMORY; }
    HRESULT const result = FAILED(conversionError) ? conversionError : UrlCreateFromPathW(path, url, count, flags);
    if (WEB_TEMPLATE_STD_TARGET && replacementFails && SUCCEEDED(result)) { failNextNew = true; }
    return result;
}
#define UrlCreateFromPathW TestUrlCreateFromPathW
HRESULT TestAssocQueryStringW(ASSOCF flags, ASSOCSTR kind, LPCWSTR association,
                             LPCWSTR extra, LPWSTR output, DWORD* count) {
    ++associationQueries;
    browserQueriesOnly = browserQueriesOnly && (flags & ASSOCF_IS_PROTOCOL) != 0
        && kind == ASSOCSTR_PROGID && wcscmp(association, L"https") == 0 && !extra;
    if (FAILED(associationError) && (!associationFailureOnRead || output)) {
        if (output && *count >= 2) { output[0] = L'X'; output[1] = L'\0'; }
        return associationError;
    }
    const DWORD required = static_cast<DWORD>(defaultBrowserClass.size() + 1);
    if (!output) {
        *count = zeroAssociationLength ? 0 : required;
        browserAllocation = nullptr;
        browserAllocationSize = 0;
        trackBrowserAllocation = WEB_TEMPLATE_STD_BROWSER && *count > 16;
        if (WEB_TEMPLATE_STD_BROWSER && browserBufferGrowthFails) { failNextNew = true; }
        return S_FALSE;
    }
#if WEB_TEMPLATE_STD_BROWSER
    if (required > 16) {
        const uintptr_t start = reinterpret_cast<uintptr_t>(browserAllocation);
        const uintptr_t buffer = reinterpret_cast<uintptr_t>(output);
        if (!browserAllocation || buffer < start || buffer - start > browserAllocationSize ||
            *count > (browserAllocationSize - (buffer - start)) / sizeof(WCHAR)) {
            ++oversizedBufferCalls;
            return E_OUTOFMEMORY;
        }
    }
#else
    if (*count > writableCapacity) { ++oversizedBufferCalls; return E_OUTOFMEMORY; }
#endif
    if (*count < required) { *count = required; return E_POINTER; }
    if (*count != required) { ++oversizedBufferCalls; return E_OUTOFMEMORY; }
    wcscpy_s(output, *count, defaultBrowserClass.c_str());
    *count = required;
    return S_OK;
}
#define AssocQueryStringW TestAssocQueryStringW
void EnableCmd(HMENU menu, int id, bool state) {
    enabled[id] = state;
    EnableMenuItem(menu, id, MF_BYCOMMAND | (state ? MF_ENABLED : MF_GRAYED));
}
struct TestIni {
    LPCWSTR GetValue(LPCWSTR, LPCWSTR key, LPCWSTR fallback, bool*) const {
        const auto value = iniValues.find(key);
        if (failSettingKey && wcscmp(failSettingKey, key) == 0) {
            failSettingKey = nullptr;
            failNextNew = true;
        }
        return value == iniValues.end() ? fallback : value->second.c_str();
    }
};
TestIni s_INI, s_TMPINI;
#include "IniStringReaders.inc"
int settingsDiagnostics = 0;
void DiagLog(LPCWSTR, ...) { ++settingsDiagnostics; }
#include "AdvancedSettingAssignment.inc"

void LoadWebTemplateSettings() {
    LPCWSTR const IniSecSettings2 = L"Settings2";
    WCHAR pPathBuffer[PATHLONG_MAX_CCH]{};
#include "WebTemplateSettings.inc"
}
void LoadFileFilterSettings() {
    LPCWSTR const IniSecSettings2 = L"Settings2";
    WCHAR pPathBuffer[PATHLONG_MAX_CCH]{};
#include "FileFilterSettings.inc"
}

#include "WebTemplateHelpers.inc"

#define IsWindow TestIsWindow
#include "LaunchNewInstance.inc"
#undef IsWindow

#if WEB_TEMPLATE_SHARED_ARGS
#define PrepareTestBrowserArguments(url, arguments) _PrepareBrowserArguments(url, Settings2.HyperlinkShellExURLCmdLnArgs, arguments, L"WebTemplate")
#else
#define PrepareTestBrowserArguments(url, arguments) _PrepareWebTemplateArguments(url, arguments)
#endif

void RunAction(int iLoWParam = CMD_WEBACTION1) {
    bool const useSingleRange = selectionRanges.empty() && !selection.empty();
    if (useSingleRange) {
        int const wideLength = (int)selection.size();
        int const bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, selection.data(), wideLength, nullptr, 0, nullptr, nullptr);
        selectionDocument.resize(bytes);
        if (bytes) {
            WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, selection.data(), wideLength, selectionDocument.data(), bytes, nullptr, nullptr);
            selectionRanges.push_back({ 0, bytes });
        }
    }
    switch (iLoWParam) {
#include "WebTemplateCommands.inc"
    }
    if (useSingleRange) {
        selectionRanges.clear();
        selectionDocument.clear();
    }
}
void UpdateMenuOn(HMENU hmenu, bool se, bool mrs, bool bPosInSel, bool bIsHLink) {
#include "WebTemplateMenu.inc"
}
void UpdateMenu(bool se, bool mrs, bool bPosInSel, bool bIsHLink) {
    UpdateMenuOn(Globals.hMainMenu, se, mrs, bPosInSel, bIsHLink);
}
bool RunHyperlinkBrowser(LPCWSTR szUnEscW, HPATHL hDirectory, int nShowFlag) {
    bool bHandled = false;
#if STD_HYPERLINK_DIRECTORY
    LPCWSTR const path = Path_Get(hDirectory);
    bool const pendingFailure = failNextNew;
    failNextNew = false;
    std::wstring directory = path ? path : L"";
    failNextNew = pendingFailure;
    bool const directoryPresent = path != nullptr;
#endif
    try {
#include "HyperlinkBrowser.inc"
    }
    catch (const std::bad_alloc&) { InfoBoxLastError(L"Hyperlink", ERROR_OUTOFMEMORY); }
    catch (const std::length_error&) { InfoBoxLastError(L"Hyperlink", ERROR_OUTOFMEMORY); }
    return bHandled;
}
void UrlUnescapeEx(LPWSTR url, LPWSTR output, DWORD* length) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return; }
    UrlUnescapeW(url, output, length, URL_UNESCAPE_AS_UTF8);
}
HRESULT TestPathCreateFromUrl(LPCWSTR url, LPWSTR output, DWORD* length, DWORD flags) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return urlConversionError; }
    return PathCreateFromUrlW(url, output, length, flags);
}
HRESULT TestUrlUnescape(LPWSTR url, LPWSTR output, DWORD* length, DWORD flags) {
    if (failUrlConversion) { StringCchCopyW(output, *length, L"incomplete"); return urlConversionError; }
    return UrlUnescapeW(url, output, length, flags);
}
BOOL TestSetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
BOOL TestLockSetForegroundWindow(UINT) { ++foregroundLocks; return TRUE; }
BOOL TestSetForegroundWindow(HWND) { ++foregroundRestores; return TRUE; }
UINT_PTR TestSetTimer(HWND, UINT_PTR, UINT, TIMERPROC) { ++foregroundTimers; return 1; }
void CALLBACK _ForegroundLockReleaseTimerProc(HWND, UINT, UINT_PTR, DWORD) {}
#define SetWindowPos TestSetWindowPos
#define LockSetForegroundWindow TestLockSetForegroundWindow
#define SetForegroundWindow TestSetForegroundWindow
#define SetTimer TestSetTimer
#define ID_FGLOCKRELEASETIMER 1
#undef PathCreateFromUrl
#define PathCreateFromUrl TestPathCreateFromUrl
#define UrlUnescapeW TestUrlUnescape
bool RunHyperlinkShell(LPCWSTR input, int nShowFlag, bool bBackground = false) {
    WCHAR szTextW[INTERNET_MAX_URL_LENGTH + 1]{};
    WCHAR szUnEscW[INTERNET_MAX_URL_LENGTH + 1]{};
    StringCchCopyW(szTextW, COUNTOF(szTextW), input);
    DWORD dCch = COUNTOF(szUnEscW);
    LPCWSTR const chkPreFix = L"file://";
    size_t const lenPfx = 7;
    bool bHandled = false;
#include "HyperlinkShell.inc"
    return bHandled;
}
#undef SetWindowPos
#undef LockSetForegroundWindow
#undef SetForegroundWindow
#undef SetTimer
#undef PathCreateFromUrl
#undef UrlUnescapeW
HMENU CreateActionMenu(bool mainMenu) {
    HMENU actions = CreatePopupMenu();
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION1,
        mainMenu ? L"Web Template &1\tCtrl+Shift+1" : L"Open Web Action 1");
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION2,
        mainMenu ? L"Web Template &2\tCtrl+Shift+2" : L"Open Web Action 2");
    AppendMenuW(actions, MF_STRING, CMD_WEBACTION3,
        mainMenu ? L"Preview current file &3\tCtrl+Shift+3" : L"Preview current file");
    if (!mainMenu) { return actions; }
    HMENU file = CreatePopupMenu();
    HMENU root = CreateMenu();
    AppendMenuW(file, MF_POPUP, reinterpret_cast<UINT_PTR>(actions), L"Launch");
    AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(file), L"File");
    return root;
}
std::wstring MenuText(HMENU menu, UINT id) {
    WCHAR text[SMALL_BUFFER]{};
    GetMenuStringW(menu, id, text, COUNTOF(text), MF_BYCOMMAND);
    return text;
}

int wmain() {
    TestPath current{};
    std::wstring& first = Settings2.WebTemplate1;
    std::wstring& second = Settings2.WebTemplate2;
    std::wstring& third = Settings2.WebTemplate3;
    std::wstring& app = Settings2.HyperlinkShellExURLWithApp;
    std::wstring& arguments = Settings2.HyperlinkShellExURLCmdLnArgs;
    Paths.CurrentFile = reinterpret_cast<HPATHL>(&current);
    Paths.WorkingDirectory = L"C:\\Work";
    Globals.hMainMenu = CreateActionMenu(true);
    const auto reset = [&] {
        current.value = L"C:\\Notes\\readme.md";
        current.initialized = true;
        Paths.CurrentFile = reinterpret_cast<HPATHL>(&current);
        StrgReset(first, L"https://example.test/?q=%s");
        StrgReset(second, L"https://example.test/second/%s");
        StrgReset(third, L"${FILE_URL}");
        StrgReset(app, L"");
        StrgReset(arguments, L"\"${URL}\"");
        Settings2.WebTmpl1MenuName[0] = Settings2.WebTmpl2MenuName[0] = Settings2.WebTmpl3MenuName[0] = L'\0';
        iniValues.clear();
        Settings.SaveBeforeRunningTools = false;
        selection = L"selected text";
        selectionDocument.clear();
        selectionRanges.clear();
        rectangularSelection = false;
        multiSelectionAllocationFails = false;
        savedPath.clear();
        saveResult = fileExists = launchResult = true;
        reloadDuringSave = false;
        reloadDuringLaunch = false;
        changePathDuringLaunch = false;
        directoryAllocationFails = false;
        failSettingKey = nullptr;
        conversionError = S_OK;
        associationError = S_OK;
        associationFailureOnRead = false;
        zeroAssociationLength = false;
        browserQueriesOnly = true;
        associationQueries = 0;
        bufferGrowthFails = false;
        browserBufferGrowthFails = false;
        replacementFails = false;
        browserArgumentReplacementFails = false;
        browserArgumentsGrowthFails = false;
        environmentExpansionFails = false;
        environmentFailureOnRead = false;
        environmentBufferGrowthFails = false;
        encodingBufferGrowthFails = false;
        selectionBufferGrowthFails = false;
        environmentRetriesRemaining = 0;
        environmentReadCalls = 0;
        failNextNew = false;
        trackBrowserAllocation = false;
        browserAllocation = nullptr;
        browserAllocationSize = 0;
#if !WEB_TEMPLATE_STD_BROWSER
        writableCapacity = 0;
#endif
        oversizedBufferCalls = 0;
        conversionCalls = 0;
        defaultBrowserClass = L"NP3.TestHttpsBrowser";
        saves = 0;
        reportedError = 0;
        reportedErrors = 0;
        reportedContext = nullptr;
        pathsAllocated = pathsReleased = 0;
        failNewInstanceAllocation = false;
        failNewInstanceWithoutFileAllocation = false;
        mutatePathDuringPlacement = false;
        failInstanceSnapshot = false;
        failInstanceModuleLookup = failInstanceModuleSnapshot = mutateModuleDuringPlacement = false;
        instanceModule = L"C:\\Program Files\\Notepad3.exe";
        foregroundLocks = foregroundRestores = foregroundTimers = 0;
        failUrlConversion = false;
        urlConversionError = E_FAIL;
        launches.clear();
    };
    int failures = 0;
    int checks = 0;
    const auto check = [&](const char* name, bool result) {
        ++checks;
        if (!result) { std::cerr << "FAIL: " << name << '\n'; ++failures; }
    };
    using IniReader = size_t (*)(LPCWSTR, LPCWSTR, LPCWSTR, LPWSTR, size_t);
    for (IniReader read : {TmpCacheGetString, IniSectionGetString, IniSectionGetStringNoQuotes}) {
        WCHAR buffer[4]{};
        iniValues[L"unicode"] = L"ab\U0001F600";
        size_t length = read(L"s", L"unicode", L"", buffer, COUNTOF(buffer));
        check("INI string reader avoids a split surrogate at the boundary",
            length == 2 && std::wstring(buffer) == L"ab");
        length = read(L"s", L"unicode", L"", buffer, 3);
        check("INI string reader retains a full prefix before the pair",
            length == 2 && std::wstring(buffer) == L"ab");
        length = read(L"s", L"missing", L"x\U0001F600", buffer, COUNTOF(buffer));
        check("INI string reader retains a complete pair in the default",
            length == 3 && std::wstring(buffer) == L"x\U0001F600");
        length = read(L"s", L"unicode", L"", buffer, 1);
        check("INI string reader terminates a one-unit buffer",
            length == 0 && buffer[0] == L'\0');
        buffer[0] = L'z';
        length = read(L"s", L"unicode", L"", buffer, 0);
        check("INI string reader handles zero capacity", length == 0 && buffer[0] == L'z');
    }
    WCHAR quoted[41]{};
    iniValues[L"quoted"] = L"\"" + std::wstring(40, L'b') + L"\"";
    check("quoted INI string keeps the full bounded value",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 40
        && std::wstring(quoted) == std::wstring(40, L'b'));
    iniValues[L"quoted"] = L"\"ab'cd\"";
    WCHAR truncated[4]{};
    check("quoted INI string retains an interior quote at the truncation boundary",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", truncated, COUNTOF(truncated)) == 3
        && std::wstring(truncated) == L"ab'");
    iniValues[L"quoted"] = L"'\"a'b\"'";
    check("INI string reader trims multiple quotes at either end",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 3
        && std::wstring(quoted) == L"a'b");
    iniValues[L"quoted"] = L"\"'";
    check("INI string reader handles quote-only values",
        IniSectionGetStringNoQuotes(L"s", L"quoted", L"", quoted, COUNTOF(quoted)) == 0
        && quoted[0] == L'\0');
    reset();
    check("new instance quotes file and passes window position",
        LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\some file.txt")
        && launches.size() == 1 && launches[0].file == L"C:\\Program Files\\Notepad3.exe"
        && launches[0].arguments == L"/n -pos 10,20,800,600,96,0 \"C:\\Notes\\some file.txt\""
        && launches[0].directory == L"C:\\Notes" && launches[0].show == SW_NORMAL);
    reset();
    check("new instance without file uses working directory and original parameters",
        LaunchNewInstance(nullptr, L"/n", nullptr) && launches.size() == 1
        && launches[0].arguments == L"/n" && launches[0].directory == L"C:\\Work");
    reset();
    check("new instance keeps a drive-root directory",
        LaunchNewInstance(nullptr, L"/n", L"C:\\file.txt") && launches.size() == 1
        && launches[0].directory == L"C:\\");
    reset();
    mutatePathDuringPlacement = true;
    check("new instance snapshots the file before placement reentry",
        LaunchNewInstance(nullptr, L"/n", Path_Get(Paths.CurrentFile)) && launches.size() == 1
#if STD_INSTANCE_PATH
        && launches[0].arguments.find(L"C:\\Notes\\readme.md") != std::wstring::npos
#else
        && launches[0].arguments.find(L"D:\\Notes\\readme.md") != std::wstring::npos
#endif
        && launches[0].directory == L"C:\\Notes");
#if STD_INSTANCE_PATH
    reset();
    failInstanceSnapshot = true;
    check("new instance rejects a failed file snapshot",
        !LaunchNewInstance(nullptr, L"/n", L"C:\\a-directory-long-enough-to-allocate\\file.txt")
        && launches.empty() && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY
        && pathsAllocated == (STD_INSTANCE_MODULE ? 0 : 1) && pathsReleased == pathsAllocated);
#endif
#if STD_INSTANCE_MODULE
    reset();
    mutateModuleDuringPlacement = true;
    check("new instance snapshots the executable before placement reentry",
        LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt") && launches.size() == 1
        && launches[0].file == L"C:\\Program Files\\Notepad3.exe");
    reset();
    failInstanceModuleLookup = true;
    check("new instance reports module lookup failure",
        !LaunchNewInstance(nullptr, L"/n", nullptr) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_FILE_NOT_FOUND);
    reset();
    failInstanceModuleSnapshot = true;
    check("new instance reports module snapshot allocation failure",
        !LaunchNewInstance(nullptr, L"/n", nullptr) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#endif
    reset();
    launchResult = false;
    check("new instance propagates shell launch failure",
        !LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt") && launches.size() == 1);
    reset();
    check("new instance rejects invalid owner",
        !LaunchNewInstance(reinterpret_cast<HWND>(1), L"/n", L"C:\\Notes\\a.txt") && launches.empty());
    reset();
    const std::wstring prefix = L"/n -pos 10,20,800,600,96,0 \"";
    std::wstring longFile = L"C:\\Notes\\";
    longFile.append(CMDLN_LENGTH_LIMIT - prefix.size() - 1 - longFile.size(), L'x');
    check("new instance accepts a command at the length limit",
        LaunchNewInstance(nullptr, L"/n", longFile.c_str()) && launches.size() == 1
        && launches[0].arguments == prefix + longFile + L"\"");
    reset();
    longFile += L'x';
    check("new instance rejects an oversized command instead of launching a truncated one",
        !LaunchNewInstance(nullptr, L"/n", longFile.c_str()) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    reset();
    const std::wstring longParameters(CMDLN_LENGTH_LIMIT + 1, L'x');
    check("new instance rejects oversized parameters without a file",
        !LaunchNewInstance(nullptr, longParameters.c_str(), nullptr) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
    reset();
    failNewInstanceAllocation = true;
    check("new instance reports argument copy allocation failure and releases paths",
        !LaunchNewInstance(nullptr, L"/a-long-parameter-that-requires-allocation", L"C:\\Notes\\a.txt")
        && launches.empty() && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY
        && pathsAllocated == (STD_INSTANCE_MODULE ? 0 : (STD_INSTANCE_PATH ? 1 : 2)) && pathsReleased == pathsAllocated);
    reset();
    failNewInstanceAllocation = true;
    check("new instance reports command construction allocation failure and releases paths",
        !LaunchNewInstance(nullptr, L"/n", L"C:\\Notes\\a.txt")
        && launches.empty() && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY
        && pathsAllocated == (STD_INSTANCE_MODULE ? 0 : (STD_INSTANCE_PATH ? 1 : 2)) && pathsReleased == pathsAllocated);
    reset();
    failNewInstanceWithoutFileAllocation = true;
    check("new instance reports allocation failure without a file and releases paths",
        !LaunchNewInstance(nullptr, L"/a-long-parameter-that-requires-allocation", nullptr)
        && launches.empty() && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY
        && pathsAllocated == (STD_INSTANCE_MODULE ? 0 : (STD_INSTANCE_PATH ? 1 : 2)) && pathsReleased == pathsAllocated);
    reset();
    check("new instance treats absent parameters as empty",
        LaunchNewInstance(nullptr, nullptr, nullptr) && launches.size() == 1
        && launches[0].arguments.empty() && launches[0].directory == L"C:\\Work");
    reset();
    RunAction();
    check("legacy selection URL and shell fallback", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=selected text"
        && launches[0].directory == L"C:\\Notes" && launches[0].arguments.empty()
        && launches[0].className.empty() && associationQueries == 0
        && launches[0].mask == SEE_MASK_NOZONECHECKS);
    reset();
    StrgReset(first, L"https://example.test/%%25?q=%8.3s");
    RunAction();
    check("legacy format preserves escapes, width and precision", launches.size() == 1
        && launches[0].file == L"https://example.test/%25?q=     sel");
    reset();
    selection = L"\nignored";
    RunAction();
    check("legacy selection truncation can yield an empty argument", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=");
#if WEB_TEMPLATE_STD_TARGET
    reset();
    selectionBufferGrowthFails = true;
    RunAction();
    check("selection target allocation failure reports without launching",
        launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
#endif
    reset();
    selection = L"x";
    RunAction();
    check("legacy single-character selection", launches.size() == 1
        && launches[0].file == L"https://example.test/?q=x");
    reset();
    selection.clear();
    RunAction();
    check("legacy empty selection", launches.empty());
    for (const WCHAR delimiter : { L'\r', L'\n', L'\t' }) {
        reset();
        selection = std::wstring(L"first") + delimiter + L"second";
        RunAction();
        check("legacy selection delimiter truncation", launches.size() == 1
            && launches[0].file == L"https://example.test/?q=first");
    }
    reset();
    StrgReset(first, L"https://example.test/%20?q=${SEL}&again=${SEL}");
    selection = L"text${SEL}%s";
    RunAction();
    check("selection token encodes and replaces all occurrences without reprocessing selection",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/%20?q=text%24%7BSEL%7D%25s&again=text%24%7BSEL%7D%25s");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection = L"a b&=?/#%+~_.-\U0001F600";
    RunAction();
    check("selection token encodes reserved characters and UTF-8 bytes",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/?q=a%20b%26%3D%3F%2F%23%25%2B~_.-%F0%9F%98%80");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection = L"%20";
    RunAction();
    check("selection percent escapes are encoded as literal input",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=%2520");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection = L"first\tignored";
    RunAction();
    check("selection token truncates at the first delimiter",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=first");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection = L"first\r\n" + std::wstring(STRINGW_MAX_URL_LENGTH + 1, L'x');
    RunAction();
    check("single selection discards a long suffix before conversion",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=first");
    reset();
    StrgReset(first, L"https://example.test/${SEL}${SEL}/${sel}");
    selection = L"\nignored";
    RunAction();
    check("truncated empty selection removes adjacent case-sensitive tokens",
        launches.size() == 1 && launches[0].file == L"https://example.test//${sel}");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection.clear();
    RunAction();
    check("selection token requires a selection", launches.empty());
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}&legacy=%s");
    RunAction();
    check("mixed selection token and legacy format are rejected",
        launches.empty() && reportedErrors == 1 && reportedError == ERROR_INVALID_PARAMETER);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"expanded &\u00e9");
    selection = L"%NP3_SEL_TEST%";
    RunAction();
    check("selection token expands environment variables before encoding",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=expanded%20%26%C3%A9");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    StrgReset(first, L"https://example.test/%${SEL}%");
    selection = L"NP3_CROSS_TEST";
    SetEnvironmentVariableW(L"NP3_CROSS_TEST", L"unexpected");
    RunAction();
    check("environment variables cannot span a selection-token boundary",
        launches.size() == 1 && launches[0].file == L"https://example.test/%NP3_CROSS_TEST%");
    SetEnvironmentVariableW(L"NP3_CROSS_TEST", nullptr);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    std::wstring invalidSelection;
    check("encoder rejects an unpaired UTF-16 surrogate",
        _AppendEncodedWebTemplateSelection(invalidSelection, std::wstring(1, static_cast<WCHAR>(0xD800)), false)
        == ERROR_NO_UNICODE_TRANSLATION && invalidSelection.empty());
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionBufferGrowthFails = true;
    RunAction();
    check("selection token allocation failure reports without launching",
        launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selection = L"a long selection requiring UTF-8 allocation";
    encodingBufferGrowthFails = true;
    RunAction();
    check("selection UTF-8 allocation failure reports without launching",
        launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "one\ntwo\nthree";
    selectionRanges = { { 4, 7 }, { 0, 3 }, { 8, 13 } };
    RunAction();
    check("multi-selection token follows clipboard stream order",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=two%20one%20three");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "one\ntwo\nthree";
    selectionRanges = { { 8, 13 }, { 0, 3 }, { 4, 7 } };
    rectangularSelection = true;
    RunAction();
    check("rectangular selection token follows clipboard row order",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=one%20two%20three");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "a\r\nb\tc";
    selectionRanges = { { 0, 4 }, { 4, 6 } };
    RunAction();
    check("multi-selection token replaces CRLF and tabs without dropping content",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%20b%20%20c");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}&q2=${SEL}");
    selectionDocument = "%NP3_SEL_TEST%xy";
    selectionRanges = { { 0, 14 }, { 14, 14 }, { 14, 16 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"expanded");
    SetEnvironmentVariableW(L"20", L"wrong");
    RunAction();
    check("multi-selection expands fragments without treating separators as environment variables",
        launches.size() == 1 && launches[0].file
        == L"https://example.test/?q=expanded%20%20xy&q2=expanded%20%20xy");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    SetEnvironmentVariableW(L"20", nullptr);
    reset();
    StrgReset(first, L"https://example.test/%NP3_SEL_TEST%/${SEL}");
    selectionDocument = "\xCE\xB1\n\xE4\xB8\xAD";
    selectionRanges = { { 0, 2 }, { 3, 6 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"prefix");
    RunAction();
    check("multi-selection expands template fragments and percent-encodes UTF-8 text",
        launches.size() == 1 && launches[0].file == L"https://example.test/prefix/%CE%B1%20%E4%B8%AD");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "a&b\n%20";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    RunAction();
    check("multi-selection encodes each value but not the generated separator",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%26b%20%2520");
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "%NP3_SEL_TEST%x";
    selectionRanges = { { 0, 14 }, { 14, 15 } };
    SetEnvironmentVariableW(L"NP3_SEL_TEST", L"a\r\nb\tc");
    RunAction();
    check("multi-selection also replaces line breaks introduced by environment expansion",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=a%20b%20c%20x");
    SetEnvironmentVariableW(L"NP3_SEL_TEST", nullptr);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "abc";
    selectionRanges = { { 0, 0 }, { 2, 2 } };
    RunAction();
    check("empty multi-selection does not launch", launches.empty() && reportedErrors == 0);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument.assign("a\0b", 3);
    selectionRanges = { { 0, 3 }, { 3, 3 } };
    RunAction();
    check("multi-selection containing NUL is rejected rather than launched partially",
        launches.empty() && reportedError == ERROR_INVALID_DATA && reportedErrors == 1);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "one\ntwo";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    environmentExpansionFails = true;
    RunAction();
    check("multi-selection environment expansion failure reports without launching",
        launches.empty() && reportedError == ERROR_ACCESS_DENIED && reportedErrors == 1);
    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "long selectionabcdefgh";
    selectionRanges = { { 0, 14 }, { 14, 22 } };
    multiSelectionAllocationFails = true;
    RunAction();
    check("multi-selection allocation failure reports without launching",
        launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    reset();
    StrgReset(first, L"https://example.test/?q=%s");
    selectionDocument = "one\ntwo";
    selectionRanges = { { 4, 7 }, { 0, 3 } };
    selection = L"two\none";
    RunAction();
    check("legacy percent selection retains its first-line behavior for multiple selections",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=two");
    reset();
    check("HTTP hyperlink uses the current document directory",
        RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.size() == 1
        && launches[0].directory == L"C:\\Notes" && !launches[0].nullDirectory);
    reset();
    current.value.clear();
    check("HTTP hyperlink without a current file passes no directory",
        RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.size() == 1
        && launches[0].nullDirectory);
    reset();
    check("file hyperlink uses its own directory",
        RunHyperlinkShell(L"file:///D:/folder/file.txt", SW_SHOWNORMAL) && launches.size() == 1
        && !launches[0].nullDirectory && launches[0].directory.find(L"D:\\folder") != std::wstring::npos);
    for (LPCWSTR input : { L"https://example.test/", L"file:///D:/folder/file.txt" }) {
        reset();
        failUrlConversion = true;
#if CHECKED_HYPERLINK_CONVERSION
        check("failed hyperlink conversion reports without launching",
            !RunHyperlinkShell(input, SW_SHOWNOACTIVATE, true) && launches.empty() && reportedErrors == 1
            && reportedError == ERROR_INVALID_DATA
            && foregroundLocks == 1 && foregroundRestores == 1 && foregroundTimers == 1);
#else
        check("failed hyperlink conversion currently still launches",
            RunHyperlinkShell(input, SW_SHOWNOACTIVATE, true) && launches.size() == 1 && reportedErrors == 0
            && foregroundLocks == 1 && foregroundRestores == 1 && foregroundTimers == 1);
#endif
    }
#if CHECKED_HYPERLINK_CONVERSION
    reset();
    failUrlConversion = true;
    urlConversionError = HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    check("hyperlink conversion reports Win32 failure codes",
        !RunHyperlinkShell(L"https://example.test/", SW_SHOWNORMAL) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_INSUFFICIENT_BUFFER);
#endif
#if STD_HYPERLINK_DIRECTORY
    reset();
    current.value = L"C:\\a-directory-long-enough-to-allocate\\file.txt";
    directoryAllocationFails = true;
    check("HTTP hyperlink aborts when its directory snapshot fails",
        !RunHyperlinkShell(L"https://example.test/", SW_SHOWNOACTIVATE, true) && launches.empty()
        && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY && !failNextNew
        && foregroundLocks == 1 && foregroundRestores == 1 && foregroundTimers == 1);
    reset();
    directoryAllocationFails = true;
    check("file hyperlink aborts when its directory snapshot fails",
        !RunHyperlinkShell(L"file:///D:/a-directory-long-enough-to-allocate/file.txt", SW_SHOWNORMAL)
        && launches.empty() && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY && !failNextNew);
#endif
    reset();
    StrgReset(app, L"C:\\Browser\\browser.exe");
    StrgReset(arguments, L"--new-window \"${URL}\"");
    Settings.SaveBeforeRunningTools = true;
    RunAction(CMD_WEBACTION2);
    check("second slot and shared browser arguments", launches.size() == 1
        && launches[0].file == StrgGet(app)
        && launches[0].arguments == L"--new-window \"https://example.test/second/selected text\""
        && launches[0].mask == SEE_MASK_DEFAULT);
    check("legacy templates do not save", saves == 0);
    StrgReset(arguments, L"");
    launches.clear();
    RunAction();
    check("legacy empty arguments remain unchanged", launches.size() == 1
        && launches[0].arguments.empty() && reportedError == 0);
    StrgReset(arguments, L"--new-window");
    launches.clear();
    RunAction();
    check("legacy arguments without URL token remain unchanged", launches.size() == 1
        && launches[0].arguments == L"--new-window" && reportedError == 0 && saves == 0);
    StrgReset(arguments, L"${URL}|${URL}");
    selection = L"${URL}";
    launches.clear();
    RunAction();
    check("browser arguments replace each token without reprocessing inserted URL",
        launches.size() == 1
        && launches[0].arguments == L"https://example.test/?q=${URL}|https://example.test/?q=${URL}");
    StrgReset(first, L"%s");
    StrgReset(arguments, L"--${URL}${URL}end");
    selection = L"\nignored";
    launches.clear();
    RunAction();
    check("empty URL removes adjacent browser argument tokens",
        launches.size() == 1 && launches[0].arguments == L"--end");
    StrgReset(first, L"https://example.test/?q=%s");
    StrgReset(arguments, L"--open \"${URL}\"");
    selection = L"selected text";
    launches.clear();
#if WEB_TEMPLATE_STD_ARGS
    browserArgumentsGrowthFails = true;
    RunAction();
    check("browser argument allocation failure reports without launch",
        launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    reset();
    StrgReset(arguments, L"${URL}");
    std::wstring unchangedArguments = L"unchanged";
    failNextNew = true;
    check("browser argument replacement failure preserves the previous result",
        !PrepareTestBrowserArguments(L"https://example.test/long-url", unchangedArguments)
        && unchangedArguments == L"unchanged" && !failNextNew && reportedError == ERROR_OUTOFMEMORY);
    reset();
    arguments.clear();
    check("empty argument text is treated as empty",
        PrepareTestBrowserArguments(L"https://example.test/", unchangedArguments) && unchangedArguments.empty());
    reset();
#else
    browserArgumentReplacementFails = true;
    RunAction();
    check("failed browser argument replacement currently launches unexpanded token",
        launches.size() == 1 && launches[0].arguments == L"--open \"${URL}\"" && reportedErrors == 0);
    browserArgumentReplacementFails = false;
#endif
    reset();
    StrgReset(app, L"C:\\Browser\\browser.exe");
    StrgReset(arguments, L"--open \"${URL}\" \"${URL}\"");
    check("hyperlink browser replaces all URL tokens without reprocessing the URL",
        RunHyperlinkBrowser(L"https://example.test/${URL}", Paths.CurrentFile, SW_SHOWNOACTIVATE)
        && launches.size() == 1 && launches[0].file == StrgGet(app)
        && launches[0].arguments == L"--open \"https://example.test/${URL}\" \"https://example.test/${URL}\""
        && launches[0].directory == Path_Get(Paths.CurrentFile)
        && launches[0].mask == SEE_MASK_DEFAULT && launches[0].show == SW_SHOWNOACTIVATE);
    StrgReset(arguments, L"");
    launches.clear();
    check("empty hyperlink browser arguments fall back to the URL",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"https://example.test/");
    StrgReset(arguments, L"--new-window");
    launches.clear();
    check("hyperlink browser arguments without a URL token remain unchanged",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"--new-window");
    launchResult = false;
    launches.clear();
    check("hyperlink browser launch failure remains unhandled",
        !RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.size() == 1 && reportedErrors == 0);
    launchResult = true;
    launches.clear();
#if WEB_TEMPLATE_SHARED_ARGS
    reportedError = 0;
    reportedErrors = 0;
    failNextNew = true;
    check("hyperlink browser snapshot allocation failure reports without launching",
        !RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    app = L"browser";
    reportedError = 0;
    reportedErrors = 0;
    StrgReset(arguments, L"${URL}");
    failNextNew = true;
    check("hyperlink URL replacement allocation failure reports without launching",
        !RunHyperlinkBrowser(L"https://example.test/long-url", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    reportedError = 0;
    reportedErrors = 0;
    StrgReset(arguments, L"--long-argument-template-requiring-allocation");
    failNextNew = true;
    check("hyperlink argument copy allocation failure reports without launching",
        !RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.empty() && !failNextNew && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
#endif
    arguments.clear();
    reportedError = 0;
    reportedErrors = 0;
    check("empty hyperlink arguments fall back to the URL",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].arguments == L"https://example.test/"
        && reportedErrors == 0);
    app = L"C:\\Browser\\browser.exe";
    launches.clear();
    reloadDuringLaunch = true;
    check("hyperlink browser path survives a reentrant settings reload",
        RunHyperlinkBrowser(L"https://example.test/", Paths.CurrentFile, SW_SHOWNORMAL)
        && launches.size() == 1 && launches[0].file == L"C:\\Browser\\browser.exe");
    reset();
    UpdateMenu(false, false, true, false);
    check("legacy menu selection available", enabled[CMD_WEBACTION1] && enabled[CMD_WEBACTION2]);
    UpdateMenu(true, false, false, false);
    check("legacy menu selection required", !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);
    UpdateMenu(false, false, true, true);
    check("legacy hyperlink context unavailable", !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);

    reset();
    StrgReset(first, L"https://example.test/?q=${SEL}");
    selectionDocument = "one\ntwo";
    selectionRanges = { { 0, 3 }, { 4, 7 } };
    UpdateMenu(false, true, true, false);
    check("multi-selection enables selection token but not legacy format",
        enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2] && enabled[CMD_WEBACTION3]);
    HMENU multiContext = CreateActionMenu(false);
    UpdateMenuOn(multiContext, false, true, true, false);
    check("multi-selection token is enabled in the context menu",
        (GetMenuState(multiContext, CMD_WEBACTION1, MF_BYCOMMAND) & MF_GRAYED) == 0
        && (GetMenuState(multiContext, CMD_WEBACTION2, MF_BYCOMMAND) & MF_GRAYED) != 0);
    DestroyMenu(multiContext);
    RunAction();
    check("enabled multi-selection action launches joined selections",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=one%20two");
    rectangularSelection = true;
    selectionRanges = { { 4, 7 }, { 0, 3 } };
    launches.clear();
    UpdateMenu(false, true, true, false);
    RunAction();
    check("rectangular selection enables action and launches in row order",
        enabled[CMD_WEBACTION1] && launches.size() == 1
        && launches[0].file == L"https://example.test/?q=one%20two");
    UpdateMenu(true, true, true, false);
    check("empty multi-selection disables selection token", !enabled[CMD_WEBACTION1]);
    UpdateMenu(false, true, false, false);
    check("selection token is disabled outside the selection", !enabled[CMD_WEBACTION1]);
    UpdateMenu(false, true, true, true);
    check("selection token is disabled over a hyperlink", !enabled[CMD_WEBACTION1]);
    StrgReset(first, L"https://example.test/?q=${SEL}&legacy=%s");
    UpdateMenu(false, true, true, false);
    check("mixed selection formats remain disabled for multi-selection", !enabled[CMD_WEBACTION1]);

    const auto preview = [&] {
        reset();
        StrgReset(first, L"${FILE_URL}");
        StrgReset(app, L"C:\\Browser\\browser.exe");
        selection.clear();
    };
    preview();
    RunAction();
    check("file preview without selection", launches.size() == 1
        && launches[0].file == StrgGet(app)
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\""
        && launches[0].directory == L"C:\\Notes" && saves == 0
        && launches[0].className.empty() && associationQueries == 0);
    preview();
    changePathDuringLaunch = true;
    RunAction();
    check("launch directory survives current-file mutation during Shell call",
        launches.size() == 1 && launches[0].directory == L"C:\\Notes");
    reset();
    current.value.clear();
    RunAction();
    check("empty initialized path provides an empty Shell directory",
        launches.size() == 1 && !launches[0].nullDirectory && launches[0].directory.empty());
    reset();
    current.initialized = false;
    RunAction();
    check("lazy path provides a null Shell directory",
        launches.size() == 1 && launches[0].nullDirectory);
    reset();
    Paths.CurrentFile = nullptr;
    RunAction();
    check("missing path provides a null Shell directory",
        launches.size() == 1 && launches[0].nullDirectory);
#if WEB_TEMPLATE_STD_DIRECTORY
    reset();
    current.value = L"C:\\a-directory-long-enough-to-require-allocation\\file.txt";
    directoryAllocationFails = true;
    RunAction();
    check("directory allocation failure reports and does not launch",
        launches.empty() && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
#endif
    preview();
    StrgReset(arguments, L"");
    RunAction();
    check("empty browser arguments still pass the file URL", launches.size() == 1
        && launches[0].arguments == L"file:///C:/Notes/readme.md");
    preview();
    StrgReset(arguments, L"--new-window");
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("browser arguments without URL token rejected before saving",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    selection = L"unrelated selected text";
    RunAction();
    check("file preview ignores selection", launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    UpdateMenu(true, true, false, true);
    check("file menu ignores selection and hyperlink context", enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2]);
    StrgReset(first, L"https://example.test/?q=%s");
    StrgReset(second, L"${FILE_URL}");
    UpdateMenu(true, false, false, false);
    RunAction(CMD_WEBACTION2);
    check("second slot has independent file mode", !enabled[CMD_WEBACTION1] && enabled[CMD_WEBACTION2]
        && launches.size() == 2 && launches[1].arguments == L"\"file:///C:/Notes/readme.md\"");
    preview();
    current.value.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction();
    check("untitled is disabled and never saves or launches", !enabled[CMD_WEBACTION1] && saves == 0 && launches.empty());
    preview();
    StrgReset(app, L"");
    UpdateMenu(true, true, false, true);
    RunAction();
    check("default browser receives file URL without using its extension association",
        enabled[CMD_WEBACTION1] && launches.size() == 1 && associationQueries == 2 && browserQueriesOnly
        && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].arguments.empty() && launches[0].directory == L"C:\\Notes"
        && launches[0].className == defaultBrowserClass
        && (launches[0].mask & SEE_MASK_CLASSNAME) != 0);
    preview();
    StrgReset(app, L"");
    defaultBrowserClass.assign(2048, L'x');
    RunAction();
    check("long default browser class remains intact",
        launches.size() == 1 && launches[0].className == defaultBrowserClass
        && associationQueries == 2 && reportedErrors == 0);
    preview();
    StrgReset(app, L"");
    zeroAssociationLength = true;
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("zero browser buffer length reports no association before saving",
        launches.empty() && saves == 0 && associationQueries == 1
        && reportedError == ERROR_NO_ASSOCIATION && reportedErrors == 1);
    preview();
    StrgReset(app, L"");
    StrgReset(arguments, L"--ignored-explicit-browser-arguments");
    StrgReset(first, L"https://example.test/?q=%s");
    StrgReset(second, L"${FILE_URL}");
    current.value = L"C:\\Notes\\a b#100%.md";
    Settings.SaveBeforeRunningTools = true;
    RunAction(CMD_WEBACTION2);
    check("second slot defaults to browser and ignores explicit-app arguments",
        launches.size() == 1 && saves == 1 && reportedError == 0
        && launches[0].file == L"file:///C:/Notes/a%20b%23100%25.md"
        && launches[0].arguments.empty() && launches[0].className == defaultBrowserClass);
    preview();
    StrgReset(app, L"");
    current.value.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction();
    check("untitled default-browser preview is disabled without querying or saving",
        !enabled[CMD_WEBACTION1] && associationQueries == 0 && saves == 0 && launches.empty());
    for (const bool failOnRead : { false, true }) {
        preview();
        StrgReset(app, L"");
        associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
        associationFailureOnRead = failOnRead;
        Settings.SaveBeforeRunningTools = true;
        RunAction();
        check("failed browser lookup reports error without save or extension fallback",
            launches.empty() && saves == 0 && reportedError == ERROR_NO_ASSOCIATION
            && associationQueries == (failOnRead ? 2 : 1));
    }
    preview();
    StrgReset(app, L"");
    associationError = E_POINTER;
    associationFailureOnRead = true;
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("undersized browser-query buffer reports a buffer error, not invalid pointer",
        launches.empty() && saves == 0 && reportedError == ERROR_INSUFFICIENT_BUFFER
        && associationQueries == 2);
#if WEB_TEMPLATE_STD_BROWSER
    preview();
    associationError = E_FAIL;
    associationFailureOnRead = true;
    std::wstring unchangedBrowserClass = L"unchanged";
    check("failed browser read does not publish a partial result",
        _GetDefaultBrowserClass(unchangedBrowserClass) == E_FAIL
        && unchangedBrowserClass == L"unchanged" && associationQueries == 2);
#endif
    reset();
    browserBufferGrowthFails = true;
    Settings.SaveBeforeRunningTools = true;
    RunAction(CMD_WEBACTION3);
    check("failed browser buffer allocation aborts before saving or calling Windows",
        launches.empty() && saves == 0 && associationQueries == 1 && !failNextNew && oversizedBufferCalls == 0
        && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    preview();
    Settings.SaveBeforeRunningTools = true;
#if !WEB_TEMPLATE_STD_TARGET
    check("unallocated file-preview target reports failure before saving or conversion",
        !_PrepareWebTemplate(StrgGet(first), nullptr) && saves == 0 && conversionCalls == 0
        && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    preview();
    Settings.SaveBeforeRunningTools = true;
    HSTRINGW freshTarget = StrgCreate(nullptr);
    const bool lazyTarget = freshTarget && !StrgGet(freshTarget);
    const bool preparedTarget = _PrepareWebTemplate(StrgGet(first), freshTarget);
    check("fresh production string initializes before allocation is checked",
        lazyTarget && preparedTarget && std::wstring(StrgGet(freshTarget)) == L"file:///C:/Notes/readme.md"
        && saves == 1 && conversionCalls == 1 && reportedErrors == 0);
    StrgDestroy(freshTarget);
#else
    std::wstring target = L"old";
    failNextNew = true;
    check("target allocation failure preserves the previous value",
        !_PrepareWebTemplate(StrgGet(first), target, app, arguments) && target == L"old" && !failNextNew
        && saves == 0 && conversionCalls == 0 && reportedError == ERROR_OUTOFMEMORY);
    preview();
    std::wstring alias = L"${FILE_URL}";
    check("target may alias the source template",
        _PrepareWebTemplate(alias.c_str(), alias, app, arguments) && alias == L"file:///C:/Notes/readme.md");
#endif
    preview();
    StrgReset(app, L"");
    defaultBrowserClass.clear();
    RunAction();
    check("empty default browser class never uses file association",
        launches.empty() && reportedError == ERROR_NO_ASSOCIATION);
    preview();
    StrgReset(app, L"");
    launchResult = false;
    RunAction();
    check("default browser launch failure reports once without shell error UI or association retry",
        launches.size() == 1 && launches[0].className == defaultBrowserClass
        && reportedError == ERROR_FILE_NOT_FOUND && reportedErrors == 1
        && (launches[0].mask & SEE_MASK_FLAG_NO_UI) != 0);
    preview();
    associationError = HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION);
    RunAction();
    check("explicit browser overrides missing default browser",
        launches.size() == 1 && launches[0].file == StrgGet(app) && associationQueries == 0
        && reportedError == 0);
    preview();
    StrgReset(first, L"");
    UpdateMenu(false, false, true, false);
    RunAction();
    check("empty template is disabled", !enabled[CMD_WEBACTION1] && launches.empty());
    preview();
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("save accepted or declined previews disk version", saves == 1 && launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    preview();
    Settings.SaveBeforeRunningTools = true;
    savedPath = L"D:\\Moved\\new name.md";
    RunAction();
    check("path and working directory reacquired after save", saves == 1 && launches.size() == 1
        && launches[0].arguments == L"\"file:///D:/Moved/new%20name.md\""
        && launches[0].directory == L"D:\\Moved");
    preview();
    Settings.SaveBeforeRunningTools = true;
    saveResult = false;
    RunAction();
    check("save cancellation or failure aborts", saves == 1 && launches.empty());
    preview();
    fileExists = false;
    RunAction();
    check("missing disk file reports error without launch",
        launches.empty() && reportedError == ERROR_FILE_NOT_FOUND);
    preview();
    bufferGrowthFails = true;
    RunAction(CMD_WEBACTION3);
    check("failed URL buffer growth never passes its requested size to Windows",
        launches.empty() && !failNextNew && conversionCalls == 0 && oversizedBufferCalls == 0
        && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);
    preview();
    replacementFails = true;
    RunAction();
    check("failed file URL replacement reports an error without launch",
        launches.empty() && conversionCalls == 1
        && reportedError == ERROR_OUTOFMEMORY && reportedErrors == 1);

    for (const auto* path : { L"C:\\Notes\\a b#100%.md", L"C:\\Notes\\\u00E4\u4E2D.md",
                             L"\\\\server\\share\\a b#100%.md", L"C:\\Notes\\%TEMP%.md",
                             L"C:\\Notes\\${FILE_URL}-${URL}.md" }) {
        preview();
        current.value = path;
        RunAction();
        bool matches = false;
        if (launches.size() == 1 && launches[0].arguments.size() > 2) {
            const std::wstring url = launches[0].arguments.substr(1, launches[0].arguments.size() - 2);
            WCHAR decoded[INTERNET_MAX_URL_LENGTH]{};
            DWORD count = COUNTOF(decoded);
            matches = SUCCEEDED(PathCreateFromUrlW(url.c_str(), decoded, &count, 0))
                && current.value == decoded;
            if (current.value.find(L'#') != std::wstring::npos) {
                matches = matches && url.find(L"%23") != std::wstring::npos;
            }
            if (current.value.find(L'%') != std::wstring::npos) {
                matches = matches && url.find(L"%25") != std::wstring::npos;
            }
        }
        check("file URL preserves special characters and UNC identity", matches);
    }
    preview();
    StrgReset(first, L"${FILE_URL}#again=${FILE_URL}");
    RunAction();
    check("all file tokens replaced", launches.size() == 1
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md#again=file:///C:/Notes/readme.md\"");
    preview();
    SetEnvironmentVariableW(L"NP3_WEBTEMPLATE_TEST", L"prefix%20/");
    reset();
    selection = L"%NP3_WEBTEMPLATE_TEST%";
    RunAction();
    check("legacy selection expands environment variables after formatting",
        launches.size() == 1 && launches[0].file == L"https://example.test/?q=prefix%20/");
    preview();
    StrgReset(first, L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}");
    current.value = L"C:\\Notes\\%NP3_WEBTEMPLATE_TEST%.md";
    RunAction();
    check("environment expansion precedes literal URL insertion", launches.size() == 1
        && launches[0].arguments == L"\"prefix%20/file:///C:/Notes/%25NP3_WEBTEMPLATE_TEST%25.md\"");
    preview();
    StrgReset(first, L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}");
    environmentExpansionFails = true;
    RunAction();
#if WEB_TEMPLATE_STD_TARGET
    check("environment expansion failure reports an error without launch",
        launches.empty() && reportedErrors == 1 && reportedError == ERROR_ACCESS_DENIED);
    preview();
    StrgReset(first, L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}");
    environmentExpansionFails = true;
    environmentFailureOnRead = true;
    RunAction();
    check("failed environment expansion read reports an error without launch",
        launches.empty() && reportedErrors == 1 && reportedError == ERROR_ACCESS_DENIED);
    preview();
    environmentBufferGrowthFails = true;
    RunAction();
    check("environment buffer allocation failure reports without launching",
        launches.empty() && !failNextNew && reportedErrors == 1 && reportedError == ERROR_OUTOFMEMORY);
    preview();
    StrgReset(first, L"%NP3_WEBTEMPLATE_TEST%${FILE_URL}");
    environmentRetriesRemaining = 1;
    RunAction();
    check("environment expansion retries a changed required size",
        launches.size() == 1 && launches[0].arguments == L"\"prefix%20/file:///C:/Notes/readme.md\""
        && environmentReadCalls == 2 && reportedErrors == 0);
    preview();
    environmentRetriesRemaining = 3;
    RunAction();
    check("repeated environment growth stops without launching",
        launches.empty() && environmentReadCalls == 3 && reportedErrors == 1
        && reportedError == ERROR_INSUFFICIENT_BUFFER);
#else
    check("baseline environment expansion failure leaves the variable unexpanded",
        launches.size() == 1 && launches[0].arguments == L"\"%NP3_WEBTEMPLATE_TEST%file:///C:/Notes/readme.md\""
        && reportedErrors == 0);
#endif
    SetEnvironmentVariableW(L"NP3_WEBTEMPLATE_TEST", nullptr);
    preview();
    StrgReset(first, L"${FILE_URL}?selection=%s");
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("mixed file and selection templates rejected before save",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    StrgReset(first, L"${FILE_URL}?selection=${SEL}");
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("mixed file and selection tokens rejected before save",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    preview();
    StrgReset(first, L"${FILE_URL}?selection=%NP3_SEL_TOKEN_TEST%");
    SetEnvironmentVariableW(L"NP3_SEL_TOKEN_TEST", L"${SEL}");
    Settings.SaveBeforeRunningTools = true;
    RunAction();
    check("file template rejects selection token introduced by environment expansion",
        launches.empty() && saves == 0 && reportedError == ERROR_INVALID_PARAMETER);
    SetEnvironmentVariableW(L"NP3_SEL_TOKEN_TEST", nullptr);
    for (const auto& path : { std::wstring(L"\\\\?\\C:\\Notes\\readme.md"),
                             std::wstring(L"\\\\?\\UNC\\server\\share\\readme.md"),
                             std::wstring(L"C:\\") + std::wstring(INTERNET_MAX_URL_LENGTH, L'x') }) {
        preview();
        current.value = path;
        RunAction();
        check("unsupported path fails without truncated launch", launches.empty() && reportedError != 0);
    }
    preview();
    conversionError = E_POINTER;
    RunAction();
    check("conversion failure reports error without launch",
        launches.empty() && reportedError == ERROR_INSUFFICIENT_BUFFER);
    preview();
    conversionError = E_FAIL;
    RunAction();
    WCHAR errorMessage[512]{};
    check("generic conversion error remains displayable", launches.empty() && reportedError != 0
        && FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
            reportedError, 0, errorMessage, COUNTOF(errorMessage), nullptr) != 0);
    preview();
    launchResult = false;
    RunAction();
    check("explicit browser launch failure reports once without shell error UI or fallback",
        launches.size() == 1 && reportedError == ERROR_FILE_NOT_FOUND && reportedErrors == 1
        && (launches[0].mask & SEE_MASK_FLAG_NO_UI) != 0);

    preview();
    wcscpy_s(Settings2.WebTmpl1MenuName, L"Preview current file");
    wcscpy_s(Settings2.WebTmpl2MenuName, L"Search selected text");
    UpdateMenu(true, false, false, false);
    check("main Launch menu uses configured labels and shortcuts",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION2) == L"Search selected text\tCtrl+Shift+2");
    HMENU context = CreateActionMenu(false);
    EnableMenuItem(context, CMD_WEBACTION1, MF_BYCOMMAND | MF_GRAYED);
    EnableMenuItem(context, CMD_WEBACTION2, MF_BYCOMMAND | MF_GRAYED);
    UpdateMenuOn(context, true, true, false, true);
    check("context menu uses configured labels and shortcuts",
        MenuText(context, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1"
        && MenuText(context, CMD_WEBACTION2) == L"Search selected text\tCtrl+Shift+2");
    check("real popup enables file mode without selection and keeps selection mode disabled",
        GetMenuState(context, CMD_WEBACTION1, MF_BYCOMMAND) == MF_ENABLED
        && (GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) & MF_GRAYED) != 0);
    UpdateMenuOn(context, true, false, false, false);
    check("repeated popup initialization does not duplicate shortcuts",
        MenuText(context, CMD_WEBACTION1) == L"Preview current file\tCtrl+Shift+1");
    StrgReset(first, L"https://example.test/?q=%s");
    StrgReset(second, L"${FILE_URL}");
    UpdateMenuOn(context, true, false, false, false);
    check("second popup slot independently enables file mode without selection",
        (GetMenuState(context, CMD_WEBACTION1, MF_BYCOMMAND) & MF_GRAYED) != 0
        && GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) == MF_ENABLED);
    StrgReset(app, L"");
    UpdateMenuOn(context, true, false, false, false);
    check("popup enables default-browser file preview without selection or association queries",
        GetMenuState(context, CMD_WEBACTION2, MF_BYCOMMAND) == MF_ENABLED && associationQueries == 0);
    DestroyMenu(context);

    reset();
    iniValues[L"WebTmpl1MenuName"] = std::wstring(39, L'a');
    iniValues[L"WebTmpl2MenuName"] = L"\"" + std::wstring(40, L'b') + L"\"";
    iniValues[L"WebTmpl3MenuName"] = std::wstring(60, L'c');
    LoadWebTemplateSettings();
    context = CreateActionMenu(false);
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("custom menu names are bounded at 40 UTF-16 units with shortcut hints",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == std::wstring(39, L'a') + L"\tCtrl+Shift+1"
        && MenuText(context, CMD_WEBACTION1) == std::wstring(39, L'a') + L"\tCtrl+Shift+1"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION2) == std::wstring(40, L'b') + L"\tCtrl+Shift+2"
        && MenuText(context, CMD_WEBACTION2) == std::wstring(40, L'b') + L"\tCtrl+Shift+2"
        && MenuText(Globals.hMainMenu, CMD_WEBACTION3) == std::wstring(40, L'c') + L"\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == std::wstring(40, L'c') + L"\tCtrl+Shift+3");
    DestroyMenu(context);

    iniValues[L"WebTmpl1MenuName"] = std::wstring(38, L'd') + L"\U0001F600";
    iniValues[L"WebTmpl2MenuName"] = std::wstring(39, L'e') + L"\U0001F600";
    iniValues[L"WebTmpl3MenuName"] = L"\"" + std::wstring(39, L'f') + L"\U0001F600\"";
    LoadWebTemplateSettings();
    check("menu name truncation preserves complete UTF-16 surrogate pairs",
        std::wstring(Settings2.WebTmpl1MenuName) == std::wstring(38, L'd') + L"\U0001F600"
        && std::wstring(Settings2.WebTmpl2MenuName) == std::wstring(39, L'e')
        && std::wstring(Settings2.WebTmpl3MenuName) == std::wstring(39, L'f'));

    preview();
    HMENU originalMain = Globals.hMainMenu;
    Globals.hMainMenu = CreateActionMenu(true);
    ModifyMenuW(Globals.hMainMenu, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING,
        CMD_WEBACTION1, L"Webvorlage &1\tStrg+Umschalt+1");
    context = CreateActionMenu(false);
    ModifyMenuW(context, CMD_WEBACTION1, MF_BYCOMMAND | MF_STRING, CMD_WEBACTION1, L"Webaktion 1");
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("default labels and localized shortcut suffixes are preserved",
        MenuText(Globals.hMainMenu, CMD_WEBACTION1) == L"Webvorlage &1\tStrg+Umschalt+1"
        && MenuText(context, CMD_WEBACTION1) == L"Webaktion 1\tStrg+Umschalt+1");
    DestroyMenu(context);
    DestroyMenu(Globals.hMainMenu);
    Globals.hMainMenu = originalMain;

    reset();
    LoadWebTemplateSettings();
    selection.clear();
    UpdateMenu(true, true, false, true);
    RunAction(CMD_WEBACTION3);
    check("third slot defaults to browser file preview without changing search availability",
        !enabled[CMD_WEBACTION1] && !enabled[CMD_WEBACTION2] && enabled[CMD_WEBACTION3]
        && launches.size() == 1 && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].className == defaultBrowserClass && launches[0].arguments.empty());
    reset();
    Settings.SaveBeforeRunningTools = true;
    reloadDuringSave = true;
    app = L"C:\\Browser\\browser.exe";
    RunAction(CMD_WEBACTION3);
    check("web action snapshots template and browser settings across a reentrant save",
        saves == 1 && launches.size() == 1 && launches[0].file == L"C:\\Browser\\browser.exe"
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"");
    reset();
    LoadWebTemplateSettings();
    launches.clear();
    selection = L"needle";
    RunAction(CMD_WEBACTION1);
    RunAction(CMD_WEBACTION2);
    check("configuration keeps the original first and second search defaults",
        launches.size() == 2 && launches[0].file == L"https://google.com/search?q=needle"
        && launches[1].file == L"https://en.wikipedia.org/w/index.php?search=needle" && saves == 0);
    reset();
    iniValues[L"WebTemplate1"] = L"${FILE_URL}";
    iniValues[L"WebTmpl1MenuName"] = L"Existing preview";
    iniValues[L"WebTemplate2"] = L"https://custom.test/%s";
    LoadWebTemplateSettings();
    selection.clear();
    RunAction(CMD_WEBACTION1);
    RunAction(CMD_WEBACTION3);
    check("existing first-slot preview is preserved rather than migrated",
        std::wstring(StrgGet(first)) == L"${FILE_URL}" && std::wstring(Settings2.WebTmpl1MenuName) == L"Existing preview"
        && std::wstring(StrgGet(second)) == L"https://custom.test/%s" && launches.size() == 2
        && launches[0].file == launches[1].file && launches[1].className == defaultBrowserClass);
    reset();
    iniValues[L"WebTemplate3"] = L"https://example.test/third/%s";
    LoadWebTemplateSettings();
    Settings.SaveBeforeRunningTools = true;
    selection = L"third";
    UpdateMenu(false, false, true, false);
    RunAction(CMD_WEBACTION3);
    check("third slot can be configured as a selection template without acquiring save behavior",
        enabled[CMD_WEBACTION3] && launches.size() == 1
        && launches[0].file == L"https://example.test/third/third" && saves == 0 && associationQueries == 0);
    reset();
    current.value.clear();
    Settings.SaveBeforeRunningTools = true;
    UpdateMenu(true, false, false, false);
    RunAction(CMD_WEBACTION3);
    check("untitled third-slot preview never saves, queries or launches",
        !enabled[CMD_WEBACTION3] && saves == 0 && associationQueries == 0 && launches.empty());
    reset();
    iniValues[L"WebTemplate3"] = L"";
    LoadWebTemplateSettings();
    UpdateMenu(false, false, true, false);
    RunAction(CMD_WEBACTION3);
    check("explicitly empty third template stays disabled",
        !enabled[CMD_WEBACTION3] && launches.empty() && associationQueries == 0);
    reset();
    iniValues[L"FileDlgFilters"] = L"Text|*.txt";
    LoadFileFilterSettings();
    iniValues[L"FileDlgFilters"] = L"";
    LoadFileFilterSettings();
    check("empty file filters on reload preserve the previous setting",
        Settings2.FileDlgFilters == L"Text|*.txt");
    const std::wstring oversizedSetting(1024, L'x');
    first = L"prior";
    iniValues[L"WebTemplate1"] = oversizedSetting;
    failSettingKey = L"WebTemplate1";
    LoadWebTemplateSettings();
    check("failed INI template assignment retains its previous value",
        first == L"prior" && !failNextNew && !failSettingKey);
    iniValues[L"FileDlgFilters"] = oversizedSetting;
    failSettingKey = L"FileDlgFilters";
    LoadFileFilterSettings();
    check("failed INI filter assignment retains its previous value",
        Settings2.FileDlgFilters == L"Text|*.txt" && !failNextNew && !failSettingKey);
    for (std::wstring* value : { &first, &second, &third, &app, &arguments, &Settings2.FileDlgFilters }) {
        std::wstring prior = L"prior";
        value->swap(prior);
        const int previousDiagnostics = settingsDiagnostics;
        failNextNew = true;
        _AssignAdvancedSetting(*value, oversizedSetting.c_str(), L"test");
        check("failed setting assignment retains the previous value",
            *value == L"prior" && !failNextNew && settingsDiagnostics == previousDiagnostics + 1);
    }
    reset();
    StrgReset(app, L"C:\\Browser\\browser.exe");
    RunAction(CMD_WEBACTION3);
    check("third slot honors the shared explicit browser override",
        launches.size() == 1 && launches[0].file == StrgGet(app)
        && launches[0].arguments == L"\"file:///C:/Notes/readme.md\"" && associationQueries == 0);

    reset();
    LoadWebTemplateSettings();
    selection.clear();
    originalMain = Globals.hMainMenu;
    Globals.hMainMenu = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_MAINMENU));
    context = LoadMenuW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MUI_POPUPMENU));
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("production main and context menus expose default preview with its shortcut",
        MenuText(Globals.hMainMenu, CMD_WEBACTION3) == L"Preview current file &3\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == L"Preview current file\tCtrl+Shift+3"
        && GetMenuState(Globals.hMainMenu, CMD_WEBACTION3, MF_BYCOMMAND) == MF_ENABLED
        && GetMenuState(context, CMD_WEBACTION3, MF_BYCOMMAND) == MF_ENABLED);
    HACCEL accelerators = LoadAcceleratorsW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDR_MAINWND));
    const int acceleratorCount = CopyAcceleratorTableW(accelerators, nullptr, 0);
    std::vector<ACCEL> keys(acceleratorCount);
    CopyAcceleratorTableW(accelerators, keys.data(), acceleratorCount);
    int previewShortcuts = 0;
    for (const auto& key : keys) {
        if (key.key == L'3' && (key.fVirt & (FVIRTKEY | FCONTROL | FSHIFT | FALT)) == (FVIRTKEY | FCONTROL | FSHIFT)) {
            ++previewShortcuts;
            RunAction(key.cmd);
        }
    }
    check("production Ctrl+Shift+3 accelerator dispatches preview without a conflicting binding",
        previewShortcuts == 1 && launches.size() == 1 && launches[0].file == L"file:///C:/Notes/readme.md"
        && launches[0].className == defaultBrowserClass);
    iniValues[L"WebTmpl3MenuName"] = L"My Markdown preview";
    LoadWebTemplateSettings();
    UpdateMenu(true, false, false, false);
    UpdateMenuOn(context, true, false, false, false);
    check("third-slot configured name and shortcut reach both production menus",
        MenuText(Globals.hMainMenu, CMD_WEBACTION3) == L"My Markdown preview\tCtrl+Shift+3"
        && MenuText(context, CMD_WEBACTION3) == L"My Markdown preview\tCtrl+Shift+3");
    DestroyMenu(context);
    DestroyMenu(Globals.hMainMenu);
    Globals.hMainMenu = originalMain;
    DestroyMenu(Globals.hMainMenu);
    std::cout << checks << " WebTemplate checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
