# OstlerTekkers FL Tool – für Entwickler


Native Desktop-Anwendung (C++/JUCE, kein Browser, kein Electron) für FL Studio –
Windows 10 (1809+)/11 64-Bit und macOS 11+ (Apple Silicon + Intel, Universal-App):
Startbildschirm, FL-Design (Themes inkl. ★ Multichrome, Holo Galaxy, LIVEGIG Liquid Glass),
nanoKONTROL2 (OstlerTekkers NanoKonfig, Live-LEDs am Gerät) und automatische Updates über GitHub.

## Installieren

Die fertigen Installer liegen immer unter **Releases**: https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases

| System | Datei | Hinweis beim ersten Start |
|---|---|---|
| Windows | `OstlerTekkers-FL-Tool-Windows-Setup.exe` (Assistent DE/EN, Lizenz, Ordnerwahl, Startmenü, Desktop-Verknüpfung optional, „für alle“ oder „nur für mich“) | SmartScreen: „Weitere Informationen“ → „Trotzdem ausführen“ |
| macOS | `OstlerTekkers-FL-Tool-Mac.dmg` → App in „Programme“ ziehen | Rechtsklick auf die App → Öffnen |
| macOS | `OstlerTekkers-FL-Tool-Mac.pkg` (Installer, legt die App in „Programme“) | Rechtsklick auf die PKG → Öffnen |

Die Warnungen kommen, weil das Programm (noch) nicht mit einem gekauften Zertifikat signiert ist
(Apple Developer ID / Windows-Code-Signing). Fehlt auf einem älteren Windows 10 WebView2, installiert der
Windows-Installer es automatisch mit.

Deinstallieren: Windows über Einstellungen → Apps (oder Startmenü → „… deinstallieren“), Mac App in den Papierkorb.
Einstellungen und Themes bleiben dabei absichtlich erhalten.

Selbst bauen auf dem Mac: `bash install_mac.sh` (baut, installiert nach /Programme, startet).

## Aufbau

| Bereich | Was du dort machst |
|---|---|
| Übersicht | Status (FL Studio, NanoKonfig, FL-Design), Update-Hinweis, **FL Studio starten** |
| Startbildschirm | Hintergrund (Standard, Bild, Video/GIF, Link), Startton, Lautstärke, Dauer, Vollbild |
| FL-Design | Vorlage, Akzent-, Zweit- und Textfarbe, Helligkeit, Kontrast, Hintergrund in FL. Unter „Erweitert“ alle Einzelwerte des FL-Theme-Editors. Live-Vorschau springt zur bearbeiteten Stelle. |
| nanoKONTROL2 | Taste am Gerät anklicken → Licht und Takt einstellen, auf Reihe/alle übertragen. Lichtshow (Lauflicht, Laufschrift, Intro). Erweitert: Feineinstellungen. |
| Über FL | Festes OstlerTekker-Wasserzeichen, Video über FL (Mac), Retro-Filter |
| Updates | Versionen, Status, letzte Prüfung, nach Updates suchen, installieren, Protokoll |

Nach dem FL-Start bleibt das Tool unsichtbar im Hintergrund (Wasserzeichen) und kommt zurück,
sobald FL beendet wird.

## Updates

- Beim Start fragt das Tool `https://api.github.com/repos/Ostlertekker/ostlertekkers-fl-tool/releases/latest`.
- Gibt es eine neuere Version (MAJOR.MINOR.PATCH), erscheint ein Hinweis auf der Übersicht
  („Jetzt aktualisieren“ / „Später erinnern“ = 24 Stunden Ruhe) und ein Punkt bei „Updates“.
- Download mit Fortschritt → SHA-256 wird mit `SHA256SUMS.txt` aus dem Release verglichen. Stimmt
  sie nicht oder fehlt sie, wird **nicht** installiert.
- Windows: Der Installer läuft leise, schließt das Tool und startet es danach neu.
- Mac: Das Tool beendet sich, ein Skript tauscht die App aus der DMG aus und startet sie neu.
  Geht dabei etwas schief, bleibt die alte Version erhalten.
- Ohne Internet: Meldung „Keine Internetverbindung“, sonst passiert nichts.
- Protokoll für die Fehlersuche: Updates → Technische Details → Öffnen.

## Neue Version veröffentlichen

Einmalig: auf GitHub das öffentliche Repository `Ostlertekker/ostlertekkers-fl-tool` anlegen (leer).

Dann für jede Version, z. B. 2.0.4:

```
bash ~/OstlerTekkersFLTool/release.sh 2.0.4
```

Das setzt die Version in `CMakeLists.txt` und lädt den Code hoch (Commits immer als „OSTLERTEKKER“).
Sobald eine neue Versionsnummer auf `main` ankommt, baut GitHub Actions den Windows-Installer und die
Mac-DMG und Mac-PKG, setzt den Tag `v2.0.4`, erzeugt `SHA256SUMS.txt` und veröffentlicht alles als Release (ca. 15 Minuten).
Die Beschreibung des Releases (auf GitHub bearbeitbar) erscheint im Tool unter „Änderungen“.

## Für Entwickler

- JUCE 8.0.18-security / C++17, ein Fenster mit Seitenleiste. Bausteine für alle Seiten in `Source/Ui.h`.
- Logik getrennt von der Oberfläche: `Updater.h`, `FLTheme.h`, `NanoConfig.h`, `Media.h`, `LocalServer.h`,
  `Platform_*.{mm,cpp}`; Seiten in `Pages.h`, `ThemePage.h`, `NanoPage.h`.
- Version: einzige Quelle ist `set(APP_VERSION "x.y.z")` in `CMakeLists.txt` (der Windows-Installer bekommt sie vom Build).
- Änderungen pro Version: `CHANGELOG.md`. Fremde Bausteine und Lizenzen: `THIRD_PARTY_NOTICES.md`.

## Tests

Laufen automatisch bei jedem Hochladen (GitHub Actions, Job „tests“). Schlägt ein Test fehl, wird kein Release gebaut.

```
python3 tests/python/test_nanokonfig.py                       # FL-Skript (FL wird nachgebildet)
cmake -S . -B build-tests -DOTFL_BUILD_TESTS=ON && cmake --build build-tests --target OstlerTekkersFLToolTests
build-tests/OstlerTekkersFLToolTests_artefacts/Release/OstlerTekkersFLToolTests   # Programm-Logik
```

Geprüft werden: Versionsvergleich, Update-Sicherheit (nur offizielles Repo, exakte Prüfsumme),
lokaler Server (keine Einstellungen/Setups ausliefern, fremde Hosts abweisen), Setup-Export/-Import
(inkl. manipulierter Dateien), Anonymisierung im Problembericht, Übersetzung, NanoKonfig-Funktionen,
Pattern-Modus und Signaturprüfung der Skript-Einstellungen.
- Testen des Updaters ohne GitHub: `OTFL_UPDATE_API=<url-zu-latest.json>` und `OTFL_FAKE_VERSION=1.0.0`.

(c) 2026 OstlerTekker. Kein offizielles Produkt von Image-Line oder KORG. FL Studio ist eine Marke von Image-Line, nanoKONTROL2 von KORG.

## Lizenz

Keine Open-Source-Software. Alle Rechte bei OSTLERTEKKER. Benutzen und unverändert weitergeben: ja. Verändern, umbauen (auch mit KI) oder eigene Versionen veröffentlichen: nein. Details: [LICENSE](LICENSE).

## Samples und mehrere nanoKONTROL2 (ab 2.0.73)

**Dateien:** `Resources/device_OstlerTekkers_NanoKonfig.py` (Skript in FL), `Source/NanoSamples.h` (Daten), `Source/NanoSamplesView.h`
(Raster), `Source/NanoPage.h` (Reiter „Tasten“), `Source/NanoConfig.h` (Einstellungsdatei, Austausch).

**Ablauf:** FL startet je nano ein eigenes Skript (eigener Port, eigener Ausgang, eigene `Engine`). Austausch über kleine Dateien im
Skript-Ordner `OstlerTekkers_NanoKonfig.*`:

| Datei | schreibt | Inhalt |
|---|---|---|
| `.cfg` | FL Tool | alle Einstellungen, dazu `MAP<Port>` (eigene Zuweisungen) und `SHOW<Port>` (eigene Lichtshow), signiert |
| `.<Port>.links` | Skript | Projektname, Kanäle, Zuordnung aller 46 Bedienelemente (nur bei Änderung) |
| `.<Port>.leds` | Skript | 30 LED-Zustände, nur solange der Reiter offen ist |
| `.<Port>.state` | Skript | Lebenszeichen für die Diagnose |
| `.live` | FL Tool | Lebenszeichen des Reiters, Zähler für „Neu erkennen“ und „Gerät zeigen“ |

**Erkennung (nur lesend):** `device.findEventID` → `device.getLinkedParamName`, `channels.getChannelName`. Zustände: A erkannt, F Funktion im
Tool, M von Hand, G Spalte = Kanal, N frei, 0 absichtlich keins, X Name in diesem Projekt nicht vorhanden, C mehrere Kanäle mit dem Namen.
Eigene Zuweisungen speichern den Kanalnamen; bis zu 16 je Taste, die erste im offenen Projekt vorhandene gilt.

**Rangfolge je LED (`Engine.tick`):** 1. klingendes Sample oder Beat-Blinken, 2. Fade der Taste, 3. Lichtshow. `Button.send` schickt nur Änderungen.

**Grenzen von FL:** Dateipfade der Samples gibt die Skript-Schnittstelle nicht heraus. Zwei nanos haben keine Seriennummer, sie sind nur über
den Gerätenamen von Windows/macOS unterscheidbar; nach dem Umstecken kann sich die Reihenfolge ändern („Gerät zeigen“ hilft).
