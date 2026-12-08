# Notepad3 C++ modernization: continuation plan

## Goal and scope

Follow-up to the [C++ migration plan](cpp-migration.md). Step 1 of the [order](#order) changes no product behavior and may run before the migration plan's stage 9 completion gates; everything else starts after they pass. The migration made first-party code compile and link as C++20 and replaced DynStrg with `std::wstring`; this plan holds the modern C++ and standard-library changes the user accepted in a triage of 16 candidates, and records the rejected ones so they are not proposed again.

The migration plan's rules carry over unchanged: vendored code is outside (same list and exceptions), behavior is preserved by default, every material change needs individual approval, each batch stays buildable with focused tests, and linked builds, GUI tests and commits are the user's. Static CRT and portable deployment stay; no new dependency without approval. The language standard stays C++20.

Evidence was collected at `0dd8f4c4a` over the 113 first-party files of Notepad3 and MiniPath, mostly as regular-expression counts with comments stripped. The counts of items 6, 7 and 8 and the cited sites of items 4, 6 and 15 were confirmed again at `2f57cc3c3`, which converted 130 `#define` constants to `constexpr`, removed `__forceinline` and applied const-correctness. Counts are approximate and only the cited sites were read; recount and re-locate by symbol before a batch, since line numbers move.

## Status

| Item | Decision | State |
|---|---|---|
| 1 Win32 buffer helpers | Accepted: helpers for the commonest families, no sweep | Open |
| 2 Worker state | Accepted: `std::atomic` only | Open, low priority |
| 3 Enumerations | Accepted: constants and closed sets; flag enumerations stay | Open |
| 4 Byte-wise operation guard | Accepted | Open |
| 5 `constinit` | Trial compile only | Open |
| 6 Macros to functions | Accepted in full, four groups | Open |
| 7 `std::min`/`max`/`clamp` | Accepted in full | Open |
| 8 `[[nodiscard]]` | Accepted; `UNREFERENCED_PARAMETER` stays | Open |
| 9 Result structs | Accepted for two functions | Open |
| 10 Conversion range check | Accepted; `std::span` for new functions only | Open |
| 14 Designated initializers | Convention for new and touched code | Open (convention text) |
| 15 MiniPath | Separate plan after a read-only inventory | Open |
| 17 Comparison rule | Added after the triage: finish the ordinal switch, one rule per intent; linguistic order follows the selected Notepad3 language | Open |
| 18 Smart pointers | Added after the triage: a `unique_ptr` alias for `AllocMem` buffers in new and touched code, `ListIconTask::entries` with item 2; no sweep, no `shared_ptr` | Open |
| 12 Settings drift | Table rejected; drift check instead | Done |
| 16 clang-tidy report | Run once | Done; [follow-ups](#follow-ups-from-the-clang-tidy-report) open |
| C++23, 11, 13 | Deferred or rejected | See [Decided against](#decided-against) |

Done and committed ahead of stage 9, at the user's request: `Build\scripts\Test-SettingsDrift.ps1` and the deletion of the unused `SAVE_VALUE2_IF_NOT_EQ_DEFAULT2` macro in `src\Config\Config.cpp`.

**Minimum set.** If the rest is dropped, these are worth doing for a defect or a guard, not for style: item 4, item 10, the [report follow-ups](#follow-ups-from-the-clang-tidy-report), and item 8 for `PathLib.h`. Items 3, 6 and 7 and the rest of item 8 touch several hundred sites for readability and type safety without a known defect; item 2, item 9 and item 18 are small and optional.

## Order

Following the triage, and placed against the migration plan's post-plan open points where both touch the same code:

1. **Safety nets, no dependency:** item 4, item 5, item 10, and the [report follow-ups](#follow-ups-from-the-clang-tidy-report).
2. **Independent foundations:** item 17, item 7, item 3, item 6 groups 1 and 2, item 1, item 18's alias and convention. Item 1 goes before the migration plan's "Inspect remaining legacy string code", which adds Win32 buffer sites that should use the helpers.
3. **After the migration plan's "Review custom StringCch helpers" and "Review wide-string API consistency":** item 6 groups 3 and 4, which rewrite the same parts of `src\Helpers.h`.
4. **After the migration plan's "Standard text parameters after DynStrg":** item 8 for every header except `PathLib.h`, and item 9. That track changes the signatures these two items annotate or replace; `PathLib.h` is stable and goes first.
5. **After the migration plan's "Watcher attribute-query failures":** item 2 with item 18's `ListIconTask::entries` member, so the worker code is changed once.
6. **Item 15**, then the [final step](#final-step-overall-code-review-simplification-and-cross-cutting-audit).

Steps 3 to 5 wait for migration-plan tracks whose scope and order are undecided. If such a track is not scheduled when steps 1 and 2 are done, ask the user whether to run the waiting item first and accept the later rework, or to drop it; do not leave it waiting.

Most changes of items 3, 6, 7 and 8 land in `src\Dialogs.cpp`, `src\Notepad3.cpp` and `src\Styles.cpp`, which the focused runners cover only where a harness extracts a function. For those files the disassembly comparison and the user's GUI check are the safety net, so keep each batch small enough to compare.

Per batch: focused runners for the touched boundaries (`test\RunTests.ps1`, plain and `-Sanitize` where the change touches buffers), `Build\scripts\Test-CppIdioms.ps1`, Debug Win32 and x64 `ClCompile` with the symbol check, and a Release `/GL-` per-function disassembly comparison where an item claims identical code generation. Linked builds and GUI checks follow the migration plan's stage 9 checklist.

## Accepted items

### 1. Helpers for the Win32 writable-buffer contract

- **Scope:** tested helpers for the two or three commonest Win32 families; new and touched code uses them. The 59 existing `resize(` sites are not swept.
- **Evidence:** the sites hand-write the stage 6 rule (resize, call, reconcile, retry) in differing variants: `Path_ExpandEnvStringsText` loops on the returned length, other PathLib sites cut with `wcslen(c_str())`.
- **Steps:** inventory which Win32 functions the 59 sites call and pick the families by count. Per family, write one function template that takes a lambda `(wchar_t* buffer, size_t capacity)`, in the shape of `_CallWithLongPath` (`src\PathLib.cpp`). The families differ in whether the returned length counts the terminator and in how truncation is signalled (`GetModuleFileNameW`, `ExpandEnvironmentStringsW`, `GetWindowTextW`), so each gets its own policy; no single generic loop.
- **Done when:** each helper has harness cases for an exact fit, one retry, a failure and an empty result, and the coding conventions name the helpers as the form for new code.

### 2. `std::atomic` for the worker state

- **Scope:** `std::atomic` for the flags and counters of `ListIconTask` (`src\Dlapi.cpp`) and the reference count of `FileWatchRun` (`src\Notepad3.cpp`). Manual reference counting, `_beginthreadex` and the event handles stay; no `std::shared_ptr`, `std::jthread` or `std::stop_token`.
- **Evidence:** four `volatile LONG` fields driven by 13 `Interlocked*` calls, some as `InterlockedCompareExchange(&x, 0, 0)` used as a read, with `TRUE`/`FALSE` stored in `LONG`.
- **Caution:** a `std::atomic` member ends aggregate initialization and copying: `s_fileWatch = { SRWLOCK_INIT }` and `new (std::nothrow) FileWatchRun{}` need a second look. This code works and is harness-tested; the gain is readability only.
- **Done when:** no `volatile` or `Interlocked*` remains on these fields, the watcher and list-icon harnesses pass plain and with `-Sanitize`, and the user's GUI check of file-change notification and the list-icon dialogs passes.

### 3. Scoped enumerations and constants

- **Scope:** `BUFFER_SIZES` and `CFG_VERSION` become `inline constexpr` constants. Closed-set enumerations become `enum class` with an explicit underlying type, one per commit. Flag enumerations (`HYPERLINK_OPS`, `FileLoadFlags`, `FileSaveFlags`, `SciEventMask`) and the C26812 suppression in `src\TypeDefs.h` stay.
- **Evidence:** 41 unscoped enumerations against 3 `enum class`; `performance-enum-size` reports 64 enumerations without a sized underlying type, 38 in `TypeDefs.h`.
- **Steps:** first list the 41 enumerations with their kind (closed set, flags, constants) and whether the value reaches the INI, Scintilla or Win32 as an integer; that list decides which closed sets are worth converting. An enumeration whose every use needs a cast stays unscoped.
- **Caution:** values stored in the INI are a file format; numeric values and ranges must not change.
- **Done when:** the list exists with a decision per enumeration, each converted one compiles on Debug and Release x86/x64 with unchanged enumerator values, and `Test-SettingsDrift.ps1` passes.

### 4. Guard against byte-wise operations on non-trivial types

- **Scope:** enforce `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` in the idiom gate; enforce `modernize-use-starts-ends-with` with them.
- **Evidence:** a positive control (a struct owning a `std::wstring`, zeroed and copied four ways) showed that clang-tidy reports `memset` and `memcpy` but not `ZeroMemory` and `CopyMemory`: both are Windows SDK macros, and findings inside system-header macros are suppressed unless `--system-headers` is given. First-party code has 47 `ZeroMemory` and 16 `CopyMemory` calls against 12 `memset` and 21 `memcpy`, so the check without the flag misses most of them.
- **Current result:** with `--system-headers`, the 166 runs report no undefined memory manipulation and one memory comparison (`StyleDefinition` in `src\EditRTF.cpp`). The flag also surfaces 9 `modernize-use-auto` findings inside SDK headers.
- **Steps:** give `StyleDefinition` a defaulted `operator==` and use it. Add a second clang-tidy pass to `Test-CppIdioms.ps1` that runs only the two memory checks with `--system-headers` (`--checks=-*,...` on the command line replaces the configured set, so the SDK noise of the other checks stays out). Add `modernize-use-starts-ends-with` to both `.clang-tidy` files.
- **Done when:** the gate passes on the sources, and fails on a fixture that calls `ZeroMemory` on a struct owning a `std::wstring`. `Test-CppIdioms.ps1` has no test script; the fixture goes into a `Build\scripts\tests\Test-CppIdioms.Tests.ps1` beside `Test-Docs.Tests.ps1`, which is new test tooling and needs the user's approval with the batch.

### 5. `constinit` trial

- **Scope:** one attempt to declare the global state objects (`Globals`, `Settings`, `Settings2`, `Flags`, `Paths`, `FocusedView`, `FileWatching`) `constinit`.
- **Unverified:** whether MSVC can constant-initialize a struct with `std::wstring` members in Debug builds (iterator debugging). No initialization-order defect is known, so the item only adds a compile-time proof.
- **Done when:** it compiles unchanged on Debug and Release x86/x64 and is kept, or it does not and the item is dropped. No member is changed to make it compile.

### 6. Function-like macros to functions

- **Scope:** all four groups. 222 function-like macros exist; 44 are the `DeclareSciCall*` family in `src\SciCall.h`, which stays, and 32 are MiniPath's, which wait for item 15. The rest is mostly `src\Helpers.h` (54) and `src\TypeDefs.h` (29).
  1. `SET_FCT_GUARD`/`RESET_FCT_GUARD` (`src\TypeDefs.h`, two users in `src\Notepad3.cpp`): an RAII reentrancy guard like `NotifyEventsGuard` (`src\Notepad3.h`). Neither guarded body contains a `return`, so the stuck flag is a latent hazard only.
  2. Color arithmetic (`ARGB`, `AxRGB`, `RGBA_TO_COLREF`, `GetAValue`) and bit masks (`BITMASK_GEN`, `TEST_BIT`) in `src\TypeDefs.h`: `constexpr` functions.
  3. `#if defined(UNICODE)` pairs that select an `A` or `W` function (`StrIsEmpty`, `StringCchLen`, `StrEnd`, `StringCchStartsWith`): overloads on `LPCSTR` and `LPCWSTR`.
  4. Win32 conveniences (`SendWMCommand`, `EnableCmd`, `CheckTool`, `SetBtn`) and setting predicates (`IsSettingDarkMode`, `GET_WRAP_MODE`): `inline` functions.
- **Keep as macros:** stringizing and token pasting (`_W`, `_STRG`), `COUNTOF`, `DeclareSciCall*`, `DbgLog`, the INI load and save macros, and anything a resource script reads.
- **Caution:** a macro accepts any argument type; a function fixes one. Each conversion is reviewed at its call sites for an argument that changes type. Fix the 17 `bugprone-macro-parentheses` findings in the macros that stay.
- **Done when:** per group, the listed macros are gone, the units compile on Debug and Release x86/x64, and for group 2 the Release disassembly of the callers is unchanged.

### 7. Standard `min`, `max` and `clamp`

- **Scope:** replace all calls and delete the typed helpers.
- **Evidence:** 26 helpers in `src\Helpers.h` with 208 calls: `clampi` 85 (48 in `src\Config\Config.cpp`, where the INI load macros also use it), `max_i` 16, `min_i` 15, `max_l` 13, `min_s` 12. Six helpers have no caller (`min_cr`, `max_cr`, `min_u`, `min_ll`, `min_dw`, `min_f`). `min_dw` and `max_dw` take `DWORD` and return `long`; the one `max_dw` caller is `SciCall_SetLayoutThreads(max_dw(2, GetNumberOfProcessors()))`.
- **Steps:** delete the six unused helpers and correct `max_dw` first, as their own change. Then replace per file. `std::min`, `std::max` and `std::clamp` need identical argument types and return a reference: a mixed-type call gets an explicit cast, and no result is bound to `auto&`. The 231 `bugprone-narrowing-conversions` findings (92 in `src\Edit.cpp`) mark where the casts need review.
- **Trap: `std::clamp` is not a drop-in.** The typed clamps are defined for any bounds (`(x < lower) ? lower : ((x > upper) ? upper : x)`); `std::clamp` has undefined behavior when the upper bound is below the lower one. At least 17 calls pass computed bounds, and some can invert in normal use: dialog placement when the window is larger than the work area (`clampi(x, xMin, xMax)` in `src\Dialogs.cpp`), the theme index for an empty list (`ThemeItems_CountOf() - 1` in `src\Styles.cpp`), the column clamp against the line end (`src\Edit.cpp`), and `clampi(iValue, iMin, iMax)` with caller-supplied bounds (`src\Helpers.cpp`). Rule: a call whose bounds are both compile-time constants moves to `std::clamp`; a call with a computed bound keeps one first-party function template with the defined behavior above, unless `lower <= upper` is proven at the call. Unverified: whether MSVC's Debug `std::clamp` asserts on inverted bounds; read `<algorithm>` before relying on it.
- **Done when:** the typed `min`/`max` helpers and the constant-bound clamps are gone, at most one clamp template remains for computed bounds, the coding convention names the standard functions and that template, the focused runners pass, and the Release disassembly of each touched function is unchanged or its difference explained.

### 8. `[[nodiscard]]`

- **Scope:** first-party functions whose result is their only failure report. `UNREFERENCED_PARAMETER` stays, except in functions touched anyway.
- **Evidence:** 7 declarations in `src\PathLib.h` have the attribute. A further 261 declarations in first-party headers return `bool`, `DWORD` or `HRESULT` without it (`Config.h` 41, `Encoding.h` 32, `Helpers.h` 31, `Styles.h` 31, `Dialogs.h` 27, `PathLib.h` 26, `Edit.h` 25); how many report a failure, and how many callers ignore one, is not counted.
- **Steps:** per header, add the attribute to the failure-reporting functions and compile: with `/WX` every ignoring caller is an error, which is the count. Each one is either a missed check to handle or a deliberate ignore written as `(void)`, as for the migration plan's fourteen deliberately unchecked calls. `PathLib.h` first.
- **Done when:** per header, every failure-reporting function is attributed, all configurations compile, and each `(void)` at a call is justified in the review.

### 9. Result structs for the two-result functions

- **Scope:** `ResolveSelectionToPath(token, output, bool* isDir)` and `Path_RelativePathToText(..., bool* relative)` only. The stage 7 three-tier contract and the other `std::wstring&` output parameters stay.
- **Caution:** `Path_RelativePathToText` is `[[nodiscard]] DWORD` today, so its struct carries the error code as well as the flag, and the path stays an in/out parameter. `test\test_harness\TestPathLib.cpp` pins the signature.
- **Done when:** neither function takes a `bool*`, their harness cases pass unchanged in meaning, and no caller reads a flag after a failed call.

### 10. Conversion range check

- **Scope:** `WideCharToMultiByteEx` and `MultiByteToWideCharEx` (`src\Helpers.h`) check that their `ptrdiff_t` lengths fit `int` before the cast. `std::span` is the form for new functions that take a buffer and its size; no existing signature changes.
- **Evidence:** the inline wrappers cast both the input length and the output capacity to `int` without a check; 46 calls use them, 38 in `src\Edit.cpp`. Traced, not reproduced: the code-page load path allocates `cbDataWide * 3 + 16` bytes and passes that size as the output capacity, so from about 716 million characters the cast wraps negative and `WideCharToMultiByte` rejects a conversion whose result would fit.
- **Behavior (proposed, needs the user's approval with the batch):** an input length above `INT_MAX` returns 0 with `ERROR_INVALID_PARAMETER` and asserts in Debug; an output capacity above `INT_MAX` is clamped to `INT_MAX`, because the API cannot write more and a larger buffer is not an error.
- **Callers read:** 0 is an existing result of both wrappers (a failed conversion), so the check adds no new state. The load paths test for it and fail the load; the save, selection and line-buffer paths do not test and continue with their zero-filled buffers, as they do today for any failed conversion.
- **Out of scope:** the disabled chunking implementations under `WC2MB_EX`/`MB2WC_EX` in `src\Helpers.cpp`.
- **Done when:** both wrappers have the check, and a harness case covers an oversized input length and an oversized output capacity.

### 14. Designated initializers

- **Scope:** a coding-convention line: new and touched code initializes a Win32 structure as `T x = { .cbSize = sizeof(T), .hwnd = hwnd };` where the members are known at the definition. Members must appear in declaration order. No sweep of the 123 `= { 0 }` sites, no clang-tidy enforcement.
- **Done when:** the convention is in `agent-trail\architecture\codebase-and-conventions.md`.

### 15. MiniPath

- **Scope:** a separate plan, written after a read-only inventory in the style of the migration plan's stage 1.
- **Evidence:** MiniPath compiles as C++20 but has no `std::wstring`; it holds all 66 `MAX_PATH`-bound shlwapi `Path*` calls and most of the 356 `BOOL` uses, and it does not use PathLib. Its `lstrcpy`, `lstrcat` and `wsprintf` calls are bounded `StringCch` calls since `dc74871b6`; 15 `lstrcmp` and 17 `lstrcmpi` calls remain (item 17's rule applies to them).
- **Unverified:** whether PathLib can be shared. `src\PathLib.cpp` includes `Dialogs.h` and `TypeDefs.h`; the inventory has to list what it uses from them.
- **Caution:** MiniPath has no harness, so each batch depends on the user's GUI testing. Long-path support is a behavior change and needs approval.
- **Done when:** the inventory and the plan exist and the user has approved the plan's scope.

### 17. One comparison rule per intent

- **Scope:** finish the switch from linguistic to ordinal identifier comparisons (`395b922ae`) by replacing the leftovers below, and record the rule in the coding conventions. Added after the triage of items 1 to 16, at the user's request.
- **Rule:**

  | Intent | Use | Not |
  |---|---|---|
  | Identity, case-sensitive (keys, change detection) | `==`, `starts_with`, `ends_with` on `std::wstring` or `std::wstring_view`; `wcscmp` for two C strings | `StrCmpW`, `lstrcmp`: linguistic, they ignore soft hyphens and equate composed with decomposed text |
  | Identifier, case-insensitive (extensions, names, switches) | `StrEqualsOrdinalI`, `StrStartsWithOrdinalI` (`src\Helpers.h`) | `StrCmpI*`, `lstrcmpi`, `_wcsicmp`, `towupper` |
  | Order shown to the user (sorted lines and lists) | `CompareStringEx` with the locale of the selected Notepad3 language | `wcscoll`, `StrCmpIW`, `lstrcmpi` |

  The standard library covers only the first row: it has no usable case-insensitive Unicode comparison (`std::towlower` works per code unit in the C runtime locale), and `std::collate` is `wcscoll` behind the locale machinery. A `std::wstring_view` must not be built from a NULL pointer.
- **Leftovers:**
  - Six `StrCmpNI` and two `StrCmpI` calls, the generic macro names the sweep missed: the `appid=`, `sysmru=` and `POS` command-line switches (`src\Notepad3.cpp`) and the lexer-name match (`src\Styles.cpp`).
  - C runtime locale dependence, since `SetMuiLocaleAll` (`src\MuiLanguage.cpp`) calls `_wsetlocale(LC_ALL, ...)` with the UI language: three `_wcsicmp` (the `.lnk` test in `src\PathLib.cpp`, locale names in `src\MuiLanguage.h`, `wcsicmp_s`), two `towupper` on drive letters (`src\PathLib.cpp`), and 17 `_stricmp`/`_strnicmp`, mostly modeline keywords in `src\uchardet\EncodingDetection.cpp`. Unverified: whether any UI language changes a result; the narrow keyword sites need an ASCII-only comparison, not a locale one.
  - Six narrow shlwapi calls (`StrCmpA`, `StrCmpIA`, `StrCmpNA`, `StrCmpNIA`) compare linguistically in the ANSI code page on UTF-8 document bytes.
  - Autocomplete list, done in code, GUI check open: Scintilla sorts it (`SC_ORDER_PERFORMSORT`) and `_InsertAutoCWord` in `src\Edit.cpp` only drops exact duplicates, so the order and `AutoComplete::Select` share one comparison. Entries are ordered by ASCII upper-case bytes after the typed root. Known limitation, concluded from the code: a root that differs from a document word only in non-ASCII case (`Ä` against `ähnlich`) gets no popup, since the document search folds Unicode case and Scintilla's list search folds ASCII only; closing it needs a vendored patch.
  - Nine direct `CompareStringOrdinal` calls beside the helpers.
- **Steps:** add `std::wstring_view` overloads of the two ordinal helpers, since `CompareStringOrdinal` takes lengths; then replace by group.
- **Linguistic locale (user decision):** every locale-dependent comparison uses the locale of the language selected in Notepad3, `Globals.CurrentLngLocaleName`, passed explicitly to `CompareStringEx` through one first-party function. Sites:
  - Sort Lines (`src\Edit.cpp`): `wcscoll`/`_wcsicoll` already follow the selected language, but only through the C runtime locale that `SetMuiLocaleAll` sets, and they fall back to the system locale when `_wsetlocale` rejects the name. The explicit call removes the fallback and the hidden coupling. Unverified: that `CompareStringEx` with `SORT_STRINGSORT` (plus `NORM_IGNORECASE`) orders exactly as the C runtime functions do; compare both over a sample before replacing.
  - Sort Lines, logical-numbers option: `StrCmpLogicalW` takes no locale. `CompareStringEx` with `SORT_DIGITSASNUMBERS` is the nearest explicit form but not proven identical; characterize the difference and get the user's approval, or leave this one site on `StrCmpLogicalW`.
  - Lexer list (`_CompareLexersByDisplayName` in `src\Styles.cpp`): `StrCmpIW` uses the Windows user locale today, so this site changes for users whose Notepad3 language differs from it.
  - Encoding list (`CmpEncoding` in `src\Encoding.cpp`): the localized display names are sorted ordinally with `wcscmp`; under this rule they sort linguistically.
  - Out of scope: the directory lists sort through the Shell's `IShellFolder::CompareIDs`, and `_wsetlocale(LC_ALL, ...)` stays, because it also governs number formatting and expression parsing.
- **Trade-off, recorded:** Sort Lines orders document text, whose language need not be the UI language; the Windows convention would be the user locale. The selected language is kept because it is what Sort Lines does today and gives one rule for the whole application.
- **Behavior:** results change only for text that differs by an ignorable code point, by composed versus decomposed form, or by locale-specific case folding. That is a behavior change and needs the user's approval with the batch.
- **Done when:** no leftover call remains, the sort sites call the one linguistic function with the selected language's locale (or the logical-numbers site is recorded as an exception), the helpers' view overloads have cases in `TestHelpers.cpp`, the autocomplete list order has passed its GUI check, and the rule is in `agent-trail\architecture\codebase-and-conventions.md`. MiniPath's `lstrcmp`/`lstrcmpi` calls follow with item 15.

### 18. `std::unique_ptr` for function-local heap buffers

Added after the triage, at the user's request; the decision follows an inventory of four candidates.

- **Scope:** one alias in `src\Helpers.h`, `std::unique_ptr<T[], Deleter>` with a stateless `FreeMem` deleter, as the form for a function-local `AllocMem` buffer with several exits in new and touched code. `ListIconTask::entries` (`src\Dlapi.cpp`) becomes a `std::unique_ptr<ListIconEntry[]>` member in item 2's batch. No sweep, and no `std::shared_ptr`.
- **Evidence:** counted on the worktree at `7fe8d5b11` with a script that groups release calls by function and argument; function boundaries are a heuristic (a closing brace in column 0), and only the cited sites were read. Outside `SimpleIni.h` and the TinyExpr++ wrapper, `std::unique_ptr` is used for the arrays of `src\EditRTF.cpp` and once each in `src\PathLib.cpp` (`CoTaskMemFree` deleter) and `src\uchardet\EncodingDetection.cpp` (`std::free` deleter); no file uses `std::shared_ptr`. Notepad3 and MiniPath together:

  | Release call | Calls | Variables released once | Variables released at 2 or more sites |
  |---|---|---|---|
  | `FreeMem` | 164 | 89 | 29 |
  | `->Release()` | 65 | 61 | 2 (MiniPath) |
  | `DeleteObject` | 49 | 24 | 10 |
  | `CloseHandle` | 46 | 34 | 4 |
  | `CoTaskMemFree` | 36 | 32 | 2 (MiniPath) |
  | `GlobalFree` | 15 | 9 | 3 |

- **Decisions:**

  | # | Candidate | Sites | Decision |
  |---|---|---|---|
  | A | `AllocMem` buffers freed on several exits | 29 variables in 20 functions: 13 in `src\Edit.cpp` (`EditURLDecode` frees three buffers on three exits, `EditConvertText`, `EditSaveFile`, `EditBase64Code`, `EditChar2Hex`), 4 in `src\FindReplace.cpp` (`FindReplaceUseSelection`, `EditReplace`), 3 in `src\Notepad3.cpp` (`_EvalTinyExpr`, `_InterpMultiSelectionTinyExpr`, `ActivatePrevInst`) | Accepted as the form for new and touched code; no sweep. Exception (user decision after the item was written): the selection-, line- and computed-sized buffers of the `src\Edit.cpp` text commands are `std::string`/`std::vector` and fail fatally on out-of-memory, as the migration plan's "Edit buffers" follow-up records |
  | B | File handle closed on every early exit | `EditLoadFile` closes `hFile` at 6 sites, `EditSaveFile` and `CreateIniFile` at 2 each | Rejected as a batch; `EditLoadFile` may be converted when a change touches it |
  | C | Owning members and locals of `new`-allocated structures | `ListIconTask::entries` (`delete[]` before `delete task`); the temporary `MRULIST` in `MRU_MergeSave` (two `MRU_Destroy` sites, `src\Config\Config.cpp`); `DLDATA` until `SetProp` takes it (`DirList_Init`) | `entries` accepted, with item 2; the other two rejected |
  | D | `std::shared_ptr` for the two reference-counted objects, `FileWatchRun` and `ListIconTask` | 2 objects | Rejected, as in item 2 |

- **Why A is a `unique_ptr` and not a container:** it keeps `AllocMem`, so a failed allocation stays a checked `NULL` instead of becoming a fatal `std::bad_alloc`, the per-harness `AllocMem` fakes keep working, and the 24 `SizeOfMem` calls keep their heap block. The deleter is a stateless function object: the `decltype(&FreeMem)` form of the [stage 8 assessment](cpp-migration-stage8-assessment.md) stores a function pointer in every object and has no default constructor.
- **Why no sweep and no B:** no defect is known (the stage 8 leaks are fixed with explicit frees), and most candidate functions in `src\Edit.cpp`, `EditLoadFile` included, have no harness, so a conversion there is checked by review and the user's GUI test only.
- **Why D is rejected:** both objects cross a `void*` boundary (`_beginthreadex`, `SetWindowSubclass`), so each crossing would need a heap-allocated `shared_ptr` copy or `enable_shared_from_this`; the manual counts are a few lines each and harness-tested. COM objects count their own references, so `shared_ptr` does not fit them either.
- **Cautions for a touched function:**
  - A wrapped buffer lives to the end of its scope; free it earlier with `reset()` where the function frees it before a dialog or a second large allocation.
  - A buffer passed on stays raw at the handoff (`release()`): `lpData` in `EditLoadFile` (reallocated through `ReadAndDecryptFile`'s pointer-to-pointer parameter), the InfoBox message buffer, and clipboard memory after `SetClipboardData`.
  - If `EditLoadFile`'s handle is converted: `CreateFileW` fails with `INVALID_HANDLE_VALUE`, which a `unique_ptr` treats as owned, so test the handle before constructing the pointer, as `SimpleIni.h` does; and keep the close after reading, before the decoding stages and their message boxes, as an explicit `reset()`.
- **Stays without a smart pointer:**
  - COM interfaces: 61 of 63 variables have a single `Release()`, and some releases deliberately precede a dialog.
  - GDI objects: the multi-site `DeleteObject` calls are dialog-lifetime handles released in several messages (`AboutDlgProc`, `EditModifyLinesDlgProc`, `Style_CustomizeSchemesDlgProc`) and `EditPrint`, where the order against the device context matters.
  - The structures created with `new` and owned by a window property, a global or `delete this` (`DLDATA`, the three global `MRULIST`s, MiniPath's `CDropSource`), and the `void*` inputs of `ListIconTask`.
  - The stage 8 keep list.
  - MiniPath's 10 multi-site variables wait for item 15.
- **Done when:** the alias exists with a harness case for a normal exit, an early exit and `release()`; `agent-trail\architecture\codebase-and-conventions.md` names it as the form for a function-local `AllocMem` buffer with several exits; and `ListIconTask` holds `entries` in a `std::unique_ptr` with the list-icon harness passing plain and with `-Sanitize`.

## Follow-ups from the clang-tidy report

Small, independent of the items above, and unowned until scheduled:

- **Unread findings:** two `bugprone-signed-char-misuse` in `src\Helpers.cpp` (a `char` read into an `int` in an escape-sequence parser), four `bugprone-inc-dec-in-conditions`, nine `bugprone-assignment-in-if-condition`, and the empty `catch` in `src\tinyexprcpp\np3tinyexpr.cpp`. Read each and fix or dismiss it.
- **Branch clones:** 27 `bugprone-branch-clone` findings, 16 in `src\Styles.cpp`; read once for copy-paste errors.
- **Ranges:** six `modernize-use-ranges` and one `readability-use-anyofallof` finding; fix them, then enforce both checks.
- **Resampler offsets:** eight `LONG` products are used as pointer offsets in `src\Resample.cpp`. They are safe while the output size limits hold; widen the operands to `ptrdiff_t`.
- **One value parameter:** `performance-unnecessary-value-param` in `src\Helpers.cpp` (a `std::exception_ptr` passed by value).

## Decided against

- **C++23 (deferred):** toolset 14.52 has `/std:c++23`, 14.50 does not, and the CI compiler was not checked. No accepted item needs it. Reopen only when one does; then compile all configurations, including the vendored TinyExpr++, uchardet and SimpleIni in the same projects, and run the idiom gate with the switch.
- **Item 11, number parsing (deferred):** 15 `scanf`-family and 17 `wcsto*`/`_wtoi`/`StrToIntEx` calls follow four different contracts, but `std::from_chars` has no `wchar_t` overload and INI and command-line parsing are compatibility surfaces. Characterize it with the migration plan's configuration and INI open points, not as its own batch.
- **Item 12, settings table (rejected):** an audit found no drift between `LoadSettings()` and `_SaveSettings()` in the `[Settings]` section, and the load and save orders differ for 82 of the 107 common settings, so a single table would need two orders or would change the written key order. `Test-SettingsDrift.ps1` guards against drift instead. Not examined: `MultiEdgeLines` and `ToolbarButtons` are read with `IniSectionGetStringNoQuotes` and written with `IniSectionSetString`.
- **Item 13, formatting (rejected):** `std::format` pulls formatting and locale code into the statically linked executable, and localized format strings from resources would need `std::vformat`, which throws on a bad format string. An array-reference overload that drops the `COUNTOF` argument would add a second calling style for cosmetics. The 247 `StringCchPrintf*` calls stay.
- **Narrowed out of accepted items:** a sweep of the 59 buffer sites (item 1), `std::shared_ptr`, `std::jthread` and `std::stop_token` for the workers (item 2), flag enumerations as `enum class` (item 3), a sweep of the 156 `UNREFERENCED_PARAMETER` lines (item 8), `std::optional` or `std::expected` returns for pure producers (item 9), `std::span` in existing signatures (item 10), and from item 18 a sweep of the 29 multi-exit `AllocMem` buffers, a file-handle wrapper as its own batch, `std::unique_ptr` for the temporary `MRULIST` and for `DLDATA`, and `std::shared_ptr` anywhere.
- **Never proposed, with reasons:** `std::chrono` (nine tick-count sites that feed Win32 timers or file names), `std::source_location` in `DiagLog` (embeds names in the Release executable), wrappers for the 727 `reinterpret_cast`s (the Win32 API requires the conversions), `std::size` for the 1385 `COUNTOF`s (`ARRAYSIZE` already rejects a pointer in C++), and a ranges sweep.
- **Stays with the migration plan:** `std::wstring_view` text parameters, remaining legacy string code, wide-string API consistency, the custom `StringCch` helpers and the allocation strategy. Its earlier decisions also stand: no modules, PathLib instead of `std::filesystem` paths, RAII only for function-local heap buffers with several exits, `/EHs`, RTTI, the `EDITLEXER` flexible array member, `SciCall.h`, and fatal out-of-memory handling.

## Reference: clang-tidy report

Historical: the table is a snapshot of `0dd8f4c4a`, taken before `2f57cc3c3` converted 130 `#define` constants and applied const-correctness, so the macro and enumeration rows are too high; run the report again before sizing a batch from it. It also ran without `--system-headers`, so every check, not only the memory checks of item 4, may have missed findings inside Windows SDK macros.

Run once at `0dd8f4c4a` with the flags of `Test-CppIdioms.ps1` and `bugprone-*`, `performance-*`, `modernize-use-starts-ends-with`, `modernize-use-ranges`, `modernize-use-designated-initializers`, `modernize-macro-to-enum`, `readability-use-anyofallof`, `cppcoreguidelines-macro-usage` and `modernize-use-nodiscard`: 166 runs, no compile error, 3285 unique findings, none in a vendored file. `resource.h` is included in the counts.
| Findings | Check | Mostly in | Disposition |
|---|---|---|---|
| 808 | `cppcoreguidelines-macro-usage` | `TypeDefs.h` 120, `resource.h` 94, `Helpers.h` 90, `EncodingDetection.cpp` 90 | Counts value macros too; never enforce |
| 692 | `modernize-use-designated-initializers` | `Notepad3.cpp` 140, `Styles.cpp` 123, `Dialogs.cpp` 90 | Item 14; never enforce |
| 417 | `bugprone-reserved-identifier` | `Notepad3.cpp` 139, `PathLib.cpp` 44 | The `_Name` convention for file-local functions; ignore |
| 309 | `performance-no-int-to-ptr` | `Dialogs.cpp` 98 | `LPARAM` and window-data casts; ignore |
| 266 | `bugprone-easily-swappable-parameters` | `Dialogs.cpp` 58, `Notepad3.cpp` 50 | Ignore |
| 260 | `modernize-macro-to-enum` | `TypeDefs.h` 66, `resource.h` 52, `Encoding.h` 23, `Notepad3.h` 23 | Value macros; the migration plan's territory |
| 231 | `bugprone-narrowing-conversions` | `Edit.cpp` 92, `Dialogs.cpp` 39 | Item 7; `/W4` does not report these |
| 116 | `bugprone-switch-missing-default-case` | `Dialogs.cpp` 40, MiniPath's `Dialogs.cpp` 32 | Message switches; ignore |
| 64 | `performance-enum-size` | `TypeDefs.h` 38 | Item 3 |
| 27 | `bugprone-branch-clone` | `Styles.cpp` 16 | Follow-up |
| 17 | `bugprone-macro-parentheses` | `Config.cpp` 4 | Item 6 |
| 13 | `bugprone-exception-escape` | 11 `noexcept` window, dialog, timer and enumeration procedures, 2 guard destructors in `Notepad3.h` | By design: an escaping exception terminates. Never enforce |
| 9 | `bugprone-implicit-widening-of-multiplication-result` | `Resample.cpp` 8 | Follow-up |
| 6, 1 | `modernize-use-ranges`, `readability-use-anyofallof` | `Edit.cpp` 3 | Follow-up |
| 4 | `modernize-use-nodiscard` | `np3tinyexpr.h`, `EncodingDetection.cpp` | Reports only `const` member functions; does not size item 8 |
| 3 | `bugprone-throwing-static-initialization` | the static SimpleIni objects in both `Config.cpp` files | Relevant to item 5 |
| 1 | `bugprone-suspicious-memory-comparison` | `EditRTF.cpp` | Item 4 |
| 0 | `bugprone-undefined-memory-manipulation`, `modernize-use-starts-ends-with` | | Item 4 |

Read and found benign: the 10 `bugprone-sizeof-expression` findings (`ZeroMemory` sizes), `bugprone-not-null-terminated-result` in `src\Notepad3.cpp` (the terminator is checked on the next line), the two `string_view::data()` calls (the length is passed), and the four widening casts.

## Final step: overall code review, simplification and cross-cutting audit

Moved here from the migration plan's post-plan open points; it runs last, after the accepted items above and the migration plan's domain tracks, so it reviews the code in its final shape.

The migration and this plan touch most first-party units, so a single pass would be too large to review reliably. Start with a planning session that fixes scope, layering and order; they are undecided.

- **Layers:** divide the review by domain (for example PathLib, configuration and INI, file I/O and dialogs, editor and Scintilla integration, startup and window lifecycle, styles and lexers), ordered from shared foundations to their consumers. Use the migration plan's open-point tracks as the domains and fold in their audits and this plan's results instead of repeating them.
- **Per domain:** a high-effort correctness review, then a simplification pass (duplicate helpers, dead bridges and shims, redundant copies).
- **Across domains:** audit each concern separately: error and diagnostic handling, exception policy, memory allocation, string and path contracts, threading and reentry, security-sensitive boundaries, and test coverage.
- **Gate:** each layer needs focused tests and the user's approval of findings before behavior changes.
