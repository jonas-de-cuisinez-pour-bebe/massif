# Réglages communs aux scripts de Massif (inclus par les autres, ne se lance pas seul).
RACINE="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UE="${UE:-/Users/Shared/Epic Games/UE_5.9}"                     # dossier d'Unreal Engine 5.9
DESTINATION="${DESTINATION:-$HOME/Applications}"                # où ranger Massif.app
JOURNAUX="$RACINE/Saved/journaux"; mkdir -p "$JOURNAUX"

exige_moteur() {
  if [ ! -f "$UE/Engine/Build/BatchFiles/RunUAT.sh" ]; then
    echo "Unreal Engine 5.9 introuvable dans « $UE »."
    echo "Installe-le avec l'Epic Games Launcher, ou indique son dossier : UE=\"/chemin/vers/UE_5.9\" $0"
    exit 1
  fi
  if ! xcrun metal --version > /dev/null 2>&1; then
    echo "Il manque la chaîne d'outils Metal de Xcode. Installe-la avec : xcodebuild -downloadComponent MetalToolchain"
    exit 1
  fi
}
