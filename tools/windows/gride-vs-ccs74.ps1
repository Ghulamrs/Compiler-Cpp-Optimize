# GRIDE's example builds against CCS 7.4 on the C6747, and its Windows builds against its C6747 ones.
# Run after common\compile\tests\run-examples.ps1, which builds every example with gride-plan -build into
# %TEMP%\gride-plan-examples. For each build this runs the program (a .out on sim6747, --main-status, the
# project's own arguments after --) and keeps its output in -Out; for each C6747 build of C or C++ it compiles the
# same sources with CCS 7.4's cl6x 8.2.2 - the plan's own -I and -D, -O2 for Release and -g for Debug, --exceptions
# for C++ - links them with the plan's ti-link.cmd against TI's runtime (rts6740_elf.lib, or for C++ the
# rts6740_elf_eh.lib that mklib makes into C:\ti\c6747-lib-822, which CCS 7.4 does not ship), runs that on sim6747
# and compares the two outputs. Shalimar has no TI compiler, and cl6x 8.2.2 is C++03: a C++11 program it refuses
# says BUILD FAILED, its log in -Out. First used on 2026-12-10, on GRIDE3 b314097 (cpp11 1.97).
#
#   gride-vs-ccs74.ps1 -Root <the GRIDE tree, built Release|x64> [-Skip compilerpp.*]
param(
    [Parameter(Mandatory = $true)][string]$Root,
    [string]$Work = (Join-Path $env:TEMP "gride-plan-examples"),
    [string]$Out = (Join-Path $env:TEMP "gride-vs-ccs74"),
    [string]$CcsBuild = (Join-Path $env:TEMP "gride-vs-ccs74-build"),
    [string]$CG = "C:\ti\ccsv7\tools\compiler\ti-cgt-c6000_8.2.2",
    [string]$EhLib = "C:\ti\c6747-lib-822",
    [string[]]$Skip = @()
)
$Tools = Join-Path $Root "GRIDEd\x64\Release"
$Skip = @($Skip | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$ErrorActionPreference = "Continue"
$plan = Join-Path $Root "common\compile\x64\Release\gride-plan.exe"
$sim = Join-Path $Tools "sim6747.exe"
$cl6x = "$CG\bin\cl6x.exe"
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }; New-Item -ItemType Directory $Out | Out-Null

function Run-Program([string]$program, [string]$folder, [string[]]$arguments) {
    $psi = New-Object Diagnostics.ProcessStartInfo
    if ($program -like "*.out") { $psi.FileName = $sim; $psi.Arguments = "--run -c --main-status `"$program`" -- " + (($arguments | ForEach-Object { if ($_ -match "\s") { "`"$_`"" } else { $_ } }) -join " ") }
    else { $psi.FileName = $program; $psi.Arguments = ($arguments | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }) -join " " }
    $psi.WorkingDirectory = $folder; $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true; $psi.RedirectStandardInput = $true
    $p = [Diagnostics.Process]::Start($psi); $p.StandardInput.Close()
    $o = $p.StandardOutput.ReadToEndAsync(); $e = $p.StandardError.ReadToEndAsync()
    if (-not $p.WaitForExit(600000)) { try { $p.Kill() } catch { }; return @{ Code = -999; Text = "(did not end in 600 s)" } }
    $text = (($o.Result + $e.Result) -split "`r?`n" | Where-Object { $_ -notmatch '^CYCLES count=' }) -join "`n"
    $text = $text.Replace($folder, "<folder>").Replace($folder.Replace('\', '/'), "<folder>")
    return @{ Code = $p.ExitCode; Text = $text.TrimEnd() }
}

$res = @{}
$rows = @()
foreach ($d in Get-ChildItem $Work -Directory | Where-Object { $n = $_.Name; -not ($Skip | Where-Object { $n -like $_ }) } | Sort-Object Name) {
    $case = $d.Name; $parts = $case -split '\.'; $target = $parts[-1]; $config = $parts[-2]; $id = ($parts[0..($parts.Count - 3)]) -join '.'
    $copy = (Get-ChildItem $d.FullName -Directory)[0].FullName
    $pros = @(Get-ChildItem $copy -Filter *.pro)
    $pro = if ($pros.Count -eq 1) { $pros[0] } else { $pros | Where-Object { $id -like "*_" + $_.BaseName } | Select-Object -First 1 }
    $json = Get-Content $pro.FullName -Raw | ConvertFrom-Json
    $arguments = @(); if ($json.build -and $json.build.args) { $arguments = @($json.build.args) }
    $steps = & $plan $pro.FullName -config $config -target $target -tools $Tools -no-settings -steps
    $program = (($steps | Where-Object { $_ -like "program`t*" }) -split "`t")[1]
    $r = Run-Program $program $copy $arguments
    $res["$id|$config|$target"] = $r
    Set-Content -Path (Join-Path $Out "$case.txt") -Value ("exit " + $r.Code + "`n" + $r.Text)
    if ($target -ne "tms6747") { continue }
    # CCS 7.4 (cl6x 8.2.2) from the same sources and flags
    $row = [ordered]@{ Case = "$id.$config"; Gride = "exit " + $r.Code; Ccs = ""; Compare = "" }
    $cmds = $steps | Where-Object { $_ -like "cmd`t*" } | ForEach-Object { ($_ -split "`t", 2)[1] }
    if ($cmds | Where-Object { $_ -match '\\shalimar\.exe ' }) { $row.Ccs = "(Shalimar: no TI compiler)"; $rows += New-Object psobject -Property $row; continue }
    $srcs = @(); $flags = @(); $cpp = $false; $linkcmd = $null
    foreach ($c in $cmds) {
        $t = $c -split ' '
        if ($t[0] -match '\\(c90|cpp11)\.exe$') {
            if ($t[0] -match 'cpp11') { $cpp = $true }
            for ($i = 1; $i -lt $t.Count; $i++) {
                if ($t[$i] -eq '-S') { $srcs += $t[$i + 1]; $i++ }
                elseif ($t[$i] -eq '-I' -or $t[$i] -eq '-D') { $flags += ($t[$i] + $t[$i + 1]); $i++ }
                elseif ($t[$i] -match '^-[ID].') { $flags += $t[$i] }
            }
        } elseif ($t[0] -match '\\asm6x\.exe$') {
            if ($t[1] -notmatch '\\obj\\') { $srcs += $t[1] }
        } elseif ($t[0] -match '\\lnk6x\.exe$') {
            $linkcmd = ($t | Where-Object { $_ -like '*ti-link.cmd' } | Select-Object -First 1)
        }
    }
    [string[]]$flags = @($flags | Select-Object -Unique)
    $cdir = Join-Path $CcsBuild $case; New-Item -ItemType Directory $cdir -Force | Out-Null
    [string[]]$opt = if ($config -eq "Release") { "-O2" } else { "-g" }
    [string[]]$ex = @(); if ($cpp) { $ex = @("--exceptions") }
    $log = & $cl6x -mv6740 --abi=eabi $opt $ex "-I$CG\include" $flags --obj_directory=$cdir -c $srcs 2>&1
    $objs = @(Get-ChildItem $cdir -Filter *.obj | ForEach-Object { $_.FullName })
    $lib = if ($cpp) { "-i $EhLib -lrts6740_elf_eh.lib" } else { "-i $CG\lib -lrts6740_elf.lib" }
    $ccsout = Join-Path $cdir "ccs.out"
    if ($LASTEXITCODE -eq 0) { $log2 = & $cl6x -mv6740 --abi=eabi -z $linkcmd $objs -o $ccsout -m (Join-Path $cdir "ccs.map") --warn_sections ($lib -split ' ') 2>&1 }
    if (-not (Test-Path $ccsout)) {
        $row.Ccs = "BUILD FAILED"
        Set-Content (Join-Path $Out "$case.ccs-build.txt") (($log + $log2) | Out-String)
    } else {
        $c = Run-Program $ccsout $copy $arguments
        Set-Content -Path (Join-Path $Out "$case.ccs.txt") -Value ("exit " + $c.Code + "`n" + $c.Text)
        $row.Ccs = "exit " + $c.Code
        $row.Compare = if ($c.Text -eq $r.Text -and $c.Code -eq $r.Code) { "same output" } elseif ($c.Text -eq $r.Text) { "same text, exit differs" } else { "OUTPUT DIFFERS" }
    }
    $rows += New-Object psobject -Property $row
}
"== GRIDE TMS6747 against CCS 7.4 (cl6x 8.2.2), both on sim6747"
$rows | Format-Table -AutoSize | Out-String -Width 220
"== GRIDE: Windows against TMS6747, same program"
foreach ($k in ($res.Keys | Where-Object { $_ -like "*|x86_64-windows" } | Sort-Object)) {
    $t = $k -replace 'x86_64-windows$', 'tms6747'
    if (-not $res.ContainsKey($t)) { continue }
    $a = $res[$k]; $b = $res[$t]
    $v = if ($a.Text -eq $b.Text -and $a.Code -eq $b.Code) { "same" } elseif ($a.Text -eq $b.Text) { "same text, exit " + $a.Code + " / " + $b.Code } else { "DIFFERS" }
    "{0,-45} {1}" -f ($k -replace '\|x86_64-windows', ''), $v
}
