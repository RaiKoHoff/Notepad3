# Notepad3 C++ modernization: continuation plan

## Goal and scope

Follow-up to the [C++ migration plan](cpp-migration.md), to start after its stage 9 completion gates pass. The migration made first-party code compile and link as C++20 and replaced DynStrg with `std::wstring`; this plan lists modern C++ and standard-library features the migration and its post-plan open points have not considered, each with its evidence in the current code.

The migration plan's rules carry over unchanged: vendored code is outside (same list and exceptions), behavior is preserved by default, every material change needs individual approval, each batch stays buildable with focused tests, and linked builds, GUI tests and commits are the user's. Static CRT and portable deployment stay; no new dependency without approval.

Every item below is a candidate; the [triage](#triage) records the user's decision on each, and it overrides the item's own proposal where they differ.

## Triage

| Item | Decision | Scope |
|---|---|---|
| C++23 gate | Deferred | Stay on C++20; reopen only when an accepted item needs a C++23 feature |
| 1 Buffer helper | Accepted, narrowed | Tested helpers for the two or three commonest Win32 families, used in new and touched code; no sweep of the 59 sites |
| 2 Worker state | Accepted, narrowed | `std::atomic` for flags and counters, low priority; manual reference counting stays, no `std::shared_ptr` |
| 3 Enumerations | Accepted, narrowed | `BUFFER_SIZES` and `CFG_VERSION` become `constexpr` constants; closed sets become `enum class`, one per commit; flag enumerations and the C26812 suppression stay |
| 4 and 16 Idiom gate | Accepted | Enforce `bugprone-undefined-memory-manipulation` and `modernize-use-starts-ends-with`; give `StyleDefinition` an `operator==`, then enforce `bugprone-suspicious-memory-comparison` |
| 5 `constinit` | Trial | One Debug and Release compile; keep it if it compiles unchanged, otherwise drop the item |
| 6 Macros | Accepted in full | All four groups: reentrancy guard, `constexpr` color and bit arithmetic, `A`/`W` pairs to overloads (inside the migration plan's `StringCch` review), Win32 conveniences and setting predicates |
| 7 `min`/`max`/`clamp` | Accepted in full | Replace all 199 calls and delete the typed helpers; fix the `_dw` return type first |
| 8 Attributes | Accepted, narrowed | `[[nodiscard]]` by header, PathLib first; `UNREFERENCED_PARAMETER` stays except in touched functions |
| 9 Result types | Accepted, narrowed | Only `ResolveSelectionToPath` and `Path_RelativePathToText` return a small struct instead of a `bool*` second output; the stage 7 three-tier contract stays |
| 10 `std::span` | Accepted, narrowed | Range check in `WideCharToMultiByteEx` and `MultiByteToWideCharEx`; `std::span` for new functions only |
| 11 Number parsing | Deferred | No own batch; characterize with the migration plan's configuration and INI open points |
| 12 Settings table | Audit only | Compare the load list with the save list read-only and report mismatches; decide on the table from the result |
| 13 Formatting | Rejected | `StringCchPrintf` stays; no `std::format` pilot, no array-reference overload |
| 14 Designated initializers | Convention | For new and touched code; no sweep, no enforcement |
| 15 MiniPath | Separate plan | Read-only inventory first, then `std::wstring` and shared PathLib; the long-path behavior change needs approval |

## Baseline

Counted at `0dd8f4c4a` over the 113 first-party files of Notepad3 and MiniPath (comments stripped, regular-expression counts, so approximate; vendored files and `resource.h` excluded).

| Feature | Uses | Legacy counterpart | Uses |
|---|---|---|---|
| `std::span` | 2 (`np3tinyexpr`) | `MultiByteToWideChar`/`WideCharToMultiByte` pointer and length pairs | 140 |
| `std::atomic`, `std::thread`, `std::mutex` | 0 | `volatile`, `Interlocked*`, `_beginthreadex`, `SRWLOCK` | 15, 15, 4, 1 |
| `enum class` | 3 | unscoped `enum` | 41 |
| `std::min`/`max`/`clamp` and other algorithms | 18 | `min_i`, `max_p`, `clampi` and 27 more typed helpers | 199 calls |
| `std::from_chars` | 0 | `swscanf_s`/`sscanf_s`, `wcsto*`/`_wtoi`/`StrToIntEx` | 15, 17 |
| `std::format` | 0 | `StringCchPrintf*` | 247 |
| `[[nodiscard]]` | 7 (`PathLib.h`) | | |
| `[[maybe_unused]]` | 1 | `UNREFERENCED_PARAMETER` | 156 |
| `constinit`, `consteval` | 0 | | |
| designated initializers | 0 | `= { 0 }` followed by member assignments | 123 |
| `std::optional`, `std::expected`, structured bindings | 0 | `std::wstring&` output parameters | 120 |
| `constexpr`/`inline` functions | 42 `constexpr` | function-like macros | 225 |
| `std::wstring` in MiniPath | 0 | `lstr*`, shlwapi `Path*`, `BOOL` in MiniPath | 98, 66, 356 (both projects) |

`Test-CppIdioms.ps1` enforces four clang-tidy checks: `google-readability-casting`, `modernize-use-auto`, `modernize-use-nullptr` and `modernize-use-using`.

## Already covered or decided

Not repeated here; these stay with the migration plan.

- **Post-plan open points:** `std::wstring_view` text parameters, remaining legacy string code (the 573 stack and 66 static `WCHAR` buffers and the fixed `WCHAR` members of the settings structs belong there), wide-string API consistency, the custom `StringCch` helpers, `__forceinline`/`const`/`constexpr` for constants, the allocation strategy (`AllocMem` with 122 calls, 74 of them in `src\Edit.cpp`) and the layered code review.
- **Decided:** no modules, PathLib instead of `std::filesystem` paths, RAII only for function-local heap buffers with several exits (no COM smart pointer, no scope guard), `/EHs` stays, RTTI stays, `EDITLEXER` keeps its flexible array member, `SciCall.h` and its `DeclareSciCall*` macros stay, fatal out-of-memory instead of local handlers.

## Decision gate: C++23

Several items below have a C++23 form. The local toolset 14.52 offers `/std:c++23`; 14.50 offers only `c++20` and `c++latest` (`cl /?`). The projects set `stdcpp20` and keep conditional `v141` to `v143` toolsets (`src\Notepad3.vcxproj:51-53`).

- **Decide first:** stay on C++20, or raise Notepad3 and MiniPath to `/std:c++23`. Recommendation: raise it only if the CI image and every supported toolset have the switch, and drop the `v141`-`v143` conditions in the same approved change if they are dead. Vendored TinyExpr++, uchardet and SimpleIni compile in the same projects, so they must build unchanged under the new standard; Scintilla and Lexilla keep their own setting.
- **Unverified:** the CI runner's MSVC version, and whether `Test-CppIdioms.ps1`'s clang-tidy accepts `/std:c++23` in `cl` driver mode. A `ClCompile` of all configurations plus one tidy run settles both.
- **What C++23 adds for this code:** `basic_string::resize_and_overwrite` (item 1), `std::expected` (item 9), `std::to_underlying` (item 3), `std::unreachable`, `std::byteswap` and `contains`. Each item names its C++20 fallback, so a rejection of C++23 blocks none of them.

## Candidates

Ordered from shared foundations to their consumers; items 1 to 5 are the ones with a correctness benefit.

### 1. One helper for the Win32 writable-buffer contract

- **Evidence:** 59 `resize(` and 90 `.data()` sites (`src\Notepad3.cpp` 21, `src\Dialogs.cpp` 17, `src\PathLib.cpp` 8) hand-write the stage 6 rule: resize, call, reconcile to the returned length, retry on an insufficient buffer. Variants differ: `src\PathLib.cpp:1011-1022` loops on the returned length, `:639` and `:1058` cut with `wcslen(c_str())`.
- **Proposal:** one first-party function template that takes a lambda `(wchar_t* buffer, size_t capacity) -> size_t` plus the retry policy, in the shape of `_CallWithLongPath` (`src\PathLib.cpp:380`). With C++23 its body is `resize_and_overwrite`, which also skips the zero fill; with C++20 it is the existing resize loop.
- **Caution:** the Win32 functions disagree on whether the returned length counts the terminator and on how truncation is signalled (`GetModuleFileNameW` versus `ExpandEnvironmentStringsW` versus `GetWindowTextW`). The helper needs one policy per family, each characterized before its sites move; no single generic loop.

### 2. `std::atomic` and shared ownership for the worker state

- **Evidence:** `ListIconTask` has four `volatile LONG` fields driven by 13 `Interlocked*` calls, some as `InterlockedCompareExchange(&x, 0, 0)` used as a read (`src\Dlapi.cpp:42-45`, `:94`, `:141`); `FileWatchRun` counts references by hand (`src\Notepad3.cpp:615`, `:717`); `s_hEventAppIsClosing` is a `volatile HANDLE` (`:1016`).
- **Proposal:** `std::atomic<bool>`/`std::atomic<int>` for the flags and counters, which states the intent and removes the `TRUE`/`FALSE`-in-`LONG` encoding. Then assess `std::shared_ptr` for the two manually reference-counted run objects, which keeps the asynchronous retirement rule without the hand-written release functions.
- **Not recommended:** `std::jthread` and `std::stop_token`. The workers wait on Win32 handles with `WaitForMultipleObjects`, every thread entry must install `FatalTerminateHandler` and be `noexcept`, and `_beginthreadex` already does what is needed.
- **Caution:** `std::atomic` in a struct ends aggregate copying and `ZeroMemory`; the file-watcher and list-icon harnesses pin the lifetimes and must keep passing.

### 3. Scoped enumerations

- **Evidence:** 41 unscoped enumerations against 3 `enum class`; the analyzer's "prefer enum class" warning C26812 is disabled for every first-party unit (`src\TypeDefs.h:64-65`). Three kinds are mixed: closed sets (`FILE_WATCHING_MODE`, `WIN_DISPL_MODE`, `FR_STATES`), bit flags (`HYPERLINK_OPS`, `FileLoadFlags`, `FileSaveFlags`, `SciEventMask`), and constants in enumeration form (`BUFFER_SIZES`, `CFG_VERSION`).
- **Proposal:** closed sets become `enum class` with an explicit underlying type; flag sets become `enum class` with `constexpr` `|`, `&` and `~` operators from one shared template; `BUFFER_SIZES` becomes `inline constexpr size_t` constants, which also ends the signed/unsigned comparisons with `size_t`. Remove the C26812 suppression at the end.
- **Caution:** many of these values are stored in the INI as integers and cast in the `GET_CAST_INT_VALUE_FROM_INISECTION` macros; the numeric values and ranges are a file format. Convert one enumeration per commit, closed sets first.

### 4. Guard against byte-wise operations on non-trivial types

- **Evidence:** 57 `ZeroMemory`/`memset` and 56 `memcpy`/`CopyMemory` calls remain while the global structs and file-watcher state own `std::wstring` members; `src\EditRTF.cpp:179` compares `StyleDefinition` objects with `memcmp`, which also compares padding.
- **Proposal:** add `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` to both `.clang-tidy` files so the idiom check rejects a byte-wise operation on a non-trivial type, and give `StyleDefinition` a defaulted `operator==`. No source change is expected where the checks pass.

### 5. `constinit` for the global state

- **Evidence:** `Globals`, `Settings`, `Settings2`, `Flags`, `Paths`, `FocusedView` and `FileWatching` (`src\TypeDefs.h:509-949`) are namespace-scope objects used from every unit; some own `std::wstring`. No `constinit` exists.
- **Proposal:** declare their definitions `constinit`. It compiles only when the object is constant-initialized, so it proves no unit can observe one of them before its dynamic initialization, and it fails the build when a later member breaks that.

### 6. Function-like macros to functions

- **Evidence:** 225 function-like macros (`src\Helpers.h` 54, `src\TypeDefs.h` 29, MiniPath's `Helpers.h` 22). The migration plan's `constexpr` review covers value macros only. Groups:
  - color arithmetic (`ARGB`, `AxRGB`, `RGBA_TO_COLREF`, `GetAValue`; `src\TypeDefs.h:142-160`) and bit masks (`BITMASK_GEN`, `TEST_BIT`; `:262-263`): `constexpr` functions;
  - Win32 conveniences (`SendWMCommand`, `EnableCmd`, `CheckTool`, `SetBtn`; `src\Helpers.h:301-523`) and setting predicates (`IsSettingDarkMode`, `GET_WRAP_MODE`; `src\TypeDefs.h:757-1022`): `inline` functions, which evaluate each argument once;
  - `#if defined(UNICODE)` pairs that select an `A` or `W` function (`StrIsEmpty`, `StringCchLen`, `StrEnd`, `StringCchStartsWith`; `src\Helpers.h:318-802`): overloads on `LPCSTR` and `LPCWSTR`, since the build is Unicode-only;
  - `SET_FCT_GUARD`/`RESET_FCT_GUARD` (`src\TypeDefs.h:1058-1063`, four users): an RAII reentrancy guard like `NotifyEventsGuard` (`src\Notepad3.h`), which also resets the flag on an early `return`.
- **Keep as macros:** stringizing and token pasting (`_W`, `_STRG`), `COUNTOF`, `DeclareSciCall*`, `DbgLog`, and anything a resource script reads.
- **Coordinate** with the migration plan's `StringCch` helper review, which touches the same header.

### 7. Standard `min`, `max` and `clamp`

- **Evidence:** 30 type-suffixed helpers (`src\Helpers.h:136-199`) with 199 calls. `min_dw` and `max_dw` take `DWORD` and return `long` (`:142`, `:155`), a silent narrowing.
- **Proposal:** call `std::min`, `std::max` and `std::clamp` (`NOMINMAX` is global) and delete the helpers; update the coding convention that names the typed equivalents. Mixed-type calls that relied on implicit conversion get an explicit cast, which is where to review each one; fix the `_dw` return type first, as its own change.

### 8. Attributes: `[[nodiscard]]` and unnamed parameters

- **Evidence:** `[[nodiscard]]` marks 7 PathLib functions; the status-returning `bool`/`DWORD` functions beside them do not have it (`Path_ExpandCommandLine`, `Path_GetModuleFilePathText`, `Path_ResolveShortcutText`; `src\PathLib.h:23-105`). 156 `UNREFERENCED_PARAMETER` lines, 82 in `src\Notepad3.cpp`.
- **Proposal:** `[[nodiscard]]` on every first-party function whose result is its only failure report, with the fourteen deliberately unchecked calls of the migration plan written as `(void)` or `std::ignore` at the call. Leave a parameter unnamed, or mark it `[[maybe_unused]]` when only some configurations use it, instead of `UNREFERENCED_PARAMETER`.

### 9. Result types for pure-output functions

- **Evidence:** 120 `std::wstring&` output parameters. Some functions are pure producers with a separate status: `Path_GetModuleFilePathText`, `Path_GetAppDirectoryText`, `Path_GetCurrentDirectoryText`, `Path_GetKnownFolderText` (`src\PathLib.h:48-55`); `ResolveSelectionToPath(token, output, bool* isDir)` and `Path_RelativePathToText(..., bool* relative)` return two results through pointers.
- **Decision needed:** stage 7 rejected a generic result type because C++20 has no `std::expected` and the in/out functions carry only a status. With C++23 the pure producers could return `std::expected<std::wstring, DWORD>`, and the two-result functions a small struct read through structured bindings; `std::optional<std::wstring>` is the C++20 form for found/not-found.
- **Recommendation:** keep the three-tier decision for in/out transforms, which reuse the caller's buffer. Convert only pure producers, and only after measuring that returned strings do not add allocations on the status-bar and title paths.

### 10. `std::span` for buffer and length pairs

- **Evidence:** 140 conversion calls pass a pointer and a separately computed length (79 in `src\Edit.cpp`); the `...Ex` wrappers cast `ptrdiff_t` lengths to `int` without a range check (`src\Helpers.h:609-630`), relying on the 2 GB file limit.
- **Proposal:** first-party functions that take a buffer and its size take `std::span<char>`, `std::span<const char>` or `std::span<WCHAR>`; a fixed array or `std::vector` converts implicitly, so a mismatched `COUNTOF` cannot compile. Start with the encoding conversion and the hex/number helpers in `src\Edit.cpp` and with `src\Resample.cpp`'s pixel rows; put the `int` range check into the two wrappers.

### 11. Number parsing

- **Evidence:** 15 `scanf`-family and 17 `wcsto*`/`_wtoi`/`StrToIntEx` calls with four different contracts for overflow, trailing text and base prefixes (`_wtoi` in `src\Helpers.cpp:1301-1388`, `swscanf_s(L"%x")` in `src\Config\Config.cpp:1706-1731` and `src\Styles.cpp:1093`, `:3966`, `StrToIntEx` in `src\Styles.cpp:4012`).
- **Proposal:** `std::from_chars` for the narrow sites (`src\Edit.cpp:2752`, `src\Notepad3.cpp:9646`, `:10023`, `:11970`): locale-independent, no terminator needed, an explicit error for overflow. `from_chars` has no `wchar_t` overload, so the wide sites get one first-party pair (integer and hexadecimal) with a stated contract.
- **Caution:** INI and command-line parsing are compatibility surfaces; characterize what each site accepts today (leading spaces, `0x`, trailing text) before unifying.

### 12. A settings table instead of load and save macros

- **Evidence:** `src\Config\Config.cpp` invokes `GET_*_VALUE_FROM_INISECTION` and `SAVE_*_IF_NOT_EQ_DEFAULT` 222 times (`:1746-1762`, `:2182-2199`); each setting's name, default and range is written once for loading and again for saving, and the two lists can drift.
- **Proposal:** one `constexpr` table of descriptors (member pointer, key name, default, minimum, maximum), iterated by the loader and the saver.
- **Caution:** the largest design item here. Defaults that depend on earlier settings, the encoding mapping and the key order in the written INI are behavior; start with a characterization test that round-trips a full INI, and pilot on the plain `bool` and `int` settings only.

### 13. Formatting

- **Evidence:** 247 `StringCchPrintf*` calls plus 27 `wsprintf`/`swprintf`, with format strings checked only by `/analyze`.
- **Assessment:** `std::format` would check format strings at compile time, but it pulls the formatting and locale machinery into a statically linked executable, and localized format strings loaded from resources would need `std::vformat`, which throws on a bad format. Source of uncertainty: the size cost is not measured.
- **Proposal:** measure one Release x64 pilot (the INI diagnostics in `src\Config\Config.cpp`) before any decision; expect to reject on size. Independently, an array-reference overload `template <size_t N> FormatTo(WCHAR (&)[N], ...)` removes the buffer and `COUNTOF` pair from most of the 247 calls.

### 14. Designated initializers for Win32 structures

- **Evidence:** 123 `= { 0 }` initializations, most followed by member assignments (`OPENFILENAME`, `LVCOLUMN`, `TBBUTTON`, `SHELLEXECUTEINFO`); 34 in `src\Dialogs.cpp`.
- **Proposal:** `T x = { .cbSize = sizeof(T), .hwnd = hwnd };` where the members are known at the definition, which also allows `const`. Members must appear in declaration order. Apply when a function is touched for another reason, not as a sweep; this also clears part of the 169 `-Wmissing-field-initializers` warnings the clang-cl check left.

### 15. MiniPath parity

- **Evidence:** MiniPath compiles as C++20 but has no `std::wstring`; it holds 71 of the 98 `lstr*` calls (`minipath\src\minipath.cpp`), all 66 `MAX_PATH`-bound shlwapi `Path*` calls, most of the 356 `BOOL` uses, 7 `__try` blocks and 18 of the 27 `wsprintf`-family calls; it does not use PathLib. The stage 8 assessment found an unbounded `lstrcpy` there (`minipath\src\minipath.cpp:3372-3373`).
- **Decision needed:** whether MiniPath gets the string and path migration Notepad3 had (owned `std::wstring`, long paths through shared PathLib, as it already shares DarkMode) or stays as is. Recommendation: a separate plan after items 1 and 7, starting with a read-only inventory like stage 1; the long-path behavior change needs approval.

### 16. Wider idiom gate

- **Proposal:** run clang-tidy once in report mode with a wider set and triage the counts before enforcing anything: `bugprone-*`, `performance-*` (unnecessary copies of `std::wstring`), `modernize-use-starts-ends-with`, `modernize-use-ranges`, `modernize-use-designated-initializers`, `modernize-macro-to-enum`, `readability-use-anyofallof`, `cppcoreguidelines-macro-usage`, and `modernize-use-nodiscard` for item 8. Add a check to `src\.clang-tidy` and `minipath\.clang-tidy` only when its findings are zero, as with the four enforced today.
- **Order:** first of all, since its report sizes items 3, 4, 6, 8 and 14.
- **Report (run once at `0dd8f4c4a`):** 166 runs with the script's flags and the checks above, no compile error, 3285 unique findings, none in a vendored file. `resource.h` is included in the counts.

  | Findings | Check | Mostly in | Disposition |
  |---|---|---|---|
  | 0 | `bugprone-undefined-memory-manipulation`, `modernize-use-starts-ends-with`, the `performance-*` copy checks except one `performance-unnecessary-value-param` (`src\Helpers.cpp:2569`) | | Enforce at once (item 4's first check) |
  | 1 | `bugprone-suspicious-memory-comparison` | `src\EditRTF.cpp:179` | Fix, then enforce (item 4) |
  | 808 | `cppcoreguidelines-macro-usage` | `TypeDefs.h` 120, `resource.h` 94, `Helpers.h` 90, `EncodingDetection.cpp` 90 | Sizes item 6; counts value macros too, and `resource.h` must stay |
  | 260 | `modernize-macro-to-enum` | `TypeDefs.h` 66, `resource.h` 52, `Encoding.h` 23, `Notepad3.h` 23 | The migration plan's `constexpr` review |
  | 692 | `modernize-use-designated-initializers` | `Notepad3.cpp` 140, `Styles.cpp` 123, `Dialogs.cpp` 90 | Item 14; too many to enforce |
  | 64 | `performance-enum-size` | `TypeDefs.h` 38 | Item 3: an explicit underlying type |
  | 13 | `bugprone-exception-escape` | 11 `noexcept` window, dialog, timer and enumeration procedures, 2 guard destructors (`src\Notepad3.h:190`, `:213`) | By design: an escaping exception terminates. Never enforce |
  | 231 | `bugprone-narrowing-conversions` | `Edit.cpp` 92, `Dialogs.cpp` 39 | Review with item 7; `/W4` does not report these |
  | 116 | `bugprone-switch-missing-default-case` | `Dialogs.cpp` 40, MiniPath's `Dialogs.cpp` 32 | Message switches; ignore |
  | 417 | `bugprone-reserved-identifier` | `Notepad3.cpp` 139, `PathLib.cpp` 44 | The `_Name` convention for file-local functions; a naming decision, not a defect |
  | 309 | `performance-no-int-to-ptr` | `Dialogs.cpp` 98 | `LPARAM` and window-data casts; ignore |
  | 266 | `bugprone-easily-swappable-parameters` | `Dialogs.cpp` 58, `Notepad3.cpp` 50 | Ignore |
  | 27 | `bugprone-branch-clone` | `Styles.cpp` 16 | Read once for copy-paste errors |
  | 17 | `bugprone-macro-parentheses` | `Config.cpp` 4 | Fix with item 6 |
  | 9 | `bugprone-implicit-widening-of-multiplication-result` | `src\Resample.cpp:456-573` (8) | `LONG` products used as pointer offsets; safe while the output limits hold, widen with item 10 |
  | 6, 1 | `modernize-use-ranges`, `readability-use-anyofallof` | `Edit.cpp` 3 | Fix, then enforce |
  | 4 | `modernize-use-nodiscard` | `np3tinyexpr.h:54`, `EncodingDetection.cpp:469-470` | Reports only `const` member functions, so it does not size item 8 |
  | 3 | `bugprone-throwing-static-initialization` | `s_INI`, `s_TMPINI` (`src\Config\Config.cpp:283`, `:344`; MiniPath's `Config.cpp:147`) | Static SimpleIni objects; relevant to item 5 |

  Read and found benign: the 10 `sizeof` products (`ZeroMemory` sizes), `bugprone-not-null-terminated-result` at `src\Notepad3.cpp:9499` (the terminator is checked on the next line), the two `string_view::data()` calls at `:5335` and `:5341` (the length is passed), and the four widening casts. Unread: the two `bugprone-signed-char-misuse` hits at `src\Helpers.cpp:2175` and `:2178`, the four `bugprone-inc-dec-in-conditions`, nine `bugprone-assignment-in-if-condition` and the empty `catch` in `src\tinyexprcpp\np3tinyexpr.cpp:415`.

## Considered, not recommended

- **`std::chrono`:** nine tick-count sites, all feeding Win32 timers or file names; no unit confusion to fix.
- **`std::source_location` in `DiagLog`:** embeds file and function names in the Release executable for a best-effort log.
- **Named-cast wrappers for the 727 `reinterpret_cast`s:** nearly all are `LPARAM`/`WPARAM` and window-data conversions the Win32 API requires; a wrapper would hide them without removing them.
- **`std::size` for the 1385 `COUNTOF`s:** `ARRAYSIZE` already rejects a pointer in C++; the churn buys nothing. Items 10 and 13 remove the pairs where it matters.
- **Ranges and views as a sweep:** no ranges are used, and the hand loops are mostly index loops over Win32 controls. Leave it to the report in item 16.

## Order and gates

Following the [triage](#triage):

1. Safety nets with little or no source change: the idiom gate (items 4 and 16), the `constinit` trial (item 5), the conversion range check (item 10) and the settings audit (item 12).
2. `[[nodiscard]]` by header (item 8).
3. Shared foundations: `min`/`max`/`clamp` (item 7), macros (item 6), enumerations (item 3) and the buffer helpers (item 1), each by header or domain.
4. Domain work: the two result structs (item 9) and the worker atomics (item 2).
5. The MiniPath inventory and plan (item 15).

Per batch: focused runners for the touched boundaries (`test\RunTests.ps1`, plain and `-Sanitize` where the change touches buffers), `Build\scripts\Test-CppIdioms.ps1`, Debug Win32 and x64 `ClCompile` with the symbol check, and a Release `/GL-` disassembly or size comparison where a change claims identical code generation. Linked builds and GUI checks follow the migration plan's stage 9 checklist.
