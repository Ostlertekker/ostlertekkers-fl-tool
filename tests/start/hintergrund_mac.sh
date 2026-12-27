#!/bin/bash
# Prueft an der installierten App: Start mit dem Rechner (ohne Fenster), danach normales Oeffnen holt das Fenster zurueck.
APP="/Applications/OstlerTekkers FL Tool.app"; NAME="OstlerTekkers FL Tool"
log() { find ~/Library/Logs -name protokoll.txt 2>/dev/null | head -1; }
wait_for() { for i in $(seq 1 25); do grep -q "$1" "$(log)" 2>/dev/null && return 0; sleep 1; done; echo "FEHLT: $1"; tail -20 "$(log)"; exit 1; }
# Pinnadel: macOS selbst nach der Fensterebene fragen
PIN=/tmp/pin_$$.txt; /usr/bin/open -W -a "$APP" --args --pin-test "$PIN" &
for i in $(seq 1 40); do [ -s "$PIN" ] && break; sleep 1; done; cat "$PIN"; grep -q "PIN OK" "$PIN" || { echo "Pinnadel wirkt nicht"; exit 1; }
for i in $(seq 1 20); do pgrep -x "$NAME" > /dev/null || break; sleep 1; done
rm -f "$(log)"
/usr/bin/open -g -j -a "$APP" --args --hintergrund
wait_for "Fenster zu, laeuft weiter"
pgrep -x "$NAME" > /dev/null || { echo "App laeuft nicht"; exit 1; }
sleep 2; ! grep -q "Fenster wieder da" "$(log)" || { echo "Fenster kam von selbst"; exit 1; }
/usr/bin/open -a "$APP"
wait_for "Fenster wieder da"
sleep 3; [ "$(pgrep -x "$NAME" | wc -l | tr -d ' ')" = 1 ] || { echo "nicht genau eine App"; exit 1; }
pkill -x "$NAME"; echo "Hintergrund: OK"
