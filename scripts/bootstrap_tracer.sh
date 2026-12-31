#!/usr/bin/env bash
# Construit .tools/bin/hd_trace, le programme de trace d'exécution : cœur de Mesen 2 (GPLv3), à une version figée,
# avec les points d'observation de tools/tracing/mesen_hook.patch. Environ 3 minutes sur 4 cœurs.
# Prérequis : git, cmake, ninja, clang++ ou g++ (C++17). Usage : scripts/bootstrap_tracer.sh [JOBS]
set -euo pipefail
MESEN_COMMIT=137ae7ce3bf3f539d007e2c4ef3cb3b6c97672a1   # Mesen 2.1.1
root="$(cd "$(dirname "$0")/.." && pwd)"
tools="$root/.tools"
src="$tools/src/mesen"
patch="$root/tools/tracing/mesen_hook.patch"
mkdir -p "$tools/src" "$tools/bin"

if [ "$(git -C "$src" rev-parse HEAD 2>/dev/null || true)" != "$MESEN_COMMIT" ]; then
  rm -rf "$src" && git init -q "$src"
  git -C "$src" fetch -q --depth 1 https://github.com/SourMesen/Mesen2.git "$MESEN_COMMIT"
  git -C "$src" checkout -q FETCH_HEAD
fi
# Le correctif est appliqué une seule fois ; toute autre modification des sources est refusée.
if ! git -C "$src" apply --reverse --check "$patch" 2>/dev/null; then
  git -C "$src" apply "$patch"
fi

compiler=()
if command -v clang++ >/dev/null; then compiler=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++); fi
log="$tools/hd_trace-build.log"
cmake -S "$root/tools/tracing" -B "$tools/src/mesen-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DMESEN_DIR="$src" "${compiler[@]}" > "$log"
cmake --build "$tools/src/mesen-build" --target hd_trace -j "${1:-$(nproc)}" >> "$log" 2>&1 || { tail -30 "$log"; exit 1; }
cp "$tools/src/mesen-build/hd_trace" "$tools/bin/hd_trace"
echo "Programme de trace prêt : $tools/bin/hd_trace"
