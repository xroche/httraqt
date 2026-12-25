; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Xavier Roche
;
; Inno Setup script for the folder make-package.ps1 stages. pack-package.ps1 passes /DAppVersion and /DStageDir.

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
OutputBaseFilename=HTTraQt-{#AppVersion}-windows-x64-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=httraqt.ico
UninstallDisplayIcon={app}\httraqt.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=yes
; /DSign with /Scertum=<sign command> signs setup.exe and the uninstaller, so unsigned builds need no certificate.
#ifdef Sign
SignTool=certum
SignedUninstaller=yes
#endif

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
