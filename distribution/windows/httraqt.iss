; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Xavier Roche
;
; Inno Setup script for the folder make-package.ps1 stages. It needs /DAppVersion, /DStageDir and /DArch (x64 or arm64).

[Setup]
; Never change AppId, because upgrades and the uninstaller find the installed copy by it.
AppId={{8A515CBF-B447-4CDE-AE76-DA053CD2C4CC}
AppName=HTTraQt
AppVersion={#AppVersion}
AppPublisher=HTTraQt
AppPublisherURL=https://github.com/xroche/httraqt
DefaultDirName={autopf}\HTTraQt
DefaultGroupName=HTTraQt
LicenseFile={#StageDir}\LICENSE.txt
OutputBaseFilename=HTTraQt-{#AppVersion}-windows-{#Arch}-setup
; Qt 6.8 needs Windows 10 1809 (build 17763) or later.
MinVersion=10.0.17763
#if Arch == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#elif Arch == "x64"
; Windows 11 on ARM runs the x64 build too.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#else
  #error Arch must be x64 or arm64
#endif
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=httraqt.ico
; The HTTrack brand's wizard panel and tile, as in WinHTTrack, at four DPI sizes each.
WizardImageFile=wizard\wizard-202x386.png,wizard\wizard-336x643.png,wizard\wizard-430x824.png,wizard\wizard-534x1022.png
WizardSmallImageFile=wizard\wizard-tile-58.png,wizard\wizard-tile-97.png,wizard\wizard-tile-124.png,wizard\wizard-tile-159.png
UninstallDisplayIcon={app}\httraqt.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=yes
; Signing is opt-in (/DSign, /Scertum=<command>), so local builds need no certificate.
#ifdef Sign
SignTool=certum
SignedUninstaller=yes
#endif

[InstallDelete]
; Older x64 builds shipped Qt WebEngine, and an update must not leave its files behind.
Type: files; Name: "{app}\Qt6WebEngine*.dll"
Type: files; Name: "{app}\Qt6WebChannel.dll"
Type: files; Name: "{app}\Qt6Positioning.dll"
Type: files; Name: "{app}\Qt6Qml*.dll"
Type: files; Name: "{app}\Qt6Quick*.dll"
Type: files; Name: "{app}\Qt6OpenGL.dll"
Type: files; Name: "{app}\Qt6PrintSupport.dll"
Type: filesandordirs; Name: "{app}\position"
Type: files; Name: "{app}\QtWebEngineProcess.exe"
Type: files; Name: "{app}\resources\qtwebengine*.pak"
Type: files; Name: "{app}\resources\icudtl.dat"
Type: files; Name: "{app}\resources\v8_context_snapshot*.bin"
Type: dirifempty; Name: "{app}\resources"
Type: filesandordirs; Name: "{app}\translations\qtwebengine_locales"

[Files]
; An upgrade keeps the files of the old version, so a file a later version stops shipping needs an [InstallDelete] row.
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\HTTraQt"; Filename: "{app}\httraqt.exe"
Name: "{autodesktop}\HTTraQt"; Filename: "{app}\httraqt.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Registry]
; HTTraQt always joins "Open with" for .whtt, but takes the double-click only when no other program (WinHTTrack) owns it.
Root: HKA; Subkey: "Software\Classes\HTTraQt.Project"; ValueType: string; ValueName: ""; ValueData: "HTTrack project"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\HTTraQt.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\httraqt.exe,0"
Root: HKA; Subkey: "Software\Classes\HTTraQt.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\httraqt.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\.whtt"; Flags: uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\.whtt\OpenWithProgids"; ValueType: string; ValueName: "HTTraQt.Project"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty
; No uninsdeletevalue here, because the default may belong to another program by uninstall time.
Root: HKA; Subkey: "Software\Classes\.whtt"; ValueType: string; ValueName: ""; ValueData: "HTTraQt.Project"; Check: WhttDefaultIsFree

[Run]
Filename: "{app}\httraqt.exe"; Description: "{cm:LaunchProgram,HTTraQt}"; Flags: nowait postinstall skipifsilent
; Without a Description, Inno shows its own translated "View whatsnew.txt" label.
Filename: "{app}\whatsnew.txt"; Flags: postinstall shellexec skipifsilent unchecked nowait

[Code]
const
  WhttProgId = 'HTTraQt.Project';

function WhttFreeIn(Root: Integer): Boolean;
var
  Owner: String;
begin
  Result := not RegQueryStringValue(Root, 'Software\Classes\.whtt', '', Owner) or (Owner = '');
end;

function WhttDefaultIsFree: Boolean;
begin
  { Read both hives, because an install writes one hive but either one can hold another program's default. }
  Result := WhttFreeIn(HKCU) and WhttFreeIn(HKLM);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Owner: String;
begin
  if (CurUninstallStep = usUninstall) and RegQueryStringValue(HKA, 'Software\Classes\.whtt', '', Owner) and (Owner = WhttProgId) then
    RegDeleteValue(HKA, 'Software\Classes\.whtt', '');
end;
