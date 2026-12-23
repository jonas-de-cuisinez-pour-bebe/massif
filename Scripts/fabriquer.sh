#!/bin/bash
# Tout, depuis une copie neuve du dépôt : textures, matières, puis application dans ~/Applications.
set -e
D="$(cd "$(dirname "$0")" && pwd)"
"$D/textures.sh"
"$D/matieres.sh"
"$D/application.sh"
