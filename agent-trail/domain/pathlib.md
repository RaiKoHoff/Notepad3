---
status: agent-observed
verified-at: 862d2b8b886837ef5ed42a6e53b407673efc1b2d
owner: "@RaiKoHoff"
anchors:
  - path: src/PathLib.cpp
    symbol: PrependLongPathPrefix
  - path: src/PathLib.cpp
    symbol: Path_StrgComparePath
  - path: src/PathLib.cpp
    symbol: Path_CreateDirectoryEx
  - path: src/PathLib.cpp
    symbol: Path_ReplaceFile
  - path: src/PathLib.cpp
    symbol: Path_MoveFileEx
  - path: src/Config/Config.cpp
    symbol: CreateIniFile
  - path: src/Notepad3.cpp
    symbol: Path_CreateDirectoryExPath
---

# PathLib and Long Paths

When to read: Any Win32 file/path call on `HPATHL` or path text

Evidence scope: code inspection of long-path prefix conditions, comparison normalization/empty inputs, and two-path wrapper limitations; the `Path_CreateDirectoryEx` result contract is additionally exercised by `test\test_harness\TestCreateDirectory.ps1` (agent-run at the commit above; the sub-248-character real-file-system cases only). The wrapper table is navigation, not a separately tested API guarantee. Human review is pending.

Do not call Win32 file APIs directly with `Path_Get(hpth)` or other path text. Use PathLib wrappers (handle or `LPCWSTR` form), which conditionally apply the `\\?\` prefix when long paths are not enabled and the path is at least 260 characters.

Shell's [`StrRetToBufW`](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-strrettobufw) truncates names that do not fit; a successful conversion does not by itself establish a complete path. `src\Dlapi.cpp:IL_GetDisplayName` uses this API for selected filenames.

| Wrapper | Win32 API |
|---|---|
| `Path_CreateFile` / `Path_CreateFilePath` | `CreateFileW` |
| `Path_DeleteFile` | `DeleteFileW` |
| `Path_GetFileAttributes[Ex]` / `Path_GetFileAttributes[Ex]Path` | `GetFileAttributes[Ex]W` |
| `Path_SetFileAttributes` / `Path_SetFileAttributesPath` | `SetFileAttributesW` |
| `Path_ReplaceFile` / `Path_ReplaceFilePath` | `ReplaceFileW` |
| `Path_MoveFileEx` / `Path_MoveFileExPath` | `MoveFileExW` |
| `Path_FindFirstFile` / `Path_FindFirstFilePath` | `FindFirstFileW` |
| `Path_CreateDirectoryEx` / `Path_CreateDirectoryExPath` | `SHCreateDirectoryExW` |
| `Path_IsExistingFile` / `Path_IsExistingDirectory` | `GetFileAttributesW` plus a type check |

- `Path_CreateFile()` (through `Path_CreateFilePath()`) preserves the `CreateFileW` last-error value across temporary-path cleanup, including the success status used by `CREATE_ALWAYS` and `OPEN_ALWAYS` to distinguish an existing file from a newly created one ([`CreateFileW`](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)). `Path_MoveFileEx()` similarly preserves the `MoveFileExW` error on failure. Capture these values before subsequent operations; injected-cleanup cases in `test\test_harness\TestCreateDirectory.cpp` cover both boundaries.
- `Path_ReplaceFile[Path]()` prefixes only the replaced path; its replacement string is passed through. `Path_MoveFileEx[Path]()` prefixes only the destination; its source string is passed through. These wrappers do not make both arguments long-path safe.
- Compare nonempty paths with `Path_StrgComparePath()` (`src\PathLib.cpp`): it normalizes only when `bNormalize` is true, then uses locale-independent, case-insensitive `CompareStringOrdinal`. Empty inputs are special: an empty first path returns `-1`, otherwise an empty second path returns `+1`; two empty paths do not compare equal. For raw wide strings, prefer `CompareStringOrdinal(s1, -1, s2, -1, TRUE)` to retain ordinal rather than locale-dependent comparison.
- `Path_IsLnkFile` checks the extension and calls `Path_GetLnkPath` to validate it; false cannot distinguish an invalid link from a Shell or allocation failure. A successful validation does not guarantee a subsequent target extraction succeeds ([`Path_IsLnkFile`](../../src/PathLib.cpp), [`Path_GetLnkPath`](../../src/PathLib.cpp); inspected at `5eea2346ad81937ef66cf75e885a72a2a4b2308c`, with mocked Shell and allocation cases in `test\test_harness\TestPathBrowse.cpp` on x86/x64 in the current worktree).
- `Path_QuoteSpaces` returning false is not a general failure signal: it also returns false when quoting is not forced and no space is present ([`Path_QuoteSpaces`](../../src/PathLib.cpp); inspected at `5eea2346ad81937ef66cf75e885a72a2a4b2308c`, with no-space and injected-failure cases in `test\test_harness\TestPathLib.c` on x86/x64).
- `Path_CreateDirectoryExPath(path)` in `src\PathLib.cpp` (and `Path_CreateDirectoryEx(hpth)`, which forwards to it) converts the raw Win32 status of `SHCreateDirectoryExW` to a real `HRESULT`: `S_OK` when created; `HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` only when the path is an existing directory; `HRESULT_FROM_WIN32(ERROR_FILE_EXISTS)` when a file occupies the path; otherwise `HRESULT_FROM_WIN32(status)`. `SHCreateDirectoryExW` reports `ERROR_ALREADY_EXISTS` (183) for an existing file too, so the wrapper checks the path's attributes before reporting an existing directory. "Already exists" is still a failure code: accept it with an explicit `hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` comparison next to `FAILED(hr)`, as `src\Config\Config.cpp:_CreateIniFilePath`, `_BuildSnapshotPath` and the directory recreation in `src\Notepad3.cpp` do. `src\Styles.cpp:_EnsureThemesDirectory` deliberately ignores the result.
- `test\test_harness\TestCreateDirectory.ps1` compiles the production wrapper and those three callers against the real file system (created, existing directory, conflicting file, path failures) and injects raw statuses such as access denied; see [Windows build and test](../build-and-test/windows-build-and-test.md).
- [Microsoft's `SHCreateDirectoryExW` contract](https://learn.microsoft.com/en-us/windows/win32/api/shlobj_core/nf-shlobj_core-shcreatedirectoryexw) documents a fully qualified path of at most 248 characters, including the terminating null. Prefixing in the wrapper is not evidence that this Shell API supports arbitrary long paths; its runtime limit has not been tested here.
