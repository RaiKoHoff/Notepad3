# Pending GUI tests

Manual checks for C++ migration batches that the test runners do not cover. Tick an item when it passes; remove a batch's section once all of its items pass.

## One comparison rule per intent (continuation item 17)

- [ ] Autocomplete: words that differ only in case or start with non-letters are listed in ASCII upper-case byte order after the typed root, the list keeps the selection while typing, and no word appears twice.
- [ ] Sort Lines with umlauts, `ß`, mixed case and numbers: the standard and case-insensitive modes order as before; logical mode orders numbers by value and follows the selected Notepad3 language.
- [ ] Switch the UI language (for example German, then English): the lexer list (Select Scheme) and the encoding list are ordered linguistically and case-insensitively in that language.

## Standard `min`, `max` and `clamp` (continuation item 7)

- [ ] Start with a non-default `Notepad3.ini` (zoom, long-line limit, opacity, `FileCheckInterval`, `IMEInteraction`): the values load, and out-of-range entries are still clamped.
- [ ] Dialogs larger than the work area, and on a second monitor (Encoding, Find/Replace, Customize Schemes): placement is correct.
- [ ] Zoom in and out to the limits: the zoom tooltip is positioned correctly.
- [ ] Customize Schemes: alpha and stroke-width values beyond their range are clamped; the margin style can be edited.
- [ ] A theme can be selected from the theme menu.
- [ ] Edit commands: Go To Line beyond the end, Align, Pad with Spaces, Split Lines, Sort Lines, toggle line comments, brace highlighting.
- [ ] Mark all occurrences, and Find Next on a large file.
- [ ] A file with Vim or Emacs modelines opens with its settings applied; encoding detection works on large files.
