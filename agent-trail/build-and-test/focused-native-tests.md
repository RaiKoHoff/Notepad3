# Focused Native Tests

When to read: Selecting and running native regression runners

Run commands from the repository root; discover Visual C++ build tools as described in [Windows build and test](windows-build-and-test.md). Stop on missing prerequisites. Do not clean existing user outputs or run GUI tests on a shared desktop without approval.

```powershell
pwsh -NoProfile -File test\test_files\encoding\TestEncodingDetection.ps1
$tests = 'test\test_harness'
pwsh -NoProfile -File "$tests\TestOpenDialogDirectory.ps1"
pwsh -NoProfile -File "$tests\TestCreateDirectory.ps1"
pwsh -NoProfile -File "$tests\TestDlapi.ps1" -Windowless -Architecture x64
pwsh -NoProfile -File "$tests\TestLexerDialogSorting.ps1"
pwsh -NoProfile -File "$tests\TestZoomTooltipPosition.ps1"
pwsh -NoProfile -File "$tests\TestWebTemplates.ps1"
# Run all local module tests, or choose an individual runner and architecture.
pwsh -NoProfile -File "$tests\RunModuleTests.ps1"
pwsh -NoProfile -File "$tests\TestTinyExpr.ps1" -Architecture x64
pwsh -NoProfile -File Build\scripts\Test-Docs.ps1
```

For a bounded change, skip `RunModuleTests.ps1`: search `test\test_harness` for the changed signatures, headers and source text, and run the matching runners. Search for the old text too: a `$source.Contains('…')` marker silently disables its test group when that text changes. Keep `(` out of a marker written inside a double-quoted string: `"… $([int]$source.Contains('Name('))"` is a PowerShell ParserError, while the same marker without the bracket parses.

In fault-injection runners, arm `failNewAt` only around the code under test: build fixtures before arming (or make them `static`), and disarm before the wrapper copies results or calls allocating fakes. Otherwise the injected `std::bad_alloc` lands outside the code under test, and the runner exits with 0xC0000409 without printing a failure line. To locate such a crash, rebuild the test with `/Zi` and `/link /DEBUG`, then run `cdb -g -c "kp; q"`. Examples in `test\test_harness\TestRunDialog.cpp`: the `static const` fixtures in `TestGrepLaunch`, and `grepFailNewAt`, which arms an exhaustive loop only around the extracted grepWin block.

The local module runners build in unique directories under ignored `test\test_tmp` and remove their generated files afterwards. The lexer-sorting (`src\Styles.cpp`), zoom call-tip (`src\Notepad3.cpp`) and WebTemplate (`src\Notepad3.cpp`, linking `src\DynStrg.cpp`) runners extract functions into those temporary harnesses. The lexer-sorting, zoom call-tip and Dlapi runners create hidden Win32 windows; obtain approval before running any of them or the aggregate module runner on a shared desktop. Native CI runs neither these nor the other `test\test_harness` runners.

When renaming source files, update filename-based extraction runners and, for tests in CI, `.github\workflows\native-tests.yml` path filters so tests and CI triggers follow the new paths.

Per-runner coverage and its limits: [Native test coverage](native-test-coverage.md).
