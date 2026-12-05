# PC4 밝기 ADC — RAM dbg_* 와 ADC1 레지스터(0x5400) 스냅샷
param([string] $SymFile = "build/main.sym")

$flash = Join-Path $env:USERPROFILE ".platformio\packages\tool-stm8flash\stm8flash.exe"
if (-not (Test-Path $flash)) { throw "stm8flash not found" }
if (-not (Test-Path $SymFile)) { throw "Missing $SymFile — build first" }

function Get-SymAddr([string]$name) {
    $line = Select-String -Path $SymFile -Pattern "_$name\s" | Select-Object -First 1
    if ($line.Line -match '_'+[regex]::Escape($name)+'\s+([0-9A-Fa-f]+)') {
        return [Convert]::ToInt32($matches[1], 16)
    }
    throw "No symbol $name"
}

function U16($b, $o) {
    if ($o + 1 -ge $b.Length) { return 0 }
    $b[$o] -bor ($b[$o + 1] -shl 8)
}

$ramNeed = (Get-SymAddr "dbg_bright_spread") + 2
$ramPath = Join-Path $env:TEMP "stm8-bright-ram.bin"
& $flash -c stlinkv2 -p stm8s103f3 -s ram -b $ramNeed -r $ramPath | Out-Null
$ram = [System.IO.File]::ReadAllBytes($ramPath)

$adcPath = Join-Path $env:TEMP "stm8-adc-reg.bin"
& $flash -c stlinkv2 -p stm8s103f3 -s 0x5400 -b 8 -r $adcPath | Out-Null
$adc = [System.IO.File]::ReadAllBytes($adcPath)

$raw = U16 $ram (Get-SymAddr "dbg_bright_adc")
$spread = U16 $ram (Get-SymAddr "dbg_bright_spread")
$scale = $ram[(Get-SymAddr "dbg_bright_scale")]
$v = [math]::Round($raw * 5.0 / 1023.0, 3)
if ($raw -ge 950) {
    $gammaScale = 255
} else {
    $t = [math]::Min(1.0, $raw / 950.0)
    $gammaScale = [int]([math]::Pow($t, 5) * 255)
}

$csr = $adc[0]
$cr1 = $adc[1]
$drh = $adc[4]
$drl = $adc[5]
$drNow = (($drh -band 3) -shl 8) -bor $drl
$ch = $csr -band 0x0F

Write-Output "=== FW dbg (last 8-sample avg) ==="
Write-Output "bright_adc=$raw (~${v}V) spread=$spread scale=$scale/255 (gamma5 expect~$gammaScale)"
Write-Output ""
Write-Output "=== ADC1 @ 0x5400 (MCU halted by SWIM) ==="
Write-Output "CSR=0x$($csr.ToString('X2')) CH=$ch EOC=$([int](($csr -band 0x80) -ne 0)) CR1=0x$($cr1.ToString('X2'))"
Write-Output "DR now=$drNow (~$([math]::Round($drNow * 5.0 / 1023.0, 3))V)"
Write-Output ""
Write-Output "중간(512)이면 gamma5≈8/255. raw=700→≈38, 850→≈99. 반+조금인데 scale>120이면 PC4 전압·배선 확인."
Write-Output "실행 중 값은 SWIM이 멈춰서 휴식 구간에 1회만 읽는 것이 가장 가깝습니다."