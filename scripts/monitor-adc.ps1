# PD2 ADC 모니터 — 오프셋은 build/main.sym 에서 읽는다.
param(
    [int] $Samples = 15,
    [int] $IntervalMs = 2000,
    [double] $Vref = 5.0,
    [string] $SymFile = "build/main.sym"
)

$flash = Join-Path $env:USERPROFILE ".platformio\packages\tool-stm8flash\stm8flash.exe"
if (-not (Test-Path $flash)) { throw "stm8flash not found" }

function Get-SymAddr([string]$name) {
    if (-not (Test-Path $SymFile)) { throw "Missing $SymFile — run build first" }
    $line = Select-String -Path $SymFile -Pattern "_$name\s" | Select-Object -First 1
    if (-not $line) { throw "Symbol _$name not in $SymFile" }
    if ($line.Line -match '_'+[regex]::Escape($name)+'\s+([0-9A-Fa-f]+)') {
        return [Convert]::ToInt32($matches[1], 16)
    }
    throw "Cannot parse address for $name"
}

$OFF = @{
    Cycle    = (Get-SymAddr "cycle_ms")
    CLimit   = (Get-SymAddr "cycle_limit_ms")
    Raw      = (Get-SymAddr "dbg_adc_raw")
    Avg      = (Get-SymAddr "dbg_adc_avg")
    Min      = (Get-SymAddr "dbg_adc_min")
    Max      = (Get-SymAddr "dbg_adc_max")
    Spread   = (Get-SymAddr "dbg_adc_spread")
    Seq      = (Get-SymAddr "dbg_sample_seq")
    Rest     = (Get-SymAddr "dbg_rest_ms")
    LimitDbg = (Get-SymAddr "dbg_cycle_limit_ms")
}
$readBytes = $OFF.LimitDbg + 4

function Read-Ram {
    $ram = Join-Path $env:TEMP "stm8-mon.bin"
    $out = & $flash -c stlinkv2 -p stm8s103f3 -s ram -b $readBytes -r $ram 2>&1
    if ($LASTEXITCODE -ne 0) { return $null, $out }
    return [System.IO.File]::ReadAllBytes($ram), $out
}

function U16($b, $o) {
    if ($o + 1 -ge $b.Length) { return 0 }
    $b[$o] -bor ($b[$o + 1] -shl 8)
}

function U32($b, $o) {
    if ($o + 3 -ge $b.Length) { return 0 }
    $b[$o] -bor ($b[$o + 1] -shl 8) -bor ($b[$o + 2] -shl 16) -bor ($b[$o + 3] -shl 24)
}

$rows = @()
Write-Output "PD2 ADC ($Samples x ${IntervalMs}ms). 4.2V expect raw~859. Offsets: raw@0x$($OFF.Raw.ToString('X'))"
Write-Output "SWIM read halts MCU — 보드 전원 ON, 쉬는 구간에 가깝게 실행."
Write-Output ""

for ($i = 1; $i -le $Samples; $i++) {
    $b, $err = Read-Ram
    if ($null -eq $b) {
        Write-Output "[$i] SWIM read failed: $err"
        break
    }

    $cMs = U32 $b $OFF.Cycle
    $raw = U16 $b $OFF.Raw
    $spr = U16 $b $OFF.Spread
    $min = U16 $b $OFF.Min
    $max = U16 $b $OFF.Max
    $seq = U16 $b $OFF.Seq
    $rest = U16 $b $OFF.Rest
    $v = [math]::Round($raw * $Vref / 1023.0, 3)

    $rows += [PSCustomObject]@{ Raw = $raw; V = $v; Spread = $spr; RestMs = $rest; Seq = $seq }
    Write-Output ("[{0,2}] cycle={1,5} seq={2,4} raw={3,4} ~{4}V spr={5,3} [{6}-{7}] rest={8}" -f `
        $i, $cMs, $seq, $raw, $v, $spr, $min, $max, $rest)

    if ($i -lt $Samples) { Start-Sleep -Milliseconds $IntervalMs }
}

if ($rows.Count -ge 1) {
    $ok = $rows | Where-Object { $_.Seq -gt 0 -or $_.Raw -gt 0 }
    if (-not $ok) {
        Write-Output ""
        Write-Output "WARN: seq/raw 모두 0 — MCU가 ADC 갱신 전이거나, 전원/플래시·주소 문제."
    }
}

if ($rows.Count -ge 2) {
    $r = $rows | ForEach-Object { [double]$_.Raw }
    $mean = ($r | Measure-Object -Average).Average
    $minR = ($r | Measure-Object -Minimum).Minimum
    $maxR = ($r | Measure-Object -Maximum).Maximum
    $var = ($r | ForEach-Object { ($_ - $mean) * ($_ - $mean) } | Measure-Object -Sum).Sum / $r.Count
    $std = [math]::Sqrt($var)
    Write-Output ""
    Write-Output ("Summary: mean={0:F1} min={1} max={2} std={3:F1} | 4.2V 기대 raw~859" -f $mean, $minR, $maxR, $std)
}