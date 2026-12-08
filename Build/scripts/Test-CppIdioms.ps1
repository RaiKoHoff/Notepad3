<#
.SYNOPSIS
    Checks the first-party C++ idioms of Notepad3 and MiniPath with clang-tidy.
.DESCRIPTION
    Runs Visual Studio's bundled clang-tidy with src\.clang-tidy and minipath\.clang-tidy on every
    first-party .cpp file, for x64 Release and x86 Debug defines, so both architectures and _DEBUG code
    are seen. Vendored .cpp files are not passed (see the agent-trail source layout); vendored headers
    are excluded by the configs. A second pass runs the byte-wise memory checks with --system-headers,
    which ZeroMemory and CopyMemory need as SDK macros. Exit 1 on any finding or compile error.
.PARAMETER Fix
    Apply clang-tidy's fixes. Review them: modernize-use-using can drop const qualifiers.
.PARAMETER Path
    Check these .cpp files with the src project's flags instead of the first-party sources.
#>
param(
    [switch]$Fix,
    [string[]]$Path
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$tidy = Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang-tidy.exe'
if (!(Test-Path -LiteralPath $tidy)) { Write-Host "ERROR  clang-tidy not found: $tidy (Visual Studio component 'C++ Clang tools')"; exit 1 }

$common = @('UNICODE', '_UNICODE', 'MUI_BASE_LNG_EN_US', 'D_NP3_WIN10_DARK_MODE', 'STRICT_TYPED_ITEMIDS',
    '_WIN32_WINNT=0x0A00', 'WINVER=0x0A00', 'NTDDI_VERSION=0x0A000006')
$projects = @(
    @{ Dir = 'src'; Defines = @('STATIC_BUILD'); Include = @('src', 'scintilla\include', 'lexilla', 'lexilla\include')
       Files = @('src\*.cpp', 'src\StyleLexers\*.cpp', 'src\Config\Config.cpp', 'src\crypto\crypto.cpp', 'src\DarkMode\DarkMode.cpp',
                   'src\tinyexprcpp\np3tinyexpr.cpp', 'src\uchardet\EncodingDetection.cpp') },
    @{ Dir = 'minipath'; Defines = @('_WINDOWS'); Include = @('minipath\src'); Files = @('minipath\src\*.cpp') }
)
if ($Path) { $projects = @($projects[0]); $projects[0].Files = $Path }
$configs = @(
    @{ Target = 'x86_64-pc-windows-msvc'; Defines = @('_WIN64', 'NDEBUG') },
    @{ Target = 'i686-pc-windows-msvc'; Defines = @('WIN32', '_DEBUG', 'DEBUG') }
)
$runs = foreach ($p in $projects) {
    $files = $p.Files | ForEach-Object { Get-ChildItem -Path ([IO.Path]::Combine($repo, $_)) } | ForEach-Object FullName
    foreach ($c in $configs) {
        $flags = @('--driver-mode=cl', '/std:c++20', '/EHsc', "--target=$($c.Target)") +
            (($common + $p.Defines + $c.Defines) | ForEach-Object { "/D$_" }) +
            ($p.Include | ForEach-Object { '/I' + (Join-Path $repo $_) })
        foreach ($f in $files) { [pscustomobject]@{ File = $f; Flags = $flags } }
    }
}
$results = $runs | ForEach-Object -ThrottleLimit ([Environment]::ProcessorCount) -Parallel {
    $fixArg = if ($using:Fix) { @('--fix') } else { @() }
    $out = @(& $using:tidy --quiet @fixArg $_.File -- @($_.Flags) 2>&1)
    $exit = $LASTEXITCODE
    # --checks=-* replaces the configured checks, which would report inside SDK headers with this flag.
    $out += & $using:tidy --quiet --system-headers '--checks=-*,bugprone-undefined-memory-manipulation,bugprone-suspicious-memory-comparison' $_.File -- @($_.Flags) 2>&1
    if ($LASTEXITCODE -ne 0) { $exit = $LASTEXITCODE }
    [pscustomobject]@{ File = $_.File; Exit = $exit; Lines = @($out | Where-Object { "$_" -match ': (error|warning):' } | ForEach-Object { "$_" }) }
}
$findings = $results | ForEach-Object Lines | Sort-Object -Unique
$failed = @($results | Where-Object { $_.Exit -ne 0 })
$findings | ForEach-Object { Write-Host $_ }
if ($failed.Count -or $findings) {
    Write-Host "FAILED  $(@($findings).Count) findings in $($failed.Count) of $($results.Count) runs"
    exit 1
}
Write-Host "C++ idioms OK ($($results.Count) runs)"
