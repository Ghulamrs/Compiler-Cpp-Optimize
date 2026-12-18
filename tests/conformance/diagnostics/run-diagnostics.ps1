# What cpp11 says of a file with more than one thing to say. The conformance suite asks only whether a program is
# refused; here each <name>.cpp is compiled and <name>.diag holds the exit code, then line:column and kind of each
# error, warning and note in order - the words are free to change, the places are not.
# Where the words matter, <name>.words holds regular expressions, one a line, each to be matched by some line cpp11
# said ('#' lines are comments). A '# known-failing: <why>' line there marks a case for a fault not yet mended (the
# full-scale audit of 2026-12-16): it is reported, not counted, while it differs, and counted as a failure once it
# no longer does - so the package that mends it takes the line out.
#   run-diagnostics.ps1 -Cpp11 <cpp11.exe> [-Write]     -Write records what is said now as the expectation
param(
    [Parameter(Mandatory = $true)][string]$Cpp11,
    [switch]$Write
)
$out = Join-Path $env:TEMP "cpp11-diagnostics"
New-Item -ItemType Directory -Force $out | Out-Null
$failed = 0; $known = 0
$cases = @(Get-ChildItem $PSScriptRoot -Filter *.cpp | Sort-Object Name)
foreach ($c in $cases) {
    $err = Join-Path $out "$($c.BaseName).err"
    $p = Start-Process $Cpp11 -ArgumentList @("-nologo", "-S", "`"$($c.FullName)`"", "-o", "`"$out\$($c.BaseName).s`"", "-arch", "x86_64-windows", "-O0") -NoNewWindow -PassThru -Wait -RedirectStandardError $err
    $said = @("exit $($p.ExitCode)")
    foreach ($l in (Get-Content $err)) {
        if ($l -match ':(\d+):(\d+): (error|warning|note): ') { $said += "$($Matches[1]):$($Matches[2]) $($Matches[3])" }
    }
    $expected = [IO.Path]::ChangeExtension($c.FullName, ".diag")
    if ($Write) { [IO.File]::WriteAllText($expected, ($said -join "`n") + "`n"); continue }
    $want = @(Get-Content $expected)
    $wordsFile = [IO.Path]::ChangeExtension($c.FullName, ".words")
    $why = $null; $missing = @()
    if (Test-Path $wordsFile) {
        $text = @(Get-Content $err)
        foreach ($w in (Get-Content $wordsFile)) {
            if ($w -match '^#\s*known-failing:\s*(.*)') { $why = $Matches[1]; continue }
            if ($w -match '^#' -or -not $w.Trim()) { continue }
            if (-not ($text | Where-Object { $_ -match $w })) { $missing += $w }
        }
    }
    $differs = (($said -join "|") -cne ($want -join "|")) -or $missing.Count -gt 0
    if ($differs -and $why) { "known failing $($c.BaseName): $why"; $known++ }
    elseif ($differs) {
        "DIFFERS $($c.BaseName)"
        "  said:  $($said -join ', ')"
        "  wants: $($want -join ', ')"
        foreach ($m in $missing) { "  not said: $m" }
        $failed++
    }
    elseif ($why) { "NOW AS EXPECTED $($c.BaseName) - take its known-failing line out of $([IO.Path]::GetFileName($wordsFile))"; $failed++ }
}
"$($cases.Count - $failed - $known) of $($cases.Count) diagnostics cases as expected$(if ($known) { ", $known known failing" })"
exit $(if ($failed -gt 0) { 1 } else { 0 })
