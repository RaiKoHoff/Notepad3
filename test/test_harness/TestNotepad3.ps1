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
    Add-Content -LiteralPath (Join-Path $temp 'RelaunchMode.inc') -Encoding utf8 -Value "#define RELAUNCH_MODULE_TEXT $([int]$relaunch.Contains('Path_GetModuleFilePathText'))"
    $start = $source.IndexOf('bool DoElevatedRelaunch(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing DoElevatedRelaunch' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing DoElevatedRelaunch end' }
    $snapshot = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'DoElevatedRelaunch.inc') -Encoding utf8 -Value $snapshot
    Set-Content -LiteralPath (Join-Path $temp 'SnapshotMode.inc') -Encoding utf8 -Value "#define STANDARD_ELEVATED_SNAPSHOT $([int]$snapshot.Contains('std::wstring'))"
    Add-Content -LiteralPath (Join-Path $temp 'SnapshotMode.inc') -Encoding utf8 -Value "#define SNAPSHOT_FILE_TEXT $([int]$snapshot.Contains('Path_CreateFilePath'))"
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
    $standardStartup = $source.Contains('static std::wstring          s_argFilePath;')
    $parseSignature = if ($standardStartup) { 'DWORD ParseCommandLine(' } else { 'void ParseCommandLine(' }
    $startupFunctions = foreach ($signature in @($parseSignature, 'bool CheckAutoLoadMostRecent(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $startupSnapshotText = [int]!$source.Contains('static HPATHL _CopyStartupPath(')
    $snapshotHelpers = @('static HPATHL _CopyPathText(', 'static HPATHL _CopyStartupPath(', 'static DWORD _StoreStartupPath(')
    $startupPathHelpers = if ($standardStartup) {
        foreach ($signature in @('static HPATHL _CopyPathText(', 'static HPATHL _CopyStartupPath(', 'static DWORD _StoreStartupPath(', 'static DWORD _PrepareStartupArgument(', 'static DWORD _NormalizeStartupPath(', 'static DWORD _PrepareElevatedStartupPath(', 'static DWORD _PrepareIniFileArgument(', 'static LPnp3params _AllocateStartupParams(')) {
            if ($startupSnapshotText -and $snapshotHelpers -contains $signature) { continue }
            $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
            if ($start -lt 0) { throw "Missing $signature" }
            $body = $source.IndexOf('{', $start)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing end of $signature" }
            $source.Substring($start, $body + $end.Index + 1 - $start)
        }
    }
    $startupHelpers = foreach ($signature in @('bool StrLTrimI(', 'void StrTab2Space(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STANDARD_STARTUP_PATH $([int]$standardStartup)"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_PARSE_TEXT $([int]$startupFunctions[0].Contains('std::wstring argumentBuffer1'))"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_ARGUMENT_TEXT $([int]$source.Contains('Path_IsRootRelativePath(text)'))"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_LOOKUP_TEXT $([int]$source.Contains('FindOtherInstance(HWND* phwnd, LPCWSTR path)'))"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_APP_TEXT $([int]$source.Contains('Path_GetAppDirectoryText'))"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_CURRENT_TEXT $([int]$source.Contains('Path_GetCurrentDirectoryText'))"
    Add-Content -LiteralPath (Join-Path $temp 'StartupMode.inc') -Encoding utf8 -Value "#define STARTUP_SNAPSHOT_TEXT $startupSnapshotText"
    Set-Content -LiteralPath (Join-Path $temp 'StartupPaths.inc') -Encoding utf8 -Value @($startupPathHelpers, $startupFunctions)
    Set-Content -LiteralPath (Join-Path $temp 'StartupHelpers.inc') -Encoding utf8 -Value ($startupHelpers -join "`n")
    $directoryStart = $source.IndexOf('static DWORD _InitializeStartupDirectories(', [StringComparison]::Ordinal)
    if ($directoryStart -ge 0) {
        $directoryBody = $source.IndexOf('{', $directoryStart)
        $directoryEnd = [regex]::Match($source.Substring($directoryBody), '(?m)^}')
        if (!$directoryEnd.Success) { throw 'Missing startup-directory helper end' }
        $directoryCall = $source.IndexOf('    DWORD const directoryError = _InitializeStartupDirectories();', [StringComparison]::Ordinal)
        $directoryCallEnd = $source.IndexOf('    SetErrorMode(', $directoryCall, [StringComparison]::Ordinal)
        if ($directoryCall -lt 0 -or $directoryCallEnd -lt 0) { throw 'Missing startup-directory error handling' }
        Set-Content -LiteralPath (Join-Path $temp 'StartupDirectories.inc') -Encoding utf8 -Value @(
            '#define HAS_STARTUP_DIRECTORIES 1',
            $source.Substring($directoryStart, $directoryBody + $directoryEnd.Index + 1 - $directoryStart),
            'static int TestDirectoryStart() {',
            $source.Substring($directoryCall, $directoryCallEnd - $directoryCall),
            'return 0; }'
        )
    }
    else {
        Set-Content -LiteralPath (Join-Path $temp 'StartupDirectories.inc') -Encoding utf8 -Value '#define HAS_STARTUP_DIRECTORIES 0'
    }
    if ($standardStartup) {
        $header = Get-Content -LiteralPath (Join-Path $root 'src\Notepad3.h') -Raw
        $paramsType = [regex]::Match($header, '(?ms)^typedef struct np3params \{.*?^np3params, \*LPnp3params;')
        if (!$paramsType.Success) { throw 'Missing startup COPYDATA type' }
        Set-Content -LiteralPath (Join-Path $temp 'StartupParams.inc') -Encoding utf8 -Value $paramsType.Value
        $startupSnapshot = ''
        if (!$startupSnapshotText) {
            $initStart = $source.IndexOf('    HPATHL hfile_pth = _CopyStartupPath(s_argFilePath);', [StringComparison]::Ordinal)
            $initEnd = $source.IndexOf('    // manual (not automatic) reset', $initStart, [StringComparison]::Ordinal)
            if ($initStart -lt 0 -or $initEnd -lt 0) { throw 'Missing startup snapshot' }
            $startupSnapshot = 'static HWND TestStartupSnapshot(bool bAutoLoadMostRecent) {' + "`n" + $source.Substring($initStart, $initEnd - $initStart) +
                "`n" + 'Path_Release(hfile_pth); Path_Release(elevatedPath); return reinterpret_cast<HWND>(1); }'
        }
        $lookupStart = $source.IndexOf('    if (Flags.bSingleFileInstance && !s_argFilePath.empty()) {', [StringComparison]::Ordinal)
        $lookupEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $lookupStart, [StringComparison]::Ordinal)
        $optionStart = $source.IndexOf('    else if (StrCmpNI(lp1, RELAUNCH_ELEVATED_BUF_ARG,', [StringComparison]::Ordinal)
        $optionEnd = $source.IndexOf("`n    else {", $optionStart, [StringComparison]::Ordinal)
        $multiStart = $source.IndexOf('bool RelaunchMultiInst(', [StringComparison]::Ordinal)
        $multiBody = $source.IndexOf('{', $multiStart)
        $multiEnd = [regex]::Match($source.Substring($multiBody), '(?m)^}')
        $reportStart = $source.IndexOf('static void _ReportEarlyStartupError(', [StringComparison]::Ordinal)
        $reportBody = $source.IndexOf('{', $reportStart)
        $reportEnd = [regex]::Match($source.Substring($reportBody), '(?m)^}')
        $earlyStart = $source.IndexOf('    DWORD const commandLineError = ParseCommandLine();', [StringComparison]::Ordinal)
        $earlyEnd = $source.IndexOf('    // Adapt window class name', $earlyStart, [StringComparison]::Ordinal)
        $iniOptionStart = $source.IndexOf("        case L'F':", [StringComparison]::Ordinal)
        $iniOptionEnd = $source.IndexOf('            break;', $iniOptionStart, [StringComparison]::Ordinal)
        $iniStartupStart = $source.IndexOf('    DWORD iniError = FindIniFile(NULL);', [StringComparison]::Ordinal)
        $iniStartupEnd = $source.IndexOf('    DWORD dwFileSize = 0UL;', $iniStartupStart, [StringComparison]::Ordinal)
        if ($iniOptionStart -lt 0 -or $iniOptionEnd -lt 0 -or $iniStartupStart -lt 0 -or $iniStartupEnd -lt 0) { throw 'Missing INI startup caller' }
        $handoffFirst = $source.IndexOf('                LPnp3params params = _AllocateStartupParams(cb, bSetForground);', $lookupEnd, [StringComparison]::Ordinal)
        $handoffFirstEnd = $source.IndexOf('                params->flagChangeNotify', $handoffFirst, [StringComparison]::Ordinal)
        $handoffSecond = $source.IndexOf('                LPnp3params params = _AllocateStartupParams(cb, bSetForground);', $handoffFirstEnd, [StringComparison]::Ordinal)
        $handoffSecondEnd = $source.IndexOf('                params->flagChangeNotify', $handoffSecond, [StringComparison]::Ordinal)
        if ($lookupStart -lt 0 -or $lookupEnd -lt 0 -or
            $optionStart -lt 0 -or $optionEnd -lt 0 -or $multiStart -lt 0 -or !$multiEnd.Success -or
            $reportStart -lt 0 -or !$reportEnd.Success -or $earlyStart -lt 0 -or $earlyEnd -lt 0 -or
            $handoffFirst -lt 0 -or $handoffFirstEnd -lt 0 -or $handoffSecond -lt 0 -or $handoffSecondEnd -lt 0) { throw 'Missing startup caller' }
        Set-Content -LiteralPath (Join-Path $temp 'StartupCallers.inc') -Encoding utf8 -Value @(
            $source.Substring($reportStart, $reportBody + $reportEnd.Index + 1 - $reportStart),
            'static int TestEarlyParse() {',
            $source.Substring($earlyStart, $earlyEnd - $earlyStart),
            'return 0; }',
            'static DWORD TestElevatedOption(LPWSTR lp1) { if (false) {}',
            $source.Substring($optionStart, $optionEnd - $optionStart),
            'return ERROR_SUCCESS; }',
            'static DWORD TestIniFileOption(LPWSTR lp1, LPWSTR lp2, size_t len) { switch (*CharUpper(lp1)) {',
            $source.Substring($iniOptionStart, $iniOptionEnd - $iniOptionStart),
            'break; } return ERROR_SUCCESS; }',
            'static int TestIniStartup() {',
            $source.Substring($iniStartupStart, $iniStartupEnd - $iniStartupStart),
            'return 0; }',
            $startupSnapshot,
            'static bool TestStartupNormalize(bool bSetForground) { HWND hwnd = NULL;',
            $source.Substring($lookupStart, $lookupEnd - $lookupStart),
            '} return false; }',
            'static bool TestHandoffWithoutFile(bool bSetForground) { size_t cb = sizeof(np3params);',
            $source.Substring($handoffFirst, $handoffFirstEnd - $handoffFirst),
            'FreeMem(params); return false; }',
            'static bool TestHandoffWithFile(bool bSetForground, LPWSTR output, size_t capacity) { size_t cb = sizeof(np3params) + (s_argFilePath.size() + 1) * sizeof(WCHAR);',
            $source.Substring($handoffSecond, $handoffSecondEnd - $handoffSecond),
            'StringCchCopyW(output, capacity, &params->wchData); FreeMem(params); return false; }'
        )
        Set-Content -LiteralPath (Join-Path $temp 'StartupMulti.inc') -Encoding utf8 -Value $source.Substring($multiStart, $multiBody + $multiEnd.Index + 1 - $multiStart)
    }
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $nativeFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $nativeFlags /std:c++20 /EHa /FI`"$PSScriptRoot\TestDynStrgFaults.h`" `"$root\src\DynStrg.cpp`" /Fo:DynStrg.obj && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestRelaunch.cpp`" PathLib.obj DynStrg.obj /Fe:TestRelaunch.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Elevated relaunch test build failed' }
    & (Join-Path $temp 'TestRelaunch.exe')
    if ($LASTEXITCODE -ne 0) { throw "Elevated relaunch tests failed: $LASTEXITCODE" }
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestStartupPaths.cpp`" PathLib.obj DynStrg.obj /Fe:TestStartupPaths.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Startup paths test build failed' }
    & (Join-Path $temp 'TestStartupPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Startup paths tests failed: $LASTEXITCODE" }

    $splitFunctions = foreach ($signature in @('static inline bool _IsAllDigitsW(', 'bool SplitFilePathLineNum(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    $standardFileUrl = $source.Contains('static DWORD _PrepareFileUrlTooltip(')
    $textFileUrl = [int]$source.Contains('static DWORD _PrepareFileUrlTooltip(const char* url, DocPos length, std::wstring& output)')
    if ($standardFileUrl) {
        $fileUrlFunctions = foreach ($signature in @('static bool _IsFileUrlForTooltip(', 'static DWORD _PrepareFileUrlTooltip(')) {
            $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
            $body = $source.IndexOf('{', $start)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if ($start -lt 0 -or !$end.Success) { throw "Missing $signature" }
            $source.Substring($start, $body + $end.Index + 1 - $start)
        }
        $fileUrlStart = $source.IndexOf('                if (_IsFileUrlForTooltip(pUrlBegin, length)) {', [StringComparison]::Ordinal)
        $fileUrlEnd = $source.IndexOf('                } else { // Web URL', $fileUrlStart, [StringComparison]::Ordinal)
        if ($fileUrlStart -lt 0 -or $fileUrlEnd -lt 0) { throw 'Missing file URL tooltip caller' }
        Set-Content -LiteralPath (Join-Path $temp 'FileUrlTooltip.inc') -Encoding utf8 -Value @(
            '#define STANDARD_FILE_URL_TOOLTIP 1',
            ($splitFunctions -join "`n"),
            ($fileUrlFunctions -join "`n"),
            'static void TestFileUrl(const char* pUrlBegin) { size_t length = strlen(pUrlBegin); char chCallTip[512] = {}; size_t cch = 0;',
            $source.Substring($fileUrlStart, $fileUrlEnd - $fileUrlStart), '}',
            'StringCchCopyA(lastTip, COUNTOF(lastTip), chCallTip); lastHighlight = cch; }'
        )
    } else {
        $fileUrlStart = $source.IndexOf('                    WCHAR wchUrl[INTERNET_MAX_URL_LENGTH]', [StringComparison]::Ordinal)
        $fileUrlEnd = $source.IndexOf('                    Path_Release(hurl_pth);', $fileUrlStart, [StringComparison]::Ordinal)
        if ($fileUrlStart -lt 0 -or $fileUrlEnd -lt 0) { throw 'Missing file URL tooltip block' }
        $fileUrlEnd += '                    Path_Release(hurl_pth);'.Length
        Set-Content -LiteralPath (Join-Path $temp 'FileUrlTooltip.inc') -Encoding utf8 -Value @(
            '#define STANDARD_FILE_URL_TOOLTIP 0',
            ($splitFunctions -join "`n"),
            'static void TestFileUrl(const char* pUrlBegin) { size_t length = strlen(pUrlBegin); char chCallTip[512] = {}; size_t cch = 0;',
            $source.Substring($fileUrlStart, $fileUrlEnd - $fileUrlStart),
            'StringCchCopyA(lastTip, COUNTOF(lastTip), chCallTip); lastHighlight = cch; }'
        )
    }
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /DTEXT_FILE_URL_TOOLTIP=$textFileUrl /std:c++20 /EHsc `"$PSScriptRoot\TestFileUrlTooltip.cpp`" PathLib.obj DynStrg.obj /Fe:TestFileUrlTooltip.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'File URL tooltip test build failed' }
    & (Join-Path $temp 'TestFileUrlTooltip.exe')
    if ($LASTEXITCODE -ne 0) { throw "File URL tooltip tests failed: $LASTEXITCODE" }

    $standardInstance = $source.Contains('enum class InstanceLookupResult')
    $instanceState = if ($standardInstance) {
        $state = [regex]::Match($source, '(?ms)^enum class InstanceLookupResult \{.*?^struct InstanceLookup \{.*?^};')
        if (!$state.Success) { throw 'Missing instance lookup state' }
        $state.Value
    } else { '' }
    $findSignature = if ($standardInstance) { 'static InstanceLookupResult FindOtherInstance(' } else { 'static bool FindOtherInstance(' }
    $instanceFunctions = foreach ($signature in @('static BOOL CALLBACK _EnumWndProc2(', $findSignature)) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $instanceLookupText = $source.Contains('static InstanceLookupResult FindOtherInstance(HWND* phwnd, LPCWSTR path)')
    $dropLookupText = $source.Contains('LPCWSTR const effective = entry.eff.c_str();')
    $openLookupText = $source.Contains('FindOtherInstance(&hwnd, openPath.c_str())')
    Set-Content -LiteralPath (Join-Path $temp 'InstanceLookupMode.inc') -Encoding utf8 -Value @(
        "#define SCOPED_INSTANCE_LOOKUP $([int]$standardInstance)",
        "#define STANDARD_INSTANCE_TEXT $([int]$instanceState.Contains('std::wstring'))",
        "#define INSTANCE_LOOKUP_TEXT $([int]$instanceLookupText)",
        "#define DROP_LOOKUP_TEXT $([int]$dropLookupText)",
        "#define OPEN_LOOKUP_TEXT $([int]$openLookupText)"
    )
    Set-Content -LiteralPath (Join-Path $temp 'InstanceLookup.inc') -Encoding utf8 -Value @($instanceState, ($instanceFunctions -join "`n"))
    if ($standardInstance) {
        $loadMarker = if ($openLookupText) { '        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, openPath.c_str());' } elseif ($instanceLookupText) { '        LPCWSTR const openPath = Path_Get(hopen_file);' } else { '        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, hopen_file);' }
        $loadStart = $source.IndexOf($loadMarker, [StringComparison]::Ordinal)
        $loadEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $loadStart, [StringComparison]::Ordinal)
        $startupPathName = if ($instanceLookupText) { 's_argFilePath.c_str()' } elseif ($standardStartup) { 'hStartupPath' } else { 's_pthArgFilePath' }
        $startupWrapper = if ($instanceLookupText) { 'static bool TestStartupLookup(HPATHL startupPath) { std::wstring const s_argFilePath(Path_Get(startupPath)); HWND hwnd = NULL;' } else { "static bool TestStartupLookup(HPATHL $startupPathName) { HWND hwnd = NULL;" }
        $startupStart = $source.IndexOf("        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, $startupPathName);", [StringComparison]::Ordinal)
        $startupEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $startupStart, [StringComparison]::Ordinal)
        $dropStart = $source.IndexOf('            HWND hwndSibling = NULL;', $source.IndexOf('LRESULT MsgDropFiles(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        if ($loadStart -lt 0 -or $loadEnd -lt 0 -or $startupStart -lt 0 -or $startupEnd -lt 0 -or $dropStart -lt 0) { throw 'Missing instance lookup caller' }
        $dropEnd = [regex]::Match($source.Substring($dropStart), '(?m)^        \}\r?\n(?:        Path_Release\(e->eff\);|    \}\r?\n    // Drop any registered)')
        $dropWrapper = if ($dropLookupText) {
            'static void TestDropLookup(const DropEntry& entry, bool bForceNew) { LPCWSTR const effective = entry.eff.c_str(); HWND hwnd = NULL; UINT i = 0; int spawned = 0; int cap = 5; bool warned = false; int offset = 0; bool fullVis = false;'
        } else {
            'static void TestDropLookup(DropEntry* e, bool bForceNew) { struct { bool snapshot = false; } entry; HWND hwnd = NULL; UINT i = 0; int spawned = 0; int cap = 5; bool warned = false; int offset = 0; bool fullVis = false;'
        }
        if (!$dropEnd.Success) { throw 'Missing drop instance lookup end' }
        Set-Content -LiteralPath (Join-Path $temp 'InstanceCallers.inc') -Encoding utf8 -Value @(
            $(if ($openLookupText) { 'static bool TestLoadLookup(HPATHL hopen_file) { std::wstring const openPath(Path_Get(hopen_file)); HWND hwnd = NULL;' } else { 'static bool TestLoadLookup(HPATHL hopen_file) { HWND hwnd = NULL;' }),
            $source.Substring($loadStart, $loadEnd - $loadStart), 'return true; }',
            $startupWrapper,
            $source.Substring($startupStart, $startupEnd - $startupStart).Replace('        Path_Release(hStartupPath);', ''), 'return false; }',
            $dropWrapper,
            $source.Substring($dropStart, $dropEnd.Index), '}'
        )
    }
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestInstanceLookup.cpp`" PathLib.obj DynStrg.obj /Fe:TestInstanceLookup.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Instance lookup test build failed' }
    & (Join-Path $temp 'TestInstanceLookup.exe')
    if ($LASTEXITCODE -ne 0) { throw "Instance lookup tests failed: $LASTEXITCODE" }

    $dropFunctions = foreach ($signature in @(
        'static HPATHL _CopyPathText(', 'static HPATHL _CopyStartupPath(', 'static bool _GetDropSnapshotDir(',
        'static bool _PathHasPrefixW(', 'static bool _HasLocalAppDataPrefix(', 'static DWORD _IsEphemeralPath(',
        'static bool _BuildSnapshotPath(', 'static bool _IsDropSnapshotPath(',
        'static bool _RegisterDropSnapshot(', 'static void _CleanupDropSnapshots(',
        'LRESULT MsgDropFiles('
    )) {
        # Keep the slot so the index ranges below stay valid.
        if ($startupSnapshotText -and $snapshotHelpers -contains $signature) { ''; continue }
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($signature -eq 'static bool _IsDropSnapshotPath(') {
            $start = $source.IndexOf($signature, $source.IndexOf('static std::vector<std::wstring> s_dropSnapshots;', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        }
        if ($signature -eq 'static bool _RegisterDropSnapshot(' -or $signature -eq 'static void _CleanupDropSnapshots(') {
            $start = $source.IndexOf($signature, $source.IndexOf('static std::vector<std::wstring> s_dropSnapshots;', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        }
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $dropStateStart = $source.IndexOf('struct DropEntry {', [StringComparison]::Ordinal)
    $dropStateEnd = $source.IndexOf('//=============================================================================', $dropStateStart, [StringComparison]::Ordinal)
    if ($dropStateStart -lt 0 -or $dropStateEnd -lt 0) { throw 'Missing drop preparation state' }
    Set-Content -LiteralPath (Join-Path $temp 'DropPaths.inc') -Encoding utf8 -Value @(
        '#define DROP_SNAPSHOT_SUBDIR L"Notepad3\\drops"',
        ($dropFunctions[0..6] -join "`n"),
        'static std::vector<std::wstring> s_dropSnapshots;',
        ($dropFunctions[7..9] -join "`n"),
        $source.Substring($dropStateStart, $dropStateEnd - $dropStateStart),
        $dropFunctions[10]
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /DDROP_DISPATCH_TEXT=$([int]$dropLookupText) /std:c++20 /EHsc `"$PSScriptRoot\TestDropPaths.cpp`" PathLib.obj DynStrg.obj /Fe:TestDropPaths.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Drop path test build failed' }
    & (Join-Path $temp 'TestDropPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Drop path tests failed: $LASTEXITCODE" }

    if ($source.Contains('static void _RememberSaveCopyDirectory(')) {
    $hasDefaultDirectoryHelper = $source.Contains('static DWORD _SetDefaultDirectoryFromFile(')
    $saveSelectionHandle = $source.Contains('static HPATHL _SaveDialogSelectedPath(')
    $saveCopyText = $source.Contains('static void _RememberSaveCopyDirectory(std::wstring& lastCopyDirectory, LPCWSTR file)')
    $standardSaveDialog = $saveSelectionHandle -or $saveCopyText
    $saveCopySignatures = @('static void _PrepareSaveDialogDirectory(', 'static void _RememberSaveCopyDirectory(')
    if ($saveSelectionHandle) { $saveCopySignatures += 'static HPATHL _SaveDialogSelectedPath(' }
    if ($hasDefaultDirectoryHelper) { $saveCopySignatures += 'static DWORD _SetDefaultDirectoryFromFile(' }
    $saveCopyFunctions = foreach ($signature in $saveCopySignatures) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'SaveCopyDirectory.inc') -Encoding utf8 -Value @(
        "#define HAS_DEFAULT_DIRECTORY_HELPER $([int]$hasDefaultDirectoryHelper)",
        "#define STANDARD_DIRECTORY_CACHE $([int]$saveCopyFunctions[1].Contains('Path_DirectoryView'))",
        "#define STANDARD_SAVE_DIALOG_TEXT $([int]$standardSaveDialog)",
        "#define SAVE_COPY_DIRECTORY_TEXT $([int]$saveCopyText)",
        ($saveCopyFunctions -join "`n")
    )
    $launchStart = $source.IndexOf('    case IDM_FILE_LAUNCH: {', [StringComparison]::Ordinal)
    $launchEnd = $source.IndexOf('    case IDM_FILE_EXPLORE_DIR:', $launchStart, [StringComparison]::Ordinal)
    if ($launchStart -lt 0 -or $launchEnd -lt 0) { throw 'Missing file launch command' }
    $launchCommand = $source.Substring($launchStart, $launchEnd - $launchStart)
    Set-Content -LiteralPath (Join-Path $temp 'FileLaunchCommand.inc') -Encoding utf8 -Value @(
        "#define STANDARD_FILE_LAUNCH $([int]$launchCommand.Contains('Path_DirectoryView'))",
        'static void TestFileLaunch(HWND hwnd) { switch (IDM_FILE_LAUNCH) {',
        $launchCommand,
        '} }'
    )
    $runStart = $source.IndexOf('    case IDM_FILE_RUN: {', [StringComparison]::Ordinal)
    $runEnd = $source.IndexOf('    case IDM_FILE_OPENWITH:', $runStart, [StringComparison]::Ordinal)
    if ($runStart -lt 0 -or $runEnd -lt 0) { throw 'Missing file Run command' }
    $runCommand = $source.Substring($runStart, $runEnd - $runStart)
    Set-Content -LiteralPath (Join-Path $temp 'FileRunCommand.inc') -Encoding utf8 -Value @(
        "#define STANDARD_FILE_RUN $([int]$runCommand.Contains('Path_AppendQuotedSpaces'))",
        'static void TestFileRun(HWND hwnd) { switch (IDM_FILE_RUN) {',
        $runCommand,
        '} }'
    )
    $fileSaveStart = $source.IndexOf('bool FileSave(FileSaveFlags fSaveFlags)', [StringComparison]::Ordinal)
    $promptStart = $source.IndexOf('        // File or "Untitled" ...', $fileSaveStart, [StringComparison]::Ordinal)
    $promptEnd = $source.IndexOf('        bool const  bDiscardOptOut', $promptStart, [StringComparison]::Ordinal)
    if ($fileSaveStart -lt 0 -or $promptStart -lt 0 -or $promptEnd -lt 0) { throw 'Missing save confirmation path preparation' }
    $prompt = $source.Substring($promptStart, $promptEnd - $promptStart)
    Set-Content -LiteralPath (Join-Path $temp 'SavePrompt.inc') -Encoding utf8 -Value @(
        "#define STANDARD_SAVE_PROMPT $([int]$prompt.Contains('Path_DirectoryView'))",
        'static bool TestSavePromptText() {',
        $prompt,
        'StringCchCopyW(savePrompt, COUNTOF(savePrompt), wchFileName); return true;',
        '}'
    )
    $fileLoadStart = $source.IndexOf('static bool _FileLoad(LPCWSTR path,', [StringComparison]::Ordinal)
    $fileLoadLocal = $source.Contains('    // Reserved before the save prompt, so that storing the loaded path')
    $openPathText = $fileLoadLocal -or $source.Contains('static bool _PrepareOpenPath(')
    $fileLoadText = if ($fileLoadStart -ge 0) {
        $copySignature = if ($fileLoadLocal) { '' } elseif ($openPathText) { 'static bool _PrepareOpenPath(' } else { 'static HPATHL _CopyPathText(' }
        $dialogSignature = if ($openPathText) { '' } else { 'static bool _OpenFileDlgPath(' }
        $functions = foreach ($signature in @('static bool _ReservePathText(', 'static void _SetCurrentFile(',
                                              $copySignature, 'bool FileIO(bool fLoad, LPCWSTR path,',
                                              $dialogSignature, 'bool FileLoad(LPCWSTR path,', 'bool FileReload(')) {
            if (!$signature) { ''; continue }
            $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
            if ($start -lt 0) { throw "Missing $signature" }
            $body = $source.IndexOf('{', $start)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing end of $signature" }
            $source.Substring($start, $body + $end.Index + 1 - $start)
        }
        # Fragments stay in production order: the path is read only after the save prompt.
        $prepareEnd = if ($openPathText) { '    if (!bReloadFile && Path_StrgComparePathText(' } else { '    Path_NormalizeExText(hopen_file' }
        $ranges = @(
            @('    if (!(fLoadFlags & FLF_DontSave)) {', '    EditBookmarkResetNavigation();'),
            @('    // Read only after the save prompt', $prepareEnd))
        if ($fileLoadLocal) { $ranges = @(, @('    // Reserved before the save prompt', '    bool fSuccess = false;')) + $ranges }
        $fragments = foreach ($range in $ranges) {
            $start = $source.IndexOf($range[0], $fileLoadStart, [StringComparison]::Ordinal)
            $end = if ($start -ge 0) { $source.IndexOf($range[1], $start, [StringComparison]::Ordinal) } else { -1 }
            if ($start -lt 0 -or $end -lt 0) { throw "Missing FileLoad fragment $($range[0])" }
            $source.Substring($start, $end - $start)
        }
        # The public FileLoad/FileReload wrappers call a _FileLoad that records the prepared path.
        if ($fileLoadLocal) {
        @('#define STANDARD_FILE_LOAD_TEXT 1', '#define OPEN_PATH_TEXT 1') + $functions[0..4] + @(
            'static std::wstring testLoadedPath;',
            'static size_t testReservedCapacity;',
            'static bool TestLoadPath(LPCWSTR path, FileLoadFlags fLoadFlags) {',
            'bool const bReloadFile = (fLoadFlags & FLF_Reload);') + $fragments + @(
            'testReservedCapacity = loadedPath.capacity(); testLoadedPath = openPath; return true;', '}',
            'static bool _FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos, const DocLn) {',
            'testLoadedPath.clear(); return TestLoadPath(path, fLoadFlags); }') + $functions[5..6]
        } elseif ($openPathText) {
        @('#define STANDARD_FILE_LOAD_TEXT 1', '#define OPEN_PATH_TEXT 1') + $functions[0..4] + @(
            'static bool TestLoadPath(LPCWSTR path, FileLoadFlags fLoadFlags, std::wstring& openPath) {',
            'bool const bReloadFile = (fLoadFlags & FLF_Reload);') + $fragments + @('return true;', '}',
            'static std::wstring testLoadedPath;',
            'static size_t testReservedCapacity;',
            'static bool _FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos, const DocLn, std::wstring& loadedPath, std::wstring& openPath) {',
            'testReservedCapacity = loadedPath.capacity();',
            'bool const ok = TestLoadPath(path, fLoadFlags, openPath);',
            'testLoadedPath = ok ? openPath : L""; return ok; }') + $functions[5..6]
        } else {
        @('#define STANDARD_FILE_LOAD_TEXT 1', '#define OPEN_PATH_TEXT 0') + $functions[0..4] + @(
            'static bool TestLoadPath(LPCWSTR path, FileLoadFlags fLoadFlags, HPATHL* result) {',
            'bool const bReloadFile = (fLoadFlags & FLF_Reload);') + $fragments + @('*result = hopen_file; return true;', '}',
            'static std::wstring testLoadedPath;',
            'static size_t testReservedCapacity;',
            'static bool _FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos, const DocLn, std::wstring& loadedPath) {',
            'testReservedCapacity = loadedPath.capacity();',
            'HPATHL loaded = nullptr; bool const ok = TestLoadPath(path, fLoadFlags, &loaded);',
            'testLoadedPath = (ok && loaded) ? Path_Get(loaded) : L""; Path_Release(loaded); return ok; }') + $functions[5..6]
        }
    } else { @('#define STANDARD_FILE_LOAD_TEXT 0', '#define OPEN_PATH_TEXT 0') }
    Set-Content -LiteralPath (Join-Path $temp 'FileLoadPath.inc') -Encoding utf8 -Value $fileLoadText
    $editSource = Get-Content -LiteralPath (Join-Path $root 'src\Edit.cpp') -Raw
    $atomic = [regex]::Match($editSource, '(?ms)^static bool _PrepareAtomicSaveTemporaryFile\(.*?^\}')
    if (!$atomic.Success) { throw 'Missing atomic save directory preparation' }
    $atomicStart = $editSource.IndexOf('        // Create temp file in same directory as target', [StringComparison]::Ordinal)
    if ($atomicStart -lt 0) { throw 'Missing atomic save setup' }
    $atomicEnd = [regex]::Match($editSource.Substring($atomicStart), '(?m)^    \}\r?$')
    if (!$atomicEnd.Success) { throw 'Missing atomic save setup end' }
    Set-Content -LiteralPath (Join-Path $temp 'AtomicDirectory.inc') -Encoding utf8 -Value @(
        '#define STANDARD_ATOMIC_DIRECTORY 1',
        $atomic.Value,
        'static bool TestAtomicDirectory(HPATHL target) {',
        'LPCWSTR const path = Path_Get(target);',
        'WCHAR wchTempFile[MAX_PATH_EXPLICIT + 1] = {}; bool bUseTempFile = false;',
        $editSource.Substring($atomicStart, $atomicEnd.Index),
        'return bUseTempFile;',
        '}'
    )
    $clipStart = $source.IndexOf('    case IDM_EDIT_INSERT_FILENAME:', [StringComparison]::Ordinal)
    $clipEnd = $source.IndexOf('    case IDM_EDIT_INSERT_GUID:', $clipStart, [StringComparison]::Ordinal)
    if ($clipStart -lt 0 -or $clipEnd -lt 0) { throw 'Missing path clipboard commands' }
    $clipCommand = $source.Substring($clipStart, $clipEnd - $clipStart)
    $trayStart = $source.IndexOf('void SetNotifyIconTitle(', [StringComparison]::Ordinal)
    $trayBody = $source.IndexOf('{', $trayStart)
    $trayEnd = [regex]::Match($source.Substring($trayBody), '(?m)^}')
    if ($trayStart -lt 0 -or !$trayEnd.Success) { throw 'Missing tray title function' }
    $directoryStart = $source.IndexOf('static void _CopyCurrentDirectory(', [StringComparison]::Ordinal)
    $directoryHelper = if ($directoryStart -ge 0) {
        $directoryBody = $source.IndexOf('{', $directoryStart)
        $directoryEnd = [regex]::Match($source.Substring($directoryBody), '(?m)^}')
        if (!$directoryEnd.Success) { throw 'Missing clipboard directory helper end' }
        $source.Substring($directoryStart, $directoryBody + $directoryEnd.Index + 1 - $directoryStart)
    } else { '' }
    Set-Content -LiteralPath (Join-Path $temp 'CurrentFileDisplay.inc') -Encoding utf8 -Value @(
        "#define STANDARD_CLIPBOARD_PATH $([int]($directoryStart -ge 0))",
        $directoryHelper,
        'static void TestPathClipboard(HWND hwnd, int iLoWParam) { switch (iLoWParam) {',
        $clipCommand,
        '} }',
        $source.Substring($trayStart, $trayBody + $trayEnd.Index + 1 - $trayStart)
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestSaveCopyDirectory.cpp`" PathLib.obj DynStrg.obj /Fe:TestSaveCopyDirectory.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Save Copy directory test build failed' }
    & (Join-Path $temp 'TestSaveCopyDirectory.exe')
    if ($LASTEXITCODE -ne 0) { throw "Save Copy directory tests failed: $LASTEXITCODE" }
    } elseif ($Notepad3Source -eq (Join-Path $root 'src\Notepad3.cpp')) {
        throw 'Missing Save Copy directory migration'
    } else {
        Write-Host 'Skipping Save Copy directory tests for alternate legacy source.'
    }

    if ($source.Contains('FileMRUDlg(hwnd, filePath)')) {
        $recentStart = $source.IndexOf('    case IDM_FILE_RECENT:', [StringComparison]::Ordinal)
        $recentEnd = $source.IndexOf('    case IDM_FILE_EXIT:', $recentStart, [StringComparison]::Ordinal)
        if ($recentStart -lt 0 -or $recentEnd -lt 0) { throw 'Missing recent file command' }
        $recentCommand = $source.Substring($recentStart, $recentEnd - $recentStart)
        $recentText = [int]!$recentCommand.Contains('_CopyStartupPath(filePath)')
        $copyHelpers = ''
        if (!$recentText) {
            # _CopyPathText directly precedes _CopyStartupPath; take both.
            $copyStart = $source.IndexOf('static HPATHL _CopyPathText(', [StringComparison]::Ordinal)
            $copyBody = $source.IndexOf('{', $source.IndexOf('static HPATHL _CopyStartupPath(', [StringComparison]::Ordinal))
            $copyEnd = [regex]::Match($source.Substring($copyBody), '(?m)^}')
            if ($copyStart -lt 0 -or !$copyEnd.Success) { throw 'Missing recent file copy helpers' }
            $copyHelpers = $source.Substring($copyStart, $copyBody + $copyEnd.Index + 1 - $copyStart)
        }
        Set-Content -LiteralPath (Join-Path $temp 'RecentFileCommand.inc') -Encoding utf8 -Value @(
            $copyHelpers,
            'static void TestRecentFileCommand(HWND hwnd) { switch (IDM_FILE_RECENT) {',
            $recentCommand, '} }'
        )
        & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /DRECENT_PATH_TEXT=$recentText /I`"$temp`" `"$PSScriptRoot\TestRecentFileCommand.cpp`" /Fe:TestRecentFileCommand.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Recent file command test build failed' }
        & (Join-Path $temp 'TestRecentFileCommand.exe')
        if ($LASTEXITCODE -ne 0) { throw "Recent file command tests failed: $LASTEXITCODE" }
    } elseif ($Notepad3Source -eq (Join-Path $root 'src\Notepad3.cpp')) {
        throw 'Missing recent file result migration'
    } else {
        Write-Host 'Skipping recent file result tests for alternate legacy source.'
    }

    if ($source.Contains('static bool _SetToolbarBitmapPath(std::wstring& target, LPCWSTR path)')) {
    $toolbarFunctions = foreach ($signature in @('static bool _SetToolbarBitmapPath(', 'static void _UpdateToolbarBitmapVariant(', 'bool SelectExternalToolBar(', 'static HBITMAP _LoadConfiguredToolbarBitmap(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $config = Get-Content -LiteralPath (Join-Path $root 'src\Config\Config.cpp') -Raw
    $start = $config.IndexOf('static void _AssignAdvancedSetting(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing settings assignment helper' }
    $body = $config.IndexOf('{', $start)
    $end = [regex]::Match($config.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing settings assignment helper end' }
    $assignment = $config.Substring($start, $body + $end.Index + 1 - $start)
    $start = $config.IndexOf('    IniSectionGetStringNoQuotes(ToolbarImg_Section, L"BitmapDefault"', [StringComparison]::Ordinal)
    $end = $config.IndexOf('    // --------------------------------------------------------------------------', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing toolbar settings load' }
    $load = $config.Substring($start, $end - $start)
    $start = $source.IndexOf('    HBITMAP hbmp = NULL;', $source.IndexOf('void CreateBars(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
    $end = $source.IndexOf('    // use copy for alphablend', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing toolbar default rendering block' }
    $render = $source.Substring($start, $end - $start)
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarPaths.inc') -Encoding utf8 -Value @(
        $assignment, ($toolbarFunctions -join "`n"),
        'static void LoadToolbarSettings() { WCHAR buffer[32768] = {}; WCHAR* pPathBuffer = buffer; LPCWSTR ToolbarImg_Section = L"Toolbar Images";',
        $load, '}',
        'static void TestRenderToolbar() { bool bDirtyFlag = false; HINSTANCE hInstance = nullptr;',
        $render, '(void)hbmpCopy; renderDirty = bDirtyFlag; renderBitmap = hbmp; }'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestToolbarPaths.cpp`" /Fe:TestToolbarPaths.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Toolbar path test build failed' }
    & (Join-Path $temp 'TestToolbarPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Toolbar path tests failed: $LASTEXITCODE" }

    $definitions = [regex]::Match($source, '(?ms)^extern "C\+\+" \{\r?\nstd::wstring g_tchToolbarBitmap;\r?\nstd::wstring g_tchToolbarBitmapHot;\r?\nstd::wstring g_tchToolbarBitmapDisabled;\r?\n\}')
    $declarations = [regex]::Match($config, '(?ms)^extern std::wstring g_tchToolbarBitmap;\r?\nextern std::wstring g_tchToolbarBitmapHot;\r?\nextern std::wstring g_tchToolbarBitmapDisabled;')
    if (!$definitions.Success -or !$declarations.Success) { throw 'Missing toolbar cross-unit declarations' }
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarDefinitions.cpp') -Encoding utf8 -Value @(
        '#include <string>', 'extern "C" {', $definitions.Value, '}'
    )
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarDeclarations.cpp') -Encoding utf8 -Value @(
        '#include <string>', $declarations.Value,
        'int main() { return g_tchToolbarBitmap.empty() && g_tchToolbarBitmapHot.empty() && g_tchToolbarBitmapDisabled.empty() ? 0 : 1; }'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc ToolbarDefinitions.cpp ToolbarDeclarations.cpp /Fe:TestToolbarLink.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Toolbar cross-unit link failed' }
    & (Join-Path $temp 'TestToolbarLink.exe')
    if ($LASTEXITCODE -ne 0) { throw "Toolbar cross-unit test failed: $LASTEXITCODE" }
    } elseif ($Notepad3Source -eq (Join-Path $root 'src\Notepad3.cpp')) {
        throw 'Missing toolbar path migration'
    } else {
        Write-Host 'Skipping toolbar path tests for alternate legacy source.'
    }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
