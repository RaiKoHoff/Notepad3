#include "TestMRUIconSupport.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "MRUDialogMode.inc"

extern "C" {
GLOBALS_T Globals{};
PATHS_T Paths{};
FLAGS_T Flags{};
}

static int failNew;
void* operator new(size_t size) {
    if (failNew && --failNew == 0) { throw std::bad_alloc(); }
    if (void* p = std::malloc(size ? size : 1)) { return p; }
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

static int diagnostics;
extern "C" void DiagLog(const wchar_t*, ...) { ++diagnostics; }
extern "C" DWORD_PTR WINAPI TestMRUGetFileInfo(LPCWSTR, DWORD, SHFILEINFOW* info, UINT, UINT) {
    info->iIcon = 1;
    return 1;
}

#include "MRUEnum.inc"
#define MRU_Count(pmru) MRU_Enum((pmru), 0, NULL, 0)
#define IDC_REMOVE 1001
#define IDC_MRU_OPEN_FOLDER 1002
#define IDC_MRU_BROWSE_RENAMED 1003
#define IDC_MRU_COPY_FULLPATH 1004
#define IDC_MRU_COPY_DIRPATH 1005
#define IDC_MRU_COPY_FILENAME 1006
#define IDC_FILEMRU_UPDATE_VIEW 1007
#define IDS_MUI_ERR_MRUDLG 1008
#if MRU_TEXT_RESULT
#define IDD_MUI_FILEMRU 1009
#endif
#define COUNTOF(a) ARRAYSIZE(a)

static std::vector<std::wstring> rows;
static int selectedRow = -1;
static int failInsert = -1;
static bool failGet;
static bool failClear;
static bool redirectGet;
static bool failPathAllocation;
static bool failPathCopy;
static bool failAbsolute;
static bool failTask;
static bool throwAbsolute;
static int pathReleases;
#if MRU_TEXT_RESULT
static bool failPublication;
#else
static bool failResultGrowth;
#endif
static int errors;
static DWORD lastError;
static int deleted = -1;
static int currentRow = -1;
static int ended;
static int updates;
static bool enabledOK;
static bool enabledRemove;
static bool browseOK;
static std::wstring browseResult;
#if MRU_TEXT_RESULT
static std::wstring resultPath;
#else
static HPATHL resultPath;
#endif
static void* dialogData;
static bool reenterInsert;
static bool reenterSelection;
static bool reenterColumn;
static bool reenterBrowse;
static bool reenterConfirmation;
static void _FileMRU_UpdateView(HWND, HWND);

struct ListIconTask {
    std::vector<void*> inputs;
};
static ListIconTask* activeTask;
static void ListIconTask_Cancel(HWND) {
    if (activeTask) {
        for (void* input : activeTask->inputs) { FileMRUFreeIconInput(input); }
        delete activeTask;
        activeTask = nullptr;
    }
}
static ListIconTask* ListIconTask_Create(HWND, bool, void (*)(void*, bool, LVITEMW*), void (*)(void*)) {
    if (rows.empty() || failTask) { return nullptr; }
    try { return new ListIconTask{std::vector<void*>(rows.size())}; }
    catch (const std::bad_alloc&) { return nullptr; }
}
static void ListIconTask_SetInput(ListIconTask* task, int index, void* input) { task->inputs[index] = input; }
static void ListIconTask_Start(ListIconTask* task) { activeTask = task; }

static int TestGetNextItem(HWND, int, UINT) { return selectedRow; }
static BOOL TestGetItem(HWND, LVITEMW* item) {
    if (failGet || item->iItem < 0 || static_cast<size_t>(item->iItem) >= rows.size()) { return FALSE; }
    if (redirectGet) { item->pszText = rows[item->iItem].data(); }
    else { StringCchCopyW(item->pszText, item->cchTextMax, rows[item->iItem].c_str()); }
    return TRUE;
}
static int TestInsert(HWND, LVITEMW* item) {
    if (item->iItem == failInsert) { return -1; }
    rows.emplace_back(item->pszText);
    if (reenterInsert) {
        reenterInsert = false;
        _FileMRU_UpdateView(nullptr, nullptr);
    }
    return item->iItem;
}
static BOOL TestDeleteAll(HWND) {
    if (failClear) { return FALSE; }
    rows.clear();
    return TRUE;
}
static UINT TestCount(HWND) { return static_cast<UINT>(rows.size()); }
static UINT TestSelectedCount(HWND) { return selectedRow >= 0 ? 1U : 0U; }
static UINT TestTopIndex(HWND) { return 0; }
static BOOL TestSetColumnWidth(HWND, int, int) {
    if (reenterColumn) {
        reenterColumn = false;
        _FileMRU_UpdateView(nullptr, nullptr);
    }
    return TRUE;
}
static BOOL TestSetItemState(HWND, int, UINT, UINT) {
    if (reenterSelection) {
        reenterSelection = false;
        _FileMRU_UpdateView(nullptr, nullptr);
    }
    return TRUE;
}
#undef ListView_GetNextItem
#undef ListView_GetItem
#undef ListView_InsertItem
#undef ListView_DeleteAllItems
#undef ListView_GetItemCount
#undef ListView_GetSelectedCount
#undef ListView_GetTopIndex
#undef ListView_SetColumnWidth
#undef ListView_SetItemState
#define ListView_GetNextItem TestGetNextItem
#define ListView_GetItem TestGetItem
#define ListView_InsertItem TestInsert
#define ListView_DeleteAllItems TestDeleteAll
#define ListView_GetItemCount TestCount
#define ListView_GetSelectedCount TestSelectedCount
#define ListView_GetTopIndex TestTopIndex
#define ListView_SetColumnWidth TestSetColumnWidth
#define ListView_SetItemState TestSetItemState

static HPATHL TestPathAllocate(LPCWSTR text) {
    if (failPathAllocation) { return nullptr; }
    return Path_Allocate(text);
}
#if MRU_TEXT_PATH
static bool TestPathAbsolute(std::wstring& path, bool expand) {
    if (throwAbsolute) { throw std::bad_alloc(); }
    return !failAbsolute && Path_AbsoluteFromAppText(path, expand);
}
#else
static HPATHL TestPathCopy(HPATHL path) {
    if (failPathCopy) { return nullptr; }
    return Path_Copy(path);
}
#if !MRU_TEXT_RESULT
static LPWSTR TestPathWriteAccessBuf(HPATHL path, size_t length) {
    return Path_WriteAccessBuf(path, failResultGrowth ? 0 : length);
}
#endif
static bool TestPathAbsolute(HPATHL path, bool expand) {
    if (throwAbsolute) { throw std::bad_alloc(); }
    return !failAbsolute && Path_AbsoluteFromAppChecked(path, expand);
}
#endif
static void TestPathRelease(HPATHL path) {
    if (path) { ++pathReleases; }
    Path_Release(path);
}
#define Path_Allocate TestPathAllocate
#if MRU_TEXT_PATH
#define Path_AbsoluteFromAppText TestPathAbsolute
#else
#define Path_Copy TestPathCopy
#if !MRU_TEXT_RESULT
#define Path_WriteAccessBuf TestPathWriteAccessBuf
#endif
#define Path_AbsoluteFromAppChecked TestPathAbsolute
#endif
#define Path_Release TestPathRelease

static bool MRU_FindPath(LPMRULIST, LPCWSTR, int* item) { *item = currentRow; return currentRow >= 0; }
static bool MRU_Delete(LPMRULIST, int item) { deleted = item; return true; }
static bool IsYesOkay(INT_PTR answer) { return LOWORD(answer) == IDOK || LOWORD(answer) == IDYES; }
static LONG InfoBoxLng(UINT, LPCWSTR, UINT) {
    if (reenterConfirmation) {
        reenterConfirmation = false;
        _FileMRU_UpdateView(nullptr, nullptr);
    }
    return IDYES;
}
static DWORD InfoBoxLastError(LPCWSTR, DWORD error) { ++errors; lastError = error; return error; }
static void DialogEnableControl(HWND, int id, bool enabled) {
    if (id == IDOK) { enabledOK = enabled; }
    if (id == IDC_REMOVE) { enabledRemove = enabled; }
}
static int parentChecks;
#if MRU_TEXT_PATH
using TestFolder = LPCWSTR;
#define TEST_FOLDER(path) Path_Get(path)
static bool _FindExistingParentDir(std::wstring&) { ++parentChecks; return true; }
#else
using TestFolder = HPATHL;
#define TEST_FOLDER(path) (path)
static bool _FindExistingParentDir(HPATHL) { ++parentChecks; return true; }
static void _GetParentDir(HPATHL) {}
#endif
#include "ShellPathMode.inc"
#if STANDARD_SHELL_PATH
static int reveals, folderOpens, clipboardWrites;
static DWORD revealError, folderError;
static bool revealSuccess, failShellPreparation;
static bool _ShellRevealInExplorer(LPCWSTR, DWORD* error) {
    ++reveals; *error = revealError; return revealSuccess;
}
static bool _ShellOpenFolderInExplorer(HWND, TestFolder, DWORD* error) {
    ++folderOpens; *error = folderError; return folderError == ERROR_SUCCESS;
}
#else
static bool ShellRevealInExplorer(HPATHL) { return true; }
static bool _ShellOpenFolderInExplorer(HWND, HPATHL) { return true; }
#endif
#include "ShellPath.inc"
#if STANDARD_SHELL_PATH
static int parseCalls, selectCalls, freeCalls, shellCalls;
static bool parseSuccess = true;
static std::wstring shellArgument;
static HPATHL mutateOnParse;
static HRESULT TestParse(LPCWSTR path, IBindCtx*, PIDLIST_ABSOLUTE* pidl, SFGAOF, SFGAOF*) {
    ++parseCalls;
    if (mutateOnParse) { Path_Reset(mutateOnParse, L"changed"); }
    shellArgument = path;
    *pidl = parseSuccess ? reinterpret_cast<PIDLIST_ABSOLUTE>(1) : nullptr;
    return parseSuccess ? S_OK : E_FAIL;
}
static HRESULT TestSelect(PCIDLIST_ABSOLUTE, UINT, PCUITEMID_CHILD_ARRAY, DWORD) { ++selectCalls; return S_OK; }
static void TestFree(PIDLIST_ABSOLUTE) { ++freeCalls; }
static HINSTANCE TestShellExecute(HWND, LPCWSTR, LPCWSTR path, LPCWSTR, LPCWSTR, INT) {
    ++shellCalls; shellArgument = path; return reinterpret_cast<HINSTANCE>(33);
}
#define _ShellRevealInExplorer RealShellReveal
#define ShellRevealInExplorer RealShellRevealPublic
#define _ShellOpenFolderInExplorer RealShellOpenFolder
#define SHParseDisplayName TestParse
#define SHOpenFolderAndSelectItems TestSelect
#define ILFree TestFree
#define ShellExecuteW TestShellExecute
#include "ShellActions.inc"
#undef _ShellRevealInExplorer
#undef ShellRevealInExplorer
#undef _ShellOpenFolderInExplorer
#undef SHParseDisplayName
#undef SHOpenFolderAndSelectItems
#undef ILFree
#undef ShellExecuteW
static DWORD TestPathForShell(LPCWSTR path, std::wstring& result) {
    return failShellPreparation ? ERROR_OUTOFMEMORY : _PathForShell(path, result);
}
#define _PathForShell TestPathForShell
static bool TestClipboard(HWND, LPCWSTR, size_t) { ++clipboardWrites; return true; }
#else
static bool TestClipboard(HWND, LPCWSTR, size_t) { return true; }
#endif
#define SetClipboardText TestClipboard
static bool OpenFileDlg(HWND, std::wstring& path, LPCWSTR) {
    if (reenterBrowse) {
        reenterBrowse = false;
        _FileMRU_UpdateView(nullptr, nullptr);
    }
    if (!browseOK) { return false; }
    path = browseResult;
    return true;
}
#if MRU_TEXT_RESULT && !MRU_TEXT_PATH
static bool TestPathIsExistingFile(HPATHL path) {
    bool const result = Path_IsExistingFile(path);
    if (result && failPublication) { failPublication = false; failNew = 1; }
    return result;
}
#define Path_IsExistingFile TestPathIsExistingFile
#endif
static LONG_PTR TestWindowLongPtr(HWND, int) { return reinterpret_cast<LONG_PTR>(dialogData); }
#undef GetWindowLongPtr
#define GetWindowLongPtr TestWindowLongPtr
static BOOL TestEndDialog(HWND, INT_PTR) { ++ended; return TRUE; }
#define EndDialog TestEndDialog
static void TestSendCommand(HWND, int) { ++updates; }
#undef SendWMCommand
#define SendWMCommand TestSendCommand

#if MRU_TEXT_RESULT
static INT_PTR CALLBACK FileMRUDlgProc(HWND, UINT, WPARAM, LPARAM) { return FALSE; }
static INT_PTR TestThemedDialog(HINSTANCE, LPCWSTR, HWND, DLGPROC, LPARAM);
#define ThemedDialogBoxParam TestThemedDialog
#endif
#include "MRUDialog.inc"
#if MRU_TEXT_RESULT
static bool acceptDialog;
static INT_PTR TestThemedDialog(HINSTANCE, LPCWSTR, HWND, DLGPROC, LPARAM parameter) {
    void* const previousData = dialogData;
    dialogData = reinterpret_cast<void*>(parameter);
    auto* const data = static_cast<FileMRUDialogData*>(dialogData);
    data->ready = true;
    int const previousEnded = ended;
    if (acceptDialog) { _FileMRU_HandleSelection(nullptr, nullptr, IDOK); }
    dialogData = previousData;
    return ended != previousEnded ? IDOK : IDCANCEL;
}
#endif

static int failures;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #expr); ++failures; } } while (0)

int main()
{
    Globals.hndlProcessHeap = GetProcessHeap();
    WCHAR executable[MAX_PATH]{};
    CHECK(GetModuleFileNameW(nullptr, executable, ARRAYSIZE(executable)) > 0);
    Paths.ModuleDirectory = executable;
    Paths.ModuleDirectory.resize(Paths.ModuleDirectory.find_last_of(L"\\/"));
    MRULIST mru{};
    std::wstring first = executable;
    std::wstring second = L"C:\\missing\\file.txt";
    mru.iSize = 3;
    mru.pszItems[0] = first.data();
    mru.pszItems[1] = second.data();
    Globals.pFileMRU = &mru;
#if MRU_TEXT_RESULT
    resultPath = L"old";
    FileMRUDialogData data = { &resultPath, nullptr, 0, false, false };
#else
    resultPath = Path_Allocate(L"old");
    CHECK(resultPath != nullptr);
    FileMRUDialogData data = { resultPath, nullptr, 0, false, false };
#endif
    dialogData = &data;

    HPATHL shellInput = Path_Allocate(L"\\\\?\\UNC\\server\\share\\file.txt");
#if STANDARD_SHELL_PATH
    std::wstring shellResult = L"previous";
    CHECK(_PathForShell(Path_Get(shellInput), shellResult) == ERROR_SUCCESS && shellResult == L"\\\\server\\share\\file.txt");
    Path_Release(shellInput);
    shellInput = Path_Allocate(L"\\\\?\\C:\\long-directory\\file.txt");
    CHECK(_PathForShell(Path_Get(shellInput), shellResult) == ERROR_SUCCESS && shellResult == L"C:\\long-directory\\file.txt");
    Path_Release(shellInput);
    shellInput = Path_Allocate(L"C:\\long-directory\\file.txt");
    shellResult = L"previous";
    failNew = 1;
    CHECK(_PathForShell(Path_Get(shellInput), shellResult) == ERROR_OUTOFMEMORY && !failNew);
    CHECK(shellResult == L"previous");
    CHECK(_PathForShell(nullptr, shellResult) == ERROR_INVALID_PARAMETER);
    DWORD shellError = ERROR_SUCCESS;
    mutateOnParse = shellInput;
    CHECK(RealShellReveal(Path_Get(shellInput), &shellError) && shellError == ERROR_SUCCESS);
    CHECK(shellArgument == L"C:\\long-directory\\file.txt" && selectCalls == 1 && freeCalls == 1);
    mutateOnParse = nullptr;
    parseSuccess = false;
    CHECK(!RealShellReveal(Path_Get(shellInput), &shellError) && shellError == ERROR_SUCCESS);
    parseSuccess = true;
    CHECK(RealShellOpenFolder(nullptr, TEST_FOLDER(shellInput), &shellError) && shellError == ERROR_SUCCESS);
    CHECK(shellCalls == 1 && shellArgument == L"changed");
    Path_Reset(shellInput, L"C:\\long-directory\\file.txt");
    failNew = 1;
    CHECK(!RealShellOpenFolder(nullptr, TEST_FOLDER(shellInput), &shellError) && shellError == ERROR_OUTOFMEMORY && !failNew);
    CHECK(shellCalls == 1);
    failNew = 1;
    CHECK(!RealShellReveal(Path_Get(shellInput), &shellError) && shellError == ERROR_OUTOFMEMORY && !failNew);
    CHECK(parseCalls == 2);
    int const beforePublicError = errors;
    failNew = 1;
    CHECK(!RealShellRevealPublic(Path_Get(shellInput)) && errors == beforePublicError + 1 && lastError == ERROR_OUTOFMEMORY);
#else
    WCHAR shellBuffer[PATHLONG_MAX_CCH]{};
    CHECK(wcscmp(_PathForShell(shellInput, shellBuffer, ARRAYSIZE(shellBuffer)),
                 L"\\\\server\\share\\file.txt") == 0);
#endif
    Path_Release(shellInput);
    std::wstring longShellPath = L"\\\\?\\C:\\";
    longShellPath.resize(PATHLONG_MAX_CCH + 10, L'x');
    shellInput = Path_Allocate(longShellPath.c_str());
#if STANDARD_SHELL_PATH
    CHECK(_PathForShell(Path_Get(shellInput), shellResult) == ERROR_SUCCESS);
    CHECK(shellResult == longShellPath.substr(4));
#else
    LPCWSTR const prepared = _PathForShell(shellInput, shellBuffer, ARRAYSIZE(shellBuffer));
    CHECK(prepared && wcslen(prepared) == PATHLONG_MAX_CCH - 1);
#endif
    Path_Release(shellInput);

    std::wstring text;
    CHECK(_FileMRU_ReadEntry(0, text) == ERROR_SUCCESS && text == first);
    std::wstring exact(PATHLONG_MAX_CCH, L'x');
    mru.pszItems[0] = exact.data();
    CHECK(_FileMRU_ReadEntry(0, text) == ERROR_SUCCESS && text == exact);
    exact.push_back(L'x');
    mru.pszItems[0] = exact.data();
    CHECK(_FileMRU_ReadEntry(0, text) == ERROR_INSUFFICIENT_BUFFER);
    mru.pszItems[0] = first.data();

    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(rows.size() == 2 && rows[0] == first && rows[1] == second);
    CHECK(activeTask && activeTask->inputs.size() == 2);
    CHECK(activeTask && *static_cast<std::wstring*>(activeTask->inputs[0]) == first);
    CHECK(enabledOK && enabledRemove);
    failTask = true;
    int const beforeTaskLog = diagnostics;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(data.ready && rows.size() == 2 && !activeTask && diagnostics == beforeTaskLog + 1);
    failTask = false;
    reenterInsert = true;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(!reenterInsert && rows.size() == 2 && activeTask && activeTask->inputs.size() == 2);
    reenterSelection = true;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(!reenterSelection && rows.size() == 2 && activeTask && activeTask->inputs.size() == 2);
    reenterColumn = true;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(!reenterColumn && rows.size() == 2 && activeTask && activeTask->inputs.size() == 2);
    failClear = true;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(!data.ready && !enabledOK && !enabledRemove);
    selectedRow = 0;
    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
    CHECK(ended == 0 && deleted == -1);
    failClear = false;
    _FileMRU_UpdateView(nullptr, nullptr);
    failInsert = 1;
    int const beforeLog = diagnostics;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(rows.empty() && !enabledOK && !enabledRemove && diagnostics == beforeLog + 1);
    failInsert = -1;
    failNew = 1;
    _FileMRU_UpdateView(nullptr, nullptr);
    CHECK(failNew == 0 && rows.empty() && !enabledOK);
    _FileMRU_UpdateView(nullptr, nullptr);

    selectedRow = 0;
#if MRU_TEXT_RESULT
    std::wstring wrapperResult = L"previous";
    CHECK(!FileMRUDlg(nullptr, wrapperResult) && wrapperResult == L"previous");
    acceptDialog = true;
    CHECK(FileMRUDlg(nullptr, wrapperResult) && wrapperResult == executable);
    acceptDialog = false;
    ended = 0;
#endif
#if STANDARD_SHELL_PATH
    int const beforeShellError = errors;
    failShellPreparation = true;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_COPY_FULLPATH));
    CHECK(clipboardWrites == 0 && errors == beforeShellError + 1 && lastError == ERROR_OUTOFMEMORY);
    failShellPreparation = false;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_COPY_FULLPATH));
    CHECK(clipboardWrites == 1);
    revealError = ERROR_OUTOFMEMORY;
    int const beforeParents = parentChecks;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_OPEN_FOLDER));
    CHECK(reveals == 1 && parentChecks == beforeParents && folderOpens == 0);
    CHECK(errors == beforeShellError + 2 && lastError == ERROR_OUTOFMEMORY);
    revealError = ERROR_SUCCESS;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_OPEN_FOLDER));
    CHECK(reveals == 2 && parentChecks == beforeParents + 1 && folderOpens == 1);
    folderError = ERROR_OUTOFMEMORY;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_OPEN_FOLDER));
    CHECK(errors == beforeShellError + 3 && lastError == ERROR_OUTOFMEMORY);
    folderError = ERROR_SUCCESS;
#endif
#if MRU_TEXT_PATH
    std::wstring path = L"unchanged";
    int item = -1;
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_SUCCESS && item == 0 && path == executable);
    redirectGet = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_SUCCESS && path == executable);
    redirectGet = false;
    std::wstring const listed = rows[0];
    rows[0] = L" \"" + listed + L"\" ";
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_SUCCESS && path == executable);
    rows[0] = L"\"\"";
    path = L"unchanged";
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_GEN_FAILURE && path == L"unchanged");
    rows[0] = listed;
    failGet = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_GEN_FAILURE && path == L"unchanged");
    failGet = false;
    failAbsolute = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_GEN_FAILURE && path == L"unchanged");
    failAbsolute = false;
    throwAbsolute = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_OUTOFMEMORY && path == L"unchanged");
    throwAbsolute = false;
    int outOfMemory = 0;
    for (int failAt = 1;; ++failAt) {
        path = L"unchanged";
        failNew = failAt;
        DWORD const result = _FileMRU_GetSelectedPath(nullptr, path, &item);
        bool const reachedEnd = failNew != 0;
        failNew = 0;
        if (reachedEnd) {
            CHECK(result == ERROR_SUCCESS && path == executable);
            break;
        }
        CHECK((result == ERROR_OUTOFMEMORY || result == ERROR_GEN_FAILURE) && path == L"unchanged");
        if (result == ERROR_OUTOFMEMORY) { ++outOfMemory; }
    }
    CHECK(outOfMemory > 0);
    rows[0].assign(PATHLONG_MAX_CCH + 1, L'x');
    CHECK(_FileMRU_GetSelectedPath(nullptr, path, &item) == ERROR_INSUFFICIENT_BUFFER && path == executable);
    _FileMRU_UpdateView(nullptr, nullptr);

    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
    CHECK(ended == 1 && resultPath == executable);
#else
    HPATHL path = nullptr;
    int item = -1;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_SUCCESS && item == 0);
    CHECK(path && wcscmp(Path_Get(path), executable) == 0);
    Path_Release(path);
    redirectGet = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_SUCCESS);
    Path_Release(path);
    redirectGet = false;
    failGet = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_GEN_FAILURE && !path);
    failGet = false;
    failPathAllocation = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_OUTOFMEMORY && !path);
    failPathAllocation = false;
    failAbsolute = true;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_GEN_FAILURE && !path);
    failAbsolute = false;
    throwAbsolute = true;
    int const releasesBeforeThrow = pathReleases;
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_OUTOFMEMORY && !path);
    CHECK(pathReleases == releasesBeforeThrow + 1);
    throwAbsolute = false;
    rows[0].assign(PATHLONG_MAX_CCH + 1, L'x');
    CHECK(_FileMRU_GetSelectedPath(nullptr, &path, &item) == ERROR_INSUFFICIENT_BUFFER && !path);
    _FileMRU_UpdateView(nullptr, nullptr);

#if MRU_TEXT_RESULT
    failPublication = true;
#else
    failResultGrowth = true;
#endif
    int const errorsBeforePublish = errors;
    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
    CHECK(ended == 0 && deleted == -1 && errors == errorsBeforePublish + 1 && lastError == ERROR_OUTOFMEMORY);
#if MRU_TEXT_RESULT
    CHECK(resultPath == L"old" && !failPublication && !failNew);
#else
    CHECK(wcscmp(Path_Get(resultPath), L"old") == 0);
    failResultGrowth = false;
#endif
    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
#if MRU_TEXT_RESULT
    CHECK(ended == 1 && resultPath == executable);
#else
    CHECK(ended == 1 && wcscmp(Path_Get(resultPath), executable) == 0);
#endif
#endif

    selectedRow = 1;
    reenterConfirmation = true;
    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
    CHECK(!reenterConfirmation && deleted == -1);
    currentRow = 1;
    _FileMRU_HandleSelection(nullptr, nullptr, IDC_REMOVE);
    CHECK(deleted == -1);
    currentRow = -1;
    _FileMRU_HandleSelection(nullptr, nullptr, IDC_REMOVE);
    CHECK(deleted == 1);
    deleted = -1;
    browseOK = true;
    browseResult = first;
    reenterBrowse = true;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_BROWSE_RENAMED) && deleted == -1);
#if !MRU_TEXT_PATH
    failPathCopy = true;
    CHECK(!_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_BROWSE_RENAMED) && deleted == -1);
    failPathCopy = false;
#endif
    CHECK(_FileMRU_HandleContextCmd(nullptr, nullptr, IDC_MRU_BROWSE_RENAMED) && deleted == 1);
#if MRU_TEXT_RESULT
    CHECK(resultPath == executable);
#else
    CHECK(wcscmp(Path_Get(resultPath), executable) == 0);
#endif

    data.closed = true;
    int const oldUpdates = updates;
    _FileMRU_HandleSelection(nullptr, nullptr, IDOK);
    CHECK(updates == oldUpdates);
    ListIconTask_Cancel(nullptr);
#if !MRU_TEXT_RESULT
    Path_Release(resultPath);
#endif
    if (failures) { return 1; }
    std::puts("File MRU dialog checks passed");
    return 0;
}
