param(
    [string]$PathLibSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$PathLibSource) { $PathLibSource = Join-Path $root 'src\PathLib.cpp' }
$PathLibSource = (Resolve-Path -LiteralPath $PathLibSource).Path
$source = Get-Content -LiteralPath $PathLibSource -Raw
$hasRawAttributes = [int]$source.Contains('Path_GetFileAttributesExPath(')
$hasMRUPaths = [int]$source.Contains('Path_FindFileNamePath(')
$hasModuleText = [int]$source.Contains('Path_GetModuleFilePathText(')
$hasAppDirectoryText = [int]$source.Contains('Path_GetAppDirectoryText(')
$hasCurrentDirectoryText = [int]$source.Contains('Path_GetCurrentDirectoryText(')
$hasRelativePathText = [int]$source.Contains('Path_IsRelativePath(')
$hasRootRelativePathText = [int]$source.Contains('Path_IsRootRelativePath(')
$hasExtensionText = [int]$source.Contains('Path_FindExtensionPath(')
$hasAppendText = [int]$source.Contains('Path_AppendText(')
$hasTransformText = [int]$source.Contains('Path_CanonicalizeText(')
$hasKnownFolderFailure = [int]$source.Contains('std::wstring& output, bool* failed)')
$hasDropPathText = [int]$source.Contains('Path_DeleteFilePath(')
$hasIniPathText = [int]$source.Contains('Path_RenameExtensionText(')
$options = if ([IO.Path]::GetExtension($PathLibSource) -eq '.cpp') { '/std:c++20 /EHa' } else { '/std:c17' }
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-pathlib-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = "/I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE /DHAS_RAW_ATTRIBUTES=$hasRawAttributes /DHAS_MRU_PATHS=$hasMRUPaths /DHAS_MODULE_TEXT=$hasModuleText /DHAS_APP_DIRECTORY_TEXT=$hasAppDirectoryText /DHAS_CURRENT_DIRECTORY_TEXT=$hasCurrentDirectoryText /DHAS_RELATIVE_PATH_TEXT=$hasRelativePathText /DHAS_ROOT_RELATIVE_PATH_TEXT=$hasRootRelativePathText /DHAS_EXTENSION_TEXT=$hasExtensionText /DHAS_APPEND_TEXT=$hasAppendText /DHAS_TRANSFORM_TEXT=$hasTransformText /DHAS_KNOWN_FOLDER_FAILURE=$hasKnownFolderFailure /DHAS_DROP_PATH_TEXT=$hasDropPathText /DHAS_INI_PATH_TEXT=$hasIniPathText $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options /FI`"$PSScriptRoot\TestPathLibEnvFaults.h`" `"$PathLibSource`" /Fo:PathLib.obj && cl /c $flags /std:c++20 /EHa /FI`"$PSScriptRoot\TestDynStrgFaults.h`" `"$root\src\DynStrg.cpp`" /Fo:DynStrg.obj && cl /c $flags /std:c++20 /EHa `"$PSScriptRoot\TestPathLibCpp.cpp`" /Fo:TestPathLibCpp.obj && cl /c $flags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" /Fo:TestSettings.obj && cl $flags /std:c17 `"$PSScriptRoot\TestPathLib.c`" PathLib.obj DynStrg.obj TestPathLibCpp.obj TestSettings.obj /Fe:TestPathLib.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'PathLib test build failed' }
    & (Join-Path $temp 'TestPathLib.exe')
    if ($LASTEXITCODE -ne 0) { throw 'PathLib tests failed' }

    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestPathBrowse.cpp`" PathLib.obj DynStrg.obj TestPathLibCpp.obj TestSettings.obj /Fe:TestPathBrowse.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Directory browse test build failed' }
    & (Join-Path $temp 'TestPathBrowse.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Directory browse tests failed' }

    $config = Get-Content -LiteralPath (Join-Path $root 'src\Config\Config.cpp') -Raw
    $deleterStart = $config.IndexOf('struct SettingsPathDeleter {', [StringComparison]::Ordinal)
    $deleter = ''
    if ($deleterStart -ge 0) {
        $deleterEnd = $config.IndexOf('};', $deleterStart, [StringComparison]::Ordinal)
        if ($deleterEnd -lt 0) { throw 'Missing SettingsPathDeleter end' }
        $deleter = $config.Substring($deleterStart, $deleterEnd + 2 - $deleterStart)
    }
    $functions = @('static bool _PrepareDefaultDirectory(', 'static void _LoadRedirectDefaultDirectory(', 'static bool _LoadToolSetting(', 'static bool _LoadDirectorySetting(', 'static bool _SavePathSettingText(', 'static bool _MRU_FindPathChecked(', 'bool MRU_FindPath(',
        'static bool _MRU_StorePath(', 'extern "C++" bool MRU_AddPathChecked(', 'bool MRU_AddPath(',
        'bool MRU_Load(', 'bool MRU_MergeSave(', 'extern "C" void AddFilePathToRecentDocs(')
    $extracted = foreach ($name in $functions) {
        $marker = $config.IndexOf($name, [StringComparison]::Ordinal)
        if ($marker -lt 0) { throw "Missing $name" }
        $start = $config.LastIndexOf("`n", $marker) + 1
        $body = $config.IndexOf('{', $marker)
        $end = [regex]::Match($config.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end for $name" }
        $config.Substring($start, $body + $end.Index + 1 - $start)
    }
    $iniPathText = [int]$config.Contains('static void _LoadRedirectDefaultDirectory(LPCWSTR ini)')
    Set-Content -LiteralPath (Join-Path $temp 'Persistence.inc') -Encoding utf8 -Value ("#define INI_PATH_TEXT $iniPathText`n" + $deleter + "`n`n" + ($extracted -join "`n`n"))
    $directorySaveStart = $config.IndexOf('    if (StringCchCompareXI(Settings.OpenWithDir.c_str()', [StringComparison]::Ordinal)
    if ($directorySaveStart -lt 0) { throw 'Missing directory settings save block' }
    $directorySaveEnd = $config.IndexOf('    SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, PathNameFormat);', $directorySaveStart, [StringComparison]::Ordinal)
    if ($directorySaveEnd -lt 0) { throw 'Missing directory settings save block end' }
    Set-Content -LiteralPath (Join-Path $temp 'DirectorySettingsSave.inc') -Encoding utf8 -Value $config.Substring($directorySaveStart, $directorySaveEnd - $directorySaveStart)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestPathPersistence.cpp`" PathLib.obj DynStrg.obj TestPathLibCpp.obj /Fe:TestPathPersistence.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Persistence test build failed' }
    & (Join-Path $temp 'TestPathPersistence.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Persistence tests failed' }

    $typeDefs = Get-Content -LiteralPath (Join-Path $root 'src\TypeDefs.h') -Raw
    $standardFallback = [int]($typeDefs -match 'std::wstring\s+IniFileDefault;')
    $fallbackSignatures = @('static DWORD _ReadIniRedirect(', 'static bool _HandleIniFileRedirect(', 'DWORD FindIniFile(', 'DWORD TestIniFile(', 'void CmdSaveSettingsNow(')
    if (!$iniPathText) { $fallbackSignatures = @('static HPATHL _CopyIniFile(', 'static DWORD _StoreIniFile(') + $fallbackSignatures }
    if ($standardFallback) { $fallbackSignatures = @('static void _SetIniFileFallback(') + $fallbackSignatures }
    $fallbackFunctions = foreach ($signature in $fallbackSignatures) {
        $start = $config.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $config.IndexOf('{', $start)
        $end = [regex]::Match($config.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $config.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'IniFallback.inc') -Encoding utf8 -Value @(
        "#define STANDARD_INI_FALLBACK $standardFallback",
        "#define INI_MODULE_DIRECTORY_TEXT $([int]$config.Contains('SetEnvironmentVariableW(NOTEPAD3_MODULE_DIR_ENV_VAR, Paths.ModuleDirectory.c_str())'))",
        ($fallbackFunctions -join "`n")
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /DINI_PATH_TEXT=$iniPathText /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestIniFallback.cpp`" PathLib.obj DynStrg.obj TestPathLibCpp.obj /Fe:TestIniFallback.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'INI fallback test build failed' }
    & (Join-Path $temp 'TestIniFallback.exe')
    if ($LASTEXITCODE -ne 0) { throw 'INI fallback tests failed' }

    $start = $source.IndexOf('bool PTHAPI Path_CreateDeskLnk(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing Path_CreateDeskLnk' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing Path_CreateDeskLnk end' }
    $function = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'DesktopLink.inc') -Encoding utf8 -Value $function
    Set-Content -LiteralPath (Join-Path $temp 'DesktopLinkMode.inc') -Encoding utf8 -Value "#define STANDARD_DESKTOP_LINK $([int]$function.Contains('std::wstring'))"
    Add-Content -LiteralPath (Join-Path $temp 'DesktopLinkMode.inc') -Encoding utf8 -Value "#define STANDARD_DESKTOP_FILENAME $([int]$function.Contains('std::wstring lnkfile'))"
    Add-Content -LiteralPath (Join-Path $temp 'DesktopLinkMode.inc') -Encoding utf8 -Value "#define DESKTOP_MODULE_TEXT $([int]$function.Contains('Path_GetModuleFilePathText'))"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestDesktopLink.cpp`" PathLib.obj DynStrg.obj TestPathLibCpp.obj /Fe:TestDesktopLink.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Desktop shortcut test build failed' }
    & (Join-Path $temp 'TestDesktopLink.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Desktop shortcut tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
