# OstlerTekkers FL Tool

Dein FL Studio im OSTLERTEKKER-Look: eigener Startbildschirm, eigene Themes und coole Lichter auf dem KORG nanoKONTROL2.
Für **Windows 10/11** und **Mac** (ab macOS 11).

---

## 1. Herunterladen

👉 **[Neueste Version herunterladen](https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases/latest)**

| Du hast … | Lade diese Datei |
|---|---|
| Windows | `OSTLERTEKKERS-ALL-IN-ONE-SETUP.exe` |
| Mac | `OSTLERTEKKERS-ALL-IN-ONE.pkg` *(oder die `.dmg`)* |

Ein Installer für beides: **FL Tool + NanoKonfig** werden zusammen installiert und eingerichtet.

---

## 2. Installieren

### Windows
1. Datei doppelklicken.
2. Blaues Fenster „Der Computer wurde durch Windows geschützt“? → **Weitere Informationen** → **Trotzdem ausführen**.
3. Durchklicken: Lizenz akzeptieren → **Weiter** → **Installieren** → **Fertig**.

### Mac
**Am einfachsten (ohne Warnung):** Terminal öffnen, diese Zeile einfügen, Enter, Mac-Passwort eingeben:
```
curl -fL -o /tmp/fltool.pkg https://github.com/Ostlertekker/ostlertekkers-fl-tool/releases/latest/download/OSTLERTEKKERS-ALL-IN-ONE.pkg && sudo installer -pkg /tmp/fltool.pkg -target / && open "/Applications/OstlerTekkers FL Tool.app"
```
**Oder per Doppelklick:**
1. Datei doppelklicken.
2. Meldung „… kann nicht geöffnet werden“? → **Fertig** klicken.
3. **Systemeinstellungen → Datenschutz & Sicherheit** → ganz nach unten → **Dennoch öffnen** → Passwort eingeben.
4. Durchklicken: **Fortfahren** → **Installieren** → **Schließen**.

> Die Warnung kommt nur, weil das Tool nicht bei Apple/Microsoft gekauft-signiert ist. Das ist normal und nur beim ersten Mal.

---

## 3. Einrichten (2 Minuten)

Öffne das **FL Tool**. Links siehst du die Bereiche:

| Bereich | Was du machst |
|---|---|
| **Übersicht** | Steht bei FL Studio „Nicht gefunden“? → **Ändern …** → FL Studio auswählen. Hier auch: **Setup teilen** (Export/Import als `.otfl`, Doppelklick auf eine `.otfl` lädt sie) und **Sprache / Language** (Deutsch / English). |
| **Startbildschirm** | Bild, Video, GIF oder ★-Effekt als Startbild. Ton und Dauer einstellen. |
| **FL-Design** | Oben eine **Vorlage** wählen (z. B. ★ Holo Galaxy oder ★ LIVEGIG) → **In FL übernehmen**. |
| **nanoKONTROL2** | Taste im Bild anklicken → **Licht** und **Funktion** einstellen (z. B. Kanal stumm, Play, nächstes Pattern). **Pattern-Modus:** TRACK ◀ ▶ = Pattern – / +. Steckt die nano dran, leuchtet sie direkt mit. |
| **Über FL** | Optional: bewegten ★-Effekt leicht über FL legen. |
| **Updates** | Neue Versionen installieren – ein Klick. Unter **Hilfe → Problem melden** schickst du einen Fehlerbericht direkt an OSTLERTEKKER. |

Dann auf **FL Studio starten** (Übersicht). Ab jetzt FL Studio **immer über das FL Tool starten**.

### Theme in FL einschalten (einmalig)
In FL Studio: **Options → Theme settings** → dein OSTLERTEKKER-Theme anklicken → **Accept**.

### nanoKONTROL2 einschalten (einmalig)
1. nano per USB anstecken (KORG KONTROL Editor schließen).
2. In FL Studio: **Options → MIDI settings** → bei **Input** die nanoKONTROL2 anklicken
   → **Enable** an → Controller type: **OstlerTekkers NanoKonfig** → Port **1**.
3. Bei **Output** die nanoKONTROL2 ebenfalls auf Port **1**.

---

## 4. Probleme? Schnelle Hilfe

| Problem | Lösung |
|---|---|
| FL ist nach dem Theme komplett weiß | FL Tool auf die neueste Version updaten, im FL-Design **In FL übernehmen**, dann in FL: Options → Theme settings → anderes Theme anklicken und wieder deins. |
| Theme-Änderung kommt in FL nicht an | In FL das Theme einmal neu anklicken (Options → Theme settings). |
| nano bleibt dunkel | Schritt „nanoKONTROL2 einschalten“ prüfen. KORG Editor geschlossen? Kabel neu stecken. |
| Mac öffnet die App nicht | Systemeinstellungen → Datenschutz & Sicherheit → **Dennoch öffnen**. |
| FL Studio wird nicht gefunden | Übersicht → **Ändern …** → FL Studio im Programme-Ordner auswählen. |
| Video/YouTube im Startbild bleibt schwarz | Internet prüfen; bei YouTube muss das Video Einbetten erlauben. |

**Deinstallieren:** Windows → Einstellungen → Apps → OstlerTekkers FL Tool → Deinstallieren. Mac → App aus „Programme“ in den Papierkorb.
Deine Einstellungen bleiben erhalten, falls du es wieder installierst.

---

© 2026 OSTLERTEKKER · Nicht verändern oder als eigene Version weitergeben – siehe [Lizenz](LICENSE).
Community: [BWK Discord](https://discord.gg/wZ3f8gzppN) · Kein offizielles Produkt von Image-Line oder KORG. FL Studio ist eine Marke von Image-Line, nanoKONTROL2 von KORG.
Entwickler-Infos: [ENTWICKLER.md](ENTWICKLER.md)
