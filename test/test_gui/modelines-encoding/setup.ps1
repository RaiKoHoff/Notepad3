param([string]$RunDir)
# Two files of about 5.5 MB with German text: UTF-8 without signature, and Windows-1252.
[Text.Encoding]::RegisterProvider([Text.CodePagesEncodingProvider]::Instance)
$line = "Gr`u{00F6}`u{00DF}ere `u{00C4}nderungen f`u{00FC}r `u{00FC}berm`u{00E4}`u{00DF}ig sch`u{00F6}ne B`u{00FC}cher, flie`u{00DF}end `u{00FC}bersetzt.`n"
$text = [Text.StringBuilder]::new()
for ($i = 0; $i -lt 80000; $i++) { [void]$text.Append($line) }
$s = $text.ToString()
[IO.File]::WriteAllText((Join-Path $RunDir 'large-utf8.txt'), $s, [Text.UTF8Encoding]::new($false))
[IO.File]::WriteAllBytes((Join-Path $RunDir 'large-ansi.txt'), [Text.Encoding]::GetEncoding(1252).GetBytes($s))
