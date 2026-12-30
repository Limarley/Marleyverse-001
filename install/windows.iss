; Windows installer: puts the VST3 in the folder every host scans.
; Build: ISCC /DAppVersion=0.1.2 /DSourceDir=<folder with Marleyverse-001.vst3 and LICENSE> windows.iss
#define AppName "Marleyverse-001"

[Setup]
AppId={{8C6B9F0E-5D0B-4C55-9B7E-3F5F0D6A1001}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Marleyverse
AppPublisherURL=https://github.com/Limarley/Marleyverse-001
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallDisplayName={#AppName} (VST3)
OutputBaseFilename=Marleyverse-001-Windows-Instalar
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "ptbr"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
ptbr.FinishedLabelNoIcons=O Marleyverse-001 foi instalado.%n%nAbleton Live: Settings > Plug-Ins, ligue "Use VST3 Plug-In System Folders" e clique em Rescan.%n%nFL Studio: Options > Manage plugins > Find installed plugins.
ptbr.FinishedLabel=O Marleyverse-001 foi instalado.%n%nAbleton Live: Settings > Plug-Ins, ligue "Use VST3 Plug-In System Folders" e clique em Rescan.%n%nFL Studio: Options > Manage plugins > Find installed plugins.
en.FinishedLabelNoIcons=Marleyverse-001 is installed.%n%nAbleton Live: Settings > Plug-Ins, turn on "Use VST3 Plug-In System Folders" and click Rescan.%n%nFL Studio: Options > Manage plugins > Find installed plugins.
en.FinishedLabel=Marleyverse-001 is installed.%n%nAbleton Live: Settings > Plug-Ins, turn on "Use VST3 Plug-In System Folders" and click Rescan.%n%nFL Studio: Options > Manage plugins > Find installed plugins.

[Files]
Source: "{#SourceDir}\Marleyverse-001.vst3\*"; DestDir: "{commoncf64}\VST3\Marleyverse-001.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion
