#!/bin/bash
# OstlerTekkers FL Tool - Installation auf dem Mac mit einem Befehl.
#   bash install_mac.sh          baut und installiert nach /Programme
#   bash install_mac.sh --dmg    erstellt zusaetzlich eine .dmg zum Weitergeben
set -e
cd "$(dirname "$0")" || { echo "Ordner nicht erreichbar. Terminal braucht Zugriff (Systemeinstellungen > Datenschutz > Dateien und Ordner)."; exit 1; }
DIR="$(pwd -P)"
APP_NAME="OstlerTekkers FL Tool"
LOG="$DIR/build.log"
echo ""
echo "=== $APP_NAME - Mac-Installation ==="

if ! xcode-select -p >/dev/null 2>&1; then
    echo "Die Xcode Command Line Tools fehlen. Die Installation startet jetzt."
    xcode-select --install || true
    echo "Wenn sie fertig ist, diesen Befehl einfach nochmal starten."
    exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
    if command -v brew >/dev/null 2>&1; then
        echo "-> installiere CMake ueber Homebrew"
        brew install cmake
    else
        echo "-> lade CMake (nur fuer diese Installation)"
        CMV=3.30.5
        curl -sL "https://github.com/Kitware/CMake/releases/download/v$CMV/cmake-$CMV-macos-universal.tar.gz" | tar xz -C /tmp
        export PATH="/tmp/cmake-$CMV-macos-universal/CMake.app/Contents/bin:$PATH"
    fi
fi

if [ ! -d JUCE ]; then
    echo "-> lade JUCE 8.0.18-security"
    git clone -q --depth 1 --branch 8.0.18-security https://github.com/juce-framework/JUCE.git JUCE
fi

# Alter Build aus einem anderen Ordner oder einer anderen Version? Dann neu anfangen.
if [ -f build/CMakeCache.txt ] && ! grep -q "CMAKE_HOME_DIRECTORY:INTERNAL=$DIR\$" build/CMakeCache.txt; then
    echo "-> alter Build gefunden, wird neu erstellt"
    rm -rf build
fi
rm -rf "build/OstlerTekkersFLTool_artefacts/Release/$APP_NAME.app"

echo "-> baue $APP_NAME (Apple Silicon + Intel, beim ersten Mal einige Minuten)"
if ! { cmake -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
       && cmake --build build --config Release -j"$(sysctl -n hw.ncpu)"; } > "$LOG" 2>&1; then
    echo ""
    echo "Build fehlgeschlagen. Die wichtigsten Zeilen:"
    grep -E "error|Error" "$LOG" | head -20
    echo ""
    echo "Komplettes Protokoll: $LOG"
    exit 1
fi

APP="build/OstlerTekkersFLTool_artefacts/Release/$APP_NAME.app"
[ -d "$APP" ] || { echo "Build fehlgeschlagen (App fehlt). Protokoll: $LOG"; exit 1; }

echo "-> installiere nach /Programme"
osascript -e "quit app \"$APP_NAME\"" >/dev/null 2>&1 || true
rm -rf "/Applications/$APP_NAME.app"
cp -R "$APP" /Applications/
xattr -cr "/Applications/$APP_NAME.app"
codesign --force --deep -s - "/Applications/$APP_NAME.app" 2>/dev/null || true

if [ "$1" == "--dmg" ]; then
    echo "-> erstelle DMG zum Weitergeben"
    rm -rf dmg && mkdir dmg
    cp -R "/Applications/$APP_NAME.app" dmg/
    ln -s /Applications dmg/Programme
    rm -f "OstlerTekkers-FL-Tool-Mac.dmg"
    hdiutil create -quiet -volname "$APP_NAME" -srcfolder dmg -ov -format UDZO "OstlerTekkers-FL-Tool-Mac.dmg"
    rm -rf dmg
    echo "   fertig: $DIR/OstlerTekkers-FL-Tool-Mac.dmg"
fi

echo ""
echo "Fertig! $APP_NAME liegt in /Programme und startet jetzt."
open -a "/Applications/$APP_NAME.app"
