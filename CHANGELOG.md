# Änderungen

Neue Versionen erscheinen automatisch als Update im Programm (Einstellungen → Updates).

## 2.0.96 – Liquid Glass

- Neues Aussehen „Liquid Glass“: durchscheinende Karten, Knöpfe und Seitenleiste mit Lichtkante auf einem weichen Farbverlauf. Auswählen unter Einstellungen → Erscheinungsbild → Hintergrund. Anthrazit und Tiefes Schwarz bleiben.
- nanoKONTROL2: Das Gerät in der Vorschau ist neu gezeichnet, sauber und in jeder Größe scharf. Die Tasten leuchten jetzt von innen.
- Knöpfe geben beim Drücken leicht nach, Dialoge sind rund, kurze Meldungen erscheinen als schwebende Kapsel, und lange Seiten laufen am Rand weich aus.
- Mac mit Trackpad: Regler geben am Anschlag und beim Standardwert ein leichtes Tippen.
- Behoben: Absturz beim Beenden, wenn „Live auf der nano“ eingeschaltet war.

## 2.0.95 – Neue Bewegungen

- Schalter strecken sich beim Umschalten und drücken sich am Rand kurz zusammen.
- Die Markierung gleitet von Reiter zu Reiter, auch in der linken Leiste.
- Menüs wachsen aus der Stelle heraus, an der du klickst.
- Kick Builder: Der Export-Knopf wird zum Fortschrittsbalken und endet mit einem Haken. Das Programm bleibt beim Speichern bedienbar.
- Kick Builder: Die Suche in der Bibliothek ist eine Lupe, die beim Klick zum Suchfeld aufgeht.
- Lautstärke-Regler neigen sich beim Ziehen, je schneller, desto stärker.
- Ist im System „Bewegung reduzieren“ an (Windows: Animationseffekte aus), bleibt alles ruhig.

## 2.0.94 – nanoKONTROL2: Tasten ohne Reaktion

- nanoKONTROL2 (Mac und Windows): Hatte dieselbe nano in zwei FL-Versionen verschiedene Ports, reagierten verknüpfte Tasten, Fader und Drehregler in Projekten der anderen Version nicht, und die Tasten zeigten den Kanal nicht an. Verknüpfungen und eigene Zuweisungen gelten jetzt in beiden Versionen.
- Das FL Tool hält diese eine nano nicht mehr für zwei Geräte. Neue FL-Versionen bekommen möglichst gleich denselben Port.
- Nach dem Update FL Studio einmal neu starten, damit das neue Skript läuft.

## 2.0.93 – Zwei Logos

- Oben links wechseln sich jetzt das OSTLERTEKKER- und das BWK-Logo ab, mit einem neuen Glitch-Effekt. Mit der Maus darüber wechselt es sofort.
- Beide Logos liegen in 4K-Breite vor und werden für jeden Bildschirm passend und scharf verkleinert.

## 2.0.92 – EMX-1 und neuer ESX-1-Klang

- Kick Builder: neue Seite „EMX-1“ direkt neben „ESX-1“. Kicks aus Drum-Klängen und 15 Synth-Oszillatoren, Filter mit DRIVE, alle 16 Effekte und 10 Vorlagen.
- ESX-1: Der Klang folgt jetzt enger dem Original. PITCH stimmt mit der Tabelle im Handbuch überein, Signalweg und Auflösung (44,1 kHz, 16 Bit) entsprechen dem Gerät, und LEVEL bestimmt, wie stark die Röhre zerrt. Werte, die Korg nicht veröffentlicht, sind angenähert.
- Gespeicherte ESX-1-Kicks behalten ihre Tonhöhe (höchstens ¼ Halbton Abweichung), klingen aber etwas anders als bisher.
- FX EDIT 1 und 2 zeigen beim Darüberfahren, was sie beim gewählten Effekt einstellen.

## 2.0.91 – Neues Aussehen

- Neue, schlichte Oberfläche im Stil von macOS, weiterhin dunkel: schwebende Seitenleiste mit farbigen Symbolen, ruhige Karten ohne Rahmen, runde Knöpfe, neue Schalter und Regler.
- Schrift: auf dem Mac die Systemschrift von Apple, unter Windows weiter Inter. Texte sind etwas größer und besser lesbar.
- Die Titelleiste des Fensters ist jetzt immer dunkel, passend zum Programm.
- „Tiefes Schwarz“ gibt es weiter unter Einstellungen → Erscheinungsbild.

## 2.0.90 – Fehler behoben

- Electribe Manager: „Ältere Stände“ holt jetzt immer den gewählten Stand zurück. Bei fünf Ständen konnte der älteste verloren gehen. Nicht gespeicherte Änderungen werden vorher gesichert.
- Memory X (ESX-1): Wird ein Stereo-Sample zu Mono, bleiben Start, Ende, Stimmung und Stretch erhalten.
- Lizenz: Ging die Uhr des Rechners einmal vor, bleibt die Lizenz danach nicht mehr gesperrt.
- FL-Design: Themes landen im richtigen Ordner, auch wenn der Benutzerordner in FL verlegt wurde.
- nanoKONTROL2: „Kanal Solo“ trifft den richtigen Kanal, auch wenn im Channel Rack eine Gruppe gefiltert ist.
- Kick Builder: Läuft die Lizenz ohne Internet ab, bleibt der angefangene Kick erhalten und ist nach der nächsten Prüfung wieder da.
- KORG Custom Lab: Zu große Dateien werden beim Vergleichen nicht mehr als „identisch“ gemeldet.

## 2.0.89 – NovaStage ohne Controller

- Neues Runtime-Skript: erkennt mehrere Melos gleichzeitig, und „Keine Playlist verwenden“ nimmt die Playlist-Farben in FL zurück. Bitte einmal unter NovaStage → Einrichten auf „Ersetzen …“ drücken und FL neu starten. Das alte Skript wird gesichert.
- Wird eine Melo stumm geschaltet, gilt sie sofort als gespielt.
- Neuer Knopf „Originalfarben“ im Performance Monitor: setzt die Farben im Channel Rack auf den Stand beim Laden des Projekts.
- Der MIDI-Port „Nova Stage Runtime“ wird von selbst angelegt, ohne loopMIDI. Gibt es ihn schon, wird er mitbenutzt statt doppelt angelegt. Windows: ab Windows 11 25H2 und mit Microsofts MIDI-Werkzeugen (zurzeit eine Vorschau).
- Einrichten zeigt jetzt den Status von Port, Skript und Verbindung zu FL und sagt, was zu tun ist.
- Fehler behoben: Die Protokolldatei des Skripts wuchs ohne Grenze. Die Anzeige „Verbunden“ konnte kurz flackern.

## 2.0.88 – Sicherheits-Update

- Bitte alle aktualisieren: Manipulierte Bilder, Audiodateien, Setups und ESX-Dateien aus fremder Hand können das FL Tool nicht mehr zum Absturz bringen oder Schlimmeres anrichten.
- Neue, sicherere Version des Programmgerüsts (JUCE 8.0.18-security).
- Updates werden doppelt geprüft: beim Update-Server und bei GitHub, und direkt vor dem Installieren noch einmal.
- Setup-Dateien (.otfl) und Lab-Projekte (.korglab) werden strenger geprüft.
- Kick Builder: Presets mit kaputten Zahlen werden abgefangen.

## 2.0.87 – Memory X: mehr Platz für Samples

- Electribe Manager, neuer Reiter „Memory X“: zeigt den Speicher und macht mit einem Klick Platz. Drei Stufen: „Beste Qualität“ (ohne Klangverlust), „Ausgewogen“ und „Maximal Platz“, dazu eigene Einstellungen.
- Vorschau für jedes Sample mit Vorher/Nachher zum Anhören. Haken weg, und das Sample bleibt, wie es ist.
- Es entsteht immer eine Kopie, die danach neu eingelesen und mit dem Original verglichen wird. Patterns zeigen weiter auf die richtigen Samples.
- „Memory X: mehrere …“ auf der Projektseite optimiert viele Projekte auf einmal.
- Sample-Bank für die ESX-1 (Beta): mehrere kurze Samples als Slices in einem Sample. Spart Sample-Plätze.
- Der Becher ist im KORG Custom Lab ausgeblendet, weil er vor „Export“ und „Datei öffnen“ hing.

## 2.0.86 – NovaStage und APC Mini MK2 mit eigener Lizenz

- NovaStage und APC Mini MK2 haben jetzt eine eigene Lizenz mit eigenem Schlüssel (NS-…). Ein Schlüssel gilt für beide. Der Kick Builder behält seine Lizenz (KB-…) und bleibt unverändert.
- Wird ein Schlüssel auf der falschen Seite eingegeben, sagt das FL Tool, wohin er gehört. Er wird dabei nicht verbraucht.
- Fehler behoben: WAV-Dateien unter 44,1 kHz (z. B. 22 kHz) hätte die ESX-1 nach dem Export im Electribe Manager zu hoch abgespielt. Betroffene Samples zeigt „Prüfen“ an, bitte einmal neu laden.

## 2.0.85 – Electribe Manager, Mini-Meter, eigenes FL-Bootlogo

- KORG Custom Lab: neuer Bereich „Electribe Manager“ für KORG ESX-1 und electribe 2 / sampler. Projekte als Kacheln, Patterns mit Step-Raster und allen Part-Werten, Samples (anhören, ersetzen, hinzufügen, verschieben, als WAV speichern), Songs der ESX-1, Rückgängig, Prüfung vor dem Export.
- Formate: .ESX, .e2pat, .e2spat, .e2allpat, .e2sallpat, e2sSample.all. Originaldateien bleiben unverändert, die letzten fünf Stände jedes Projekts bleiben erhalten.
- Mini-Meter: kleines Fenster mit Pegel, Spektrum oder Wellenform, Stereobild und Lautheit, das auf die Musik aus FL Studio reagiert. Ein- und ausblenden über das Symbol unten in der Seitenleiste. Mac: ab macOS 14.2.
- FL-Design, Reiter „FL-Start“: eigenes Bild einfügen. Der Hintergrund wird automatisch entfernt wie beim Fenster-Anhänger, abschaltbar. Das Bild bleibt auch beim Theme-Wechsel und wird beim Teilen des Setups mitgenommen.
- Fehler behoben: Das eigene Bootlogo erschien in FL nicht, wenn dort „Show startup splash screen“ aus war oder das Theme nicht in FL angeklickt wurde. Das FL Tool stellt beides jetzt selbst ein (nur solange FL geschlossen ist) und nimmt es beim Ausschalten zurück.

## 2.0.84 – FL-Design aufgeräumt

- FL-Design ist jetzt in fünf Reiter geteilt: Themes, Farben, Hintergrund, FL-Start und Mehr. Nichts ist weggefallen.
- Theme-Pack in drei Gruppen: Schlicht, Animiert, Holo. Dein aktuelles Theme ist beim Öffnen schon markiert.
- Rechts steht nur noch eine Vorschau, dazu der Knopf „In FL übernehmen“. Beim Reiter „FL-Start“ zeigt sie dein Bootlogo.
- Holo Color Pack ist zugeklappt, bis du es brauchst. Die eigene Kombination ist jetzt auch im schmalen Fenster zu sehen.
- Der Becher ist im FL-Design ausgeblendet, weil er vor der Vorschau hing.
- Feineinstellung (Regler, Farben, Meter, Wellenform, Raster, Optionen) zeigt einen Bereich zur Zeit.

## 2.0.83 – Neue Oberfläche und Fehlerbehebungen

**Oberfläche**
- Menü neu geordnet: Start, Controller, Design & Stage, Tools, System. Die Leiste lässt sich schmal schalten (nur Symbole).
- Übersicht ist jetzt ein Dashboard: Systemstatus, Schnellzugriff, Setup und letzte Aktualisierungen.
- Neuer Bereich „Einstellungen“ mit Allgemein, Erscheinungsbild, FL Studio, Setup & Backup und System.
- Einheitliche Karten, Knöpfe, Schalter, Auswahlfelder und Menüs auf allen Seiten. Hintergrund: Anthrazit oder tiefes Schwarz.

**nanoKONTROL2**
- Zweite nano nachträglich anstecken oder eine abziehen: Die Live-Vorschau verbindet sich von selbst neu.
- Kabel kurz raus und wieder rein: Die nano wird sofort neu eingestellt.
- Mac: Anstecken wird auch erkannt, wenn vorher gar kein MIDI-Gerät da war. Hilfsprogramme von FL gelten nicht mehr als laufendes FL.
- Windows: Einstellungen springen nicht mehr auf eine alte Datei zurück, wenn es mehrere Dokumente-Ordner gibt.
- Tasten-Funktionen „Kanal stumm/solo“ gehen auch in älteren FL-Versionen.
- Antwortet das Gerät nicht, stellt das Skript die nano trotzdem ein.
- Lange Patterns mit vielen verknüpften Tasten bremsen FL nicht mehr.

**Weitere Fehler**
- Windows: „Jetzt neu starten“ nach dem Sprachwechsel startet das FL Tool wieder. FL Studio wird auch auf anderen Laufwerken gefunden.
- Bei der Auswahl von FL Studio wird geprüft, ob es wirklich FL ist.
- Der Becher verdeckt im Kick Builder und in NovaStage keine Knöpfe mehr (dort ausgeblendet) und wird im kleinen Fenster kleiner.

## 2.0.82 – Pinnadel

- **Pinnadel** oben in der linken Ecke, auch in NovaStage: Klick hält das Fenster über FL Studio, noch ein Klick löst es.
- Angepinnt lässt sich das Fenster viel kleiner ziehen, damit es neben FL passt. Die Einstellung bleibt nach einem Neustart.
- Im Kick Builder ruht die Pinnadel, damit seine Synth-Fenster nicht dahinter verschwinden.
- „Detect“ in NovaStage ist wieder entfernt.

## 2.0.81 – NovaStage: Detect

- **Detect** im Fenster „Einrichten“: prüft live Skript, MIDI-Port, FL Studio und Verbindung und sagt bei jedem Punkt, was noch zu tun ist.
- Zeigt alle Kanäle aus FL: welche als Melo erkannt sind (mit BPM und Länge), welche gerade laufen und welche nicht zählen.
- Das Runtime-Skript ist dafür neu: im FL Tool auf „Ersetzen“ klicken und FL einmal neu starten.

## 2.0.80 – Eigene Lichtshow-Effekte und Live-Vorschau auf der nano

- **Neuer Reiter „Eigene Effekte“:** Lichter mit der Maus auf das Gerät malen, Bild für Bild. Kopieren, verschieben, umkehren,
  Tempo und Ablauf wählen. Bis zu 50 eigene Effekte, jeder mit Namen.
- **Vorlagen:** leer, Laufschrift oder jeder vorhandene Effekt als Bilder zum Umbauen.
- Eigene Effekte stehen im Reiter „Licht“ in der Auswahl, auch für ein einzelnes Gerät.
- **„Live auf der nano“** sitzt wieder oben auf der Seite und ist immer zu sehen. Beim Malen zeigt die nano auch dann live mit,
  wenn FL offen ist und gerade nicht spielt.

## 2.0.79 – APC Mini MK2 mit eigenem Menüpunkt, NovaStage aufgeräumt

- **APC Mini MK2** steht jetzt direkt in der linken Leiste: Skript „Link Pads“ installieren und Bildschirmschoner einstellen.
- **Performance Monitor** öffnet sich immer im FL Tool, nicht mehr auf einem zweiten Bildschirm oder 7-Zoll-Display.
- Die Skripte „OnePattern“ und „Akai Fire“ sind nicht mehr dabei. Schon installierte bleiben in FL unverändert.
- Credits: neuer Link zu AKSSIR.

## 2.0.78 – Abriss: die Lichtshow, die deinen Track mitspielt

- **Neu: Abriss.** Jedes Sample schlägt genau an seiner Taste ein, die Kick als fette Welle über das ganze Gerät. Treffen sich
  zwei Wellen, kracht es.
- **Alle Kicks stumm:** Ein Licht nach dem anderen geht aus, bis nur noch ein Herzschlag bleibt. **Kick zurück:** Drop, alle 30 Lichter.
- Kicks werden am Namen erkannt (auch „Kikk“ oder „Kigg“), mehrere sind kein Problem: Wechseln läuft weiter, erst wenn alle
  stumm sind, stirbt das Licht. Du kannst auch eine bestimmte Kick wählen. Mit mehreren nanos laufen Kick und Drop über alle Geräte.

## 2.0.77 – Lichtshow kommt auf der nano an, zwei Ostler-Effekte

- **Behoben:** Der gewählte Effekt lief nicht auf der nano, wenn für sie früher ein eigener Effekt eingestellt war. Die Auswahl
  gilt jetzt immer. Mit mehreren nanos bleibt ein bewusst anderer Effekt auf einem Gerät erhalten.
- **Hinweis nach einem Update:** Läuft FL noch mit der alten Version, steht das jetzt direkt beim Effekt.
- **Vorschau:** zeigt nur noch die Lichter auf dem Gerät, nichts mehr daneben.
- **Neu: Ostler 1 und Ostler 2.** Alle 30 Lichter am Anschlag. Achtung, die beiden blitzen sehr schnell.

## 2.0.76 – 50 neue Lichtshow-Effekte für den nanoKONTROL2

- **27 Effekte, die größer sind als das Gerät:** Komet, UFO, Güterzug, Tsunami, Schwarzes Loch, Laser von außen und mehr. Sie
  kommen von draußen, fliegen durch und verschwinden wieder. Mit mehreren nanos wandern sie von einem Gerät zum anderen.
- **23 Effekte auf dem Gerät:** Feuer, Equalizer, Kick-Pumpe, Tekk-Stampfer, Build-up & Drop und mehr.
- **Mega-Mix** spielt alle im Wechsel, „Mix über den Rand hinaus“ nur die großen. Mit Pfeilen durchblättern, Tempo einstellbar.
- Alles läuft im Takt von FL. Die bisherigen Effekte sind unverändert dabei.

## 2.0.75 – Bildschirmschoner für die APC Mini MK2

- **NovaStage → APC Mini MK2:** Laufschrift, Uhrzeit oder Rainbow auf den Pads, solange FL Studio zu ist. Mit Vorschau,
  eigener Startzeit und Geschwindigkeit. Startest du FL Studio, ist der APC sofort wieder frei.
- **Im Hintergrund laufen (auf Wunsch):** Das FL Tool startet mit dem Rechner und läuft ohne Fenster weiter. Das Symbol sitzt
  in der Menüleiste (Mac) oder neben der Uhr (Windows). Ohne den Schalter bleibt alles wie bisher.

## 2.0.74 – NovaStage direkt im FL Tool, eigene MIDI-Ports

- **NovaStage (von AKSSIR):** läuft direkt im FL Tool, auf Mac und Windows, ohne eigenes Programm. Mit Performance Monitor
  (Melo, Restzeit, Dashboard, Playlist, auch auf einem 7-Zoll-Display), Playlist Builder und Audio Renamer.
- **Mit Lizenz:** NovaStage gehört zum Kick Builder. Ein Schlüssel schaltet beides frei, wer den Kick Builder schon hat, muss
  nichts tun.
- **FL-Skripte** für NovaStage Runtime, Akai Fire und APC Mini MK2 per Knopf installieren. Ein vorhandenes Skript wird
  vorher gesichert.
- **Eigene MIDI-Ports:** virtuelle Ports anlegen, stumm schalten und löschen. Auf dem Mac ohne Zusatzprogramm, unter
  Windows 11 über Microsofts MIDI-Werkzeuge.

## 2.0.73 – nanoKONTROL2 kinderleicht, Samples je Gerät, Kick Builder aufgeräumt, Themes ohne Hänger

- **nanoKONTROL2 aufgeräumt:** statt neun Reitern nur noch Start, Tasten, Licht und Hilfe. Lichtstudio, Sequencer, Audio,
  Presets, Profile, Direktbelegung, MIDI-Monitor und die Experten-Regler sind aus dem Menü entfernt. Was damit schon
  eingestellt war, läuft weiter. „Alles auf Standard“ fragt jetzt vorher nach.
- **Kick Builder und ESX-1 Builder:** Export Center entfernt. **Speichern** und **Exportieren** sitzen jetzt auf beiden
  Seiten oben rechts an derselben Stelle und gelten für die offene Seite.
- **ESX-1 Builder:** „Übernehmen“, „Samples …“, „Zufall“ und „Nach FL ziehen“ aus der Leiste entfernt.

- **Samples unter „Tasten“:** zeigt für jede nano, welches Sample an welcher Taste hängt. Vorhandene
  „Link to controller“-Verknüpfungen werden aus dem offenen Projekt gelesen, am Projekt wird nichts geändert.
- **Von Hand zuweisen:** Klick auf eine Taste, Sample wählen. Gilt nur für diese nano und merkt sich den Kanalnamen, bleibt
  also beim Umsortieren richtig. Beim erneuten Erkennen bleibt die eigene Wahl erhalten.
- **Lichtshow läuft bei Play, Pause und Stop.** Klingt ein Sample, leuchtet seine Taste darüber, danach übernimmt wieder die
  Show. Abschaltbar unter „Licht“.
- **Eigene Lichtshow je nano** (bei mehreren Geräten) und „Gerät zeigen“ (die gewählte nano blinkt kurz).

- **FL Studio 21 bis 2025:** Themes werden mit stehendem Hintergrundbild und dem normalen FL-Startbild eingetragen. Der
  bewegte HTML-Hintergrund kann ältere Versionen zum Hängen bringen. Farben und Bild bleiben gleich.
- **Reparatur:** Ist so ein Theme schon aktiv, stellt das FL Tool es beim Öffnen von selbst um, sobald FL beendet ist.
  Die alte Datei liegt danach in `Themes/_Sicherungen`.
- Sind mehrere FL-Versionen installiert, zählt die älteste, weil sich alle denselben Theme-Ordner teilen.
- Mit FL Studio 2026 bleibt alles wie bisher.

## 2.0.72 – ESX-1 Builder: eine kompakte Werkzeugleiste

- **ESX-1 Builder:** Aus drei Zeilen über der Wellenform wird eine, geordnet nach Transport, Part, Ansicht, Werkzeugen
  und Ausgabe. Der gewonnene Platz geht an Wellenform und Mixer.
- Bei schmalem Fenster zeigen die selteneren Knöpfe nur ihr Symbol, die Bezeichnung steht im Tooltip.
- **Nach FL ziehen** geht im ESX-1 Builder jetzt auch mit gedrückter Maus.

## 2.0.71 – Mehrere nanoKONTROL2: Tasten getrennt, Lichtshow auf allen

- **Mehrere nanoKONTROL2:** Jedes Gerät hat wieder seine eigenen Tasten, Fader und Verknüpfungen in FL. Ein Druck auf dem
  einen ändert nichts am anderen.
- **Lichtshow bei Pause** läuft auf allen Geräten mit demselben Effekt, auch wenn auf einem noch Tasten an sind. Nach
  einem Tastendruck zeigt dieses Gerät 6 Sekunden lang seine Tasten, dann läuft die Show dort weiter.
- Mit nur einem Gerät bleibt alles wie bisher.

## 2.0.70 – Zwei oder drei nanoKONTROL2 laufen gemeinsam, alte Belegungen gelten weiter

- **Mehrere nanoKONTROL2:** Eine Taste auf einem Gerät gilt sofort auch auf den anderen, mit Beat Sync und LEDs. Die
  Lichtshow bei Pause geht auf allen gemeinsam an und aus und beginnt mit demselben Effekt.
- **NanoKonfig → Übersicht:** Auswahl „Wie viele nanoKONTROL2 hast du?“ mit Automatisch, 1, 2 oder 3 Geräten. Weitere
  Geräte werden in FL schon vorbereitet, auch wenn sie noch nicht angesteckt sind.
- **Alte Belegungen:** Was vorher mit „Link to controller“ verknüpft war, gilt weiter, solange die Taste keine neue
  Verknüpfung oder Funktion hat. Auch eine eigene Belegung aus dem KORG KONTROL Editor wird übernommen.
- **Einrichtung nach einem Update:** Läuft FL gerade, trägt das FL Tool alles ein, sobald FL beendet ist. Unter Windows
  startet es nach dem Update im Konto des angemeldeten Nutzers.
- **Diagnose:** zeigt bei laufendem FL für jede nano, ob das Skript läuft und das Gerät antwortet. „Datei weicht ab“
  erscheint nicht mehr wegen einer Vorschau, eine echte Abweichung wird von selbst behoben.
- **Mixer-Spur stumm:** Die LED zeigt den echten Zustand der Spur.
- **Fenster-Anhänger:** kleinere, modernere Vorschau. Beim eigenen Bild lässt sich wählen, ob der Hintergrund entfernt
  wird oder bleibt.
- **Channel Rack Background** ist wieder entfernt, samt der Freigabe „Bildschirmaufnahme“, die es gebraucht hat.

## 2.0.69 – Rack-Bild steht still, leere Inserts sind still, Samples auf die Ebenen ziehen

- **Channel Rack Background:** Das Bild erscheint nur noch im Channel Rack. Liegt der Sampler oder ein anderes
  FL-Fenster davor, bleibt es dort frei, auch bei gleicher Hintergrundfarbe.
- **Channel Rack Background:** Beim Scrollen bleibt das Bild stehen, nur die Kanäle bewegen sich.
- **Kick Builder:** Leere Inserts sind wirklich leer. Einschalten macht erst Klang, wenn ein Sample drin ist.
  Synth-Ebenen aus Presets klingen weiter. Sind alle Inserts aus, bleibt Play still.
- **Kick Builder:** Kein versteckter siebter Platz mehr für neue Samples. „In KICK PRO übernehmen“ und Samples aus der
  Bibliothek landen immer auf einem sichtbaren Insert. Alte Presets ziehen beim Laden auf einen freien Insert um.
- **Kick Builder:** Samples lassen sich aus der Bibliothek oder vom Rechner direkt auf die Ebenen oben ziehen.
- **Kick Builder:** Tension jetzt auch beim Fade-out, als Punkt auf der Kurve und als Feld oben.
- **Kick Builder:** Rückgängig holt auch entfernte Samples zurück.
- **Kick Builder und ESX-1 Builder, Samples gehen nicht mehr verloren:** Jedes benutzte Sample wird in einen eigenen
  Sample-Ordner kopiert, Presets nutzen nur noch diese Kopie. Der ursprüngliche Ordner darf danach umbenannt, verschoben
  oder gelöscht werden. Vorhandene Presets werden beim Öffnen des Kick Builders automatisch nachgezogen, solange ihre
  Samples noch am alten Platz liegen. Zu finden über die Preset-Liste → „Sample-Ordner zeigen“.

## 2.0.68 – Bild hinter dem Channel Rack, Fade-in und Startzeit im Kick Builder, ESX-1 Builder überarbeitet

- **FL-Design → Channel Rack Background (Mac):** eigenes Bild (JPG, PNG) hinter den Elementen des Channel Racks.
  Aktivieren, deaktivieren, entfernen, Transparenz, Größe und Position mit Vorschau. FL selbst wird dabei nicht
  verändert: Das Tool legt das Bild als durchklickbare Ebene über FL und lässt Steps, Knöpfe und Schrift frei.
  Braucht macOS 12.3 oder neuer und die Freigabe „Bildschirmaufnahme“; das FL Tool muss laufen.
- **Kick Builder, Startzeit:** neuer Regler „Start“ neben „Länge“. Er legt fest, ab welcher Stelle das Sample spielt.
- **Kick Builder, Fade-in:** in der Ansicht „Ebenen“ am Anfang jeder Ebene. Dreieck ziehen = Dauer, Punkt auf der
  Kurve hoch oder runter = Tension. Beides geht auch über die Felder oben. Gezeigte Kurve und Klang sind dieselbe.
  Startzeit, Fade-in und Tension gelten je Ebene und werden im Preset gespeichert. Alte Presets klingen wie vorher.
- **Mixer:** Mausrad über einem Effekt verschiebt ihn in der Kette nach oben oder unten.
- **ESX-1 Builder:** Presets sitzen jetzt oben in derselben Preset-Leiste wie beim Kick Builder, eigene unter
  „Eigene“. Dieselben Knöpfe für Play, Loop und Stopp an derselben Stelle, der Loop läuft im Takt und übernimmt
  Änderungen sofort. Überschrift und „Laden“ entfallen, alle Beschriftungen sind ganz lesbar.
- **nanoKONTROL2:** Ein Rest aus einem früheren Fehler („nanoKONTROL2-2“ als dritte nano in FL) wird aufgeräumt.
  Die Diagnose meldet nicht mehr fälschlich „Datei weicht ab“ und zählt jede nano nur einmal.

## 2.0.67 – Zwei nanoKONTROL2 mit denselben Funktionen, Partikel-Effekte entfernt

- **Zwei nanos tun dasselbe:** FL merkt sich bei „Link to controller“ immer den Port. Was auf der ersten nano
  verknüpft war, ging auf der zweiten (anderer Port) deshalb nicht, und auch das Blinken im Beat fehlte dort.
  Jetzt gelten die Verknüpfungen für alle nanos, obwohl jede in FL ihren eigenen Port hat. Einmal verknüpfen
  reicht. Ist ein Regler auf der zweiten nano eigens verknüpft, gilt dort weiter die eigene Verknüpfung.
  Verknüpfungen anderer Controller bleiben unberührt.
- **Windows:** Zwei gleiche nanos werden jetzt richtig eingetragen (vorher bekam die zweite einen Gerätenamen,
  den FL nicht kennt).
- **LEDs:** Findet das Tool für die zweite nano keinen eigenen Ausgang, nimmt es der ersten ihren nicht mehr weg.

- **Partikel-Effekte am Fenster-Anhänger wieder entfernt.** Der Anhänger (Becher oder eigenes Bild) bleibt.
- **Download-Server:** Lehnt GitHub eine Abfrage ab (Abfragelimit oder ungültiger Schlüssel), liefern die
  Discord-Links trotzdem die neueste Datei, statt mit Fehler 500 abzubrechen. Das Einrichtungsskript prüft den
  GitHub-Schlüssel vor dem Speichern.

## 2.0.66 – Partikel-Effekte am Fenster-Anhänger

- **Neue Effekte beim Bewegen des Fensters:** Blut, Lean, Funken, Glut, Konfetti, Rauch, Blitze und Glitzer
  fliegen vom Anhänger aus durch das ganze Programmfenster. Die Partikel sind träge: Ruckt das Fenster, bleiben
  sie zurück und fliegen quer durchs Bild. Je stärker die Bewegung, desto mehr.
- **Blut und Lean tropfen** (auch kurz nach, solange der Anhänger schwingt) und hinterlassen Flecken unten und
  an den Seiten des Fensters, die an der Wand herunterlaufen und nach ein paar Sekunden verblassen.
- **Einstellungen → Anhänger-Effekte:** Jeder Effekt einzeln an/aus, mehrere gleichzeitig. Stärke: Wenig,
  Normal, Viel. „Zufällig wechseln“: immer einer der gewählten, alle paar Sekunden ein anderer.
  Die Vorschau in den Einstellungen zeigt die gewählten Effekte live.
- **Updates und Downloads laufen über den eigenen Server** statt direkt über GitHub (Vorbereitung, damit das
  GitHub-Repo privat werden kann). Die Discord-Links und das Update im Tool funktionieren danach weiter.
  Solange der Server nicht erreichbar ist, fragt das Tool wie bisher direkt bei GitHub.
- **Windows-Installer ohne Packen:** Einige Virenscanner (KI-Erkennung) haben den gepackten Installer als
  „verschleiert“ gemeldet (Fehlalarm). Der Installer ist jetzt ungepackt und dadurch etwas größer. Links im
  Installer zeigen auf den Discord statt auf GitHub.
- Standard: Blut an. Die Effekte lassen alle Mausklicks durch, laufen nur, solange etwas zu sehen ist, und
  sind auf höchstens 750 Partikel begrenzt. Mit „Fenster-Anhänger: Aus“ sind auch die Effekte aus.

## 2.0.65 – Kick Builder überarbeitet, eigenes Bild als Anhänger, Download-Statistik nur echte Nutzer

### Kick Builder
- **Reingezogene Kicks klingen wie das Original.** Ein Sample in einem Insert lief bisher noch durch die
  Synth-Verzerrung (Harmonics, Saturation, Distortion), die Synth-Lautstärke und die Stereo-Breite dieser
  Ebene. Das fällt jetzt weg. Getestet: Das Ergebnis weicht vom Original nur noch um weniger als −30 dB ab
  (unhörbar).
- **Alle Inserts nehmen Samples auf**, auch Insert 3 (früher „Body“).
- **Ebenen heißen jetzt „Insert 1“ bis „Insert 6“.** Die Ebene „Samples“ ist entfernt. Doppelklick auf ein
  Sample in der Bibliothek legt es auf das erste freie Insert.
- **Preset „Init“ ist leer:** keine Samples, alle Inserts aus, neutraler Master (0 dB, kein Valve Force, kein
  Limiter). Wird ein Sample reingezogen, geht das Insert an. Der Kick Builder startet mit Init.
- **Fade-out oben einstellen:** In der Ebenen-Ansicht oben das Dreieck am Clip-Ende nach links ziehen
  (Doppelklick = aus). In den Karten unten ist der Fade-Griff entfernt.
- **Länge oben ziehen repariert:** Das Kästchen springt nicht mehr zurück, die Wellenform verzerrt beim Ziehen
  nicht mehr (die Zeitachse bleibt beim Ziehen fest). Nach dem Loslassen wird die Länge so nachgeregelt, dass
  die Ebene dort endet, wo das Kästchen hingezogen wurde (bei tiefen Basswellen auf etwa ±10 ms genau).
- **Pitch-Regler:** Alle Inserts zeigen dieselbe Null in der Mitte, in Halbtönen ab der Grundstimmung
  (vorher z. B. „170“ bzw. „4,20“, weil intern Hz).
- **Bibliothek:** Ordner öffnen schließt die anderen Ordner auf derselben Ebene.
- **Oben entfernt:** „Zufall“, „Chaos“ und „Init“. Ein Klick auf den Preset-Namen öffnet jetzt die Preset-Liste
  wie in FL Studio (Init, Favoriten, Eigene, Kategorien, Haken beim aktuellen Preset).
- **Mixer:** Neben An/Aus jedes Moduls gibt es ein „X“ zum Löschen (Rückgängig möglich).

### Fenster-Anhänger: eigenes Bild
- Einstellungen → Anhänger-Motiv: „Becher (Original)“ oder „Eigenes Bild“ mit „Bild wählen …“ (JPG/PNG).
- Der Hintergrund wird **lokal** entfernt (keine Dienste aus dem Netz): PNG-Transparenz wird übernommen, sonst
  erkennt das Tool die Hintergrundfarbe am Bildrand. Ohne einfarbigen Hintergrund wird das ganze Bild
  (abgerundet) verwendet.
- Der Anhänger hat die Form des Motivs, **ohne Rahmen**, mit Seitenkante, Glanz und Schatten. Er hängt an der
  **vorhandenen Kugelkette** über einen Metallring durch ein Loch im Motiv (oder über eine Öse an der
  Oberkante, wenn dort kein Platz für ein Loch ist) und schwingt wie der Becher.
- Vorschau in den Einstellungen. Der Becher bleibt Standard und funktioniert wie bisher.

### Download-Statistik: nur echte Nutzer

- **Eigene Downloads zählen nicht mehr** (Server): Wer im Admin-Dashboard angemeldet ist, dessen Browser und
  Netz gelten als „eigen“. Klicks auf die Discord-Links und Updates daraus werden nicht mitgezählt. Gespeichert
  wird nur ein Hash, keine IP. Im Dashboard gibt es dazu eine Liste der eigenen Netze, die letzten Downloads
  zum Löschen eigener Test-Downloads und eine Korrektur für eigene GitHub-Downloads von früher.
- **Gezählt wird ab dem öffentlichen Start (Version 2.0.60):** Ältere Versionen haben nur Tests geladen.
  Die Startversion ist im Dashboard einstellbar.
- **Updates aus dem Tool werden gezählt:** Nach einem geprüften Update meldet das FL Tool kurz die Version und
  das System, ohne persönliche Daten. So zeigt das Dashboard echte Updates getrennt von deinen eigenen.
- Dashboard: Die Tabelle „Sicherheit“ überschrieb die Supporter-Liste (doppelte ID), das ist behoben.

## 2.0.64 – nanoKONTROL2: NanoKonfig wird in FL zuverlässig gefunden, Selbstreparatur, Diagnose

- **Ursache behoben: „OstlerTekkers NanoKonfig“ fehlte bei manchen in FLs MIDI-Einstellungen.** Das Skript
  wurde bisher immer nach „Dokumente\Image-Line\…“ kopiert. FL sucht Controller-Skripte aber in seinem eigenen
  Benutzerdaten-Ordner (FL: Options → File settings → User data folder). Ist „Dokumente“ z. B. per OneDrive
  umgeleitet oder wurde in FL ein anderer Ordner gewählt, lag das Skript am falschen Ort. Das Tool liest diesen
  Ordner jetzt aus FLs Einstellungen (Windows-Registry, Mac: reg.xml) und installiert dorthin. Gibt es
  zusätzlich einen FL-Ordner unter „Dokumente“, wird er mit aktualisiert.
- **Selbstreparatur beim Start:** Fehlt die NanoKonfig, wird sie installiert. Ist sie veraltet oder beschädigt,
  wird sie erneuert. Die Einstellungsdatei wird passend geschrieben. Danach trägt das Tool die nano in FL ein.
- **Später angesteckt:** Wird eine nano angesteckt, während das Tool läuft, trägt es sie automatisch in FL ein.
  Nach dem Beenden von FL prüft es noch einmal, damit eine von FL neu gemerkte nano beim nächsten Start
  sofort passt.
- **Diagnose erweitert** (nanoKONTROL2 → MIDI → Diagnose): zeigt den FL-Benutzerordner und den Zustand in FLs
  MIDI-Einstellungen (eingetragen, Port und Ausgang je nano, oder was noch fehlt und wann es automatisch
  passiert). Außerdem zeigt sie, ob der MIDI-Anschluss von einem anderen Programm belegt ist, z. B. dem KORG
  KONTROL Editor.
- **Neu: LED-Test** in der Diagnose. Alle LEDs aller angeschlossenen nanos laufen einmal durch, unabhängig
  von FL und Samples, mit Rückmeldung, ob das Gerät geantwortet hat.
- Protokoll (`protokoll.txt`): Ordner, Zustand der NanoKonfig und jede Änderung an FLs MIDI-Einstellungen
  werden notiert.

## 2.0.63 – Zwei nanoKONTROL2 gleichzeitig

- **Zwei (oder mehr) nanoKONTROL2:** Das FL Tool trägt jede angeschlossene nano in FL ein. Jede bekommt das
  Skript „OstlerTekkers NanoKonfig“, einen eigenen Port und ihren eigenen Ausgang (FL nennt die zweite
  „… #2“). Damit laufen Lichtshow, Beat-Sync, Blinken und die Tasten auf allen nanos.
- **Gleiche Lichtshow auf allen nanos:** Die Effekte der Lichtshow kommen auf jeder nano in derselben
  Reihenfolge und im selben Takt.
- **Live-Vorschau im Tool** (wenn FL nicht läuft) leuchtet jetzt auf allen angeschlossenen nanos.

## 2.0.62 – Bibliothek in der Leiste, Fade-out, nanoKONTROL2 ohne Einstellen

- **nanoKONTROL2 ohne Einstellen (Windows und Mac):** Das FL Tool trägt die nano beim Start und vor jedem
  FL-Start selbst in FLs MIDI-Einstellungen ein: Eingang an, Controller type „OstlerTekkers NanoKonfig“,
  freier Port und der passende Ausgang mit demselben Port. Den Ausgang brauchen Beat-Sync und das Blinken der
  LEDs. Auch eine alte Zuordnung (z. B. „nanoKONTROL2 BeatSync“ oder Generic) wird ersetzt. Das passiert nur,
  solange FL nicht läuft. Beim FL-Start gibt das Tool außerdem den MIDI-Anschluss der nano frei, denn unter
  Windows kann ihn nur ein Programm gleichzeitig benutzen.
- **Kick Builder: Bibliothek in der linken Leiste.** Im Kick Builder zeigt die linke Leiste jetzt die
  Bibliothek statt des Menüs (über ☰ geht es zurück zum Menü). Sie ist aufgebaut wie der Browser in FL Studio:
  Ordner klappen auf, Ordner stehen oben, alles ist alphabetisch sortiert („Kick 2“ vor „Kick 10“). Mit
  „+ Ordner“ fügst du eigene Ordner aus Finder bzw. Explorer hinzu. Ein Klick auf einen Sound spielt ihn ab,
  ein Doppelklick legt ihn auf die Sample-Ebene, und du kannst ihn auf eine Ebene oder nach FL ziehen. Presets
  lädst du mit Doppelklick. Ein Rechtsklick bietet alle Aktionen: Favorit, Duplizieren, Umbenennen,
  Kategorie, Export, Löschen, Importieren und „Im Finder/Explorer zeigen“. Die Suche durchsucht auch deine
  eigenen Ordner.
- **Pitch-Regler auf den Ebenen-Karten wirkt jetzt:** Spielt eine Ebene ein Sample, regelt er die Tonhöhe
  des Samples in Halbtönen. Vorher stellte er den Synth ein, der dann gar nicht zu hören war.
- **„Länge“ kürzt jetzt:** Bei Samples schneidet der Regler nach der eingestellten Zeit ab, mit kurzem
  Ausblenden und ohne die Tonhöhe zu ändern. Ganz rechts steht „Voll“. Das Strecken bleibt im
  Sample-Bereich erhalten.
- **Neu: Fade-out wie in FL.** Oben rechts in der Wellenform jeder Ebene sitzt ein Dreieck. Ziehst du es
  nach links, wird das Ende ausgeblendet, die Kurve ist zu sehen. Ein Doppelklick schaltet den Fade aus. Das
  geht für Samples und für Synth-Ebenen und wird im Preset gespeichert. Der Griff zum Rausziehen als WAV sitzt
  jetzt unten rechts.
- **Fenster-Anhänger hängt jetzt oben im Programm** (links oder rechts) und schwingt dort mit, wenn du das
  Fenster bewegst. Klicks gehen weiter durch ihn hindurch.
- **Passt sich jedem Bildschirm an:** Das Fenster bleibt immer ganz auf dem Bildschirm, auf dem es gerade ist,
  z. B. auf einem kleinen Laptop, nach dem Wechsel auf einen anderen Monitor oder einer geänderten Auflösung.
  Die Oberfläche skaliert mit. Auch auf sehr kleinen Bildschirmen lässt sich das Fenster passend verkleinern.

## 2.0.61 – Fenster-Anhänger

- **Neu: Fenster-Anhänger.** Ein Cartoon-Doublecup mit lila Füllung hängt an einer Kugelkette unten am
  Programmfenster. Wird das Fenster verschoben, schwingt er physikalisch nach und kommt in ein paar Sekunden
  zur Ruhe. Einstellbar unter Übersicht → Allgemein → „Fenster-Anhänger“: Rechts (Standard), Links oder Aus.
  Klicks gehen durch ihn hindurch, im Vollbild, minimiert und während FL läuft ist er ausgeblendet.

## 2.0.60 – Release-Prüfung: Stabilität, nanoKONTROL2, Windows/macOS, englische Oberfläche

- **Kein Absturz beim Schließen:** Der lokale Server (liefert Videos für Startbildschirm und Overlay) wartet
  beim Beenden jetzt auf laufende Anfragen. Vorher konnte ein Video-Thread noch arbeiten, während das
  Programm schon abgebaut wurde.
- **nanoKONTROL2 reagiert direkter:** Fader und Drehregler gehen sofort an FL, ohne vorher auf die
  LED-Berechnung zu warten (bisher bis zu 20 ms pro Nachricht bei schnellen Fader-Fahrten). Die LEDs
  aktualisieren sich weiter laufend, Tasten bekommen ihr Licht wie bisher sofort. Das Skript wird beim
  nächsten Start des Tools automatisch erneuert. Ein neuer Test stellt sicher, dass die CC-Belegung von
  Tool und FL-Skript identisch ist und keine Nummer doppelt vorkommt. Die bestehende Belegung bleibt
  unverändert.
- **Englische Oberfläche vervollständigt:** Über 500 Texte waren im englischen Modus noch deutsch
  (nanoKONTROL2, FL-Design, KORG Custom Lab, Supporter). Der deutsche Modus bleibt unverändert.
- **Kick Builder:**
  - Master-Pitch zeigt beim Öffnen gleich „PITCH 0 ct“ statt nur „0“.
  - „Kick“ ist oben beim Öffnen als aktiv markiert.
  - Der Auto-Zoom-Knopf rutscht in schmalen Fenstern nicht mehr aus dem Bild.
  - Der LFO-Hinweis steht auf dunklem Grund und ist über der Wellenform lesbar.
- **Release-Sicherheit:** Jedes Release wird vor der Veröffentlichung auf echten Rechnern geprüft:
  - Windows: installieren wie ein Nutzer, starten, alle Seiten zeichnen, deinstallieren.
  - macOS: aus der DMG installieren, Universal-App und Signatur prüfen, starten, alle Seiten zeichnen.
  - Dazu laufen die Kick-Builder-Tests (Oberfläche und Engine) mit.
  Schlägt etwas fehl, wird nichts veröffentlicht.

## 2.0.59 – Kick Builder: Mixer je Ebene, LFO mit Raster, Master-Pitch, Samples auf Ebenen
- **Kick Builder:** Beim Öffnen verschwindet die linke Leiste des FL Tools, das Fenster bleibt dabei so groß wie es ist
  (kein Vollbild mehr). Links bleibt eine schmale Leiste mit Menü-Knopf, damit kommt das Hauptmenü zurück.
- **Genre-Spalte entfernt:** Zufall, Chaos, Init und ESX-1 Modus sitzen jetzt oben in der Werkzeugleiste, die Wellenform
  bekommt die ganze Breite. „Zufall“ würfelt quer durch alle Hardtekk-Stile.
- **Bibliothek:** Die Knöpfe bei den Samples haben immer volle Höhe (vorher wurde „Ganze Kategorie speichern“ bei kleinen
  Fenstern zusammengequetscht); „Speichern“ liegt nicht mehr über der Überschrift.
- **Mixer (vorher „FX-Kette“):** Oben eine Kanal-Auswahl: Master (wie bisher, ganze Kick) oder eine einzelne Ebene.
  Jede Ebene hat ihre eigene Effektkette mit An/Aus. Sie wirkt auf das Signal dieser Ebene und wird in die Summe
  eingerechnet, vor Master-Kette und LFO. Gespeichert wird sie im Preset, außerdem gilt sie für Rückgängig, Export und
  Ziehen nach FL. Stumme Ebenen (oder Ebenen, wenn eine andere solo ist) bleiben draußen.
- **Ebenen-Karten:** Der Knopf „Zufall“ heißt jetzt **„Effekte“** und öffnet den Mixer auf dieser Ebene (nochmal klicken
  = zurück zum Master). „Effekte ●“ zeigt, dass die Ebene Effekte hat.
- **Samples auf Ebenen:** Samples aus der Bibliothek (oder WAV-Dateien) lassen sich auf Punch, Bassline, Sub, Click, Tail
  und Sample ziehen. Die Ebene spielt dann das Sample statt des Synths und zeigt den Namen; „×“ entfernt es wieder.
  Ebenen-Samples werden im Preset mitgespeichert. Aus dem Fenster heraus (z. B. nach FL) wird weiter eine WAV-Datei
  gezogen. Body hat keinen Sample-Platz.
- **LFO (vorher „Summe“):** Eigene Punkte überall setzen (Alt-/Cmd-Klick), Rechtsklick-Menü mit „Punkt hier“,
  „Punkte verteilen (4/8/16/32)“, „Punkt löschen“ und „LFO zurücksetzen“. Neu ist ein **Einrast-Raster** für LFO-Punkte
  und Pitch-Griffe. Die Zeit lässt sich in 1/8…1/128 nach BPM oder 1/5/10 ms einstellen, die Höhe in 5/10/25 % bzw.
  1/2/6 Halbtönen; Shift beim Ziehen = frei. Dazu kommt **Auto-Zoom** auf die tatsächlich hörbare Kick-Länge; er folgt
  jeder Änderung.
- **Master-Pitch statt Key:** Regler oben in der Leiste, ±1000 Cent. Er stimmt alle tonalen Ebenen und Samples, Click
  und Noise bleiben. Wird im Preset gespeichert.
- **Gain-Regler** unter dem OUT-Meter (Ausgangspegel).
- **Versatz nur positiv:** Keine negativen Werte mehr (vorher bis −100 ms). Alte Presets mit negativem Versatz werden beim
  Laden gemeinsam verschoben und klingen gleich.
- **Leertaste spielt standardmäßig im Loop.**
- **BPM nur ganzzahlig** (keine 0,5-Schritte mehr).
- Knopf „Form zurücksetzen“ entfernt (Zurücksetzen jetzt über Rechtsklick im LFO).
- Discord-Einladung aktualisiert (alte Links waren ungültig).

## 2.0.58 – Kick Builder: FX rechts, Module als Fenster, Bibliothek mit Samples
- **Kick Builder im Vollbild:** Ein Klick auf „Kick Builder“ schaltet auf Vollbild und blendet die linke Leiste aus.
  Links bleibt eine schmale Leiste mit Menü-Knopf – damit kommt das Hauptmenü zurück.
- **FX-Kette rechts neben OUT:** oben die Auswahl der Ketten-Presets (Werk + eigene, „Kette speichern …“, „Kette leeren“),
  darunter die Kette. Ein Klick auf ein Modul öffnet es als verschiebbares Fenster über dem Kick Builder; schließen über
  das X oben rechts oder einen zweiten Klick auf das Modul, ein anderes Modul ersetzt das offene. Punkt rechts = Modul an/aus.
- **ESX-1 Kick Builder:** dieselbe FX-Leiste mit eigener, unabhängiger Kette. Anhören, Export und „Nach FL ziehen“ laufen
  durch diese Kette; „In KICK PRO übernehmen“ gibt die ESX-Kick trocken weiter (dort gilt die Kette der Kick-Seite).
- **Speichern mit FX-Kette:** Kick-Presets merken sich die Kette samt Namen; nach dem Öffnen zeigt die FX-Leiste sie an.
  Neu auf der ESX-1-Seite: „Speichern“ und „Laden“ – Kick und Kette zusammen.
- **Bibliothek = Presets + Samples:** links zwei Bereiche – KICK-PRESETS (Alle, Favoriten, Eigene, Genres) und SAMPLES
  (Kicks, Snares, Hihats, Claps, Hits, Bässe, Basslines). Oben hat die Bibliothek eine eigene Blase neben „Kick | ESX-1“.
- Reiter „FX“, „Sounds“ und „Pitch“ entfallen oben (FX ist rechts, Sounds in der Bibliothek; Pitch-Kurven in Presets wirken weiter).

## 2.0.57 – ESX-1: eigene Zeichen statt KORG und Animationen
- **Oben statt „KORG“:** vier eigene Zeichen (je 5 × 8 Punkte) – als Vorlage (BWK + Totenkopf, Tekk-Symbole, 666 + Blitz,
  Pixel-Monster, Equalizer), als eigener Text mit bis zu 4 Zeichen (auch ! ? # & + * < > @ $ %) oder selbst gezeichnet:
  einfach im nachgebauten Display auf die Punkte klicken.
- **Unten statt Lauftext:** Animationen, die alle 0,3 s weiterspringen – Pixel-Monster läuft, Equalizer, Rakete, Herzschlag.
- Funktioniert für ESX-1 (SmartMedia, 1.02) und ESX-1 SD (01.03.01). Geändert werden nur die vier Zeichen und die Bilder
  der unteren Zeile, die Prüfsumme wird wie vom Gerät verlangt gesetzt und vor dem Speichern gegengeprüft.

## 2.0.56 – Boot-Name für alle KORG-Geräte, die es zulassen
- **electribe und electribe sampler:** eigenes Startbild statt „electribe – MUSIC PRODUCTION STATION“ – dein Name groß,
  optional eine kleine Zeile darunter, oder ein eigenes Bild (128 × 64, schwarz/weiß). Mit nachgebautem Display, das
  wie beim Einschalten aufleuchtet. Das Lab legt die SYSTEM.VSB gleich im richtigen Ordner auf die Karte
  (KORG/electribe…/System). Grundlage: offizielle KORG-Firmware 2.02, nur das Startbild wird geändert.
- **ESX-1 SD:** Boot-Name jetzt auch für die SD-Version (Datei ESX0103N.BSS, Ablauf aus der Community, klar gekennzeichnet).
- **Update-Anleitungen:** Die Tastenschritte für ESX-1 (SmartMedia), electribe und electribe sampler stehen jetzt direkt
  im Lab – übernommen aus den offiziellen KORG-Anleitungen.
- EMX-1: KORG hat für sie nie eine Update-Datei veröffentlicht – hier gibt es deshalb (noch) keinen Boot-Namen.

## 2.0.55 – Vollbild, größere Abzeichen, eigener Boot-Name für die ESX-1
- **Passt sich jedem Bildschirm an:** Das FL Tool öffnet sich passend zur Bildschirmgröße, und die ganze Oberfläche wächst
  beim Vergrößern des Fensters gleichmäßig mit – auf großen Bildschirmen ist alles größer statt winzig.
- **Vollbild:** neuer Knopf unten in der Seitenleiste, dazu F11 (Mac auch Ctrl+Cmd+F) und der grüne Knopf am Mac.
- **BETA, PAID und PRO** sind wieder größer und gut lesbar.
- **KORG Custom Lab → Boot-Name (ESX-1, SmartMedia):** Statt „ELECTRIBE SX“ läuft beim Einschalten dein eigener Name
  durchs Display (bis 12 Zeichen). Das Lab nimmt die KORG-Firmware 1.02 (ZIP oder ESX0102N.BSS), ändert nur diesen Text,
  setzt die Prüfsumme wie vom Gerät verlangt, prüft das Ergebnis gegen und legt alle drei Update-Dateien in einen Ordner
  oder direkt auf die Karte. Mit Vorschau und Anleitung nach der offiziellen KORG-Update-Anleitung.
  Auf einer echten ESX-1 noch nicht ausprobiert. Andere Geräte folgen, sobald ihr Aufbau geprüft ist.

## 2.0.54 – Flacher Look ohne graue Flächen
- **Alles verschmilzt mit dem Schwarz:** keine grauen Kästen mehr hinter den Einstellungen, nur feine Trennlinien.
- **Seitenleiste ohne Balken:** der gewählte Punkt ist weiß und fett mit kleiner pinker Markierung links, die anderen gedimmt.
- **Knöpfe und Auswahlfelder** ohne graue Fläche, nur mit feinem Rand; Hauptknöpfe (z. B. „FL Studio starten“) bleiben pink.
- **Reiter** ohne graue Leiste – unter dem gewählten Reiter eine feine pinke Linie (z. B. im KORG Custom Lab, nanoKONTROL2).
- Theme-Galerie, Holo-Farben, Listen, Menüs und Fenster ebenfalls flach auf Schwarz.
- **Updates:** Sätze mit „GitHub“ entfernt – unter „Nach Updates suchen“ steht nichts mehr, die Fehlermeldung heißt jetzt
  „Der Update-Server ist gerade nicht erreichbar“.

## 2.0.53 – Supporter-Liste, pures Schwarz, weiße Abzeichen
- **Supporter-Liste** unter Updates → Supporter → „Anzeigen“: die Discord-Namen aller, die den Kick Builder gekauft haben
  und genannt werden möchten, als Kapseln; wer anonym bleiben will, zählt als „+ N weitere Supporter“. Die Liste kommt live
  vom Server – neue Käufer erscheinen sofort nach dem Eintragen, das offene Fenster lädt jede Minute neu.
- **Freiwillig eintragen:** Nach dem Freischalten fragt das FL Tool einmal, ob du mit deinem Discord-Namen in die Liste
  möchtest. Später unter Kick Builder → Konto → Supporter-Liste: eintragen, Namen ändern oder austragen.
  Notizen aus dem Lizenz-Dashboard werden nie veröffentlicht; im Dashboard lassen sich unpassende Namen ausblenden.
- **Hintergrund pures Schwarz** (wie „True Black“ bei Apple), Gruppen in dunklem Grau darauf, Seitenleiste fast schwarz mit
  feiner Trennlinie.
- **BETA/PAID-Abzeichen jetzt weiß** wie bei Apple und noch etwas kleiner; BETA leuchtet weiter sanft auf und ab.
- **Seitenleiste:** Der gewählte Menüpunkt ist jetzt ein durchsichtiger Glas-Balken statt vollem Pink – einheitlich und moderner.
- Server: neue Tabelle `supporters` und Endpunkte (`/api/supporters`, `/api/account/supporter`, Admin-Ausblenden) mit Tests.

## 2.0.52 – BETA- und PAID-Abzeichen im KICK-PRO-Stil
- Seitenleiste: „KORG Custom Lab“ trägt jetzt eine kleine runde **BETA**-Kapsel im Stil des KICK-PRO-Logos (Verlauf
  Lila → Weiß, extra fette Schrift), unten an der Schriftlinie direkt hinter dem Namen – wie die alten iPhone-Abzeichen.
  Sie leuchtet sanft auf und ab.
- „Kick Builder“: die **PAID**-Kapsel im selben Stil, klein direkt hinter dem Namen statt als breite Pille am Rand. Nach dem
  Freischalten verschwindet sie wie bisher.

## 2.0.51 – Großer Fehler-Check vor Weihnachten
Das ganze Tool wurde geprüft: strenger Compiler-Check, Speicherfehler-Prüfung (AddressSanitizer/UBSan) über alle Tests,
KICK-PRO-Klangengine (2.319 Prüfungen) mit Speicherprüfung, alle Seiten als Bild kontrolliert, FL-Skript geprüft.
Gefunden und behoben:
- Falsche Sonderzeichen: „Exportieren …“ (Holo-Farben), „Exportiere …“ und „Abgebrochen –“ (KICK PRO Export Center) und eine
  Fehlermeldung beim Firmware-Download zeigten Zeichensalat statt „…“, „–“ bzw. „ö“.
- KORG Custom Lab: eigene Gerätefotos werden nicht mehr bei jedem Klick neu von der Platte geladen (große Fotos machten die Seite
  träge); Vorschaubilder der Geräteleiste werden einmal berechnet; dasselbe Foto erneut zu wählen löscht es nicht mehr.
- Interner Web-Server (für animierte Hintergründe) gibt seinen Netzwerk-Anschluss beim Beenden sauber frei.
- NanoKonfig (FL-Skript): Regler-Funktion „Kanal-Lautstärke/Panorama“ ignoriert ungültige Kanalnummern statt einen Fehler zu
  versuchen; Werte werden sicher auf 0–100 % begrenzt. Das Skript wird beim nächsten Start automatisch erneuert.
- Neuer Prüfmodus für die automatische Kontrolle aller Seiten (`--audit-shots <ordner>`).
- Keine Speicherfehler im eigenen Code gefunden (die einzigen Meldungen kamen aus dem JPEG-Leser von JUCE und sind harmlos).

## 2.0.50 – KORG Custom Lab neu: echte Geräte, einfach wie bei Apple
- **Echte Fotos statt Schema-Zeichnungen:** ESX-1, EMX-1, electribe und electribe sampler als richtige Fotos (frei lizenziert
  von Wikimedia Commons, Urheber werden im Tool und in THIRD_PARTY_NOTICES.md genannt). Die SD-Versionen zeigen das Foto der
  SmartMedia-Version (außen gleich) – das steht direkt unter dem Foto. Für den electribe sampler gibt es kein freies Foto: Er zeigt
  das electribe-Foto (gleiches Gehäuse) in Schwarz nachgefärbt, auch das steht dabei.
- **Eigenes Foto:** Mit „Eigenes Foto …“ kannst du ein Bild von deinem eigenen Gerät einsetzen; „Original-Foto“ stellt es zurück.
- **Neuer, einfacher Aufbau:** oben alle Geräte als Fotoleiste zum Anklicken, darunter das große Foto, „Das kannst du hier machen“
  und nur die Reiter, die bei diesem Gerät wirklich funktionieren: Firmware laden, Update-Anleitung, Sichern, Datei prüfen, Hilfe.
  - ESX-1, electribe, electribe sampler: alles.
  - ESX-1 SD, EMX-1, EMX-1 SD: Sichern und Hilfe (für sie gibt es bei KORG keine Firmware zum Laden).
- **Entfernt, weil es auf keinem Gerät funktioniert:** Look, Pixel-Studio und Patches (waren nur Vorschauen – auf keine Electribe
  übertragbar), Projekte, Status-Plaketten, „Erweiterte Infos“ und alles Unbelegte.
- Firmware laden: ein Knopf „Laden“, danach steht gleich da, ob die Datei geprüft ist und zu deinem Gerät passt.
- Datei prüfen erklärt das Ergebnis in einem Satz (z. B. „Offizielle KORG-Firmware 1.02 für ESX-1“) und warnt, wenn die Datei zu
  einem anderen Gerät gehört. Prüfsumme, Hex-Ansicht und Vergleich gibt es weiter unter „Technische Details zeigen“.
- Update-Anleitung mit Abhaken (wird gespeichert), Sichern mit einem Knopf „Karte sichern …“.

## 2.0.49 – KICK PRO: Export Center, Reality Check, A/B, Variationen, größere Bibliothek
- **Export Center** (Knopf „Export“ oben in KICK PRO): zwei Modi – *Finished* (mit FX-Kette, normalisiert, Limiter) und
  *ESX Ready* (trocken, −3 dB Platz für ESX-Effekte/Röhre, 44,1 kHz / 16 Bit / Mono + smpl-Chunk). Format, Rate, Mono,
  Normalisieren, Ebenen, Umfang (aktuelle Kick, Variationen oder eine ganze Bibliotheks-Kategorie), Zielordner, Fortschritt,
  Abbrechen. Jede geschriebene Datei wird danach wieder eingelesen und geprüft; das Ergebnis steht im Protokoll.
- **Reality Check:** misst Länge, Ausklang, Spitze, True Peak (4× überabgetastet), Lautheit (LUFS), RMS, Crest-Faktor,
  Gleichanteil, Grundton, Energie Sub/Mitten/Höhen und Stereo-Korrelation. Zeigt ehrlich: „Gültige WAV“ und „ESX-Format“ werden
  geprüft – „Auf ESX-Hardware getestet: nein“, das kann nur dein Gerät zeigen.
- **A/B-Vergleich lautstärke-angeglichen:** A merken, weiter schrauben, A und B im gleichen Pegel hören (die lautere Seite wird
  abgesenkt), A übernehmen (rückgängig machbar).
- **Variationen:** 5, 10 oder 20 Varianten der aktuellen Kick, Stärke leicht/mittel/stark, mit Seed (gleicher Seed = gleiche
  Variationen), anhören, übernehmen, alle exportieren.
- **Bibliothek:** Suche (Name oder Kategorie), Duplizieren (auch Werks-Presets), Umbenennen, Kategorie setzen, Import mit Prüfung
  (kaputte Dateien werden abgelehnt, fehlende Samples gemeldet), Export. Fehlt beim Laden ein Sample, steht das in der Statuszeile.
- **18 neue Werks-Presets** – jetzt mindestens zwei in jeder Kategorie: Dirty ESX, Hardtekk Punch, Industrial, Sub Heavy,
  Extreme Distortion, Short Kicks, Long Tail, Rave, Oldschool, Hybrid Kicks, Experimental.
- Test für den KORG-Direkt-Download auf dem CI wartet länger und meldet den Grund, falls er scheitert.

## 2.0.48 – KORG CUSTOM LAB: Firmware direkt im Tool laden
- **DIREKT HERUNTERLADEN** im Firmware-Reiter: lädt die Firmware von der offiziellen KORG-Adresse (aus den KORG-Download-Seiten
  übernommen) ins Tool – mit Fortschrittsbalken, Abbrechen, Weiterleitungen, Prüfung (ZIP? Größe wie bei KORG angegeben?
  vollständig?) und klaren Fehlermeldungen. Danach liegt die Datei automatisch im Firmware-Archiv (SHA-256, schreibgeschützt),
  wird sofort analysiert und bleibt nach einem Neustart da. Vorher wird die KORG-Lizenzvereinbarung angezeigt und bestätigt.
  Verfügbar für ESX-1 (1.02, 1.01), electribe (2.02, 1.19, 1.18, 1.17) und electribe sampler (2.02, 1.16, 1.15, 1.14).
- **Datei im Tool ansehen:** Inhalt des ZIP-Archivs, Textdateien lesbar, sonst Hex-Ansicht; „Arbeitskopie öffnen“ entpackt nur den
  gewählten Eintrag (z. B. die PDF-Anleitung) – das Original bleibt unverändert.
- **IM PROJEKT SPEICHERN:** das Projekt merkt sich Version und Prüfsumme (Verweis aufs Archiv, keine doppelte Kopie).
- **Nur, was es wirklich gibt:** Jedes Gerät hat eine Funktionsliste (VERIFIED_AND_TESTED, VERIFIED_FORMAT_ONLY, EXPERIMENTAL,
  UNKNOWN, UNSUPPORTED). Die Oberfläche baut sich daraus auf: ohne belegten Ablauf kein Installations-Reiter (ESX-1SD, EMX-1,
  EMX-1SD), kein Download-Knopf, wo KORG keinen anbietet. Unbelegtes, Experimentelles und Nicht-Unterstütztes erscheint nur unter
  „Erweiterte Infos“ (Reiter Gerät). Übersicht zeigt „Funktionen für dieses Gerät“.
- Der Grafik-Editor heißt jetzt „Grafik-Editor (Vorschau & Export)“ – es wird kein installierbarer Startbildschirm vorgetäuscht.
- Getestet (automatisch, gegen einen lokalen Test-Server): Download, Weiterleitung, erneuter Download ohne Doppelung, HTTP 404,
  Webseite statt ZIP, abgebrochene Verbindung, falsche Größe, keine Verbindung, ZIP-Ansicht, Arbeitskopie, Original unverändert,
  Projekt-Verweis, Neustart. **Nicht getestet:** der Download direkt von den KORG-Servern – die Testumgebung hat keinen Zugang
  dorthin. Bitte einmal im Tool ausprobieren.

## 2.0.47 – Nano Control Center: Audio-reaktiv + MIDI-Manager
- **Audio-reaktiv** (neuer Reiter „Audio“, Lauflicht „Audio-reaktiv“): Kick Flash, Bass Pulse, Drop Mode, Rave Strobe,
  Full Spectrum, Beat Sync; Empfindlichkeit einstellbar.
  - In FL liest das Skript den Pegel direkt aus dem Mixer (Master oder Insert; Spektrum = Inserts 1–8) – ohne Zusatz-Software.
  - Ohne FL: beliebiger Audio-Eingang des Rechners mit Pegelanzeige und 8 Frequenzbändern (FFT). Für Systemton BlackHole (Mac)
    oder Stereomix / VB-Cable (Windows) als Eingang wählen. Der Mac fragt einmal nach der Mikrofon-Erlaubnis.
  - Tool und Skript rechnen exakt gleich (Referenzdatei mit 18 Fällen × 900 Schritten, in C++ und Python geprüft).
- **MIDI-Manager** (neuer Reiter „MIDI“):
  - 6 Profile: Hardtekk Mixer, Kick Design, Bass Control, FX Control, Mastering, Live Performance (Licht bleibt unverändert).
  - Fader und Drehregler neu: Mixer-Lautstärke/-Panorama (Insert oder Master) und Kanal-Lautstärke/-Panorama direkt aus dem
    Skript – oder wie bisher „Link to controller“.
  - MIDI Learn: Regler an der nano bewegen wählt ihn aus. MIDI-Monitor zeigt jede Nachricht mit Namen (z. B. „Fader 3“).
  - Diagnose: Gerät angeschlossen, Skript installiert/aktuell, Konfiguration geschrieben, FL läuft, aktives Profil.
- Nicht enthalten: direkte Systemton-Aufnahme per ScreenCaptureKit (Mac) bzw. WASAPI-Loopback (Windows) – dafür den
  Umweg über BlackHole / Stereomix nutzen.
- Getestet (automatisch): Referenz-Gleichheit Tool/Skript, FFT-Bänder, Fader-Funktionen im Skript, Profile, Lernen,
  Monitor, Seiten. Nicht mit echter nano und FL getestet.

## 2.0.46 – KORG CUSTOM LAB: Look, Pixel-Studio, Patches (Stufe 3 + 4)
- **Look (Visual Customizer):** eigene schematische Vorschau je Modell (ESX-1/EMX-1 mit SmartMedia, SD-Varianten mit SD-Schacht,
  electribe/electribe sampler mit Touchpad und 2×8 Pads). Klick auf Gehäuse, Bedienfeld, Display, LEDs, Regler oder Beschriftung
  ändert die Farbe; eigene Beschriftung; Vorher/Nachher; Original wiederherstellen; Vorschau als PNG. Das Display zeigt dein Pixel-Design.
- **Theme-Manager:** 6 Beispiele (Classic Electribe, Cyber Blue, Dark Red, Vintage Green, Purple Night, Industrial Black) plus eigene –
  anlegen, duplizieren, umbenennen, löschen, importieren, exportieren (.kltheme).
- **Pixel-Studio (Startbildschirm, Grafik-Editor, Animation):** Stift, Radierer, Füllen, Linie, Rechteck, Fläche, Text;
  Paletten (Mono, Rot-LED, Blau-LCD, Graustufen, OstlerTekker 8, 16 Farben) mit eigenen Farben; Rückgängig/Wiederholen;
  Bild-Import (PNG/BMP/JPEG, GIF nur erstes Bild) mit Einpassen/Füllen/Strecken und Dithering; PNG-Folge als Animation;
  Bilder hinzufügen/duplizieren/löschen/verschieben, Dauer je Bild, Schleife, Zwiebelhaut, Abspielen (auch im Look-Display);
  Export als PNG je Bild, Sprite-Sheet, .kldesign und LIESMICH. Alles wird automatisch im Projekt gespeichert.
- **Patch-Manager (nur visuell):** Look + Design als .klpatch mit SHA-256, Ziel-Gerät, Beschreibung, Autor, Kompatibilität,
  Verifizierung, Umkehrbarkeit; laden, prüfen, exportieren, importieren (veränderte Patches werden erkannt), löschen.
- Ehrlich gekennzeichnet: Für keine Electribe ist ein Grafikformat der Firmware belegt. Alles ist Vorschau/Export – kein Geräte-Export.
- Getestet (automatisch): Werkzeuge, Animation/Zeitachse, Speichern/Laden, Rückgängig, Paletten, Bild-Import mit Dithering,
  Export, Themes, Patches inkl. Manipulation, Seite inkl. Autosave nach Neustart. Nicht auf echter Hardware.

## 2.0.45 – KORG CUSTOM LAB (Stufe 1, 2, 5, 6)
Neuer Bereich in der Seitenleiste unter „Über FL“. Unabhängiges Tool, kein KORG-Produkt.
- **Sechs getrennte Geräteprofile** (eigene JSON-Datei je Gerät): ESX-1, ESX-1SD, EMX-1, EMX-1SD, electribe (E2),
  electribe sampler (ES2). Jede Angabe hat Status (offiziell / Community / experimentell / unbekannt) und Quelle.
- **Firmware-Zentrum:** nur belegte Versionen von korg.com – ESX-1 1.02 und 1.01, electribe 2.02/1.19/1.18/1.17,
  electribe sampler 2.02/1.16/1.15/1.14, mit Dateiname, Größe und Update-Reihenfolge. Für ESX-1SD, EMX-1 und EMX-1SD
  wurde kein offizieller Updater gefunden – dort steht „unbekannt“, nichts erfunden. KORG hat keine Prüfsummen veröffentlicht.
  Lokales Archiv: eigene Dateien importieren (SHA-256, schreibgeschützt, nie überschrieben, Prüfung, Metadaten-Export).
  Es werden keine KORG-Dateien mitgeliefert.
- **Analyse:** Dateiart, SHA-256, Entropie, ZIP-Inhalt (ohne Entpacken, warnt bei unsicheren Pfaden), Textstellen,
  Hex-Ansicht, Dateivergleich mit Abweichungs-Karte, Bericht speichern. Warnt, wenn eine Datei zu einem anderen Gerät gehört.
- **Installations-Assistent** je Gerät mit Checkliste im Projekt. Vorbereitung ist gesperrt, wenn kein offizieller Ablauf
  belegt ist. Das Lab startet nie selbst ein Update und kopiert nichts auf Karten.
- **Sicherung & Recovery:** Karten-Ordner als ZIP mit SHA-256-Liste sichern und prüfen; Recovery Center trennt
  Nutzerdaten / Projektdaten / Firmware / Gerät startet nicht.
- **Dokumentation** (durchsuchbar, offline), **Projekte** (anlegen, öffnen, duplizieren, umbenennen, löschen,
  Export/Import als .korglab mit Schutz vor Path Traversal, automatisches Speichern), Warnhinweis vor riskanten Schritten, Protokoll.
- Noch nicht enthalten: Visual Customizer, Startbildschirm-Designer, Animation Studio, Grafik-Editor, Theme- und Patch-Manager.
- Getestet (automatisch, 17 Prüfungen): Profile/Quellen, Datenbank, Import/Archiv, Erkennung, Vergleich, Projekte inkl.
  bösartigem Archiv, Sicherung mit Prüfsummen, Seite mit allen Reitern. Nicht mit echten KORG-Dateien oder Geräten getestet.

## 2.0.44 – ESX-1 Kick Builder: Frequenzen in Hz
- **PITCH zeigt den Ton in Hz** (z. B. „+5 · 70,1 Hz“). Doppelklick auf die Zahl und eine Frequenz eintippen
  („55“, „55 Hz“) – der Builder stellt den nächsten ESX-Schritt ein. „+5“ / „-12“ setzt weiter den ESX-Wert direkt.
- Dafür wird der **Grundton jedes Samples gemessen** (im Ausklang, nach dem Pitch-Fall) – für Werks-Kicks, eigene
  .ESX-/WAV-Samples und die übernommene KICK-PRO-Kick. Hat ein Sample keinen klaren Ton (Clap, Hihat, Rauschen),
  zeigt PITCH nur den ESX-Wert.
- **CUTOFF in Hz/kHz** (z. B. „89 · 2,53 kHz“), eintippbar wie „800 Hz“ oder „2,5 kHz“.
- **Startton des Pitch-Falls:** Bei Modulation EG → Pitch zeigt DEPTH die Startfrequenz („+48 · Start 202 Hz“),
  ebenfalls eintippbar.
- Unter der Wellenform steht die Frequenz jedes Parts.
- Gespeichert wird weiter der ESX-Wert (PITCH ±63, ein Schritt ≈ 0,38 Halbton, ±2 Oktaven) – so bleibt es zur ESX-1
  passend. Wunschfrequenzen außerhalb des Bereichs werden auf den Rand gesetzt.
- Getestet (automatisch): Messung 50 Hz → 50,0 Hz, 80 Hz mit Rauschen → 80,0 Hz, Rauschen → kein Ton; „55 Hz“ eingetippt
  → angezeigt 55,0 Hz, im gerenderten Part gemessen 56,4 Hz; Cutoff 800 Hz / 2,5 kHz auf ±6 %; Startton 200 Hz.
  Nicht mit der echten ESX-1 verglichen.

## 2.0.43 – KICK PRO: Pitch Designer + Distortion Lab
- **Pitch Designer** (neuer Reiter „Pitch“ oben): Form des Pitch-Falls der Bassline – Klassisch (wie bisher, CURVE-Regler),
  Linear, Exponentiell, Logarithmisch, Fast Drop, Slow Drop und **Eigene Kurve** mit 6 Punkten zum Ziehen
  (Doppelklick = gerade Linie). Ein Punkt in einer anderen Form gezogen übernimmt diese Form als Ausgangspunkt.
- **Pitch-Attack** (Ton steigt erst vom Grundton zum Startton) und **Pitch-Release** (Ton fällt im Ausklang um bis zu 24 Halbtöne).
- Die Grafik rechnet mit **genau derselben Funktion, die gerendert wird**. Auch die violette Pitch-Linie in der
  Wellenform nutzt jetzt diese Funktion (vorher war sie nur angenähert und passte nicht exakt zum Klang).
  Ansicht „Drop“ oder „Ganze Kick“.
- **Distortion Lab** (neues FX-Modul): Das Signal wird verzerrt, danach getrennt – oben dreckig, unten bleibt der
  Sub je nach **Sub-Schutz** sauber (Split 40–600 Hz, Linkwitz-Riley). Zwei Stufen hintereinander mit je 9 Algorithmen:
  Soft Clip, Hard Clip, Röhre, Asymmetrisch, Waveshaper, Foldback, Bitcrush, Sample-Rate-Reduktion, Quantisierung.
  Die klassischen Verzerrer laufen mit 4-fachem Oversampling (Latenz wird ausgeglichen), DC-Sperre, weiche Decke,
  Lautstärke wird energiegleich gehalten. 7 Modul-Presets, Anzeige vorher/nachher an einer Test-Kick.
- Alte Presets klingen unverändert (neue Regler stehen standardmäßig neutral).
- Getestet (automatisch): jede Kurvenform startet/endet richtig und fällt nur; gemessene Tonhöhe der gerenderten Bassline
  passt zur Kurve; Sub 30–70 Hz bleibt bei 100 % Sub-Schutz innerhalb 1,5 dB; alle 90 Stufen-Kombinationen ohne NaN
  und unter der Decke. Nicht auf echter Hardware/in FL Studio angehört.

## 2.0.42 – Nano Control Center (Teil 2: LED-Sequencer)
- **Neuer Reiter „Sequencer“:** 16 Schritte × 30 LEDs als Raster – klicken oder ziehen zum Malen (auch schnelles Ziehen
  ohne Lücken), mehrere LEDs pro Schritt. Auf eine Schrittnummer tippen zeigt den Schritt oben am Gerät; dort LEDs
  antippen schaltet sie im gewählten Schritt.
- **Wiedergabe im Tool:** Start, Pause, Stop mit eigenem Tempo (40–300 BPM). Ohne Gerät läuft er als Simulation
  in der Gerätegrafik, mit „Live auf der nano zeigen“ zusätzlich auf der echten nano.
- **Schrittlänge** 1/32 bis 1 Takt, **Länge** 1–16 Schritte, **Schleife** an/aus (aus: läuft einmal durch und hält an).
- **Werkzeuge:** Leeren, nach links/rechts schieben, Zufall.
- **In FL:** als Lauflicht „Sequencer“ bei Stop und/oder beim Spielen. Beim Spielen läuft er an der echten Song-Position –
  taktgenau, auch bei Patterns über mehrere Takte. „Auf der nano“ zeigt das Pattern bei laufendem FL 8 Sekunden lang.
- **Pattern-Bibliothek:** Patterns speichern, laden, löschen (Papierkorb), als JSON importieren (geprüft) und exportieren.
  Der Sequencer steckt außerdem automatisch in jedem Preset.
- Tool und FL-Skript rechnen auch hier exakt gleich (automatisch geprüft an 2.560 Referenzpunkten).

## 2.0.41 – Nano Control Center (Teil 1: Lichtstudio + Presets)
- **Nano Control Center:** Die nanoKONTROL2-Seite hat jetzt Reiter: *Übersicht · Tasten · Lichtshow · Lichtstudio · Presets*.
  Alle bisherigen Einstellungen sind unverändert unter „Tasten“ und „Lichtshow“.
- **Übersicht:** Skript-Status mit Installieren/Aktualisieren, aktives Lauflicht, Lichtstudio und Preset auf einen Blick.
- **Lichtstudio:** eigene Lichteffekte aus den 30 echten LEDs – Lauflicht, rückwärts, Zufallsblitze, alle blinken, im Wechsel,
  Schlange, Herzschlag, Stroboskop, Welle und eigenes Muster (bis 64 Bilder, Bild für Bild auf die LEDs tippen).
  Tempo im Takt von FL (1/32 bis 1 Takt), Richtung (links/rechts/hin und her/von der Mitte), LEDs einzeln oder als Gruppe
  (S-, M-, R-Reihe, Transport, alle, keine + bis zu 8 eigene Gruppen). Läuft bei Stop und/oder beim Spielen anstelle des Lauflichts,
  „Auf der nano“ zeigt den Effekt bei laufendem FL 8 Sekunden lang. Tool-Vorschau und FL-Skript rechnen exakt gleich
  (automatisch geprüft an 15.360 Referenzpunkten).
- **Presets:** komplette nano-Einstellung speichern, laden, überschreiben, umbenennen, duplizieren, löschen (Papierkorb),
  als JSON exportieren und importieren. Importe werden geprüft (Format, Version, jeder Wert); ungültige werden abgelehnt.
  Speicherort: Windows %APPDATA%, macOS Application Support.
- Fix: Klick auf TRACK/MARKER/SET in der Gerätegrafik las über das Ende einer Liste hinaus.

## 2.0.40 – KICK PRO aufgeräumt im Apple-Stil
- **Neues Logo:** „Kick“ mit hochgestelltem PRO-Abzeichen im Stil von ULTRA IPTV (Akzentfarbe → Weiß, dunkle, extra fette Schrift).
- **Feste Kopfzeile** mit Segment-Umschalter *Kick · Bibliothek · Sounds · ESX-1 · FX* statt vieler einzelner Knöpfe;
  Sounds, ESX-1 und FX öffnen sich darunter, die Kopfzeile bleibt stehen.
- Preset-Wahl als eine Kapsel (‹ Name ›), Rückgängig/Wiederholen, Abspielen/Schleife/Stopp und Konto als gezeichnete Symbole.
- Ruhigere Knöpfe: Lila nur noch für die Hauptaktion, eingeschaltete Knöpfe leicht getönt statt vollfarbig.
- ESX-1 Builder: Part 1/2 und Summe/Ebenen als Segmente, „Part an“ und „FX Send“ als echte Schalter, klare Kopfzeile.

## 2.0.39 – ESX-1 Kick Builder: zwei Drum-Parts, Valve Force 1:1, deine ESX-Samples
- **Zwei Drum-Parts** wie auf der ESX-1: Part 1 (Körper) und Part 2 (Attack/Klick), jeder mit eigener Quelle,
  Pitch, EG Time, Start, Level, Amp EG, Reverse, Modulation und Filter, an/aus und **FX Send** (wie auf dem Gerät).
  Effekt und Röhre sitzen am Ausgang. Alle 12 Rezepte sind jetzt Zwei-Part-Kicks.
- **Ebenen-Ansicht** wie im normalen Kick Builder: beide Parts getrennt in eigenen Farben. Eine Ebene waagerecht ziehen
  = verschieben (−20 bis +200 ms), Doppelklick = zurück auf 0. Tasten 1/2 wechseln den Part.
- **Filter BPF+** dazu (LPF/HPF/BPF/BPF+ wie in Korgs MIDI-Implementation).
- **Valve Force 1:1:** dasselbe 12AX7-Schaltungsmodell wie der „ESX-1 Modus“ von KICK PRO (zwei Trioden, niedrige
  Anodenspannung). **Einmessen auf deine eigene ESX:** „Testsignal“ speichern, über AUDIO IN der ESX abspielen,
  Ausgang aufnehmen, „Messung laden“ – das Tool misst Kennlinie und Frequenzgang deiner Röhrenstufe und übernimmt sie.
  Ohne Messung läuft das Schaltungsmodell (Korg hat die genauen Werte nicht veröffentlicht).
- **Deine ESX-Samples:** „ESX-Samples laden …“ liest deine .ESX-Speicherdateien (Save All von der SmartMedia) mit
  Sample-Namen sowie WAV/AIFF oder ganze Ordner. Die Samples bleiben auf deinem Rechner und werden nicht mit dem Tool verteilt.
- Der zuletzt gebaute ESX-Kick bleibt gespeichert.

## 2.0.38 – nanoKONTROL2: jede Taste blinkt wie ihr Sound
- **Verknüpfte Tasten haben Vorrang:** Sobald eine Taste per „Link to controller“ oder eigener Funktion verknüpft ist,
  blinken nur noch verknüpfte Tasten. Die automatische Zuordnung (Spalte 1–8 = Kanal 1–8) greift nur noch, wenn gar
  nichts verknüpft ist – vorher blinkten z. B. Spalte 3 und 4 mit Kanälen, die gar nicht daran hingen.
- **Tasten mit Mixer-Insert verknüpft** (z. B. Mute von Insert 16): blinken jetzt mit dem Ton, der auf dem Insert läuft,
  und zeigen dessen echten Mute-Zustand. Vorher merkte sich das Skript nur „gedrückt“ und leuchtete dann dauerhaft
  bzw. blinkte stur im Viertel-Takt.

## 2.0.37 – KICK PRO: Soundbank + ESX-1 Kick Builder
- **Sounds** (neuer Knopf neben „Bibliothek“): 294 eigene, im Tool erzeugte Sounds – 48 Kicks, 36 Snares, 36 Hihats,
  30 Claps, 36 Hits, 36 cleane Bässe und 72 Basslines (1 Takt bei 150 BPM, Rolling/Galopp/Offbeat in allen 12 Tönen).
  Anklicken = anhören (Pfeiltasten blättern, Leertaste spielt), Doppelklick oder „Als Sample-Ebene“ = in die Kick,
  „Im ESX-1 Builder benutzen“, als WAV speichern, ganze Kategorie speichern oder direkt nach FL ziehen.
  Keine fremden Samples – alles wird synthetisch erzeugt.
- **ESX-1 Kick Builder** (eigener Knopf): Kicks bauen wie auf einem Drum-Part der Korg Electribe ESX-1 –
  PITCH, EG TIME, START POINT, LEVEL, AMP EG (Decay/Gate), REVERSE; MODULATION (Sägezahn, Rechteck, Dreieck,
  Sample & Hold, EG) auf Pitch/Cutoff/Amp/Pan mit SPEED, DEPTH und BPM Sync; FILTER (LPF/HPF/BPF) mit CUTOFF,
  EG INT, RESONANCE; Effekt (Distortion, Decimator, Compressor, Ring Mod, Grain Shifter) und Röhrenstufe.
  12 Hardtekk-Rezepte + Zufall. „In KICK PRO übernehmen“, Export im ESX-Format (44,1 kHz / 16 Bit / Mono) oder nach FL ziehen.
  Wertebereiche wie auf dem Gerät; wie stark ein Wert klingt, ist nachgebaut (Korg hat die Interna nicht veröffentlicht).
- Vorhören läuft als eigene Stimme und ersetzt die aktuelle Kick nicht.

## 2.0.36 – Holographic Liquid Pack + nanoKONTROL2-Licht ohne Flackern
- **Holo Color Pack** (FL-Design): 56 Holographic-Liquid-Farben in 7 Kategorien (Cyan & Türkis, Blau, Violett & Lila,
  Pink & Magenta, Gelb & Gold, Orange & Rot, Schwarz/Weiß/Metallic) mit Name, HEX, RGB und Vorschau.
  Suche (Name oder #HEX), Kategorie-Filter, Favoriten, HEX/RGB kopieren, jede Farbe einer Theme-Stelle zuweisen
  (Akzent, Zweitfarbe, Text, 6 Meter, 6 Waveform-Stufen, 16 Notenfarben, Raster), eigene Kombination bauen und
  als Theme-Farben übernehmen, Export als JSON / HEX-Liste / Text. Favoriten und Kombination bleiben gespeichert.
  FL Studio hat keinen Import für Farbpaletten – die Farben kommen über das Theme (.flstheme) in FL.
- **Holographic Liquid Theme Pack:** 6 neue Themes – Liquid Prism, Holographic Ocean, Liquid Aurora, Oil Slick,
  Prism Chrome, Cyber Iridescent – jeweils mit Akzent-, Meter-, Waveform-, Raster- und **16 Notenfarben**, Effekt und Bootlogo.
- Themes schreiben jetzt auch **Notenfarben** (NoteColor0–15), wie die Themes von Image-Line.
- **Sicherung:** Wird ein Theme mit gleichem Namen überschrieben, landet das alte vorher in `Themes/_Sicherungen`.
  Original-Themes von FL werden nie angefasst.
- **nanoKONTROL2 – Licht beim Start/Schließen ohne Flackern:** Die LEDs kennen nur an/aus, Dimmen war schnelles
  Ein/Aus und flackerte. Jetzt geht jede LED einzeln und ruhig an bzw. aus, nacheinander (von außen zur Mitte,
  Welle von links nach rechts oder zufällig). Auch beim „alten Fernseher“ bleibt der Punkt ruhig stehen.

## 2.0.35 – FL-Hintergrund: Mac zeigt das Bild, Windows die Animation
- Direkt in FL Studio 2026 für Mac geprüft: Themes mit dynamischem/HTML-Hintergrund (`BackMode=2`) zeigen dort nur Grau –
  egal ob HTML-Animation, Video-HTML oder FLs eigene .txt-Hintergründe. Nur Bild-Hintergründe (`BackMode=0`) funktionieren.
- **Mac:** Das Theme trägt jetzt immer das Bild ein (Standbild des Effekts) – sieht sofort richtig aus statt grau.
- **Windows:** animierter HTML-Hintergrund mit vollem Pfad (wie in den Themes von Image-Line).
- Hinweis in FL-Design entsprechend angepasst.

## 2.0.34 – KICK PRO: Ebenen-Fenster frei verschiebbar
- Die kleinen Wellenform-Fenster unten (Punch, Bassline, Body, Sub, Click, Tail, Sample) lassen sich jetzt mit der Maus
  nach links/rechts ziehen – die Ebene wird zeitlich verschoben (0,5-ms-Raster, Shift = fein, Doppelklick = zurück auf 0,
  Rückgängig geht). Oben schaltet die große Wellenform dabei auf „Ebenen“, man sieht die Verschiebung sofort.
- Der Versatz steht im Fenster (z. B. „+20.0 ms“).
- Als WAV rausziehen geht weiter – über den Griff ⠿ oben rechts im Fenster.

## 2.0.33 – Weiches Licht am nanoKONTROL2, Lichtshow-Vorschau live, Hintergrund-Pfad
- **Effekte flackern nicht mehr:** Zwischenhelligkeiten werden jetzt bis zu 200–250 x pro Sekunde geschaltet
  (vorher 20–30 x) – im FL-Skript und bei der Live-Ansteuerung aus dem Tool. Heller und dunkler wird dadurch weich,
  egal welches Tempo eingestellt ist (Lichtshow, Fade, Welle, Schleife).
- **„Ansehen“ zeigt die Lichtshow auch auf dem echten Gerät, während FL läuft** (das Skript übernimmt sie innerhalb einer
  Sekunde, solange FL nicht abspielt). Auch beim Ändern von Art oder Dauer.
- **Neue Einstellungen kommen sicher in FL an:** Ein älteres installiertes NanoKonfig-Skript wird jetzt immer erneuert
  (vorher nur mit „Beim Start automatisch aktualisieren“). Neues Skript gilt ab dem nächsten FL-Start.
- **Animierter Hintergrund:** Pfad zur Animation steht jetzt relativ zum Theme-Ordner im Theme – so wie FL selbst es speichert.

## 2.0.32 – Animierte Hintergründe in FL, nanoKONTROL2 Beat-Sync + Lichtshow, FX-Rack im Tool
- **Animierte Hintergründe landen jetzt wirklich in FL** (Windows und FL 2026 für Mac): Das Theme trug bisher immer
  „dynamischer Hintergrund“ ein (`BackMode=2`), auf dem Mac aber ohne Datei – FL zeigte deshalb seinen Standard-Verlauf.
  Jetzt wie bei den Themes von Image-Line: Bild = `BackMode=0`, animiert = `BackMode=2` mit der HTML-Animation.
  In FL einmal das Theme neu wählen (Options → Theme).
- **nanoKONTROL2 Beat-Sync:** Kick, Snare, Hats usw. blinken einzeln im Takt – auch bei älteren FL-Versionen
  (vorher fiel das Skript dort auf den gemeinsamen Beat zurück). Tasten ohne „Link to controller“ folgen automatisch
  dem Kanal mit derselben Nummer (abschaltbar: „Kanäle automatisch“). Bei Piano-Roll-Noten, Loops und im Song-Modus
  leuchtet die LED, wenn der Kanal wirklich spielt (sofern die FL-Version das meldet).
- **Lichtshow beim Öffnen und Schließen von FL einstellbar:** Art (Mitte, Dimmen, Funkeln, Laufschrift bzw. alter Fernseher)
  und Dauer (1–30 s). Neu als Standard beim Schließen: alle Lichter gehen ganz langsam aus und treffen sich in der Mitte.
- **KICK PRO:** FX-Rack öffnet sich jetzt im Tool über die ganze Seite (wie die Bibliothek) mit „‹ Zurück zum Kick“,
  „▶ Anhören“ (Leertaste) und Hinweis bei leerer Kette.

## 2.0.31 – FL-Design wird zum Theme-Generator
- **Theme-Pack mit 25 Themes** als Galerie: anklicken = übernehmen, mit der Maus drüberfahren = animierte Live-Vorschau.
  16 neue, komplett eigene Themes (z. B. Quecksilber, Laser Bunker, Tunnel 666, Plasma Rave, Ölfilm Asphalt, Nordlicht Tekk,
  Neon Raster 1999, Lava Bude, Bass Welle, Rotlicht Bunker, Giftmüll, Eis-Tunnel, Goldchrom, Mitternachts-Holo, Blackout Club, Säure Raster).
- **Zufalls-Theme** („Würfeln“): harmonische Farben, Effekt, Tempo und Bootlogo auf Knopfdruck.
- **12 animierte Hintergründe**, die es nur im FL Tool gibt – 9 neu: Flüssiges Chrom, Laser Bunker, Tunnel 666 (Puls auf 150 BPM),
  Plasma Rave, Ölfilm, Nordlicht, Neon Raster, Lava Bude, Bass Welle. Neu einstellbar: **Tempo** (0,25–3x) und **„In Theme-Farben“**.
  FL für Windows spielt sie als bewegten Hintergrund (HTML), auf dem Mac laufen sie über FL („Über FL“), FL selbst zeigt dort ein Standbild.
- **FL-Bootlogo-Generator:** animiertes Startlogo direkt in FL – Motiv OSTLERTEKKER-Logo, eigener Text in Chrom-Schrift oder eigenes Bild,
  7 Animationen (Einblenden, Glitch, Chrome-Glanz, Scanner, Effekt-Füllung, Kick-Puls, Zerfall), optional mit dem Effekt dahinter.
  Abspielende Vorschau rechts. Ist das Bootlogo an, wird der Startbildschirm vom FL Tool übersprungen – FL startet sofort mit deinem Logo.
- **Bootsound:** 5 eingebaute Sounds (Hardtekk-Start, Laser-Riser, Glitch-Boot, Kick-Gewitter, Reverse-Bass) oder eigene Datei,
  mit „Anhören“. Läuft beim FL-Start auch dann, wenn der Startbildschirm übersprungen wird.

## 2.0.30 – KICK PRO: FX-Rack im eigenen Fenster, 8 neue Hardtekk-FX, Ebenen-Spuren
- **FX-Rack im eigenen Fenster** (Knopf „FX-Rack ↗“): mehr Platz, frei vergrößerbar, Größe und Position werden gemerkt.
  Links die **Ketten-Presets** als Liste – anklicken lädt die Kette; eigene Ketten speichern und löschen.
- **8 neue Hardtekk-Effekte:** Clipper (Soft/Hart/Analog), Transient Shaper, Saturator (Tape/Röhre/Transistor),
  Bitcrusher, Filter mit Hüllkurve (LP/HP/BP), Sub Enhancer, Exciter, Tail Gate – jetzt 14 Module.
- **13 Ketten-Presets**, u. a. Hardtekk Standard, Hardtekk Laut, Oldschool Tekk, ESX Grit, Rawstyle Zerre, Frenchcore Druck,
  Uptempo Clip, Industrial Crush, Schranz Crunch.
- **Ebenen-Spuren in der großen Wellenform** (Umschalter „Summe | Ebenen“): Punch, Bassline, Body, Sub, Click, Tail und
  Sample einzeln nach links/rechts ziehen (0,5-ms-Raster, Shift = frei), rechte Kante ziehen = Länge, Doppelklick = Versatz zurück.
- **BPM punktgenau:** Feld mit zwei Nachkommastellen – anklicken und eintippen (z. B. 174,37), ziehen, Mausrad (Shift = 0,01),
  Pfeiltasten; dazu **Tap**-Tempo.
- **Werte eintippen:** auf den Wert unter jedem Regler klicken (auch im FX-Rack), z. B. Länge der Ebenen beliebig genau.
- Fehler behoben: der Soft-Clipper konnte bis zu 16 % über das Ceiling gehen.

## 2.0.29 – Eigenes FL-Startbild, Admin: Entsperren und Konten löschen
- **FL-Design → FL-Startbild:** eigenes Bild (PNG, JPG, GIF) statt des FL-Studio-Logos beim Start. Das Tool
  skaliert jedes Bild automatisch auf die passende Größe und blendet es weich ein (als `SplashAnim` im Theme,
  so wie die Themes von Image-Line). Ist es eingeschaltet, startet FL direkt – ohne Startbildschirm vom FL Tool.
  In FL einmal das Theme wählen (Options → Theme).
- **Admin-Dashboard:** gesperrte Lizenzen lassen sich wieder **entsperren** (das Konto bekommt den Zugriff zurück,
  ein unbenutzter Schlüssel ist wieder einlösbar). Neuer Bereich **Konten** mit letzter Aktivität, Filter
  „nur alte Konten“ und **Löschen**. Gesperrte oder unbenutzte Lizenz-Einträge lassen sich löschen.

## 2.0.28 – KICK PRO: FX-Rack, freie Kick-Form, iOS-Design
- **FX-Rack** im Reiter FX: links die Kette (Reihenfolge, an/aus, entfernen, „+ Modul“), rechts die Module mit
  eigener Anzeige, Presets, Kopie, an/aus und OUT-Pegel: **Equalizer** (Punkte ziehen, Mausrad = Güte,
  Doppelklick = Band hinzu/weg, Spektrum der Kick), **Distortion** (5 Kennlinien), **Convolver** (6 Räume inkl.
  Reverse), **Finalizer** (Kompressor + Limiter), **Mid/Side EQ**, **Multiband**. 8 Ketten-Presets + eigene Ketten.
  „Kick Engine“ in der Kette öffnet die bisherigen Engine-Effekte (Röhre, Distortion, Waveshaper …).
- **Freie Lautstärke-Form:** gelbe Linie in der Wellenform – anklicken setzt einen Punkt, ziehen formt die Kick,
  Doppelklick löscht. Wird im Preset gespeichert, rückgängig machbar.
- **Genres** links: ein Klick baut sofort eine neue Kick im Genre und spielt sie ab.
- **Neues Design** im Stil von iOS: Systemfarben, Schalter, Segment-Umschalter, Listenzeilen, Pillen-Knöpfe.
- Serum/Vital-Funktionen (SYNTH-Seite) wurden wieder entfernt.

## 2.0.27 – KICK PRO: Wellenform wie die FL-Playlist
- **Mausrad** zoomt an der Mausposition rein und raus (bis 64x), Trackpad-Zoom mit zwei Fingern geht auch.
- **Ziehen** auf der Wellenform: links/rechts verschiebt die Ansicht, hoch/runter macht die Kick lauter/leiser
  (10 Pixel = 1 dB, rückgängig machbar). **Shift + Mausrad** verschiebt, **Alt/Option + Mausrad** = Lautstärke.
- Doppelklick ins Leere zeigt wieder die ganze Kick. Die Wellenform zeigt jetzt den echten Pegel,
  rote Linien warnen bei Übersteuerung.

## 2.0.26 – KICK PRO: Wellenform zum Ziehen
- In der großen Wellenform liegen jetzt Griffe, die du mit der Maus ziehst – die Kick wird sofort neu berechnet:
  **START** (hoch/runter: Starttonhöhe), **DROP** (links/rechts: Drop-Zeit, hoch/runter: Grundton) und
  **LÄNGE** (links/rechts: Länge der Kick). Die violette Linie zeigt den Pitch-Verlauf.
- Doppelklick auf einen Griff setzt ihn zurück, Cmd/Strg+Z macht jedes Ziehen rückgängig.

## 2.0.25 – KICK PRO: Serum & Vital (SYNTH-Seite)
- **Serum und Vital lesen:** Vital-Presets (.vital), Serum-1-Presets (.fxp), Serum-2-Presets (.SerumPreset) und
  Wavetables (.wav) öffnen oder auf die Seite ziehen. Gelesen werden Name, Autor, Wavetable des aktiven Oszillators,
  Tonhöhe, Wavetable-Position und Hüllkurve (bei Serum 1 angenähert). Serum-Wavetables werden automatisch im
  Serum-Ordner gesucht (sonst „TABLES-ORDNER“).
- **Wavetable-Kick:** spielt die Wavetable als Kick – Pitch-Sweep, Frame-Morph A→B, Länge, Decay, Drive; ohne Aliasing.
  LIVE hörst du jede Änderung sofort in der Ebene SAMPLE, ÜBERNEHMEN legt sie fest.
- **Synth-Brücke:** dein installiertes Serum, Serum 2 oder Vital (VST3/AU) läuft direkt im FL Tool: Fenster öffnen,
  alle Parameter durchsuchen und bearbeiten, HIT AUFNEHMEN formt einen Ton zur Kick (Sweep, Drop, Länge).
  Vital: geöffnetes Preset direkt senden und den aktuellen Vital-Klang als .vital speichern.
- **Zurück zu Serum/Vital:** Kick als Wavetable speichern (für Serum und Vital) oder ein Vital-Preset bauen,
  dessen Oszillator 1 deine Kick spielt.

## 2.0.24 – KICK PRO komplett ausgebaut
- **OSTLERTEKKER-Generator:** 14 Genres (Hardtekk, Tekk, Freetekk, Oldschool Tekk, Deep Tekk, Wupper Tekk,
  Frenchcore, Uptempo, Hardstyle, Rawstyle, Schranz, Hard Techno, Industrial, Mentalcore). ZUFALL baut eine
  neue Kick im gewählten Genre mit passendem Tempo, CHAOS sorgt für stärkere Abweichung, gesperrte Ebenen bleiben.
- **FX-Seite:** alle Effekte der Engine – Valve Force (Korg-ESX-1-Röhrenstufe), Distortion, Waveshaper, Wupper,
  Noise, Master.
- **Bibliothek:** 46 Werks-Presets in 12 Kategorien plus eigene Presets, Favoriten, Löschen, Blättern mit < >.
- **Eigene Samples:** 7. Ebene „SAMPLE“ – WAV/AIFF/FLAC/MP3 auf die Karte ziehen oder LADEN; wird im Preset gemerkt.
- **ESX-1-Modus:** Röhrenstufe wie in der ESX-1 und Export im ESX-Format (44,1 kHz, 16 Bit, Mono, Unity Note).
- **EBENEN EXPORT:** Master und alle hörbaren Ebenen als WAVs in einen Ordner. Ziehen in einen Ordner repariert.
- Windows: Export in Ordner mit Umlauten/Sonderzeichen.

## 2.0.23 – KICK PRO (erste Version, nur mit Lizenz)
- Mit freigeschalteter Kick-Builder-Lizenz öffnet die Seite **Kick Builder** jetzt **KICK PRO**:
  große Wellenform mit Taktraster, Abspielen/Loop/Stopp (Leertaste), BPM, Key Track,
  6 Ebenen (Punch, Bassline, Body, Sub, Click, Tail) mit VOL/PITCH/LÄNGE, An/Aus, Lock, Mute, Solo
  und Zufall pro Ebene, Zufall in 7 Stilen (Chaos an/aus), Rückgängig/Wiederholen (Cmd/Strg+Z),
  Presets speichern und durchblättern, WAV-Export (24 Bit) und Master/Ebenen direkt nach FL ziehen.
- „KONTO“ führt zur Konto- und Lizenzseite und wieder zurück.

## 2.0.22 – Passwort zurücksetzen, ein Konto = ein Rechner
- **Passwort vergessen?** im Anmelde-Fenster: mit dem Wiederherstellungscode (wird beim Konto erstellen
  angezeigt, „Code kopieren“) oder einem Reset-Code von OSTLERTEKKER.
- **Strenger Kontoschutz:** Ein Konto gilt nur auf einem Rechner. Anmeldung auf einem anderen Rechner wird
  blockiert („Neues Gerät erkannt“) – Wechsel nur mit Wiederherstellungscode, höchstens 2-mal in 30 Tagen,
  alter Rechner wird abgemeldet. Nur eine Sitzung pro Konto; kopierte Anmeldungen gelten nicht.
- Offline-Nachweis 3 statt 14 Tage.
- Dashboard: „Reset-Code erstellen“, „Gerät freigeben“, Sicherheits-Signale.
- Nach dem Update muss sich jeder einmal neu anmelden (dabei wird der Rechner als Gerät eingetragen).

## 2.0.21 – Kick Builder freischaltbar
- Lizenzsystem eingerichtet: Kick Builder kann jetzt mit einem Lizenzschlüssel freigeschaltet werden.

## 2.0.20 – Apple-Design, Kick-Builder-Lizenzen, Stabilität
- **Apple-Schrift:** Inter (dem San Francisco von Apple nachempfunden) auf Mac und Windows; vorher Helvetica.
- **Kompakter, aufgeräumter:** 44-Punkt-Zeilen wie bei Apple, ruhigere Abstände, Inhalt nicht mehr endlos breit,
  zusammengelegte Gruppen („Allgemein“, „Effekte“), große Titel in Bold.
- **Kick Builder:** eigene Seite mit Freischaltung – Konto erstellen/anmelden, Lizenzschlüssel aktivieren,
  Erfolgsanzeige, verständliche Fehlermeldungen, Offline-Nutzung bis 14 Tage. Lizenz hängt am Konto
  (Neuinstallation/anderer Rechner: einfach anmelden). Details: LIZENZSYSTEM.md.
- **Dashboard:** neuer Bereich „Lizenzen“ (Schlüssel erstellen, sperren, zuordnen, Protokoll).
- **Behoben (Windows):** Nach dem Beenden von FL kam das FL Tool unter Umständen nicht zurück, weil eine
  wiederverwendete Prozess-ID für FL gehalten wurde.
- **Behoben:** Nach „8 Sekunden testen“ lief die Overlay-Vorschau unsichtbar im Hintergrund weiter.
- **Sicherheit:** Werte aus geteilten Setups (.otfl) werden begrenzt (z. B. konnte ein manipuliertes Setup den
  Startbildschirm beliebig lange stehen lassen).
- **Geprüft:** Klick-Stresstest mit Speicher-Prüfung (AddressSanitizer) über alle Seiten ohne Fehler.

## 2.0.19 – nano: Tasten ganz einfach belegen, Röhren-TV, Optionen live
- Jede nano-Taste einfach einstellen: Taste antippen → „Was soll die Taste machen?“ – Auswahl in Gruppen (Abspielen, Kanal, Mixer, Pattern, Sonstiges); eine Nummer wird nur gefragt, wenn sie gebraucht wird.
- Unter dem Gerät steht, was die gewählte Taste macht.
- Beim Schließen von FL: alle Lichter laufen in der Mitte zusammen und gehen langsam aus wie ein alter Röhren-Fernseher (mit Vorschau „Ansehen“).
- Behoben: Einstellungen (Regler unter „Erweitert“, Tastenfunktionen, Lichter) wirkten erst nach einem FL-Neustart. Jetzt übernimmt die NanoKonfig sie sofort, auch während FL offen ist.
- In der Seitenleiste angekündigt: „Kick Builder“ (Paid · Coming soon), noch nicht anklickbar.
- Eine schon installierte ältere NanoKonfig wird beim Start des FL Tools automatisch erneuert.

## 2.0.18 – Neues Design im macOS-/iOS-Stil
- Seitenleiste wie die macOS-Systemeinstellungen: farbige Symbole, Auswahl als gefüllte Zeile.
- Ruhigere Farben, große Seitentitel, abgerundete Gruppen mit feinen, eingerückten Trennlinien.
- Knöpfe, Auswahlfelder (mit Doppelpfeil), Schalter, Regler und Eingabefelder im Apple-Stil.
- Unten rechts verdeckt das Wasserzeichen keine Bedienelemente mehr; einzeilige Felder sind mittig.
- Alle Funktionen unverändert.

## 2.0.17 – Qualität und Sicherheit
- **Sicherheit:** Der eingebaute Mini-Server (für YouTube-Hintergründe) liefert nur noch die Hintergrund-Seiten aus und antwortet fremden Webseiten nicht mehr (vorher hätte eine bösartige Webseite unter Windows die Einstellungen lesen können).
- **Sicherheit:** Updates werden nur noch aus dem offiziellen GitHub-Repository angenommen; die Prüfsumme muss exakt zur Datei passen.
- **Sicherheit:** Geteilte Setups (.otfl) werden auf Größe geprüft (Schutz gegen manipulierte Dateien).
- **Sicherheit:** Download-Server: zusätzliche Schutz-Header, Dashboard maskiert alle Sonderzeichen.
- **Stabilität:** nano-Live-LEDs: kleine Thread-Unsicherheit beim Verbinden behoben.
- **Stabilität:** Setup-Export hängt nicht mehr vom laufenden Programmfenster ab.
- **Leistung:** Glitch-Logo prüft in Ruhe nur noch 5× statt 30× pro Sekunde.
- **Aufgeräumt:** ungenutzte Funktionen entfernt.
- **Neu:** automatische Tests (Programm + NanoKonfig-Skript) laufen bei jedem Hochladen; ohne bestandene Tests kein Release.

## 2.0.16
- Problembericht ersetzt den Benutzernamen nur noch in Ordnerpfaden.

## 2.0.15
- Setup teilen (.otfl, Doppelklick öffnet es), „Problem melden“, Englisch als Sprache.

## 2.0.14
- Funktion für jede nano-Taste, Pattern-Modus (TRACK = Pattern −/+), BWK-Discord-Knopf, Glitch-Logo.

## 2.0.13
- OSTLERTEKKERS ALL-IN-ONE: ein Installer für FL Tool + NanoKonfig (Windows & Mac).

## 2.0.12
- Großes OstlerTekker-Logo nur noch beim Standard-Startbildschirm.

## 2.0.11
- Mac-Updates über Apples Installer (PKG) – Updates aus dem Programm funktionieren wieder.

## 2.0.10
- Startbild mit durchsichtigen Stellen bekommt schwarzen Grund.

## 2.0.9
- Eigenes Startbild ohne OstlerTekker-Logo, Logos in normaler Größe.

## 2.0.8
- Einfache Anleitung (README + ANLEITUNG).

## 2.0.7
- Strenge Lizenz: keine Veränderung erlaubt (auch nicht mit KI).

## 2.0.2 – 2.0.6
- Erste Versionen mit Auto-Updater, Theme-Editor, NanoKonfig, Startbildschirm, Overlay.
