#define MyAppName "LiteVector"
#define MyAppExe  "litevector.exe"

; The release workflow passes the real version: ISCC /DMyAppVersion=1.2.3
#ifndef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\build\release"
#endif

[Setup]
; Never change this GUID. It's how Windows recognises upgrades of the same app.
AppId={{45CC904E-D9CE-4040-AD41-0ED67449F3CC}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Roshan
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExe}
OutputDir=..\..\build\installer
OutputBaseFilename=litevector-setup-x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
SetupIconFile=..\icons\litevector.ico
LicenseFile=..\..\LICENSE
; Tell Explorer to re-read file types after install and uninstall.
ChangesAssociations=yes

[Tasks]
Name: "desktopicon"; Description: "Create a &desktop shortcut"; Flags: unchecked

[Files]
Source: "{#SourceDir}\{#MyAppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

; Open .litevector files with a double-click. HKA is HKLM or HKCU, following
; the install mode the user picked.
[Registry]
Root: HKA; Subkey: "Software\Classes\.litevector"; ValueType: string; ValueData: "LiteVector.Document"; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\.litevector\OpenWithProgids"; ValueType: string; ValueName: "LiteVector.Document"; ValueData: ""; Flags: uninsdeletevalue uninsdeletekeyifempty
Root: HKA; Subkey: "Software\Classes\LiteVector.Document"; ValueType: string; ValueData: "LiteVector drawing"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\LiteVector.Document\DefaultIcon"; ValueType: string; ValueData: "{app}\{#MyAppExe},0"
Root: HKA; Subkey: "Software\Classes\LiteVector.Document\shell\open\command"; ValueType: string; ValueData: """{app}\{#MyAppExe}"" ""%1"""

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExe}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent