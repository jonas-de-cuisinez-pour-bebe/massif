#!/bin/bash
# Prend des images du jeu sans y toucher : une prise de vue par ligne du fichier donné (format décrit dans Scripts/vues.txt).
#   Scripts/vues.sh [fichier]
set -e
. "$(dirname "$0")/commun.sh"
V="${1:-$RACINE/Scripts/vues.txt}"; V="$(cd "$(dirname "$V")" && pwd)/$(basename "$V")"
"$DESTINATION/Massif.app/Contents/MacOS/Massif-Mac-Shipping" -windowed -ResX=1470 -ResY=860 -vues="$V" > /dev/null 2>&1
echo "images dans : $HOME/Library/Application Support/Epic/Massif/Saved/Vues"
