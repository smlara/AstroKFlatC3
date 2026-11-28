; Instalador de AstroK Panel (driver ASCOM y aplicacion).
; No lo invoques a mano: usa build.ps1, que compila antes.

#define AppName      "AstroK Panel (driver ASCOM)"
#define AppPublisher "AstroK"
#define DriverDll    "ASCOM.AstroK.CoverCalibrator.dll"
#define ToolExe      "AstroKPanel.exe"
; La version sale de AssemblyInfo.cs, sin la cuarta cifra.
#define FullVersion  GetVersionNumbersString(AddBackslash(SourcePath) + "bin\Release\" + DriverDll)
#define AppVersion   Copy(FullVersion, 1, RPos(".", FullVersion) - 1)

[Setup]
AppId={{C41D7E92-5B38-4F6A-9E07-82A6D3F01B5C}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={commonpf32}\ASCOM\AstroKPanel
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName}
OutputDir=..\bin
OutputBaseFilename=AstroKPanel-Setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=AstroKPanel.ico
UninstallDisplayIcon={app}\{#ToolExe}
; El registro COM toca HKLM.
PrivilegesRequired=admin
; Modo nativo, para registrar en las vistas de 32 y 64 bits.
ArchitecturesInstallIn64BitMode=x64compatible

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
es.DesktopIcon=Crear un acceso directo en el escritorio
en.DesktopIcon=Create a desktop shortcut
es.Shortcuts=Accesos directos:
en.Shortcuts=Shortcuts:
es.Registering32=Registrando el driver (32 bits)...
en.Registering32=Registering the driver (32-bit)...
es.Registering64=Registrando el driver (64 bits)...
en.Registering64=Registering the driver (64-bit)...
es.NoNet=Hace falta .NET Framework 4.8.1 y no está instalado.%nDescárgalo de https://dotnet.microsoft.com e instálalo antes.
en.NoNet=.NET Framework 4.8.1 is required and is not installed.%nGet it from https://dotnet.microsoft.com and install it first.
es.NoAscom=No detecto ASCOM Platform instalado.%nEl driver lo necesita; la aplicación AstroK Panel, no.%n%n¿Continuar de todos modos?
en.NoAscom=ASCOM Platform does not seem to be installed.%nThe driver needs it; the AstroK Panel application does not.%n%nContinue anyway?
es.RegFailed=No se ha podido registrar el driver en ASCOM.%nLa aplicación AstroK Panel sí funcionará.
en.RegFailed=The driver could not be registered with ASCOM.%nThe AstroK Panel application will still work.
es.Done=Driver instalado.%n%nEn N.I.N.A.: Equipo -> Panel de flats -> "AstroK Panel".%nPulsa el engranaje para elegir el puerto COM antes de conectar.%n%nTambién se ha instalado la aplicación "AstroK Panel",%npara manejar y calibrar el panel sin N.I.N.A.
en.Done=Driver installed.%n%nIn N.I.N.A.: Equipment -> Flat Panel -> "AstroK Panel".%nClick the gear to choose the COM port before connecting.%n%nThe "AstroK Panel" application was also installed,%nto control and calibrate the panel without N.I.N.A.

[Files]
Source: "bin\Release\{#DriverDll}"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\Release\{#ToolExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "AstroKPanel.ico"; DestDir: "{app}"; Flags: ignoreversion
; isreadme solo puede ir en uno: de ahi las entradas por idioma.
Source: "README-Panel_es.txt"; DestDir: "{app}"; DestName: "README_es.txt"; Flags: ignoreversion isreadme; Languages: es
Source: "README-Panel_es.txt"; DestDir: "{app}"; DestName: "README_es.txt"; Flags: ignoreversion; Languages: en
Source: "README-Panel_en.txt"; DestDir: "{app}"; DestName: "README_en.txt"; Flags: ignoreversion isreadme; Languages: en
Source: "README-Panel_en.txt"; DestDir: "{app}"; DestName: "README_en.txt"; Flags: ignoreversion; Languages: es
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Tasks]
Name: "iconoescritorio"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Shortcuts}"

[Icons]
Name: "{autoprograms}\AstroK Panel"; Filename: "{app}\{#ToolExe}"; IconFilename: "{app}\AstroKPanel.ico"
Name: "{autodesktop}\AstroK Panel"; Filename: "{app}\{#ToolExe}"; IconFilename: "{app}\AstroKPanel.ico"; Tasks: iconoescritorio

[UninstallRun]
Filename: "{dotnet40}\RegAsm.exe"; Parameters: """{app}\{#DriverDll}"" /unregister /silent"; \
    Flags: runhidden; RunOnceId: "UnregAsm32"
Filename: "{dotnet4064}\RegAsm.exe"; Parameters: """{app}\{#DriverDll}"" /unregister /silent"; \
    Flags: runhidden; Check: IsWin64; RunOnceId: "UnregAsm64"

[Code]
function HayAscom(): Boolean;
var
  Version: String;
begin
  Result := RegQueryStringValue(HKLM32, 'SOFTWARE\ASCOM', 'PlatformVersion', Version);
end;

function InitializeSetup(): Boolean;
begin
  Result := True;

  if not IsDotNetInstalled(net481, 0) then
  begin
    MsgBox(CustomMessage('NoNet'), mbCriticalError, MB_OK);
    Result := False;
    Exit;
  end;

  if not HayAscom() then
    Result := SuppressibleMsgBox(CustomMessage('NoAscom'), mbConfirmation, MB_YESNO, IDYES) = IDYES;
end;

function RegAsm(Programa: String): Boolean;
var
  Codigo: Integer;
begin
  Result := Exec(ExpandConstant(Programa), ExpandConstant('"{app}\{#DriverDll}" /codebase /silent'), '',
                 SW_HIDE, ewWaitUntilTerminated, Codigo) and (Codigo = 0);
end;

// RegAsm /codebase graba la ruta absoluta de la DLL, por eso se registra ya
// instalada. Con las DOS versiones: cada programa mira su vista del registro.
function Registrar(): Boolean;
begin
  WizardForm.StatusLabel.Caption := CustomMessage('Registering32');
  Result := RegAsm('{dotnet40}\RegAsm.exe');
  if IsWin64 then
  begin
    WizardForm.StatusLabel.Caption := CustomMessage('Registering64');
    if not RegAsm('{dotnet4064}\RegAsm.exe') then
      Result := False;
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep <> ssPostInstall then
    Exit;

  if Registrar() then
    SuppressibleMsgBox(CustomMessage('Done'), mbInformation, MB_OK, IDOK)
  else
    SuppressibleMsgBox(CustomMessage('RegFailed'), mbError, MB_OK, IDOK);
end;
