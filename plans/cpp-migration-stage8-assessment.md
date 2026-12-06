# Stage 8 assessment: RAII and the PathLib review

Plan item 8's last part ([plan](cpp-migration.md)), assessed read-only at `374c2e0f4`; nothing was built or run for it. Every finding cites the code. **Verified** means a reviewer re-read the code path; **traced** means a line-by-line model of the code produced it; anything else is reported and needs its own check before a fix. Each batch below needs the user's approval and focused tests.

## Conclusions

- **PathLib stays.** `std::filesystem` can replace none of its path-text functions without losing tested behavior: its `path::compare` and `hash_value` are case-sensitive (cppreference), its `lexically_normal` turns `a\..` into `.`, and nothing in it handles `%CSIDL:*%` tokens, quote trimming or environment expansion. Whether MSVC's `<filesystem>` handles paths over 260 characters without the opt-in is unverified (read `stl/src/filesystem.cpp` in microsoft/STL or run a 300-character fixture). Modern Win32 is the better target for PathLib's internals: `GetFullPathNameW`, `PathAllocCanonicalize`/`PathAllocCombine` (Windows 8, so always available), `CompareStringOrdinal`, and `CreateDirectoryW` loops.
- **OS floor:** the headers target Windows 10 1809 (`NTDDI_VERSION=0x0A000006`, `src\Notepad3.vcxproj:249`), but the runtime gate admits any Windows 10 (`IsWindows10OrGreater`, `src\Notepad3.cpp:1398`). An API newer than 1507 needs `GetProcAddress`, as `HasOptInToRemoveMaxPathLimit` does (`src\PathLib.cpp:309-315`). `Readme.md:77` still lists Windows 8.1, which the code refuses.
- **RAII is narrowly justified only for function-local heap buffers with several exits.** The exception path is closed: all 18 functions that mix a `try` with a Win32 acquire/release pair keep the handle outside a narrow `try` (for example `src\PathLib.cpp:1753-1776`). The real defects are stale or double releases and allocation-failure leaks; most fixes are ownership corrections, not wrappers.
- **A path type is worth having later, narrowly:** a `NormalizedPath` value over `std::wstring` with one case-insensitive ordinal equality, for the keys whose comparison rules diverge today (current file, INI file, instance lookup, drop snapshots, MRU equality). Not `std::filesystem::path` storage, whose comparisons are case-sensitive.

## PathLib findings

| # | Severity | Finding | Status |
|---|---|---|---|
| P1 | High | `Path_RelativePathToText` (`src\PathLib.cpp:2250-2303`) syncs back to `from[i]` when that character is a separator even though `to[i]` is mid-component: from `C:\a\b` (a directory, so it gets a trailing `\`) to `C:\a\b2\f.txt` gives `f.txt`. `Path_RelativeToAppText` picks the folder with `Path_IsPrefixText`, which has no component boundary (`:1310-1311`; `C:\folder` vs `C:\folder2` is asserted true at `test\test_harness\TestPathLib.cpp:304`). With the defaults `RelativeFileMRU` and `PortableMyDocs` (`src\Notepad3.cpp:1064-1065`), `C:\Users\me\Documents-old\a.txt` is stored as `%CSIDL:MYDOCUMENTS%\old\a.txt` and reopens a different file; the same flow stores the toolbar bitmap and settings paths. | Verified (relative-path step); traced (end to end) |
| P2 | High | `_PathCanonicalizeBuffer` (`src\PathLib.cpp:568-614`) has no root floor: `C:\a\..` → `C:` (the drive's current directory), `C:\..\x` → `x`, `\\server\share\..\x` → `\\server\x`, `\\?\C:\..\x` → `\\?\x`. Reachable from INI and command-line text through `Path_AbsoluteFromAppText`, `Path_CanonicalizeText`, `Path_AppendText` and `Path_NormalizeText`. Tests cover only in-root `..`. | Traced |
| P3 | Medium | `_LongPathPrefix` (`:344-365`) checks only length, an existing prefix and `\\`, so with the opt-in off it prefixes relative, drive-relative and root-relative paths and keeps `/` and `.`/`..` segments, which `\\?\` does not process (Microsoft Learn, Maximum Path Length Limitation). `Path_NormalizeText` passes an unresolved relative search path to it (`:2103`). | Reported |
| P4 | Medium | Comparison rules differ: `Path_StrgComparePathText` uses `CompareStringOrdinal` (`:835`); the MRU lookup uses `StrCmpIW` without normalization (`src\Config\Config.cpp:2980`); `Path_IsPrefixText` and `Path_RelativePathToText` use `_wcsnicmp`; `_PathCommonPrefixLength` uses `towupper` (`:1330`). One path can be found by one feature and missed by another. | Reported |
| P5 | Medium | `Path_NormalizeText(realPath)` opens with `GENERIC_READ` without `FILE_FLAG_BACKUP_SEMANTICS` or `FILE_SHARE_DELETE` (`:2154-2160`), so directories never resolve to UNC and files held without read sharing are skipped; it also reads Notepad3's global `Settings.ResolveToUNCPaths` (`:2147`). | Reported |
| P6 | Low | `Path_IsDirectoryWritablePath` probes with `GetTempFileNameW` on a prefixed directory and a `MAX_PATH` buffer (`:1806-1816`); `GetTempFileNameW` is not long-path aware, so long writable directories read as not writable, and atomic save falls back to a direct write there (`src\Edit.cpp:1557-1560`, `1676-1683`). | Reported |
| P7 | Low | `Path_CreateDirectoryExPath` uses `SHCreateDirectoryExW` (248-character limit, not covered by the opt-in) in both opt-in states (`:1561-1575`). | Reported |
| P8 | Low | Edge cases: `Path_AppendText` appends an absolute `more` (`C:\base` + `D:\x` → `C:\base\D:\x`, `:440-444`; a decision, not necessarily a bug); `Path_FindFileNamePath(L"C:foo.txt")` is empty (`:776-781`); `Path_GetLongPathNameText` uppercases the character before the first `:` anywhere (`:1663-1667`); `_Path_GetDriveNumberText` returns negatives other than -1 (`:1416-1417`); `Path_UnExpandEnvStringsText` matches case-sensitively (`:488`). Stale comments at `src\PathLib.cpp:7`, `:66`, `:794` and a dead `pathcch` include (`src\PathLib.h:17-19`). | Reported |

`Path_ExpandToolSetting`, `Path_ExpandEnvironment` and `Path_ReplaceFilePath` have no test that names them. `Path_ExpandCommandLine` duplicates `_Path_ResolveCsidlTokensText` (`:1028-1109` vs `:945-992`) with a different quote rule.

## RAII and resource findings

| # | Severity | Finding | Status |
|---|---|---|---|
| R1 | High | InfoBox: `static HBITMAP hIconBmp` (`src\Dialogs.cpp:138`) is deleted in `WM_DESTROY` but not reset (`:432-435`), so every later InfoBox passes the stale handle to `ResampleIconToBitmap`, which deletes it again (`:188` → `:7377`). A recycled GDI handle value can name an unrelated live object. On a DPI change (`:419`) the bitmap the control still holds is deleted, and `SetBitmapControl` may delete it again. | Verified (first path) |
| R2 | High | Modify Lines dialog: `static HFONT hFontHover` (`src\Edit.cpp:6899`) is deleted in `WM_DESTROY` without a reset (`:6962-6963`) and deleted again at the next `WM_INITDIALOG` (`:6925-6927`). | Reported |
| R3 | High | About dialog: `SetBitmapControlResample` → `ResampleImageBitmap` deletes the original bitmap when it resamples (`src\Dialogs.cpp:7515-7517`), and the caller deletes it again (`:1255`, `:1290`); without resampling the caller deletes the bitmap the control displays. `WM_DESTROY` never deletes the control's bitmap, so the copy leaks per open. | Verified (double delete) |
| R4 | Medium | The themes submenu is inserted into the menu bar (`src\Styles.cpp:617`), destroyed with it on a language switch (`src\MuiLanguage.cpp:590`), then destroyed again (`src\Styles.cpp:591-592`). | Reported |
| R5 | Medium | The encoding list view (no `LVS_SHAREIMAGELISTS`, `language\np3_en_us\dialogs_en_us.rc:714`, `726`) destroys its image list, which the dialog also destroys (`src\Dialogs.cpp:4362`). | Reported |
| R6 | Medium | Allocation-failure leaks of `AllocMem` buffers: `EditGetClipboardText` (`src\Edit.cpp:643-648`), `EditChar2Hex` (`:2513-2517`), the `EditSaveFile` MBCS branch (`:1805-1832`) and `_EvalTinyExpr` (`src\Notepad3.cpp:3299-3315`, also an early `return` at `:3313`). | Reported |
| R7 | Low | Other leaks: `InfoBoxLastError` when the dialog fails before `WM_INITDIALOG` (`src\Dialogs.cpp:702-711`); the `SelectDefEncodingDlgProc` image list (`:4104-4110`); `MakeBitmapButton`'s previous image list on DPI change (`:6853-6873`); MiniPath's `pidlEntry` in `DirList_Fill` and `DriveBox_Fill` (`minipath\src\Dlapi.cpp`) and the `IDM_POP_COPYNAME` clipboard data (`minipath\src\minipath.cpp:2618-2629`). | Reported |
| R8 | Low | `DestroyCursor`/`DestroyIcon` on shared `LoadCursor`/`LoadIcon` handles (`src\Styles.cpp:5580`, `5582`, `5638`, `5649`; `minipath\src\Helpers.cpp:60`, `70`; `minipath\src\Dialogs.cpp:2502-2504`). | Reported |

Found while reading, outside RAII: `ReleaseFileLock` inverts its result (`src\Config\Config.cpp:245`; no caller reads it); unchecked allocations in `EditSortLines` (`src\Edit.cpp:5811`, `5871`, `5873`) and elsewhere; an unbounded `lstrcpy` into a `MAX_PATH + 2` buffer (`minipath\src\minipath.cpp:3372-3373`); `CloseClipboard` after a failed `OpenClipboard` (`src\Notepad3.cpp:5906-5908`). Unverified: whether SimpleIni's container inserts (`src\Config\SimpleIni.h:2159`, `2210`) can throw `std::bad_alloc` while `LoadIniFileCache` holds the file lock (`src\Config\Config.cpp:385-393`); an `operator new` fault injection around it would settle it.

**Keep without RAII:**
- clipboard data and its deliberate close point in `EditGetClipboardText`;
- GDI objects selected into a DC (`src\Print.cpp:437-442` deletes the DC first);
- bitmaps, image lists and menus handed to controls or the menu bar;
- the InfoBox message buffer handed to the dialog procedure;
- process- and window-lifetime handles;
- `lpData` in `EditLoadFile`, reallocated through pointer-to-pointer APIs;
- COM interfaces in `src`, where some releases deliberately precede a dialog (`src\Helpers.cpp:285-288`);
- MiniPath's `__try`/`__finally` cleanup.

The undo and notification scopes are already RAII (`src\Notepad3.h:185-221`).

**Mechanism:** for heap buffers, `std::unique_ptr<T, decltype(&FreeMem)>`, the form PathLib already uses with `CoTaskMemFree` (`src\PathLib.cpp:1050`). No COM smart pointer or scope guard: no defect calls for one.

## Recommended batches

Fixes first, ordered by value and risk; each fits one review.

1. **Stale and double GDI releases (R1, R2, R3, `MakeBitmapButton` from R7):** reset the statics after deleting, stop deleting a bitmap the control still holds, follow `ResampleImageBitmap`'s consume-the-original contract at the About call sites and delete the control's bitmap on `WM_DESTROY`. A few lines in `src\Dialogs.cpp` and `src\Edit.cpp`; tests drive the dialog procedures twice with `DeleteObject` redirected to a counter that rejects a repeated handle (no harness extracts these procedures yet).
2. **Relative-path storage (P1):** back up to a boundary in both strings, and require a component boundary after the folder prefix in `Path_RelativeToAppText`. Changes stored MRU and settings text only for affected paths; add sibling-prefix rows and a Documents-sibling round trip through `_MRU_StorePath` in `TestPathPersistence.cpp`.
3. **Root floor in the canonicalizer (P2):** clamp `..` at the root length from `_Path_SkipRootText`; confirm the traced table in C++ first.
4. **Heap leaks (R6) with the `FreeMem` deleter, plus the `InfoBoxLastError` leak:** extend the `TestEdit.ps1` and `TestNotepad3.ps1` extractions with a fail-at-N `AllocMem` and a live-allocation count (templates: `test\test_harness\TestFindPatternSupport.h:26-31`, `TestMRUIconLifetime.cpp:10-34`).
5. **Safe long-path prefixing (P3):** prefix only fully qualified paths after `/` conversion and dot resolution; tests must force both opt-in states.
6. **One comparison rule (P4):** `CompareStringOrdinal` in the prefix, relative-path and common-prefix helpers; the MRU lookup through `Path_StrgComparePathText`.
7. **Ownership transfers and MiniPath (R4, R5, rest of R7, R8):** menu and image-list ownership, the MiniPath leaks (port the fixed Notepad3 `DirList_Fill` loop), and the shared-handle releases. Mostly manual checks; MiniPath has no harness.
8. **Real-path open and long directories (P5, P6, P7):** access 0 with backup semantics and full sharing, the UNC setting as a parameter, a `CREATE_NEW` probe instead of `GetTempFileNameW`, and a `CreateDirectoryW` loop.
9. **Cleanup (P8):** deduplicate the CSIDL expansion, add tests for the untested functions, fix the drive-number and case-sensitivity edge cases, drop the stale comments.
10. **Optional `NormalizedPath`:** replace the `"*?"` marker in `Paths.IniFile` (`src\Notepad3.cpp:11621`) with a flag first; about eight writers change, while the `.c_str()` and `.empty()` reads compile unchanged if the type keeps those members.
