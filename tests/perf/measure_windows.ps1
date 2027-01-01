# Measures LiteVector on Windows for docs/performance.md (plan step 10.1).
# Run from the "x64 Native Tools" prompt, in the repository folder:
#
#   powershell -ExecutionPolicy Bypass -File tests\perf\measure_windows.ps1
#
# It builds the release preset, times the logic, then opens the app three times
# and closes it again. Leave each window alone and visible while it is open.
param([int]$Lines = 4, [int]$TimeoutSeconds = 180)

$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..\..')
$build = Join-Path (Get-Location) 'build\release'
$out = Join-Path $build 'perf'

function Invoke-Step([scriptblock]$Command)
{
    & $Command
    if ($LASTEXITCODE -ne 0) { throw "Failed: $Command" }
}

# Opens the app, waits for enough paint log lines, returns the last one.
function Measure-Paint([string]$File, [int]$Shapes, [int]$Pan = 0)
{
    $log = Join-Path $out 'paint.log'
    Remove-Item $log -ErrorAction SilentlyContinue
    $env:LITEVECTOR_PAINT_LOG = $log
    if ($Pan) { $env:LITEVECTOR_PAINT_PAN = $Pan }
    $start = @{ FilePath = (Join-Path $build 'litevector.exe'); PassThru = $true }
    if ($File) { $start.ArgumentList = '"' + $File + '"' }
    $app = Start-Process @start
    $found = @()
    $clock = [Diagnostics.Stopwatch]::StartNew()
    while ($found.Count -lt $Lines -and $clock.Elapsed.TotalSeconds -lt $TimeoutSeconds -and -not $app.HasExited)
    {
        Start-Sleep -Seconds 1
        if (Test-Path $log) { $found = @(Get-Content $log | Where-Object { $_ -match "^$Shapes shapes" }) }
    }
    if (-not $app.HasExited)
    {
        [void]$app.CloseMainWindow()
        if (-not $app.WaitForExit(15000)) { Stop-Process -Id $app.Id -Force }
    }
    Remove-Item Env:\LITEVECTOR_PAINT_LOG
    Remove-Item Env:\LITEVECTOR_PAINT_PAN -ErrorAction SilentlyContinue
    if ($found.Count -eq 0) { return 'no measurement' }
    return ($found[-1] -replace '\|', ';')
}

Invoke-Step { cmake --preset msvc-release }
Invoke-Step { cmake --build --preset msvc-release --target litevector litevector_perf }
New-Item -ItemType Directory -Force $out | Out-Null

Write-Host 'Timing the logic...'
$logic = & (Join-Path $build 'litevector_perf.exe') $out
if ($LASTEXITCODE -ne 0) { throw 'litevector_perf failed' }
$logic | Out-Host

function Get-Time([string]$Name)
{
    $line = $logic | Where-Object { $_.StartsWith($Name) } | Select-Object -First 1
    if ($line -match '([\d.]+) ms') { return $Matches[1] + ' ms' }
    return 'no measurement'
}

Write-Host 'Timing painting (six windows will open and close)...'
$empty = Measure-Paint '' 0
$big = Measure-Paint (Join-Path $out 'big.litevector') 10000
$through = Measure-Paint (Join-Path $out 'big-see-through.litevector') 10000
$panNear = Measure-Paint (Join-Path $out 'big.litevector') 10000 125
$panFar = Measure-Paint (Join-Path $out 'big.litevector') 10000 250
$panThrough = Measure-Paint (Join-Path $out 'big-see-through.litevector') 10000 125

$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name.Trim()
$gpu = (Get-CimInstance Win32_VideoController | ForEach-Object { $_.Name }) -join ' + '

$result = @(
    '| What | Time |'
    '|---|---|'
    "| CPU and GPU | $cpu; $gpu |"
    "| Paint, empty document | $empty |"
    "| Paint, ``big.litevector`` | $big |"
    "| Paint, ``big-see-through.litevector`` | $through |"
    "| Pan at 125% of fit, ``big.litevector`` | $panNear |"
    "| Pan at 250% of fit, ``big.litevector`` | $panFar |"
    "| Pan at 125% of fit, ``big-see-through.litevector`` | $panThrough |"
    "| Click on empty pasteboard | $(Get-Time 'click on empty pasteboard') |"
    "| Drag step, all 10,000 | $(Get-Time 'drag step, all shapes') |"
)
$result | Set-Content (Join-Path $out 'windows-results.md') -Encoding UTF8
($logic) | Set-Content (Join-Path $out 'windows-logic.txt') -Encoding UTF8
Write-Host ''
$result | Out-Host
Write-Host "`nSaved in $out"
