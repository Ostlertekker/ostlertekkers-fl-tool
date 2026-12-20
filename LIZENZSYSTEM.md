# Lizenzsystem – Kick Builder

Der Kick Builder ist der kostenpflichtige Bereich im FL Tool. Du erstellst einmalige Lizenzschlüssel im
Dashboard und schickst sie an Käufer. Käufer lösen den Schlüssel im FL Tool mit ihrem Konto ein und
haben den Kick Builder dann dauerhaft – auch nach Neuinstallation und auf weiteren Rechnern.

## So funktioniert es

```
FL Tool (App)                          Cloudflare-Server (fltool-downloads)
─────────────                          ────────────────────────────────────
Konto anlegen / anmelden   ───────▶    users, sessions   (Passwort nur als PBKDF2-Hash)
Schlüssel einlösen         ───────▶    licenses          (Schlüssel nur als SHA-256-Hash)
                                       user_entitlements (Konto ↔ Produkt, je Konto nur 1×)
                           ◀───────    signierter Nachweis (RSA-SHA256, 14 Tage gültig)
App prüft die Signatur mit dem
eingebauten öffentlichen Schlüssel
```

- **Serverseitige Prüfung:** Freigeschaltet ist nur, wer einen vom Server signierten Nachweis hat. Den kann
  nur der Server mit dem geheimen Schlüssel erzeugen. Eine bearbeitete lokale Datei schaltet nichts frei.
- **Einmalig:** Ein Schlüssel kann nur einmal eingelöst werden. Das Einlösen läuft als Transaktion
  („wer zuerst kommt“) – bei gleichzeitigen Versuchen gewinnt genau ein Konto (getestet).
- **Konto statt Rechner:** Neuinstallation oder neuer Rechner → im FL Tool anmelden → Lizenz ist wieder da.
- **Offline:** Der Nachweis gilt 14 Tage. Danach muss das FL Tool einmal kurz online prüfen. Ist der Server
  nur gerade nicht erreichbar, sagt die App das genau so (und sperrt nicht vorschnell).
- **Schutz:** Durchprobieren wird gebremst (Einlösen: 10/Stunde pro Konto, 20/Stunde pro Anschluss;
  Anmelden: 10 Versuche/15 Min.; Konto anlegen: 5/Stunde). Admin-Funktionen nur mit deinem Dashboard-Passwort.
- **Daten:** Keine E-Mail, keine Klarnamen, keine IP-Adressen in der Datenbank – nur Benutzername + Hashes.

## Einrichtung (einmalig, ca. 2 Minuten)

1. Auf dem Mac im Terminal:
   ```
   bash ~/OstlerTekkersFLTool/server/download-stats/deploy.sh
   ```
   Das Skript legt die neuen Tabellen an, erzeugt **auf deinem Mac** ein RSA-Schlüsselpaar
   (`~/.fltool-downloads/license_private.pem`, nur für dich lesbar) und hinterlegt den geheimen Teil als
   Cloudflare-Secret `LICENSE_PRIVATE_KEY`. Der geheime Schlüssel verlässt deinen Mac sonst nie.
2. Der **öffentliche** Schlüssel liegt danach in `~/.fltool-downloads/license_public_modulus.txt`
   (der ist nicht geheim). Er muss in die App: Sag im Chat Bescheid – der Ordner ist schon freigegeben,
   er wird in `Source/License.h` (`publicModulusHex`) eingetragen und als Update veröffentlicht.
3. Fertig. Bis Schritt 2 erledigt ist, zeigt die App beim Kick Builder ehrlich
   „Noch nicht verfügbar – das Lizenzsystem wird gerade eingerichtet“ und bietet keine Aktivierung an.

Benötigte Secrets beim Server: `ADMIN_PASSWORD` (gab es schon), `LICENSE_PRIVATE_KEY` (neu, macht deploy.sh).

## Lizenz erstellen und verschicken

1. Dashboard öffnen (`https://fltool-downloads.fatbroslife.workers.dev/admin`), mit deinem Passwort anmelden.
2. Unten bei **Lizenzen · Kick Builder** eine Notiz eintragen (z. B. Discord-Name oder Bestellnummer) und
   **Neuen Schlüssel erstellen** klicken.
3. Der Schlüssel (`KB-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX`) wird **nur dieses eine Mal** angezeigt –
   kopieren und dem Käufer schicken (z. B. per Discord-Privatnachricht).
4. Der Käufer: FL Tool → **Kick Builder** → **Lizenz aktivieren** → Konto erstellen → Schlüssel eingeben.

## Lizenz verwalten

- **Sperren:** In der Liste bei der Lizenz auf „Sperren“ – der Käufer verliert den Zugriff spätestens beim
  nächsten Online-Abgleich (die App fragt beim Start und alle 6 Stunden; offline gilt der alte Nachweis
  höchstens bis zu seinem Ablauf).
- **Zuordnen:** Eine noch nicht eingelöste Lizenz direkt einem Konto geben („Zuordnen“, Benutzername).
  Eingelöste Lizenzen werden nie still auf ein anderes Konto übertragen.
- **Protokoll:** Jede Erstellung, Einlösung, Zuordnung und Sperrung steht im Protokoll (aufklappen).

## Wiederherstellung (für Käufer)

Neuer Rechner oder FL Tool neu installiert: FL Tool → **Kick Builder** → **Anmelden** (gleicher
Benutzername + Passwort). Die Lizenz kommt automatisch zurück – kein neuer Schlüssel, nichts doppelt bezahlen.
Passwort vergessen: Es gibt (noch) keine E-Mail-Wiederherstellung. Dann im Dashboard die alte Lizenz sperren
und dem Käufer einen neuen Schlüssel für sein neues Konto geben.

## Technik

| Teil | Datei |
|---|---|
| Server: Konten, Einlösen, Admin, Signatur | `server/download-stats/src/license.js` |
| Datenbank (Migration, nur `CREATE … IF NOT EXISTS`, bestehende Daten bleiben) | `server/download-stats/schema.sql` |
| Dashboard-Bereich „Lizenzen“ | `server/download-stats/src/worker.js` |
| Schlüsselpaar + Secret | `server/download-stats/deploy.sh` |
| App: Signaturprüfung, Konto, Abgleich | `Source/License.h` |
| App: Kick-Builder-Seite und Dialoge | `Source/KickBuilderPage.h` |
| Tests Server (18) | `tests/server/test_license_server.py` |
| Tests App (Signatur, Manipulation, offline, Ende-zu-Ende) | `tests/cpp/Tests.cpp`, `tests/cpp/LicenseFixtures.h` |

API (alle Antworten JSON):

| Methode | Pfad | Wer |
|---|---|---|
| POST | `/api/account/register`, `/api/account/login`, `/api/account/logout` | App |
| GET | `/api/license/status` | App (angemeldet) |
| POST | `/api/license/redeem` | App (angemeldet) |
| GET/POST | `/api/admin/licenses`, `/api/admin/licenses/<id>/revoke`, `/api/admin/licenses/<id>/assign`, `/api/admin/audit` | nur Admin |

## Bekannte Grenzen

- Passwort-Hash mit PBKDF2 (20 000 Runden, wegen des CPU-Limits im kostenlosen Cloudflare-Tarif). Zusammen
  mit dem Versuchs-Limit ausreichend; im bezahlten Tarif kann die Zahl erhöht werden (wird je Konto gespeichert).
- Keine Passwort-zurücksetzen-Funktion per E-Mail (es werden bewusst keine E-Mail-Adressen gespeichert).
- Offline-Nutzung bis zu 14 Tage; wer die Uhr weit zurückstellt, wird erkannt und muss online prüfen.
- Der eigentliche Kick Builder ist noch nicht gebaut – freigeschaltete Käufer sehen „Freigeschaltet“ und
  bekommen ihn mit einem späteren Update.
