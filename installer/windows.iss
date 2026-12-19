; Windows-Installer fuer OstlerTekkers FL Tool (Inno Setup 6, Datei ist UTF-8 mit BOM)
#define AppName "OstlerTekkers FL Tool"
#ifndef AppVersion
  #define AppVersion "2.0.11"
#endif
#define AppExe "OstlerTekkers FL Tool.exe"

[Setup]
; Gleiche AppId wie bisher: Updates installieren ueber die alte Version drueber, Einstellungen bleiben
AppId={{6A6E2C1F-0B66-4D66-9666-0574E7EBB666}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=OSTLERTEKKER
AppPublisherURL=https://github.com/Ostlertekker/ostlertekkers-fl-tool
AppSupportURL=https://github.com/Ostlertekker/ostlertekkers-fl-tool/issues
AppUpdatesURL=https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases
AppCopyright=Copyright 2026 OSTLERTEKKER
VersionInfoVersion={#AppVersion}
VersionInfoCompany=OSTLERTEKKER
VersionInfoDescription={#AppName} Setup
VersionInfoProductName={#AppName}
VersionInfoProductVersion={#AppVersion}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
LicenseFile=..\Resources\LIZENZ.txt
OutputBaseFilename=OstlerTekkers-FL-Tool-Windows-Setup
SetupIconFile=icon.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
; Windows 10 (1809) und Windows 11
MinVersion=10.0.17763
WizardStyle=modern
; Wahl im Assistenten: fuer alle Benutzer (Admin) oder nur fuer mich (ohne Admin)
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
CloseApplications=yes
RestartApplications=no
ShowLanguageDialog=auto

[Languages]
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
de.DesktopIcon=Verknüpfung auf dem Desktop anlegen
en.DesktopIcon=Create a desktop shortcut
de.Extra=Zusätzlich:
en.Extra=Additional:
de.RunNow={#AppName} jetzt starten
en.RunNow=Launch {#AppName} now
de.WebView=Microsoft WebView2 wird installiert (für Videos und Effekte im Startbildschirm) ...
en.WebView=Installing Microsoft WebView2 (for videos and effects on the start screen) ...

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopIcon}"; GroupDescription: "{cm:Extra}"

[Files]
Source: "..\build\OstlerTekkersFLTool_artefacts\Release\{#AppExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\Resources\LIZENZ.txt"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\Resources\ANLEITUNG.txt"; DestDir: "{app}"; Flags: ignoreversion
; WebView2-Bootstrapper (wird im Build von Microsoft geladen); nur noetig, wenn WebView2 fehlt (altes Windows 10)
Source: "MicrosoftEdgeWebview2Setup.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist; Check: NeedsWebView2

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Anleitung"; Filename: "{app}\ANLEITUNG.txt"
Name: "{group}\{#AppName} deinstallieren"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{tmp}\MicrosoftEdgeWebview2Setup.exe"; Parameters: "/silent /install"; StatusMsg: "{cm:WebView}"; Flags: waituntilterminated skipifdoesntexist; Check: NeedsWebView2
; nach einem automatischen Update (leise Installation) das FL Tool wieder starten
Filename: "{app}\{#AppExe}"; Flags: nowait; Check: WizardSilent
Filename: "{app}\{#AppExe}"; Description: "{cm:RunNow}"; Flags: nowait postinstall skipifsilent

; Deinstallation: Programm + Verknuepfungen werden entfernt. Deine Einstellungen (AppData) und die
; Themes in FL Studio bleiben absichtlich erhalten - bei einer Neuinstallation ist alles wieder da.

[Code]
function NeedsWebView2(): Boolean;
var
  v: String;
begin
  Result := not (RegQueryStringValue(HKLM, 'SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0'))
        and not (RegQueryStringValue(HKCU, 'Software\Microsoft\EdgeUpdate\Clients\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}', 'pv', v) and (v <> '') and (v <> '0.0.0.0'));
end;
