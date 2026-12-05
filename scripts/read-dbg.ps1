# ST-Link SWIM — dbg_* (오프셋: build/main.sym)
param([string] $SymFile = "build/main.sym")

$flash = Join-Path $env:USERPROFILE ".platformio\packages\tool-stm8flash\stm8flash.exe"
if (-not (Test-Path $flash)) { throw "stm8flash not found" }

function Get-SymAddr([string]$name) {
    $line = Select-String -Path $SymFile -Pattern "_$name\s" | Select-Object -First 1
    if ($line.Line -match '_'+[regex]::Escape($name)+'\s+([0-9A-Fa-f]+)') {
        return [Convert]::ToInt32($matches[1], 16)
    }
    throw "No symbol $name"
}

$need = (Get-SymAddr "dbg_bright_scale") + 2
$ram = Join-Path $env:TEMP "stm8-dbg.bin"
& $flash -c stlinkv2 -p stm8s103f3 -s ram -b $need -r $ram | Out-Null
$b = [System.IO.File]::ReadAllBytes($ram)

function U16($o) { $b[$o] -bor ($b[$o + 1] -shl 8) }
function U32($o) { $b[$o] -bor ($b[$o + 1] -shl 8) -bor ($b[$o + 2] -shl 16) -bor ($b[$o + 3] -shl 24) }

$raw = U16 (Get-SymAddr "dbg_adc_raw")
$rest = U16 (Get-SymAddr "dbg_rest_ms")
$seq = U16 (Get-SymAddr "dbg_sample_seq")
$spr = U16 (Get-SymAddr "dbg_adc_spread")
$vmin = U16 (Get-SymAddr "dbg_adc_min")
$vmax = U16 (Get-SymAddr "dbg_adc_max")
$brightRaw = U16 (Get-SymAddr "dbg_bright_adc")
$bright = $b[(Get-SymAddr "dbg_bright_scale")]
$brightV = [math]::Round($brightRaw * 5.0 / 1023.0, 3)

Write-Output "cycle_ms=$(U32 (Get-SymAddr 'cycle_ms')) seq=$seq rest_pd2_highs=$raw rest_ms=$rest bright_adc=$brightRaw (~${brightV}V) scale=$bright/255 spread=$spr [$vmin-$vmax]"