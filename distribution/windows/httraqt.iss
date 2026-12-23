; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 Xavier Roche
;
; Inno Setup script for the folder make-package.ps1 stages. It needs /DAppVersion and /DStageDir.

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

[Files]
; An upgrade keeps the files of the old version, so a file a later version stops shipping needs an [InstallDelete] row.
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\HTTraQt"; Filename: "{app}\httraqt.exe"
Name: "{autodesktop}\HTTraQt"; Filename: "{app}\httraqt.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Run]
Filename: "{app}\httraqt.exe"; Description: "{cm:LaunchProgram,HTTraQt}"; Flags: nowait postinstall skipifsilent
