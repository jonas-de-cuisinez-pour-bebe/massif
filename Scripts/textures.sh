#!/bin/bash
# Calcule les images de matière dans Art/ : sable, bitume, feuilles, nuages… Aucune n'est téléchargée.
#   Scripts/textures.sh             toutes, si l'une manque ou si leur programme a changé
#   Scripts/textures.sh sable mer   seulement celles-ci (« nuages » pour le ciel)
set -e
. "$(dirname "$0")/commun.sh"
cd "$RACINE"; mkdir -p Art Saved/outils
for n in textures nuages; do
  [ Saved/outils/$n -nt Atelier/$n.cpp ] || clang++ -std=c++20 -O3 -ffast-math -o Saved/outils/$n Atelier/$n.cpp
done
if [ $# -gt 0 ]; then
  for n in "$@"; do if [ "$n" = nuages ]; then Saved/outils/nuages; else Saved/outils/textures "$n"; fi; done
  exit 0
fi
a_jour() { for n in $2; do [ "Art/T_$n.tga" -nt "Atelier/$1.cpp" ] || return 1; done; }
a_jour textures "Bitume Sable Traces Herbe Terre Roche Canopee Lave Ecorce Mer Bois Toile Bruits Feuilles FeuillesN Peau Jersey Cheveux" || Saved/outils/textures
a_jour nuages Nuages || Saved/outils/nuages
echo "textures prêtes : $(ls Art/T_*.tga | wc -l | tr -d ' ') images dans Art/"
