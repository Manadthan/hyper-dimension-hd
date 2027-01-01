#!/usr/bin/env bash
# Construit SDL3 (licence zlib) dans .tools/sdl, à une version figée : Ubuntu 24.04 ne la fournit pas. Inutile si votre système a SDL 3.4 ou plus.
# Prérequis, pour la fenêtre (X11 et Wayland), le son et les manettes :
#   sudo apt install libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev libxss-dev libxtst-dev libxfixes-dev libwayland-dev \
#     libxkbcommon-dev libegl-dev libgles-dev libgl-dev libasound2-dev libpulse-dev libudev-dev libdbus-1-dev
# Avec --sources, les télécharge seulement : c'est l'APK qui les compile.
set -euo pipefail
COMMIT=4efb4a0d95e8187a77f2574d197e6843e483c5bf    # release-3.4.22
tools="$(cd "$(dirname "$0")/.." && pwd)/.tools"
src="$tools/src/sdl"
log="$tools/sdl-build.log"
mkdir -p "$src"
if [ "$(git -C "$src" rev-parse --verify -q HEAD || true)" != "$COMMIT" ]; then
  git init -q "$src"
  git -C "$src" fetch -q --depth 1 https://github.com/libsdl-org/SDL.git "$COMMIT"
  git -C "$src" checkout -q FETCH_HEAD
fi
if [ "${1:-}" = --sources ]; then exit; fi
cmake -S "$src" -B "$tools/src/sdl-build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$tools/sdl" \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF "$@" > "$log" 2>&1 || { tail -20 "$log"; exit 1; }
cmake --build "$tools/src/sdl-build" --target install >> "$log" 2>&1 || { tail -20 "$log"; exit 1; }
echo "SDL3 prêt dans $tools/sdl : relancez cmake -S . -B build"
