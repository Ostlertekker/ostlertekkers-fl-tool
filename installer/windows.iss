; Windows-Installer fuer OstlerTekkers FL Tool (Inno Setup 6, Datei ist UTF-8 mit BOM)
#define AppName "OstlerTekkers FL Tool"
#ifndef AppVersion
  #define AppVersion "2.0.78"
#endif
#define AppExe "OstlerTekkers FL Tool.exe"

[Setup]
; Gleiche AppId wie bisher: Updates installieren ueber die alte Version drueber, Einstellungen bleiben
AppId={{6A6E2C1F-0B66-4D66-9666-0574E7EBB666}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=OSTLERTEKKER
AppPublisherURL=https://discord.gg/CfkVCVs7S5
AppSupportURL=https://discord.gg/CfkVCVs7S5
AppUpdatesURL=https://discord.gg/CfkVCVs7S5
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
; Ohne Packen: stark komprimierte Daten im Installer stuft manche Virenscanner-KI als "verschleiert" ein
; (Fehlalarm "ObfuscatedPoly"). Der Installer wird dadurch etwas groesser.
Compression=none
ArchitecturesInstallIn64BitMode=x64compatible
ArchitecturesAllowed=x64compatible
; Windows 10 (1809) und Windows 11
MinVersion=10.0.17763
WizardStyle=modern
WizardImageFile=wizard.bmp,wizard-hd.bmp
WizardSmallImageFile=wizard-small.bmp,wizard-small-hd.bmp
DisableWelcomePage=no
; Wahl im Assistenten: fuer alle Benutzer (Admin) oder nur fuer mich (ohne Admin)
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
CloseApplications=yes
ChangesAssociations=yes
RestartApplications=no
ShowLanguageDialog=auto

[Languages]
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Messages]
de.SetupWindowTitle=OSTLERTEKKERS ALL-IN-ONE Setup
en.SetupWindowTitle=OSTLERTEKKERS ALL-IN-ONE Setup
de.WelcomeLabel1=Willkommen bei OSTLERTEKKERS ALL-IN-ONE
en.WelcomeLabel1=Welcome to OSTLERTEKKERS ALL-IN-ONE
de.WelcomeLabel2=Dieser Assistent installiert in einem Durchgang:%n%n•  OstlerTekkers FL Tool – Startbildschirm, FL-Themes und Updates%n•  OstlerTekkers NanoKonfig – Lichtshow für den KORG nanoKONTROL2 in FL Studio%n%nDeine Einstellungen bleiben bei einer Aktualisierung erhalten.%n%nBenötigt: FL Studio 20.7 oder neuer.
en.WelcomeLabel2=This wizard installs in one go:%n%n•  OstlerTekkers FL Tool – start screen, FL themes and updates%n•  OstlerTekkers NanoKonfig – light show for the KORG nanoKONTROL2 in FL Studio%n%nYour settings are kept when updating.%n%nRequires FL Studio 20.7 or newer.
de.FinishedHeadingLabel=Fertig!
en.FinishedHeadingLabel=All done!
de.FinishedLabel=FL Tool und NanoKonfig sind installiert und eingerichtet.%n%nEinmalig in FL Studio:%n•  Options → Theme settings → OSTLERTEKKER-Theme → Accept%n•  Options → MIDI settings → nanoKONTROL2: Enable, Controller type „OstlerTekkers NanoKonfig“, Port 1
en.FinishedLabel=FL Tool and NanoKonfig are installed and set up.%n%nOnce in FL Studio:%n•  Options → Theme settings → OSTLERTEKKER theme → Accept%n•  Options → MIDI settings → nanoKONTROL2: Enable, controller type "OstlerTekkers NanoKonfig", port 1
de.ButtonFinish=Abschließen && Starten
en.ButtonFinish=Finish && Launch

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
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; DestName: "Drittanbieter.txt"; Flags: ignoreversion
Source: "..\Resources\ANLEITUNG.txt"; DestDir: "{app}"; Flags: ignoreversion
; OstlerTekkers NanoKonfig direkt in FL Studio einrichten (deine Einstellungsdatei .cfg wird nie ueberschrieben)
Source: "..\Resources\device_OstlerTekkers_NanoKonfig.py"; DestDir: "{userdocs}\Image-Line\FL Studio\Settings\Hardware\OstlerTekkers NanoKonfig"; Flags: ignoreversion
Source: "..\Resources\LIZENZ.txt"; DestDir: "{userdocs}\Image-Line\FL Studio\Settings\Hardware\OstlerTekkers NanoKonfig"; Flags: ignoreversion
Source: "..\Resources\ANLEITUNG.txt"; DestDir: "{userdocs}\Image-Line\FL Studio\Settings\Hardware\OstlerTekkers NanoKonfig"; Flags: ignoreversion
; WebView2-Bootstrapper (wird im Build von Microsoft geladen); nur noetig, wenn WebView2 fehlt (altes Windows 10)
Source: "MicrosoftEdgeWebview2Setup.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall skipifsourcedoesntexist; Check: NeedsWebView2

[Registry]
; Doppelklick auf eine Setup-Datei (.otfl) laedt sie ins FL Tool
Root: HKA; Subkey: "Software\Classes\.otfl"; ValueType: string; ValueName: ""; ValueData: "OstlerTekkers.Setup"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\OstlerTekkers.Setup"; ValueType: string; ValueName: ""; ValueData: "OSTLERTEKKER Setup"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\OstlerTekkers.Setup\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\{#AppExe},0"
Root: HKA; Subkey: "Software\Classes\OstlerTekkers.Setup\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExe}"" --import-setup ""%1"""

; "Im Hintergrund laufen" traegt das FL Tool nur auf Wunsch selbst ein - beim Deinstallieren wieder entfernen
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "{#AppName}"; Flags: uninsdeletevalue dontcreatekey

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Anleitung"; Filename: "{app}\ANLEITUNG.txt"
Name: "{group}\{#AppName} deinstallieren"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{tmp}\MicrosoftEdgeWebview2Setup.exe"; Parameters: "/silent /install"; StatusMsg: "{cm:WebView}"; Flags: waituntilterminated skipifdoesntexist; Check: NeedsWebView2
; nach einem automatischen Update (leise Installation) das FL Tool wieder starten
; (als der angemeldete Nutzer, nicht als Admin - sonst landen die FL-Einstellungen beim falschen Konto)
Filename: "{app}\{#AppExe}"; Flags: nowait runasoriginaluser; Check: WizardSilent
Filename: "{app}\{#AppExe}"; Description: "{cm:RunNow}"; Flags: nowait postinstall skipifsilent runasoriginaluser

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
