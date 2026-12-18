# cpp11's conformance suite: every case of cases.tsv through one cpp11 on x86_64-windows, judged against the
# output cl's build gave (pos) or against a refusal (neg), and compared with baseline.tsv.
#   pos: -S, GRIDE's masm and link with Microsoft's CRT, run; "pass" when the output and exit code are the
#        recorded ones (check "run": the exit code only, the output being unspecified). Otherwise refused,
#        asm-fail, link-fail, differs, crash or timeout.
#   neg: "refused" passes; "accepted" means cpp11 compiled an ill-formed program that needs a diagnostic.
#   neg with check "warn": a class of its own (the full-scale audit of 2026-12-16, C24) - an ill-formed program
#        cpp11 takes on purpose, as TI's cl6x does, with a warning (a diagnostic, [intro.compliance]/2): "warned"
#        passes - compiled, and a warning said; "accepted" means compiled without one, "refused" that it stopped.
# An executable that cannot be started ("Access is denied" - the machine's antivirus) or that has gone between the
# link and the run is linked and run once more; if that fails the same way the verdict is "blocked", not "differs"
# (the audit, C27). -SelfTest proves it: one case's program is locked against execution, and must come out blocked.
# A case whose baseline passed and that now fails is a regression, and the script exits 1. -Freeze writes this
# run's verdicts into baseline.tsv (the cases run, the others kept), once a release's gate is green.
param(
    [string]$Cpp11 = (Join-Path $PSScriptRoot "..\..\..\..\..\GRIDEd\x64\Release\cpp11.exe"),
    [string]$Levels = "-O0,-O2",
    [string]$Filter = "",
    [string]$Out = (Join-Path $env:TEMP "cpp11-conformance"),
    [int]$Shards = 6,
    [int]$CompileSecs = 60,
    [int]$RunSecs = 20,
    [switch]$Freeze,
    [switch]$SelfTest
)
$Cpp11 = (Resolve-Path $Cpp11).Path
$tools = Split-Path -Parent $Cpp11
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
New-Item -ItemType Directory -Force $Out | Out-Null

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = (& $vswhere -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
$msvc = Get-ChildItem (Join-Path $vs 'VC\Tools\MSVC') -Directory | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
$kitLib = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\Lib'
$sdk = (Get-ChildItem $kitLib -Directory | Where-Object { Test-Path (Join-Path $_.FullName 'um\x64') } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1).Name
$LIB = (Join-Path $msvc.FullName 'lib\x64') + ";$kitLib\$sdk\ucrt\x64;$kitLib\$sdk\um\x64"

$all = @(Import-Csv (Join-Path $PSScriptRoot "cases.tsv") -Delimiter "`t")
$cases = @($all | Where-Object { -not $Filter -or ("$($_.set)/$($_.group)/$($_.case)" -match $Filter) })
if ($SelfTest) { $cases = @($all | Where-Object { $_.kind -eq "pos" -and $_.check -eq "output" } | Select-Object -First 1); $Levels = "-O0"; $Freeze = $false }
$baseFile = Join-Path $PSScriptRoot "baseline.tsv"
$baseline = @{}
if (Test-Path $baseFile) { foreach ($b in (Import-Csv $baseFile -Delimiter "`t")) { $baseline["$($b.set)/$($b.group)/$($b.case)"] = $b } }
"$($cases.Count) of $($all.Count) cases, $Cpp11"

# One shard's cases, in a job of its own.
$work = {
        param($mine, $root, $Out, $Cpp11, $tools, $LIB, $LevelsIn, $CompileSecs, $RunSecs, $Lock)
        $env:LIB = $LIB
        $empty = Join-Path $Out "empty.stdin"; if (-not (Test-Path $empty)) { try { [IO.File]::WriteAllText($empty, "") } catch {} }
        # One tool with a time limit: exit code (-999 = timed out) and its stdout and stderr together.
        function run($exe, $argList, $log, $secs, $cwd) {
            $more = @{}; if (@($argList).Count -gt 0) { $more.ArgumentList = $argList }
            try {
                $p = Start-Process $exe @more -NoNewWindow -PassThru -WorkingDirectory $cwd -RedirectStandardInput $empty -RedirectStandardOutput "$log.o" -RedirectStandardError "$log.e"
            } catch { return @{ rc = -998; text = "could not start: $_" } }
            $h = $p.Handle
            $timedOut = $false
            if (-not $p.WaitForExit($secs * 1000)) { $timedOut = $true; try { Stop-Process -Id $p.Id -Force } catch {}; Start-Sleep -Milliseconds 200 }
            else { $p.WaitForExit() }
            $text = ((Get-Content "$log.o", "$log.e" -Raw -ErrorAction SilentlyContinue) -join "")
            if ($null -eq $text) { $text = "" }
            Remove-Item "$log.o", "$log.e" -ErrorAction SilentlyContinue
            return @{ rc = $(if ($timedOut) { -999 } else { $p.ExitCode }); text = $text }
        }
        # the program, linked again when it has gone, and started once more when it could not be: an exe the
        # antivirus holds or takes away is "blocked" after the second try, never "differs" (C27)
        function runProgram($exe, $relink, $base, $l) {
            $tries = 0
            while ($true) {
                $tries++
                if (-not (Test-Path $exe)) { & $relink | Out-Null }
                if (-not (Test-Path $exe)) { $rr = @{ rc = -997; text = "the program has gone" } }
                else {
                    if ($Lock -and $tries -eq 1) { & icacls $exe /deny "$($env:USERNAME):(RX)" | Out-Null }
                    $rr = run $exe @() "$base.$l.run" $RunSecs $Out
                }
                $denied = $rr.rc -eq -997 -or $rr.rc -eq -998 -or ($rr.rc -ne 0 -and $rr.text -match 'Access is denied')
                if (-not $denied) { return $rr }
                if ($tries -ge 2) { return @{ rc = -997; text = "blocked (antivirus?): $($rr.text)" } }
                Start-Sleep -Seconds 2
            }
        }
        foreach ($c in $mine) {
            $dir = Join-Path $root "$($c.kind)\$($c.set)\$($c.group)"
            $tus = @(Join-Path $dir "$($c.case).cpp"); $part = Join-Path $dir "$($c.case).part.cpp"; if (Test-Path $part) { $tus += $part }
            $tag = "$($c.set).$($c.group).$($c.case)"
            $base = Join-Path $Out $tag
            $row = [ordered]@{ set = $c.set; group = $c.group; case = $c.case; kind = $c.kind; check = $c.check }
            foreach ($lv in @($LevelsIn -split ',')) {
                $l = $lv.TrimStart('-')
                $objs = @(); $bad = $null; $said = ""; $t = 0
                $warned = $false
                foreach ($tu in $tus) {
                    $t++; $s = "$base.$l.$t.s"; $o = "$base.$l.$t.obj"
                    $r = run $Cpp11 @("-nologo", "-S", "`"$tu`"", "-o", "`"$s`"", "-arch", "x86_64-windows", $lv) "$base.$l.$t.build" $CompileSecs $Out
                    if ($t -eq 1) { $said = (($r.text -split "`r?`n") | Where-Object { $_ -match 'error' } | Select-Object -First 1) }
                    if ($r.text -match '\bwarning: ') { $warned = $true; if ($c.check -eq "warn" -and -not $said) { $said = (($r.text -split "`r?`n") | Where-Object { $_ -match '\bwarning: ' } | Select-Object -First 1) } }
                    if ($r.rc -eq -999) { $bad = "timeout"; break }
                    if ($r.rc -lt 0 -or $r.rc -gt 1) { $bad = "crash"; break }
                    if ($r.rc -ne 0 -or -not (Test-Path $s)) { $bad = "refused"; break }
                    if ($c.kind -eq "neg") { Remove-Item $s -ErrorAction SilentlyContinue; continue }
                    $r = run "$tools\masm.exe" @("-t", "x64", "`"$s`"", "-o", "`"$o`"") "$base.$l.$t.asm" $CompileSecs $Out
                    Remove-Item $s -ErrorAction SilentlyContinue
                    if (-not (Test-Path $o)) { $bad = "asm-fail"; $said = (($r.text -split "`r?`n") | Where-Object { $_ -match 'error' } | Select-Object -First 1); break }
                    $objs += "`"$o`""
                }
                if ($c.kind -eq "neg") {
                    $row.$l = $(if ($bad -eq "refused") { "refused" } elseif ($null -eq $bad) { if ($c.check -eq "warn" -and $warned) { "warned" } else { "accepted" } } else { $bad })
                } elseif ($bad) {
                    $row.$l = $bad
                } else {
                    $exe = "$base.$l.exe"
                    $linkArgs = @("/nologo", "/subsystem:console", "`"/out:$exe`"") + $objs + @("libcmt.lib", "libcpmt.lib", "libucrt.lib", "libvcruntime.lib", "kernel32.lib", "legacy_stdio_definitions.lib")
                    $r = run "$tools\link.exe" $linkArgs "$base.$l.link" $CompileSecs $Out
                    if (-not (Test-Path $exe) -and $r.rc -eq 0) { Start-Sleep -Seconds 2; $r = run "$tools\link.exe" $linkArgs "$base.$l.link" $CompileSecs $Out }
                    if (-not (Test-Path $exe)) { $row.$l = $(if ($r.rc -eq 0) { "blocked" } else { "link-fail" }); $said = (($r.text -split "`r?`n") | Where-Object { $_ -match 'error' } | Select-Object -First 1); if ($r.rc -eq 0) { $said = "blocked (antivirus?): linked, and the exe had gone" } }
                    else {
                        $rr = runProgram $exe { run "$tools\link.exe" $linkArgs "$base.$l.link" $CompileSecs $Out } $base $l
                        if ($Lock) { & icacls $exe /remove:d "$($env:USERNAME)" | Out-Null }
                        Remove-Item $exe -ErrorAction SilentlyContinue
                        Remove-Item ($objs -replace '"', '') -ErrorAction SilentlyContinue
                        $want = [IO.File]::ReadAllText((Join-Path $dir "$($c.case).expected"))
                        $okRc = ("$($rr.rc)" -eq "$($c.expect_rc)")
                        if ($rr.rc -eq -997) { $row.$l = "blocked"; $said = $rr.text }
                        elseif ($rr.rc -eq -999) { $row.$l = "timeout" }
                        elseif ($c.check -eq "run") { $row.$l = $(if ($okRc) { "pass" } else { "differs" }) }
                        elseif ($rr.text -ceq $want -and $okRc) { $row.$l = "pass" }
                        else { $row.$l = "differs"; [IO.File]::WriteAllText("$base.$l.out", $rr.text) }
                    }
                }
                $row."$l`_said" = "$said".Trim()
            }
            [IO.File]::WriteAllText("$base.row.json", ($row | ConvertTo-Json -Compress))
        }
}
function runShards($list, $count) {
    $jobs = @()
    for ($k = 0; $k -lt $count; $k++) {
        $mine = @(); for ($i = $k; $i -lt $list.Count; $i += $count) { $mine += $list[$i] }
        if ($mine.Count -eq 0) { continue }
        $jobs += Start-Job -ScriptBlock $work -ArgumentList $mine, $PSScriptRoot, $Out, $Cpp11, $tools, $LIB, $Levels, $CompileSecs, $RunSecs, ([bool]$SelfTest)
    }
    $jobs | Wait-Job | Out-Null
    $jobs | Receive-Job -ErrorAction SilentlyContinue | Out-Null
    $jobs | Remove-Job
}
runShards $cases $Shards
# **A timeout is asked again, alone**: a program that ends by std::terminate can stall in Windows
# Error Reporting while the machine is busy, which is not the compiler's verdict.
$again = @($cases | Where-Object { $f = Join-Path $Out "$($_.set).$($_.group).$($_.case).row.json"; (Test-Path $f) -and ((Get-Content $f -Raw) -match '"timeout"') })
if ($again.Count -gt 0) { "$($again.Count) timed out, run again alone"; runShards $again 1 }

$lvls = @(@($Levels -split ',') | ForEach-Object { $_.TrimStart('-') })
if ($SelfTest) {
    $f = Join-Path $Out "$($cases[0].set).$($cases[0].group).$($cases[0].case).row.json"
    $v = if (Test-Path $f) { (Get-Content $f -Raw | ConvertFrom-Json).O0 } else { "(no verdict)" }
    "self-test: $($cases[0].set)/$($cases[0].group)/$($cases[0].case), its program locked against execution: $v"
    if ($v -eq "blocked") { "self-test: as it should be"; exit 0 } else { "self-test: FAILED - a locked program must be 'blocked'"; exit 1 }
}
# what passes: a valid program's output, an ill-formed one refused - or, check "warn", compiled with a warning
function goodFor($c) { if ($c.kind -eq "pos") { "pass" } elseif ($c.check -eq "warn") { "warned" } else { "refused" } }
$rows = @(foreach ($c in $cases) {
    $f = Join-Path $Out "$($c.set).$($c.group).$($c.case).row.json"
    if (Test-Path $f) { Get-Content $f -Raw | ConvertFrom-Json } else { [pscustomobject]@{ set = $c.set; group = $c.group; case = $c.case; kind = $c.kind } }
})
$lines = @("set`tgroup`tcase`tkind`t" + ($lvls -join "`t") + "`tsaid")
$fixed = @(); $regressed = @()
for ($i = 0; $i -lt $cases.Count; $i++) {
    $c = $cases[$i]; $r = $rows[$i]
    $lines += "$($c.set)`t$($c.group)`t$($c.case)`t$($c.kind)`t" + (($lvls | ForEach-Object { $r.$_ }) -join "`t") + "`t$($r."$($lvls[0])_said")"
    foreach ($l in $lvls) {
        $b = $baseline["$($c.set)/$($c.group)/$($c.case)"]
        $was = $(if ($b) { $b.$l } else { $null }); $now = $r.$l; $want = goodFor $c
        if ($null -eq $was) { continue }
        if ($was -ne $want -and $now -eq $want) { $fixed += "$l $($c.set)/$($c.group)/$($c.case): $was -> $now" }
        if ($was -eq $want -and $now -ne $want) { $regressed += "$l $($c.set)/$($c.group)/$($c.case): $was -> $now  $($r."$l`_said")" }
    }
}
$lines | Set-Content (Join-Path $Out "results.tsv")
foreach ($k in "pos", "neg", "neg-warn") {
    foreach ($l in $lvls) {
        $g = @(for ($i = 0; $i -lt $cases.Count; $i++) { $kk = $(if ($cases[$i].check -eq "warn") { "neg-warn" } else { $cases[$i].kind }); if ($kk -eq $k) { $rows[$i] } }) | Group-Object $l | Sort-Object Name
        if ($g) { "$k $l`: " + (($g | ForEach-Object { "$($_.Name)=$($_.Count)" }) -join ", ") }
    }
}
"fixed against the baseline: $($fixed.Count)"; $fixed | ForEach-Object { "  $_" }
"regressed against the baseline: $($regressed.Count)"; $regressed | ForEach-Object { "  $_" }
"results: $(Join-Path $Out 'results.tsv')"
if ($Freeze) {
    for ($i = 0; $i -lt $cases.Count; $i++) {
        $c = $cases[$i]; $r = $rows[$i]
        $b = [ordered]@{ set = $c.set; group = $c.group; case = $c.case }
        foreach ($l in @("O0", "O2")) { $b.$l = $(if ($lvls -contains $l) { $r.$l } elseif ($baseline["$($c.set)/$($c.group)/$($c.case)"]) { $baseline["$($c.set)/$($c.group)/$($c.case)"].$l } else { "" }) }
        $baseline["$($c.set)/$($c.group)/$($c.case)"] = [pscustomobject]$b
    }
    $text = @("set`tgroup`tcase`tO0`tO2") + @(foreach ($c in $all) { $b = $baseline["$($c.set)/$($c.group)/$($c.case)"]; if ($b) { "$($b.set)`t$($b.group)`t$($b.case)`t$($b.O0)`t$($b.O2)" } })
    [IO.File]::WriteAllText($baseFile, (($text -join "`n") + "`n"))
    "baseline written: $baseFile"
    exit 0
}
if ($regressed.Count -gt 0) { exit 1 }
