# MiniPath: Long Path Support

## Goal

MiniPath, Notepad3's companion file browser (`Ctrl+M`), handles paths only up to `MAX_PATH` (260 characters). Migrate its path storage and path operations to dynamic strings and long-path-aware calls, then re-enable `longPathAware` in `minipath\res\MiniPath.exe.manifest`, where a comment records why it is off.

## Current state

- **Storage:** fixed `WCHAR[MAX_PATH]` buffers throughout. `MAX_PATH` appears in `minipath.cpp` (46), `Dialogs.cpp` (57), `Helpers.cpp` (27), `Config.cpp` (23), `Dlapi.cpp` (12), `minipath.h` (8) and `Dlapi.h` (2).
  - Globals in `minipath.cpp`: `g_wchIniFile`, `g_wchIniFile2`, `g_wchNP3IniFile`, `szTargetApplication`, `szTargetApplicationParams`, `szTargetApplicationWndClass`.
  - `SETTINGS_T` in `minipath.h` (both the `Settings` and `Defaults` instances): `szCurDir`, `szQuickview`, `szQuickviewParams`, `tchFavoritesDir`, `tchOpenWithDir` and the three toolbar bitmap paths.
  - `DLITEM` in `Dlapi.h`: `szFileName` and `szDisplayName`.
- **String handling:** about 40 `lstrcpy` and 10 `lstrcat` calls in `minipath.cpp`, most of them on path buffers, plus unbounded copies in `Dlapi.cpp`.
- **Path operations:** MAX_PATH-bound shlwapi helpers (`PathAppend`, `PathRemoveFileSpec`, `PathCanonicalize`, `PathRelativePathTo`, `PathQuoteSpaces`, `PathFindFileName`, `PathIsRelative`, `PathIsDirectory`) and fixed-size Win32 calls (`GetModuleFileName`, `GetCurrentDirectory`, `SetCurrentDirectory`, `ExpandEnvironmentStrings`, `SearchPath`, `GetShortPathName`, `GetLongPathName`, `GetFileAttributes`).
- **Shell calls with path limits:** `SHFileOperation` (`minipath.cpp`, `Dialogs.cpp`), `SHGetPathFromIDListW` (`Dlapi.cpp`, `Helpers.cpp`), the deprecated `SHGetSpecialFolderLocation` (`Dlapi.cpp`, `Helpers.cpp`), `IShellLinkW::GetPath`/`SetPath` and `IPersistFile::Load` (`Helpers.cpp`), `IShellFolder::ParseDisplayName` (`Dlapi.cpp`), `DragQueryFile` (`minipath.cpp`) and `ShellExecute`.
- **Length-independent sources, fixed-size callers:** the file and folder dialogs use `IFileOpenDialog`/`IFileSaveDialog` and known folders come from `SHGetKnownFolderPath`, both returning allocated strings, but their callers copy the result into `MAX_PATH` buffers (for example the folder browser in `Dialogs.cpp`).
- **No PathLib:** `minipath\minipath.vcxproj` builds only MiniPath's own sources plus DarkMode and SimpleIni.

## Model in Notepad3

- Paths are `std::wstring`. [`src\PathLib.h`](../../src/PathLib.h) provides the text-based path API (`Path_*Text` and the `*Path` Win32 wrappers that add the long-path prefix through `_CallWithLongPath`); [PathLib](../../agent-trail/domain/pathlib.md) documents its contracts.
- Notepad3's `DLITEM` takes caller-owned `wchar_t*` buffers sized `PATHLONG_MAX_CCH` (`src\Dlapi.h`) instead of embedded arrays.
- Win32 calls that fill a buffer follow resize, call, and reconcile to the returned length, with insufficient-buffer retries; text parameters follow the [NULL/empty rule](../../agent-trail/architecture/codebase-and-conventions.md#coding-conventions).

## Decisions before implementation

1. **Share PathLib or not.** Linking `src\PathLib.cpp` into MiniPath gives the tested long-path layer, but PathLib reads Notepad3's `Settings.ResolveToUNCPaths` (`src\PathLib.cpp`, in the real-path normalization) and includes Notepad3's `Dialogs.h`, while MiniPath has its own `SETTINGS_T`. Options: pass that setting as a parameter (changes a Notepad3 interface and its harnesses), give MiniPath a link-level definition, or write MiniPath-local helpers on the same rules (a second implementation to keep in step). Recommendation: decouple PathLib from `Settings` and share it.
2. **Replacements for MAX_PATH-bound Shell calls:**
   - `SHGetPathFromIDListW` requires a `MAX_PATH` buffer; `SHGetPathFromIDListEx` takes a length.
   - `SHGetSpecialFolderLocation` becomes `SHGetKnownFolderIDList` or `SHGetKnownFolderPath`.
   - `SHFileOperation` against `IFileOperation`.
   - Unverified: whether `SHFileOperation` and `IShellFolder::ParseDisplayName` accept paths over `MAX_PATH`. Verify with a probe on a long directory before choosing.
3. **Setting values over `MAX_PATH`.** The INI and the settings dialogs (edit limits, `EM_LIMITTEXT`) cap lengths at `MAX_PATH`; decide the new limit, usually `PATHLONG_MAX_CCH`.

## Phases

Each phase builds both architectures and needs the user's linked build and manual check of the affected MiniPath features.

1. **Infrastructure:** carry out decision 1 and make PathLib (or the local helpers) available to MiniPath.
2. **Globals and settings:** move the INI paths, the target application values and the `SETTINGS_T` path members to `std::wstring`, with their INI load and save.
3. **Directory list:** move `DLITEM` to caller-owned buffers as in Notepad3, and the `DirList_*` and `DriveBox_*` paths with it.
4. **Local buffers and copies:** replace the fixed local buffers and the `lstrcpy`/`lstrcat` chains function by function, together with the shlwapi helpers they feed.
5. **Shell calls:** apply decision 2.
6. **Manifest and runtime check:** re-enable `longPathAware`; check directories, the INI file, copy, move, rename, delete, Open With, Quickview, drag and drop and links with paths over 260 characters, and existing INI files.

## Tests

No harness covers MiniPath today; `test\test_harness\TestRunDialog.cpp` covers only Notepad3's Run dialog. Add characterization harnesses for the pure path and INI functions before changing them, following [Focused native tests](../../agent-trail/build-and-test/focused-native-tests.md). Shell and GUI behavior need the manual check in phase 6.
