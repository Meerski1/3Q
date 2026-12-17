; 3Q Windows installer (Inno Setup 6). Built automatically by GitHub Actions,
; or locally by Build-Windows.bat. Output: installer\Output\3Q-Setup.exe

#define AppName "3Q"
#define AppVersion "1.0.0"

[Setup]
AppId={{6F3A2C1E-8B4D-4E7A-9C21-3D5F7A9B0E42}
AppName={#AppName} EQ
AppVersion={#AppVersion}
AppVerName={#AppName} EQ {#AppVersion}
AppPublisher=3Q
DefaultDirName={autopf}\3Q
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=Output
OutputBaseFilename=3Q-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
WizardImageFile=wizard-large.bmp
WizardSmallImageFile=wizard-small.bmp
SetupIconFile=3Q.ico
UninstallDisplayIcon={app}\3Q.ico
UninstallDisplayName=3Q EQ
InfoAfterFile=after-install.txt

[Types]
Name: "full";   Description: "3Q plugin + 3Q app (recommended)"
Name: "plugin"; Description: "Just the plugin for FL Studio"

[Components]
Name: "vst3"; Description: "3Q plugin for FL Studio and other DAWs (VST3)"; Types: full plugin; Flags: fixed
Name: "app";  Description: "3Q app (use 3Q on its own, without a DAW)";      Types: full

[Tasks]
Name: "desktopicon"; Description: "Put a 3Q app shortcut on my desktop"; Components: app

[Files]
Source: "..\build\ThreeQ_artefacts\Release\VST3\3Q.vst3\*"; DestDir: "{commoncf64}\VST3\3Q.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\ThreeQ_artefacts\Release\Standalone\3Q.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "3Q.ico"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\3Q"; Filename: "{app}\3Q.exe"; IconFilename: "{app}\3Q.ico"; Components: app
Name: "{autodesktop}\3Q";  Filename: "{app}\3Q.exe"; IconFilename: "{app}\3Q.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\3Q.exe"; Description: "Open the 3Q app now"; Flags: nowait postinstall skipifsilent unchecked; Components: app

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\3Q.vst3"
