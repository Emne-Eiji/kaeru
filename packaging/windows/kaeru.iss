; Kaeru — per-user Windows installer (Inno Setup 6.3+)
;
; Compile through scripts/build-installer.ps1 so the version and staging
; directory are supplied from CMake and the portable deploy step has run:
;   iscc /DAppVersion=0.3.0 /DStageDir=... /DOutputDir=... packaging\windows\kaeru.iss
;
; Design rules (see KAERU_WINDOWS_RELEASE_REPORT.md §8):
;   - Per-user only: no UAC, no Program Files, no machine-wide state.
;   - The Start Menu shortcut carries the AUMID used for notifications.
;   - Autostart is owned by the app (Settings); the installer never enables it.
;   - User settings and data are preserved on uninstall.

#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef StageDir
  #define StageDir "..\..\dist\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{5DB12FF2-ED73-4020-BE9B-C52FAB1CFE4C}
AppName=Kaeru
AppVersion={#AppVersion}
AppVerName=Kaeru {#AppVersion}
AppPublisher=Emne-Eiji
AppPublisherURL=https://github.com/Emne-Eiji/kaeru
AppSupportURL=https://github.com/Emne-Eiji/kaeru/issues
AppUpdatesURL=https://github.com/Emne-Eiji/kaeru/releases
DefaultDirName={localappdata}\Programs\Kaeru
DefaultGroupName=Kaeru
DisableProgramGroupPage=yes
DisableWelcomePage=no
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19044
OutputDir={#OutputDir}
OutputBaseFilename=kaeru-{#AppVersion}-windows-x64-setup
SetupIconFile=..\..\resources\windows\kaeru.ico
UninstallDisplayIcon={app}\kaeru.exe
UninstallDisplayName=Kaeru
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
AppMutex=Kaeru.SingleInstance
CloseApplications=yes
RestartApplications=no
; Local builds are unsigned. A release build with a certificate should set
; SignedUninstaller=yes and configure SignTool (see README-Windows.md).
SignedUninstaller=no

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{autoprograms}\Kaeru"; Filename: "{app}\kaeru.exe"; AppUserModelID: "io.github.kaeru.Kaeru"
Name: "{autodesktop}\Kaeru"; Filename: "{app}\kaeru.exe"; AppUserModelID: "io.github.kaeru.Kaeru"; Tasks: desktopicon

[Run]
Filename: "{app}\kaeru.exe"; Description: "Launch Kaeru"; Flags: nowait postinstall skipifsilent

[Code]
// Remove only this installation's per-user autostart entry and Windows'
// StartupApproved state. A different copy of Kaeru keeps its own entry.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  RunKey: string;
  ApprovedKey: string;
  Value: string;
  OwnedPrefix: string;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;

  RunKey := 'Software\Microsoft\Windows\CurrentVersion\Run';
  ApprovedKey :=
    'Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run';
  OwnedPrefix := '"' + Lowercase(ExpandConstant('{app}\kaeru.exe')) + '"';

  if RegQueryStringValue(HKCU, RunKey, 'Kaeru', Value) then
  begin
    if Pos(OwnedPrefix, Lowercase(Value)) = 1 then
    begin
      RegDeleteValue(HKCU, RunKey, 'Kaeru');
      RegDeleteValue(HKCU, ApprovedKey, 'Kaeru');
    end;
  end;
end;
