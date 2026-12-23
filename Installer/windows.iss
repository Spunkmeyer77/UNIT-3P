#ifndef Version
  #define Version "0.0.0"
#endif
[Setup]
AppId={{3E9B27C4-81D2-4F0B-B6A7-2A93D05C3F31}
AppName=UNIT 3P
AppVersion={#Version}
AppPublisher=Transistor Labs
AppPublisherURL=https://ticcoross.gumroad.com/
DefaultDirName={autopf}\Transistor Labs\UNIT 3P
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=UNIT-3P-{#Version}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
[Types]
Name: "full"; Description: "VST3 plugin and standalone app"
Name: "custom"; Description: "Choose"; Flags: iscustom
[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "app"; Description: "Standalone app"; Types: full custom
[Files]
Source: "..\build\UNIT3P_artefacts\Release\VST3\UNIT 3P.vst3\*"; DestDir: "{commoncf64}\VST3\UNIT 3P.vst3"; Flags: recursesubdirs ignoreversion; Components: vst3
Source: "..\build\UNIT3P_artefacts\Release\Standalone\UNIT 3P.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "..\Docs\Licences.txt"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\UNIT 3P"; Filename: "{app}\UNIT 3P.exe"; Components: app
