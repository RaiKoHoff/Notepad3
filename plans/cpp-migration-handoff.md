# C++ migration handoff

The remaining work and decision gates are in [cpp-migration.md](cpp-migration.md); finished batches are recorded in [cpp-migration-done.md](cpp-migration-done.md#string-migration-progress). Read `AGENTS.md` and the relevant agent-trail guidance before continuing. This handoff is a snapshot, not permission to bypass decision gates.

Snapshot: `cpp_dev_master`, 2026-12-05, HEAD `cf7f2a43e`. The worktree holds an uncommitted agent-trail review (see "Worktree and safety"). Stages 6 (retire `HPATHL`/`HSTRINGW`/DynStrg) and 7 (internal C++ linkage) are complete in code. The checked attribute query track is closed. Next is stage 8; stage 7's linked builds and stage 9 remain.

## Next session

1. Recheck `git status`, HEAD and the plan; preserve all tracked and untracked work. If the agent-trail review is still uncommitted, ask the user to commit it first (suggested subject: "Pruned dated evidence and stale claims from the agent trail.").
2. The user drives the work with "next in plan". Each time:
   1. Propose the next batch with `AskUserQuestion`: three or four candidates, the recommended one first, the shaping decision stated in the question. The user prefers larger multi-batches (several related plan items in one batch) over micro-batches.
   2. Implement the whole approved scope.
   3. Verify (see "Verification recipe"): affected runners in parallel with the Debug symbol check and the Release `ClCompile`, then the full sweep.
   4. Add the batch entry at the end of "String migration progress" in `cpp-migration-done.md`, not in the plan. Rewrite any plan statement the batch makes wrong; remove finished open points.
   5. Check CRLF in every changed file and run `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1`.
   6. End with a trail harvest of recommended items only (durable traps, no nitpicks). Write to the trail only after the user agrees.
   7. Give a commit message: a past-tense subject like the log's, a few bullets, and the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. The user stages and commits; use only read-only Git.
3. Linked builds, manual GUI tests and hidden-window tests are the user's. Do not run them without approval. Dlapi runs only with `-Windowless`.
4. Text parameters follow the [NULL/empty rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions): C++ text parameters are non-null (assert in Debug, convert NULL to `L""` once at the boundary). Never construct a `std::wstring`/`std::wstring_view` from a possibly-NULL pointer, and never report NULL or empty as out of memory.
5. Ask before material behavior changes; when recommending one, say why keeping the old behavior makes no sense. Record broader findings as plan open points.
6. A batch that touches many runners can split harness work across parallel agents, one per runner group with disjoint files. Give each the working rules (read-only Git, CRLF, its own scratch subfolder, no edits under `src` or to shared runner files, both architectures green before reporting), keep production and shared files yourself, then review each report and rerun the sweep.
7. Another session may edit `plans/cpp-migration.md` and the trail with the user's approval. Re-read a file before editing it; do not restructure the plan's post-plan section.
8. Rendering default: `Defaults.RenderingTechnology` stays a D2D mode (`SC_TECHNOLOGY_DIRECTWRITE` or `DIRECTWRITERETAIN`; ARM64 uses `DIRECTWRITERETAIN`). Never make GDI (0) or `DIRECTWRITEDC` (3) the default without approval; suggesting them as an INI override for a test is fine.

## Stage 8 candidates

Plan item 8 has four parts plus one separately approved behavior change. Last proposed split:

- **TimSort removal and `StrReplaceAll` deletion** (recommended first): `std::stable_sort` for `EditSortLines` and the encoding list, `std::sort` for `ReadVectorFromString`; descending order by swapped comparator arguments; characterize `StrCmpLogicalW` transitivity; delete `src\timsort` with its project/filter entries and the `extern "C"` include wrapper in `src\Helpers.h`; delete `StrReplaceAll` and its `TestHelpers.cpp` cases (user-approved). Switching the shuffle to `std::shuffle` + `std::mt19937` needs its own approval.
- **uthash family:** the `utarray`, `utlist` and `utstack` consumers listed in the plan; the INI opener-stack allocation failure is a known hazard.
- **C-style COM:** remove `CINTERFACE` in Notepad3 and MiniPath, convert `lpVtbl` calls, add `STRICT_TYPED_ITEMIDS`. MiniPath needs `mpcompile.ps1 -Project minipath\minipath.vcxproj`.
- **RAII and the PathLib/`std::filesystem` review:** assessment first, no blanket replacement.

`/EHs` stays; the plan's triage records that decision.

## Verification recipe

Scripts are in the ignored `workspace\cpp-migration\` (recreate them from these descriptions if missing):

- `np3symcheck.ps1 [-Project <vcxproj>] [-Name <dir>]`: Debug Win32/x64 `ClCompile` into `workspace\cpp-migration\build\<dir>` (default `np3sym`; pass `-Name mpsym` for MiniPath, whose `Dialogs.obj`, `Dlapi.obj` and `Helpers.obj` would otherwise overwrite Notepad3's and fake unresolved symbols), then `symcheck.ps1` compares `dumpbin /symbols` of all objects and prints `DUPLICATE` non-COMDAT definitions and unresolved C++ names not from the runtime. Empty output after the two `exit=0` lines is a pass.
- `mpcompile.ps1 [-Project <vcxproj>] [-Platforms Win32,x64]`: isolated Release `ClCompile`. The script always exits 0: grep its output for `exit=|error C|warning C`.

Steps:

1. **Select runners:** grep both `test\test_harness` and `test\test_regression` for every changed signature, newly called PathLib function and old source text used in `$source.Contains(...)` markers or extraction anchors.
2. **Run in parallel** (one message, separate background calls): `pwsh -NoProfile -File test\RunTests.ps1 -Tests <names> -Architecture x86,x64`, `np3symcheck.ps1` and `mpcompile.ps1`.
3. **Full sweep** after those pass: `pwsh -NoProfile -File test\RunTests.ps1 -Suite all -Architecture x86,x64` in the background. Baseline at HEAD: 44 passed, 2 skipped (the two window runners).

Harness patterns and traps:

- Harnesses that compile a whole production file need a stub or redirect for each newly called PathLib function, or they fail to link: `TestHelpersFaults.h` (forced include, redirects `Path_QueryAttributesPath` in `Helpers.cpp`), the link-level stubs in `TestMuiLanguageIni.cpp`, and `test\test_regression\TestCreateDirectory.cpp`, which is easy to miss because it sits in `test_regression`.
- Extraction runners build `.inc` files from production source and fail on a missing signature; update a harness together with the interface it tests. Macro redirection before the include is the usual seam.
- `SET_FCT_GUARD`/`RESET_FCT_GUARD` (`src\TypeDefs.h`) open and close braces: no early `return` between them; put the failure first in an `else if` chain.
- Fault injection: `failNewAt` loops end when the injection is no longer consumed (`reachedEnd`); arm only around the code under test, since a throw from a wrapper or fake ends the process with `0xC0000409`. Where normalization is best-effort, assert "fails with out-of-memory or gives the correct result".
- Error mapping: `std::bad_alloc` becomes `ERROR_OUTOFMEMORY`, `std::length_error` becomes `ERROR_INSUFFICIENT_BUFFER`, caught at the function that returns the Win32 error. No exception may escape a Win32 callback, C ABI boundary or worker entry point.
- Files are CRLF: edit with the Edit tool or a bytes script, never `sed -i`. Check by comparing `tr -cd '\n' < f | wc -c` with `tr -cd '\r' < f | wc -c`. Write scripts to the scratchpad (no heredocs, no `python -`) and pass `< /dev/null` to Python.

## PathLib state

- Failure tiers are in the plan's "Next" paragraph. `Path_QueryAttributesPath` returns `ERROR_SUCCESS` for an existing or missing path (missing sets `INVALID_FILE_ATTRIBUTES`) and any other error for a failed query; a failed query must not be read as "missing". The plan lists the 14 calls that stay unchecked on purpose.
- `Path_ComparePathText(first, second, base, int* order)` is the checked normalized comparison; `Path_CopyFilePath(source, destination, failIfExists)` prefixes both paths.
- `Path_GetCurrentDirectoryText` caches the first captured process directory until `Path_ReleaseCaches()`. Open With falls back to the module directory, Favorites to the original working directory, selection canonicalization to the current file's directory; preserve these distinct bases.
- Deferred quirks (do not change during an unrelated batch): `Path_IsValidUNCPath` rejects a bare `\\server\share`; `Path_GetDisplayNamePath` logs failure without returning status; `RelaunchMultiInst` ignores `CreateProcessW` results.

## Commit-history notes

- `7b84c9b90` has a misleading Run Browse subject: it migrates `RelaunchElevated`; `f7b9784ac` is the Run Browse batch. The user accepted deferring the reserved-snapshot ownership race; do not claim exclusive ownership.
- `3285df77d` and `c205dd63a` share a subject but are different batches; `8d5ea1b62` and `f137edd6e` share one and both are needed.
- `228d3b291` keeps the unused `BackgroundWorker` behind `BACKGROUND_WORKER`; its cancellation waits indefinitely, so do not substitute it for the watcher or icon workers.
- For regex work the user chose the existing Scintilla/PCRE2 interface, not `std::regex`.
- Open gates: stage-7 linked builds (Notepad3, MiniPath, resampler `8000b27f0`), linked and UI integration of find/replace, Dlapi's hidden-window mode (declined on the shared desktop).

## Unrecorded findings

Not yet in the plan; offer them as open points or small fixes:

- `_LoadToolSetting` maps `"%NP3_TOOL_TEST%\browser.exe" /option` to `D:\Tools\browser.exe" /option`, keeping a stray quote; `TestPathPersistence.cpp` pins it.
- Dead runner leftover: `_PrepareMultiSelectionWebTemplate(` in the `TestWebTemplates.ps1` extraction list; the function no longer exists in `src`.
- `minipath\plans\minipath-longpath-migration.md` still describes PathLib as built on DynStrg and `HPATHL`.
- The `TestResolveSelectionToPath` shim hands production a fresh string, so no test shows whether `ResolveSelectionToPath` clears its output on entry.
- `agent-trail\playbooks\trail-harvest.md` is the only trail page with LF line endings.

## Worktree and safety

- Uncommitted at this handoff: the agent-trail review (`architecture\codebase-and-conventions.md`, `scintilla-api-usage.md`, `source-layout.md`, `build-and-test\focused-native-tests.md`, `native-test-coverage.md`, `windows-build-and-test.md`, `domain\encoding-detection.md`, `file-io.md`, `lexer-development.md`, `localization.md`, `pathlib.md`) and this handoff. Git warns that it cannot open a very long directory under `test\test_files`; that is expected test data. No fetch or remote-freshness check was performed.
- An earlier mistyped MSBuild isolation import regenerated shared `Bin\Release_x86_v145` artifacts. Verify the exact import file and per-project output and post-build destinations before any build; see `agent-trail\build-and-test\windows-build-and-test.md`.
- The optional `.venv` may not exist; if used, activate and deactivate it in the same shell call. Dependency installs are the user's.
- Do not assume approval for GUI tests, shared outputs, other build configurations, vendored patches or the out-of-scope `other_sln\Notepad3DLL` project.
- The user declined trail proposals on normalized comparison, PathLib whitespace/unexpansion, the INI reader and Scintilla range termination; do not re-propose them unchanged.
