# Download-Statistik (Server)

Läuft kostenlos bei Cloudflare (Worker + D1-Datenbank) – unabhängig von deinem Mac.

- **Discord-Links** (`/dl/windows`, `/dl/mac`, `/dl/pkg`, `/`): zählen jeden Download und leiten auf die
  Datei der neuesten Version auf GitHub weiter. Link-Vorschauen (Discord, WhatsApp …) und Bots zählen nicht,
  doppelte Klicks innerhalb von 2 Minuten zählen einmal. Gespeichert wird keine IP, nur ein Hash für 10 Minuten.
- **GitHub**: alle 15 Minuten werden die Zähler aller Release-Dateien (EXE, MSI, DMG, PKG) je Version geholt.
- **Discord-Bot**: Bei jeder neuen Version postet der Webhook automatisch eine Nachricht mit den Links.
- **Dashboard** `/admin`: nur mit deinem Admin-Passwort.

Einrichten / aktualisieren (auf dem Mac, einmalig):

```
cd ~ && rm -rf fltool-dl && git clone --depth 1 https://github.com/Ostlertekker/ostlertekkers-fl-tool.git fltool-dl && bash fltool-dl/server/download-stats/deploy.sh
```
