#!/bin/bash
# Joue des séances entières dans un Chrome invisible, sans se servir de la carte graphique. Une trentaine de secondes ; rien ne sort de l'ordinateur.
# D'abord sans l'île (aveugle/), pour les pages ; puis la vraie page et toute l'île, avec une fausse carte graphique qui contrôle les ordres reçus (fausse-carte.js).
#   Web/essais/pages.sh [dossier où mettre les images]
cd "$(dirname "$0")/.."
D=${1:-$(mktemp -d)}; mkdir -p "$D"; PORT=8797; export MASSIF="http://localhost:$PORT" OPTIONS="--disable-gpu"
node outils/sert.mjs $PORT > /dev/null & SERVEUR=$!; trap 'kill $SERVEUR 2>/dev/null' EXIT; sleep 0.5
P=(); N=()
lance() { local n=$1; shift; "$@" > "$D/$n.log" 2>&1 & P+=($!); N+=("$n"); }
lance trainer node essais/seance.mjs essais/listes/home-trainer.txt "$D/trainer" 'essais/aveugle/?trainer=160'
lance perdue node essais/seance.mjs essais/listes/perdue.txt "$D/perdue" 'essais/aveugle/'
lance clavier node essais/seance.mjs essais/listes/clavier.txt "$D/clavier" 'essais/aveugle/'
lance reveil node essais/seance.mjs essais/listes/reveil.txt "$D/reveil" 'essais/aveugle/?trainer=160'
lance strava node essais/strava.mjs
MASSIF="http://massif.localhost:$PORT" lance publique node essais/seance.mjs essais/listes/publique.txt "$D/publique" 'essais/aveugle/?trainer=160'
CARTE=fausse lance ile node essais/seance.mjs essais/listes/home-trainer.txt "$D/ile" '?trainer=160'
CARTE=fausse-seule lance ile-firefox node essais/seance.mjs essais/listes/clavier.txt "$D/ile-firefox"
lance cache node essais/cache.mjs
FAUTE=0; for i in "${!P[@]}"; do if wait "${P[$i]}"; then echo "ok    ${N[$i]}"; else FAUTE=1; echo "FAUX  ${N[$i]}"; tail -12 "$D/${N[$i]}.log"; fi; done
echo "Détails et images : $D"; exit $FAUTE
