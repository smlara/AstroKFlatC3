<#
    Compila el driver y la aplicacion, y deja el instalador en ..\bin\, junto
    a los firmwares: es la carpeta que se publica (ver PUBLICAR.md).

    Requiere MSBuild (Visual Studio), .NET Framework 4.8.1 Developer Pack,
    ASCOM Platform 6 Developer Components e Inno Setup 6.
#>

$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$bin = Join-Path $PSScriptRoot '..\bin'

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'No encuentro vswhere.exe: falta Visual Studio.' }

$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'No encuentro MSBuild.' }

$iscc = @(
    (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'),
    (Join-Path $env:ProgramFiles 'Inno Setup 6\ISCC.exe')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'No encuentro ISCC.exe. Instala Inno Setup: winget install --id JRSoftware.InnoSetup' }

# La aplicacion arrastra la DLL del driver por referencia.
& $msbuild AstroKPanelTool.csproj /t:Rebuild /p:Configuration=Release /v:minimal /nologo
if ($LASTEXITCODE -ne 0) { throw 'Fallo la compilacion.' }

# Solo el instalador nuevo: fw.php ofreceria todo lo que haya en bin\.
Get-ChildItem $bin -Filter 'AstroKPanel-Setup-*.exe' | Remove-Item
& $iscc /Q installer-panel.iss
if ($LASTEXITCODE -ne 0) { throw 'Fallo el instalador.' }

Get-ChildItem $bin -Filter 'AstroKPanel-Setup-*.exe' |
    ForEach-Object { '{0}  ({1:N0} KB)' -f $_.FullName, ($_.Length / 1KB) }
