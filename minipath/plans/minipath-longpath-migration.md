# MiniPath: Long Path Support

## Goal

MiniPath, Notepad3's companion file browser (`Ctrl+M`), handles paths only up to `MAX_PATH` (260 characters). Migrate its path storage and path operations to dynamic strings and long-path-aware calls, then re-enable `longPathAware` in `minipath\res\MiniPath.exe.manifest`, where a comment records why it is off.

## Current state

- **Storage:** the INI file paths, the target application values, the `SETTINGS_T` paths and the `DLITEM` names (`szFileName`, `szDisplayName` in `Dlapi.h`) are `std::wstring`; local buffers are fixed `WCHAR[MAX_PATH]` arrays. `MAX_PATH` appears in `Dlapi.cpp` (10), `minipath.cpp` (8), `Helpers.cpp` (7), `Dialogs.cpp` (4) and `Config.cpp` (2); in `minipath.cpp`, `Helpers.cpp` and `Dialogs.cpp` it is the start capacity of `ReadRequiredSizeText`, a bounded value, a Shell call's buffer or a comment.
- **String handling:** copies into the path buffers are `StringCch*` calls bounded by the fixed buffer sizes, so a longer path is truncated or rejected, not overrun.
- **Path operations:** MAX_PATH-bound shlwapi helpers (`PathAppend`, `PathRemoveFileSpec`, `PathCanonicalize`, `PathRelativePathTo`, `PathQuoteSpaces`, `PathFindFileName`, `PathIsRelative`, `PathIsDirectory`) and fixed-size Win32 calls (`GetModuleFileName`, `GetCurrentDirectory`, `SetCurrentDirectory`, `ExpandEnvironmentStrings`, `SearchPath`, `GetShortPathName`, `GetLongPathName`, `GetFileAttributes`).
- **Shell calls with path limits:** `SHFileOperation` (`minipath.cpp`, `Dialogs.cpp`), `SHGetPathFromIDListW` (`Dlapi.cpp`, `Helpers.cpp`), the deprecated `SHGetSpecialFolderLocation` (`Dlapi.cpp`, `Helpers.cpp`), `IShellLinkW::GetPath`/`SetPath` and `IPersistFile::Load` (`Helpers.cpp`), `IShellFolder::ParseDisplayName` (`Dlapi.cpp`), `DragQueryFile` (`minipath.cpp`) and `ShellExecute`.
- **Length-independent sources, fixed-size callers:** the file and folder dialogs use `IFileOpenDialog`/`IFileSaveDialog` and known folders come from `SHGetKnownFolderPath`, both returning allocated strings, but their callers copy the result into `MAX_PATH` buffers (for example the folder browser in `Dialogs.cpp`).

## Model in Notepad3

- Paths are `std::wstring`. [`src\PathLib.h`](../../src/PathLib.h) provides the text-based path API (`Path_*Text` and the `*Path` Win32 wrappers that add the long-path prefix through `_CallWithLongPath`); [PathLib](../../agent-trail/domain/pathlib.md) documents its contracts.
- Notepad3's `DLITEM` takes caller-owned `wchar_t*` buffers sized `PATHLONG_MAX_CCH` (`src\Dlapi.h`) instead of embedded arrays.
- Win32 calls that fill a buffer follow resize, call, and reconcile to the returned length, with insufficient-buffer retries; text parameters follow the [NULL/empty rule](../../agent-trail/architecture/codebase-and-conventions.md#coding-conventions).

## Decisions before implementation

1. **Share PathLib or not.** Linking `src\PathLib.cpp` into MiniPath gives the tested long-path layer. What it needs from Notepad3's headers, and the recommendation to share it, are in the [MiniPath C++ migration](../../plans/cpp-migration-minipath.md#pathlib-sharing) plan.
2. **Replacements for MAX_PATH-bound Shell calls:**
   - `SHGetPathFromIDListW` requires a `MAX_PATH` buffer; `SHGetPathFromIDListEx` takes a length.
   - `SHGetSpecialFolderLocation` becomes `SHGetKnownFolderIDList` or `SHGetKnownFolderPath`.
   - `SHFileOperation` against `IFileOperation`.
   - Unverified: whether `SHFileOperation` and `IShellFolder::ParseDisplayName` accept paths over `MAX_PATH`. Verify with a probe on a long directory before choosing.
3. **Setting values over `MAX_PATH`:** decided. INI reads into the `std::wstring` values take up to `PATHLONG_MAX_CCH - 1` characters; the dialogs' path and command fields take `PATHLONG_MAX_CCH - 1` characters and are read whole into `std::wstring`.

## Phases

Each phase builds both architectures and needs the user's linked build and manual check of the affected MiniPath features.

1. **Infrastructure:** carry out decision 1 and make PathLib (or the local helpers) available to MiniPath.
2. **Globals and settings:** done. The INI paths, the target application values and the `SETTINGS_T` path members are `std::wstring`; INI discovery, `LoadSettings`/`SaveSettings` and the launches use PathLib's `Path_AbsoluteFromAppText`/`Path_RelativeToAppText`, which replaced MiniPath's own pair. Calls that still fill a `MAX_PATH` buffer (`GetDirectory`, `GetDefaultFavoritesDir`, `DirList_GetLongPathName`, the settings dialogs) copy through a local buffer until phases 3 to 5.
3. **Directory list:** done. `DLITEM` owns `std::wstring` names (Notepad3's caller-owned buffers would need two `PATHLONG_MAX_CCH` buffers at each of its callers); `DirList_GetItem` reads the whole name and returns -1 when the file name fails, as in Notepad3. `DirList_GetLongPathName` and `DriveBox_GetSelDrive` return `std::wstring`; `DirList_GetLongPathName` still reads through `SHGetPathFromIDList` until phase 5. Callers copy the names into their `MAX_PATH` buffers until phase 4.
4. **Local buffers and copies:** replace the fixed local buffers and the `lstrcpy`/`lstrcat` chains function by function, together with the shlwapi helpers they feed. `Helpers.cpp` is done: `PathGetLnkPath` (through PathLib's `Path_GetLnkPathText`, expanding variables), `PathIsLnkToDirectory` and `ExeNameFromWnd` return `std::wstring`, `SetWindowPathTitle` builds the title as one, `ExtractFirstArgument` has only its `std::wstring` form and PathLib's `Path_AppendQuotedSpaces` replaced `QuotateFilenameStr`; `PathCreateLnk` keeps `SHGetNewLinkInfo`'s `MAX_PATH` buffer until phase 5. `minipath.cpp` is done: launches, Quick View, the save dialogs, the new window's command line, Go to Target, `DisplayPath`/`DisplayLnkFile`, the history buttons and the command-line path and filter (`lpPathArg`, `lpFilterArg`) use `std::wstring`; PathLib's `Path_ExpandEnvironment` replaced `ExpandEnvironmentStringsEx`, and `SearchPathEx` and `History_Back`/`History_Forward` return `std::wstring`. Its remaining `MAX_PATH` buffers hold a bounded value (a file name for the menu label, status text, the Windows directory), or feed a Shell call (`DragQueryFile`). `Dialogs.cpp` is done: `GetDirectory` and `NewDirDlg` return `std::wstring`, the unused `GetDirectory2` is gone, dialog text is read whole, the `SHFileOperation` lists of Rename, Copy/Move and Open With are `std::wstring` with the second NUL, and `GetDefaultFavoritesDir` returns `std::wstring` through `SHGetKnownFolderPath`.
5. **Shell calls:** apply decision 2.
6. **Manifest and runtime check:** re-enable `longPathAware`; check directories, the INI file, copy, move, rename, delete, Open With, Quickview, drag and drop and links with paths over 260 characters, and existing INI files.

## Tests

`test\test_harness\TestMiniPath.ps1` characterizes `Helpers.cpp` and `Config.cpp` (string helpers, history, MRU, INI access and discovery, settings round trip) with faked module and known-folder paths, also for PathLib; a phase that changes their results updates its checks. `TestPathLib` covers PathLib's application-relative functions. Code in `minipath.cpp`, `Dlapi.cpp` and `Dialogs.cpp` has no harness; `minipath\test\test_gui` drives the built MiniPath through INI discovery, settings, launches, navigation and file operations. Paths over 260 characters need the manual check in phase 6.
