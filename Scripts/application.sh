#!/bin/bash
# Fabrique l'application autonome et la range dans ~/Applications.
#   Scripts/application.sh          complète
#   Scripts/application.sh -code    plus rapide : seul le C++ ou la configuration a changé
# Un dossier synchronisé avec iCloud pose des étiquettes incompatibles avec la signature : on fabrique donc dans un dossier local.
set -e
. "$(dirname "$0")/commun.sh"
exige_moteur
[ -f "$RACINE/Content/Materials/M_Sol.uasset" ] || { echo "Il manque les matières : lance d'abord Scripts/textures.sh puis Scripts/matieres.sh"; exit 1; }
if pgrep -f "$DESTINATION/Massif.app/Contents/MacOS" > /dev/null; then echo "Massif est ouvert : quitte-le d'abord (Cmd + Q)."; exit 1; fi
F="${FABRICATION:-$HOME/Library/Caches/Massif-fabrication}"; J="$JOURNAUX/application.log"
C="-cook"; [ "$1" = "-code" ] && C="-skipcook"
mkdir -p "$F" "$DESTINATION"
rsync -a --delete --exclude .DS_Store "$RACINE/Massif.uproject" "$RACINE/Config" "$RACINE/Content" "$RACINE/Source" "$RACINE/Build" "$F/"
xattr -cr "$F/Build" "$F/Content" "$F/Config" "$F/Source" "$F/Massif.uproject" 2> /dev/null || true
echo "fabrication en cours, quelques minutes (journal : $J)"
"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$F/Massif.uproject" -noP4 -platform=Mac -clientconfig=Shipping -build $C -stage -pak -iostore -compressed \
  -nodebuginfo -package -archive -archivedirectory="$F/Sortie" -unattended -utf8output > "$J" 2>&1 \
  || { grep -E "error:|ERROR" "$J" | sort -u | cut -c1-260 | head -20; echo "La fabrication a échoué : voir $J"; exit 1; }
A="$(find "$F/Sortie" -maxdepth 3 -name '*.app' | head -1)"; [ -n "$A" ] || { echo "application introuvable dans $F/Sortie"; exit 1; }
ditto "$A" "$DESTINATION/Massif.app"
# macOS rattache l'autorisation Bluetooth à la signature. On la fonde sur l'identifiant du jeu : l'accord donné une fois survit aux fabrications suivantes.
codesign --force --sign - --identifier jeu.massif.ile --preserve-metadata=entitlements,flags -r='designated => identifier "jeu.massif.ile"' "$DESTINATION/Massif.app" 2> /dev/null
codesign --verify --deep "$DESTINATION/Massif.app"
echo "application prête : $DESTINATION/Massif.app ($(du -sh "$DESTINATION/Massif.app" | cut -f1 | tr -d ' '))"
