# Focused Native Tests

When to read: Selecting and running native regression runners

Run commands from the repository root; discover Visual C++ build tools as described in [Windows build and test](windows-build-and-test.md). Stop on missing prerequisites. Do not clean existing user outputs or run GUI tests on a shared desktop without approval.

```powershell
$tests = 'test\test_harness'
$regression = 'test\test_regression'
pwsh -NoProfile -File "$regression\TestEncodingDetection.ps1" -Architecture x64
pwsh -NoProfile -File "$regression\TestOpenDialogDirectory.ps1"
pwsh -NoProfile -File "$regression\TestCreateDirectory.ps1"
pwsh -NoProfile -File "$tests\TestDlapi.ps1" -Windowless -Architecture x64
pwsh -NoProfile -File "$regression\TestLexerDialogSorting.ps1"
pwsh -NoProfile -File "$regression\TestZoomTooltipPosition.ps1"
pwsh -NoProfile -File "$tests\TestWebTemplates.ps1"
# Run selected runners or suites in parallel; see test\README.md for the options.
pwsh -NoProfile -File test\RunTests.ps1 -Tests TestPathLib,TestNotepad3 -Architecture x86,x64
# Before a string or buffer change is done, rerun its runners with AddressSanitizer: it catches reads past a terminator that a plain build passes.
pwsh -NoProfile -File test\RunTests.ps1 -Tests TestPathLib,TestNotepad3 -Architecture x86,x64 -Sanitize
# Run all tests of a folder sequentially, or choose an individual runner and architecture.
pwsh -NoProfile -File "$tests\RunModuleTests.ps1"
pwsh -NoProfile -File "$regression\RunRegressionTests.ps1"
pwsh -NoProfile -File "$regression\TestTinyExpr.ps1" -Architecture x64
pwsh -NoProfile -File Build\scripts\Test-Docs.ps1
```

For a bounded change, skip the aggregate runners: search `test\test_harness` and `test\test_regression` for the changed signatures, headers and source text, and run the matching runners. Search for the old text too: a runner throws when a `$source.Contains('…')` marker or an extraction anchor no longer matches, so update it with the source. Keep `(` out of a marker written inside a double-quoted string: `"… $([int]$source.Contains('Name('))"` is a PowerShell ParserError, while the same marker without the bracket parses. Harnesses that compile a whole production file fail to link when that file calls a further PathLib function: add its stub or redirect to `test\test_harness\TestHelpersFaults.h` (forced include for `Helpers.cpp`), `test\test_harness\TestMuiLanguageIni.cpp` or `test\test_regression\TestCreateDirectory.cpp`.

In fault-injection runners, arm `failNewAt` only around the code under test: build fixtures before arming (or make them `static`), and disarm before the wrapper copies results or calls allocating fakes. Otherwise the injected `std::bad_alloc` lands outside the code under test, or in code whose handler was removed under the fatal out-of-memory policy, and the runner exits with 0xC0000409 without printing a failure line. To locate such a crash, rebuild the test with `/Zi` and `/link /DEBUG`, then run `cdb -g -c "kp; q"`. Examples in `test\test_harness\TestRunDialog.cpp`: the `static const` fixtures in `TestGrepLaunch`, and `grepFailNewAt`, which arms an exhaustive loop only around the extracted grepWin block.

Each local runner builds in its own GUID directory under ignored `test\test_tmp` and removes its generated files afterwards; `test\RunTests.ps1` runs runners concurrently on that basis, so a new runner must not share build or output paths. The lexer-sorting, zoom call-tip and Dlapi runners create hidden Win32 windows; obtain approval before running any of them or an aggregate runner on a shared desktop. `test\RunTests.ps1` skips the first two and runs Dlapi with `-Windowless` unless `-IncludeWindowTests` is passed. CI runs none of the `test\test_harness` or `test\test_regression` runners.

Extraction runners locate functions and source files by text: renaming either requires updating the runner.

Per-runner coverage and its limits: [Native test coverage](native-test-coverage.md).
