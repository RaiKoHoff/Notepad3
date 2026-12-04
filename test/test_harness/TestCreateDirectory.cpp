#include <windows.h>
#include <shlobj.h>
#include <strsafe.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <tuple>

#pragma comment(lib, "shell32.lib")

// Exercise the production Path_CreateDirectoryExPath and its three result-checking callers
// (extracted from the sources) against the real file system. Only the PathLib/string
// handle layer and UI hooks are stubbed; SHCreateDirectoryExW is forwarded to the real
// API unless a raw Win32 status is injected for failures that cannot be reproduced reliably.

struct TestPath {
    std::wstring value;
};
using HPATHL = TestPath*;
#define PTHAPI __stdcall
#define COUNTOF(ar) ARRAYSIZE(ar)
#define MAX_PATH_EXPLICIT MAX_PATH
#define IS_VALID_HANDLE(HNDL) ((HNDL) && ((HNDL) != INVALID_HANDLE_VALUE))
#define PathGet(HPTH) ((HPTH)->value.c_str())

static int g_inject = -1; // >= 0: status returned by SHCreateDirectoryExW without touching the file system
static int g_createFileCalls = 0;
static int g_infoBoxCalls = 0;
static DWORD g_openError = 0;
static DWORD g_reportedError = 0;
static WCHAR g_reportedMessage[1024] = {};
static bool g_failMessageAllocation = false;
static bool g_failNextNew = false;
static HANDLE g_wrapperFile = INVALID_HANDLE_VALUE;
static DWORD g_wrapperError = ERROR_ACCESS_DENIED;
static std::wstring g_snapshotDir;

void* operator new(size_t size)
{
    if (g_failNextNew) {
        g_failNextNew = false;
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) {
        return memory;
    }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

static int WINAPI TestSHCreateDirectoryExW(HWND hwnd, LPCWSTR path, const SECURITY_ATTRIBUTES* sa)
{
    if (g_inject >= 0) {
        return g_inject;
    }
    return ::SHCreateDirectoryExW(hwnd, path, sa);
}
#define SHCreateDirectoryExW TestSHCreateDirectoryExW

static HPATHL Path_Allocate(LPCWSTR s) { return new TestPath{ s ? s : L"" }; }
static void Path_Release(HPATHL p) { delete p; }
[[maybe_unused]] static HPATHL Path_Copy(const HPATHL p) { return new TestPath{ p->value }; }
[[maybe_unused]] static bool Path_IsNotEmpty(const HPATHL p) { return !p->value.empty(); }
static LPCWSTR Path_Get(HPATHL p) { return p ? p->value.c_str() : nullptr; }
static bool Path_Append(HPATHL p, LPCWSTR s) {
    if (!p->value.empty() && p->value.back() != L'\\') {
        p->value += L'\\';
    }
    p->value += s;
    return true;
}
static bool Path_AppendText(std::wstring& path, LPCWSTR more) {
    TestPath p{ path };
    Path_Append(&p, more);
    path = p.value;
    return true;
}
[[maybe_unused]] static void Path_RemoveFileSpec(HPATHL p) {
    size_t const pos = p->value.find_last_of(L'\\');
    p->value.resize(pos == std::wstring::npos ? 0 : pos);
}
static LPCWSTR Path_FindFileNamePath(LPCWSTR path) {
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? separator + 1 : path;
}
static void PrependLongPathPrefix(HPATHL) {}
static DWORD Path_GetFileAttributesPath(LPCWSTR path) { return GetFileAttributesW(path); }
static bool IsExistingDirectory(DWORD attr) {
    return (attr != INVALID_FILE_ATTRIBUTES) && (attr & FILE_ATTRIBUTE_DIRECTORY);
}
[[maybe_unused]] static bool Path_IsExistingFile(const HPATHL p) {
    DWORD const attr = GetFileAttributesW(p->value.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}
static HANDLE Path_CreateFile(const HPATHL p, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                              DWORD creation, DWORD attrs, HANDLE tmpl) {
    ++g_createFileCalls;
    if (g_openError) {
        SetLastError(g_openError);
        return INVALID_HANDLE_VALUE;
    }
    return CreateFileW(p->value.c_str(), access, share, sa, creation, attrs, tmpl);
}
static void Path_GetDisplayName(LPWSTR buf, size_t cch, const HPATHL p, LPCWSTR, bool) {
    StringCchCopyW(buf, cch, p->value.c_str());
    SetLastError(ERROR_INVALID_PARAMETER);
    g_failNextNew = g_failMessageAllocation;
}
static void InfoBoxLastError(LPCWSTR message, DWORD error) {
    ++g_infoBoxCalls;
    g_reportedError = error ? error : GetLastError();
    StringCchCopyW(g_reportedMessage, ARRAYSIZE(g_reportedMessage), message);
}
static bool CanAccessPath(LPCWSTR, DWORD) { return true; }
static bool _GetDropSnapshotDir(std::wstring& directory) { directory = g_snapshotDir; return true; }

static HANDLE WINAPI TestWrapperCreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) {
    SetLastError(g_wrapperError);
    return g_wrapperFile;
}
static BOOL WINAPI TestWrapperMoveFileExW(LPCWSTR, LPCWSTR, DWORD) {
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}
static void TestWrapperPathRelease(HPATHL path) {
    Path_Release(path);
    SetLastError(ERROR_INVALID_HANDLE);
}
#define Path_CreateFilePath TestPathCreateFileWrapper
#define CreateFileW TestWrapperCreateFileW
#define Path_Release TestWrapperPathRelease
#include "PathLibCreateFile.inc"
#undef Path_Release
#undef CreateFileW
#undef Path_CreateFilePath

#define Path_MoveFileEx TestPathMoveFileExWrapper
#define MoveFileExW TestWrapperMoveFileExW
#define Path_Release TestWrapperPathRelease
#include "PathLibMoveFile.inc"
#undef Path_Release
#undef MoveFileExW
#undef Path_MoveFileEx

#include "PathLibCreateDirectory.inc"
#include "ReportIniFileError.inc"
#if INI_CREATE_TEXT
static bool StrIsEmpty(LPCWSTR s) { return !s || !*s; }
static void DiagLog(LPCWSTR, ...) {}
static bool IsExistingFile(DWORD attr) {
    return (attr != INVALID_FILE_ATTRIBUTES) && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}
static std::wstring_view Path_DirectoryViewText(LPCWSTR path) {
    LPCWSTR const separator = wcsrchr(path, L'\\');
    return separator ? std::wstring_view(path, static_cast<size_t>(separator - path)) : std::wstring_view();
}
static HANDLE Path_CreateFilePath(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                                  DWORD creation, DWORD attrs, HANDLE tmpl) {
    TestPath p{ path };
    return Path_CreateFile(&p, access, share, sa, creation, attrs, tmpl);
}
static void Path_GetDisplayNamePath(LPWSTR buf, DWORD cch, LPCWSTR path, LPCWSTR, bool) {
    TestPath p{ path };
    Path_GetDisplayName(buf, cch, &p, nullptr, true);
}
#endif
#include "CreateIniFile.inc"
#if INI_CREATE_TEXT
static bool _CreateIniFilePath(const HPATHL ini, DWORD* size) { return CreateIniFile(Path_Get(ini), size); }
#endif
#include "BuildSnapshotPath.inc"

static bool RecreateDirectory(HPATHL hdir_path)
{
    [[maybe_unused]] std::wstring const directory(Path_Get(hdir_path));
    bool bDirCreated = false;
#include "RecreateDirectory.inc"
    return bDirCreated;
}

namespace fs = std::filesystem;

int wmain()
{
    WCHAR tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);
    fs::path const root = fs::path(tmp) / (L"np3-createdir-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()));
    fs::create_directories(root);

    int failures = 0;
    auto check = [&](const char* name, bool ok) {
        if (!ok) {
            std::cerr << "FAIL: " << name << '\n';
            ++failures;
        }
    };

    fs::path const existingDir = root / L"existing";
    fs::path const conflictFile = root / L"conflict";
    fs::create_directories(existingDir);
    { HANDLE h = CreateFileW(conflictFile.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); CloseHandle(h); }

    HRESULT const hrExists = HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
    HRESULT const hrFileExists = HRESULT_FROM_WIN32(ERROR_FILE_EXISTS);

    // ---- Path_CreateDirectoryExPath contract ----
    auto create = [&](const std::wstring& path, int inject = -1) {
        g_inject = inject;
        HRESULT const hr = Path_CreateDirectoryExPath(path.c_str());
        g_inject = -1;
        return hr;
    };
    fs::path const newDir = root / L"new" / L"nested";
    check("created: S_OK", create(newDir.wstring()) == S_OK);
    check("created: directory exists", fs::is_directory(newDir));
    check("existing directory: ERROR_ALREADY_EXISTS", create(existingDir.wstring()) == hrExists);
    check("conflicting file: ERROR_FILE_EXISTS, failure", create(conflictFile.wstring()) == hrFileExists && FAILED(hrFileExists));
    check("path below a file: failure", FAILED(create((conflictFile / L"sub").wstring())));
    check("relative path: failure", create(L"relative\\path") == HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME));
    check("illegal characters: failure", FAILED(create((root / L"a?b").wstring())));
    check("injected access denied", create(existingDir.wstring(), ERROR_ACCESS_DENIED) == HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED));
    check("injected path not found", create(existingDir.wstring(), ERROR_PATH_NOT_FOUND) == HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND));
    check("injected cancelled", create(existingDir.wstring(), ERROR_CANCELLED) == HRESULT_FROM_WIN32(ERROR_CANCELLED));
    check("injected FILE_EXISTS on a directory", create(existingDir.wstring(), ERROR_FILE_EXISTS) == hrExists);
    check("injected FILE_EXISTS on a file", create(conflictFile.wstring(), ERROR_FILE_EXISTS) == hrFileExists);
    check("injected ALREADY_EXISTS on a file", create(conflictFile.wstring(), ERROR_ALREADY_EXISTS) == hrFileExists);

    TestPath wrapperPath{ L"C:\\test.ini" };
    HANDLE const failedFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    check("Path_CreateFilePath preserves open error across temporary path cleanup",
          failedFile == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED);
    g_wrapperFile = reinterpret_cast<HANDLE>(1);
    g_wrapperError = ERROR_ALREADY_EXISTS;
    HANDLE const existingFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, OPEN_ALWAYS, 0, nullptr);
    check("Path_CreateFilePath preserves existing-file success status",
          existingFile == g_wrapperFile && GetLastError() == ERROR_ALREADY_EXISTS);
    g_wrapperError = ERROR_SUCCESS;
    HANDLE const newFile = TestPathCreateFileWrapper(L"C:\\test.ini", GENERIC_READ, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
    check("Path_CreateFilePath preserves new-file success status",
          newFile == g_wrapperFile && GetLastError() == ERROR_SUCCESS);
    bool const moved = TestPathMoveFileExWrapper(L"C:\\source.ini", &wrapperPath, 0);
    check("Path_MoveFileEx preserves move error across temporary path cleanup",
          !moved && GetLastError() == ERROR_ACCESS_DENIED);

    // ---- caller: _BuildSnapshotPath (Notepad3.cpp) ----
    auto snapshot = [&](const std::wstring& dir, int inject = -1) {
        g_snapshotDir = dir;
        g_inject = inject;
        std::wstring snap;
        bool const ok = _BuildSnapshotPath(L"C:\\x\\orig.txt", 0, snap);
        g_inject = -1;
        return ok && snap.find(L"orig.txt") != std::wstring::npos;
    };
    check("snapshot: new directory accepted", snapshot((root / L"snap-new").wstring()));
    check("snapshot: existing directory accepted", snapshot(existingDir.wstring()));
    check("snapshot: conflicting file rejected", !snapshot(conflictFile.wstring()));
    check("snapshot: path below a file rejected", !snapshot((conflictFile / L"sub").wstring()));
    check("snapshot: access denied rejected", !snapshot((root / L"snap-denied").wstring(), ERROR_ACCESS_DENIED));

    // ---- caller: _CreateIniFilePath (Config.cpp) ----
    auto iniFile = [&](const fs::path& dir, int inject = -1) {
        g_inject = inject;
        g_createFileCalls = 0;
        g_infoBoxCalls = 0;
        TestPath ini{ (dir / L"Notepad3.ini").wstring() };
        DWORD size = 123;
        bool const ok = _CreateIniFilePath(&ini, &size);
        g_inject = -1;
        return std::make_tuple(ok, size);
    };
    {
        auto [ok, size] = iniFile(root / L"ini-new");
        check("ini: new directory accepted", ok && size == 0 && fs::exists(root / L"ini-new" / L"Notepad3.ini"));
        auto [ok2, size2] = iniFile(existingDir);
        check("ini: existing directory accepted", ok2 && g_createFileCalls == 1);
        auto [ok3, size3] = iniFile(conflictFile);
        check("ini: conflicting file rejected before file creation", !ok3 && size3 == 0 && g_createFileCalls == 0 && g_infoBoxCalls == 0);
        auto [ok4, size4] = iniFile(root / L"ini-denied", ERROR_ACCESS_DENIED);
        check("ini: access denied rejected before file creation", !ok4 && size4 == 0 && g_createFileCalls == 0 && g_infoBoxCalls == 0);
    }

    auto checkOpenFailure = [&](const fs::path& path, bool existing, bool failAllocation) {
        TestPath ini{ path.wstring() };
        DWORD size = 123;
        g_openError = ERROR_ACCESS_DENIED;
        g_infoBoxCalls = 0;
        g_reportedError = 0;
        g_failMessageAllocation = failAllocation;
        bool const ok = _CreateIniFilePath(&ini, &size);
        g_openError = 0;
        g_failMessageAllocation = false;
        std::wstring const expected = failAllocation ? L"CreateIniFile" :
            L"CreateIniFile(" + ini.value + L"): " +
            (existing ? L"FAILED TO READ FILESIZE!" : L"FAILED TO CREATE INITIAL INI FILE!");
        check("ini: failed open preserves outcome and original error",
              ok == existing && size == (existing ? INVALID_FILE_SIZE : 0) &&
              g_infoBoxCalls == 1 && g_reportedError == ERROR_ACCESS_DENIED &&
              !g_failNextNew && expected == g_reportedMessage);
    };
    checkOpenFailure(existingDir / L"missing.ini", false, false);
    checkOpenFailure(existingDir / L"Notepad3.ini", true, false);
    checkOpenFailure(existingDir / L"missing.ini", false, true);
    checkOpenFailure(existingDir / L"Notepad3.ini", true, true);

    // ---- caller: directory recreation (Notepad3.cpp) ----
    auto recreate = [&](const std::wstring& dir, int inject = -1) {
        g_inject = inject;
        TestPath p{ dir };
        bool const ok = RecreateDirectory(&p);
        g_inject = -1;
        return ok;
    };
    check("recreate: new directory accepted", recreate((root / L"re-new").wstring()));
    check("recreate: existing directory accepted", recreate(existingDir.wstring()));
    check("recreate: conflicting file rejected", !recreate(conflictFile.wstring()));
    check("recreate: access denied rejected", !recreate((root / L"re-denied").wstring(), ERROR_ACCESS_DENIED));

    std::error_code ec;
    fs::remove_all(root, ec);
    if (failures) {
        return 1;
    }
    std::cout << "All create-directory cases passed.\n";
    return 0;
}
