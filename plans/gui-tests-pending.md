# Pending GUI tests

Manual checks for C++ migration batches that the test runners do not cover. Tick an item when it passes; remove a batch's section once all of its items pass.

## Unchecked allocations: info box, settings path buffer, Sort Lines

- [ ] Message boxes with a system error text (save to a read-only folder, file locked by another process): text, layout and the "don't show again" check box are as before; resize the window across monitors with different DPI while one is open.
- [ ] Start with an INI that sets `WebTemplate1`, `FileDlgFilters` and the toolbar bitmaps: the values load.
- [x] Sort Lines on a selection, on the whole document (no selection) and on a rectangular selection with column sort, each with remove duplicates, unique-only and remove blank lines: results and the selection afterwards are as before.
- [x] Sort Lines on a UTF-8 document with invalid bytes (paste part of a binary file): no line is cut or replaced by another; the invalid bytes become U+FFFD.

## One comparison rule per intent (continuation item 17)

- [ ] Autocomplete: words that differ only in case or start with non-letters are listed in ASCII upper-case byte order after the typed root, the list keeps the selection while typing, and no word appears twice.
- [x] Sort Lines with umlauts, `ß`, mixed case and numbers: the standard and case-insensitive modes order as before; logical mode orders numbers by value and follows the selected Notepad3 language.
- [ ] Switch the UI language (for example German, then English): the lexer list (Select Scheme) and the encoding list are ordered linguistically and case-insensitively in that language.

## Standard `min`, `max` and `clamp` (continuation item 7)

- [x] Start with a non-default `Notepad3.ini` (zoom, long-line limit, opacity, `FileCheckInterval`, `IMEInteraction`): the values load, and out-of-range entries are still clamped.
- [ ] Dialogs larger than the work area, and on a second monitor (Encoding, Find/Replace, Customize Schemes): placement is correct.
- [ ] Zoom in and out to the limits: the zoom tooltip is positioned correctly.
- [ ] Customize Schemes: alpha and stroke-width values beyond their range are clamped; the margin style can be edited.
- [ ] A theme can be selected from the theme menu.
- [ ] Edit commands: Go To Line beyond the end, Align, Pad with Spaces, Split Lines, Sort Lines, toggle line comments, brace highlighting.
- [ ] Mark all occurrences, and Find Next on a large file.
- [ ] A file with Vim or Emacs modelines opens with its settings applied; encoding detection works on large files.

## Function-like macros, groups 1 and 2 (continuation item 6), and the item 3 constants

- [ ] Change the open file outside Notepad3 in each file-watching mode (message box, auto-reload, silent indicator), several times in quick succession: one prompt or reload per change, and no stuck state afterwards.
- [x] Delete and re-create the open file (atomic save from another editor): the document reloads.
- [ ] Color definitions in a document (`#RRGGBB`, `#AARRGGBB`) with each `ColorDefHotspot` mode (1 ARGB, 2 RGBA, 3 BGRA): the hover tip shows the right color, and Ctrl+click opens the color dialog with it.
- [ ] Customize Schemes: colors with and without alpha (`fore:#80FF0000`), dark mode on and off: styles, current-line highlight, caret and whitespace colors render as before.
- [x] Bookmarks: toggle, Next and Previous, clear all; change-history markers: Next and Previous.
- [x] An INI from an older version (`SettingsVersion` below 5) loads its zoom, long-line marker and file-watching settings as before.

## Scoped enumerations (continuation item 3)

- [x] File Change Notification dialog: each of the five modes is preselected correctly, saves, and survives a restart (`FileWatchingMode` in the INI keeps its number).
- [ ] Dark mode setting (auto, dark, light) switches, saves and survives a restart (`WinThemeDarkMode` in the INI keeps its number).
- [x] Folding: Toggle All Folds, Expand All, fold/expand at the caret, and the fold navigation keys (next/previous fold point, fold and expand the current one).
- [x] Line comments: add, remove and toggle on a selection.
- [ ] Resizable dialogs grow and shrink as before, including the ones that resize in one direction only and the two-pane ones.
- [ ] Full-screen mode on and off restores the window position.
- [ ] Customize Schemes: Select Font for the global default, the current lexer's default and a normal style; foreground and background colors apply.
- [ ] Find/Replace: the status bar reports found, not found and wrapped in both directions; typing a search text that has no match, and an invalid regex, shows the matching indication in the dialog.

## Win32 buffer helpers (continuation item 1)

- [ ] Run dialog: a command with `%ENVVAR%` runs; Browse opens the file dialog at the expanded command; a command of several hundred characters is read whole.
- [ ] Add to Favorites: the prefilled name, an edited name and a name with non-ASCII characters create the matching `.lnk`.
- [ ] Administration tool (`AdministrationTool.exe` in `[Settings2]`): a name on `PATH` starts it; a name not on `PATH` falls back to the program directory. Both start (fixture `admin-tool`), but `DialogAdminExe` (`src\Dialogs.cpp`) then always shows "No administration executable found / Check website?", also after a successful launch, and the program-directory fallback does not check that the file exists; open until that is decided.
- [x] Find/Replace: a selection with non-ASCII text in a UTF-8 and in an ANSI document fills the find box correctly; typed find and replace texts are used as typed.
- [ ] Open the file name at the caret, and Ctrl+click a file path, both with non-ASCII characters.
- [ ] Hover over a `file:///` URL with non-ASCII and `%20` characters: the tip names the file and its state.
- [ ] Web actions 1 and 2 with a `%ENVVAR%` in the template launch the expanded URL.
- [ ] Open a file in a folder path longer than 260 characters, and a file given by its 8.3 short name: the title shows the long name.

## Function-like macros, groups 3 and 4 (continuation item 6)

- [ ] Menus and toolbar: Word Wrap, Pin on Top, zoom in/out/reset and Toggle View show the right checked and enabled state; View > Mark Occurrences, Highlight Current Line, Change History and Color Definition Hotspots submenus are checked by position as before.
- [ ] View > Dark Mode toggles and survives a restart; the print color mode default follows it on a fresh INI.
- [ ] Context menus: right-click in the text, the margin, the menu bar and the tray icon, and Shift+F10 (no mouse position): each menu opens at the right place.
- [ ] Find/Replace: Find Next and Find Previous (F3, Shift+F3, Ctrl+F3), then close the dialog: the selection and scroll position stay where the search left them; Replace with wrap-around asks once and continues.
- [x] Toggle line comment and stream comment in C++, VB, Python, Batch, HTML with embedded PHP and JavaScript, and XML: the comment strings are the language's.
- [x] Column Wrap (Ctrl+Shift+W) on text with tabs, punctuation and several line breaks: the result is the same as before.
- [x] Open a file with a forced encoding (`/e`), a UTF-8 file with signature and a `.nfo` file with `LoadNFOasOEM`: each loads in the expected encoding.
- [ ] An error message (for example saving to a folder without write access) shows no "do not show again" checkbox.

## `[[nodiscard]]` for PathLib and result types (continuation items 8 and 9)

- [ ] Start without an INI next to Notepad3.exe and with an INI in `%APPDATA%\Rizonesoft\Notepad3`: the found INI loads; with none, Save Settings creates `Notepad3.ini` next to the executable.
- [x] A read-only INI: Save Settings asks to override, saves, and the file is read-only again afterwards.
- [x] Open a `.lnk` file: the link target loads.
- [ ] Ctrl+click or "Open file at caret" on a file path, a folder path and a non-existing name: the file opens, the folder behaves as before, the missing name beeps.
- [ ] File > New Window with a selected folder path and with a selected `file.txt:12`: the folder opens without a line jump; the file opens at line 12.
- [ ] Settings with `%CSIDL:MYDOCUMENTS%`-relative paths (themes, favorites) stay relative after a save.

## `std::atomic` worker state (continuation item 2)

- [ ] Edit the open file in another program with file watching on (both "notify" and "auto-reload" modes): Notepad3 notices the change; closing the file or switching files while a change is pending neither crashes nor reports a stale change.
- [ ] Open the Recent Files dialog and Favorites with many entries and close them while icons are still loading: the icons fill in, closing early does not crash.

## MiniPath phase M1: idioms, `bool`, `enum class` (continuation item 15)

- [ ] Build MiniPath Win32 and x64 (linked) and start each: the window, toolbar, drive box and status bar appear as before; the language follows the configured one.
- [ ] Options dialog: toggle several check boxes (single click, track select, full-row select, recycle bin, confirm delete, always on top, transparent mode, minimize to tray), close, restart: the settings persist; the INI holds only values that differ from the defaults.
- [ ] Target application dialog: switch between "always run", "send drop message" and "DDE", and toggle "launch target"; reopen the dialog and restart: the selection persists; the context menu's "Open with ..." entry shows the target name.
- [ ] Filter dialog: set a filter, a negative filter and the default/custom colors; the list filters and colors entries; the toolbar filter button and "Show all" menu state follow.
- [ ] Menus: enabled and checked states of the View and File menus follow the selection (for example Quick View only with a file selected); hovering a menu item shows its help text in the status bar, and the bar returns to normal afterwards.
- [ ] Directory list: sort by name, size, type and date, reverse order; hidden files fade (unless `NoFadeHidden`); history back and forward; delete the last item in a folder: the focus moves to the new last item; Page Down at the end of a long folder.
- [ ] Transparent mode with a lower focus-lost opacity: the window uses the lower of the two when it loses focus.
- [ ] Move the saved window position off-screen in the INI and start: the window snaps into the work area with a width no larger than its height.
- [ ] `ToolbarLook=5` (and `-1`) in the INI's `[Settings2]`: the toolbar uses look 2 (and 0).
- [ ] Open With dialog, Copy/Move, rename, new directory, Quick View, drag a file out of the list, minimize to the tray and restore: unchanged.

## MiniPath phases M2, M3 and M6: ordinal comparisons, launches, INI guards, DLL hardening (continuation item 15)

- [ ] Linked build Win32 and x64: `dumpbin /loadconfig minipath.exe` shows the dependent load flag 0x800, as for `Notepad3.exe`.
- [ ] Language: with `PreferredLanguageLocaleName` set to an installed language DLL (for example `de-DE`), MiniPath starts in that language; with an unknown locale it shows the "not available" warning once and falls back to English.
- [ ] Quick View with a file whose name has blanks, on a volume without 8.3 names (or with 8.3 creation disabled), and through a `.lnk` to such a file: the viewer receives the whole quoted name.
- [ ] Open With: open a file with blanks in its name (and a `.lnk` to it) with a program from the Open With list: the program receives the whole quoted name.
- [ ] Filter: "*.*" and an empty filter show all files; a typed filter that matches a stored filter (any case) checks that menu entry, also for the negative form ("-" prefix); the toolbar filter button and file count text follow.
- [ ] Settings: change and restore Quick View path/parameters, toolbar buttons and the Open With directory: the INI holds only values that differ from the defaults; an INI path of `*?` still asks for the INI location.
- [ ] Toolbar labels: `[Toolbar Labels]` entries with text and with `(none)` (any case) show or hide the labels as before.
- [ ] Parent directory: `..` at a drive root and in a subfolder, `.` in the address/run field: behave as before.
- [ ] Second instance and target application: starting MiniPath again activates the running window; with a target application window class set, MiniPath snaps to and sends files to it.
- [ ] INI cache: change options, filters, history and MRU (Copy/Move list), target application settings, close and restart: everything persists; read-only INI: MiniPath does not crash.

## MiniPath phase M4: shared PathLib, path comparisons (continuation item 15)

- [ ] Linked build of Notepad3 and MiniPath, Win32 and x64: both link (MiniPath links `PathLib.cpp`).
- [ ] Favorites: in Options, re-enter the favorites directory with different case or a trailing blank: the "use Notepad3's favorites" setting stays; a different directory clears it.
- [ ] Copy/Move: copy a file twice to the same destination typed in different case: the destination list holds one entry.
- [ ] History: navigate into a folder, then to the same folder typed in different case: Back does not stop at a duplicate.
- [ ] Select item: after renaming or creating a file in the current folder (and in a folder with an 8.3 short name), MiniPath selects that file.

## MiniPath long-path phase 2: globals and settings as `std::wstring` (continuation item 15)

- [ ] Linked build of MiniPath, Win32 and x64; start each with an existing `minipath.ini`: favorites, Open With directory, Quick View viewer, toolbar bitmaps, filter and target application load as before.
- [ ] Quick View: in Options set a viewer with parameters (for example `"C:\Tools\viewer.exe" -x`), save settings, restart: both survive, and the INI holds `Quikview.exe=` and `QuikviewParams=` separately; clearing the parameters keeps the viewer. Quick View (F3 equivalent) opens the selected file in it.
- [ ] Saved paths: with MiniPath on a drive other than Program Files, saved favorites and Open With directories are application-relative (`fav\`), on the Program Files drive absolute; both load back.
- [ ] INI discovery: start with `/f` and a relative, an absolute and a directory INI path, and with a redirect (`[minipath] minipath.ini=...`) in the INI: MiniPath uses the expected file (Ctrl+F12 or "Open INI file" opens it); Save Settings works without an INI (creates the second candidate).
- [ ] Launch target: open a file with the configured target (Notepad3), a file with blanks in its name, and, in "launch" mode without target, a `.lnk` to a file: the link's target opens.
- [ ] Find target window dialog and the target dialog's Browse: the picked program appears quoted and application-relative where possible.
- [ ] Open With: "Browse" for the directory updates the list; the language DLL still loads (MiniPath in another language).

## Conversion range check and UTF-16 load buffer (continuation item 10)

- [ ] Linked build of Notepad3, Win32 and x64.
- [ ] Tabs to Spaces, Spaces to Tabs (with and without "indenting whitespace only") and Wrap to Column on a selection and, for Wrap, without one: results and selection as before; Undo restores the text.
- [ ] Align (left, right, center, justify) on a few lines: results as before.
- [ ] Change Encoding (for example UTF-8 to ANSI and to a code page such as 1251) with non-ASCII text: converts as before.
- [ ] Load a UTF-16 LE and BE file (with and without BOM, and a BOM-only file), an invalid-UTF-8 file (ANSI fallback), a binary file and a file in an 8-bit code page: each loads as before.
- [ ] Optional, needs about 1 GB of free memory: an ANSI (code page, not UTF-8) or UTF-16 file of about 750 MB loads instead of failing with an error.

## Last unchecked `AllocMem` results (migration-plan open point)

- [ ] Linked build of Notepad3, Win32 and x64.
- [ ] Edit > Swap (Ctrl+K) with a selection and with an empty selection: text and clipboard swap as before; Undo restores the text.
- [ ] With auto-close quotes and brackets on, select a word (and a selection longer than 200 characters) and type `"`, `(`, `[`, `{`: the selection is enclosed as before.

## Sort Lines keeps invalid UTF-8 (migration-plan open point)

- [ ] Linked build of Notepad3, Win32 and x64.
- [ ] Sort lines ascending, descending, with column sort and logical order, on non-ASCII text: results as before; Undo restores the original order.
- [ ] Unverified how to reach: a document holding invalid UTF-8 bytes (the UTF-8 load falls back to ANSI for invalid input, even when forced; a candidate is a file loaded without conversion under the system "UTF-8 for worldwide language support" code page). If one is found: after sorting, the bytes stay (Save, compare in a hex view).
- [ ] Sort Lines with "remove duplicates", "unique only" and "merge duplicates", with blank-line removal, and on a rectangular selection: results as before.

## Manual remainders of the automated GUI tests (`test\test_gui`)

The parts the fixtures report as `MANUAL`; their automated checks pass or are listed under "Known failures" in `test\test_gui\README.md`. Start Notepad3 from a fixture's run folder (`test\test_tmp\gui\<timestamp>\<fixture>\`, it holds the exe and the fixture's files) with `Notepad3.exe /f settings.ini <file>`, or without `/f` where the fixture ships `Notepad3.ini`. Remove an item's line from the fixture's `Manual(...)` call when the check becomes automated.

- [ ] `autocomplete-order`: move the list selection to `alphabet` and type `h`: the selection stays and does not jump.
- [ ] `colordef-hotspot`: hover over `#112233` and `#80112233` in each `ColorDefHotspot` mode: the tip shows the color (with alpha) and readable text.
- [ ] `context-menus`: real right-click on text, margin, menu bar and status bar, and Shift+F10: each menu opens at the right place; the tray icon menu (Minimize to Tray) opens at the cursor; repeat a right-click on a second monitor with another scaling.
- [ ] `csidl-relative-paths`: a theme or toolbar bitmap path under Documents is saved starting with `%CSIDL:MYDOCUMENTS%`.
- [ ] `customize-schemes-clamp`: Mark Occurrences with `alpha:300` renders opaque; a caret with `alpha:5` stays faintly visible.
- [ ] `customize-schemes-font`: the preview and the editor show the chosen font and colors, also in dark mode.
- [ ] `dark-mode-setting`, `dark-mode-print-default`: title bar, menus, toolbar, status bar, editor and dialogs follow dark and light mode.
- [ ] `dialog-placement`: on a second monitor (other DPI, negative coordinates), Encoding, Find/Replace and Customize Schemes open on that monitor, inside its work area.
- [ ] `edit-commands`: with the caret next to `( ) [ ] { }` in a C++ file the matching brace highlights; an unmatched one shows the bad-brace style.
- [ ] `favorites-names`: File > Favorites lists the three links, and they open the file.
- [ ] `find-next-prev-close`: F3 through matches far apart scrolls each into view; closing the dialog does not jump back.
- [ ] `find-statusbar`: a text without match, then an invalid regex (regex on): the find box shows the no-match and error coloring.
- [ ] `folding-commands`: clicking the fold margin markers works; the +/- symbols and folded lines render correctly.
- [ ] `fullscreen-restore`: F11 by hand shows no flicker or leftover frame, also on a second monitor.
- [ ] `ini-webtemplate-filters`: with real `BitmapDefault`/`BitmapHot`/`BitmapDisabled` bitmaps, the toolbar shows those images in normal, hot and disabled state.
- [ ] `lexer-encoding-list-language`: in a non-Latin language (ja-JP, ru-RU) both lists look ordered to a native reader.
- [ ] `menu-toolbar-states`: check marks and greyed items in View and on the toolbar render as their states.
- [ ] `msgbox-system-error`: move the locked-file box to a monitor with another DPI: its layout holds; saving into a read-only folder shows the elevation question (or, elevated, the "Access is denied." error) as before.
- [ ] `new-window-folder-line`: the new window's Open dialog starts in the selected folder.
- [ ] `open-at-caret-kinds`: a missing name beeps; Ctrl+click on a `file:///` link opens a file with its program and a folder in Explorer.
- [ ] `open-at-caret-nonascii`: hovering a non-ASCII link underlines the whole path including the `:line` suffix.
- [ ] `recent-favorites-icons`: the Recent Files and Favorites dialogs show each entry with its file-type icon.
- [ ] `resizable-dialogs`: resizing each dialog by hand, no control overlaps or is clipped; in dialogs with two lists both share the extra height.
- [ ] `run-dialog`: Browse with a command in another folder: the file dialog opens in that folder, and a picked file replaces the command, keeping its arguments.
- [ ] `theme-menu`: Settings > Themes shows the theme names with the radio mark on the selected one; the editor colors match the theme.
- [ ] `zoom-tooltip-limits`: at both limits the tip reads "Zoom: 1000%" / "Zoom: 10%" and is readable; repeat on a second monitor.
