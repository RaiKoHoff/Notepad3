$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$checker = Join-Path $repo 'Build\scripts\Test-CppIdioms.ps1'
$temp = Join-Path ([IO.Path]::GetTempPath()) ('np3-idioms-tests-' + [guid]::NewGuid())
$passed = 0
function Check([string]$name, [string]$source, [int]$exitCode, [string]$message) {
    $file = Join-Path $temp "$name.cpp"
    [IO.File]::WriteAllText($file, $source)
    $output = & pwsh -NoProfile -File $checker -Path $file 2>&1
    if ($LASTEXITCODE -ne $exitCode -or ($message -and ($output -join "`n") -notmatch [regex]::Escape($message))) {
        throw "${name}: expected exit $exitCode / '$message'; got $LASTEXITCODE`n$($output -join "`n")"
    }
    $script:passed++
}
try {
    [void][IO.Directory]::CreateDirectory($temp)
    Copy-Item -LiteralPath (Join-Path $repo 'src\.clang-tidy') -Destination $temp
    Check 'zero-trivial' @'
#include <windows.h>
struct Plain { int value; };
void Clear(Plain &p) noexcept { ZeroMemory(&p, sizeof(p)); }
'@ 0 'C++ idioms OK'
    Check 'zero-owner' @'
#include <windows.h>
#include <string>
struct Owner { std::wstring text; };
void Clear(Owner &o) noexcept { ZeroMemory(&o, sizeof(o)); }
'@ 1 'bugprone-undefined-memory-manipulation'
    Write-Host "All $passed C++ idiom checker cases passed."
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
