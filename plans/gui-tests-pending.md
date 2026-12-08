# Pending GUI tests

Manual checks for C++ migration batches that the test runners do not cover. Tick an item when it passes; remove a batch's section once all of its items pass.

## Standard `min`, `max` and `clamp` (continuation item 7)

- [ ] Start with a non-default `Notepad3.ini` (zoom, long-line limit, opacity, `FileCheckInterval`, `IMEInteraction`): the values load, and out-of-range entries are still clamped.
- [ ] Dialogs larger than the work area, and on a second monitor (Encoding, Find/Replace, Customize Schemes): placement is correct.
- [ ] Zoom in and out to the limits: the zoom tooltip is positioned correctly.
- [ ] Customize Schemes: alpha and stroke-width values beyond their range are clamped; the margin style can be edited.
- [ ] A theme can be selected from the theme menu.
- [ ] Edit commands: Go To Line beyond the end, Align, Pad with Spaces, Split Lines, Sort Lines, toggle line comments, brace highlighting.
- [ ] Mark all occurrences, and Find Next on a large file.
- [ ] A file with Vim or Emacs modelines opens with its settings applied; encoding detection works on large files.
