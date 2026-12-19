; Windows-Installer fuer OstlerTekkers FL Tool (Inno Setup 6)
#define AppName "OstlerTekkers FL Tool"
#ifndef AppVersion
  #define AppVersion "2.0.0"
#endif
#define AppExe "OstlerTekkers FL Tool.exe"

[Setup]
AppId={{6A6E2C1F-0B66-4D66-9666-0574E7EBB666}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=OstlerTekker
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
OutputBaseFilename=OstlerTekkers-FL-Tool-Windows-Setup
SetupIconFile=icon.ico
UninstallDisplayIcon={app}\{#AppExe}
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
UninstallDisplayName={#AppName}

[Languages]
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[Tasks]
Name: "desktopicon"; Description: "Verknuepfung auf dem Desktop"; GroupDescription: "Zusaetzlich:"

[Files]
Source: "..\build\OstlerTekkersFLTool_artefacts\Release\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\Resources\LIZENZ.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
; nach einem automatischen Update (leise Installation) das FL Tool wieder starten
Filename: "{app}\{#AppExe}"; Flags: nowait; Check: WizardSilent
Filename: "{app}\{#AppExe}"; Description: "{#AppName} jetzt einrichten"; Flags: nowait postinstall skipifsilent
