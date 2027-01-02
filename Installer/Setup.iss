; Makes the setup file for players. Tools\Installer.ps1 runs this.
#ifndef Version
  #error Run Tools\Installer.ps1, which passes the version
#endif
#define Name "Rise of the Clankers"
; The small starter next to it only looks for the C++ files, which the setup brings along.
#define Game "Scrapheart\Binaries\Win64\Scrapheart-Win64-Shipping.exe"

[Setup]
AppId={{6C0B7B0E-3E0B-4B55-9C39-5B0C5C1A7C21}
AppName={#Name}
AppVersion={#Version}
AppPublisher=duelmj
AppPublisherURL=https://github.com/duelmj/Brotato-2
AppSupportURL=https://github.com/duelmj/Brotato-2/issues
AppUpdatesURL=https://github.com/duelmj/Brotato-2/releases/latest
; For this Windows user only, so no administrator is needed.
PrivilegesRequired=lowest
DefaultDirName={autopf}\{#Name}
DisableProgramGroupPage=yes
DisableDirPage=auto
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
OutputDir=..\Dist
OutputBaseFilename=Rise-of-the-Clankers-Setup
SetupIconFile=..\Build\Windows\Application.ico
UninstallDisplayIcon={app}\{#Game}
UninstallDisplayName={#Name}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[InstallDelete]
; Files that an older version had and this one does not.
Type: filesandordirs; Name: "{app}\Scrapheart\Content"

[Files]
Source: "..\{#Source}\*"; DestDir: "{app}"; Excludes: "Manifest_*.txt,*.pdb,vc_redist.*,\{#Name}.exe"; Flags: recursesubdirs createallsubdirs ignoreversion
; Microsoft's C++ files go right next to the game, so nothing else has to be installed.
Source: "{#Runtime}\*.dll"; DestDir: "{app}\Scrapheart\Binaries\Win64"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#Name}"; Filename: "{app}\{#Game}"
Name: "{autodesktop}\{#Name}"; Filename: "{app}\{#Game}"

[Run]
Filename: "{app}\{#Game}"; Description: "Play {#Name}"; Flags: nowait postinstall skipifsilent
