#define MyAppName "ToneDraw"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "YMY Records"
#define MyAppURL "https://github.com/darlinpichardo993-crypto/YMY-SHOTTER"

[Setup]
AppId={{F8E1B9D4-5D92-4D63-A1D7-4A1C3E0D2026}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={autopf}\Common Files\VST3\ToneDraw.vst3
DisableDirPage=yes
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64
OutputDir=Output
OutputBaseFilename=ToneDraw_Windows_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
Uninstallable=yes

[Files]
Source: "..\build\ToneDraw_artefacts\Release\VST3\ToneDraw.vst3\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Messages]
WelcomeLabel2=This installer installs the ToneDraw VST3 plugin for 64-bit Windows DAWs.\n\nAfter installation, rescan your VST3 plugins in your DAW.
