# C++ migration handoff

The remaining work and decision gates are in [cpp-migration.md](cpp-migration.md); finished batches, including every string-migration batch, are recorded in [cpp-migration-done.md](cpp-migration-done.md#string-migration-progress). Read `AGENTS.md` and the relevant agent-trail guidance before continuing. This handoff is a snapshot, not permission to bypass decision gates.

Snapshot: `cpp_dev_master` at `1aaea5579`, clean worktree, 2026-12-03. Stage 6 (retire `HPATHL`/`HSTRINGW` owners and interfaces) and stage 7 (internal C++ linkage) are in progress; stages 8 and 9 remain.

## Next session

1. Recheck `git status`, HEAD and the plan; preserve all tracked and untracked work.
2. The user drives the work with "next in plan". Each time:
   1. Inventory the remaining handle users (see "Remaining handle inventory" below) and propose the next cohesive batch with `AskUserQuestion`: three or four candidates, the recommended one first, and the shaping decision stated in the question.
   2. Implement the whole approved scope.
   3. Run the focused runners and compile-only builds (see "Verification recipe").
   4. Add the batch entry at the end of "String migration progress" in `cpp-migration-done.md`, not in the plan. Rewrite any plan open point the batch makes wrong.
   5. Check CRLF in every changed file and run the docs check.
   6. End with a trail harvest. Recommend only durable traps; no nitpicks. Write to the trail only after the user agrees.
   7. Give a commit message: a subject, a few bullets, and the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. The user stages and commits; use only read-only Git.
3. Linked builds, manual GUI tests and hidden-window tests are the user's. Do not run them without approval. Dlapi runs only with `-Windowless`.
4. Policy for text parameters: follow the [NULL/empty rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions). C++ text parameters are non-null: assert in Debug, and convert NULL to `L""` once at the boundary. Never construct a `std::wstring`/`std::wstring_view` from a possibly-NULL pointer. Never report NULL or empty as out of memory. Existing tolerant PathLib handle functions stay tolerant.
5. Prefer cohesive domain batches over single-field commits; use smaller ones where risk warrants. Ask before material behavior changes, explain why preserving an old behavior makes no sense when recommending a change, and record broader findings as plan open points.

## Remaining handle inventory

`HPATHL` uses at the snapshot, by file (`grep -c HPATHL`): `Notepad3.cpp` 34, `Config\Config.cpp` 27, `Dialogs.cpp` 19, `Styles.cpp` 4, `Helpers.cpp` 3, `Dlapi.cpp` 2, `MuiLanguage.cpp` 1, plus `PathLib.cpp` itself. `HSTRINGW` has no user outside DynStrg and PathLib. `Paths.CurrentFile` and `Paths.IniFile` are already `std::wstring`; `TypeDefs.h` only declares the handle types.

These candidate batches have not been selected or approved:

- **Recent Files dialog** (`Dialogs.cpp`): `_FileMRU_GetSelectedPath`, `_FileMRU_PublishResult`, `_FindExistingParentDir` and `_ShellOpenFolderInExplorer`, which use the handle `_GetParentDir`. Moving them to `_GetParentDirText` removes the second implementation; `TestFileMRUDialog.cpp` stubs `_GetParentDir`, and `TestDialogs.ps1` extracts it for the Run dialog (`RUN_USES_PARENT_DIR`).
- **INI resolution** (`Config.cpp`): `_CheckAndSetIniFile`, the redirect chain (`_HandleIniFileRedirect`, `_ReadIniRedirect`), `_CopyIniFile`/`_StoreIniFile`, `_CreateIniFilePath` and the known-folder search. This is the largest batch, with high startup impact; `TestPathLib.ps1` covers the redirects.
- **grepWin paths** (`Dialogs.cpp`): `_PrepareGrepWinLanguagePath`, the executable candidates and the INI path.
- **Notepad3.cpp remainder**, as separate domains:
  - The startup snapshots in `InitInstance` and `_LoadStartupFile`. `InitInstance` has `__try`, so it cannot own C++ objects (C2712); move the work into a helper.
  - The drop dispatch handles (`_OnDropOneFile`, `_RegisterDropForDispatch`, the comparisons).
  - Favorites, around line 6725.
  - The file-URL tooltip and hyperlink handles.
  - `FileLoad`'s `hopen_file`, `_OpenFileDlgPath`, `_SaveDialogSelectedPath` and the Save As remainder.
  - The `run->file` directory.
- **Styles** `_CopyThemePath` and **Helpers** `Path_CanonicalizeWithDocAnchor`/`_ResolveSelectionToPath`, once their callers are text.

Before migrating a `Path_WriteAccessBuf` example (`Dlapi.cpp`, `Config.cpp`), check whether it sits in active code or inside `#if 0`.

## Patterns established in this phase

- **PathLib text forms:** the text function `Path_XxxPath(LPCWSTR)`/`Path_XxxText(...)` holds the body, and the handle function forwards to it with `PathGet(hpth)`. Text forms are declared in the `extern "C++"` block of `PathLib.h` and defined with `extern "C++"` in `PathLib.cpp`. A template inside PathLib.cpp's C-linkage body needs its own `extern "C++" { }` block (C2894; recorded in the trail).
- **`std::wstring&` in/out transforms** (`Path_CanonicalizeText`, `Path_NormalizeText`, `Path_AbsoluteFromAppText`, `Path_RelativeToAppText`, `Path_AppendText`) go through `_TransformPathText`: an internal handle copy that publishes only on success. `Path_NormalizeText` reports only copy failures, because normalization stays best-effort.
- **Views and lookups:**
  - Views: `Path_DirectoryViewText`, `Path_RootViewText`, `Path_UnQuoteSpacesView`.
  - Queries: `Path_FindFileNamePath`, `Path_FindExtensionPath`, `Path_IsRelativePath`, `Path_IsRootRelativePath`.
  - Existence: `IsExistingFile`/`IsExistingDirectory(Path_GetFileAttributesPath(text))`.
  - Other text forms: `Path_IsDirectoryWritablePath`, `Path_GetKnownFolderText`, and the text-text `Path_StrgComparePathText(first, second)` (allocation-free, no normalization).
- **Startup helpers in `Notepad3.cpp`:** `_NormalizeStartupPath(destination, text, base, searchPath)` stores a normalized string and leaves the destination unchanged on failure; `_StoreStartupPath`/`_CopyStartupPath` remain for the handle callers.
- **Error mapping:** `std::bad_alloc` becomes `ERROR_OUTOFMEMORY` and `std::length_error` becomes `ERROR_INSUFFICIENT_BUFFER`, caught at the function that returns the Win32 error. Exceptions must not escape callbacks such as `EnumWindows` procedures.

## Verification recipe

- **Selecting runners:** grep `test\test_harness` (`*.ps1`, `*.cpp`, `*.c`) for every changed signature and for old source text used in `$source.Contains(...)` markers and extraction anchors. Run only the matching runners, on x86 and x64: `pwsh -NoProfile -File test\test_harness\<Runner>.ps1 -Architecture x86|x64`. Runners that are often affected: `TestNotepad3`, `TestPathLib`, `TestDialogs`, `TestStyles`, `TestHelpers`, `TestEdit`, `TestWebTemplates`, `TestOpenDialogDirectory` and `TestCreateDirectory`. The last two take `-Architecture` too, but are outside the module aggregate. Do not run `RunModuleTests.ps1` for a bounded batch.
- **Compile-only builds:** use the isolated Release Win32 and x64 `ClCompile` from [Windows build and test](../agent-trail/build-and-test/windows-build-and-test.md), with `/p:BuildProjectReferences=false` and the `IntDir`/`OutDir` overrides in the session scratchpad. MSB8029 is expected. Scratchpad helper scripts from earlier sessions are gone; recreate them if needed.
- **Harness conventions:**
  - Extraction runners fail on a missing signature. When an interface changes, add a source marker (an `#define X $([int]$source.Contains('…'))` line in the generated mode `.inc`) and keep the old branch, or skip the runner for older sources (as `TestToolbarPaths`/`TestOpenDialogDirectory` do).
  - Compute a marker into a variable first: an unbalanced parenthesis inside a quoted literal within `"$( … )"` is a PowerShell parse error.
  - A stub that must accept either a handle or text is a template; a plain unused overload trips C4505 under `/WX`.
- **Fault injection:** use `failHeapAt`/`failNewAt` loops that end when the injection is no longer consumed (`reachedEnd`). Where normalization is best-effort, assert "fails with out-of-memory or gives the correct result" rather than fixed failure indices. Drop the destination's capacity (`shrink_to_fit`, or assign a fresh string) when a case needs a store to allocate.
- **Text editing:** files are CRLF. Edit with the Edit tool or a bytes script, never `sed -i`. Write scripts to the scratchpad (no heredocs or inline `python -c` with backslashes) and pass `< /dev/null` to Python.

## Commit-history notes

- `7b84c9b90` has a misleading Run Browse subject: it migrates `RelaunchElevated`. `f7b9784ac` is the Run Browse batch, and `f33f890c4` migrates the elevated snapshots. The user accepted deferring the ownership race caused by reopening or replacing the reserved snapshot path; do not claim exclusive ownership.
- `3285df77d` (find-pattern state) and `c205dd63a` (prepared find string) share a subject but are different batches. `_EditGetFindStrg` returns a pointer into static string storage that is valid only until the next mutation. The `TestFindReplace.ps1` legacy-source skip is not coverage.
- `8d5ea1b62` and `f137edd6e` share a subject; both are needed (the scoped instance lookup and its `TestInstanceLookup.cpp`).
- `228d3b291` keeps the unused `BackgroundWorker` behind `BACKGROUND_WORKER`. Its cancellation waits indefinitely; do not substitute it for the watcher or icon workers, which cancel without joining.
- `3c946f8e7`: the column-support hint beside grepWin's `editorcmd` is not an implemented feature. For regex work the user chose the existing Scintilla/PCRE2 interface, not `std::regex`.
- Still-open gates: stage-7 linked builds for the resampler (`8000b27f0`), the linked and UI integration of find/replace, and Dlapi's hidden-window mode, which the user declined on the shared desktop.

## Carry-forward migration traps

- `StrgCreate(NULL)` can return a valid handle with no text buffer; `StrgGet` being null before initialization is normal. Check initialization via `StrgReset`, not `StrgGet` beforehand (`src\DynStrg.cpp:243-278`).
- `StrgWriteAccessBuf` can return the old undersized buffer after failed growth. Check `StrgGetAllocLength` against the requested capacity before a Win32 write (`src\DynStrg.cpp:150-183,515-524`); its pointer must also be reacquired after operations that can reallocate or swap. An already initialized `StrgReset` can likewise report success after failed growth, so its return value alone does not establish that a longer replacement fit.
- `Path_Allocate` may return a handle without copied text; checked bridges verify both the handle and exact `Path_Get` contents. `StrgReplace` remains for tests, including alternate-source WebTemplate coverage; don't remove it without preserving that coverage.
- Standard-string writable Win32 storage must be resized, not merely reserved, and returned lengths, terminators, embedded NULs and API failure conventions must be checked. Views are non-owning and not necessarily NUL-terminated. Avoid exceptions escaping Win32 callbacks, C ABI boundaries or worker entry points.
- `Path_GetCurrentDirectory` caches the first captured process directory until released. Startup captures it before `SetCurrentDirectoryW` switches to the module directory; a failed lookup falls back to the module directory. Open With uses the module directory as fallback, Favorites the original working directory, and selection canonicalization prefers the current file's directory and otherwise the working directory. Preserve these distinct bases.
- `Path_NormalizeEx` does not report every internal failure. Normalized `Path_StrgComparePath` can report inequality after a failed input copy, while snapshot pruning treats inequality as permission to delete; runtime consequences are unverified. The plan records this shared contract issue for later characterization. `RelaunchMultiInst` still ignores `CreateProcessW` results; partial-launch consequences are also unverified. The post-plan list includes measuring a possible shared `std::bad_alloc`/`std::length_error` reporting helper using generic messages and the caller's `__func__`; preserve diagnostic and boundary behavior if evaluating it.
- Existing path quirks and cross-cutting failures are deferred in the active plan: `Path_IsValidUNC` rejects a bare `\\server\share`; watcher attribute failures are treated as deletion; and `Path_GetDisplayName` logs failure without returning status, potentially leaving a stale title. The latter two runtime consequences need further characterization; do not silently change these behaviors during an unrelated batch.
- This session used isolated compiler-only Win32/x64 builds and unique focused-test directories; session-local build artifacts and local Copilot memories may not exist in a fresh session or on another machine. Consult the current build guidance and discover tools there. Do not equate compiler-only or stubbed tests with linked or real GUI/integration coverage.

## Completed state and limits

- Recent string migrations include WebTemplate targets and browser, new-instance, new-window and taskbar arguments, selection-path and token extraction, and INI lock diagnostics (`dfa525e1d` through `c14678482`). The user validated several steps, including successful settings reload closing the old editor only after the replacement starts. Per-step tests, approvals and GUI/linked-build limits are in the active plan.
- Cross-cutting review fixes in `8b7926ec8` address long single-selection WebTemplates, executable-path retrieval and taskbar launch confirmation. Focused WebTemplate, PathLib, Helpers and Dialogs checks passed on x86/x64 and isolated Release Win32/x64 `ClCompile` succeeded. The taskbar handoff can still produce two windows if confirmation times out after a launch has started. Real Explorer behavior and a linked build were not exercised for this change.
- Side quest `ccc9ce803` rebased `src\Config\SimpleIni.h` on supplied upstream 4.28 while retaining Notepad3/MiniPath handle I/O and settings behavior. Its header records local merge contracts and the upstream incremental-load rollback hazard. The user approved returning the setting default for overflowing integers. UTF-16 BOM decoding no longer mutates the input, embedded NULs are rejected after decoding, save errors are reported, and serialization happens before the in-place write; a write failure can still leave a partial INI. `TestSimpleIni.ps1` and `TestIniFileLock.ps1` passed on x86/x64; isolated Release Win32/x64 `ClCompile` passed for both Notepad3 and MiniPath. No linked build, live lock-contention check or GUI round trip was performed for this upgrade.
- The file-preview URL pilot used a temporary `std::wstring` buffer and retained the PathLib and DynStrg bridges; its source change was subsequently reverted. The extracted WebTemplate harness passed 69 checks on both x86 and x64 against the pilot, including URL-buffer allocation failure; its path, editor, save and launch behavior is stubbed. Fresh isolated unsigned Release Win32/x64 solution builds passed for pre-pilot and pilot versions under matching settings and equal-length output paths. Each pilot executable grew 512 bytes, with unchanged direct and delayed imports. This is not a full replacement measurement or real PathLib/GUI validation.
- Commit `8174ca02a` contains the worker lifecycle fixes, DynStrg destruction fix, Lexilla Python wrappers and focused regressions. `StrgDestroy` frees the handle as well as its buffer; `Path_Release` uses it. The unused `StrgFree` API was subsequently removed.
- The user chose to retain Lexilla's `CreateLexer`: an application-side duplicate catalogue prototype did not honor `AddStaticLexerModule` registrations, and its isolated size measurement was not an equivalent application comparison. No vendored factory change was adopted.
- The three Lexilla `.cmd` wrappers prefer the repository `.venv`, then `python.exe` on PATH, then `PYTHONHOME`; activation and deactivation are in the same command transaction. `LexillaGen.py` already generates the catalogue as part of a broader generation pass. It scans `lexers` and `lexers_x` and can rewrite multiple outputs; do not run it blindly in a shared checkout.
- Icon jobs in `src\Dlapi.cpp` and `src\Dialogs.cpp` own copied paths or PIDLs, use worker-local COM, and apply results on the UI thread with run IDs and reference-counted lifetimes. Cancellation does not join a slow lookup. The file watcher in `src\Notepad3.cpp` likewise retires runs asynchronously, checks generations before publishing, and uses the load-handle snapshot as its baseline. Directory registration/rearm failure falls back to worker polling; configured poll-only mode and worker-start/wait failure use UI polling.
- Focused watcher and Dlapi regressions passed on x86 and x64 after the final fixes, including blocked watcher retirement and failed notification retries. Isolated Release x64 `ClCompile` passed; it is not a linked build. Earlier focused Helpers, Dialogs/MRU and DynStrg/PathLib tests and Win32/x64 compile checks passed at their respective stages. Tests use controlled stubs and do not establish all editor integration, fault cases or ARM64 behavior.
- The user reported that the suggested manual workflows seemed to work on a Release x64 build. The exact executable provenance, test-by-test coverage and slow-share conditions were not independently recorded; do not represent this as a verified full integration matrix. ARM64, AVX2, remaining completion builds, and cross-architecture runtime behavior remain open.
- Main first-party C translation units and lexer definitions have been converted to C++; bundled C libraries remain outside that conversion. Notepad3-specific TinyExpr callers use the C++ adapter; the old C facade was removed.
- Notepad3 and MiniPath use `/EHs`; explicit SEH guards remain, and C++ destructors are not guaranteed during SEH. Isolated Debug and Release Win32/x64 linked builds passed before the latest UCHARDET change. ARM64 and AVX2 completion builds, GUI behavior, and callback/allocation-failure boundaries remain unverified.
- The application uses a stack-allocated C++ UCHARDET detector; the vendored C API is retained for other consumers. After migration, real-model parity tests passed 198 cases on both x86 and x64, including a separate injected charset-copy failure; the existing encoding regression passed. Fresh isolated linked Release Win32/x64 builds passed with expected PE architectures, detector object, libraries, base resources and 26 application MUIs. Prober-allocation failures and full editor-load behavior remain unverified.
- Local migration tests live under `test\test_harness` and are indexed by `RunModuleTests.ps1`; they are not in native CI. The CI encoding regression stubs the low-level detector, while the UCHARDET parity runner uses real models and a stub encoding mapping.

## Worktree and safety

- Before this handoff edit, `git status --short` showed no entries at `1aaea5579`; Git warns that it cannot open a very long directory under `test\test_files`, which is expected test data. Preserve all tracked and untracked work and recheck status and HEAD in the fresh session. This handoff edit is unstaged; it remains visible in the same worktree but must be transferred for another worktree or machine. No fetch or remote-freshness check was performed.
- On an earlier workstation, a mistyped MSBuild isolation import caused a Win32 build to regenerate shared `Bin\Release_x86_v145` artifacts, including application and MiniPath binaries, the language base DLL and 26 application MUIs. They were not restored or cleaned. Future builds must verify the exact import file and per-project output and post-build destinations before execution; see `agent-trail\build-and-test\windows-build-and-test.md`.
- The `_tmp` resampler draft was untracked user work at review time, is not a drop-in replacement, and was not included in the migration commit. Its static review and unverified runtime behavior are recorded in the completed-work plan; do not assume the draft is still present.
- The optional repository `.venv` may not exist on the new machine; if used, activate and deactivate it in the same shell transaction. Request additional libraries if needed and obtain approval before installation.
- Do not assume approval for GUI tests, shared outputs, dependency installation or restoration, other build configurations, or changing vendored patches. Preserve the alternate `other_sln\Notepad3DLL` project's existing out-of-scope status.
- End each analysis or implementation task with the required trail harvest and ask before adding proposals. The user declined prior normalized-comparison, PathLib whitespace/unexpansion, INI-reader and Scintilla range-termination trail proposals; do not re-propose them unchanged. Related verified or unverified migration risks remain in the active plan or code.
