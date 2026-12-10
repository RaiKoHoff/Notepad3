# Baseline exceptions

`RunGuiTests.ps1 -Baseline` runs each fixture on the current build and on the
`minipath.exe` in this folder and compares the checks by name, as described in
Notepad3's [baseline exceptions](../../../../test/test_gui/_baseline_exe/baseline.md).

One line per check: `- <fixture> | <check name> | <reason or fixing commit>`.

## Fixed in the current build
