#!/bin/bash
# Neue Version veroeffentlichen:  bash release.sh 2.0.1
# Laedt den Code nach GitHub (Ostlertekker/ostlertekkers-fl-tool); GitHub setzt Tag + Release selbst.
# GitHub baut daraufhin Windows-Installer + Mac-DMG; alle FL Tools bekommen das Update angeboten.
set -e
cd "$(dirname "$0")"
VERSION="$1"
if [[ ! "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Bitte eine Version angeben, z. B.:  bash release.sh 2.0.1"; exit 1
fi
REMOTE="https://github.com/Ostlertekker/ostlertekkers-fl-tool.git"
if [ ! -d .git ]; then
    git init -q -b main
    git remote add origin "$REMOTE"
fi
# Ordner wurde evtl. durch eine neue ZIP ersetzt: an den Stand auf GitHub anknuepfen
if git fetch -q origin main 2>/dev/null; then
    git reset -q --soft origin/main
fi
if git ls-remote --exit-code --tags origin "v$VERSION" >/dev/null 2>&1; then
    echo "Version $VERSION gibt es auf GitHub schon. Nimm eine hoehere, z. B. die naechste Zahl."; exit 1
fi
sed -i.bak -E "s/set\(APP_VERSION \"[0-9]+\.[0-9]+\.[0-9]+\"/set(APP_VERSION \"$VERSION\"/" CMakeLists.txt && rm -f CMakeLists.txt.bak
git add -A
git -c user.name="OSTLERTEKKER" -c user.email="ostlertekker@users.noreply.github.com" commit -q -m "Version $VERSION" || true
git push -u origin main      # GitHub setzt das Tag v$VERSION und das Release selbst
echo ""
echo "Fertig. GitHub baut jetzt Version $VERSION (dauert ca. 15 Minuten):"
echo "https://github.com/Ostlertekker/ostlertekkers-fl-tool/actions"
