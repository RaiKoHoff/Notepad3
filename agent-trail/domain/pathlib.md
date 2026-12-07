---
status: agent-observed
verified-at: 862d2b8b886837ef5ed42a6e53b407673efc1b2d
owner: "@RaiKoHoff"
anchors:
  - path: src/PathLib.cpp
    symbol: Path_StrgComparePathText
  - path: src/PathLib.cpp
    symbol: Path_ComparePathText
  - path: src/PathLib.cpp
    symbol: Path_NormalizeText
---

# PathLib Path Text

When to read: Comparing, canonicalizing, normalizing or appending path text, or the cached directories

Evidence scope: code inspection of comparison normalization and empty inputs. Human review is pending.

Win32 and `<filesystem>` calls on path text follow [Long paths and Win32 wrappers](long-paths.md).

Shell's [`StrRetToBufW`](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-strrettobufw) truncates names that do not fit; a successful conversion does not by itself establish a complete path. `src\Dlapi.cpp:IL_GetDisplayName` uses this API for selected filenames.

- Compare nonempty paths with `Path_StrgComparePathText()` (`src\PathLib.cpp`): it normalizes only when `normalize` is true, then uses locale-independent, case-insensitive `CompareStringOrdinal`. Empty inputs are special: an empty first path returns `-1`, otherwise an empty second path returns `+1`; two empty paths do not compare equal. A normalization failure makes it compare the paths as given, which can read an alias as unequal; where a comparison decides a deletion, use `Path_ComparePathText()`, which reports allocation failures; a failed normalization step still compares the partly normalized text. For raw wide strings, prefer `CompareStringOrdinal(s1, -1, s2, -1, TRUE)` to retain ordinal rather than locale-dependent comparison. Never compare paths with `StrCmpIW` (`StringCchCompareXI`): it is linguistic and ignores characters such as the soft hyphen, so it can equate two different file names; `Path_IsPrefixText`, `Path_RelativePathToText` and the MRU lookup use the ordinal rule.
- Canonicalization (`Path_CanonicalizeText`, `Path_NormalizeText`, `Path_IsPrefixText`) stops `..` at the drive or share root, as `GetFullPathNameW` does; `Path_IsPrefixText` matches whole path components only (`C:\folder` is not a prefix of `C:\folder2`). See the `canonicalCases` and `prefixCases` tables in `test\test_harness\TestPathLib.cpp`.
- `Path_RelativeToAppText` leaves a relative path unchanged: its folder and application-directory conversions apply only to absolute paths. Resolve an application-relative path with `Path_AbsoluteFromAppText` (relative INI rows in `test\test_harness\TestIniFallback.cpp`).
- `Path_AppendText` lets a fully qualified `more` (drive root, UNC, `\\?\`) replace the base, as `PathCchCombine` does; drive-relative and root-relative fragments are appended (`TestAppendText` in `test\test_harness\TestPathLibCpp.cpp`).
- `Path_GetCurrentDirectoryText` returns the launch directory, not the process's: its cache is filled before `wWinMain` changes the current directory to the application directory (`src\Notepad3.cpp:_InitializeStartupDirectories`). The `%CSIDL:*%` folder fallbacks read the cached current and application directories; a test that injects `GetCurrentDirectoryW` or `GetModuleFileNameW` faults must call `Path_ReleaseCaches()` first, or the faults are never reached.
- `Path_NormalizeText` is best-effort: `ERROR_SUCCESS` does not mean every step succeeded. A failed expansion, canonicalization, long-path, shortcut or final-path step logs and continues; allocation and length failures are reported, also a step's (not a shortcut's), and leave the path unchanged ([declaration](../../src/PathLib.h#L34-L38)).
- `Path_ResolveShortcutText` checks the `.lnk` extension and validates the link with `Path_GetLnkPathText(link, nullptr)`; a failed validation leaves the path unchanged and cannot distinguish an invalid link from a Shell or allocation failure. A successful validation does not guarantee that the following target extraction succeeds ([`Path_GetLnkPathText`](../../src/PathLib.cpp), with mocked Shell and allocation cases in `test\test_harness\TestPathBrowse.cpp`).
