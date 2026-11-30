<#
.SINOPSIS
    Compila el firmware de cada variante y lo deja en bin\ con la variante, la
    version y la fecha: astrokpanel_EL_v1.0.0_20261128.bin.

.DESCRIPCION
    Cada [env:...] de platformio.ini es una variante (custom_variant). Hoy solo
    hay una, EL (panel electroluminiscente). Con o sin tapa es el mismo
    firmware: lo decide el jumper al arrancar.

    Desde 2.0 el .bin es un paquete, igual que en el enfocador/rotador AstroK:
    la aplicacion (la que va en 0x10000), detras la imagen LittleFS de la web
    (data\) recortada a lo que ocupa, y al final 12 bytes: tamano de la
    aplicacion y de la web (uint32 little endian) y la marca "AKPK". La app
    graba primero la aplicacion y, ya arrancada, la web. No lleva bootloader
    ni tabla de particiones: una placa nueva se graba la primera vez con
    "pio run -t upload" y "pio run -t uploadfs".

    La app 1.x no sabe separar la web y rechaza el paquete por grande.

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

    $app = [IO.File]::ReadAllBytes($bin)

    & $pio run -e $entorno -t buildfs
    if ($LASTEXITCODE -ne 0) { Abortar "fallo la imagen de la web de $entorno." }
    $fs = [IO.File]::ReadAllBytes((Join-Path $raiz ".pio\build\$entorno\littlefs.bin"))

    # Lo que queda detras del ultimo byte escrito es flash borrada (0xFF): no
    # hace falta mandarla. Se corta en bloque entero de LittleFS (4 KB).
    $usado = $fs.Length
    while ($usado -gt 0 -and $fs[$usado - 1] -eq 0xFF) { $usado-- }
    $usado = [int]([math]::Ceiling($usado / 4096) * 4096)
    if ($usado -eq 0) { Abortar "la imagen de la web de $entorno esta vacia." }

    $cola = New-Object byte[] 12
    [BitConverter]::GetBytes([uint32]$app.Length).CopyTo($cola, 0)
    [BitConverter]::GetBytes([uint32]$usado).CopyTo($cola, 4)
    [Text.Encoding]::ASCII.GetBytes("AKPK").CopyTo($cola, 8)

    $salida = Join-Path $destino ("astrokpanel_{0}_v{1}_{2}.bin" -f $v, $version, $fecha)
    $f = [IO.File]::Create($salida)
    try {
        $f.Write($app, 0, $app.Length)
        $f.Write($fs, 0, $usado)
        $f.Write($cola, 0, $cola.Length)
    } finally { $f.Close() }
    Write-Host ("    aplicacion {0:N0} bytes + web {1:N0} bytes" -f $app.Length, $usado)
    $hechos += $salida
}

Write-Host ""
foreach ($h in $hechos) { Write-Host ("Listo: {0}  ({1:N0} bytes)" -f $h, (Get-Item $h).Length) -ForegroundColor Green }
