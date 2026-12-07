# C++ migration handoff

The remaining work and decision gates are in [cpp-migration.md](cpp-migration.md); finished batches are recorded in [cpp-migration-done.md](cpp-migration-done.md#string-migration-progress). Read `AGENTS.md` and the relevant agent-trail guidance before continuing. This handoff is a snapshot, not permission to bypass decision gates.

Snapshot: `cpp_dev_master`, 2026-12-07, HEAD `71ce23f62`, worktree clean. Stages 6 (retire `HPATHL`/`HSTRINGW`/DynStrg) and 7 (internal C++ linkage) are complete in code. Stage 8 is complete in code: the assessment batches, the fatal out-of-memory plan (handler removal and recovery copy; the recovery copy awaits the user's manual GUI test), the C idioms (`nullptr`, plain `struct`/`enum`, named casts, `auto`) in Notepad3 and MiniPath, which `Build\scripts\Test-CppIdioms.ps1` keeps from returning, and the Visual Assist clang-tidy findings. Stage 7's linked builds and stage 9 remain.

## Next session

Top rule: vendored third-party code is outside the migration; the [plan's scope](cpp-migration.md#goal-and-scope) lists it with its exceptions (`src\crypto\` is modernized, its C sources stay C; `EncodingDetection.cpp` and `np3tinyexpr.cpp/h` are first-party). Check every batch's file list against it.

1. Recheck `git status`, HEAD and the plan; preserve all tracked and untracked work.
2. The user drives the work with "next in plan". Each time:
   1. Propose the next batch with `AskUserQuestion`: three or four candidates, the recommended one first, the shaping decision stated in the question. The user prefers larger multi-batches (several related plan items in one batch) over micro-batches.
   2. Implement the whole approved scope.
   3. Verify (see "Verification recipe"): affected runners in parallel with the Debug symbol check and the Release `ClCompile`, then the full sweep plain and with `-Sanitize`; for a fatal out-of-memory batch also the Release code-size comparison.
   4. Add the batch entry at the end of "String migration progress" in `cpp-migration-done.md` (directly before "## Completed conversion and integration stages", no blank line), not in the plan. Rewrite any plan statement the batch makes wrong; remove finished open points.
   5. Check CRLF in every changed file and run `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1`.
   6. End with a trail harvest of recommended items only (durable traps, no nitpicks). Write to the trail only after the user agrees.
   7. Give a commit message: a past-tense subject like the log's, a few bullets, and the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. The user stages and commits; use only read-only Git.
3. Linked builds, manual GUI tests and hidden-window tests are the user's. Do not run them without approval. Dlapi runs only with `-Windowless`.
4. Text parameters follow the [NULL/empty rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions): C++ text parameters are non-null (assert in Debug, convert NULL to `L""` once at the boundary). Never construct a `std::wstring`/`std::wstring_view` from a possibly-NULL pointer, and never report NULL or empty as out of memory.
5. Ask before material behavior changes; when recommending one, say why keeping the old behavior makes no sense. Record broader findings as plan open points.
6. A batch that touches many runners can split harness work across parallel agents, one per runner group with disjoint files. Give each the working rules (read-only Git, CRLF, its own scratch subfolder, no edits under `src` or to shared runner files, both architectures green before reporting), keep production and shared files yourself, then review each report and rerun the sweep.
7. Another session may edit `plans/cpp-migration.md` and the trail with the user's approval. Re-read a file before editing it; do not restructure the plan's post-plan section.
8. Rendering default: `Defaults.RenderingTechnology` stays a D2D mode (`SC_TECHNOLOGY_DIRECTWRITE` or `DIRECTWRITERETAIN`; ARM64 uses `DIRECTWRITERETAIN`). Never make GDI (0) or `DIRECTWRITEDC` (3) the default without approval; suggesting them as an INI override for a test is fine.

## Next candidates

Stage 8 has no open code item. Candidates last offered, to propose with `AskUserQuestion`:

- **Close stage 8 and prepare stage 9** (recommended): a checklist for the user's linked Release builds (Win32, x64, x64_AVX2, ARM64) and Debug Win32/x64 builds, including stage 7's open linked builds, plus a read-only ARM64 audit of architecture guards and project settings.
- **`inline`/`constexpr` review** of first-party macros and constants.
- **Custom `StringCch*` helper review:** which wrappers `std::wstring` callers no longer need.
- **Text-parameter review:** `LPCWSTR` parameters that could take `std::wstring_view` (mind the NUL-termination rule in item 4 below).

The remaining Visual Assist findings in `workspace\_inbox` are accepted nits: `modernize-use-auto` on short type names (`int`, `UINT`, `BYTE*`, `LONG`) and `ListView_*` macros below clang-tidy's `MinTypeNameLength`, `readability-redundant-string-cstr` where `.c_str()` cuts at the first NUL on purpose, and `misc-include-cleaner` on headers that later headers or SDK umbrella headers need.

## Stage 8 record

TimSort, uthash and the C-style COM calls are done, and the runners have an ASan switch. Finished stage 8 items:

- **Stage 8 assessment batches** ([assessment](cpp-migration-stage8-assessment.md)), done; done since: the `std::filesystem` review's S6, S1 and S2, root parsing, display-name surrogates, title retry and failure fallback, checked normalization, leading, component-bounded unexpansion, the unprefixed module-path cache, and the PathLib wrap-up (error-handling audit with the relative INI and MUI fixes; the shortcut race and combining characters closed as accepted). S3 and S4 are done and S5 is rejected; no PathLib open point remains. The `NormalizedPath` type is not worth building on `std::filesystem::path`.
- **Fatal out-of-memory plan** (approved; the plan's open point "Fatal out-of-memory instead of local `std::wstring` exception handling" is the spec). Done in all domains, with the `ERROR_OUTOFMEMORY` follow-up (`Path_AppendText` returns nothing). The only remaining catch is `FatalExceptionMessage`'s classification.
- **Recovery copy:** done in code (the plan's "Recovery copy" item); the user's manual GUI test of the terminate path is open, and no command in Notepad3 provokes a fatal error.
- **C idioms:** `NULL` to `nullptr`, plain `struct`/`enum` declarations, named casts and `auto` for spelled-out types are done for Notepad3 and MiniPath, including the first-party files in vendored folders and `crypto.cpp`; only `#define` bodies and commented-out code keep C-style casts. `src\.clang-tidy` and `minipath\.clang-tidy` enforce them; run `Test-CppIdioms.ps1` in every batch that changes C++ code. Comments and strings keep `NULL`; `SciCall.h`'s `DeclareSciCallV0(Null, NULL)` must stay, because the macro token-pastes it into `SCI_NULL`.

`/EHs` stays; the plan's triage records that decision.

## Verification recipe

Scripts are in the ignored `workspace\cpp-migration\` (recreate them from these descriptions if missing):

- `np3symcheck.ps1 [-Project <vcxproj>] [-Name <dir>]`: Debug Win32/x64 `ClCompile` into `workspace\cpp-migration\build\<dir>` (default `np3sym`; pass `-Name mpsym` for MiniPath, whose `Dialogs.obj`, `Dlapi.obj` and `Helpers.obj` would otherwise overwrite Notepad3's and fake unresolved symbols; incremental `ClCompile` keeps such objects, so delete `build\np3sym` after a MiniPath run without `-Name`), then `symcheck.ps1` compares `dumpbin /symbols` of all objects and prints `DUPLICATE` non-COMDAT definitions and unresolved C++ names not from the runtime. Empty output after the two `exit=0` lines is a pass.
- `mpcompile.ps1 [-Project <vcxproj>] [-Platforms Win32,x64]`: isolated Release `ClCompile`. The script always exits 0: grep its output for `exit=|error C|warning C`.
- `casts\` (named-cast batches): `casts_tidy.py <outdir> <x64|x86|x64d|x86d> <header-regex> <files>` exports Visual Studio's clang-tidy `google-readability-casting` fixes per TU (run all four configurations; `hre.txt` holds the regex of first-party `src` headers); `casts_apply.py [--write] <outdir>` merges them, turns casts without a fix (pointer/integer) into `reinterpret_cast` and reports configuration conflicts; `casts_parens.py <files>` wraps macro operands that clang-tidy leaves bare (`static_cast<int>COUNTOF(x)`); `disasm.ps1 <files without .cpp>` compares Release `/GL-` `dumpbin /disasm` of HEAD and the working tree on x86/x64. A cast batch is accepted only with identical disassembly. `casts_text.py init|step|scan|list` finds the casts clang-tidy skips (next to macros) textually and writes them as `static_cast`; `casts_loop.ps1` compiles both projects and moves each cast an MSVC `'<kind>_cast': cannot convert` error names to the next kind (`reinterpret`, `const`, then unchanged). Set `CASTS_MINIPATH=1` for `casts_tidy.py` on MiniPath; `disasmmp.ps1` is the MiniPath `disasm.ps1`.
- Other clang-tidy batches: `casts_tidy.py` exports any check set given in `CASTS_CHECKS` (its log shows five findings per file; read the YAML); `vafix_apply.py [--write] [--only checks] <yamldir>` merges and applies them with a YAML parser (`casts_apply.py` reads quoted replacement text only). `disasm_fn.ps1 <files>` compares Release `/GL-` disassembly per function, ignoring offsets, for batches that change some functions on purpose.

Steps:

1. **Select runners:** grep both `test\test_harness` and `test\test_regression` for every changed signature, newly called PathLib function and old source text used in `$source.Contains(...)` markers or extraction anchors.
2. **Run in parallel** (one message, separate background calls): `pwsh -NoProfile -File test\RunTests.ps1 -Tests <names> -Architecture x86,x64`, `np3symcheck.ps1` and `mpcompile.ps1`.
3. **Full sweep** after those pass: `pwsh -NoProfile -File test\RunTests.ps1 -Suite all -Architecture x86,x64` in the background, then again with `-Sanitize`. Baseline at HEAD: 44 passed, 2 skipped (the two window runners). A single runner script can also be run directly, e.g. `pwsh -NoProfile -File test\test_harness\TestDialogs.ps1 [-Architecture x86]`.
4. **Code size** (fatal out-of-memory batches): compile the changed `.cpp` files from HEAD (`git show HEAD:<file>` into a copy of `src`, with HEAD's version of any changed header beside them) and from the working tree with the Release flags plus `/GL-` (Release uses LTCG, so plain objects hold IL), sum the `.text*` lines of `dumpbin /summary` per object, and compute the deltas in Python. Put the copies under the ignored `workspace\cpp-migration\build\size\` and delete them afterwards: the copied `AGENTS.md` files make the docs check fail.
5. The symbol check always lists the STL's `__ExceptionPtr*` functions from `Helpers.obj`; they are expected.

Harness patterns and traps:

- Harnesses that compile a whole production file need a stub or redirect for each newly called PathLib function, or they fail to link: `TestHelpersFaults.h` (forced include, redirects `Path_QueryAttributesPath` in `Helpers.cpp`), the link-level stubs in `TestMuiLanguageIni.cpp`, and `test\test_regression\TestCreateDirectory.cpp`, which is easy to miss because it sits in `test_regression`.
- Extraction runners build `.inc` files from production source and fail on a missing signature; update a harness together with the interface it tests. Macro redirection before the include is the usual seam.
- `SET_FCT_GUARD`/`RESET_FCT_GUARD` (`src\TypeDefs.h`) open and close braces: no early `return` between them; put the failure first in an `else if` chain.
- Fault injection: harnesses override `operator new` (`failNew`, `failNewAt`, `failLength`, `TestFailNew`/`TestFailLength`) or throw from fakes. Once a domain's handlers are gone, every injection that reaches that code, or reaches PathLib through it, kills the harness with exit `-1073740791` (`0xC0000409`) and no failed-check output. No first-party domain catches them any more, so a new harness must not inject them; remove such cases (and overrides and stubs that become unused: `/WX` turns C4505 into an error); keep cases for Win32-reported failures and allocation-free checks (an armed `failNew` that stays armed). A removed loop's last iteration was often the success path, so replace it with one plain call and re-add any counter reset it performed. cdb is at `C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\cdb.exe` (needs `/Zi`).
- Not dead after a handler removal: `== ERROR_OUTOFMEMORY` after `Path_QueryAttributesPath`, `Path_GetKnownFolderText` or a COM call. These pass Windows' own errors through, and Win32-reported out-of-memory is still reported.
- Error mapping: under the fatal policy, `std::bad_alloc` and `std::length_error` are not caught; they reach `FatalTerminateHandler`. Win32-reported out-of-memory (`E_OUTOFMEMORY`, `ERROR_NOT_ENOUGH_MEMORY`) still maps to `ERROR_OUTOFMEMORY`. No exception may escape a Win32 callback, C ABI boundary or worker entry point (they are `noexcept`). Stack overflow is SEH and never reaches these paths.
- Files are CRLF: edit with the Edit tool or a bytes script, never `sed -i`. Check by comparing `tr -cd '\n' < f | wc -c` with `tr -cd '\r' < f | wc -c`. Write scripts to the scratchpad (no heredocs, no `python -`) and pass `< /dev/null` to Python.

## PathLib state

- Failure tiers are in the plan's "Next" paragraph. `Path_QueryAttributesPath` returns `ERROR_SUCCESS` for an existing or missing path (missing sets `INVALID_FILE_ATTRIBUTES`) and any other error for a failed query; a failed query must not be read as "missing". The plan lists the 14 calls that stay unchecked on purpose.
- `Path_StrgComparePathText(first, second, base, true, resolveUNC)` is the normalized comparison; `Path_CopyFilePath(source, destination, failIfExists)` prefixes both paths.
- `Path_GetCurrentDirectoryText` caches the first captured process directory until `Path_ReleaseCaches()`. Open With falls back to the module directory, Favorites to the original working directory, selection canonicalization to the current file's directory; preserve these distinct bases.
- Display rule (user decision): with `ResolveToUNCPaths=false` (default) the title bar and every displayed path show the path as the user gave it, a mapped drive stays a drive letter; with `true`, paths are resolved to the namespace UNC path. Identity checks (`Path_IsSameFileText`) are internal and may resolve; `agent-trail\domain\pathlib.md` records why `weakly_canonical` is not used.
- Deferred quirks (do not change during an unrelated batch): `Path_IsValidUNCPath` rejects a bare `\\server\share`; `RelaunchMultiInst` ignores `CreateProcessW` results.

## Commit-history notes

- `7b84c9b90` has a misleading Run Browse subject: it migrates `RelaunchElevated`; `f7b9784ac` is the Run Browse batch. The user accepted deferring the reserved-snapshot ownership race; do not claim exclusive ownership.
- `3285df77d` and `c205dd63a` share a subject but are different batches; `8d5ea1b62` and `f137edd6e` share one and both are needed.
- `228d3b291` keeps the unused `BackgroundWorker` behind `BACKGROUND_WORKER`; its cancellation waits indefinitely, so do not substitute it for the watcher or icon workers.
- For regex work the user chose the existing Scintilla/PCRE2 interface, not `std::regex`.
- Open gates: stage-7 linked builds (Notepad3, MiniPath, resampler `8000b27f0`), linked and UI integration of find/replace, Dlapi's hidden-window mode (declined on the shared desktop).

## Unrecorded findings

Not yet in the plan; offer them as open points or small fixes:

- The `TestResolveSelectionToPath` shim hands production a fresh string, so no test shows whether `ResolveSelectionToPath` clears its output on entry.
- `test\test_harness\TestHelpers.ps1 -BackgroundWorker` (not run by `RunTests.ps1`) fails to build with the installed MSVC: `#define __fastfail TestFastFail` in `TestHelpersFaults.h` collides with the STL (`__msvc_doom_core.hpp(42): error C2732`), so `TestBackgroundWorker.cpp` is not compiled anywhere.
- `TestDropPaths.cpp`'s known-folder fake always succeeds, so `_IsEphemeralPath` passing an `ERROR_OUTOFMEMORY`/`ERROR_INSUFFICIENT_BUFFER` known-folder error through is untested.
## Worktree and safety

- The worktree at this handoff is clean apart from ignored scratch files. Git warns that it cannot open a very long directory under `test\test_files`; that is expected test data. No fetch or remote-freshness check was performed.
- An earlier mistyped MSBuild isolation import regenerated shared `Bin\Release_x86_v145` artifacts. Verify the exact import file and per-project output and post-build destinations before any build; see `agent-trail\build-and-test\windows-build-and-test.md`.
- The optional `.venv` may not exist; if used, activate and deactivate it in the same shell call. Dependency installs are the user's.
- Do not assume approval for GUI tests, shared outputs, other build configurations, vendored patches or the out-of-scope `other_sln\Notepad3DLL` project.
- The user declined trail proposals on normalized comparison, PathLib whitespace/unexpansion, the INI reader and Scintilla range termination; do not re-propose them unchanged.
