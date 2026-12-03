# Codebase and Conventions

When to read: Menus, commands, source layout, coding conventions, buffers

For the source map, command dispatch, and bundled tools, see [Source layout and external tools](source-layout.md).

## Coding conventions

- Follow `.clang-format` in `src\`: four-space indent, Stroustrup braces, left-aligned pointers, no column limit, no include sorting. `.editorconfig` requires UTF-8/CRLF; preserve tabs in upstream Lexilla code.
- Use `strsafe.h`; deprecated string functions are disabled.
- Use `DocPos` / `DocPosU` / `DocLn` for document positions/lines and `cpi_enc_t` for encodings. `NOMINMAX` is global; use typed equivalents or `min()` / `max()`.
- Migrate owned UTF-16 text and paths to `std::wstring`, and narrow or UTF-8 data to `std::string`. Use `std::wstring_view` / `std::string_view` where appropriate for non-owning, length-aware access; ensure the owner outlives the view and provide terminated storage where required. `HSTRINGW` / `HPATHL` remain in existing interfaces during the incremental migration, not as the target representation. Preserve PathLib's Windows-specific behavior and follow the [C++ migration plan](../../plans/cpp-migration.md) for boundaries and safeguards.
- A C++ text parameter (`LPCWSTR`) is non-null and zero-terminated; `L""` is the empty value, and NULL never carries a meaning of its own (no NULL sentinels; use a separate function, as `FileReload` beside `FileLoad`). Assert the precondition in the callee and convert NULL to `L""` once at the boundary where text can be NULL, such as `Path_Get()` / `StrgGet()` on a handle without a buffer ([below](#dynamic-stringpath-buffer-lifetime)). Never construct `std::wstring` / `std::wstring_view` from a pointer that may be NULL: that is undefined behavior. Never report a NULL or empty value as an allocation failure. Keep NULL distinct from `L""` only where the called Win32 API documents different behavior for them. Existing NULL-tolerant PathLib text functions stay tolerant.
- Many `src\*.cpp` files wrap their includes in a file-wide `extern "C" {`. A header declaration meant for C++ linkage therefore needs an explicit `extern "C++"` (as in `src\Config\Config.h` and `src\PathLib.h`); `#ifdef __cplusplus` alone silently gives it C linkage, and the mismatch surfaces only at link time. A template defined inside such a body (as in `src\PathLib.cpp`) needs its own `extern "C++" { }` block, or it fails with C2894.
- Use existing global state structs (`Globals`, `Settings`, `Settings2`, `Flags`, `Paths`); do not add globals.
- Use `DiagLog` for best-effort Release diagnostics; `DbgLog` is compiled out unless `_DEBUG` or `DEBUG` is defined and `NDEBUG` is not. Both preserve Win32 last-error ([declarations](../../src/Helpers.h#L117-L123), [implementation](../../src/Helpers.cpp#L51-L77)).
- C-style COM `lpVtbl` calls require the corresponding interface form in C++; preserve ownership and calling conventions ([directory list](../../src/Dlapi.cpp#L215-L248), [file dialog](../../src/Dialogs.cpp#L7570-L7598)).
- Always use `SciCall.h` wrappers for Scintilla calls; add a missing wrapper there rather than using `SendMessage`. Naming: `DeclareSciCall{V|R}{0|01|1|2}` (`V`=void, `R`=return; `01`=lParam-only). The message argument is the suffix after `SCI_`.

```c
DeclareSciCallV0(Undo, UNDO);                                            // SciCall_Undo()
DeclareSciCallV1(SetTechnology, SETTECHNOLOGY, int, technology);         // SciCall_SetTechnology(int)
DeclareSciCallR0(GetTextLength, GETTEXTLENGTH, DocPos);                  // DocPos SciCall_GetTextLength()
DeclareSciCallR1(SupportsFeature, SUPPORTSFEATURE, bool, int, feature);  // bool SciCall_SupportsFeature(int)
```

- Group undoable edits with `UndoTransActionBegin()` / `EndUndoTransAction()` (`Notepad3.h`); they suppress document-change notifications only at the outermost undo level. For bulk edits that must also suppress redraw, nest `LimitNotifyEvents()` / `RestoreNotifyEvents()`.
- These guards use MSVC SEH `__try` / `__finally`. Keep C++ objects requiring destruction in a separate helper: MSVC rejects a function combining them with `__try` (C2712). See [`EditModifyLines` / `_EditModifyLinesImpl`](../../src/Edit.cpp#L3562-L3849) and the [guard macros](../../src/Notepad3.h#L185-L186).
- `InfoBoxLng()` returns `MAKELONG(button, mode)`. When a suppression key is non-NULL, a saved-answer replay sets the high word; do not compare the raw result with `IDNO`. Use `IsYesOkay()`, `IsRetryContinue()`, `IsNoCancelClose()`, or extract `INFOBOX_ANSW(r)` / `INFOBOX_MODE(r)`.
- For new Scintilla/Lexilla APIs, consult the vendored versions in `scintilla\version.txt` and `lexilla\version.txt` and the offline docs under `scintilla\doc\` and `lexilla\doc\`.

### Local patch guidance

Before an approved vendored-library change, consult the [Lexilla patch registry](../../lexilla/np3_patches/README.md) and relevant Scintilla records: [DirectWrite font resolution](../../scintilla/np3_patches/001_directwrite_font_resolution.md), [font weight/style enums](../../scintilla/np3_patches/002_fontweight_fontstyle_enums.md), and [mouse-pointer scope](../../scintilla/np3_patches/003_mousevanish_cursor_scope.md). Verify each against current sources; these records are preservation guidance, not a complete or freshly certified patch inventory.

`scintilla\np3_patches\upstream_558\` is an older import record. Historical plans under `plans\` are not active instructions or permission for product refactoring.

### Find/Replace dialog text limits

- `CB_LIMITTEXT` (`FNDRPL_BUFFER`) does not apply to `WM_SETTEXT`; bound text before calling `ComboBox_SetText*`, or an oversized value freezes the single-line combo edit (see the `bFindReplCopySelOrClip` block in `EditFindReplaceDlgProc`, `src\FindReplace.cpp`).
- `ComboBox_SetText*` fires `CBN_EDITCHANGE` synchronously; reset one-shot flags before calling it.
- `_FindInTarget` has an 8192-byte `chFind` buffer; a longer pattern makes `WideCharToMultiByte` fail (`len` = -1) and Scintilla reports "not found".

### Find/Replace dialog placement

- For live recreation, capture the old screen rectangle and restore against its monitor. [`SetDlgPos`](../../src/Dialogs.cpp#L6166) is for owner-relative settings and clamps to the owner's monitor; [`_RestoreFindReplaceDlgPosition`](../../src/FindReplace.cpp#L830) uses the old rectangle's monitor and fits the dialog again after any DPI resize.

### Dynamic string/path buffer lifetime

`StrgCreate(NULL)` can return a valid handle without allocating its text buffer; `StrgGet(h) == NULL` before initialization is normal, not proof of allocation failure. Initialize the fresh handle with `StrgReset(h, text)` and check its result (`> 0`) before using the text ([source](../../src/DynStrg.cpp#L243-L286): `StrgCreate`, `StrgReset`, `StrgGet`).

Never use a pointer returned by `Path_WriteAccessBuf()` / `StrgWriteAccessBuf()` after an operation that may reallocate or swap the same handle's buffer. Examples include `Path_CanonicalizeEx`, `Path_Swap` / `StrgSwap`, `Path_ExpandEnvStrings` / `ExpandEnvironmentStrgs`, `Path_Append` / `Path_Reset`, `StrgInsert` / `StrgReset`, and `Path_NormalizeEx` / `Path_AbsoluteFromApp` / `Path_RelativeToApp`.

- For read-only access afterward, use `Path_Get(h)` / `StrgGet(h)`.
- A `Paths.CurrentFile.c_str()` pointer has the same lifetime: Save As in `FileSave` and every successful `FileLoad` replace the string through `_SetCurrentFile`, so read it after saving or copy it first.
- For read-write access, reacquire with `Path_WriteAccessBuf(h, 0)` / `StrgWriteAccessBuf(h, 0)`. Size 0 does not grow an initialized buffer, but may allocate one for a lazy handle; check the returned pointer ([source](../../src/DynStrg.cpp#L515-L525)).
