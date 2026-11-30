param(
    [string]$Notepad3Source,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$Notepad3Source) { $Notepad3Source = Join-Path $root 'src\Notepad3.cpp' }
$Notepad3Source = (Resolve-Path -LiteralPath $Notepad3Source).Path
$options = if ([IO.Path]::GetExtension($Notepad3Source) -eq '.cpp') { '/std:c++20 /EHs' } else { '/std:c17' }
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-main-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $Notepad3Source -Raw
    $mode = [regex]::Match($source, '(?ms)^typedef enum TE_OUT_MODE_T \{.*?^\} TE_OUT_MODE_T;')
    if (!$mode.Success) { throw 'Missing TinyExpr output mode' }
    $constants = foreach ($name in @('TE_ZERO', 'TE_FMTA', 'TE_FMTW', 'TE_INT64_DBL_MAX', 'TE_INT32_DBL_MAX')) {
        $definition = [regex]::Match($source, "(?m)^#define $name\s+[^\r\n]+")
        if (!$definition.Success) { throw "Missing $name" }
        $definition.Value
    }
    $functions = foreach ($name in @('_TinyExprBitWidth', '_TinyExprIntBound', '_FormatBinA', '_FormatBinW', 'TinyExprToStringA', 'TinyExprToString')) {
        $start = [regex]::Match($source, "(?m)^(?:static\s+)?(?:int|double|void)\s+$name\(")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $extracted = Join-Path $temp ('Notepad3Formatting' + [IO.Path]::GetExtension($Notepad3Source))
    Set-Content -LiteralPath $extracted -Encoding utf8 -Value @(
        '#include "TestNotepad3Support.h"',
        '#ifdef __cplusplus', 'extern "C" {', '#endif',
        $mode.Value,
        'static TE_OUT_MODE_T s_iTinyExprOutMode = TE_OUT_DEC;',
        ($constants -join "`n"),
        ($functions -join "`n"),
        'void TestSetTinyExprMode(int mode) { s_iTinyExprOutMode = (TE_OUT_MODE_T)mode; }',
        '#ifdef __cplusplus', '}', '#endif'
    )
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $flags = "/nologo /utf-8 /O2 /MT /W4 /WX /DNDEBUG /DUNICODE /D_UNICODE /I`"$PSScriptRoot`""
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options `"$extracted`" /Fo:Notepad3.obj && cl $flags /std:c17 `"$PSScriptRoot\TestNotepad3.c`" Notepad3.obj /Fe:TestNotepad3.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Notepad3 test build failed' }
    & (Join-Path $temp 'TestNotepad3.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Notepad3 tests failed' }

    $start = $source.IndexOf('bool RelaunchElevated(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing RelaunchElevated' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing RelaunchElevated end' }
    $relaunch = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'RelaunchElevated.inc') -Encoding utf8 -Value $relaunch
    Set-Content -LiteralPath (Join-Path $temp 'RelaunchMode.inc') -Encoding utf8 -Value "#define STANDARD_RELAUNCH $([int]$relaunch.Contains('std::wstring'))"
    $start = $source.IndexOf('bool DoElevatedRelaunch(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing DoElevatedRelaunch' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing DoElevatedRelaunch end' }
    $snapshot = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'DoElevatedRelaunch.inc') -Encoding utf8 -Value $snapshot
    Set-Content -LiteralPath (Join-Path $temp 'SnapshotMode.inc') -Encoding utf8 -Value "#define STANDARD_ELEVATED_SNAPSHOT $([int]$snapshot.Contains('std::wstring'))"
    $helperSource = Get-Content -LiteralPath (Join-Path $root 'src\Helpers.cpp') -Raw
    $helpers = foreach ($signature in @('WCHAR* StrCutIW(', 'size_t UnSlashCharW(', 'bool ExtractFirstArgument(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'RelaunchHelpers.inc') -Encoding utf8 -Value ($helpers -join "`n")
    $includes = "/I`"$root\src`" /I`"$PSScriptRoot`" /I`"$temp`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $nativeFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $nativeFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $nativeFlags /std:c++20 /EHa /FI`"$PSScriptRoot\TestDynStrgFaults.h`" `"$root\src\DynStrg.cpp`" /Fo:DynStrg.obj && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestRelaunch.cpp`" PathLib.obj DynStrg.obj /Fe:TestRelaunch.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Elevated relaunch test build failed' }
    & (Join-Path $temp 'TestRelaunch.exe')
    if ($LASTEXITCODE -ne 0) { throw "Elevated relaunch tests failed: $LASTEXITCODE" }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
