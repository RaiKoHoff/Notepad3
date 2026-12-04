// encoding: UTF-8
/******************************************************************************
*                                                                             *
*                                                                             *
* Notepad3                                                                    *
*                                                                             *
* PathLib.h                                                                   *
*   Definition for dynamic wide char Long Path handling                       *
*   Based on DynStrg module                                                   *
*                                                                             *
*                                                  (c) Rizonesoft 2008-2026   *
*                                                    https://rizonesoft.com   *
*                                                                             *
*                                                                             *
*******************************************************************************/
#pragma once

// comment out PATHCCH_NO_DEPRECATE to show deprecated API
#define PATHCCH_NO_DEPRECATE 1
///#include <pathcch.h>

#include "TypeDefs.h"
#include "DynStrg.h"

#ifdef __cplusplus
extern "C++" {
#include <string>
#include <string_view>
// Return Win32 errors and leave input unchanged on failure; string allocation can throw.
DWORD Path_ExpandCommandLine(std::wstring& command);
DWORD Path_ExpandToolSetting(std::wstring& command);
DWORD Path_ExpandEnvironment(std::wstring& text);
bool Path_ExpandEnvStringsChecked(HPATHL path);
// Text form of Path_ExpandEnvStringsChecked: false and path unchanged on failure. Assignment can throw.
bool Path_ExpandEnvStringsText(std::wstring& path);
// Base text must remain valid during the call; normalization retains the handle API's best-effort failure reporting.
bool Path_CanonicalizeExText(HPATHL path, LPCWSTR base);
size_t Path_NormalizeExText(HPATHL path, LPCWSTR base, bool realPath, bool searchPathIfRelative);
int Path_StrgComparePathText(HPATHL first, HPATHL second, LPCWSTR base, bool normalize);
int Path_StrgComparePathText(HPATHL first, LPCWSTR second, LPCWSTR base, bool normalize);
// Compares without normalizing, as the forms above do with normalize false; allocation-free.
int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second);
int Path_StrgComparePathText(LPCWSTR first, LPCWSTR second, LPCWSTR base, bool normalize);
bool Path_AbsoluteFromAppChecked(HPATHL path, bool expand);
bool Path_RelativeToAppChecked(HPATHL path, bool sourceIsFile, bool unexpandEnv, bool unexpandMyDocs);
// Text forms of the four transforms above: same result as the handle form; false and path unchanged
// on a detected failure (Path_NormalizeText detects only copy failures). Assignment can throw.
bool Path_CanonicalizeText(std::wstring& path, LPCWSTR base);
bool Path_NormalizeText(std::wstring& path, LPCWSTR base, bool realPath, bool searchPathIfRelative);
bool Path_AbsoluteFromAppText(std::wstring& path, bool expand);
bool Path_RelativeToAppText(std::wstring& path, bool sourceIsFile, bool unexpandEnv, bool unexpandMyDocs);
bool Path_GetKnownFolderChecked(REFKNOWNFOLDERID folder, HPATHL output, bool* failed);
// Leaves output unchanged when the folder is unavailable; failed reports an out-of-memory lookup.
// Assignment can throw.
bool Path_GetKnownFolderText(REFKNOWNFOLDERID folder, std::wstring& output, bool* failed = nullptr);
bool Path_IsDirectoryWritablePath(LPCWSTR path);
// Shares the module cache; leaves output unchanged on initialization failure. Copying can throw.
bool Path_GetModuleFilePathText(std::wstring& output);
// Shares the application-directory cache; leaves output unchanged on initialization failure. Copying can throw.
bool Path_GetAppDirectoryText(std::wstring& output);
// Shares the current-directory cache; leaves output unchanged on initialization failure. Copying can throw.
bool Path_GetCurrentDirectoryText(std::wstring& output);
bool Path_CreateFavLnkPath(LPCWSTR linkName, LPCWSTR target, LPCWSTR directory);
DWORD Path_BrowseDirectoryText(HWND owner, LPCWSTR title, std::wstring& directory);
// Joins and canonicalizes as Path_Append does; leaves path unchanged on failure. Assignment can throw.
bool Path_AppendText(std::wstring& path, LPCWSTR more);
// Replaces the extension as Path_RenameExtension does. Assignment can throw.
void Path_RenameExtensionText(std::wstring& path, LPCWSTR ext);
HANDLE Path_FindFirstFilePath(LPCWSTR path, LPWIN32_FIND_DATAW findData);
HRESULT Path_CreateDirectoryExPath(LPCWSTR path);
bool Path_DeleteFilePath(LPCWSTR path);
// Prefixes only the replaced (destination) path, as Path_ReplaceFile and Path_MoveFileEx do.
bool Path_ReplaceFilePath(LPCWSTR replaced, LPCWSTR replacement);
bool Path_MoveFileExPath(LPCWSTR source, LPCWSTR destination, DWORD flags);
bool Path_GetFileAttributesExPath(LPCWSTR path, GET_FILEEX_INFO_LEVELS level, LPVOID info);
DWORD Path_GetFileAttributesPath(LPCWSTR path);
bool Path_SetFileAttributesPath(LPCWSTR path, DWORD attributes);
HANDLE Path_CreateFilePath(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
                           DWORD creation, DWORD flagsAndAttributes, HANDLE templateFile);
bool Path_IsValidUNCPath(LPCWSTR path);
bool Path_IsRelativePath(LPCWSTR path);
// Uses the legacy startup drive-root predicate, not general Windows path validation.
bool Path_IsRootRelativePath(LPCWSTR path);
LPCWSTR Path_FindFileNamePath(LPCWSTR path);
LPCWSTR Path_FindExtensionPath(LPCWSTR path);
// Views are invalidated by mutation or release of their source and may not be NUL-terminated.
std::wstring_view Path_DirectoryViewText(LPCWSTR path);
std::wstring_view Path_DirectoryView(HPATHL path);
// The root Path_StripToRoot keeps; empty when the path has none.
std::wstring_view Path_RootViewText(LPCWSTR path);
// Uses Path_QuoteSpaces rules, not command-line escaping. Source must not refer to output; allocation can throw.
void Path_AppendQuotedSpaces(std::wstring& output, std::wstring_view source, bool force);
// The part of path that Path_UnQuoteSpaces keeps.
std::wstring_view Path_UnQuoteSpacesView(std::wstring_view path);
// Reports invalid output or allocation failure; truncation retains legacy behavior.
bool Path_GetDisplayNamePathChecked(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR replacement, bool stripPath);
void Path_GetDisplayNamePath(LPWSTR display, DWORD capacity, LPCWSTR path, LPCWSTR replacement, bool stripPath);
// Unvalidated links are left unchanged; allocation during string assignment can throw.
bool Path_ResolveShortcutText(std::wstring& path);
}
#endif

#define PTHAPI __stdcall

// PATHCCH_MAX_CCH: (0x7FFF + 1 for NULL terminator)
#define PATHLONG_MAX_CCH 0x8000 

// ----------------------------------------------------------------------------
__forceinline size_t max_sz(const size_t x, const size_t y) { return (x < y) ? y : x; }
// ----------------------------------------------------------------------------

__forceinline LPCWSTR PTHAPI Path_Get(HPATHL hpth)
{
    return StrgGet((HSTRINGW)hpth);
}

__forceinline size_t PTHAPI Path_GetBufCount(HPATHL hpth)
{
    return StrgGetAllocLength((HSTRINGW)hpth);
}

__forceinline bool IsReadOnly(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && (dwFileAttr & FILE_ATTRIBUTE_READONLY));
}

__forceinline bool IsExistingFile(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && !(dwFileAttr & FILE_ATTRIBUTE_DIRECTORY));
}

__forceinline bool IsExistingDirectory(const DWORD dwFileAttr)
{
    return ((dwFileAttr != INVALID_FILE_ATTRIBUTES) && (dwFileAttr & FILE_ATTRIBUTE_DIRECTORY));
}

// ----------------------------------------------------------------------------

// get wchar buffer with at least MAX_PATH_EXPLICIT size to minimize reallocations
// execept for len = 0, where no reallocation (except buffer is NULL) is done
__forceinline LPWSTR PTHAPI Path_WriteAccessBuf(HPATHL hpth, size_t len)
{
    return StrgWriteAccessBuf((HSTRINGW)hpth, len ? max_sz(len, MAX_PATH_EXPLICIT) : 0);
}

__forceinline void PTHAPI Path_Sanitize(HPATHL hpth)
{
    StrgSanitize((HSTRINGW)hpth);
}

// ----------------------------------------------------------------------------
// ----------------------------------------------------------------------------



/**************************************************/
/*                                                */
/*          DYNAMIC WIDCHAR LONG PATH             */
/*                                                */
/**************************************************/

HPATHL PTHAPI          Path_Allocate(LPCWSTR path);
void PTHAPI            Path_Release(HPATHL hpth);
void PTHAPI            Path_Empty(HPATHL hpth, bool truncate);
int PTHAPI             Path_Reset(HPATHL hpth, LPCWSTR path);
size_t PTHAPI          Path_GetLength(HPATHL hpth);
HPATHL PTHAPI          Path_Copy(const HPATHL hpth);
bool PTHAPI            Path_Append(HPATHL hpth, LPCWSTR more);
void PTHAPI            Path_Swap(HPATHL hpth1, HPATHL hpth2);
void PTHAPI            Path_FreeExtra(HPATHL hpth_in_out, size_t keep_length);

bool PTHAPI            Path_FixBackslashes(HPATHL hpth_in_out);
bool PTHAPI            Path_Canonicalize(HPATHL hpth_in_out);
bool PTHAPI            Path_IsEmpty(const HPATHL hpth);
inline bool PTHAPI     Path_IsNotEmpty(const HPATHL hpth) { return !Path_IsEmpty(hpth); };
bool PTHAPI            Path_IsRoot(const HPATHL hpth);
bool PTHAPI            Path_IsValidUNC(const HPATHL hpth);

int PTHAPI             Path_StrgComparePath(const HPATHL hpth1, const HPATHL hpth2, const HPATHL hpth_wrkdir, const bool bNormalize);
bool PTHAPI            Path_RemoveFileSpec(HPATHL hpth_in_out);
bool PTHAPI            Path_StripPath(HPATHL hpth);
bool PTHAPI            Path_RenameExtension(HPATHL hpth, LPCWSTR ext);
void PTHAPI            Path_ExpandEnvStrings(HPATHL hpth_in_out);
void PTHAPI            Path_UnExpandEnvStrings(HPATHL hpth);
void PTHAPI            Path_GetModuleFilePath(HPATHL hpth_out);
void PTHAPI            Path_GetAppDirectory(HPATHL hpth_out);
bool PTHAPI            Path_IsRelative(const HPATHL hpath);
bool PTHAPI            Path_IsPrefix(const HPATHL hprefix, const HPATHL hpth);
// Zero means either no common prefix or a detected failure; failure leaves the output unchanged.
size_t PTHAPI          Path_CommonPrefix(const HPATHL hpth1, const HPATHL hpth2, HPATHL hpfx_out);
LPCWSTR PTHAPI         Path_FindFileName(const HPATHL hpth);
LPCWSTR PTHAPI         Path_FindExtension(const HPATHL hpth);
bool PTHAPI            Path_QuoteSpaces(HPATHL hpth_in_out, bool bForceQuotes);
void PTHAPI            Path_UnQuoteSpaces(HPATHL hpth_in_out);
int PTHAPI             Path_GetDriveNumber(const HPATHL hpth);
bool PTHAPI            Path_IsUNC(const HPATHL hpth);
wchar_t PTHAPI         Path_GetDriveLetterByNumber(const int number);
DWORD PTHAPI           Path_GetFileAttributes(const HPATHL hpth);
bool PTHAPI            Path_GetFileAttributesEx(const HPATHL hpth, GET_FILEEX_INFO_LEVELS level, LPVOID lpInfo);
bool PTHAPI            Path_SetFileAttributes(HPATHL hpth, DWORD dwAttributes);
HANDLE PTHAPI          Path_CreateFile(const HPATHL hpth, DWORD dwAccess, DWORD dwShare,
                                       LPSECURITY_ATTRIBUTES lpSA, DWORD dwCreation,
                                       DWORD dwFlagsAndAttrs, HANDLE hTemplate);
bool PTHAPI            Path_DeleteFile(const HPATHL hpth);
bool PTHAPI            Path_ReplaceFile(const HPATHL hpth_replaced, LPCWSTR lpszReplacementFile);
bool PTHAPI            Path_MoveFileEx(LPCWSTR lpszSource, const HPATHL hpth_dest, DWORD dwFlags);
HANDLE PTHAPI          Path_FindFirstFile(const HPATHL hpth, LPWIN32_FIND_DATAW lpFindData);
// S_OK: created; HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS): directory already exists (FAILED() is true - compare explicitly);
// any other value: failure (a conflicting file yields HRESULT_FROM_WIN32(ERROR_FILE_EXISTS))
HRESULT PTHAPI         Path_CreateDirectoryEx(const HPATHL hpth);
bool PTHAPI            Path_StripToRoot(HPATHL hpth_in_out);
bool PTHAPI            Path_GetCurrentDirectory(HPATHL hpth_out);
size_t PTHAPI          Path_ToShortPathName(HPATHL hpth_in_out);  // use only, if neccessary
size_t PTHAPI          Path_GetLongPathNameEx(HPATHL hpth_in_out);

void PTHAPI            Path_GetDisplayName(LPWSTR lpszDisplayName, const DWORD cchDisplayName, const HPATHL hpth, LPCWSTR repl, bool bStripPath);
bool PTHAPI            Path_GetLnkPath(const HPATHL hLnkFilePth, HPATHL hResPath_out);
bool PTHAPI            Path_IsLnkFile(const HPATHL hpth);
bool PTHAPI            Path_IsLnkToDirectory(const HPATHL hlnk_pth, HPATHL hpth_out);
bool PTHAPI            Path_IsDirectoryWritable(const HPATHL hpth);
bool PTHAPI            Path_CreateFavLnk(LPCWSTR lpszLinkName, const HPATHL hTargetPth, const HPATHL hDirPth);
bool PTHAPI            Path_CreateDeskLnk(LPCWSTR pszDocumentPath, LPCWSTR pszDescription);
bool PTHAPI            Path_BrowseDirectory(HWND hwndParent, LPCWSTR lpszTitle, HPATHL hpth_in_out, const HPATHL hbase, bool bNewDialogStyle);
bool PTHAPI            Path_CanonicalizeEx(HPATHL hpth_in_out, const HPATHL hdir_rel_base);
size_t PTHAPI          Path_NormalizeEx(HPATHL hpth_in_out, const HPATHL hpth_wrkdir, bool bRealPath, bool bSearchPathIfRelative);
bool PTHAPI            Path_RelativePathTo(HPATHL hrecv, const HPATHL hfrom, DWORD attr_from, const HPATHL hto, DWORD attr_to);
void PTHAPI            Path_RelativeToApp(HPATHL hpth_in_out, bool bSrcIsFile, bool bUnexpandEnv, bool bUnexpandMyDocs);
bool PTHAPI            Path_GetKnownFolder(REFKNOWNFOLDERID rfid, HPATHL hpth_out);

void PTHAPI            ExpandEnvironmentStrgs(HSTRINGW hstr, bool bStripQ);


// ============================================================================
// Duplicates for INTERMEDIATE DEV
// ============================================================================

bool PTHAPI Path_IsExistingDirectory(const HPATHL hpth);
bool PTHAPI Path_IsExistingFile(const HPATHL hpth);
bool PTHAPI PathIsExistingFile(LPCWSTR pszPath);

void PTHAPI Path_AbsoluteFromApp(HPATHL hpth_in_out, bool bExpandEnv);
void PTHAPI PathAbsoluteFromApp(LPWSTR lpszPath, const size_t cchPath, bool bExpandEnv);

// ============================================================================
// ============================================================================

