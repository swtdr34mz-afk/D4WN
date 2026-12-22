; D4WN for Windows: a normal installer (Program Files, start menu, desktop icon, uninstall in the Windows settings)
; built in CI: iscc /DV=<version> /DSRC=<folder with D4WN.exe> /DOUT=<dist folder> packaging/d4wn.iss
#ifndef V
  #define V "0.0.0"
#endif
[Setup]
AppId={{7C1D4A2E-6B0F-4D5A-9E3C-D4A7E1F0B2C9}
AppName=D4WN
AppVersion={#V}
AppVerName=D4WN {#V}
AppPublisher=SWTDR34MZ
AppPublisherURL=https://swtdr34mz-afk.github.io/#d4wn
AppSupportURL=https://discord.gg/QEp8KqBcdG
DefaultDirName={autopf}\D4WN
DefaultGroupName=D4WN
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\D4WN.exe
OutputDir={#OUT}
OutputBaseFilename=D4WN-{#V}-windows-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
CloseApplications=yes

[Tasks]
Name: "desktopicon"; Description: "Desktop icon"; GroupDescription: "Shortcuts:"

[InstallDelete]
; Dawn's clips of an older version
Type: files; Name: "{app}\dance-*.pack"

[Files]
Source: "{#SRC}\D4WN.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SRC}\dance-*.pack"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\D4WN"; Filename: "{app}\D4WN.exe"
Name: "{group}\Uninstall D4WN"; Filename: "{uninstallexe}"
Name: "{autodesktop}\D4WN"; Filename: "{app}\D4WN.exe"; Tasks: desktopicon

[Run]
; Windows keeps old program icons in a cache: refresh it, so a pinned D4WN shows the new icon after an update
Filename: "{sys}\ie4uinit.exe"; Parameters: "-show"; Flags: runhidden nowait skipifdoesntexist
Filename: "{app}\D4WN.exe"; Description: "Start D4WN"; Flags: nowait postinstall skipifsilent
