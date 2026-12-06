---
status: agent-observed
verified-at: 862d2b8b886837ef5ed42a6e53b407673efc1b2d
owner: "@RaiKoHoff"
anchors:
  - path: src/PathLib.cpp
    symbol: _LongPathPrefix
  - path: src/PathLib.cpp
    symbol: _CallWithLongPath
  - path: src/PathLib.cpp
    symbol: _FilesystemPath
  - path: src/PathLib.cpp
    symbol: Path_ListFilesText
  - path: src/PathLib.cpp
    symbol: Path_StrgComparePathText
  - path: src/PathLib.cpp
    symbol: Path_ComparePathText
  - path: src/PathLib.cpp
    symbol: Path_QueryAttributesPath
  - path: src/PathLib.cpp
    symbol: Path_NormalizeText
  - path: src/PathLib.cpp
    symbol: Path_CreateDirectoryExPath
  - path: src/PathLib.cpp
    symbol: Path_ReplaceFilePath
  - path: src/PathLib.cpp
    symbol: Path_MoveFileExPath
  - path: src/Config/Config.cpp
    symbol: CreateIniFile
  - path: src/Notepad3.cpp
    symbol: Path_CreateDirectoryExPath
---

# PathLib and Long Paths

When to read: Any Win32 or `<filesystem>` file/path call on path text

Evidence scope: code inspection of long-path prefix conditions, comparison normalization/empty inputs, and two-path wrapper limitations; the `Path_CreateDirectoryExPath` result contract is additionally exercised by `test\test_regression\TestCreateDirectory.ps1` (agent-run at the commit above, on the real file system; paths beyond 248 characters with a forced `\\?\` prefix). The wrapper table is navigation, not a separately tested API guarantee. Human review is pending.

Do not call Win32 file APIs directly with path text. Use the PathLib wrappers, which conditionally apply the `\\?\` prefix when long paths are not enabled and the path is at least 260 characters. They first resolve the path with `GetFullPathNameW` (`/`, `.`, `..`, relative paths), which the prefix would otherwise turn off; a failed resolution leaves the path unprefixed (`_LongPathPrefix`).

Shell's [`StrRetToBufW`](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-strrettobufw) truncates names that do not fit; a successful conversion does not by itself establish a complete path. `src\Dlapi.cpp:IL_GetDisplayName` uses this API for selected filenames.

| Wrapper | Win32 API |
|---|---|
| `Path_CreateFilePath` | `CreateFileW` |
| `Path_DeleteFilePath` | `DeleteFileW` |
| `Path_GetFileAttributes[Ex]Path` | `GetFileAttributes[Ex]W` |
| `Path_QueryAttributesPath` | `GetFileAttributesExW`, telling a missing path from a failed query |
| `Path_SetFileAttributesPath` | `SetFileAttributesW` |
| `Path_ReplaceFilePath` | `ReplaceFileW` |
| `Path_MoveFileExPath` | `MoveFileExW` |
| `Path_CopyFilePath` | `CopyFileW` |
| `Path_ListFilesText` | `std::filesystem::directory_iterator`, file names only; a failure keeps the names listed before it |
| `Path_CreateDirectoryExPath` | `std::filesystem::create_directories` |
| `IsExistingFile` / `IsExistingDirectory` on `Path_GetFileAttributesPath` | `GetFileAttributesW` plus a type check |

- `Path_CreateFilePath()` preserves the `CreateFileW` last-error value across temporary-path cleanup, including the success status used by `CREATE_ALWAYS` and `OPEN_ALWAYS` to distinguish an existing file from a newly created one ([`CreateFileW`](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)). `Path_MoveFileExPath()` similarly preserves the `MoveFileExW` error on failure. Capture these values before subsequent operations; injected-cleanup cases in `test\test_regression\TestCreateDirectory.cpp` cover both boundaries.
- `Path_GetFileAttributesPath()` (`INVALID_FILE_ATTRIBUTES`) and `Path_GetFileAttributesExPath()` (`false`) report a missing file and a failed query alike; a failed allocation of the long-path copy sets `ERROR_NOT_ENOUGH_MEMORY` (`_CallWithLongPath`, which also preserves the API's last error). `IsExistingFile`/`IsExistingDirectory` cannot tell the cases apart; use `Path_QueryAttributesPath()` where a failed query must not read as absence.
- `Path_ReplaceFilePath()` prefixes only the replaced path; its replacement string is passed through. `Path_MoveFileExPath()` prefixes only the destination; its source string is passed through. These wrappers do not make both arguments long-path safe; `Path_CopyFilePath()` prefixes both.
- Compare nonempty paths with `Path_StrgComparePathText()` (`src\PathLib.cpp`): it normalizes only when `normalize` is true, then uses locale-independent, case-insensitive `CompareStringOrdinal`. Empty inputs are special: an empty first path returns `-1`, otherwise an empty second path returns `+1`; two empty paths do not compare equal. A normalization failure makes it compare the paths as given, which can read an alias as unequal; where a comparison decides a deletion, use `Path_ComparePathText()`, which reports allocation failures; a failed normalization step still compares the partly normalized text. For raw wide strings, prefer `CompareStringOrdinal(s1, -1, s2, -1, TRUE)` to retain ordinal rather than locale-dependent comparison. Never compare paths with `StrCmpIW` (`StringCchCompareXI`): it is linguistic and ignores characters such as the soft hyphen, so it can equate two different file names; `Path_IsPrefixText`, `Path_RelativePathToText` and the MRU lookup use the ordinal rule.
- Canonicalization (`Path_CanonicalizeText`, `Path_NormalizeText`, `Path_IsPrefixText`) stops `..` at the drive or share root, as `GetFullPathNameW` does; `Path_IsPrefixText` matches whole path components only (`C:\folder` is not a prefix of `C:\folder2`). See the `canonicalCases` and `prefixCases` tables in `test\test_harness\TestPathLib.cpp`.
- `Path_AppendText` lets a fully qualified `more` (drive root, UNC, `\\?\`) replace the base, as `PathCchCombine` does; drive-relative and root-relative fragments are appended (`TestAppendText` in `test\test_harness\TestPathLibCpp.cpp`).
- `Path_GetCurrentDirectoryText` returns the launch directory, not the process's: its cache is filled before `wWinMain` changes the current directory to the application directory (`src\Notepad3.cpp:_InitializeStartupDirectories`). The `%CSIDL:*%` folder fallbacks read the cached current and application directories; a test that injects `GetCurrentDirectoryW` or `GetModuleFileNameW` faults must call `Path_ReleaseCaches()` first, or the faults are never reached.
- `Path_NormalizeText` is best-effort: `ERROR_SUCCESS` does not mean every step succeeded. A failed expansion, canonicalization, long-path, shortcut or final-path step logs and continues; allocation and length failures are reported, also a step's (not a shortcut's), and leave the path unchanged ([declaration](../../src/PathLib.h#L34-L38)).
- `Path_ResolveShortcutText` checks the `.lnk` extension and validates the link with `Path_GetLnkPathText(link, nullptr)`; a failed validation leaves the path unchanged and cannot distinguish an invalid link from a Shell or allocation failure. A successful validation does not guarantee that the following target extraction succeeds ([`Path_GetLnkPathText`](../../src/PathLib.cpp), with mocked Shell and allocation cases in `test\test_harness\TestPathBrowse.cpp`).
- `Path_CreateDirectoryExPath(path)` in `src\PathLib.cpp` creates missing parents with `std::filesystem::create_directories` and returns a real `HRESULT`: `S_OK` when created; `HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` only when the path is an existing directory; `HRESULT_FROM_WIN32(ERROR_FILE_EXISTS)` when a file occupies the path or one of its parents; otherwise `HRESULT_FROM_WIN32(error)`. `create_directories` reports `ERROR_ALREADY_EXISTS` (183) for a file at or above the path too, so the wrapper checks the path's attributes before reporting an existing directory. "Already exists" is still a failure code: accept it with an explicit `hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` comparison next to `FAILED(hr)`, as `src\Config\Config.cpp:CreateIniFile`, `_BuildSnapshotPath` and the directory recreation in `src\Notepad3.cpp` do. `src\Styles.cpp:_EnsureThemesDirectory` deliberately ignores the result.
- `test\test_regression\TestCreateDirectory.ps1` compiles the production wrapper and those three callers against the real file system (created, existing directory, conflicting file, path failures) and injects raw statuses such as access denied; see [Windows build and test](../build-and-test/windows-build-and-test.md).
- MSVC's `<filesystem>` passes paths unprefixed and, with the long-path setting off, directory creation fails from 248 characters (`MAX_PATH` − 12): pass paths through `_FilesystemPath`, which prefixes from 248. `create_directories` returns `false` without an error for a path with a trailing separator, so `Path_CreateDirectoryExPath` drops it first (`TestCreateDirectory.cpp`).
