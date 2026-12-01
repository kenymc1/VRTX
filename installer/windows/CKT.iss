; Inno Setup script for CKT (Windows 10/11, 64-bit).
; Build: iscc /DMyVersion=0.1.0 /DBuildDir=C:\path\to\build installer\windows\CKT.iss

#ifndef MyVersion
  #define MyVersion "0.1.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#define Art BuildDir + "\CKT_artefacts\Release"

[Setup]
AppId={{C6D7513A-5C99-4E26-93B9-5A40D5E1F512}
AppName=CKT
AppVersion={#MyVersion}
AppPublisher=McEastland Media Group
DefaultDirName={autopf}\McEastland Media Group\CKT
DefaultGroupName=CKT
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#BuildDir}\installer
OutputBaseFilename=CKT-{#MyVersion}-windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=CKT
UninstallDisplayIcon={app}\CKT.exe

[Types]
Name: "full"; Description: "VST3 plugin and standalone app"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3"; Description: "CKT VST3 plugin (for Ableton Live)"; Types: full custom; Flags: fixed
Name: "app";  Description: "CKT standalone app"; Types: full

[Files]
; VST3 bundles go in the shared VST3 folder every DAW scans: C:\Program Files\Common Files\VST3
Source: "{#Art}\VST3\CKT.vst3\*"; DestDir: "{commoncf64}\VST3\CKT.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Art}\Standalone\CKT.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\CKT"; Filename: "{app}\CKT.exe"; Components: app
Name: "{group}\Uninstall CKT"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\CKT.vst3"
