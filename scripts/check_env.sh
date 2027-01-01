#!/usr/bin/env bash
# État des outils du projet. Code de sortie 1 si un outil requis par la phase en cours manque.
set -uo pipefail
tools="$(cd "$(dirname "$0")/.." && pwd)/.tools"
missing=0
row() { # nom, commande, requis|facultatif|plus tard, usage
  local path version=""
  path="$(PATH="$tools/bin:$PATH" command -v "$2" 2>/dev/null || true)"
  if [ -n "$path" ]; then version="$("$path" --version 2>/dev/null | grep -oE '[0-9]+\.[0-9]+(\.[0-9]+)?' | head -1 || true)"; fi
  printf '%-10s %-11s %-10s %s\n' "$1" "$3" "${path:+présent}${path:-absent}" "${version:+v$version, }$4" | sed "s|présent$path|présent|"
  if [ -z "$path" ] && [ "$3" = requis ]; then missing=1; fi
}
row Python python3 requis "outils d'analyse"
row pytest pytest requis "tests"
row CMake cmake requis "construction"
row Ninja ninja requis "construction"
row "Comp. C" cc requis "code reconstruit"
row Git git requis "versionnement"
row asar asar facultatif "vérification binaire (scripts/bootstrap_tools.sh)"
row ca65 ca65 facultatif "2e assembleur de contrôle (paquet cc65)"
row hd_trace hd_trace facultatif "traces d'exécution (scripts/bootstrap_tracer.sh)"
if [ -d "$tools/sdl" ] || pkg-config --atleast-version=3.4 sdl3 2>/dev/null; then sdl=présent; else sdl=absent; fi
printf '%-10s %-11s %-10s %s\n' "SDL 3.4" facultatif "$sdl" "version jouable (scripts/bootstrap_sdl.sh)"
row Ghidra ghidraRun facultatif "exploration manuelle"
row adb adb "plus tard" "Android, phase 8"
row Gradle gradle "plus tard" "Android, phase 8"
exit "$missing"
