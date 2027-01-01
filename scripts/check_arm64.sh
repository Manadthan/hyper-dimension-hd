#!/usr/bin/env bash
# Compare le moteur compilé pour ARM64 par le NDK à celui de build/ : scripts/check_arm64.sh [partie…]. Sortie 1 au premier écart.
# Chaque partie connue de verification.engine : empreinte de toutes les images, et son entier. Écrit dans build/arm64. Prérequis : ROM, scripts/bootstrap_android.sh, qemu-user-static.
set -euo pipefail
cd "$(dirname "$0")/.."
rom="${HDHD_ROM:-$(ls rom/*.sfc | head -1)}"
if [ "${1:-}" = --une ]; then
    play="reports/engine/$2"
    last=$(awk '$1 == "t" { n = $2 } END { print n }' "$play/play.txt")
    for kind in pc arm64; do
        out="build/arm64/$2/$kind"
        mkdir -p "$out"
        check=(build/engine_check)
        [ $kind = arm64 ] && check=(qemu-aarch64-static build/arm64/engine_check)
        ENGINE_SOUND="$out" "${check[@]}" run "$rom" "$play/pads.txt" "$last" > "$out/images.txt"
    done
    diff -rq "build/arm64/$2/pc" "build/arm64/$2/arm64" || { echo "$2 : DIFFÉRENT"; exit 1; }
    echo "$2 : identique, $(wc -l < "$out/images.txt") images, $(stat -c %s "$out/moteur_son.bin") octets de son"
    exit
fi
mkdir -p build/arm64
ndk=$(ls -d .tools/android/ndk/*/toolchains/llvm/prebuilt/linux-x86_64/bin | tail -1)
"$ndk/aarch64-linux-android28-clang" -static -O3 -DNDEBUG -std=c11 -w $(find decomp engine tools/verification -type d | sed 's/^/-I/') \
    tools/verification/engine_check.c tools/verification/player.c $(find decomp engine -name '*.c') -lm -o build/arm64/engine_check
if [ $# -gt 0 ]; then printf '%s\n' "$@"; else ls reports/engine; fi | xargs -P"$(nproc)" -n1 "$0" --une
