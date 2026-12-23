#!/bin/bash
# Vérifie que la logique du navigateur donne les mêmes nombres que le jeu Unreal, puis la netteté adaptative, la liaison Bluetooth et la mémoire des sorties. Une trentaine de secondes.
#   Web/essais/tout.sh [dossier de l'export brut]     (l'export : Massif.app -exporte=<dossier>)
set -e
cd "$(dirname "$0")/../.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
CC="clang++ -std=c++20 -O2"
$CC -o "$D/banc" Web/essais/banc.cpp && "$D/banc" > "$D/banc.json" && node Web/essais/banc.mjs "$D/banc.json"
node Web/essais/finesse.mjs
node Web/essais/memoire.mjs & A=$!
node Web/essais/bluetooth.mjs & B=$!
if [ -n "$1" ]; then
  node Web/essais/logique.mjs "$1"
  # Le vrai MsfPilot.cpp, avec des en-têtes d'Unreal vides
  mkdir -p "$D/faux/HAL" "$D/faux/Misc"; for f in HAL/PlatformProcess HAL/PlatformTime HAL/FileManager Misc/CommandLine Misc/ConfigCacheIni Misc/DateTime Misc/FileHelper Misc/Parse Misc/Paths Misc/ScopeLock; do : > "$D/faux/$f.h"; done
  node Web/essais/pilote.mjs route "$1" "$D/route.f64"
  $CC -I Web/essais/faux -I "$D/faux" -o "$D/pilote" Web/essais/pilote.cpp && "$D/pilote" "$D/route.f64" > "$D/pilote.json" && node Web/essais/pilote.mjs "$1" "$D/pilote.json"
fi
wait $A; wait $B
echo "Tout est juste."
