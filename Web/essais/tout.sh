#!/bin/bash
# Verifie que la logique du navigateur donne les memes nombres que le jeu Unreal.
#   Web/essais/tout.sh [dossier de l'export brut]     (l'export : Massif.app -exporte=<dossier>)
set -e
cd "$(dirname "$0")/../.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
clang++ -std=c++20 -O2 -o "$D/banc" Web/essais/banc.cpp && "$D/banc" > "$D/banc.json" && node Web/essais/banc.mjs "$D/banc.json"
if [ -n "$1" ]; then node Web/essais/logique.mjs "$1"; fi
