<#
.SINOPSIS
    Compila el firmware de cada variante y lo deja en bin\ con la variante, la
    version y la fecha: astrokpanel_EL_v1.0.0_20261128.bin.

.DESCRIPCION
    Cada [env:...] de platformio.ini es una variante (custom_variant). Hoy solo
    hay una, EL (panel electroluminiscente). Con o sin tapa es el mismo
    firmware: lo decide el jumper al arrancar.

    El .bin es solo la aplicacion (la que va en 0x10000), lo que graba la app
    por USB. No lleva bootloader ni tabla de particiones: una placa nueva se
    graba la primera vez con "pio run -t upload".

    El nombre es parte del contrato: la app y bin/fw.php sacan de el la
    variante y la version, y rechazan un fichero renombrado.

.EJEMPLOS
    .\scripts\build_fw.ps1              # todas las variantes
    .\scripts\build_fw.ps1 -Variante EL
#>

param(
    [string]$Variante = ""
)

$ErrorActionPreference = "Stop"
$raiz = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Definition)
Set-Location $raiz

function Abortar([string]$texto) {
    Write-Host "ERROR: $texto" -ForegroundColor Red
    exit 1
}

$pio = Get-Command pio -ErrorAction SilentlyContinue
$pio = if ($pio) { $pio.Source } else { Join-Path $env:USERPROFILE ".platformio\penv\Scripts\pio.exe" }
if (-not (Test-Path $pio)) { Abortar "no encuentro pio. Abre la consola de PlatformIO." }

$ini = Join-Path $raiz "platformio.ini"
$linea = Select-String -Path $ini -Pattern '^\s*custom_version\s*=\s*(\S+)' | Select-Object -First 1
if (-not $linea) { Abortar "no encuentro custom_version en platformio.ini." }
$version = $linea.Matches[0].Groups[1].Value
if ($version -notmatch '^\d+\.\d+\.\d+$') { Abortar "custom_version debe ser x.y.z, y es '$version'." }
$fecha = Get-Date -Format "yyyyMMdd"

# Entornos y su variante; las secciones comentadas no cuentan.
$variantes = [ordered]@{}
$actual = $null
foreach ($l in Get-Content $ini) {
    if ($l -match '^\[env:([^\]]+)\]') { $actual = $Matches[1]; $variantes[$actual] = "" }
    elseif ($l -match '^\[') { $actual = $null }
    elseif ($actual -and $l -match '^\s*custom_variant\s*=\s*(\S+)') { $variantes[$actual] = $Matches[1] }
}
foreach ($e in @($variantes.Keys)) {
    if ($variantes[$e] -eq "") { Abortar "el entorno $e no tiene custom_variant." }
}
if ($Variante -ne "") {
    $elegidos = [ordered]@{}
    foreach ($e in $variantes.Keys) { if ($variantes[$e] -eq $Variante) { $elegidos[$e] = $Variante } }
    if ($elegidos.Count -eq 0) { Abortar "ningun entorno es la variante '$Variante'." }
    $variantes = $elegidos
}

$destino = Join-Path $raiz "bin"
New-Item -ItemType Directory -Force $destino | Out-Null

$hechos = @()
foreach ($entorno in $variantes.Keys) {
    $v = $variantes[$entorno]
    Write-Host ""
    Write-Host "==> $v ($entorno)" -ForegroundColor Cyan
    & $pio run -e $entorno
    if ($LASTEXITCODE -ne 0) { Abortar "fallo la compilacion de $entorno." }

    $bin = Join-Path $raiz ".pio\build\$entorno\firmware.bin"
    if (-not (Test-Path $bin)) { Abortar "no encuentro $bin." }

    # Las versiones anteriores de esta variante se quitan: bin\ es lo que se
    # publica, y fw.php ofreceria todo lo que haya.
    Get-ChildItem $destino -Filter "astrokpanel_${v}_v*.bin" | Remove-Item

    $salida = Join-Path $destino ("astrokpanel_{0}_v{1}_{2}.bin" -f $v, $version, $fecha)
    Copy-Item $bin $salida
    $hechos += $salida
}

Write-Host ""
foreach ($h in $hechos) { Write-Host ("Listo: {0}  ({1:N0} bytes)" -f $h, (Get-Item $h).Length) -ForegroundColor Green }
