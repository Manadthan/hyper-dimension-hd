#!/usr/bin/env bash
# Construit dans .tools/ les outils externes de vérification, à des versions figées :
#   - asar (assembleur 65C816 qui gère le SA-1) ;
#   - les ROM de test SA-1 libres d'Absindx (licence Boost), avec leurs symboles.
# Prérequis : git, cmake, ninja, un compilateur C++. Facultatif : ca65 (paquet Ubuntu cc65).
set -euo pipefail
ASAR_COMMIT=5fd539cd510e4a26afef66fc14e35ca6d8ff0497
TESTROMS_COMMIT=e824a9dda6ab3baf09c5390f36712537aa57ca63
tools="$(cd "$(dirname "$0")/.." && pwd)/.tools"
mkdir -p "$tools/src" "$tools/bin" "$tools/testroms"

fetch() { # dossier url commit
  if [ "$(git -C "$1" rev-parse HEAD 2>/dev/null || true)" = "$3" ]; then return; fi
  rm -rf "$1" && git init -q "$1"
  git -C "$1" fetch -q --depth 1 "$2" "$3"
  git -C "$1" checkout -q FETCH_HEAD
}
fetch "$tools/src/asar" https://github.com/RPGHacker/asar.git "$ASAR_COMMIT" &
asar_job=$!
fetch "$tools/src/testroms" https://github.com/absindx/SNES-TestRoms.git "$TESTROMS_COMMIT" &
testroms_job=$!
wait "$asar_job"
wait "$testroms_job"

cmake -S "$tools/src/asar/src" -B "$tools/src/asar-build" -G Ninja -DCMAKE_BUILD_TYPE=Release > "$tools/asar-build.log"
cmake --build "$tools/src/asar-build" --target asar-standalone >> "$tools/asar-build.log" 2>&1 || { tail -20 "$tools/asar-build.log"; exit 1; }
cp "$tools/src/asar-build/asar/bin/asar" "$tools/bin/asar"

for name in SA1BackupUtility SA1OpenbusUtility SA1RamProtectionTest SA1ReadRegisterDumpUtility SA1RebootTest; do
  rm -f "$tools/testroms/$name.sfc"
  (cd "$tools/src/testroms/$name" && "$tools/bin/asar" --symbols=wla --symbols-path="$tools/testroms/$name.sym" \
     Main.asm "$tools/testroms/$name.sfc" > "$tools/testroms/$name.log" 2>&1) || { cat "$tools/testroms/$name.log"; exit 1; }
done
echo "Outils prêts dans $tools"
