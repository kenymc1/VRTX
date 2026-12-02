; Inno Setup script for VRTX (Windows 10/11, 64-bit).
; Build: iscc /DMyVersion=0.2.1 /DBuildDir=C:\path\to\build installer\windows\VRTX.iss

#ifndef MyVersion
  #define MyVersion "0.2.1"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#define Art BuildDir + "\VRTX_artefacts\Release"

[Setup]
AppId={{C6D7513A-5C99-4E26-93B9-5A40D5E1F512}
AppName=VRTX
AppVersion={#MyVersion}
AppPublisher=McEastlandAudio
DefaultDirName={autopf}\McEastlandAudio\VRTX
DefaultGroupName=VRTX
DisableProgramGroupPage=yes
UsePreviousAppDir=no
UsePreviousGroup=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#BuildDir}\installer
OutputBaseFilename=VRTX-{#MyVersion}-windows
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=VRTX
UninstallDisplayIcon={app}\VRTX.exe

[Types]
Name: "full"; Description: "VST3 plugin and standalone app"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VRTX VST3 plugin (for Ableton Live)"; Types: full custom; Flags: fixed
Name: "app";  Description: "VRTX standalone app"; Types: full

[Files]
; VST3 bundles go in the shared VST3 folder every DAW scans: C:\Program Files\Common Files\VST3
Source: "{#Art}\VST3\VRTX.vst3\*"; DestDir: "{commoncf64}\VST3\VRTX.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#Art}\Standalone\VRTX.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[InstallDelete]
; VRTX used to be called CKT. Its old files are removed so Ableton doesn't list the same plugin twice.
Type: filesandordirs; Name: "{commoncf64}\VST3\CKT.vst3"
Type: filesandordirs; Name: "{autopf}\McEastlandAudio\CKT"
Type: filesandordirs; Name: "{autoprograms}\CKT"

[Icons]
Name: "{group}\VRTX"; Filename: "{app}\VRTX.exe"; Components: app
Name: "{group}\Uninstall VRTX"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\VRTX.vst3"
