param([string]$RunDir)

# Five 60-character folders put the file path well beyond MAX_PATH.
$dir = $RunDir
foreach ($i in 1..5) { $dir = Join-Path $dir (('{0}' -f $i) * 60) }
[void][IO.Directory]::CreateDirectory($dir)
[IO.File]::WriteAllText((Join-Path $dir 'long_target.txt'), "long path file`r`n")
Set-Content -LiteralPath (Join-Path $RunDir 'long-path.txt') -Value (Join-Path $dir 'long_target.txt') -NoNewline -Encoding utf8NoBOM

[IO.File]::WriteAllText((Join-Path $RunDir 'LongerFileName_Short.txt'), "short name file`r`n")
