#!/usr/bin/env bash
# Essaie ce qui peut l'être sans appareil, puis construit l'APK : scripts/build_android.sh [release|debug] [options de Gradle]. Prérequis : scripts/bootstrap_android.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
kind="${1:-release}"
shift || true
export ANDROID_HOME="$root/.tools/android" ANDROID_SDK_ROOT="$root/.tools/android"
# Toujours le Gradle du projet : celui de la machine peut être trop récent pour le greffon Android (9.6 l'est).
gradle="$root/.tools/gradle-8.14.3/bin/gradle"
[ -x "$gradle" ] || { echo "Gradle manque : lancez scripts/bootstrap_android.sh" >&2; exit 1; }
"$gradle" -q -p "$root/platform/android" "$@" "test${kind^}UnitTest" "assemble${kind^}"
apk="$root/platform/android/app/build/outputs/apk/$kind/app-$kind.apk"
echo "$apk ($(du -h "$apk" | cut -f1))"
