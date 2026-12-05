; Split Mix Windows x64 Installer (Inno Setup 6)
; Pass /DMyAppVersion=1.0.0 /DBuildDir=..\..\build /DOutDir=..\..\dist on the ISCC command line.

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{B9F27D5A-9D8F-4A1E-B842-64A32C7D1A91}
AppName=Split Mix
AppVersion={#MyAppVersion}
AppVerName=Split Mix {#MyAppVersion}
AppPublisher=Noise Meld
AppPublisherURL=https://noisemeld.com
AppSupportURL=https://github.com/NoiseMeldOrg/split-mix/releases
AppUpdatesURL=https://github.com/NoiseMeldOrg/split-mix/releases
DefaultDirName={autopf64}\Noise Meld\Split Mix
DefaultGroupName=Noise Meld\Split Mix
AllowNoIcons=yes
LicenseFile=..\..\LICENSE
SetupIconFile=split-mix.ico
UninstallDisplayIcon={app}\split-mix.ico
UninstallDisplayName=Split Mix
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
OutputDir={#OutDir}
OutputBaseFilename=Split-Mix-{#MyAppVersion}-Windows-x64-Setup

[Types]
Name: "full"; Description: "Full installation (VST3, CLAP, Standalone)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 Plugin ({commoncf64}\VST3)"; Types: full custom
Name: "clap"; Description: "CLAP Plugin ({commoncf64}\CLAP)"; Types: full custom
Name: "standalone"; Description: "Standalone App"; Types: full custom

[Files]
; Core support files, scanner fallback (for CLAP-only installs), and CLI/MCP tool.
Source: "{#BuildDir}\SplitMixScanner_artefacts\Release\SplitMixScanner.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#BuildDir}\SplitMixCtl_artefacts\Release\splitmix-ctl.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "split-mix.ico"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\user-guide.md"; DestDir: "{app}"; DestName: "User Guide.md"; Flags: ignoreversion

; VST3 bundle (includes Contents\x86_64-win\SplitMixScanner.exe).
Source: "{#BuildDir}\SplitMix_artefacts\Release\VST3\Split Mix.vst3\*"; DestDir: "{commoncf64}\VST3\Split Mix.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

; CLAP plugin.
Source: "{#BuildDir}\SplitMix_artefacts\Release\CLAP\Split Mix.clap"; DestDir: "{commoncf64}\CLAP"; Components: clap; Flags: ignoreversion

; Standalone application.
Source: "{#BuildDir}\SplitMix_artefacts\Release\Standalone\Split Mix.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\Split Mix"; Filename: "{app}\Split Mix.exe"; Components: standalone
Name: "{group}\User Guide"; Filename: "{app}\User Guide.md"
Name: "{group}\Uninstall Split Mix"; Filename: "{uninstallexe}"
