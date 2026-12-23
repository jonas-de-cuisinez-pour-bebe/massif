#!/bin/bash
# Crée les matières du jeu (Content/Materials et Content/Textures) avec le script Python de l'éditeur d'Unreal, sans fenêtre.
#   Scripts/matieres.sh             toutes
#   Scripts/matieres.sh sol,mer     seulement celles-ci
# L'éditeur travaille sur un petit projet sans C++ : inutile de compiler le jeu pour refaire une matière.
set -e
. "$(dirname "$0")/commun.sh"
exige_moteur
[ -f "$RACINE/Art/T_Nuages.tga" ] || { echo "Lance d'abord Scripts/textures.sh"; exit 1; }
A="$RACINE/Saved/matieres"; J="$JOURNAUX/matieres.log"
mkdir -p "$A/Config"
cat > "$A/Matieres.uproject" <<'FIN'
{ "FileVersion": 3, "EngineAssociation": "5.9", "Plugins": [ { "Name": "PythonScriptPlugin", "Enabled": true } ] }
FIN
[ -f "$A/Config/DefaultEngine.ini" ] || printf '[/Script/MacTargetPlatform.MacTargetSettings]\n-TargetedRHIs=SF_METAL_SM5\n+TargetedRHIs=SF_METAL_SM6\n' > "$A/Config/DefaultEngine.ini"
echo "matières en cours, quelques minutes la première fois (journal : $J)"
MSF_SEULS="$1" MSF_ART="$RACINE/Art" "$UE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$A/Matieres.uproject" -run=pythonscript -script="$RACINE/Scripts/creer_materiaux.py" \
  -unattended -nosplash -AllowCommandletRendering -stdout -FullStdOutLogOutput > "$J" 2>&1 || true
grep -E "MSF materiau|MSF image|LogPython: Error|RuntimeError|error X|[Ss]hader.*error|Failed to compile" "$J" | sed -E 's/^\[[^]]*\]\[[^]]*\]//' | cut -c1-240 | tail -40 || true
grep -q "Python script executed successfully" "$J" && [ -f "$A/Content/Materials/M_Ciel.uasset" ] || { echo "Les matières n'ont pas pu être créées : voir $J"; exit 1; }
for d in Materials Textures; do mkdir -p "$RACINE/Content/$d"; rsync -a "$A/Content/$d/" "$RACINE/Content/$d/"; done
echo "matières prêtes : $(ls "$RACINE/Content/Materials" | wc -l | tr -d ' ') matières, $(ls "$RACINE/Content/Textures" | wc -l | tr -d ' ') textures"
