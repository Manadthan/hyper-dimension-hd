#!/usr/bin/env bash
# Essaie ce qui peut l'être sans appareil, puis construit l'APK : scripts/build_android.sh [release|debug] [options de Gradle]. Prérequis : scripts/bootstrap_android.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
kind="${1:-release}"
shift || true
export ANDROID_HOME="$root/.tools/android"
gradle=$(command -v gradle || ls -d "$root"/.tools/gradle-*/bin/gradle | tail -1)
"$gradle" -q -p "$root/platform/android" "$@" "test${kind^}UnitTest" "assemble${kind^}"
apk="$root/platform/android/app/build/outputs/apk/$kind/app-$kind.apk"
echo "$apk ($(du -h "$apk" | cut -f1))"
