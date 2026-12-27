#!/bin/bash
# Richtet den Download-Statistik-Server auf Cloudflare ein (kostenlos) - oder aktualisiert ihn.
# Einmal auf dem Mac ausfuehren. Danach laeuft alles bei Cloudflare, dein Mac muss NICHT anbleiben.
#
#   bash deploy.sh
#
set -e
cd "$(dirname "$0")"
SRC="$(pwd)"
WORK="$HOME/.fltool-downloads"          # hier liegt deine Konfiguration (Datenbank-ID), nicht im oeffentlichen Repo
mkdir -p "$WORK"
cp -R "$SRC/src" "$SRC/schema.sql" "$WORK/"
[ -f "$WORK/wrangler.toml" ] || cp "$SRC/wrangler.toml" "$WORK/wrangler.toml"
cd "$WORK"

echo ""
echo "=== OstlerTekkers FL Tool - Download-Statistik ==="
echo ""

# Node.js (fuer das Cloudflare-Werkzeug wrangler)
if ! command -v npx >/dev/null 2>&1; then
  if command -v brew >/dev/null 2>&1; then
    echo "Installiere Node.js ..."; brew install node
  else
    echo "Bitte zuerst Node.js installieren: https://nodejs.org (LTS), dann dieses Skript nochmal starten."; exit 1
  fi
fi
W="npx --yes wrangler@3.114.17"

# Anmelden bei Cloudflare (oeffnet den Browser; dort kannst du auch kostenlos ein Konto anlegen)
if ! $W whoami 2>/dev/null | grep -qi "associated with the email\|You are logged in"; then
  echo "Gleich oeffnet sich Cloudflare im Browser. Anmelden (oder kostenlos registrieren) und 'Allow' klicken."
  $W login
fi

# Datenbank anlegen (nur beim ersten Mal)
if grep -q "WIRD_VON_DEPLOY_SH_EINGETRAGEN" wrangler.toml; then
  ID=$($W d1 list --json 2>/dev/null | python3 -c "import json,sys
try:
  d=json.load(sys.stdin); print(next((x['uuid'] for x in d if x.get('name')=='fltool-downloads'),''))
except Exception: print('')")
  if [ -z "$ID" ]; then
    echo "Lege Datenbank an ..."
    ID=$($W d1 create fltool-downloads 2>&1 | grep -Eo '[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}' | head -1)
  fi
  [ -n "$ID" ] || { echo "Datenbank konnte nicht angelegt werden."; exit 1; }
  sed -i '' "s/WIRD_VON_DEPLOY_SH_EINGETRAGEN/$ID/" wrangler.toml
fi
echo "Tabellen einrichten ..."
$W d1 execute fltool-downloads --remote --file=schema.sql >/dev/null

# Erst hochladen, damit Secrets gesetzt werden koennen
echo "Server hochladen ..."
LOG="$WORK/deploy.log"
# "script" behaelt das Terminal interaktiv (Cloudflare fragt beim ersten Mal nach einer workers.dev-Adresse)
# und schreibt trotzdem alles mit, damit die Adresse danach ausgelesen werden kann
if ! script -q "$LOG" $W deploy; then
  echo ""
  echo "Hochladen fehlgeschlagen (siehe oben)."
  echo "Falls 'register a workers.dev subdomain' dasteht: den Link oben oeffnen, einen Namen"
  echo "(z. B. ostlertekker) eintragen, speichern - danach dieses Skript einfach nochmal starten."
  exit 1
fi
grep -q "workers.dev subdomain here" "$LOG" && { echo "Bitte zuerst die workers.dev-Adresse registrieren (Link oben), dann nochmal starten."; exit 1; }
URL=$(grep -Eo 'https://[a-zA-Z0-9.-]+\.workers\.dev' "$LOG" | head -1)

SECRETS=$($W secret list 2>/dev/null || echo ""); HOOK=""
if ! echo "$SECRETS" | grep -q ADMIN_PASSWORD; then
  echo ""
  echo "Lege dein Admin-Passwort fuer das Dashboard fest (mind. 10 Zeichen, wird nicht angezeigt):"
  while true; do
    read -r -s -p "Passwort: " P1; echo
    read -r -s -p "Nochmal:  " P2; echo
    [ "$P1" = "$P2" ] && [ ${#P1} -ge 10 ] && break
    echo "Stimmt nicht ueberein oder zu kurz - nochmal."
  done
  printf '%s' "$P1" | $W secret put ADMIN_PASSWORD >/dev/null
else
  P1=""
fi

if ! echo "$SECRETS" | grep -q DISCORD_WEBHOOK_URL; then
  echo ""
  echo "Discord-Bot (optional): In Discord Kanal -> Zahnrad -> Integrationen -> Webhooks -> Neuer Webhook"
  echo "-> Name z. B. 'FL Tool' -> 'Webhook-URL kopieren'. Hier einfuegen (leer lassen = spaeter):"
  read -r -p "Webhook-URL: " HOOK
  if [ -n "$HOOK" ]; then printf '%s' "$HOOK" | $W secret put DISCORD_WEBHOOK_URL >/dev/null; fi
fi

# Lizenzsystem (Kick Builder): RSA-Schluesselpaar. Der GEHEIME Teil bleibt nur auf diesem Mac
# (~/.fltool-downloads/license_private.pem) und bei Cloudflare - nie im Repo, nie im Chat.
KEYFILE="$WORK/license_private.pem"
if [ ! -f "$KEYFILE" ]; then
  echo ""
  echo "Erzeuge den Schluessel fuer das Lizenzsystem ..."
  ( umask 077; openssl genrsa 2048 2>/dev/null | openssl pkcs8 -topk8 -nocrypt -out "$KEYFILE" )
  chmod 600 "$KEYFILE"
fi
openssl rsa -in "$KEYFILE" -noout -modulus 2>/dev/null | sed 's/^Modulus=//' > "$WORK/license_public_modulus.txt"
if ! echo "$SECRETS" | grep -q LICENSE_PRIVATE_KEY; then
  $W secret put LICENSE_PRIVATE_KEY < "$KEYFILE" >/dev/null && echo "Lizenz-Schluessel bei Cloudflare hinterlegt."
fi

if ! echo "$SECRETS" | grep -q REPORT_WEBHOOK_URL; then
  echo ""
  echo "Problemberichte (optional): in einem PRIVATEN Kanal (nur du) einen zweiten Webhook anlegen"
  echo "und die URL hier einfuegen (leer lassen = Berichte nur im Dashboard):"
  read -r -p "Webhook-URL fuer Problemberichte: " RHOOK
  if [ -n "$RHOOK" ]; then printf '%s' "$RHOOK" | $W secret put REPORT_WEBHOOK_URL >/dev/null; fi
fi

# GitHub-Zugang fuer den Server: noetig, sobald das Repo privat ist (Downloads + Updates laufen dann ueber diesen Server).
# Der Schluessel wird nur hier im Terminal eingegeben (unsichtbar), kurz geprueft und bei Cloudflare gespeichert - nie im Chat, nie im Repo.
KEYSTATE=""
if echo "$SECRETS" | grep -q GITHUB_TOKEN && [ -n "$URL" ]; then
  sleep 5; KEYSTATE=$(curl -s -m 20 "$URL/api/health" | grep -o '"schluessel":"[a-z]*"' || true)
fi
if ! echo "$SECRETS" | grep -q GITHUB_TOKEN || echo "$KEYSTATE" | grep -q ungueltig || [ "${NEW_GITHUB_TOKEN:-}" = "1" ]; then
  echo ""
  echo "$KEYSTATE" | grep -q ungueltig && echo "Der gespeicherte GitHub-Schluessel funktioniert nicht."
  echo "GitHub-Schluessel (erst noetig, wenn das Repo privat wird - einfach Enter druecken = spaeter):"
  echo "  1. https://github.com/settings/personal-access-tokens/new oeffnen"
  echo "  2. Repository access: 'Only select repositories' -> ostlertekkers-fl-tool"
  echo "  3. Permissions -> Contents: 'Read-only'  (sonst nichts)"
  echo "  4. 'Generate token', kopieren und hier einfuegen (wird nicht angezeigt)"
  while true; do
    read -r -s -p "GitHub-Schluessel: " GHT; echo
    if [ -z "$GHT" ]; then
      if echo "$KEYSTATE" | grep -q ungueltig; then echo y | $W secret delete GITHUB_TOKEN >/dev/null 2>&1 && echo "Ungueltigen Schluessel entfernt."; fi
      break
    fi
    case "$GHT" in github_pat_*) ;; *) echo "Das ist kein GitHub-Schluessel (faengt mit github_pat_ an). Nochmal, oder Enter = spaeter."; continue;; esac
    # Schluessel ueber stdin an curl, damit er nicht in der Prozessliste steht
    CODE=$(printf 'header = "Authorization: Bearer %s"\n' "$GHT" | curl -s -m 20 -o /dev/null -w '%{http_code}' -K - "https://api.github.com/repos/Ostlertekker/ostlertekkers-fl-tool/releases?per_page=1" || true)
    if [ "$CODE" = "200" ]; then printf '%s' "$GHT" | $W secret put GITHUB_TOKEN >/dev/null && echo "GitHub-Schluessel geprueft und bei Cloudflare hinterlegt."; break; fi
    echo "GitHub nimmt den Schluessel nicht an (Antwort $CODE). Nochmal, oder Enter = spaeter."
  done
  GHT=""
fi

if [ -n "$URL" ]; then
  # Adresse fuer die Discord-Links festlegen und GitHub-Zaehler einmal holen
  curl -s -o /dev/null "$URL/admin" || true
  if [ -n "$P1" ]; then
    curl -s -o /dev/null -X POST -H "authorization: Bearer $P1" "$URL/api/refresh" || true
    [ -n "$HOOK" ] && curl -s -o /dev/null -X POST -H "authorization: Bearer $P1" "$URL/api/discord" || true
  fi
  echo ""
  echo "=================================================================="
  echo " Fertig. Laeuft jetzt bei Cloudflare - dein Mac kann aus sein."
  echo ""
  echo " Dashboard (nur mit deinem Passwort):  $URL/admin"
  echo ""
  echo " Links fuer Discord (zaehlen jeden Download, liefern immer die neueste Version):"
  echo "   Seite mit beiden Knoepfen: $URL/"
  echo "   Windows:                   $URL/dl/windows"
  echo "   Mac (DMG):                 $URL/dl/mac"
  echo "   Mac (PKG):                 $URL/dl/pkg"
  echo ""
  echo " Lizenzen (Kick Builder): im Dashboard unter 'Lizenzen'."
  echo " Oeffentlicher App-Schluessel (nicht geheim) liegt in:"
  echo "   $WORK/license_public_modulus.txt"
  echo "=================================================================="
  open "$URL/admin" 2>/dev/null || true
else
  echo "Hochgeladen, aber die Adresse wurde nicht erkannt - siehe $LOG"
fi
