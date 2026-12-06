// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* PathLib.c                                                                   *
*   Implementation for dynamic wide char Long Path handling                   *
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

static bool _PathFixBackslashes(LPWSTR pstrg)
{
    bool fixed = false;
    LPWSTR c = wcschr(pstrg, L'/');
    while (c) {
        if ((_wcsgetprev(pstrg, c) == L':') && (_wcsgetnext(c) == L'/')) {
            c += 2;
        }
        else {
            *c = L'\\';
            fixed = true;
        }
        c = wcschr(c, L'/'); // next
    }
    return fixed;
}
// ----------------------------------------------------------------------------

static bool _PathTrimSpace(wchar_t ch)
{
    return (unsigned int)ch <= UCHAR_MAX && isspace((unsigned char)ch) != 0;
}

static std::wstring_view _PathTrimView(std::wstring_view text, wchar_t ch)
{
    while (!text.empty() && (_PathTrimSpace(text.back()) || text.back() == ch)) {
        text.remove_suffix(1);
    }
    while (!text.empty() && (_PathTrimSpace(text.front()) || text.front() == ch)) {
        text.remove_prefix(1);
    }
    return text;
}

static void _PathTrimText(std::wstring& text, wchar_t ch)
{
    std::wstring_view const trimmed = _PathTrimView(text, ch);
    size_t const leading = static_cast<size_t>(trimmed.data() - text.data());
    text.erase(leading + trimmed.size());
    text.erase(0, leading);
}

static bool HasOptInToRemoveMaxPathLimit()
{
    using RtlAreLongPathsEnabledFn = BOOLEAN(WINAPI*)(void);
    static RtlAreLongPathsEnabledFn const pRtlAreLongPathsEnabled = []() -> RtlAreLongPathsEnabledFn {
        HMODULE const hNTdllDll = GetModuleHandleW(L"ntdll.dll");
        return hNTdllDll ? reinterpret_cast<RtlAreLongPathsEnabledFn>(GetProcAddress(hNTdllDll, "RtlAreLongPathsEnabled")) : nullptr;
    }();
    return pRtlAreLongPathsEnabled && pRtlAreLongPathsEnabled();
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

// ----------------------------------------------------------------------------

static void _LogPathFailure(LPCWSTR message)
{
    DWORD const error = GetLastError();
    OutputDebugStringW(message);
    SetLastError(error);
}

// Prefix lifecycle:
//   Added by: canonicalization and the long-path-name lookup during normalization.
//   Stripped by: Path_NormalizeText() when realPath=true (after GetFinalPathNameByHandleW).
//   Retained when: Path_NormalizeText() with realPath=false, or standalone Canonicalize.
//
// Only activates when RtlAreLongPathsEnabled() is false (no system opt-in) AND
// path length >= MAX_PATH_EXPLICIT (260). On modern Windows 10+ with the long-path
// registry key enabled, this is a no-op.
//
// External code should use PathLib wrapper functions (Path_CreateFilePath, Path_DeleteFilePath,
// Path_GetFileAttributesPath, etc.) rather than calling Win32 APIs directly — the wrappers
// apply the prefix to a copy when one is needed.
// Gives the prefixed form of path in prefixed, or false when none applies. The prefix turns off Win32 path
// resolution, so GetFullPathNameW first does what the unprefixed call would: '/', '.', '..' and relative paths.
// A failed resolution leaves the path unprefixed; paths shorter than limit stay unprefixed too.
// Can throw std::bad_alloc or std::length_error.
static bool _LongPathPrefix(LPCWSTR path, std::wstring& prefixed, size_t limit = MAX_PATH_EXPLICIT)
{
    std::wstring_view const view(path);
    if (HasOptInToRemoveMaxPathLimit() || view.size() < limit) {
        return false;
    }
    // already prefixed (\\?\...) or a device path (\\.\...)
    if (view.starts_with(PATHLONG_PREFIX) || (view.starts_with(NETSHARE_PREFIX) && view[2] == L'.')) {
        return false;
    }
    DWORD const size = GetFullPathNameW(path, 0, NULL, NULL);
    if (size == 0) {
        _LogPathFailure(L"Long path: resolution failed\n");
        return false;
    }
    std::wstring full(size, L'\0');
    DWORD const length = GetFullPathNameW(path, size, full.data(), NULL);
    if (length == 0 || length >= size) {
        _LogPathFailure(L"Long path: resolution failed\n");
        return false;
    }
    full.resize(length);
    if (full.starts_with(NETSHARE_PREFIX)) {
        prefixed.assign(PATHUNC_PREFIX1).append(full, wcslen(NETSHARE_PREFIX));
    }
    else {
        prefixed.assign(PATHLONG_PREFIX).append(full);
    }
    return true;
}

static void _PrependLongPathPrefixText(std::wstring& path)
{
    std::wstring prefixed;
    if (_LongPathPrefix(path.c_str(), prefixed)) {
        path.swap(prefixed);
    }
}

// Calls call with path, long-path prefixed where needed. False, with ERROR_NOT_ENOUGH_MEMORY, when the
// prefixed copy cannot be made; call is then not made.
template <typename Call>
static bool _CallWithLongPath(LPCWSTR path, Call call, size_t limit = MAX_PATH_EXPLICIT)
{
    std::wstring prefixed;
    bool needed = false;
    try {
        needed = path && _LongPathPrefix(path, prefixed, limit);
    }
    catch (const std::bad_alloc&) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        _LogPathFailure(L"Long path: allocation failed\n");
        return false;
    }
    catch (const std::length_error&) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        _LogPathFailure(L"Long path: length limit exceeded\n");
        return false;
    }
    if (!needed) {
        call(path);
        return true;
    }
    call(prefixed.c_str());
    // Free the copy first so the caller sees the call's last error.
    DWORD const error = GetLastError();
    std::wstring().swap(prefixed);
    SetLastError(error);
    return true;
}

static DWORD _PathCanonicalizeText(std::wstring& path);

static DWORD _PathAppendText(std::wstring& path, LPCWSTR more)
{
    if (!more) { return ERROR_INVALID_PARAMETER; }
    if (!*more) { return ERROR_SUCCESS; }
    try {
        std::wstring joined(path);
        if (!joined.empty() && joined.back() != L'/' && joined.back() != L'\\' &&
            more[0] != L'/' && more[0] != L'\\') {
            joined.push_back(L'\\');
        }
        joined.append(more);
        DWORD const error = _PathCanonicalizeText(joined);
        if (error != ERROR_SUCCESS) { return error; }
        path.swap(joined);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path append: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path append: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// Each variable's replacement is kept when a later one fails.
bool Path_UnExpandEnvStringsText(std::wstring& path)
{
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
                if (path.size() >= len && path.starts_with(buf.c_str())) {
                    StringCchPrintfW(var_strg, COUNTOF(var_strg), L"%%%s%%", env_var_list[i]);
                    std::wstring result(path);
                    size_t const replacementLength = wcslen(var_strg);
                    size_t pos = 0;
                    do {
                        result.replace(pos, copied, var_strg);
                        pos = result.find(buf.c_str(), pos + replacementLength);
                    } while (pos != std::wstring::npos);
                    path.swap(result);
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


static LPCWSTR _Path_SkipRootText(LPCWSTR path, size_t length);

// Resolves "." and ".." in place; the result never outgrows the input.
// Like GetFullPathNameW, ".." never climbs above a drive or share root.
static void _PathCanonicalizeBuffer(LPWSTR const path)
{
    size_t const cch = wcslen(path) + 1;
    LPCWSTR const start = _Path_SkipLPPrefixText(path);

    // Replace forward slashes with backslashes
    _PathFixBackslashes(path);

    LPCWSTR const rootEnd = _Path_SkipRootText(path, cch - 1);
    size_t const rootLen = (rootEnd != path + cch - 1) ? static_cast<size_t>(rootEnd - path) : 0;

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
                else if (k > 1 && k > rootLen) {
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
                else if (k <= rootLen) {
                    // ".." at the root: drop it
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
                        if (k < rootLen)
                            k = rootLen;
                        else if (k == 0 && path[0] == L'\\')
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
}

// With untrusted input, this function by itself, cannot be used to convert
// paths into a form that can be compared with other paths for sub-path or identity.
// Callers that need that ability should convert forward to back slashes before
// using this function.
static DWORD _PathCanonicalizeText(std::wstring& path)
{
    try {
        std::wstring candidate(path);
        _PathTrimText(candidate, L'"');
        _PathCanonicalizeBuffer(candidate.data());
        candidate.resize(wcslen(candidate.c_str()));
        _PrependLongPathPrefixText(candidate);
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path canonicalization: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path canonicalization: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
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

    /// _Path_SkipLPPrefixText()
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

bool Path_IsValidUNCPath(LPCWSTR path)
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

// ----------------------------------------------------------------------------



/**************************************************/
/*                                                */
/*              PUBLIC API                        */
/*                                                */
/**************************************************/

bool Path_AppendText(std::wstring& path, LPCWSTR more)
{
    return !more || _PathAppendText(path, more) == ERROR_SUCCESS;
}
// ----------------------------------------------------------------------------


static int _ComparePathTextOrdinal(LPCWSTR first, int firstLength, LPCWSTR second, int secondLength)
{
    if (StrIsEmptyW(first)) { return -1; }
    if (StrIsEmptyW(second)) { return +1; }

    // use locale-independent ordinal comparison (matches NTFS case mapping)
    return CompareStringOrdinal(first, firstLength, second, secondLength, TRUE) - CSTR_EQUAL;
}

// The first count characters match under the ordinal case rule of _ComparePathTextOrdinal.
static bool _PathTextEqualOrdinal(LPCWSTR first, LPCWSTR second, size_t count)
{
    int const length = static_cast<int>(count);
    return CompareStringOrdinal(first, length, second, length, TRUE) == CSTR_EQUAL;
}

int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second)
{
    return _ComparePathTextOrdinal(first, -1, second, -1);
}

DWORD Path_ComparePathText(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool resolveUNC, int* order)
{
    assert(first && second && order);
    if (StrIsEmptyW(first) || StrIsEmptyW(second)) {
        *order = _ComparePathTextOrdinal(first, -1, second, -1);
        return ERROR_SUCCESS;
    }
    try {
        std::wstring firstText(first);
        std::wstring secondText(second);
        DWORD error = Path_NormalizeText(firstText, base, true, false, resolveUNC);
        if (error == ERROR_SUCCESS) { error = Path_NormalizeText(secondText, base, true, false, resolveUNC); }
        if (error != ERROR_SUCCESS) { return error; }
        *order = _ComparePathTextOrdinal(firstText.c_str(), (int)firstText.length(),
                                         secondText.c_str(), (int)secondText.length());
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path comparison: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path comparison: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// A failed comparison compares the paths as given.
int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize, bool resolveUNC)
{
    assert(first && second);
    int order = 0;
    if (normalize && Path_ComparePathText(first, second, base, resolveUNC, &order) == ERROR_SUCCESS) {
        return order;
    }
    return _ComparePathTextOrdinal(first, -1, second, -1);
}
// ----------------------------------------------------------------------------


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

std::wstring_view Path_DirectoryViewText(LPCWSTR text)
{
    if (!text) { return {}; }
    std::wstring_view original(text);
    LPCWSTR const file = Path_FindFileNamePath(text);
    if (file > text) {
        original = original.substr(0, static_cast<size_t>(file - text));
    }
    return _PathTrimDirectory(original);
}

std::wstring_view Path_RootViewText(LPCWSTR text)
{
    if (!text || !*text) { return {}; }
    LPCWSTR const root_end = _Path_SkipRootText(text, wcslen(text));
    if (!root_end || root_end == text) { return {}; }
    return std::wstring_view(text, static_cast<size_t>(root_end - text));
}

// ----------------------------------------------------------------------------



void Path_RenameExtensionText(std::wstring& path, LPCWSTR ext)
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

// ----------------------------------------------------------------------------


static DWORD _PathGetFolderWithFallbackText(REFKNOWNFOLDERID folder, std::wstring& output, bool currentFallback);

// In prefix-only mode, a token at the start still triggers replacement of all its occurrences.
static DWORD _Path_ResolveCsidlTokensText(std::wstring& path, bool bPrefixOnly)
{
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
        std::wstring_view const input(path);
        std::wstring result;
        bool changed = false;
        for (const auto& entry : tokens) {
            size_t pos = (changed ? std::wstring_view(result) : input).find(entry.token);
            if (pos == std::wstring::npos || (bPrefixOnly && pos != 0)) { continue; }

            std::wstring folder;
            DWORD const error = _PathGetFolderWithFallbackText(*entry.folder, folder, entry.currentDirectoryFallback);
            if (error != ERROR_SUCCESS) {
                _LogPathFailure(L"Path token: folder preparation failed\n");
                return error;
            }

            size_t const tokenLength = wcslen(entry.token);
            if (!changed) { result.assign(input); }
            do {
                result.replace(pos, tokenLength, folder);
                pos = result.find(entry.token, pos + folder.size());
            } while (pos != std::wstring::npos);
            changed = true;
        }
        if (changed) { path.swap(result); }
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path token: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path token: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}
// ----------------------------------------------------------------------------


static DWORD _ExpandEnvironmentText(std::wstring& text);

static DWORD _PathExpandEnvStringsText(std::wstring& path)
{
    try {
        std::wstring candidate(path);
        DWORD error = _Path_ResolveCsidlTokensText(candidate, false);
        if (error != ERROR_SUCCESS) { return error; }
        _PathTrimText(candidate, L'"');
        _PathTrimText(candidate, L'\'');
        error = _ExpandEnvironmentText(candidate);
        if (error != ERROR_SUCCESS) { return error; }
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path expansion: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path expansion: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

bool Path_ExpandEnvStringsText(std::wstring& path)
{
    return _PathExpandEnvStringsText(path) == ERROR_SUCCESS;
}

// ----------------------------------------------------------------------------

DWORD Path_ExpandCommandLine(std::wstring& command)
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

DWORD Path_ExpandToolSetting(std::wstring& command)
{
    if (command.find(PATH_CSIDL_MYDOCUMENTS) != std::wstring::npos ||
        command.find(PATH_CSIDL_DESKTOP) != std::wstring::npos ||
        command.find(PATH_CSIDL_FAVORITES) != std::wstring::npos) {
        std::wstring result(command);
        if (!Path_ExpandEnvStringsText(result)) {
            return ERROR_INVALID_DATA;
        }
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

DWORD Path_ExpandEnvironment(std::wstring& text)
{
    return _ExpandEnvironment(text.c_str(), text);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetModuleFilePathText()
//
//  Returns the full path of the current module's executable.
//  A successful result is cached until Path_ReleaseCaches().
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
                std::wstring value(buffer.c_str(), length);
                if (_PathCanonicalizeText(value) == ERROR_SUCCESS && !value.empty()) {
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

bool Path_GetModuleFilePathText(std::wstring& output)
{
    if (!_EnsureModulePath()) {
        return false;
    }
    std::wstring value(_ModulePathCache());
    output.swap(value);
    return true;
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetAppDirectoryText()
//
//  Returns the directory containing the current module's executable.
//  Result is cached on first call until Path_ReleaseCaches().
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

bool Path_GetAppDirectoryText(std::wstring& output)
{
    if (!_EnsureAppDirectory()) {
        return false;
    }
    std::wstring value(_AppDirectoryCache());
    output.swap(value);
    return true;
}

// ----------------------------------------------------------------------------


bool Path_IsRelativePath(LPCWSTR path)
{
    return _Path_IsRelativeText(path, path ? wcslen(path) : 0);
}
// ----------------------------------------------------------------------------


DWORD Path_IsPrefixText(LPCWSTR prefix, LPCWSTR path, bool* result)
{
    assert(prefix && path && result);
    try {
        std::wstring prefixCopy(prefix ? prefix : L"");
        std::wstring pathCopy(path ? path : L"");
        DWORD error = _PathCanonicalizeText(prefixCopy);
        if (error == ERROR_SUCCESS) { error = _PathCanonicalizeText(pathCopy); }
        if (error != ERROR_SUCCESS) { return error; }
        size_t const length = prefixCopy.size();
        *result = length > 0 && pathCopy.size() >= length &&
            _PathTextEqualOrdinal(pathCopy.c_str(), prefixCopy.c_str(), length) &&
            (pathCopy.size() == length || pathCopy[length] == L'\\' || prefixCopy.back() == L'\\');
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path prefix: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path prefix: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}
// ----------------------------------------------------------------------------


static size_t _PathCommonPrefixLength(std::wstring_view first, std::wstring_view second)
{
    size_t const limit = min_s(first.size(), second.size());
    size_t cnt = 0;
    while (cnt < limit && _PathTextEqualOrdinal(&first[cnt], &second[cnt], 1)) { ++cnt; }
    return cnt;
}

// ----------------------------------------------------------------------------


// ============================================================================
// 
// Path_FindExtensionPath()
//
// when this function returns successfully, points to the "." character that
// precedes the extension within the path.
// If no extension is found, it points to the string's terminating null character.
//
LPCWSTR Path_FindExtensionPath(LPCWSTR path)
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


LPCWSTR Path_FindFileNamePath(LPCWSTR path)
{
    return _Path_FindFileNameFromRoot(_Path_SkipRootText(path, path ? wcslen(path) : 0));
}
// ----------------------------------------------------------------------------


static bool _PathShouldQuoteSpaces(std::wstring_view source, bool force)
{
    return (force || source.find(L' ') != std::wstring_view::npos) &&
        (source.empty() || source.front() != L'"');
}

void Path_AppendQuotedSpaces(std::wstring& output, std::wstring_view source, bool force)
{
    bool const quote = _PathShouldQuoteSpaces(source, force);
    if (quote) { output.push_back(L'"'); }
    output.append(source);
    if (quote) { output.push_back(L'"'); }
}

// ----------------------------------------------------------------------------


std::wstring_view Path_UnQuoteSpacesView(std::wstring_view path)
{
    while (!path.empty() && (_PathTrimSpace(path.front()) || path.front() == L'"')) {
        path.remove_prefix(1);
    }
    while (!path.empty() && (_PathTrimSpace(path.back()) || path.back() == L'"')) {
        path.remove_suffix(1);
    }
    return path;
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

bool Path_IsRootRelativePath(LPCWSTR path)
{
    return !_Path_IsRelativeText(path, path ? wcslen(path) : 0) &&
        !_Path_IsUNCText(path) && _Path_GetDriveNumberText(path) == -1;
}
// ----------------------------------------------------------------------------


// ----------------------------------------------------------------------------


DWORD Path_GetFileAttributesPath(LPCWSTR path)
{
    DWORD attributes = INVALID_FILE_ATTRIBUTES;
    _CallWithLongPath(path, [&](LPCWSTR longPath) { attributes = GetFileAttributesW(longPath); });
    return attributes;
}

// ----------------------------------------------------------------------------


bool Path_SetFileAttributesPath(LPCWSTR path, DWORD dwAttributes)
{
    bool res = false;
    _CallWithLongPath(path, [&](LPCWSTR longPath) { res = SetFileAttributesW(longPath, dwAttributes); });
    return res;
}

// ----------------------------------------------------------------------------


bool Path_GetFileAttributesExPath(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID lpInfo)
{
    bool res = false;
    _CallWithLongPath(path, [&](LPCWSTR longPath) { res = GetFileAttributesExW(longPath, level, lpInfo); });
    return res;
}

DWORD Path_QueryAttributesPath(LPCWSTR path, WIN32_FILE_ATTRIBUTE_DATA* data)
{
    assert(path && data);
    if (Path_GetFileAttributesExPath(path, GetFileExInfoStandard, data)) { return ERROR_SUCCESS; }
    DWORD const error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        *data = {};
        data->dwFileAttributes = INVALID_FILE_ATTRIBUTES;
        return ERROR_SUCCESS;
    }
    if (error == ERROR_NOT_ENOUGH_MEMORY) { return ERROR_OUTOFMEMORY; }
    return error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE;
}

// ----------------------------------------------------------------------------


HANDLE Path_CreateFilePath(LPCWSTR path, DWORD dwAccess, DWORD dwShare,
                                        LPSECURITY_ATTRIBUTES lpSA, DWORD dwCreation,
                                        DWORD dwFlagsAndAttrs, HANDLE hTemplate)
{
    HANDLE hFile = INVALID_HANDLE_VALUE;
    _CallWithLongPath(path, [&](LPCWSTR longPath) {
        hFile = CreateFileW(longPath, dwAccess, dwShare, lpSA, dwCreation, dwFlagsAndAttrs, hTemplate);
    });
    return hFile;
}

// ----------------------------------------------------------------------------


bool Path_DeleteFilePath(LPCWSTR path)
{
    bool res = false;
    _CallWithLongPath(path, [&](LPCWSTR longPath) { res = DeleteFileW(longPath); });
    return res;
}

// ----------------------------------------------------------------------------


bool Path_ReplaceFilePath(LPCWSTR replaced, LPCWSTR lpszReplacementFile)
{
    bool res = false;
    _CallWithLongPath(replaced, [&](LPCWSTR longPath) {
        res = ReplaceFileW(longPath, lpszReplacementFile, NULL, REPLACEFILE_IGNORE_MERGE_ERRORS, NULL, NULL);
    });
    return res;
}
// ----------------------------------------------------------------------------


bool Path_MoveFileExPath(LPCWSTR lpszSource, LPCWSTR destination, DWORD dwFlags)
{
    bool res = false;
    _CallWithLongPath(destination, [&](LPCWSTR longPath) { res = MoveFileExW(lpszSource, longPath, dwFlags); });
    return res;
}
// ----------------------------------------------------------------------------


bool Path_CopyFilePath(LPCWSTR source, LPCWSTR destination, bool failIfExists)
{
    bool copied = false;
    _CallWithLongPath(source, [&](LPCWSTR longSource) {
        _CallWithLongPath(destination, [&](LPCWSTR longDestination) {
            copied = CopyFileW(longSource, longDestination, failIfExists);
        });
    });
    return copied;
}
// ----------------------------------------------------------------------------


HANDLE Path_FindFirstFilePath(LPCWSTR path, LPWIN32_FIND_DATAW lpFindData)
{
    HANDLE hFind = INVALID_HANDLE_VALUE;
    _CallWithLongPath(path, [&](LPCWSTR longPath) { hFind = FindFirstFileW(longPath, lpFindData); });
    return hFind;
}

// ----------------------------------------------------------------------------


// Creates path and its missing parents. SHCreateDirectoryExW is limited to 248 characters even with the
// long-path opt-in; walking back only while the parent is missing avoids parsing the root.
HRESULT Path_CreateDirectoryExPath(LPCWSTR path)
{
    if (StrIsEmptyW(path) || _Path_IsRelativeText(path, wcslen(path))) {
        return HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME);
    }
    std::wstring directory;
    try {
        directory.assign(path);
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Create directory: allocation failed\n");
        return HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY);
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Create directory: length limit exceeded\n");
        return HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY);
    }
    size_t const full = directory.size();
    auto const isSeparator = [&directory](size_t pos) { return directory[pos] == L'\\' || directory[pos] == L'/'; };
    // creates directory[0, length): ERROR_SUCCESS or the Win32 error
    auto const create = [&directory](size_t length) {
        WCHAR const saved = directory[length];
        directory[length] = L'\0';
        BOOL created = FALSE;
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        // unprefixed, CreateDirectoryW leaves room for an 8.3 file name: MAX_PATH - 12
        _CallWithLongPath(directory.c_str(), [&](LPCWSTR longPath) { created = CreateDirectoryW(longPath, NULL); },
                          MAX_PATH_EXPLICIT - 12);
        DWORD const error = created ? ERROR_SUCCESS : GetLastError();
        directory[length] = saved;
        return error;
    };

    size_t length = full;
    DWORD error = create(length);
    while (error == ERROR_PATH_NOT_FOUND) {
        size_t parent = length;
        while (parent > 0 && isSeparator(parent - 1)) { --parent; }
        while (parent > 0 && !isSeparator(parent - 1)) { --parent; }
        if (parent == 0) { break; }
        length = parent;
        error = create(length);
    }
    while ((error == ERROR_SUCCESS || error == ERROR_ALREADY_EXISTS) && length < full) {
        while (length < full && isSeparator(length)) { ++length; }
        if (length == full) { break; }
        while (length < full && !isSeparator(length)) { ++length; }
        error = create(length);
    }

    if (error == ERROR_SUCCESS) {
        return S_OK;
    }
    if (length == full && (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS)) {
        // the same status is reported for an existing file: only a directory is "already exists"
        return HRESULT_FROM_WIN32(IsExistingDirectory(Path_GetFileAttributesPath(path)) ? ERROR_ALREADY_EXISTS : ERROR_FILE_EXISTS);
    }
    return HRESULT_FROM_WIN32(error);
}

// ----------------------------------------------------------------------------


// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetCurrentDirectoryText()
//
//  Returns the current working directory.
//  Result is cached on first call until Path_ReleaseCaches().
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

bool Path_GetCurrentDirectoryText(std::wstring& output)
{
    if (!_EnsureCurrentDirectory()) {
        return false;
    }
    std::wstring value(_CurrentDirectoryCache());
    output.swap(value);
    return true;
}

void Path_ReleaseCaches()
{
    std::wstring().swap(_ModulePathCache());
    std::wstring().swap(_AppDirectoryCache());
    std::wstring().swap(_CurrentDirectoryCache());
}
// ----------------------------------------------------------------------------

DWORD Path_GetLongPathNameText(std::wstring& path)
{
    try {
        _PrependLongPathPrefixText(path);

        DWORD const _len = GetLongPathNameW(path.c_str(), NULL, 0);
        if (!_len) {
            DWORD const error = GetLastError();
            return error ? error : ERROR_INVALID_DATA;
        }
        std::wstring buffer(_len, L'\0');
        DWORD const len = GetLongPathNameW(path.c_str(), buffer.data(), _len);
        if (!len || len >= _len || buffer[len] != L'\0' || wcslen(buffer.c_str()) != len) {
            DWORD const error = len ? ERROR_INSUFFICIENT_BUFFER : GetLastError();
            _LogPathFailure(L"Long path: conversion failed or result exceeds buffer\n");
            return error ? error : ERROR_INVALID_DATA;
        }
        buffer.resize(len);
        if (len > 2) {
            size_t const pos = buffer.find(L':');
            if (pos != std::wstring::npos && pos > 0) {
                CharUpperBuffW(&buffer[pos - 1], 1);
            }
        }
        path.swap(buffer);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Long path: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Long path: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_GetDisplayNamePath()
//
void Path_GetDisplayNamePath(LPWSTR lpszDisplayName, DWORD cchDisplayName, LPCWSTR path, LPCWSTR repl, bool bStripPath)
{
    Path_GetDisplayNamePathChecked(lpszDisplayName, cchDisplayName, path, repl, bStripPath);
}

bool Path_GetDisplayNamePathChecked(LPWSTR lpszDisplayName, DWORD cchDisplayName, LPCWSTR path, LPCWSTR repl, bool bStripPath)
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
//  Path_GetLnkPathText()
//
//  Try to get the path to which a lnk-file is linked
//
bool Path_GetLnkPathText(LPCWSTR link, std::wstring* target)
{
    if (!link) {
        return false;
    }

    bool bSucceeded = false;

    IShellLink* psl = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL,
            CLSCTX_INPROC_SERVER,
            IID_IShellLink, (void**)&psl))) {

        IPersistFile* ppf = NULL;
        if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf))) {

            if (SUCCEEDED(ppf->Load(link, STGM_READ))) {
                try {
                    std::wstring result(PATHLONG_MAX_CCH, L'\0');
                    WIN32_FIND_DATA fd = { 0 };
                    if (NOERROR == psl->GetPath(result.data(), (int)result.size(), &fd, 0)) {
                        size_t const end = result.find(L'\0');
                        if (end != std::wstring::npos) {
                            result.resize(end);
                            if (!target) {
                                bSucceeded = true;
                            }
                            else if (!result.empty() && _PathCanonicalizeText(result) == ERROR_SUCCESS) {
                                target->swap(result);
                                bSucceeded = true;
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
            ppf->Release();
        }
        psl->Release();
    }

    return bSucceeded;
}

// A path with the ".lnk" extension that the Shell loads as a link.
static bool _IsLnkFileText(LPCWSTR path)
{
    LPCWSTR const extension = Path_FindExtensionPath(path);
    return extension && _wcsicmp(extension, L".lnk") == 0 && Path_GetLnkPathText(path, nullptr);
}

bool Path_ResolveShortcutText(std::wstring& path)
{
    if (!_IsLnkFileText(path.c_str())) {
        return true;
    }
    return Path_GetLnkPathText(path.c_str(), &path);
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_IsDirectoryWritablePath()
//
bool Path_IsDirectoryWritablePath(LPCWSTR path)
{
    // create a self-deleting probe file, which tests actual write permission; GetTempFileNameW is not long-path aware
    if (StrIsEmptyW(path)) { return false; }
    std::wstring probe;
    for (DWORD attempt = 0; attempt < 16; ++attempt) {
        WCHAR name[32] = { L'\0' };
        StringCchPrintfW(name, COUNTOF(name), L"NP3%08lX%08lX.tmp", GetCurrentProcessId(), GetTickCount() + attempt);
        try {
            probe.assign(path);
        }
        catch (const std::bad_alloc&) {
            _LogPathFailure(L"Writable directory probe: allocation failed\n");
            return false;
        }
        catch (const std::length_error&) {
            _LogPathFailure(L"Writable directory probe: length limit exceeded\n");
            return false;
        }
        if (_PathAppendText(probe, name) != ERROR_SUCCESS) { return false; }
        HANDLE const hFile = Path_CreateFilePath(probe.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                                 FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
        if (IS_VALID_HANDLE(hFile)) {
            CloseHandle(hFile);
            return true;
        }
        if (GetLastError() != ERROR_FILE_EXISTS) { return false; }
    }
    return false;
}
// ----------------------------------------------------------------------------


// ============================================================================
//
//  Path_CreateFavLnkPath()
//  Create a Notepad3 favorites link
//
bool Path_CreateFavLnkPath(LPCWSTR lpszLinkName, LPCWSTR target, LPCWSTR directory)
{
    if (StrIsEmptyW(lpszLinkName)) {
        return true;
    }

    bool bSucceeded = false;

    if (!directory || !target) {
        return false;
    }
    std::wstring link;
    try {
        link.assign(directory);
        if (_PathAppendText(link, lpszLinkName) != ERROR_SUCCESS) {
            return false;
        }
        Path_RenameExtensionText(link, L".lnk");
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Favorites link: allocation failed\n");
        return false;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Favorites link: length limit exceeded\n");
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA data;
    // Save overwrites, so a failed query must not read as "no link yet".
    if (Path_QueryAttributesPath(link.c_str(), &data) != ERROR_SUCCESS) {
        _LogPathFailure(L"Favorites link: attribute query failed\n");
        return false;
    }
    if (!IsExistingFile(data.dwFileAttributes)) {

        IShellLink* psl = NULL;
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, NULL,
                CLSCTX_INPROC_SERVER,
                IID_IShellLink, (void**)&psl)))
        {
            IPersistFile* ppf = NULL;
            if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf)))
            {
                /*MultiByteToWideChar(CP_ACP,MB_PRECOMPOSED,tchLnkFileName,-1,wsz,MAX_PATH_EXPLICIT);*/

                if (SUCCEEDED(psl->SetPath(target)) &&
                    SUCCEEDED(ppf->Save(link.c_str(), true))) {
                    bSucceeded = true;
                }
                ppf->Release();
            }
            psl->Release();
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

    bool bSucceeded = false;

    try {
        std::wstring desktop;
        if (Path_GetKnownFolderText(FOLDERID_Desktop, desktop) != ERROR_SUCCESS || desktop.empty()) {
            return false;
        }
        std::wstring lnkfile(PATHLONG_MAX_CCH + 1, L'\xffff'); // Detect missing Shell termination.
        BOOL fMustCopy = FALSE;
        if (SHGetNewLinkInfoW(pszDocumentPath, desktop.c_str(), lnkfile.data(), &fMustCopy, SHGNLI_PREFIXNAME) &&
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
                        SUCCEEDED(psl->QueryInterface(IID_IPersistFile, (void**)&ppf))) {
                        if (SUCCEEDED(psl->SetPath(executable.c_str())) &&
                            SUCCEEDED(psl->SetArguments(args.c_str())) &&
                            SUCCEEDED(psl->SetDescription(pszDescription)) &&
                            SUCCEEDED(ppf->Save(lnkfile.c_str(), true))) {
                            bSucceeded = true;
                        }
                        ppf->Release();
                    }
                }
                catch (const std::bad_alloc&) {
                }
                catch (const std::length_error&) {
                }
                psl->Release();
            }
        }
    }
    catch (const std::bad_alloc&) {
    }
    catch (const std::length_error&) {
    }
    return bSucceeded;
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_BrowseDirectoryText()
//

static DWORD _Win32ErrorFromHResult(HRESULT hr)
{
    if (hr == E_OUTOFMEMORY) { return ERROR_OUTOFMEMORY; }
    if (HRESULT_FACILITY(hr) == FACILITY_WIN32 && HRESULT_CODE(hr) != 0) { return static_cast<DWORD>(HRESULT_CODE(hr)); }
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
        return FAILED(hr) ? _Win32ErrorFromHResult(hr) : ERROR_GEN_FAILURE;
    }

    DWORD dwOptions = 0;
    pfd->GetOptions(&dwOptions);
    pfd->SetOptions(dwOptions | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);

    if (lpszTitle && *lpszTitle) {
        pfd->SetTitle(lpszTitle);
    }

    IShellItem *psiDir = NULL;
    if (!initial.empty()) {
        if (SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(), NULL,
                IID_IShellItem, (void **)&psiDir)) && psiDir) {
            pfd->SetFolder(psiDir);
            psiDir->Release();
        }
    }

    hr = pfd->Show(hwndParent);

    DWORD error = _Win32ErrorFromHResult(hr);
    if (SUCCEEDED(hr)) {
        IShellItem *psiResult = NULL;
        hr = pfd->GetResult(&psiResult);
        if (SUCCEEDED(hr) && psiResult) {
            LPWSTR pszPath = NULL;
            hr = psiResult->GetDisplayName(SIGDN_FILESYSPATH, &pszPath);
            if (SUCCEEDED(hr) && pszPath) {
                try {
                    std::wstring selected(pszPath);
                    result.swap(selected);
                    error = ERROR_SUCCESS;
                }
                catch (const std::bad_alloc&) { error = ERROR_OUTOFMEMORY; }
                catch (const std::length_error&) { error = ERROR_FILENAME_EXCED_RANGE; }
            } else {
                error = _Win32ErrorFromHResult(hr);
            }
            CoTaskMemFree(pszPath);
            psiResult->Release();
        } else {
            error = _Win32ErrorFromHResult(hr);
        }
    }

    pfd->Release();
    return error;
}

DWORD Path_BrowseDirectoryText(HWND hwndParent, LPCWSTR title, std::wstring& directory)
{
    return _PathBrowseDirectory(hwndParent, title, directory.c_str(), directory);
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  PathCanonicalizeEx()
//
// A relative path is appended to a non-empty base; otherwise it is canonicalized alone.
static DWORD _PathCanonicalizeExText(std::wstring& path, LPCWSTR base)
{
    try {
        std::wstring const baseText(base ? base : L"");
        std::wstring candidate(path);
        _PathFixBackslashes(candidate.data());
        DWORD error = _Path_ResolveCsidlTokensText(candidate, true);
        if (error != ERROR_SUCCESS) { return error; }
        _PathTrimText(candidate, L'"');
        _PathTrimText(candidate, L'\'');
        error = _ExpandEnvironmentText(candidate);
        if (error != ERROR_SUCCESS) { return error; }

        if (!baseText.empty() && Path_IsRelativePath(candidate.c_str())) {
            std::wstring combined(baseText);
            error = _PathAppendText(combined, candidate.c_str());
            if (error != ERROR_SUCCESS) { return error; }
            candidate.swap(combined);
        }
        else {
            error = _PathCanonicalizeText(candidate);
            if (error != ERROR_SUCCESS) { return error; }
        }
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path canonicalization: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path canonicalization: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_NormalizeText()
//
// Best-effort: a failed step logs and keeps the result so far; an error only when an allocation
// outside those steps fails, which leaves path unchanged.
DWORD Path_NormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative, bool resolveUNC)
{
    try {
        std::wstring candidate(path);
        // A failed expansion continues with the quote-stripped input.
        _PathTrimText(candidate, L'"');
        _PathTrimText(candidate, L'\'');
        (void)_ExpandEnvironmentText(candidate);

        if (_Path_IsRelativeText(candidate.c_str(), candidate.length())) {
            std::wstring search(candidate);
            (void)_PathCanonicalizeExText(search, base);

            if (IsExistingFile(Path_GetFileAttributesPath(search.c_str()))) {
                candidate.swap(search);
            }
            else if (searchPathIfRelative) {
                search.erase(0, (size_t)(Path_FindFileNamePath(search.c_str()) - search.c_str()));
                bool found = false;
                try {
                    std::wstring buffer(PATHLONG_MAX_CCH, L'\0');
                    DWORD const length = SearchPathW(NULL, search.c_str(), NULL, PATHLONG_MAX_CCH, buffer.data(), NULL);
                    if (length > 0 && length < buffer.size()) {
                        candidate.assign(buffer.c_str());
                        found = true;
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
                    candidate.swap(search);
                }
            }
            else {
                // Use canonicalized path for non-existent files too (fixes #5306)
                candidate.swap(search);
            }
        }

        (void)_PathCanonicalizeText(candidate);
        (void)Path_GetLongPathNameText(candidate);

        if (_IsLnkFileText(candidate.c_str())) {
            Path_GetLnkPathText(candidate.c_str(), &candidate);
        }

        if (realPath) {

            // Skip GetFinalPathNameByHandleW for drive-letter paths when UNC resolution is disabled
            bool bSkipRealPath = false;
            if (!resolveUNC) {
                LPCWSTR const skip = _Path_SkipLPPrefixText(candidate.c_str());
                bSkipRealPath = (skip && iswalpha(skip[0]) && skip[1] == L':');
            }

            if (!bSkipRealPath) {
                // get real path name (based on version developed by zufuliu); backup semantics open directories,
                // and attribute access with full sharing opens files that others hold without read sharing
                HANDLE const hFile = CreateFileW(candidate.c_str(),
                    FILE_READ_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    NULL,
                    OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS,
                    NULL);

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
                            candidate.assign(ptr);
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
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path normalization: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path normalization: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

DWORD Path_CanonicalizeText(std::wstring& path, LPCWSTR base)
{
    return _PathCanonicalizeExText(path, base);
}
// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_RelativePathToText()
//
DWORD Path_RelativePathToText(std::wstring& recv, LPCWSTR from, DWORD attr_from, LPCWSTR to, DWORD attr_to, bool* relative)
{
    assert(from && to && relative);
    if (!from || !*from || !to || !*to) {
        _LogPathFailure(L"Relative path: invalid or empty input\n");
        return ERROR_INVALID_PARAMETER;
    }

    try {
        // ensure comparable paths (no relatives(..\)
        std::wstring paths[] = { from, to };
        for (std::wstring& path : paths) {
            DWORD const error = _PathCanonicalizeText(path);
            if (error != ERROR_SUCCESS) { return error; }
            if (path.empty()) {
                _LogPathFailure(L"Relative path: canonicalization failed\n");
                return ERROR_INVALID_PARAMETER;
            }
        }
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
            if (!_PathTextEqualOrdinal(&hfrom_buf[i], &hto_buf[i], 1)) {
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

        bool const same_root = root_f && root_t && (lenf == lent) && _PathTextEqualOrdinal(hfrom_buf, hto_buf, lenf);

        if (same_root) {

            // back to the last separator before the first difference, which both paths share
            LPCWSTR p = &hfrom_buf[i];
            while (p > r) {
                if ((p[-1] == L'\\') || (p[-1] == L'/') || (p[-1] == L':')) {
                    break;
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
            recv.swap(result);
        }
        else {
            recv.swap(paths[1]);
        }

        *relative = same_root;
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Relative path: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Relative path: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// ----------------------------------------------------------------------------

DWORD Path_GetKnownFolderText(REFKNOWNFOLDERID rfid, std::wstring& output)
{
    PWSTR folder = NULL;
    HRESULT const hr = SHGetKnownFolderPath(rfid, KF_FLAG_NO_ALIAS, NULL, &folder);
    std::unique_ptr<WCHAR, decltype(&CoTaskMemFree)> const knownFolder(folder, CoTaskMemFree);
    if (hr == HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)) { return ERROR_OUTOFMEMORY; }
    if (FAILED(hr)) { return _Win32ErrorFromHResult(hr); }
    if (!knownFolder) { return ERROR_PATH_NOT_FOUND; }
    try {
        output.assign(knownFolder.get());
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Known folder: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Known folder: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// Copying the current or application directory can throw std::bad_alloc or std::length_error.
static DWORD _PathGetFolderWithFallbackText(REFKNOWNFOLDERID folder, std::wstring& output, bool currentFallback)
{
    DWORD const error = Path_GetKnownFolderText(folder, output);
    if (error == ERROR_SUCCESS || error == ERROR_OUTOFMEMORY || error == ERROR_INSUFFICIENT_BUFFER) {
        return error;
    }
    if (currentFallback) {
        if (Path_GetCurrentDirectoryText(output)) { return ERROR_SUCCESS; }
        DWORD const currentError = GetLastError();
        if (currentError == ERROR_OUTOFMEMORY || currentError == ERROR_NOT_ENOUGH_MEMORY || currentError == ERROR_INSUFFICIENT_BUFFER) {
            return currentError;
        }
    }
    return Path_GetAppDirectoryText(output) && !output.empty() ? ERROR_SUCCESS : ERROR_PATH_NOT_FOUND;
}


// ============================================================================
//
//  PathRelativeToApp()
//
DWORD Path_RelativeToAppText(std::wstring& path, bool bSrcIsFile, bool bUnexpandEnv, bool bUnexpandMyDocs)
{
    try {
        std::wstring candidate(path);
        std::wstring app, documents, desktop, favorites, programs, relative;
        if (!Path_GetAppDirectoryText(app) || app.empty()) {
            _LogPathFailure(L"Relative path: folder preparation failed\n");
            return ERROR_PATH_NOT_FOUND;
        }
        DWORD error = _PathGetFolderWithFallbackText(FOLDERID_Documents, documents, true);
        if (error == ERROR_SUCCESS) { error = _PathGetFolderWithFallbackText(FOLDERID_Desktop, desktop, false); }
        if (error == ERROR_SUCCESS) { error = _PathGetFolderWithFallbackText(FOLDERID_Favorites, favorites, false); }
        if (error != ERROR_SUCCESS) {
            _LogPathFailure(L"Relative path: folder preparation failed\n");
            return error;
        }
#ifdef _WIN64
        auto const& programsFolder = FOLDERID_ProgramFiles;
#else
        auto const& programsFolder = FOLDERID_ProgramFilesX86;
#endif
        error = _PathGetFolderWithFallbackText(programsFolder, programs, false);
        if (error != ERROR_SUCCESS) {
            _LogPathFailure(L"Relative path: Program Files preparation failed\n");
            return error;
        }

        bool appDoc = false, pathDoc = false, appDesktop = false, pathDesktop = false, appFavorites = false, pathFavorites = false;
        error = Path_IsPrefixText(documents.c_str(), app.c_str(), &appDoc);
        if (error == ERROR_SUCCESS) { error = Path_IsPrefixText(documents.c_str(), candidate.c_str(), &pathDoc); }
        if (error == ERROR_SUCCESS) { error = Path_IsPrefixText(desktop.c_str(), app.c_str(), &appDesktop); }
        if (error == ERROR_SUCCESS) { error = Path_IsPrefixText(desktop.c_str(), candidate.c_str(), &pathDesktop); }
        if (error == ERROR_SUCCESS) { error = Path_IsPrefixText(favorites.c_str(), app.c_str(), &appFavorites); }
        if (error == ERROR_SUCCESS) { error = Path_IsPrefixText(favorites.c_str(), candidate.c_str(), &pathFavorites); }
        if (error != ERROR_SUCCESS) { return error; }
        bool const isRelative = Path_IsRelativePath(candidate.c_str());
        DWORD const attributes = bSrcIsFile ? FILE_ATTRIBUTE_NORMAL : FILE_ATTRIBUTE_DIRECTORY;
        struct FolderMatch { const std::wstring& folder; LPCWSTR token; bool appPrefix; bool pathPrefix; };
        const FolderMatch folders[] = {
            { documents, PATH_CSIDL_MYDOCUMENTS, appDoc, pathDoc },
            { desktop, PATH_CSIDL_DESKTOP, appDesktop, pathDesktop },
            { favorites, PATH_CSIDL_FAVORITES, appFavorites, pathFavorites }
        };
        bool converted = false;
        bool isRelativeTo = false;
        for (const auto& entry : folders) {
            if (bUnexpandMyDocs && !isRelative && !entry.appPrefix && entry.pathPrefix) {
                error = Path_RelativePathToText(relative, entry.folder.c_str(), FILE_ATTRIBUTE_DIRECTORY,
                    candidate.c_str(), attributes, &isRelativeTo);
                if (error != ERROR_SUCCESS) { return error; }
                if (isRelativeTo) {
                    std::wstring tokenized(entry.token);
                    error = _PathAppendText(tokenized, relative.c_str());
                    if (error != ERROR_SUCCESS) {
                        _LogPathFailure(L"Relative path: token preparation failed\n");
                        return error;
                    }
                    candidate.swap(tokenized);
                    converted = true;
                    break;
                }
            }
        }
        if (!converted && !isRelative && _PathCommonPrefixLength(app, programs) == 0) {
            error = Path_RelativePathToText(relative, app.c_str(), FILE_ATTRIBUTE_DIRECTORY,
                candidate.c_str(), attributes, &isRelativeTo);
            if (error != ERROR_SUCCESS) { return error; }
            if (isRelativeTo) { candidate.swap(relative); }
        }
        // Unexpansion fails only when an allocation fails.
        if (bUnexpandEnv && !Path_UnExpandEnvStringsText(candidate)) { return ERROR_OUTOFMEMORY; }
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Relative path: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Relative path: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// ----------------------------------------------------------------------------


// ----------------------------------------------------------------------------


//=============================================================================
//
//  (Path_)ExpandEnvironmentStrings()
//
static DWORD _ExpandEnvironmentText(std::wstring& text)
{
    try {
        std::wstring expanded;
        DWORD const error = _ExpandEnvironment(text.c_str(), expanded);
        if (error != ERROR_SUCCESS) {
            SetLastError(error);
            _LogPathFailure(L"Path environment expansion: expansion failed\n");
            return error;
        }
        text.swap(expanded);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Path environment expansion: buffer allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Path environment expansion: buffer length exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}

// ----------------------------------------------------------------------------


//=============================================================================
//
//  Path_AbsoluteFromAppText()
//
DWORD Path_AbsoluteFromAppText(std::wstring& path, bool bExpandEnv)
{
    try {
        std::wstring candidate(path);
        DWORD error = _Path_ResolveCsidlTokensText(candidate, true);
        if (error == ERROR_SUCCESS && bExpandEnv) { error = _PathExpandEnvStringsText(candidate); }
        if (error != ERROR_SUCCESS) { return error; }

        if (Path_IsRelativePath(candidate.c_str())) {
            std::wstring base;
            if (!Path_GetAppDirectoryText(base) || base.empty()) {
                _LogPathFailure(L"Absolute path: base preparation failed\n");
                return ERROR_PATH_NOT_FOUND;
            }
            error = _PathAppendText(base, candidate.c_str());
            if (error != ERROR_SUCCESS) { return error; }
            candidate.swap(base);
        }
        else {
            error = _PathCanonicalizeText(candidate);
            if (error != ERROR_SUCCESS) { return error; }
        }
        path.swap(candidate);
        return ERROR_SUCCESS;
    }
    catch (const std::bad_alloc&) {
        _LogPathFailure(L"Absolute path: allocation failed\n");
        return ERROR_OUTOFMEMORY;
    }
    catch (const std::length_error&) {
        _LogPathFailure(L"Absolute path: length limit exceeded\n");
        return ERROR_INSUFFICIENT_BUFFER;
    }
}


// ============================================================================
// ============================================================================

