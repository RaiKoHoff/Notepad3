param(
    [string]$StylesSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$StylesSource) { $StylesSource = Join-Path $root 'src\Styles.cpp' }
$StylesSource = (Resolve-Path -LiteralPath $StylesSource).Path
$options = if ([IO.Path]::GetExtension($StylesSource) -eq '.cpp') { '/std:c++20 /EHa' } else { '/std:c17' }
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-styles-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $StylesSource -Raw
    $registry = [regex]::Match($source, '(?ms)^static PEDITLEXER g_pLexArray\[\] = \{.*?^\};')
    if (!$registry.Success) { throw 'Missing lexer registry' }
    $functions = foreach ($name in @('Style_StrHasAttributeEx', 'Style_StrHasAttribute', 'Style_SniffShebang', 'Style_MatchLexer', 'Style_WildcardMatchLexer', '_style_copy', '_style_dtor')) {
        $start = [regex]::Match($source, "(?m)^(?:static\s+)?(?:__forceinline\s+)?(?:bool|void|PEDITLEXER)\s+$name\(")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $selection = Join-Path $temp ('StyleSelection' + [IO.Path]::GetExtension($StylesSource))
    $selectionSource = @(
        '#ifdef __cplusplus', 'extern "C" {', '#endif',
        '#include "Helpers.h"', '#include "Styles.h"',
        $registry.Value, ($functions -join "`n"),
        'LPWSTR Style_TestCopy(LPCWSTR input) { LPWSTR output = NULL; _style_copy(&output, &input); return output; }',
        'void Style_TestFree(LPWSTR* value) { _style_dtor(value); }',
        '#ifdef __cplusplus', '}', '#endif'
    )
    Set-Content -LiteralPath $selection -Value $selectionSource -Encoding utf8
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = '/I"%~2\src" /I"%~2\scintilla\include" /I"%~2\lexilla" /I"%~2\lexilla\include"'
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    $lexerSources = @(Get-ChildItem -LiteralPath (Join-Path $root 'src\StyleLexers') -Filter 'styleLex*.cpp' -File)
    $commands = @('@echo off', "cl /c $flags $options `"%~1`" /Fo:Styles.obj || exit /b 1")
    $objects = @('Styles.obj')
    for ($i = 0; $i -lt $lexerSources.Count; ++$i) {
        $object = "Lexer$i.obj"
        $relative = $lexerSources[$i].FullName.Substring($root.Length)
        $commands += "cl /c $flags /std:c++20 /EHa `"%~2$relative`" /Fo:$object || exit /b 1"
        $objects += $object
    }
    $commands += "cl $flags /std:c17 `"%~2\test\test_harness\TestStyles.c`" $($objects -join ' ') /Fe:TestStyles.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shlwapi.lib"
    $buildScript = Join-Path $temp 'BuildStyles.cmd'
    Set-Content -LiteralPath $buildScript -Value $commands -Encoding utf8
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && call `"$buildScript`" `"$selection`" `"$root`""
    if ($LASTEXITCODE -ne 0) { throw 'Styles test build failed' }
    & (Join-Path $temp 'TestStyles.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Styles tests failed' }

    $themeFunctions = foreach ($signature in @('static bool _PrepareThemeFilter(', 'bool Style_Import(', 'bool Style_Export(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) {
            if ($signature -eq 'static bool _PrepareThemeFilter(') { continue }
            throw "Missing $signature"
        }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'ThemeDialogs.inc') -Encoding utf8 -Value ($themeFunctions -join "`n")
    $standardFilter = $source.Contains('static bool _PrepareThemeFilter(')
    Set-Content -LiteralPath (Join-Path $temp 'ThemeDialogsMode.inc') -Encoding utf8 -Value "#define STANDARD_THEME_FILTER $([int]$standardFilter)"
    $textThemeDialog = [int]($source.Contains('FileOpenDlg(hwnd, filePath, lpInitDir') -or $source.Contains('FileOpenDlg(hwnd, filePath, themesDir.c_str()'))
    Add-Content -LiteralPath (Join-Path $temp 'ThemeDialogsMode.inc') -Encoding utf8 -Value "#define TEXT_THEME_DIALOG $textThemeDialog"
    $textThemeDirectory = [int]$source.Contains('static void _EnsureThemesDirectory(std::wstring&')
    Add-Content -LiteralPath (Join-Path $temp 'ThemeDialogsMode.inc') -Encoding utf8 -Value "#define TEXT_THEME_DIRECTORY $textThemeDirectory"
    $themeIncludes = "/I`"$temp`" /I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $themeFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $themeIncludes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $themeFlags /std:c++20 /EHa `"$root\src\DynStrg.cpp`" /Fo:DynStrg.obj && cl $themeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestThemeDialogs.cpp`" DynStrg.obj /Fe:TestThemeDialogs.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib user32.lib shlwapi.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Theme dialog test build failed' }
    & (Join-Path $temp 'TestThemeDialogs.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Theme dialog tests failed' }

    if ($source.Contains('static bool _BuildThemesDirectoryPath(std::wstring&')) {
        $themePathText = [int]!$source.Contains('static HPATHL _CopyThemePath(')
        $tableStart = $source.IndexOf('struct THEMEFILES {', [StringComparison]::Ordinal)
        $tableEnd = $source.IndexOf('static THEMEFILES Theme_Files[25] = {};', $tableStart, [StringComparison]::Ordinal)
        if ($tableStart -lt 0 -or $tableEnd -lt 0) { throw 'Missing theme table' }
        $table = $source.Substring($tableStart, $tableEnd + 'static THEMEFILES Theme_Files[25] = {};'.Length - $tableStart)
        $pathFunctions = foreach ($signature in @('unsigned ThemeItems_CountOf(', 'void ThemesItems_Init(', 'void ThemesItems_Release(',
                'unsigned ThemesItems_MaxIndex(', 'static bool _BuildThemesDirectoryPath(std::wstring&', 'static HPATHL _CopyThemePath(',
                'static void _FillThemesMenuTable(', 'bool Style_DynamicThemesMenuCmd(', 'bool Style_ImportTheme(', 'void Style_SaveSettings(')) {
            if ($themePathText -and $signature -eq 'static HPATHL _CopyThemePath(') { continue }
            $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
            if ($start -lt 0) { throw "Missing $signature" }
            $body = $source.IndexOf('{', $start)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing end of $signature" }
            $source.Substring($start, $body + $end.Index + 1 - $start)
        }
        $importStart = $source.IndexOf('static bool _Style_ImportFromFile(LPCWSTR path, bool* preparationFailed)', $source.IndexOf('bool Style_ImportFromFile(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        $importBody = $source.IndexOf('{', $importStart)
        $importEnd = [regex]::Match($source.Substring($importBody), '(?m)^}')
        if ($importStart -lt 0 -or !$importEnd.Success) { throw 'Missing theme file import' }
        $importFunction = $source.Substring($importStart, $importBody + $importEnd.Index + 1 - $importStart).Replace('static bool _Style_ImportFromFile(', 'static bool TestRealImport(')
        $exportStart = $source.IndexOf('static bool _Style_ExportToFile(LPCWSTR path, bool bForceAll, bool* preparationFailed)', $source.IndexOf('bool Style_ExportToFile(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        $exportBody = $source.IndexOf('{', $exportStart)
        $exportEnd = [regex]::Match($source.Substring($exportBody), '(?m)^}')
        if ($exportStart -lt 0 -or !$exportEnd.Success) { throw 'Missing theme file export' }
        $exportFunction = $source.Substring($exportStart, $exportBody + $exportEnd.Index + 1 - $exportStart).Replace('static bool _Style_ExportToFile(', 'static bool TestRealExport(')
        Set-Content -LiteralPath (Join-Path $temp 'ThemePaths.inc') -Encoding utf8 -Value ($table + "`n" + ($pathFunctions -join "`n") + "`n" + $importFunction + "`n" + $exportFunction)
        & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $themeFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $themeFlags /std:c++20 /EHa /FI`"$PSScriptRoot\TestDynStrgFaults.h`" `"$root\src\DynStrg.cpp`" /Fo:DynStrgFaults.obj && cl $themeFlags /DTHEME_PATH_TEXT=$themePathText /std:c++20 /EHsc `"$PSScriptRoot\TestThemePaths.cpp`" PathLib.obj DynStrgFaults.obj /Fe:TestThemePaths.exe /link /OPT:REF shell32.lib shlwapi.lib pathcch.lib ole32.lib uuid.lib user32.lib"
        if ($LASTEXITCODE -ne 0) { throw 'Theme path test build failed' }
        & (Join-Path $temp 'TestThemePaths.exe')
        if ($LASTEXITCODE -ne 0) { throw 'Theme path tests failed' }
    }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
