<#
  run-code-section-c6747.ps1 - where #pragma CODE_SECTION puts each function on the C6747: code-section.cpp is
  compiled with -arch tms6747 at -O0, -O1 and -O2, and every function must be in the section code-section.sections
  gives it - TI's cl6x's, the pragma belonging to the function the next declaration names. The four warnings it owes
  are looked for, and the program is linked and run by sim6747 against code-section.expected.

    .\run-code-section-c6747.ps1 [-Cpp11 <cpp11.exe>]

  Exit 1 when a function is elsewhere, a warning is missing or the output differs.
#>
param([string]$Cpp11 = (Join-Path $PSScriptRoot "..\..\..\..\..\GRIDEd\x64\Release\cpp11.exe"))
Import-Module Microsoft.PowerShell.Utility
$ErrorActionPreference = 'Continue'
$Cpp11 = (Resolve-Path $Cpp11).Path
$tools = Split-Path -Parent $Cpp11
$src = Join-Path $PSScriptRoot 'code-section.cpp'
$work = Join-Path $env:TEMP 'cpp11-code-section-c6747'
if (Test-Path $work) { Remove-Item $work -Recurse -Force }
New-Item -ItemType Directory $work | Out-Null
@('--rom_model', '--stack_size=0x100000', '--heap_size=0x1000000', 'MEMORY', '{', '    RAM : origin = 0xC0000000, length = 0x04000000', '}',
  'SECTIONS', '{', '    .text        > RAM', '    .const       > RAM', '    .data        > RAM', '    .bss         > RAM',
  '    .far         > RAM', '    .fardata     > RAM', '    .neardata    > RAM', '    .rodata      > RAM', '    .cinit       > RAM',
  '    .init_array  > RAM', '    .switch      > RAM', '    .cio         > RAM', '    .stack       > RAM', '    .sysmem      > RAM',
  '    .c6xabi.exidx > RAM', '    .c6xabi.extab > RAM', '}') | Set-Content -Encoding ASCII (Join-Path $work 'link.cmd')
$wanted = @{}
Get-Content (Join-Path $PSScriptRoot 'code-section.sections') | Where-Object { $_ } | ForEach-Object { $p = $_ -split ' '; $wanted[$p[0]] = $p[1] }
$output = (Get-Content (Join-Path $PSScriptRoot 'code-section.expected')) -join "`n"
$bad = 0
function Say([bool]$ok, [string]$what) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:bad++ } }
foreach ($level in '-O0', '-O1', '-O2') {
    $tag = Join-Path $work "c$level"
    $said = @(& $Cpp11 -S $src -o "$tag.s" -arch tms6747 $level -nologo 2>&1 | ForEach-Object { "$_" }) -join "`n"
    if ($LASTEXITCODE -ne 0) { Say $false "$level compiled: $said"; continue }
    $found = @{}; $section = '.text'
    foreach ($line in Get-Content "$tag.s") {
        if ($line -match '^\s+\.sect\s+"([^"]+)"') { $section = $Matches[1] }
        elseif ($line -match '^\s+\.text\s*$') { $section = '.text' }
        elseif ($line -match '^([A-Za-z_]\w*):' -and $wanted.ContainsKey($Matches[1])) { $found[$Matches[1]] = $section }
    }
    $off = @($wanted.Keys | Where-Object { $found[$_] -ne $wanted[$_] } | ForEach-Object { "$_ in '$($found[$_])', not '$($wanted[$_])'" })
    Say ($off.Count -eq 0) "$level sections $($off -join '; ')"
    $count = { param($re) [regex]::Matches($said, $re).Count }
    Say ((& $count 'inside a function places nothing') -eq 2 -and (& $count "is in section '\.text:first'") -eq 1 -and
         (& $count 'declares none - it is ignored') -eq 1 -and (& $count 'warning:') -eq 4 -and $said -notmatch '__code_section_named') "$level warnings"
    $o = & (Join-Path $tools 'asm6x.exe') "$tag.s" -o "$tag.obj" 2>&1
    if ($LASTEXITCODE -eq 0) { $o = & (Join-Path $tools 'lnk6x.exe') -mv6740 --abi=eabi -i (Join-Path $tools 'lib\tms6747') "$work\link.cmd" "$tag.obj" -l rts6x.lib -o "$tag.out" 2>&1 }
    if ($LASTEXITCODE -ne 0) { Say $false "$level built: $(@($o | ForEach-Object { "$_" }) -join ' ')"; continue }
    $got = @(& (Join-Path $tools 'sim6747.exe') --run "$tag.out" 2>$null | ForEach-Object { "$_" }) -join "`n"
    Say ($got.Trim() -eq $output.Trim()) "$level output"
}
if ($bad) { "code-section: $bad failed"; exit 1 }
"code-section: as expected"
