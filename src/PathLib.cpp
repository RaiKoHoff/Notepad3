// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* PathLib.c                                                                   *
*   Implementation for dynamic wide char Long Path handling                   *
*   Based on DynStrg module                                                   *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/

// ============================================================================
// 
// https://docs.microsoft.com/en-us/windows/win32/fileio/naming-a-file
// 
// https://docs.microsoft.com/en-us/windows/win32/fileio/maximum-file-path-limitation
//
// In the Windows API (with some exceptions discussed in the following paragraphs),
// the maximum length for a path is MAX_PATH, which is defined as 260 characters.
// A local path is structured in the following order: drive letter, colon, backslash,
// name components separated by backslashes, and a terminating null character.
// For example, the maximum path on drive D is "D:\some 256-character path string<NUL>"
// where "<NUL>" represents the invisible terminating null character for the current
// system codepage.
// (The characters < > are used here for visual clarity and cannot be part of a valid path string.)
//
// The Windows API has many functions that also have Unicode versions to permit an
// extended-length path for a maximum total path length of 32767 characters.
// This type of path is composed of components separated by backslashes,
// each up to the value returned in the lpMaximumComponentLength parameter of the
// GetVolumeInformation function (this value is commonly 255 characters).
// To specify an extended-length path, use the "\\?\" prefix. For example,
// "\\?\D:\very long path".
//
// The "\\?\" prefix can also be used with paths constructed according to the universal
// naming convention (UNC). To specify such a path using UNC, use the "\\?\UNC\" prefix.
// For example, "\\?\UNC\server\share", where "server" is the name of the computer and
// "share" is the name of the shared folder.
// These prefixes are not used as part of the path itself.
// They indicate that the path should be passed to the system with minimal modification,
// which means that you cannot use forward slashes to represent path separators,
// or a period to represent the current directory, or double dots to represent the
// parent directory. Because you cannot use the "\\?\" prefix with a relative path,
// relative paths are always limited to a total of MAX_PATH characters.
//
// There is no need to perform any Unicode normalization on path and file name strings
// for use by the Windows file I/O API functions because the file system treats path and
// file names as an opaque sequence of WCHARs. Any normalization that your application
// requires should be performed with this in mind, external of any calls to related
// Windows file I/O API functions.
//
// When using an API to create a directory, the specified path cannot be so long that you
// cannot append an 8.3 file name (that is, the directory name cannot exceed MAX_PATH minus 12).
//
// The shell and the file system have different requirements.
// It is possible to create a path with the Windows API that the shell user interface
// is not able to interpret properly.
//
// ============================================================================

// ============================================================================
// TODO: if (OptInRemovedMaxPathLimit()) {}
// https://docs.microsoft.com/de-de/windows/win32/api/fileapi/nf-fileapi-getfileattributesa
// 
// These are the directory management functions that no longer have MAX_PATH restrictions
// if you opt - in to long path behavior : 
// - CreateDirectoryW
// - CreateDirectoryExW
// - GetCurrentDirectoryW
// - RemoveDirectoryW
// - SetCurrentDirectoryW
//
// These are the file management functions that no longer have MAX_PATH restrictions
// if you opt - in to long path behavior :
// - CopyFileW
// - CopyFile2
// - CopyFileExW
// - CreateFileW
// - CreateFile2
// - CreateHardLinkW
// - CreateSymbolicLinkW
// - DeleteFileW
// - FindFirstFileW
// - FindFirstFileExW
// - FindNextFileW
// - GetFileAttributesW
// - GetFileAttributesExW
// - SetFileAttributesW
// - GetShortPathNameW
// - GetFullPathNameW
// - GetLongPathNameW
// - MoveFileW
// - MoveFileExW
// - MoveFileWithProgressW
// - ReplaceFileW
// - SearchPathW
// - FindFirstFileNameW
// - FindNextFileNameW
// - FindFirstStreamW
// - FindNextStreamW
// - GetCompressedFileSizeW
// - GetFinalPathNameByHandleW
// 
// Additional helpers (<stdlib.h> oder <wchar.h>)
// 
// wchar_t *_wfullpath(wchar_t *absPath, const wchar_t *relPath, size_t maxLength);
// 
// errno_t _wmakepath_s(wchar_t *path, size_t sizeInWords, 
//         const wchar_t *drive, const wchar_t *dir, const wchar_t *fname, const wchar_t *ext);
// 
// errno_t _wsplitpath_s(const wchar_t * path, wchar_t * drive, size_t driveNumberOfElements,
//         wchar_t *dir, size_t dirNumberOfElements, wchar_t * fname, size_t nameNumberOfElements,
//         wchar_t * ext, size_t extNumberOfElements);
// 
// ============================================================================

#include <sdkddkver.h>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT _WIN32_WINNT_WIN10
#endif
#ifndef WINVER
#define WINVER _WIN32_WINNT_WIN10
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION NTDDI_WIN10_RS5
#endif


#define NOMINMAX
#define VC_EXTRALEAN 1
#define WIN32_LEAN_AND_MEAN 1
#define CINTERFACE
#include <windows.h>
#include <assert.h>
#include <wchar.h>
#include <ctype.h>
#include <limits.h>
#include <processenv.h>
#include <stdbool.h>
#include <strsafe.h>
#include <fileapi.h>

// get rid of this:
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>

extern "C" {

#include "Dialogs.h"
#include "PathLib.h"

/**************************************************/
/*                                                */
/*              PRIVATE API                       */
/*                                                */
/**************************************************/

#define COUNTOF(ar) ARRAYSIZE(ar)
#define CONSTSTRGLEN(s) (COUNTOF(s) - 1)

// -------------------------------------------------

LPCWSTR const PATHUNC_PREFIX1 = L"\\\\?\\UNC\\";
LPCWSTR const PATHUNC_PREFIX2 = L"\\\\.\\UNC\\";

// TODO: ???
//LPCWSTR const VOLUME_PREFIX = L"\\\\?\\Volume{";

LPCWSTR const PATHLONG_PREFIX = L"\\\\?\\";

LPCWSTR const NETSHARE_PREFIX = L"\\\\";

LPCWSTR const PATHPARENT_PREFIX = L"..\\";

LPCWSTR const PATHDSPL_INFIX = L" ... ";

LPCWSTR const PATH_CSIDL_MYDOCUMENTS = L"%CSIDL:MYDOCUMENTS%";
LPCWSTR const PATH_CSIDL_DESKTOP     = L"%CSIDL:DESKTOP%";
LPCWSTR const PATH_CSIDL_FAVORITES   = L"%CSIDL:FAVORITES%";


// TODO: ...
#define limit_len(len) (((len) < PATHLONG_MAX_CCH) ? (len) : (PATHLONG_MAX_CCH - 1))


#define IS_VALID_HANDLE(HNDL) ((HNDL) && ((HNDL) != INVALID_HANDLE_VALUE))

// ----------------------------------------------------------------------------
//
// HPATHL == HSTRINGW  w/o typedef
//
__forceinline HSTRINGW ToHStrgW(HPATHL hpth)
{
    if (!hpth)
        return NULL;
    return (HSTRINGW)hpth;
}

#define PathGet(HPTH) StrgGet((HSTRINGW)HPTH)

// ----------------------------------------------------------------------------


//==== StrSafe extensions =======================================================

__forceinline bool StrIsEmptyW(LPCWSTR s)
{
    return (!s || (*s == L'\0'));
}

//inline size_t StringCchLenA(LPCSTR s, size_t n) {
//  n = (n ? n : STRSAFE_MAX_CCH); size_t len; return (size_t)(!s ? 0 : (SUCCEEDED(StringCchLengthA(s, n, &len)) ? len : n));
//}
__forceinline size_t StringCchLenA(LPCSTR s, const size_t n)
{
    return (s ? strnlen_s(s, (n ? n : STRSAFE_MAX_CCH)) : 0LL);
}

//inline size_t StringCchLenW(LPCWSTR s, size_t n) {
//  n = (n ? n : STRSAFE_MAX_CCH); size_t len; return (size_t)(!s ? 0 : (SUCCEEDED(StringCchLengthW(s, n, &len)) ? len : n));
//}
__forceinline size_t StringCchLenW(LPCWSTR s, const size_t n)
{
    return (s ? wcsnlen_s(s, (n ? n : STRSAFE_MAX_CCH)) : 0LL);
}

#if defined(UNICODE) || defined(_UNICODE)
#define StringCchLen(s, n) StringCchLenW((s), (n))
#else
#define StringCchLen(s, n) StringCchLenA((s), (n))
#endif

// ----------------------------------------------------------------------------

// typesafe min/max
//#define _min_(x,y) (((x) > (y)) ? (y) : (x))
#define _RETCMPMIN_  { return (x > y) ? y : x; }
__forceinline int min_i(const int x, const int y) _RETCMPMIN_
__forceinline size_t min_s(const size_t x, const size_t y) _RETCMPMIN_

//#define _max_(x,y) (((x) < (y)) ? (y) : (x))
#define _RETCMPMAX_  { return (x < y) ? y : x; }
__forceinline int max_i(const int x, const int y) _RETCMPMAX_
__forceinline size_t max_s(const size_t x, const size_t y) _RETCMPMAX_

// ----------------------------------------------------------------------------


__forceinline wchar_t _wcsgetprev(LPCWSTR str, LPCWSTR c)
{
    if (!str)
        return L'\0';
    return (c && (c > str)) ? *(c - 1) : L'\0';
}
__forceinline wchar_t _wcsgetnext(LPCWSTR c)
{
    return (c && *c) ? *(c + 1) : L'\0';
}

static void _PathFixBackslashes(LPWSTR pstrg)
{
    LPWSTR c = wcschr(pstrg, L'/');
    while (c) {
        if ((_wcsgetprev(pstrg, c) == L':') && (_wcsgetnext(c) == L'/')) {
            c += 2;
        }
        else {
            *c = L'\\';
        }
        c = wcschr(c, L'/'); // next
    }
}
// ----------------------------------------------------------------------------

static bool _PathTrimSpace(wchar_t ch)
{
    return (unsigned int)ch <= UCHAR_MAX && isspace((unsigned char)ch) != 0;
}

static bool _PathTrim(HSTRINGW string, wchar_t ch, bool trimLeft, bool trimRight)
{
    if (!string) { return false; }
    LPCWSTR text = StrgGet(string);
    if (!text) {
        text = StrgWriteAccessBuf(string, 0);
        if (!text) { return false; }
    }

    std::wstring_view const original(text);
    std::wstring_view result = original;
    if (trimRight) {
        while (!result.empty() && (_PathTrimSpace(result.back()) || result.back() == ch)) {
            result.remove_suffix(1);
        }
    }
    if (trimLeft) {
        while (!result.empty() && (_PathTrimSpace(result.front()) || result.front() == ch)) {
            result.remove_prefix(1);
        }
    }
    size_t const leading = static_cast<size_t>(result.data() - original.data());
    size_t const length = result.size();
    StrgDelete(string, 0, leading);
    StrgDelete(string, length, original.size() - leading - length);
    return true;
}


static bool HasOptInToRemoveMaxPathLimit()
{
    static int s_MaxPathLimitRemoved = -1;

    switch (s_MaxPathLimitRemoved) {

    case -1: {
        // Function pointer to driver function
        BOOLEAN(WINAPI * pRtlAreLongPathsEnabled)(void) = NULL;
        s_MaxPathLimitRemoved = 0; // at least called once
        HMODULE const hNTdllDll = GetModuleHandle(L"ntdll.dll");
        if (hNTdllDll) {
            // get the function pointer to RtlAreLongPathsEnabled
            pRtlAreLongPathsEnabled = (BOOLEAN(WINAPI*)(void))GetProcAddress(hNTdllDll, "RtlAreLongPathsEnabled");
            if (pRtlAreLongPathsEnabled != NULL) {
                s_MaxPathLimitRemoved = pRtlAreLongPathsEnabled() ? 1 : 0;
            }
        }
        return (s_MaxPathLimitRemoved == 1);
    }

    case 1:
        return true;

    default:
        break;
    }
    return false;
}
// ----------------------------------------------------------------------------


// Prefix lifecycle:
//   Added by: Path_Canonicalize() and Path_GetLongPathNameEx() during normalization.
//   Stripped by: Path_NormalizeEx() when bRealPath=true (after GetFinalPathNameByHandleW).
//   Retained when: Path_NormalizeEx() with bRealPath=false, or standalone Canonicalize.
//
// Only activates when RtlAreLongPathsEnabled() is false (no system opt-in) AND
// path length >= MAX_PATH_EXPLICIT (260). On modern Windows 10+ with the long-path
// registry key enabled, this is a no-op.
//
// External code should use PathLib wrapper functions (Path_CreateFile, Path_DeleteFile,
// Path_GetFileAttributes, etc.) rather than calling Win32 APIs directly — the wrappers
// apply the prefix internally via the copy-prefix-call-release pattern.
static void PrependLongPathPrefix(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out); // in place
    if (!hstr_io)
        return;

    if (!HasOptInToRemoveMaxPathLimit()) {
        if (StrgGetLength(hstr_io) >= MAX_PATH_EXPLICIT) {
            // already has long-path prefix (\\?\...) — skip
            if (StrgFind(hstr_io, PATHLONG_PREFIX, 0) == 0) {
                return;
            }
            if (StrgFind(hstr_io, NETSHARE_PREFIX, 0) == 0) {
                // skip device paths (\\.\...) — they already have a prefix
                LPCWSTR const path = StrgGet(hstr_io);
                if (path[2] == L'.') {
                    return;
                }
                // UNC path -- replace leading \\ with \\?\UNC\ prefix
                StrgDelete(hstr_io, 0, wcslen(NETSHARE_PREFIX));
                StrgInsert(hstr_io, 0, PATHUNC_PREFIX1);
            }
            else {
                // drive letter path -- prepend long-path prefix 
                StrgInsert(hstr_io, 0, PATHLONG_PREFIX);
            }
        }
    }
}
// ----------------------------------------------------------------------------

static LPCWSTR _Path_SkipLPPrefixText(LPCWSTR start)
{
    if (wcsstr(start, PATHUNC_PREFIX1) == start) {
        start += wcslen(PATHUNC_PREFIX1) - 1;
    }
    else if (wcsstr(start, PATHLONG_PREFIX) == start) {
        start += wcslen(PATHLONG_PREFIX);
    }
    return start;
}

static LPCWSTR _Path_SkipLPPrefix(const HSTRINGW hpth_str)
{
    return _Path_SkipLPPrefixText(StrgGet(hpth_str));
}
// ----------------------------------------------------------------------------

static void _LogPathFailure(LPCWSTR message)
{
    DWORD const error = GetLastError();
    OutputDebugStringW(message);
    SetLastError(error);
}

static bool _PathReplaceWithCopy(HPATHL destination, LPCWSTR value)
{
    HPATHL const copy = Path_Allocate(value);
    bool const complete = Path_Get(copy) && wcscmp(Path_Get(copy), value) == 0;
    if (complete) { Path_Swap(destination, copy); }
    Path_Release(copy);
    return complete;
}

struct PathDeleter {
    using pointer = HPATHL;
    void operator()(HPATHL path) const noexcept { Path_Release(path); }
};
using OwnedPath = std::unique_ptr<void, PathDeleter>;

static bool _PathAppendChecked(HPATHL path, LPCWSTR more)
{
    if (!path || !more) { return false; }
    if (!*more) { return true; }
    try {
        std::wstring joined(PathGet(path) ? PathGet(path) : L"");
        if (!joined.empty() && joined.back() != L'/' && joined.back() != L'\\' &&
            more[0] != L'/' && more[0] != L'\\') {
            joined.push_back(L'\\');
        }
        joined.append(more);
        OwnedPath const candidate(Path_Allocate(joined.c_str()));
        if (!candidate || !PathGet(candidate.get()) || wcscmp(PathGet(candidate.get()), joined.c_str()) != 0 ||
            !Path_Canonicalize(candidate.get())) {
            _LogPathFailure(L"Path append: preparation failed\n");
            return false;
        }
        Path_Swap(path, candidate.get());
        return true;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path append: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path append: length limit exceeded\n");
    }
    return false;
}

static bool _UnExpandEnvStrgs(HSTRINGW hstr_in_out)
{
    if (!hstr_in_out) {
        return false;
    }
    LPCWSTR env_var_list[] = {
        L"ALLUSERSPROFILE",
        L"APPDATA",
        L"LOCALAPPDATA",
        L"CommonProgramFiles",
        L"TEMP",
        L"USERPROFILE",
        L"COMPUTERNAME",
        L"ProgramFiles",
        L"SystemRoot",
        L"windir",
        L"OneDrive"
    };
    size_t const env_var_cnt = COUNTOF(env_var_list);
    wchar_t      var_strg[64] = { L'\0' };

    try {
        for (size_t i = 0; i < env_var_cnt; ++i) {
            DWORD const len = GetEnvironmentVariableW(env_var_list[i], NULL, 0);
            if (len > 0) {
                std::wstring buf(len, L'\0');
                DWORD const copied = GetEnvironmentVariableW(env_var_list[i], buf.data(), len);
                if (!copied || copied >= len) {
                    continue;
                }
                size_t const hstr_len = StrgGetLength(hstr_in_out);
                if (hstr_len >= len) {
                    LPCWSTR const text = StrgGet(hstr_in_out);
                    if (text && std::wstring_view(text).starts_with(buf.c_str())) {
                        StringCchPrintfW(var_strg, COUNTOF(var_strg), L"%%%s%%", env_var_list[i]);
                        std::wstring result(text);
                        size_t const replacementLength = wcslen(var_strg);
                        size_t pos = 0;
                        do {
                            result.replace(pos, copied, var_strg);
                            pos = result.find(buf.c_str(), pos + replacementLength);
                        } while (pos != std::wstring::npos);
                        if (!_PathReplaceWithCopy((HPATHL)hstr_in_out, result.c_str())) {
                            _LogPathFailure(L"Path environment unexpansion: result copy failed\n");
                            return false;
                        }
                    }
                }
            }
        }
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path environment unexpansion: out of memory\n");
        return false;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path environment unexpansion: length limit exceeded\n");
        return false;
    }
    return true;
}

// ----------------------------------------------------------------------------


static bool _PathCanonicalize(HSTRINGW hstr_in_out)
{
    if (!hstr_in_out) {
        return false;
    }

    LPCWSTR start = _Path_SkipLPPrefix(hstr_in_out);

    LPWSTR const path = StrgWriteAccessBuf(hstr_in_out, 0);
    size_t const   cch = StrgGetAllocLength(hstr_in_out);

    // Replace forward slashes with backslashes
    _PathFixBackslashes(path);

    // Move back to the beginning of the string
    size_t i, j, k;
    i = j = k = (start - path);

    // Skip UNC Path
    while ((path[i] == L'\\') && path[i + 1] == L'\\') {
        i++;
    }
    j = k = i;

    // Parse the entire string
    do {
        // Backslash separator found?
        if (path[i] == L'\\' || path[i] == L'\0') {
            // "." element found?
            if ((i - j) == 1 && wcsncmp(path + j, L".", 1) == 0) {
                // Check whether the pathname is empty?
                if (k == 0) {
                    if (path[i] == L'\0') {
                        path[k++] = L'.';
                    }
                    else if (path[i] == L'\\' && path[i + 1] == L'\0') {
                        path[k++] = L'.';
                        path[k++] = L'\\';
                    }
                }
                else if (k > 1) {
                    // Remove the final slash if necessary
                    if (path[i] == L'\0')
                        k--;
                }
            }
            // ".." element found?
            else if ((i - j) == 2 && wcsncmp(path + j, L"..", 2) == 0) {
                // Check whether the pathname is empty?
                if (k == 0) {
                    path[k++] = L'.';
                    path[k++] = L'.';

                    // Append a slash if necessary
                    if (path[i] == L'\\')
                        path[k++] = L'\\';
                }
                else if (k > 1) {
                    // Search the path for the previous slash
                    for (j = 1; j < k; j++) {
                        if (path[k - j - 1] == L'\\')
                            break;
                    }

                    // Backslash separator found?
                    if (j < k) {
                        if (wcsncmp(path + k - j, L"..", 2) == 0) {
                            path[k++] = L'.';
                            path[k++] = L'.';
                        }
                        else {
                            k = k - j - 1;
                        }

                        // Append a slash if necessary
                        if (k == 0 && path[0] == L'\\')
                            path[k++] = L'\\';
                        else if (path[i] == L'\\')
                            path[k++] = L'\\';
                    }
                    // No slash separator found?
                    else {
                        if (k == 3 && wcsncmp(path, L"..", 2) == 0) {
                            path[k++] = L'.';
                            path[k++] = L'.';

                            // Append a slash if necessary
                            if (path[i] == L'\\')
                                path[k++] = L'\\';
                        }
                        else if (path[i] == L'\0') {
                            k = 0;
                            path[k++] = L'.';
                        }
                        else if (path[i] == L'\\' && path[i + 1] == L'\0') {
                            k = 0;
                            path[k++] = L'.';
                            path[k++] = L'\\';
                        }
                        else {
                            k = 0;
                        }
                    }
                }
            }
            else {
                // Copy directory name
                wmemmove_s(path + k, cch - k, path + j, i - j);

                // Advance write pointer
                k += (i - j);

                // Append a slash if necessary
                if (path[i] == L'\\')
                    path[k++] = L'\\';
            }

            // Move to the next token
            while (path[i] == L'\\')
                i++;
            j = i;
        }

    } while (path[i++] != L'\0');

    // Properly terminate the string with a NULL character
    path[k] = L'\0';

    StrgSanitize(hstr_in_out);

    return true;
}
// ----------------------------------------------------------------------------



// Determines whether a path string refers to the root of a volume.
//
//  Path                      PathXCchIsRoot() 
// ----------------------------------------------------------
//  "c:"                          FALSE          ==
//  "c:\"                         TRUE           ==
//  "c:\path1"                    FALSE          ==
//  "c:\path1\"                   FALSE          --
//  "\path1"                      FALSE   (MSDN DOC) -> TRUE
//  "path1"                       FALSE          ==
//  "\\path1\path2"               TRUE           ==
//  "\\path1\path2\"              FALSE          ==
//  "\\path1\path2\path3"         FALSE          ==
//  "\\path1"                     TRUE           ==
//  "\\path1\"                    FALSE          ==
//  "\\"                          TRUE           ==
//  "\\?\UNC\"                    TRUE           ==
//  "\\?\UNC\path1"               TRUE           ==
//  "\\?\UNC\path1\"              FALSE          ==
//  "\\?\UNC\path1\path2"         TRUE           ==
//  "\\?\UNC\path1\path2\"        FALSE          ==
//  "\\?\UNC\path1\path2\path3"   FALSE          ==
//  "\\?\c:"                      FALSE          ==
//  "\\?\c:\"                     TRUE           ==
//  "\\?\c:\path1"                FALSE          ==
//  "\\?\c:\path1\"               FALSE          --
//  "\\?\Volume{guid}\"           TRUE           
//  "\\?\Volume{guid}"            FALSE          
//  "\\?\Volume{guid}\path1"      FALSE          
//  NULL                          FALSE          ==
//  ""                            FALSE          ==
// ----------------------------------------------------------
//

static LPCWSTR _Path_IsValidUNCText(LPCWSTR path, size_t length, bool* isUNC_out)
{
    if (!path || length == 0) {
        return path;
    }

    LPCWSTR const endz = path + length; // terminating zero (L'\0')
    std::wstring_view rest(path);
    bool isUncOrNetShare = false;

    if (rest.starts_with(PATHUNC_PREFIX1) || rest.starts_with(PATHUNC_PREFIX2)) {
        rest.remove_prefix(wcslen(PATHUNC_PREFIX1));
        isUncOrNetShare = true;
    }

    /// _Path_SkipLPPrefix()
    if (rest.starts_with(PATHLONG_PREFIX)) {
        rest.remove_prefix(wcslen(PATHLONG_PREFIX));
    }

    if (rest.starts_with(NETSHARE_PREFIX)) {
        rest.remove_prefix(wcslen(NETSHARE_PREFIX));
        isUncOrNetShare = true;
    }

    // check for valid net-server prefix
    //     \\<server-name>\<share>\...
    if (isUncOrNetShare) {

        // skip <server-name>
        size_t nextbs = rest.find(L'\\');
        isUncOrNetShare = (nextbs != std::wstring_view::npos && nextbs > 0);
        if (isUncOrNetShare) { rest.remove_prefix(nextbs + 1); }

        // skip <share-name>
        if (isUncOrNetShare) {
            nextbs = rest.find(L'\\');
            isUncOrNetShare = (nextbs != std::wstring_view::npos && nextbs > 0);
            if (isUncOrNetShare) { rest.remove_prefix(nextbs + 1); }
        }
        if (!isUncOrNetShare) {
            if (isUNC_out) { *isUNC_out = false; }
            return endz;
        }
    }

    if (isUNC_out) {
        *isUNC_out = isUncOrNetShare;
    }

    return rest.data();
}
// ----------------------------------------------------------------------------

static LPCWSTR _Path_IsValidUNC(const HPATHL hpth, bool* isUNC_out)
{
    return hpth ? _Path_IsValidUNCText(PathGet(hpth), Path_GetLength(hpth), isUNC_out) : NULL;
}

extern "C++" bool Path_IsValidUNCPath(LPCWSTR path)
{
    bool isUNC = false;
    _Path_IsValidUNCText(path, path ? wcslen(path) : 0, &isUNC);
    return isUNC;
}

//
// needs converted forward slashes
//
static LPCWSTR _Path_SkipRootText(LPCWSTR path, size_t length)
{
    if (!path || length == 0) {
        return path;
    }

    bool                 isUncOrNetShare = false;
    LPCWSTR       start = _Path_IsValidUNCText(path, length, &isUncOrNetShare);
    LPCWSTR const endz = path + length; // terminating zero (L'\0')

    if (*start && (*(start + 1) == L':')) { // has drive letter
        start += 2;
        if ((*start == L'\\') && !isUncOrNetShare) {
            return (start + 1);
        }
        return endz; // invalid root
    }

    // anything else ?
    return start;
}
// ----------------------------------------------------------------------------

static LPCWSTR _Path_SkipRoot(const HPATHL hpth)
{
    if (!hpth) {
        assert(hpth);
        return NULL;
    }
    return _Path_SkipRootText(PathGet(hpth), Path_GetLength(hpth));
}


//=============================================================================
//
//  _Path_IsRelative()
//  TODO: §§§ make LongPath version instead of slicing MAX_PATH
//
static bool _Path_IsRelativeText(LPCWSTR path, size_t length)
{
    if (!path)
        return true; // empty is relative

    LPCWSTR const skip = _Path_SkipLPPrefixText(path);

    if (length >= MAX_PATH_EXPLICIT) {
        WCHAR prefix[MAX_PATH_EXPLICIT + 1];
        wmemcpy(prefix, path, MAX_PATH_EXPLICIT);
        prefix[MAX_PATH_EXPLICIT] = L'\0';
        return PathIsRelativeW(prefix + (skip - path)) != FALSE;
    }
    return PathIsRelativeW(skip) != FALSE;
}

static bool _Path_IsRelative(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    return _Path_IsRelativeText(hstr ? StrgGet(hstr) : NULL, hstr ? StrgGetLength(hstr) : 0);
}
// ----------------------------------------------------------------------------



/**************************************************/
/*                                                */
/*              PUBLIC API                        */
/*                                                */
/**************************************************/

HPATHL PTHAPI Path_Allocate(LPCWSTR path)
{
    return (HPATHL)StrgCreate(path);
}
// ----------------------------------------------------------------------------


void PTHAPI Path_Release(HPATHL hpth)
{
    StrgDestroy(ToHStrgW(hpth));
}
// ----------------------------------------------------------------------------


void PTHAPI Path_Empty(HPATHL hpth_in_out, bool truncate)
{
    StrgEmpty(ToHStrgW(hpth_in_out), truncate);
}
// ----------------------------------------------------------------------------


int PTHAPI Path_Reset(HPATHL hpth_in_out, LPCWSTR path)
{
    return (path ? StrgReset(ToHStrgW(hpth_in_out), path) : StrgReset(ToHStrgW(hpth_in_out), L""));
}
// ----------------------------------------------------------------------------


size_t PTHAPI Path_GetLength(HPATHL hpth)
{
    return StrgGetLength(ToHStrgW(hpth));
}
// ----------------------------------------------------------------------------


HPATHL PTHAPI Path_Copy(const HPATHL hpth)
{
    return Path_Allocate(PathGet(hpth));
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_Append(HPATHL hpth_in_out, LPCWSTR more)
{
    if (!hpth_in_out) { return false; }
    return !more || !*more || _PathAppendChecked(hpth_in_out, more);
}

// Applies a handle transform to a copy of path and publishes the result only on success.
extern "C++" {
template <typename Transform>
static bool _TransformPathText(std::wstring& path, Transform transform)
{
    OwnedPath const handle(Path_Allocate(path.c_str()));
    if (!handle || !PathGet(handle.get()) || wcscmp(PathGet(handle.get()), path.c_str()) != 0 ||
        !transform(handle.get())) {
        return false;
    }
    path.assign(PathGet(handle.get()) ? PathGet(handle.get()) : L"");
    return true;
}
}

extern "C++" bool Path_AppendText(std::wstring& path, LPCWSTR more)
{
    if (!more || !*more) { return true; }
    return _TransformPathText(path, [more](HPATHL joined) { return _PathAppendChecked(joined, more); });
}
// ----------------------------------------------------------------------------


void PTHAPI Path_Swap(HPATHL hpth1, HPATHL hpth2)
{
    HSTRINGW hstr1 = ToHStrgW(hpth1);
    HSTRINGW hstr2 = ToHStrgW(hpth2);
    assert(hstr1 && hstr2);
    if (!hstr1 || !hstr2)
        return;
    StrgSwap(hstr1, hstr2);
}
// ----------------------------------------------------------------------------


void PTHAPI Path_FreeExtra(HPATHL hpth_in_out, size_t keep_length)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io)
        return;
    StrgFreeExtra(hstr_io, keep_length);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
// PathFixBackslashes() - in place conversion
//
bool PTHAPI Path_FixBackslashes(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out); // inplace hpth_in_out
    if (!hstr_io)
        return false;

    LPWSTR const lpsz = StrgWriteAccessBuf(hstr_io, 0);
    if (!lpsz) {
        return false;
    }

    WCHAR* c = lpsz;
    bool   bFixed = false;
    while ((c = StrChr(c, L'/')) != NULL) {
        if (c != lpsz && c[-1] == L':' && c[1] == L'/') {
            c += 2;
        }
        else {
            *c++ = L'\\';
            bFixed = true;
        }
    }
    //~StrgSanitize(hstr_io); : '/' replaced by '\' only
    return bFixed;
}


//=============================================================================


// With untrusted input, this function by itself, cannot be used to convert
// paths into a form that can be compared with other paths for sub-path or identity.
// Callers that need that ability should convert forward to back slashes before
// using this function.

bool PTHAPI Path_Canonicalize(HPATHL hpth_in_out)
{
    if (!hpth_in_out) {
        return false;
    }

    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);

    Path_FixBackslashes(hpth_in_out);

    // remove quotes
    if (!StrgGet(hstr_io) || !_PathTrim(hstr_io, L'"', true, true)) {
        _LogPathFailure(L"Path canonicalization: input preparation failed\n");
        return false;
    }

    bool const res = _PathCanonicalize(hstr_io);
    StrgSanitize(hstr_io);

    // canonicalize prefix
    PrependLongPathPrefix(hpth_in_out);

    return res;
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_IsEmpty(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return true;
    return StrgIsEmpty(hstr);
}
// ----------------------------------------------------------------------------


//  TODO: §§§ make LongPath version instead of slicing MAX_PATH
bool PTHAPI Path_IsRoot(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;

    //PrependLongPathPrefix(hpth);

    ///WCHAR wchPathBegin[MAX_PATH_EXPLICIT] = { L'\0' };
    ///StringCchCopy(wchPathBegin, COUNTOF(wchPathBegin), StrgGet(hstr));
    ///return PathIsRootW(wchPathBegin);

    if (StrgGetLength(hstr) >= MAX_PATH_EXPLICIT) {
        WCHAR prefix[MAX_PATH_EXPLICIT + 1];
        wmemcpy(prefix, StrgGet(hstr), MAX_PATH_EXPLICIT);
        prefix[MAX_PATH_EXPLICIT] = L'\0';
        return PathIsRootW(prefix) != FALSE;
    }
    return PathIsRootW(StrgGet(hstr)) != FALSE;
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_IsValidUNC(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;

    //PrependLongPathPrefix(hpth);

    bool isUncOrNetShare = false;
    _Path_IsValidUNC(hpth, &isUncOrNetShare);

    return isUncOrNetShare;
}
// ----------------------------------------------------------------------------


static int _ComparePathTextOrdinal(LPCWSTR first, int firstLength, LPCWSTR second, int secondLength)
{
    if (StrIsEmptyW(first)) { return -1; }
    if (StrIsEmptyW(second)) { return +1; }

    // use locale-independent ordinal comparison (matches NTFS case mapping)
    return CompareStringOrdinal(first, firstLength, second, secondLength, TRUE) - CSTR_EQUAL;
}

static int _StrgComparePathNormalized(const HPATHL hpth1, const HPATHL hpth2)
{
    return _ComparePathTextOrdinal(Path_Get(hpth1), (int)Path_GetLength(hpth1),
                                   Path_Get(hpth2), (int)Path_GetLength(hpth2));
}
// ----------------------------------------------------------------------------


static int _PathStrgComparePath(const HPATHL hpth1, const HPATHL hpth2, const HPATHL hpth_wrkdir, LPCWSTR base_text, const bool bNormalize)
{
    if (!bNormalize) {
        return _StrgComparePathNormalized(hpth1, hpth2);
    }

    if (Path_IsEmpty(hpth1)) {
        return -1;
    }
    if (Path_IsEmpty(hpth2)) {
        return +1;
    }

    HPATHL hpth1_tmp = Path_Copy(hpth1);
    HPATHL hpth2_tmp = Path_Copy(hpth2);

    if (hpth_wrkdir) {
        Path_NormalizeEx(hpth1_tmp, hpth_wrkdir, true, false);
        Path_NormalizeEx(hpth2_tmp, hpth_wrkdir, true, false);
    }
    else {
        Path_NormalizeExText(hpth1_tmp, base_text, true, false);
        Path_NormalizeExText(hpth2_tmp, base_text, true, false);
    }

    int const cmp = _StrgComparePathNormalized(hpth1_tmp, hpth2_tmp);

    Path_Release(hpth1_tmp);
    Path_Release(hpth2_tmp);

    return cmp;
}

int PTHAPI Path_StrgComparePath(const HPATHL hpth1, const HPATHL hpth2, const HPATHL hpth_wrkdir, const bool bNormalize)
{
    return _PathStrgComparePath(hpth1, hpth2, hpth_wrkdir, NULL, bNormalize);
}

extern "C++" int Path_StrgComparePathText(HPATHL first, HPATHL second, LPCWSTR base, bool normalize)
{
    return _PathStrgComparePath(first, second, NULL, base, normalize);
}

extern "C++" int Path_StrgComparePathText(HPATHL first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    if (!normalize) {
        // Allocation-free, so an exact match survives low memory.
        return _ComparePathTextOrdinal(Path_Get(first), (int)Path_GetLength(first), second, -1);
    }
    HPATHL const copy = Path_Allocate(second ? second : L"");
    int const cmp = _PathStrgComparePath(first, copy, NULL, base, normalize);
    Path_Release(copy);
    return cmp;
}

extern "C++" int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second)
{
    return _ComparePathTextOrdinal(first, -1, second, -1);
}

extern "C++" int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize)
{
    assert(first && second);
    if (!normalize) {
        return _ComparePathTextOrdinal(first, -1, second, -1);
    }
    HPATHL const copy = Path_Allocate(first ? first : L"");
    int const cmp = Path_StrgComparePathText(copy, second, base, normalize);
    Path_Release(copy);
    return cmp;
}
// ----------------------------------------------------------------------------


extern "C++" {
static std::wstring_view _PathTrimDirectory(std::wstring_view original)
{
    std::wstring_view result = original;
    while (!result.empty() && (_PathTrimSpace(result.back()) || result.back() == L'\\')) {
        result.remove_suffix(1);
    }
    while (!result.empty() && (_PathTrimSpace(result.back()) || result.back() == L'/')) {
        result.remove_suffix(1);
    }

    size_t const drive = original.starts_with(L"\\\\?\\") ? 4 : 0;
    if (original.size() >= drive + 3 &&
        ((original[drive] >= L'A' && original[drive] <= L'Z') ||
         (original[drive] >= L'a' && original[drive] <= L'z')) &&
        original[drive + 1] == L':' && original[drive + 2] == L'\\' &&
        result.size() == drive + 2) {
        result = original.substr(0, drive + 3);
    }
    return result;
}
}

extern "C++" std::wstring_view Path_DirectoryViewText(LPCWSTR text)
{
    if (!text) { return {}; }
    std::wstring_view original(text);
    LPCWSTR const file = Path_FindFileNamePath(text);
    if (file > text) {
        original = original.substr(0, static_cast<size_t>(file - text));
    }
    return _PathTrimDirectory(original);
}

extern "C++" std::wstring_view Path_RootViewText(LPCWSTR text)
{
    if (!text || !*text) { return {}; }
    LPCWSTR const root_end = _Path_SkipRootText(text, wcslen(text));
    if (!root_end || root_end == text) { return {}; }
    return std::wstring_view(text, static_cast<size_t>(root_end - text));
}

extern "C++" std::wstring_view Path_DirectoryView(HPATHL path)
{
    return Path_DirectoryViewText(Path_Get(path));
}

bool PTHAPI Path_RemoveFileSpec(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io)
        return false;

    LPCWSTR const wbuf = StrgGet(hstr_io);
    if (!wbuf) {
        return true;
    }

    LPCWSTR const pfile = Path_FindFileName(hpth_in_out);
    if (pfile > wbuf) {
        StrgDelete(hstr_io, (size_t)(pfile - wbuf), StrgGetLength(hstr_io));
    }
    StrgSanitize(hstr_io);

    std::wstring_view const original(StrgGet(hstr_io));
    std::wstring_view const result = _PathTrimDirectory(original);
    StrgDelete(hstr_io, result.size(), original.size() - result.size());

    return true;
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_StripPath(HPATHL hpth)  // get filename only
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;

    LPCWSTR const wbuf = StrgGet(hstr);
    if (!wbuf) {
        return false;
    }
    LPCWSTR const pfile = Path_FindFileName(hpth);

    size_t const idx = (size_t)(pfile - wbuf);
    if (idx != 0) {
        StrgDelete(hstr, 0, idx);
        return true;
    }
    return false;
}
// ----------------------------------------------------------------------------


extern "C++" void Path_RenameExtensionText(std::wstring& path, LPCWSTR ext)
{
    LPCWSTR const text = path.c_str();
    LPCWSTR const oldExtension = Path_FindExtensionPath(text);
    std::wstring result(text, oldExtension ? static_cast<size_t>(oldExtension - text) : path.size());
    if (ext && *ext) {
        if (*ext != L'.') { result.push_back(L'.'); }
        result.append(ext);
    }
    path.swap(result);
}

bool PTHAPI Path_RenameExtension(HPATHL hpth_in_out, LPCWSTR ext)
{
    if (!hpth_in_out) { return false; }
    try {
        LPCWSTR const text = PathGet(hpth_in_out);
        std::wstring result(text ? text : L"");
        Path_RenameExtensionText(result, ext);
        if (!_PathReplaceWithCopy(hpth_in_out, result.c_str())) {
            _LogPathFailure(L"Path extension: result copy failed\n");
            return false;
        }
        return true;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path extension: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path extension: length limit exceeded\n");
    }
    return false;
}
// ----------------------------------------------------------------------------


static bool _PathGetFolderWithFallback(REFKNOWNFOLDERID folder, HPATHL output, bool currentFallback);

// In prefix-only mode, a token at the start still triggers replacement of all its occurrences.
static bool _Path_ResolveCsidlTokens(HSTRINGW hstr_io, bool bPrefixOnly)
{
    if (!hstr_io) { return false; }
    struct KnownFolderToken {
        LPCWSTR token;
        const KNOWNFOLDERID* folder;
        bool currentDirectoryFallback;
    };
    const KnownFolderToken tokens[] = {
        { PATH_CSIDL_MYDOCUMENTS, &FOLDERID_Documents, true },
        { PATH_CSIDL_DESKTOP, &FOLDERID_Desktop, false },
        { PATH_CSIDL_FAVORITES, &FOLDERID_Favorites, false }
    };

    try {
        LPCWSTR const text = StrgGet(hstr_io);
        std::wstring_view const input(text ? text : L"");
        std::wstring result;
        bool changed = false;
        for (const auto& entry : tokens) {
            size_t pos = (changed ? std::wstring_view(result) : input).find(entry.token);
            if (pos == std::wstring::npos || (bPrefixOnly && pos != 0)) { continue; }

            OwnedPath const folder(Path_Allocate(NULL));
            if (!folder || !_PathGetFolderWithFallback(*entry.folder, folder.get(), entry.currentDirectoryFallback)) {
                _LogPathFailure(L"Path token: folder preparation failed\n");
                return false;
            }

            LPCWSTR const replacement = PathGet(folder.get());
            size_t const replacementLength = Path_GetLength(folder.get());
            size_t const tokenLength = wcslen(entry.token);
            if (!changed) { result.assign(input); }
            do {
                result.replace(pos, tokenLength, replacement, replacementLength);
                pos = result.find(entry.token, pos + replacementLength);
            } while (pos != std::wstring::npos);
            changed = true;
        }
        if (changed && !_PathReplaceWithCopy((HPATHL)hstr_io, result.c_str())) {
            _LogPathFailure(L"Path token: result copy failed\n");
            return false;
        }
        return true;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path token: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path token: length limit exceeded\n");
    }
    return false;
}
// ----------------------------------------------------------------------------


static bool _ExpandEnvironmentStrgs(HSTRINGW hstr_in_out, bool bStripQ);

extern "C++" bool Path_ExpandEnvStringsChecked(HPATHL hpth_in_out)
{
    if (!hpth_in_out) { return false; }
    LPCWSTR const input = PathGet(hpth_in_out) ? PathGet(hpth_in_out) : L"";
    OwnedPath const candidate(Path_Allocate(input));
    if (!candidate || !PathGet(candidate.get()) || wcscmp(PathGet(candidate.get()), input) != 0) {
        _LogPathFailure(L"Path expansion: input copy failed\n");
        return false;
    }
    if (!_Path_ResolveCsidlTokens(ToHStrgW(candidate.get()), false) ||
        !_ExpandEnvironmentStrgs(ToHStrgW(candidate.get()), true)) {
        return false;
    }
    Path_Swap(hpth_in_out, candidate.get());
    return true;
}

extern "C++" bool Path_ExpandEnvStringsText(std::wstring& path)
{
    return _TransformPathText(path, [](HPATHL handle) { return Path_ExpandEnvStringsChecked(handle); });
}

void PTHAPI Path_ExpandEnvStrings(HPATHL hpth_in_out)
{
    Path_ExpandEnvStringsChecked(hpth_in_out);
}
// ----------------------------------------------------------------------------

extern "C++" DWORD Path_ExpandCommandLine(std::wstring& command)
{
    std::wstring expanded = command;
    struct KnownFolderToken {
        LPCWSTR token;
        const KNOWNFOLDERID* folder;
        bool currentDirectoryFallback;
    };
    const KnownFolderToken tokens[] = {
        { PATH_CSIDL_MYDOCUMENTS, &FOLDERID_Documents, true },
        { PATH_CSIDL_DESKTOP, &FOLDERID_Desktop, false },
        { PATH_CSIDL_FAVORITES, &FOLDERID_Favorites, false }
    };

    for (const auto& entry : tokens) {
        size_t pos = expanded.find(entry.token);
        if (pos == std::wstring::npos) {
            continue;
        }

        PWSTR folder = NULL;
        HRESULT const hr = SHGetKnownFolderPath(*entry.folder, KF_FLAG_NO_ALIAS, NULL, &folder);
        std::unique_ptr<WCHAR, decltype(&CoTaskMemFree)> const knownFolder(folder, CoTaskMemFree);
        std::wstring replacement;
        if (SUCCEEDED(hr) && knownFolder) {
            replacement.assign(knownFolder.get());
        }
        else {
            if (hr == E_OUTOFMEMORY || hr == HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)) {
                return ERROR_OUTOFMEMORY;
            }
            if (entry.currentDirectoryFallback) {
                DWORD required = GetCurrentDirectoryW(0, NULL);
                if (!required) {
                    DWORD const error = GetLastError();
                    if (error == ERROR_OUTOFMEMORY || error == ERROR_NOT_ENOUGH_MEMORY) {
                        return error;
                    }
                }
                for (int attempt = 0; required && attempt < 3; ++attempt) {
                    replacement.resize(required);
                    DWORD const length = GetCurrentDirectoryW(required, replacement.data());
                    if (!length) {
                        DWORD const error = GetLastError();
                        if (error == ERROR_OUTOFMEMORY || error == ERROR_NOT_ENOUGH_MEMORY) {
                            return error;
                        }
                        replacement.clear();
                        break;
                    }
                    if (length < required) {
                        replacement.resize(length);
                        break;
                    }
                    if (attempt == 2) {
                        return ERROR_INSUFFICIENT_BUFFER;
                    }
                    required = length;
                }
            }
            if (replacement.empty()) {
                replacement.resize(PATHLONG_MAX_CCH);
                DWORD const length = GetModuleFileNameW(NULL, replacement.data(), PATHLONG_MAX_CCH);
                if (!length || length >= PATHLONG_MAX_CCH) {
                    DWORD const error = GetLastError();
                    return length ? ERROR_INSUFFICIENT_BUFFER : (error ? error : ERROR_INVALID_DATA);
                }
                replacement.resize(length);
                size_t const separator = replacement.find_last_of(L"\\/");
                if (separator == std::wstring::npos) {
                    return ERROR_PATH_NOT_FOUND;
                }
                replacement.resize(separator);
            }
        }

        size_t const tokenLength = wcslen(entry.token);
        do {
            expanded.replace(pos, tokenLength, replacement);
            pos = expanded.find(entry.token, pos + replacement.size());
        } while (pos != std::wstring::npos);
    }

    size_t const first = expanded.find_first_not_of(L'\'');
    if (first == std::wstring::npos) {
        expanded.clear();
    } else {
        size_t const last = expanded.find_last_not_of(L'\'');
        expanded.erase(last + 1);
        expanded.erase(0, first);
    }

    DWORD const error = Path_ExpandEnvironment(expanded);
    if (error == ERROR_SUCCESS) {
        command.swap(expanded);
    }
    return error;
}

extern "C++" DWORD Path_ExpandToolSetting(std::wstring& command)
{
    if (command.find(PATH_CSIDL_MYDOCUMENTS) != std::wstring::npos ||
        command.find(PATH_CSIDL_DESKTOP) != std::wstring::npos ||
        command.find(PATH_CSIDL_FAVORITES) != std::wstring::npos) {
        OwnedPath const path(Path_Allocate(command.c_str()));
        if (!path || !PathGet(path.get()) || wcscmp(PathGet(path.get()), command.c_str()) != 0 ||
            !Path_ExpandEnvStringsChecked(path.get())) {
            return ERROR_INVALID_DATA;
        }
        std::wstring result(PathGet(path.get()));
        command.swap(result);
        return ERROR_SUCCESS;
    }
    std::wstring result = command;
    for (wchar_t quote : { L'"', L'\'' }) {
        size_t const first = result.find_first_not_of(quote);
        if (first == std::wstring::npos) {
            result.clear();
        }
        else {
            result.erase(result.find_last_not_of(quote) + 1);
            result.erase(0, first);
        }
    }
    DWORD const error = Path_ExpandEnvironment(result);
    if (error == ERROR_SUCCESS) { command.swap(result); }
    return error;
}
// ----------------------------------------------------------------------------

static DWORD _ExpandEnvironment(LPCWSTR input, std::wstring& output)
{
    DWORD required = ExpandEnvironmentStringsW(input, NULL, 0);
    if (!required) {
        DWORD const error = GetLastError();
        return error ? error : ERROR_INVALID_DATA;
    }
    std::wstring result;
    for (int attempt = 0; attempt < 3; ++attempt) {
        result.resize(required);
        DWORD const length = ExpandEnvironmentStringsW(input, result.data(), required);
        if (!length) {
            DWORD const error = GetLastError();
            return error ? error : ERROR_INVALID_DATA;
        }
        if (length <= required) {
            result.resize(length - 1);
            output.swap(result);
            return ERROR_SUCCESS;
        }
        required = length;
    }
    return ERROR_INSUFFICIENT_BUFFER;
}

extern "C++" DWORD Path_ExpandEnvironment(std::wstring& text)
{
    return _ExpandEnvironment(text.c_str(), text);
}
// ----------------------------------------------------------------------------


void PTHAPI Path_UnExpandEnvStrings(HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return;
    
    _UnExpandEnvStrgs(hstr);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetModuleFilePath()
//
//  Returns the full path of the current module's executable.
//  A successful result is cached. The output is empty on failure.
//  Pass NULL to release the cache.
//
static std::wstring& _ModulePathCache()
{
    static std::wstring mod_path;
    return mod_path;
}

static bool _EnsureModulePath()
{
    std::wstring& mod_path = _ModulePathCache();
    if (mod_path.empty()) {
        try {
            std::wstring buffer(PATHLONG_MAX_CCH, L'\0');
            DWORD const length = GetModuleFileNameW(NULL, buffer.data(), PATHLONG_MAX_CCH);
            if (length && length < buffer.size() && buffer[length] == L'\0' && wcslen(buffer.c_str()) == length) {
                OwnedPath const path(Path_Allocate(buffer.c_str()));
                if (Path_Get(path.get()) && wcscmp(Path_Get(path.get()), buffer.c_str()) == 0 &&
                    Path_Canonicalize(path.get()) && Path_IsNotEmpty(path.get())) {
                    std::wstring value(Path_Get(path.get()));
                    mod_path.swap(value);
                }
            }
        }
        catch (const std::bad_alloc&) {
            _LogPathFailure(L"Module path: allocation failed\n");
        }
        catch (const std::length_error&) {
            _LogPathFailure(L"Module path: length limit exceeded\n");
        }
    }
    return !mod_path.empty();
}

extern "C++" bool Path_GetModuleFilePathText(std::wstring& output)
{
    if (!_EnsureModulePath()) {
        return false;
    }
    std::wstring value(_ModulePathCache());
    output.swap(value);
    return true;
}

void PTHAPI Path_GetModuleFilePath(HPATHL hpth_out)
{
    if (!hpth_out) {
        std::wstring& mod_path = _ModulePathCache();
        if (!mod_path.empty()) {
            std::wstring().swap(mod_path);
        }
        else {
            assert(hpth_out != NULL);
        }
        return;
    }

    if (!_EnsureModulePath() || !_PathReplaceWithCopy(hpth_out, _ModulePathCache().c_str())) {
        Path_Empty(hpth_out, false);
    }
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetAppDirectory()
//
//  Returns the directory containing the current module's executable.
//  Result is cached on first call. Pass NULL to release the cache.
//
static std::wstring& _AppDirectoryCache()
{
    static std::wstring happdir_path;
    return happdir_path;
}

static bool _EnsureAppDirectory()
{
    std::wstring& happdir_path = _AppDirectoryCache();
    if (happdir_path.empty()) {
        if (!_EnsureModulePath()) {
            _LogPathFailure(L"Application directory: module path unavailable\n");
            return false;
        }
        std::wstring_view const directory = Path_DirectoryViewText(_ModulePathCache().c_str());
        if (directory.empty()) {
            _LogPathFailure(L"Application directory: module path unavailable\n");
            return false;
        }
        try {
            std::wstring value(directory);
            happdir_path.swap(value);
        }
        catch (const std::bad_alloc&) {
            _LogPathFailure(L"Application directory: allocation failed\n");
            return false;
        }
        catch (const std::length_error&) {
            _LogPathFailure(L"Application directory: length limit exceeded\n");
            return false;
        }
    }
    return true;
}

extern "C++" bool Path_GetAppDirectoryText(std::wstring& output)
{
    if (!_EnsureAppDirectory()) {
        return false;
    }
    std::wstring value(_AppDirectoryCache());
    output.swap(value);
    return true;
}

void PTHAPI Path_GetAppDirectory(HPATHL hpth_out)
{
    if (!hpth_out) {
        std::wstring& happdir_path = _AppDirectoryCache();
        if (!happdir_path.empty()) {
            std::wstring().swap(happdir_path);
        }
        else {
            assert(hpth_out != NULL);
        }
        return;
    }

    if (_EnsureAppDirectory() && !_PathReplaceWithCopy(hpth_out, _AppDirectoryCache().c_str())) {
        _LogPathFailure(L"Application directory: result copy failed\n");
    }
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_IsRelative(const HPATHL hpath)
{
    return _Path_IsRelative(hpath);
}

extern "C++" bool Path_IsRelativePath(LPCWSTR path)
{
    return _Path_IsRelativeText(path, path ? wcslen(path) : 0);
}
// ----------------------------------------------------------------------------


static bool _PathIsPrefixChecked(HPATHL prefix, HPATHL path, bool* result);

bool PTHAPI Path_IsPrefix(const HPATHL hprefix, const HPATHL hpth)
{
    bool result = false;
    return _PathIsPrefixChecked(hprefix, hpth, &result) && result;
}
// ----------------------------------------------------------------------------


size_t PTHAPI Path_CommonPrefix(const HPATHL hpth1, const HPATHL hpth2, HPATHL hpfx_out)
{
    LPCWSTR const p1 = PathGet(hpth1);
    LPCWSTR const p2 = PathGet(hpth2);
    std::wstring_view const first(p1 ? p1 : L"", p1 ? Path_GetLength(hpth1) : 0);
    std::wstring_view const second(p2 ? p2 : L"", p2 ? Path_GetLength(hpth2) : 0);
    size_t const limit = min_s(first.size(), second.size());
    size_t cnt = 0;
    while (cnt < limit && towupper(first[cnt]) == towupper(second[cnt])) { ++cnt; }
    if (hpfx_out) {
        try {
            std::wstring const result(first.data(), cnt);
            if (!_PathReplaceWithCopy(hpfx_out, result.c_str())) {
                _LogPathFailure(L"Common path prefix: result copy failed\n");
                return 0;
            }
        }
        catch (const std::bad_alloc&) {
            _LogPathFailure(L"Common path prefix: allocation failed\n");
            return 0;
        }
        catch (const std::length_error&) {
            _LogPathFailure(L"Common path prefix: length limit exceeded\n");
            return 0;
        }
    }
    return cnt;
}
// ----------------------------------------------------------------------------


// ============================================================================
// 
// Path_FindExtension()
// 
// when this function returns successfully, points to the "." character that
// precedes the extension within pszPath.
// If no extension is found, it points to the string's terminating null character.
//
LPCWSTR PTHAPI Path_FindExtension(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return NULL;

    if (!StrgWriteAccessBuf(hstr, 0)) {
        return NULL;
    }
    //size_t const cch = StrgGetAllocLength(hstr);

    ///PathXCchFindExtension(StrgGet(hstr), StrgGetAllocLength(hstr), &pext);
    LPCWSTR const pfile = Path_FindFileName(hpth);
    size_t const dot = pfile ? std::wstring_view(pfile).rfind(L'.') : std::wstring_view::npos;
    LPCWSTR const pdot = dot == std::wstring_view::npos ? NULL : pfile + dot;

    StrgSanitize(hstr);
    return pdot ? pdot : &StrgGet(hstr)[StrgGetLength(hstr)];
}

extern "C++" LPCWSTR Path_FindExtensionPath(LPCWSTR path)
{
    LPCWSTR const pfile = Path_FindFileNamePath(path);
    if (!pfile) { return NULL; }
    LPCWSTR const pdot = wcsrchr(pfile, L'.');
    return pdot ? pdot : pfile + wcslen(pfile);
}
// ----------------------------------------------------------------------------


static LPCWSTR _Path_FindFileNameFromRoot(LPCWSTR pstart)
{
    if (!pstart  || *pstart == L'\0') {
        return pstart;
    }

    std::wstring_view const rest(pstart);
    size_t const separator = rest.find_last_of(L"\\/");
    return separator == std::wstring_view::npos ? pstart : pstart + separator + 1;
}

LPCWSTR PTHAPI Path_FindFileName(const HPATHL hpth)
{
    return hpth ? _Path_FindFileNameFromRoot(_Path_SkipRoot(hpth)) : NULL;
}

extern "C++" LPCWSTR Path_FindFileNamePath(LPCWSTR path)
{
    return _Path_FindFileNameFromRoot(_Path_SkipRootText(path, path ? wcslen(path) : 0));
}
// ----------------------------------------------------------------------------


static bool _PathShouldQuoteSpaces(std::wstring_view source, bool force)
{
    return (force || source.find(L' ') != std::wstring_view::npos) &&
        (source.empty() || source.front() != L'"');
}

extern "C++" void Path_AppendQuotedSpaces(std::wstring& output, std::wstring_view source, bool force)
{
    bool const quote = _PathShouldQuoteSpaces(source, force);
    if (quote) { output.push_back(L'"'); }
    output.append(source);
    if (quote) { output.push_back(L'"'); }
}

bool PTHAPI Path_QuoteSpaces(HPATHL hpth_in_out, bool bForceQuotes)
{
    if (!hpth_in_out)
        return false;

    LPCWSTR const text = PathGet(hpth_in_out);
    std::wstring_view const original(text ? text : L"");
    bool const found = bForceQuotes || original.find(L' ') != std::wstring_view::npos;
    if (!_PathShouldQuoteSpaces(original, bForceQuotes)) {
        return found;
    }
    try {
        std::wstring result;
        result.reserve(original.size() + 2);
        Path_AppendQuotedSpaces(result, original, bForceQuotes);
        if (_PathReplaceWithCopy(hpth_in_out, result.c_str())) {
            return true;
        }
        _LogPathFailure(L"Path quote: result copy failed\n");
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path quote: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path quote: length limit exceeded\n");
    }
    return false;
}
// ----------------------------------------------------------------------------


extern "C++" std::wstring_view Path_UnQuoteSpacesView(std::wstring_view path)
{
    while (!path.empty() && (_PathTrimSpace(path.front()) || path.front() == L'"')) {
        path.remove_prefix(1);
    }
    while (!path.empty() && (_PathTrimSpace(path.back()) || path.back() == L'"')) {
        path.remove_suffix(1);
    }
    return path;
}

void PTHAPI Path_UnQuoteSpaces(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io || StrgIsEmpty(hstr_io))
        return;

    std::wstring_view const original(StrgGet(hstr_io));
    std::wstring_view const result = Path_UnQuoteSpacesView(original);
    size_t const leading = (size_t)(result.data() - original.data());
    StrgDelete(hstr_io, 0, leading);
    StrgDelete(hstr_io, result.size(), original.size() - leading - result.size());
}
// ----------------------------------------------------------------------------


static int _Path_GetDriveNumberText(LPCWSTR path)
{
    int res = -1;
    if (!path || !*path) { return res; }

    LPCWSTR const skip = _Path_SkipLPPrefixText(path);
    LPCWSTR const colon = wcschr(skip, L':');
    if (colon && (colon == skip + 1)) {
        WCHAR buf[2] = { 0 };
        StringCchCopy(buf, COUNTOF(buf), (colon - 1));
        if (_wcsupr_s(buf, COUNTOF(buf)) == 0) {
            res = (int)buf[0] - (int)L'A';
            res = (res > 25) ? -1 : res;
        }
    }
    return res;
}

int PTHAPI Path_GetDriveNumber(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    return (!hstr || StrgIsEmpty(hstr)) ? -1 : _Path_GetDriveNumberText(StrgGet(hstr));
}
// ----------------------------------------------------------------------------


static bool _Path_IsUNCText(LPCWSTR p)
{
    if (!p || p[0] != L'\\' || p[1] != L'\\')
        return false;

    // extended-length UNC prefix (\\?\UNC\ or \\.\UNC\)
    if (wcsstr(p, PATHUNC_PREFIX1) == p || wcsstr(p, PATHUNC_PREFIX2) == p)
        return true;

    // regular UNC (\\server\share), but not \\?\ or \\.\ long path prefix
    return (p[2] != L'?' && p[2] != L'.');
}

bool PTHAPI Path_IsUNC(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    return hstr && !StrgIsEmpty(hstr) && _Path_IsUNCText(StrgGet(hstr));
}

extern "C++" bool Path_IsRootRelativePath(LPCWSTR path)
{
    return !_Path_IsRelativeText(path, path ? wcslen(path) : 0) &&
        !_Path_IsUNCText(path) && _Path_GetDriveNumberText(path) == -1;
}
// ----------------------------------------------------------------------------


wchar_t PTHAPI Path_GetDriveLetterByNumber(const int number)
{
    wchar_t const DriveLetter[27] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    int const num = max_i(0, min_i(number, COUNTOF(DriveLetter) - 2));
    return DriveLetter[num];
}
// ----------------------------------------------------------------------------


extern "C++" DWORD Path_GetFileAttributesPath(LPCWSTR path)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    DWORD const dwFileAttrib = GetFileAttributesW(PathGet(hxpth));
    Path_Release(hxpth);
    return dwFileAttrib;
}

DWORD PTHAPI Path_GetFileAttributes(const HPATHL hpth)
{
    return Path_GetFileAttributesPath(PathGet(hpth));
}
// ----------------------------------------------------------------------------


extern "C++" bool Path_SetFileAttributesPath(LPCWSTR path, DWORD dwAttributes)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    bool const res = SetFileAttributesW(PathGet(hxpth), dwAttributes);
    Path_Release(hxpth);
    return res;
}

bool PTHAPI Path_SetFileAttributes(HPATHL hpth, DWORD dwAttributes)
{
    return Path_SetFileAttributesPath(PathGet(hpth), dwAttributes);
}
// ----------------------------------------------------------------------------


extern "C++" bool Path_GetFileAttributesExPath(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID lpInfo)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    bool const res = GetFileAttributesExW(PathGet(hxpth), level, lpInfo);
    Path_Release(hxpth);
    return res;
}

bool PTHAPI Path_GetFileAttributesEx(const HPATHL hpth, GET_FILEEX_INFO_LEVELS level, LPVOID lpInfo)
{
    return Path_GetFileAttributesExPath(PathGet(hpth), level, lpInfo);
}
// ----------------------------------------------------------------------------


extern "C++" HANDLE Path_CreateFilePath(LPCWSTR path, DWORD dwAccess, DWORD dwShare,
                                        LPSECURITY_ATTRIBUTES lpSA, DWORD dwCreation,
                                        DWORD dwFlagsAndAttrs, HANDLE hTemplate)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    HANDLE const hFile = CreateFileW(PathGet(hxpth), dwAccess, dwShare,
                                     lpSA, dwCreation, dwFlagsAndAttrs, hTemplate);
    DWORD const error = GetLastError();
    Path_Release(hxpth);
    SetLastError(error);
    return hFile;
}

HANDLE PTHAPI Path_CreateFile(const HPATHL hpth, DWORD dwAccess, DWORD dwShare,
                              LPSECURITY_ATTRIBUTES lpSA, DWORD dwCreation,
                              DWORD dwFlagsAndAttrs, HANDLE hTemplate)
{
    return Path_CreateFilePath(PathGet(hpth), dwAccess, dwShare, lpSA, dwCreation, dwFlagsAndAttrs, hTemplate);
}
// ----------------------------------------------------------------------------


extern "C++" bool Path_DeleteFilePath(LPCWSTR path)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    bool const res = DeleteFileW(PathGet(hxpth));
    Path_Release(hxpth);
    return res;
}

bool PTHAPI Path_DeleteFile(const HPATHL hpth)
{
    return Path_DeleteFilePath(PathGet(hpth));
}
// ----------------------------------------------------------------------------


extern "C++" bool Path_ReplaceFilePath(LPCWSTR replaced, LPCWSTR lpszReplacementFile)
{
    HPATHL hxpth = Path_Allocate(replaced);
    PrependLongPathPrefix(hxpth);
    bool const res = ReplaceFileW(PathGet(hxpth), lpszReplacementFile, NULL,
                                  REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL);
    Path_Release(hxpth);
    return res;
}
bool PTHAPI Path_ReplaceFile(const HPATHL hpth_replaced, LPCWSTR lpszReplacementFile)
{
    return Path_ReplaceFilePath(PathGet(hpth_replaced), lpszReplacementFile);
}
// ----------------------------------------------------------------------------


extern "C++" bool Path_MoveFileExPath(LPCWSTR lpszSource, LPCWSTR destination, DWORD dwFlags)
{
    HPATHL hxpth = Path_Allocate(destination);
    PrependLongPathPrefix(hxpth);
    bool const res = MoveFileExW(lpszSource, PathGet(hxpth), dwFlags);
    DWORD const error = res ? ERROR_SUCCESS : GetLastError();
    Path_Release(hxpth);
    if (!res) {
        SetLastError(error);
    }
    return res;
}
bool PTHAPI Path_MoveFileEx(LPCWSTR lpszSource, const HPATHL hpth_dest, DWORD dwFlags)
{
    return Path_MoveFileExPath(lpszSource, PathGet(hpth_dest), dwFlags);
}
// ----------------------------------------------------------------------------


extern "C++" HANDLE Path_FindFirstFilePath(LPCWSTR path, LPWIN32_FIND_DATAW lpFindData)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    HANDLE const hFind = FindFirstFileW(PathGet(hxpth), lpFindData);
    Path_Release(hxpth);
    return hFind;
}

HANDLE PTHAPI Path_FindFirstFile(const HPATHL hpth, LPWIN32_FIND_DATAW lpFindData)
{
    return Path_FindFirstFilePath(PathGet(hpth), lpFindData);
}
// ----------------------------------------------------------------------------


extern "C++" HRESULT Path_CreateDirectoryExPath(LPCWSTR path)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);
    // SHCreateDirectoryExW returns a raw Win32 error code (not an HRESULT).
    DWORD const dwStatus = (DWORD)SHCreateDirectoryExW(NULL, PathGet(hxpth), NULL);
    Path_Release(hxpth);

    if (dwStatus == ERROR_SUCCESS) {
        return S_OK;
    }
    if ((dwStatus == ERROR_ALREADY_EXISTS) || (dwStatus == ERROR_FILE_EXISTS)) {
        // the same status is reported for an existing file: only a directory is "already exists"
        return HRESULT_FROM_WIN32(IsExistingDirectory(Path_GetFileAttributesPath(path)) ? ERROR_ALREADY_EXISTS : ERROR_FILE_EXISTS);
    }
    return HRESULT_FROM_WIN32(dwStatus);
}

HRESULT PTHAPI Path_CreateDirectoryEx(const HPATHL hpth)
{
    return Path_CreateDirectoryExPath(PathGet(hpth));
}
// ----------------------------------------------------------------------------


bool PTHAPI Path_StripToRoot(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io)
        return false;

    size_t const root_len = Path_RootViewText(StrgGet(hstr_io)).size();
    if (root_len == 0)
        return false;
    StrgDelete(hstr_io, root_len, StrgGetLength(hstr_io) - root_len);
    return true;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetCurrentDirectory()
//
//  Returns the current working directory.
//  Result is cached on first call. Pass NULL to release the cache.
//  NOTE: The cached value becomes stale if the working directory changes
//  after the first call (via SetCurrentDirectory or similar).
//
static std::wstring& _CurrentDirectoryCache()
{
    static std::wstring wrk_path;
    return wrk_path;
}

static bool _EnsureCurrentDirectory()
{
    std::wstring& wrk_path = _CurrentDirectoryCache();
    if (wrk_path.empty()) {
        try {
            std::wstring buffer(PATHLONG_MAX_CCH, L'\0');
            DWORD const length = GetCurrentDirectoryW(PATHLONG_MAX_CCH, buffer.data());
            if (!length || length >= buffer.size()) {
                if (length >= buffer.size()) { SetLastError(ERROR_INSUFFICIENT_BUFFER); }
                _LogPathFailure(L"Current directory: lookup failed or result exceeds buffer\n");
                return false;
            }
            std::wstring value(buffer.c_str(), length);
            wrk_path.swap(value);
        }
        catch (const std::bad_alloc&) {
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
            _LogPathFailure(L"Current directory: allocation failed\n");
            return false;
        }
        catch (const std::length_error&) {
            SetLastError(ERROR_INSUFFICIENT_BUFFER);
            _LogPathFailure(L"Current directory: length limit exceeded\n");
            return false;
        }
    }
    return true;
}

extern "C++" bool Path_GetCurrentDirectoryText(std::wstring& output)
{
    if (!_EnsureCurrentDirectory()) {
        return false;
    }
    std::wstring value(_CurrentDirectoryCache());
    output.swap(value);
    return true;
}

bool PTHAPI Path_GetCurrentDirectory(HPATHL hpth_out)
{
    HSTRINGW hstr = ToHStrgW(hpth_out);
    if (!hstr) {
        std::wstring& wrk_path = _CurrentDirectoryCache();
        if (!wrk_path.empty()) {
            std::wstring().swap(wrk_path);
        }
        else {
            assert(hstr != NULL);
        }
        return true;
    }

    if (!_EnsureCurrentDirectory()) {
        return false;
    }
    if (!_PathReplaceWithCopy(hpth_out, _CurrentDirectoryCache().c_str())) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        _LogPathFailure(L"Current directory: result copy failed\n");
        return false;
    }
    return true;
}
// ----------------------------------------------------------------------------

// use only, if neccessary
size_t PTHAPI Path_ToShortPathName(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io)
        return 0;

    DWORD const _len = GetShortPathNameW(StrgGet(hstr_io), NULL, 0);
    if (!_len) {
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
        InfoBoxLastError(L"Path_ToShortPathName()", 0);
#endif // DEBUG
        _LogPathFailure(L"Short path: size query failed\n");
        return 0;
    }

    try {
        std::wstring buffer(_len, L'\0');
        DWORD const len = GetShortPathNameW(StrgGet(hstr_io), buffer.data(), _len);
        if (!len || len >= _len || buffer[len] != L'\0' || wcslen(buffer.c_str()) != len) {
            _LogPathFailure(L"Short path: conversion failed or result exceeds buffer\n");
            return 0;
        }
        if (!_PathReplaceWithCopy(hpth_in_out, buffer.c_str())) {
            _LogPathFailure(L"Short path: result copy failed\n");
            return 0;
        }
        return len;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Short path: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Short path: length limit exceeded\n");
    }
    return 0;
}
// ----------------------------------------------------------------------------


size_t PTHAPI Path_GetLongPathNameEx(HPATHL hpth_in_out)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out);
    if (!hstr_io)
        return 0;

    PrependLongPathPrefix(hpth_in_out);

    DWORD const _len = GetLongPathNameW(StrgGet(hstr_io), NULL, 0);
    if (!_len) {
        //InfoBoxLastError(L"Path_GetLongPathNameEx()", 0);
        return 0;
    }
    try {
        std::wstring buffer(_len, L'\0');
        DWORD const len = GetLongPathNameW(StrgGet(hstr_io), buffer.data(), _len);
        if (!len || len >= _len || buffer[len] != L'\0' || wcslen(buffer.c_str()) != len) {
            _LogPathFailure(L"Long path: conversion failed or result exceeds buffer\n");
            return 0;
        }
        if (len > 2) {
            LPWSTR const pos = wcschr(buffer.data(), L':');
            if (pos && (pos > buffer.data())) {
                CharUpperBuffW(pos - 1, 1);
            }
        }
        if (!_PathReplaceWithCopy(hpth_in_out, buffer.c_str())) {
            _LogPathFailure(L"Long path: result copy failed\n");
            return 0;
        }
        return len;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Long path: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Long path: length limit exceeded\n");
    }
    return 0;
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetDisplayName()
//
void PTHAPI Path_GetDisplayName(LPWSTR lpszDisplayName, const DWORD cchDisplayName, const HPATHL hpth, LPCWSTR repl, bool bStripPath)
{
    Path_GetDisplayNamePath(lpszDisplayName, cchDisplayName, PathGet(hpth), repl, bStripPath);
}

extern "C++" void Path_GetDisplayNamePath(LPWSTR lpszDisplayName, DWORD cchDisplayName, LPCWSTR path, LPCWSTR repl, bool bStripPath)
{
    Path_GetDisplayNamePathChecked(lpszDisplayName, cchDisplayName, path, repl, bStripPath);
}

extern "C++" bool Path_GetDisplayNamePathChecked(LPWSTR lpszDisplayName, DWORD cchDisplayName, LPCWSTR path, LPCWSTR repl, bool bStripPath)
{
    if (!lpszDisplayName || (cchDisplayName == 0)) {
        return false;
    }
    if (!path || !*path) {
        if (!StrIsEmptyW(repl)) {
            StringCchCopyW(lpszDisplayName, cchDisplayName, repl);
        }
        return true;
    }

    try {
        std::wstring display(bStripPath ? Path_FindFileNamePath(path) : path);
        if (display.length() >= cchDisplayName) {
            size_t const infix_len = wcslen(PATHDSPL_INFIX);
            if (cchDisplayName > infix_len * 2 + 2) {
                size_t const split_idx = (cchDisplayName >> 1) - infix_len;
                display.erase(split_idx, display.length() - cchDisplayName + (infix_len << 1));
                display.insert(split_idx, PATHDSPL_INFIX);
            }
        }
        StringCchCopyW(lpszDisplayName, cchDisplayName, display.c_str());
        return true;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path display name: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path display name: length limit exceeded\n");
    }
    return false;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_GetLnkPath()
//
//  Try to get the path to which a lnk-file is linked
//
bool PTHAPI Path_GetLnkPath(const HPATHL hLnkFilePth, HPATHL hResPath_out)
{
    if (!Path_Get(hLnkFilePth)) {
        return false;
    }

    bool bSucceeded = false;

    IShellLink* psl = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL,
            CLSCTX_INPROC_SERVER,
            IID_IShellLink, (void**)&psl))) {

        IPersistFile* ppf = NULL;
        if (SUCCEEDED(psl->lpVtbl->QueryInterface(psl, IID_IPersistFile, (void**)&ppf))) {

            if (SUCCEEDED(ppf->lpVtbl->Load(ppf, Path_Get(hLnkFilePth), STGM_READ))) {
                try {
                    std::wstring result(PATHLONG_MAX_CCH, L'\0');
                    WIN32_FIND_DATA fd = { 0 };
                    if (NOERROR == psl->lpVtbl->GetPath(psl, result.data(), (int)result.size(), &fd, 0)) {
                        size_t const end = result.find(L'\0');
                        if (end != std::wstring::npos) {
                            result.resize(end);
                            if (!hResPath_out) {
                                bSucceeded = true;
                            }
                            else if (!result.empty()) {
                                OwnedPath const candidate(Path_Allocate(result.c_str()));
                                if (candidate && PathGet(candidate.get()) &&
                                    wcscmp(PathGet(candidate.get()), result.c_str()) == 0 &&
                                    Path_Canonicalize(candidate.get())) {
                                    Path_Swap(hResPath_out, candidate.get());
                                    bSucceeded = true;
                                }
                            }
                        }
                    }
                }
                catch (const std::bad_alloc&) {
                    _LogPathFailure(L"Shortcut target: allocation failed\n");
                }
                catch (const std::length_error&) {
                    _LogPathFailure(L"Shortcut target: length limit exceeded\n");
                }
            }
            ppf->lpVtbl->Release(ppf);
        }
        psl->lpVtbl->Release(psl);
    }

    return bSucceeded;
}


// ============================================================================
//
//  Path_IsLnkFile()
//
//  Determine whether hpth is a Windows Shell Link File by
//  comparing the filename extension with L".lnk"
//
bool PTHAPI Path_IsLnkFile(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth); // inplace hpth_in_out
    if (!hstr) {
        return false;
    }
    LPCWSTR const extension = Path_FindExtension(hpth);
    if (!extension || _wcsicmp(extension, L".lnk") != 0) {
        return false;
    }
    return Path_GetLnkPath(hpth, NULL);
}

extern "C++" bool Path_ResolveShortcutText(std::wstring& path)
{
    LPCWSTR const filename = Path_FindFileNamePath(path.c_str());
    LPCWSTR const extension = filename ? wcsrchr(filename, L'.') : NULL;
    if (!extension || _wcsicmp(extension, L".lnk") != 0) {
        return true;
    }
    OwnedPath const handle(Path_Allocate(path.c_str()));
    if (!handle || !Path_Get(handle.get()) || wcscmp(Path_Get(handle.get()), path.c_str()) != 0) {
        return false;
    }
    if (Path_IsLnkFile(handle.get())) {
        if (!Path_GetLnkPath(handle.get(), handle.get())) {
            return false;
        }
        path.assign(Path_Get(handle.get()));
    }
    return true;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_IsLnkToDirectory()
//
//  Determine wheter hlnk_pth is a Windows Shell Link File which refers to a directory
//
bool PTHAPI Path_IsLnkToDirectory(const HPATHL hlnk_pth, HPATHL hpth_out)
{
    if (!hlnk_pth) {
        return false;
    }

    bool res = false;
    if (Path_IsLnkFile(hlnk_pth)) {
        HPATHL       hres_pth = Path_Allocate(NULL);
        if (Path_GetLnkPath(hlnk_pth, hres_pth)) {
            res = Path_IsExistingDirectory(hres_pth);
        }
        if (res && hpth_out) {
            Path_Swap(hpth_out, hres_pth);
        }
        Path_Release(hres_pth);
    }
    return res;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_IsDirectoryWritable()
//
bool PTHAPI Path_IsDirectoryWritable(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;
    return Path_IsDirectoryWritablePath(StrgGet(hstr));
}

extern "C++" bool Path_IsDirectoryWritablePath(LPCWSTR path)
{
    HPATHL hxpth = Path_Allocate(path);
    PrependLongPathPrefix(hxpth);

    // try creating a temp file — tests actual write permission
    WCHAR wchTempFile[MAX_PATH_EXPLICIT + 1] = { L'\0' };
    bool const bWritable = GetTempFileNameW(PathGet(hxpth), L"NP3", 0, wchTempFile);
    if (bWritable) {
        DeleteFileW(wchTempFile);
    }

    Path_Release(hxpth);
    return bWritable;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_CreateFavLnk()
//  Create a Notepad3 favorites link
//
bool PTHAPI Path_CreateFavLnk(LPCWSTR lpszLinkName, const HPATHL hTargetPth, const HPATHL hDirPth)
{
    if (StrIsEmptyW(lpszLinkName)) { return true; }
    if (!hDirPth) { return false; }
    LPCWSTR const directory = Path_Get(hDirPth);
    return Path_CreateFavLnkPath(lpszLinkName, Path_Get(hTargetPth), directory ? directory : L"");
}

extern "C++" bool Path_CreateFavLnkPath(LPCWSTR lpszLinkName, LPCWSTR target, LPCWSTR directory)
{
    if (StrIsEmptyW(lpszLinkName)) {
        return true;
    }

    bool bSucceeded = false;

    if (!directory || !target) {
        return false;
    }
    OwnedPath const hlnk_pth(Path_Allocate(directory));
    if (!hlnk_pth || !PathGet(hlnk_pth.get()) || wcscmp(PathGet(hlnk_pth.get()), directory) != 0 ||
        !Path_Append(hlnk_pth.get(), lpszLinkName) || !Path_RenameExtension(hlnk_pth.get(), L".lnk")) {
        return false;
    }

    OwnedPath const checkPath(Path_Copy(hlnk_pth.get()));
    if (!checkPath || !PathGet(checkPath.get()) ||
        wcscmp(PathGet(checkPath.get()), PathGet(hlnk_pth.get())) != 0) {
        return false;
    }
    PrependLongPathPrefix(checkPath.get());
    if (!IsExistingFile(GetFileAttributesW(PathGet(checkPath.get())))) {

        IShellLink* psl = NULL;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL,
                CLSCTX_INPROC_SERVER,
                IID_IShellLink, (void**)&psl)))
        {
            IPersistFile* ppf = NULL;
            if (SUCCEEDED(psl->lpVtbl->QueryInterface(psl, IID_IPersistFile, (void**)&ppf)))
            {
                /*MultiByteToWideChar(CP_ACP,MB_PRECOMPOSED,tchLnkFileName,-1,wsz,MAX_PATH_EXPLICIT);*/

                if (SUCCEEDED(psl->lpVtbl->SetPath(psl, target)) &&
                    SUCCEEDED(ppf->lpVtbl->Save(ppf, Path_Get(hlnk_pth.get()), true))) {
                    bSucceeded = true;
                }
                ppf->lpVtbl->Release(ppf);
            }
            psl->lpVtbl->Release(psl);
        }
    }
    return bSucceeded;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_CreateDeskLnk()
//
//  Modified to create a desktop link to Notepad3
//
bool PTHAPI Path_CreateDeskLnk(LPCWSTR pszDocumentPath, LPCWSTR pszDescription)
{
    if (StrIsEmptyW(pszDocumentPath)) {
        return true;
    }

    HPATHL hdsk_pth = Path_Allocate(NULL);
    if (!hdsk_pth || !Path_GetKnownFolder(FOLDERID_Desktop, hdsk_pth) || Path_IsEmpty(hdsk_pth)) {
        Path_Release(hdsk_pth);
        return false;
    }

    bool bSucceeded = false;

    try {
        std::wstring lnkfile(PATHLONG_MAX_CCH + 1, L'\xffff'); // Detect missing Shell termination.
        BOOL fMustCopy = FALSE;
        if (SHGetNewLinkInfoW(pszDocumentPath, Path_Get(hdsk_pth), lnkfile.data(), &fMustCopy, SHGNLI_PREFIXNAME) &&
            lnkfile.find(L'\0') != std::wstring::npos) {

            IShellLink* psl = NULL;
            if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL,
                    CLSCTX_INPROC_SERVER,
                    IID_IShellLink, (void**)&psl))) {

                try {
                    LPCWSTR const document = pszDocumentPath;
                    std::wstring args = L"-n ";
                    bool const quote = document[0] != L'"';
                    if (quote) { args += L'"'; }
                    args += document;
                    if (quote) { args += L'"'; }

                    std::wstring executable;
                    IPersistFile* ppf = NULL;
                    if (Path_GetModuleFilePathText(executable) &&
                        SUCCEEDED(psl->lpVtbl->QueryInterface(psl, IID_IPersistFile, (void**)&ppf))) {
                        if (SUCCEEDED(psl->lpVtbl->SetPath(psl, executable.c_str())) &&
                            SUCCEEDED(psl->lpVtbl->SetArguments(psl, args.c_str())) &&
                            SUCCEEDED(psl->lpVtbl->SetDescription(psl, pszDescription)) &&
                            SUCCEEDED(ppf->lpVtbl->Save(ppf, lnkfile.c_str(), true))) {
                            bSucceeded = true;
                        }
                        ppf->lpVtbl->Release(ppf);
                    }
                }
                catch (const std::bad_alloc&) {
                }
                catch (const std::length_error&) {
                }
                psl->lpVtbl->Release(psl);
            }
        }
    }
    catch (const std::bad_alloc&) {
    }
    catch (const std::length_error&) {
    }

    Path_Release(hdsk_pth);
    return bSucceeded;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_BrowseDirectory()
//

static DWORD _PathBrowseError(HRESULT hr)
{
    if (hr == E_OUTOFMEMORY) { return ERROR_OUTOFMEMORY; }
    if (HRESULT_FACILITY(hr) == FACILITY_WIN32 && HRESULT_CODE(hr)) { return HRESULT_CODE(hr); }
    return ERROR_GEN_FAILURE;
}

static DWORD _PathBrowseDirectory(HWND hwndParent, LPCWSTR lpszTitle, LPCWSTR base, std::wstring& result)
{
    std::wstring initial;
    try {
        if (base && *base) {
            initial.assign(base);
        } else {
            if (!Path_GetCurrentDirectoryText(initial) || initial.empty()) { return ERROR_PATH_NOT_FOUND; }
        }
    }
    catch (const std::bad_alloc&) { return ERROR_OUTOFMEMORY; }
    catch (const std::length_error&) { return ERROR_FILENAME_EXCED_RANGE; }

    IFileOpenDialog *pfd = NULL;
    HRESULT hr = CoCreateInstance(
        CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
        IID_IFileOpenDialog, (void **)&pfd);
    if (FAILED(hr) || !pfd) {
        return FAILED(hr) ? _PathBrowseError(hr) : ERROR_GEN_FAILURE;
    }

    DWORD dwOptions = 0;
    pfd->lpVtbl->GetOptions(pfd, &dwOptions);
    pfd->lpVtbl->SetOptions(pfd, dwOptions | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);

    if (lpszTitle && *lpszTitle) {
        pfd->lpVtbl->SetTitle(pfd, lpszTitle);
    }

    IShellItem *psiDir = NULL;
    if (!initial.empty()) {
        if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), NULL,
                IID_IShellItem, (void **)&psiDir)) && psiDir) {
            pfd->lpVtbl->SetFolder(pfd, psiDir);
            psiDir->lpVtbl->Release(psiDir);
        }
    }

    hr = pfd->lpVtbl->Show(pfd, hwndParent);

    DWORD error = _PathBrowseError(hr);
    if (SUCCEEDED(hr)) {
        IShellItem *psiResult = NULL;
        hr = pfd->lpVtbl->GetResult(pfd, &psiResult);
        if (SUCCEEDED(hr) && psiResult) {
            LPWSTR pszPath = NULL;
            hr = psiResult->lpVtbl->GetDisplayName(psiResult, SIGDN_FILESYSPATH, &pszPath);
            if (SUCCEEDED(hr) && pszPath) {
                try {
                    std::wstring selected(pszPath);
                    result.swap(selected);
                    error = ERROR_SUCCESS;
                }
                catch (const std::bad_alloc&) { error = ERROR_OUTOFMEMORY; }
                catch (const std::length_error&) { error = ERROR_FILENAME_EXCED_RANGE; }
            } else {
                error = _PathBrowseError(hr);
            }
            CoTaskMemFree(pszPath);
            psiResult->lpVtbl->Release(psiResult);
        } else {
            error = _PathBrowseError(hr);
        }
    }

    pfd->lpVtbl->Release(pfd);
    return error;
}

extern "C++" DWORD Path_BrowseDirectoryText(HWND hwndParent, LPCWSTR title, std::wstring& directory)
{
    return _PathBrowseDirectory(hwndParent, title, directory.c_str(), directory);
}

bool PTHAPI Path_BrowseDirectory(HWND hwndParent, LPCWSTR lpszTitle, HPATHL hpth_in_out, const HPATHL hbase, bool bNewDialogStyle)
{
    UNREFERENCED_PARAMETER(bNewDialogStyle);
    if (!hpth_in_out) { return false; }
    std::wstring selected;
    if (_PathBrowseDirectory(hwndParent, lpszTitle, hbase ? Path_Get(hbase) : NULL, selected) != ERROR_SUCCESS) {
        return false;
    }
    return _PathReplaceWithCopy(hpth_in_out, selected.c_str());
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  PathCanonicalizeEx()
//
static bool _PathCanonicalizeEx(HPATHL hpth_in_out, const HPATHL hdir_rel_base, LPCWSTR base_text)
{
    if (!hpth_in_out) { return false; }
    LPCWSTR const input = PathGet(hpth_in_out) ? PathGet(hpth_in_out) : L"";
    OwnedPath const candidate(Path_Allocate(input));
    if (!candidate || !PathGet(candidate.get()) || wcscmp(PathGet(candidate.get()), input) != 0) {
        _LogPathFailure(L"Path canonicalization: input copy failed\n");
        return false;
    }

    Path_FixBackslashes(candidate.get());
    if (!_Path_ResolveCsidlTokens(ToHStrgW(candidate.get()), true) ||
        !_ExpandEnvironmentStrgs(ToHStrgW(candidate.get()), true)) {
        return false;
    }

    LPCWSTR const base = (hdir_rel_base == hpth_in_out || base_text == input)
        ? PathGet(candidate.get()) : (hdir_rel_base ? PathGet(hdir_rel_base) : base_text);
    if (base && *base && _Path_IsRelative(candidate.get())) {
        OwnedPath const combined(Path_Allocate(base));
        if (Path_IsEmpty(combined.get()) || wcscmp(PathGet(combined.get()), base) != 0 ||
            !_PathAppendChecked(combined.get(), PathGet(candidate.get()))) {
            _LogPathFailure(L"Path canonicalization: relative path preparation failed\n");
            return false;
        }
        Path_Swap(candidate.get(), combined.get());
    }
    else if (!Path_Canonicalize(candidate.get())) {
        _LogPathFailure(L"Path canonicalization: canonicalization failed\n");
        return false;
    }
    Path_Swap(hpth_in_out, candidate.get());
    return true;
}

bool PTHAPI Path_CanonicalizeEx(HPATHL hpth_in_out, const HPATHL hdir_rel_base)
{
    return _PathCanonicalizeEx(hpth_in_out, hdir_rel_base, NULL);
}

extern "C++" bool Path_CanonicalizeExText(HPATHL path, LPCWSTR base)
{
    return _PathCanonicalizeEx(path, NULL, base);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  NormalizePathEx()
//
static size_t _PathNormalizeEx(HPATHL hpth_in_out, const HPATHL hpth_wrkdir, LPCWSTR base_text, bool bRealPath, bool bSearchPathIfRelative)
{
    HSTRINGW hstr_io = ToHStrgW(hpth_in_out); // inplace hpth_in_out
    if (!hstr_io)
        return 0;

    ExpandEnvironmentStrgs(hstr_io, true);

    if (_Path_IsRelative(hpth_in_out)) {
        
        HPATHL hsrch_pth = Path_Allocate(PathGet(hpth_in_out));
        _PathCanonicalizeEx(hsrch_pth, hpth_wrkdir, base_text);

        if (Path_IsExistingFile(hsrch_pth)) {
            Path_Swap(hpth_in_out, hsrch_pth);
        }
        else if (bSearchPathIfRelative) {
            Path_StripPath(hsrch_pth);
            bool found = false;
            try {
                std::wstring buffer(PATHLONG_MAX_CCH, L'\0');
                DWORD const length = SearchPathW(NULL, PathGet(hsrch_pth), NULL, PATHLONG_MAX_CCH, buffer.data(), NULL);
                if (length > 0 && length < buffer.size()) {
                    found = _PathReplaceWithCopy(hpth_in_out, buffer.c_str());
                    if (!found) { _LogPathFailure(L"Path normalization: search result copy failed\n"); }
                }
                else if (length >= buffer.size()) {
                    _LogPathFailure(L"Path normalization: search result exceeds buffer\n");
                }
            }
            catch (const std::bad_alloc&) {
                _LogPathFailure(L"Path normalization: search buffer allocation failed\n");
            }
            catch (const std::length_error&) {
                _LogPathFailure(L"Path normalization: search buffer length exceeded\n");
            }
            if (!found) { // not found, use file name only (!)
                Path_Sanitize(hsrch_pth);
                Path_Swap(hpth_in_out, hsrch_pth);
            }
        }
        else {
            // Use canonicalized path for non-existent files too (fixes #5306)
            Path_Swap(hpth_in_out, hsrch_pth);
        }
        Path_Release(hsrch_pth);
    }

    Path_Canonicalize(hpth_in_out);
    Path_GetLongPathNameEx(hpth_in_out);

    if (Path_IsLnkFile(hpth_in_out)) {
        Path_GetLnkPath(hpth_in_out, hpth_in_out);
    }

    if (bRealPath) {

        // Skip GetFinalPathNameByHandleW for drive-letter paths when UNC resolution is disabled
        bool bSkipRealPath = false;
        if (!Settings.ResolveToUNCPaths) {
            LPCWSTR const skip = _Path_SkipLPPrefix(hstr_io);
            bSkipRealPath = (skip && iswalpha(skip[0]) && skip[1] == L':');
        }

        if (!bSkipRealPath) {
            // get real path name (based on version developed by zufuliu)
            LPCWSTR const path_io = PathGet(hpth_in_out);
            HANDLE const         hFile = CreateFileW(path_io, // file to open
                GENERIC_READ,                         // open for reading
                FILE_SHARE_READ | FILE_SHARE_WRITE,   // share anyway
                NULL,                                 // default security
                OPEN_EXISTING,                        // existing file only
                FILE_ATTRIBUTE_NORMAL,                // normal file
                NULL);                                // no attr. template

            if (IS_VALID_HANDLE(hFile)) {
                try {
                    std::wstring buffer(PATHLONG_MAX_CCH, L'\0');
                    DWORD const length = GetFinalPathNameByHandleW(hFile, buffer.data(), PATHLONG_MAX_CCH, FILE_NAME_OPENED);
                    if (length > 0 && length < buffer.size()) {
                        LPWSTR ptr = buffer.data();
                        // remove prefix
                        if ((length < MAX_PATH_EXPLICIT) || HasOptInToRemoveMaxPathLimit()) {
                            if ((wcsstr(ptr, PATHUNC_PREFIX1) == ptr) ||
                                (wcsstr(ptr, PATHUNC_PREFIX2) == ptr)) {
                                ptr += (wcslen(PATHUNC_PREFIX1) - 2);
                                *ptr = L'\\';
                            }
                            else if (wcsstr(ptr, PATHLONG_PREFIX) == ptr) {
                                ptr += wcslen(PATHLONG_PREFIX);
                            }
                        }
                        if (!_PathReplaceWithCopy(hpth_in_out, ptr)) {
                            _LogPathFailure(L"Path normalization: final path copy failed\n");
                        }
                    }
                    else {
                        _LogPathFailure(L"Path normalization: final path unavailable or exceeds buffer\n");
                    }
                }
                catch (const std::bad_alloc&) {
                    _LogPathFailure(L"Path normalization: final path buffer allocation failed\n");
                }
                catch (const std::length_error&) {
                    _LogPathFailure(L"Path normalization: final path buffer length exceeded\n");
                }
                CloseHandle(hFile);
            }
        }
    }
    return Path_GetLength(hpth_in_out);
}

size_t PTHAPI Path_NormalizeEx(HPATHL path, const HPATHL base, bool realPath, bool searchPathIfRelative)
{
    return _PathNormalizeEx(path, base, NULL, realPath, searchPathIfRelative);
}

extern "C++" size_t Path_NormalizeExText(HPATHL path, LPCWSTR base, bool realPath, bool searchPathIfRelative)
{
    if (path && base && base == PathGet(path)) {
        return _PathNormalizeEx(path, path, NULL, realPath, searchPathIfRelative);
    }
    return _PathNormalizeEx(path, NULL, base, realPath, searchPathIfRelative);
}

extern "C++" bool Path_CanonicalizeText(std::wstring& path, LPCWSTR base)
{
    return _TransformPathText(path, [base](HPATHL handle) { return Path_CanonicalizeExText(handle, base); });
}

extern "C++" bool Path_NormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative)
{
    return _TransformPathText(path, [=](HPATHL handle) {
        Path_NormalizeExText(handle, base, realPath, searchPathIfRelative);
        return true;
    });
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_RelativePathTo()
//
static bool _Path_RelativePathTo(HPATHL hrecv, const HPATHL hfrom, DWORD attr_from, const HPATHL hto, DWORD attr_to, bool* failed_out = NULL)
{
    if (failed_out) { *failed_out = true; }
    if (!hrecv || Path_IsEmpty(hfrom) || Path_IsEmpty(hto)) {
        _LogPathFailure(L"Relative path: invalid or empty input\n");
        return false;
    }

    // ensure comparable paths (no relatives(..\)
    OwnedPath const hfrom_cpy(Path_Copy(hfrom));
    if (Path_IsEmpty(hfrom_cpy.get()) || wcscmp(PathGet(hfrom_cpy.get()), PathGet(hfrom)) != 0) {
        _LogPathFailure(L"Relative path: source copy failed\n");
        return false;
    }
    OwnedPath const hto_cpy(Path_Copy(hto));
    if (Path_IsEmpty(hto_cpy.get()) || wcscmp(PathGet(hto_cpy.get()), PathGet(hto)) != 0) {
        _LogPathFailure(L"Relative path: target copy failed\n");
        return false;
    }
    if (!Path_Canonicalize(hfrom_cpy.get()) || Path_IsEmpty(hfrom_cpy.get()) ||
        !Path_Canonicalize(hto_cpy.get()) || Path_IsEmpty(hto_cpy.get())) {
        _LogPathFailure(L"Relative path: canonicalization failed\n");
        return false;
    }

    try {
        std::wstring paths[] = { PathGet(hfrom_cpy.get()), PathGet(hto_cpy.get()) };
        DWORD const attributes[] = { attr_from, attr_to };
        for (size_t j = 0; j < COUNTOF(paths); ++j) {
            if (attributes[j] & FILE_ATTRIBUTE_DIRECTORY) {
                for (wchar_t const separator : { L'\\', L'/' }) {
                    while (!paths[j].empty() && (_PathTrimSpace(paths[j].back()) || paths[j].back() == separator)) {
                        paths[j].pop_back();
                    }
                }
                paths[j].push_back(L'\\');
            }
        }

        // get first diff
        LPCWSTR const hfrom_buf = paths[0].c_str();
        LPCWSTR const hto_buf = paths[1].c_str();
        size_t const hfrom_len = paths[0].size();
        size_t const hto_len = paths[1].size();
        size_t const max_cmp = min_s(hfrom_len, hto_len);
        size_t i = 0;
        for (i = 0; i < max_cmp; ++i) {
            if (_wcsnicmp(&hfrom_buf[i], &hto_buf[i], 1) != 0) {
                break;
            }
        }

        // check for root prefix
        LPCWSTR const r = _Path_SkipRootText(hfrom_buf, hfrom_len);
        bool const root_f = (r != hfrom_buf);
        LPCWSTR const s = _Path_SkipRootText(hto_buf, hto_len);
        bool const root_t = (s != hto_buf);
        size_t const lenf = (r - hfrom_buf);
        size_t const lent = (s - hto_buf);

        bool const same_root = root_f && root_t && (lenf == lent) && (_wcsnicmp(hfrom_buf, hto_buf, lenf) == 0);

        bool complete = false;
        if (same_root) {

            // back to prev sync point
            LPCWSTR p = &hfrom_buf[i];
            while (p > r) {
                if ((*p == L'\\') || (*p == L'/') || (*p == L':')) {
                    ++p; break;
                }
                --p;
            }
            size_t prefix = (p - hfrom_buf);

            // count dirs of from-path reverse to sync point
            size_t dir_cnt = 0;
            while (*p != L'\0') {
                if ((*p == L'\\') || (*p == L'/')) {
                    ++dir_cnt;
                }
                ++p;
            }

            std::wstring result;
            for (size_t d = 0; d < dir_cnt; ++d) {
                result.append(PATHPARENT_PREFIX);
            }
            if ((hto_buf[prefix] == L'\\') || (hto_buf[prefix] == L'/')) {
                ++prefix;
            }
            result.append(&hto_buf[prefix]);
            complete = _PathReplaceWithCopy(hrecv, result.c_str());
            if (!complete) { _LogPathFailure(L"Relative path: result copy failed\n"); }
        }
        else {
            if (wcscmp(PathGet(hto_cpy.get()), hto_buf) != 0 &&
                (Path_Reset(hto_cpy.get(), hto_buf) <= 0 || !PathGet(hto_cpy.get()) ||
                 wcscmp(PathGet(hto_cpy.get()), hto_buf) != 0)) {
                _LogPathFailure(L"Relative path: target preparation failed\n");
            }
            else {
                Path_Swap(hrecv, hto_cpy.get());
                complete = true;
            }
        }

        if (failed_out) { *failed_out = !complete; }
        return (same_root && complete);
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Relative path: allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Relative path: length limit exceeded\n");
    }
    return false;
}

bool PTHAPI Path_RelativePathTo(HPATHL hrecv, const HPATHL hfrom, DWORD attr_from, const HPATHL hto, DWORD attr_to)
{
    return _Path_RelativePathTo(hrecv, hfrom, attr_from, hto, attr_to);
}
// ----------------------------------------------------------------------------

extern "C++" bool Path_GetKnownFolderChecked(REFKNOWNFOLDERID rfid, HPATHL output, bool* failed)
{
    *failed = false;
    PWSTR folder = NULL;
    HRESULT const hr = SHGetKnownFolderPath(rfid, KF_FLAG_NO_ALIAS, NULL, &folder);
    bool result = false;
    if (SUCCEEDED(hr) && folder) {
        result = output && _PathReplaceWithCopy(output, folder);
        *failed = !result;
    }
    else if (hr == E_OUTOFMEMORY || hr == HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)) {
        *failed = true;
    }
    CoTaskMemFree(folder);
    return result;
}

extern "C++" bool Path_GetKnownFolderText(REFKNOWNFOLDERID rfid, std::wstring& output, bool* failed)
{
    PWSTR folder = NULL;
    HRESULT const hr = SHGetKnownFolderPath(rfid, KF_FLAG_NO_ALIAS, NULL, &folder);
    bool const found = SUCCEEDED(hr) && folder;
    if (failed) { *failed = (hr == E_OUTOFMEMORY || hr == HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)); }
    try {
        if (found) { output.assign(folder); }
    }
    catch (...) {
        CoTaskMemFree(folder);
        throw;
    }
    CoTaskMemFree(folder);
    return found;
}

static bool _PathIsPrefixChecked(HPATHL prefix, HPATHL path, bool* result)
{
    LPCWSTR const prefixText = PathGet(prefix) ? PathGet(prefix) : L"";
    LPCWSTR const pathText = PathGet(path) ? PathGet(path) : L"";
    OwnedPath const prefixCopy(Path_Allocate(prefixText));
    OwnedPath const pathCopy(Path_Allocate(pathText));
    if (!prefixCopy || !pathCopy || !PathGet(prefixCopy.get()) || !PathGet(pathCopy.get()) ||
        wcscmp(PathGet(prefixCopy.get()), prefixText) != 0 || wcscmp(PathGet(pathCopy.get()), pathText) != 0 ||
        !Path_Canonicalize(prefixCopy.get()) || !Path_Canonicalize(pathCopy.get())) {
        _LogPathFailure(L"Path prefix: preparation failed\n");
        return false;
    }
    size_t const length = Path_GetLength(prefixCopy.get());
    *result = length > 0 && Path_GetLength(pathCopy.get()) >= length &&
        _wcsnicmp(PathGet(pathCopy.get()), PathGet(prefixCopy.get()), length) == 0;
    return true;
}

static bool _PathGetFolderWithFallback(REFKNOWNFOLDERID folder, HPATHL output, bool currentFallback)
{
    bool failed = false;
    if (Path_GetKnownFolderChecked(folder, output, &failed)) { return true; }
    if (failed) {
        return false;
    }
    if (currentFallback) {
        if (Path_GetCurrentDirectory(output)) { return true; }
        DWORD const error = GetLastError();
        if (error == ERROR_OUTOFMEMORY || error == ERROR_NOT_ENOUGH_MEMORY || error == ERROR_INSUFFICIENT_BUFFER) {
            return false;
        }
    }
    Path_GetAppDirectory(output);
    return Path_IsNotEmpty(output);
}


// ============================================================================
//
//  PathRelativeToApp()
//
extern "C++" bool Path_RelativeToAppChecked(HPATHL hpth_in_out, bool bSrcIsFile, bool bUnexpandEnv, bool bUnexpandMyDocs)
{
    if (!hpth_in_out) { return false; }
    LPCWSTR const input = PathGet(hpth_in_out) ? PathGet(hpth_in_out) : L"";
    OwnedPath const candidate(Path_Allocate(input));
    OwnedPath const app(Path_Allocate(NULL));
    OwnedPath const documents(Path_Allocate(NULL));
    OwnedPath const desktop(Path_Allocate(NULL));
    OwnedPath const favorites(Path_Allocate(NULL));
    OwnedPath const programs(Path_Allocate(NULL));
    OwnedPath const relative(Path_Allocate(NULL));
    if (!candidate || !PathGet(candidate.get()) || wcscmp(PathGet(candidate.get()), input) != 0 ||
        !app || !documents || !desktop || !favorites || !programs || !relative) {
        _LogPathFailure(L"Relative path: input allocation failed\n");
        return false;
    }
    Path_GetAppDirectory(app.get());
    if (Path_IsEmpty(app.get()) ||
        !_PathGetFolderWithFallback(FOLDERID_Documents, documents.get(), true) ||
        !_PathGetFolderWithFallback(FOLDERID_Desktop, desktop.get(), false) ||
        !_PathGetFolderWithFallback(FOLDERID_Favorites, favorites.get(), false)) {
        _LogPathFailure(L"Relative path: folder preparation failed\n");
        return false;
    }
#ifdef _WIN64
    auto const& programsFolder = FOLDERID_ProgramFiles;
#else
    auto const& programsFolder = FOLDERID_ProgramFilesX86;
#endif
    if (!_PathGetFolderWithFallback(programsFolder, programs.get(), false)) {
        _LogPathFailure(L"Relative path: Program Files preparation failed\n");
        return false;
    }

    bool appDoc, pathDoc, appDesktop, pathDesktop, appFavorites, pathFavorites;
    if (!_PathIsPrefixChecked(documents.get(), app.get(), &appDoc) ||
        !_PathIsPrefixChecked(documents.get(), candidate.get(), &pathDoc) ||
        !_PathIsPrefixChecked(desktop.get(), app.get(), &appDesktop) ||
        !_PathIsPrefixChecked(desktop.get(), candidate.get(), &pathDesktop) ||
        !_PathIsPrefixChecked(favorites.get(), app.get(), &appFavorites) ||
        !_PathIsPrefixChecked(favorites.get(), candidate.get(), &pathFavorites)) {
        return false;
    }
    bool const isRelative = _Path_IsRelative(candidate.get());
    DWORD const attributes = bSrcIsFile ? FILE_ATTRIBUTE_NORMAL : FILE_ATTRIBUTE_DIRECTORY;
    struct FolderMatch { HPATHL folder; LPCWSTR token; bool appPrefix; bool pathPrefix; };
    const FolderMatch folders[] = {
        { documents.get(), PATH_CSIDL_MYDOCUMENTS, appDoc, pathDoc },
        { desktop.get(), PATH_CSIDL_DESKTOP, appDesktop, pathDesktop },
        { favorites.get(), PATH_CSIDL_FAVORITES, appFavorites, pathFavorites }
    };
    bool converted = false;
    bool failed = false;
    for (const auto& entry : folders) {
        if (bUnexpandMyDocs && !isRelative && !entry.appPrefix && entry.pathPrefix) {
            if (_Path_RelativePathTo(relative.get(), entry.folder, FILE_ATTRIBUTE_DIRECTORY,
                candidate.get(), attributes, &failed)) {
                if (!_PathReplaceWithCopy(candidate.get(), entry.token) ||
                    !_PathAppendChecked(candidate.get(), PathGet(relative.get()))) {
                    _LogPathFailure(L"Relative path: token preparation failed\n");
                    return false;
                }
                converted = true;
                break;
            }
            if (failed) { return false; }
        }
    }
    if (!converted && !isRelative && !Path_CommonPrefix(app.get(), programs.get(), NULL)) {
        if (_Path_RelativePathTo(relative.get(), app.get(), FILE_ATTRIBUTE_DIRECTORY,
            candidate.get(), attributes, &failed)) {
            Path_Swap(candidate.get(), relative.get());
        }
        else if (failed) { return false; }
    }
    if (bUnexpandEnv && !_UnExpandEnvStrgs(ToHStrgW(candidate.get()))) { return false; }
    Path_Swap(hpth_in_out, candidate.get());
    return true;
}

extern "C++" bool Path_RelativeToAppText(std::wstring& path, bool sourceIsFile, bool unexpandEnv, bool unexpandMyDocs)
{
    return _TransformPathText(path, [=](HPATHL handle) {
        return Path_RelativeToAppChecked(handle, sourceIsFile, unexpandEnv, unexpandMyDocs);
    });
}

void PTHAPI Path_RelativeToApp(HPATHL hpth_in_out, bool bSrcIsFile, bool bUnexpandEnv, bool bUnexpandMyDocs)
{
    Path_RelativeToAppChecked(hpth_in_out, bSrcIsFile, bUnexpandEnv, bUnexpandMyDocs);
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  GetKnownFolderPath()
//
bool PTHAPI Path_GetKnownFolder(REFKNOWNFOLDERID rfid, HPATHL hpth_out)
{
    bool failed = false;
    return Path_GetKnownFolderChecked(rfid, hpth_out, &failed);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  (Path_)ExpandEnvironmentStrings()
//
static bool _ExpandEnvironmentStrgs(HSTRINGW hstr_in_out, bool bStripQ)
{
    if (!hstr_in_out) {
        return false;
    }
    if (bStripQ) {
        if (!_PathTrim(hstr_in_out, L'"', true, true) ||
            !_PathTrim(hstr_in_out, L'\'', true, true)) {
            _LogPathFailure(L"Path environment expansion: input preparation failed\n");
            return false;
        }
    }
    LPCWSTR const input = StrgGet(hstr_in_out) ? StrgGet(hstr_in_out) : L"";
    try {
        std::wstring expanded;
        DWORD const error = _ExpandEnvironment(input, expanded);
        if (error != ERROR_SUCCESS) {
            SetLastError(error);
            _LogPathFailure(L"Path environment expansion: expansion failed\n");
            return false;
        }
        if (!_PathReplaceWithCopy((HPATHL)hstr_in_out, expanded.c_str())) {
            _LogPathFailure(L"Path environment expansion: result copy failed\n");
            return false;
        }
        return true;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path environment expansion: buffer allocation failed\n");
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path environment expansion: buffer length exceeded\n");
    }
    return false;
}

void PTHAPI ExpandEnvironmentStrgs(HSTRINGW hstr_in_out, bool bStripQ)
{
    _ExpandEnvironmentStrgs(hstr_in_out, bStripQ);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_IsExistingDirectory()
//
bool PTHAPI Path_IsExistingDirectory(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;

    HPATHL hxpth = Path_Allocate(StrgGet(hstr));
    PrependLongPathPrefix(hxpth);
    DWORD const dwFileAttrib = GetFileAttributesW(PathGet(hxpth));
    Path_Release(hxpth);

    return IsExistingDirectory(dwFileAttrib);
}


//=============================================================================
//
//  PathIsExistingFile()
//
bool PTHAPI Path_IsExistingFile(const HPATHL hpth)
{
    HSTRINGW hstr = ToHStrgW(hpth);
    if (!hstr)
        return false;

    HPATHL hxpth = Path_Allocate(StrgGet(hstr));
    PrependLongPathPrefix(hxpth);
    DWORD const dwFileAttrib = GetFileAttributesW(PathGet(hxpth));
    Path_Release(hxpth);

    return IsExistingFile(dwFileAttrib);
}


bool PTHAPI PathIsExistingFile(LPCWSTR pszPath)
{
    //return (PathFileExists(pszPath) && !PathIsDirectory(pszPath));
    HPATHL const hpth = Path_Allocate(pszPath);
    bool const   res = Path_IsExistingFile(hpth);
    Path_Release(hpth);
    return res;
}


//=============================================================================
//
//  PathAbsoluteFromApp()
//
extern "C++" bool Path_AbsoluteFromAppChecked(HPATHL hpth_in_out, bool bExpandEnv)
{
    if (!hpth_in_out) { return false; }
    LPCWSTR const input = PathGet(hpth_in_out) ? PathGet(hpth_in_out) : L"";
    OwnedPath const candidate(Path_Allocate(input));
    if (!candidate || !PathGet(candidate.get()) || wcscmp(PathGet(candidate.get()), input) != 0) {
        _LogPathFailure(L"Absolute path: input copy failed\n");
        return false;
    }

    if (!_Path_ResolveCsidlTokens(ToHStrgW(candidate.get()), true) ||
        (bExpandEnv && !Path_ExpandEnvStringsChecked(candidate.get()))) {
        return false;
    }

    if (_Path_IsRelative(candidate.get())) {
        OwnedPath const base(Path_Allocate(NULL));
        if (!base) {
            _LogPathFailure(L"Absolute path: base allocation failed\n");
            return false;
        }
        Path_GetAppDirectory(base.get());
        if (Path_IsEmpty(base.get()) || !_PathAppendChecked(base.get(), PathGet(candidate.get()))) {
            _LogPathFailure(L"Absolute path: base preparation failed\n");
            return false;
        }
        Path_Swap(candidate.get(), base.get());
    }
    else if (!Path_Canonicalize(candidate.get())) {
        _LogPathFailure(L"Absolute path: canonicalization failed\n");
        return false;
    }
    Path_Swap(hpth_in_out, candidate.get());
    return true;
}

extern "C++" bool Path_AbsoluteFromAppText(std::wstring& path, bool expand)
{
    return _TransformPathText(path, [expand](HPATHL handle) { return Path_AbsoluteFromAppChecked(handle, expand); });
}

void PTHAPI Path_AbsoluteFromApp(HPATHL hpth_in_out, bool bExpandEnv)
{
    Path_AbsoluteFromAppChecked(hpth_in_out, bExpandEnv);
}

void PTHAPI PathAbsoluteFromApp(LPWSTR lpszPath, const size_t cchPath, bool bExpandEnv)
{
    if (!lpszPath) { return; }
    OwnedPath const path(Path_Allocate(lpszPath));
    if (!path || !PathGet(path.get()) || wcscmp(PathGet(path.get()), lpszPath) != 0 ||
        !Path_AbsoluteFromAppChecked(path.get(), bExpandEnv)) {
        _LogPathFailure(L"Absolute path: output preparation failed\n");
        return;
    }
    size_t const capacity = cchPath == 0 ? PATHLONG_MAX_CCH : cchPath;
    if (Path_GetLength(path.get()) >= capacity) {
        _LogPathFailure(L"Absolute path: output buffer too small\n");
        return;
    }
    StringCchCopyW(lpszPath, capacity, PathGet(path.get()));
}

}

// ============================================================================
// ============================================================================

