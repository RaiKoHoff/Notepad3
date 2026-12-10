param(
    [string[]]$Tests,
    [string]$Binary = (Join-Path $PSScriptRoot '..\..\bin\Release_x64_v145\Notepad3.exe'),
    [switch]$Baseline,
    [int]$TimeoutSec = 90,
    [string]$Ahk
)

$ErrorActionPreference = 'Stop'
$Tests = @($Tests | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })

if (!$Ahk) {
    $Ahk = @("$env:ProgramFiles\AutoHotkey\v2\AutoHotkey64.exe", "$env:ProgramFiles\AutoHotkey\AutoHotkey64.exe", "$env:ProgramFiles\AutoHotkey\AutoHotkey.exe") |
        Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (!$Ahk -or !(Test-Path -LiteralPath $Ahk)) { throw 'AutoHotkey v2 not found; pass -Ahk <path to AutoHotkey64.exe>.' }
$Binary = (Resolve-Path -LiteralPath $Binary).Path
$baselineDir = Join-Path $PSScriptRoot '_baseline_exe'
$baselineExe = Join-Path $baselineDir 'Notepad3.exe'
if ($Baseline -and !(Test-Path -LiteralPath $baselineExe)) { throw "-Baseline needs $baselineExe." }

$all = Get-ChildItem -LiteralPath $PSScriptRoot -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'test.ahk') }
$selected = if ($Tests) {
    foreach ($name in $Tests) {
        $dir = $all | Where-Object Name -eq $name
        if (!$dir) { throw "Test folder $name not found in $PSScriptRoot." }
        $dir
    }
} else { $all }

$runRoot = Join-Path $PSScriptRoot ('..\test_tmp\gui\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
[void](New-Item -ItemType Directory -Force -Path $runRoot)
$runRoot = (Resolve-Path -LiteralPath $runRoot).Path

Write-Host "GUI tests take keyboard focus and block the keyboard while each test runs; leave the mouse alone until they finish." -ForegroundColor Yellow
Write-Host "Binary:   $Binary"
if ($Baseline) { Write-Host "Baseline: $baselineExe" }
Write-Host "Runs:     $runRoot`n"

# Copies the exe with the lng\ and Themes\ found next to it; a build's resources are never mixed with another's.
function Copy-Binary([string]$exe, [string]$runDir) {
    $binDir = Split-Path -Parent $exe
    Copy-Item -LiteralPath $exe -Destination (Join-Path $runDir 'Notepad3.exe')
    $lng = Join-Path $binDir 'lng'
    if (Test-Path -LiteralPath (Join-Path $lng 'np3lng.dll')) {
        $target = Join-Path $runDir 'lng'
        [void](New-Item -ItemType Directory -Force -Path $target)
        Copy-Item -LiteralPath (Join-Path $lng 'np3lng.dll') -Destination $target
        foreach ($mui in Get-ChildItem -LiteralPath $lng -Directory | Where-Object Name -match '^[a-z]{2}-[A-Z]{2}$') {
            $file = Join-Path $mui.FullName 'np3lng.dll.mui'
            if (!(Test-Path -LiteralPath $file)) { continue }
            $dir = Join-Path $target $mui.Name
            [void](New-Item -ItemType Directory -Force -Path $dir)
            Copy-Item -LiteralPath $file -Destination $dir
        }
    }
    $themes = Join-Path $binDir 'Themes'
    if (Test-Path -LiteralPath $themes) { Copy-Item -LiteralPath $themes -Destination $runDir -Recurse }
}

# Every Notepad3 started from a run dir: by the test, by Notepad3 itself (New Window) or by a hanging test.
function Get-RunProcesses([string]$runDir) {
    @(Get-CimInstance Win32_Process -Filter "Name = 'Notepad3.exe'" |
        Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith($runDir + '\', [StringComparison]::OrdinalIgnoreCase) })
}

# Kills the run dir's instances and returns how many were still running after a grace period.
function Stop-RunProcesses([string]$runDir, [int]$graceSec = 0) {
    $deadline = (Get-Date).AddSeconds($graceSec)
    while ((Get-RunProcesses $runDir) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 200 }
    $left = Get-RunProcesses $runDir
    foreach ($p in $left) { Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue }
    foreach ($p in $left) { Wait-Process -Id $p.ProcessId -Timeout 10 -ErrorAction SilentlyContinue }
    if (Get-RunProcesses $runDir) { throw "Notepad3 in $runDir could not be killed." }
    $left.Count
}

# Text of the visible dialogs (#32770) of a process: an AutoHotkey error or warning box blocks the script.
Add-Type -Namespace GuiTests -Name Win -MemberDefinition @'
    delegate bool EnumProc(System.IntPtr hwnd, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(System.IntPtr parent, EnumProc cb, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(System.IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(System.IntPtr hwnd);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(System.IntPtr hwnd, System.Text.StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(System.IntPtr hwnd, System.Text.StringBuilder s, int n);
    static string Text(System.IntPtr h) { var s = new System.Text.StringBuilder(4096); GetWindowText(h, s, s.Capacity); return s.ToString(); }
    public static string DialogText(int processId) {
        var all = new System.Text.StringBuilder();
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            var cls = new System.Text.StringBuilder(64); GetClassName(h, cls, 64);
            if (pid == processId && IsWindowVisible(h) && cls.ToString() == "#32770") {
                all.Append(Text(h)).Append(":");
                EnumChildWindows(h, (c, l2) => { var t = Text(c); if (t.Length > 0) all.Append(" ").Append(t.Replace("\r", "").Replace("\n", " | ")); return true; }, System.IntPtr.Zero);
                all.Append(" ");
            }
            return true;
        }, System.IntPtr.Zero);
        return all.ToString().Trim();
    }
'@

# Runs one fixture against one exe in its own run dir; returns the output lines and the runner's problems.
function Invoke-Fixture($test, [string]$exe, [string]$runDir) {
    [void](New-Item -ItemType Directory -Force -Path $runDir)
    Copy-Binary $exe $runDir
    Get-ChildItem -LiteralPath $test.FullName | Where-Object Name -notin 'test.ahk', 'setup.ps1', 'teardown.ps1' | Copy-Item -Destination $runDir -Recurse
    $setup = Join-Path $test.FullName 'setup.ps1'
    if (Test-Path -LiteralPath $setup) { & $setup -RunDir $runDir }

    $psi = [Diagnostics.ProcessStartInfo]::new($Ahk)
    foreach ($arg in '/ErrorStdOut', (Join-Path $test.FullName 'test.ahk'), $runDir) { $psi.ArgumentList.Add($arg) }
    $psi.WorkingDirectory = $runDir
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [Text.Encoding]::UTF8
    $psi.StandardErrorEncoding = [Text.Encoding]::UTF8
    $proc = $null
    $survivors = 0
    $ahkDialog = ''
    $timedOut = $false
    try {
        $proc = [Diagnostics.Process]::Start($psi)
        $stdout = $proc.StandardOutput.ReadToEndAsync()
        $stderr = $proc.StandardError.ReadToEndAsync()
        $deadline = (Get-Date).AddSeconds($TimeoutSec)
        while (!$proc.WaitForExit(500)) {
            $ahkDialog = [GuiTests.Win]::DialogText($proc.Id)
            if ($ahkDialog -or (Get-Date) -gt $deadline) { break }
        }
        $timedOut = !$proc.HasExited -and !$ahkDialog
        if (!$proc.HasExited) { $proc.Kill($true) }
        $proc.WaitForExit()
        $survivors = Stop-RunProcesses $runDir 3
    } finally {
        # also on Ctrl+C or a runner error
        if ($proc -and !$proc.HasExited) { $proc.Kill($true) }
        [void](Stop-RunProcesses $runDir)
        $teardown = Join-Path $test.FullName 'teardown.ps1'
        if (Test-Path -LiteralPath $teardown) { & $teardown -RunDir $runDir }
    }
    $lines = @(($stdout.Result + $stderr.Result) -split "`r?`n" | Where-Object { $_ -ne '' })
    Set-Content -LiteralPath (Join-Path $runDir 'output.log') -Value $lines -Encoding utf8

    $problems = @()
    if ($ahkDialog) { $problems += "AutoHotkey showed a dialog, script killed: $ahkDialog" }
    elseif ($timedOut) { $problems += "timeout after $TimeoutSec s" }
    # exit code 1 means failed checks, which the FAIL lines report
    elseif ($proc.ExitCode -ne 0 -and !($proc.ExitCode -eq 1 -and ($lines -match '^FAIL '))) { $problems += "exit code $($proc.ExitCode)" }
    if (!($lines -match '^PASS ')) { $problems += 'no PASS line' }
    if ($survivors) { $problems += "$survivors Notepad3 instance(s) outlived the test; killed" }
    [pscustomobject]@{ Lines = $lines; Problems = $problems }
}

# Check results by name; a name printed more than once gets #2, #3, ...
function Get-Checks($lines) {
    $checks = [ordered]@{}
    foreach ($line in $lines) {
        if ($line -notmatch '^(PASS|FAIL) (.*?)(: |$)') { continue }
        $name = $Matches[2]
        $key = $name
        for ($n = 2; $checks.Contains($key); $n++) { $key = "$name#$n" }
        $checks[$key] = $Matches[1]
    }
    $checks
}

# baseline.md lines "- <fixture> | <check name> | <reason>": baseline bugs fixed in the current build.
function Get-BaselineExceptions {
    $file = Join-Path $baselineDir 'baseline.md'
    if (!(Test-Path -LiteralPath $file)) { return @() }
    @(Get-Content -LiteralPath $file -Encoding utf8 | Where-Object { $_ -match '^- ([^|]+?) \| ([^|]+?) \|' } |
        ForEach-Object { [pscustomobject]@{ Fixture = $Matches[1].Trim(); Check = $Matches[2].Trim() } })
}
function Test-BaselineException($exceptions, [string]$fixture, [string]$key) {
    $name = $key -replace '#\d+$', ''
    foreach ($e in $exceptions | Where-Object Fixture -eq $fixture) {
        if ($e.Check.EndsWith('*')) { if ($name.StartsWith($e.Check.TrimEnd('*'), [StringComparison]::Ordinal)) { return $true } }
        elseif ($name -ceq $e.Check) { return $true }
    }
    $false
}

$exceptions = if ($Baseline) { Get-BaselineExceptions } else { @() }
$colors = @{ PASS = 'Green'; FAIL = 'Red'; WARN = 'Yellow'; MANUAL = 'Yellow'; INFO = 'Gray' }
$results = [Collections.Generic.List[object]]::new()

foreach ($test in $selected) {
    # A locked desktop has no foreground window: keys and mouse input reach no test window.
    if (Get-Process LogonUI -ErrorAction SilentlyContinue) {
        Write-Host "Desktop is locked: stopping before $($test.Name)." -ForegroundColor Red
        $results.Add([pscustomobject]@{ Test = "$($test.Name) and later"; Result = 'FAIL'; Pass = 0; Fail = 0; Warn = 0; Manual = 0; Regress = 0; Known = 0; Seconds = 0 })
        break
    }
    Write-Host "=== $($test.Name)" -ForegroundColor Cyan
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $current = Invoke-Fixture $test $Binary (Join-Path $runRoot $test.Name)
    $base = if ($Baseline) { Invoke-Fixture $test $baselineExe (Join-Path $runRoot "$($test.Name).baseline") } else { $null }
    $baseChecks = if ($base) { Get-Checks $base.Lines } else { @{} }

    # Per FAIL line in baseline mode: REGRESSION (baseline passes), PRE-EXISTING (baseline fails too),
    # or FAIL (no baseline result, or listed in baseline.md as fixed in the current build).
    $counts = @{ PASS = 0; FAIL = 0; WARN = 0; MANUAL = 0; REGRESSION = 0; 'PRE-EXISTING' = 0; IMPROVED = 0 }
    $seen = @{}
    foreach ($line in $current.Lines) {
        $kind = ($line -split ' ', 2)[0]
        $label = $kind
        if ($line -match '^(PASS|FAIL) (.*?)(: |$)') {
            $name = $Matches[2]
            $key = $name
            for ($n = 2; $seen.ContainsKey($key); $n++) { $key = "$name#$n" }
            $seen[$key] = $true
            if ($Baseline) {
                $listed = Test-BaselineException $exceptions $test.Name $key
                $baseKind = $baseChecks[$key]
                if ($kind -eq 'FAIL' -and !$listed -and $baseKind -eq 'PASS') { $label = 'REGRESSION' }
                elseif ($kind -eq 'FAIL' -and !$listed -and $baseKind -eq 'FAIL') { $label = 'PRE-EXISTING' }
                elseif ($kind -eq 'PASS' -and !$listed -and $baseKind -eq 'FAIL') { $label = 'IMPROVED' }
            }
        }
        if ($counts.ContainsKey($label)) { $counts[$label]++ }
        if ($label -in 'REGRESSION', 'PRE-EXISTING', 'IMPROVED') { $counts[$kind]++ }
        $color = switch ($label) { 'REGRESSION' { 'Red' } 'PRE-EXISTING' { 'Yellow' } 'IMPROVED' { 'Yellow' } default { if ($colors.ContainsKey($kind)) { $colors[$kind] } else { 'Red' } } }
        $text = switch ($label) {
            'PRE-EXISTING' { "PRE-EXISTING (baseline fails too) $($line.Substring(5))" }
            'IMPROVED' { "$line  [IMPROVED: baseline fails; list it in _baseline_exe\baseline.md]" }
            'REGRESSION' { "REGRESSION (baseline passes) $($line.Substring(5))" }
            default { $line }
        }
        Write-Host "  $text" -ForegroundColor $color
    }
    foreach ($p in $current.Problems) { Write-Host "  FAIL runner: $p" -ForegroundColor Red }
    if ($base) { foreach ($p in $base.Problems) { Write-Host "  WARN baseline runner: $p" -ForegroundColor Yellow } }

    $hardFails = $counts.FAIL - $counts['PRE-EXISTING']
    $result = if ($hardFails -or $current.Problems) { 'FAIL' }
              elseif ($counts['PRE-EXISTING'] -or $counts.IMPROVED -or $counts.WARN -or $counts.MANUAL -or ($base -and $base.Problems)) { 'WARN' }
              else { 'PASS' }
    $results.Add([pscustomobject]@{ Test = $test.Name; Result = $result; Pass = $counts.PASS; Fail = $counts.FAIL; Warn = $counts.WARN; Manual = $counts.MANUAL
                                    Regress = $counts.REGRESSION; Known = $counts['PRE-EXISTING']; Seconds = [int]$timer.Elapsed.TotalSeconds })
}

Write-Host "`n=== Summary"
foreach ($r in $results) {
    $line = '{0,-34} {1,-5} pass {2,3}  fail {3,3}  warn {4,3}  manual {5,3}' -f $r.Test, $r.Result, $r.Pass, $r.Fail, $r.Warn, $r.Manual
    if ($Baseline) { $line += '  regression {0,3}  pre-existing {1,3}' -f $r.Regress, $r.Known }
    $line += '  {0,4} s' -f $r.Seconds
    Write-Host $line -ForegroundColor @{ PASS = 'Green'; FAIL = 'Red'; WARN = 'Yellow' }[$r.Result]
}
$failed = @($results | Where-Object Result -eq 'FAIL')
$warned = @($results | Where-Object Result -eq 'WARN')
$summary = "{0} passed, {1} with warnings, manual checks or pre-existing failures, {2} failed; logs in {3}" -f ($results.Count - $failed.Count - $warned.Count), $warned.Count, $failed.Count, $runRoot
Write-Host $summary -ForegroundColor $(if ($failed) { 'Red' } elseif ($warned) { 'Yellow' } else { 'Green' })
if ($failed) { exit 1 }
