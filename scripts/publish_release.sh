#!/usr/bin/env bash
# Publie l'APK de la version écrite dans platform/android/app/build.gradle.kts, avec les notes de docs/versions.
# Lancé par .github/workflows/publier.yml, depuis l'onglet Actions de GitHub.
# L'application trouve alors cette version et propose de l'installer. Prérequis : scripts/build_android.sh, curl, et gh autorisé à écrire dans le dépôt.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=Manadthan/hyper-dimension-hd
version=$(sed -n 's/.*?: "\([0-9.]*\)"$/\1/p' platform/android/app/build.gradle.kts | head -1)
notes="docs/versions/$version.md"
apk=platform/android/app/build/outputs/apk/release/app-release.apk
[ -n "$version" ] && [ -z "$(git status --porcelain)" ] && [ -f "$notes" ] || { echo "version illisible ou sans notes, ou modifications non enregistrées" >&2; exit 1; }
git fetch -q origin main
[ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || { echo "ce commit n'est pas celui de main sur GitHub" >&2; exit 1; }
if gh api "repos/$repo/releases/tags/v$version" > /dev/null 2>&1; then
    echo "la version $version est déjà publiée : augmenter versionCode et la version dans platform/android/app/build.gradle.kts, et écrire ses notes" >&2
    exit 1
fi
scripts/build_android.sh release                   # toujours reconstruit, pour ARM64 seul
badging=$(.tools/android/build-tools/35.0.0/aapt dump badging "$apk" 2>/dev/null)
grep -q "versionName='$version'" <<< "$badging" && grep -q "native-code: 'arm64-v8a'" <<< "$badging" || { echo "APK inattendu" >&2; exit 1; }

# En brouillon jusqu'à ce que l'APK soit là : l'application ne doit pas voir une version incomplète.
id=$(gh api "repos/$repo/releases" -f tag_name="v$version" -f target_commitish="$(git rev-parse HEAD)" -f name="Version $version" \
    -f body="$(cat "$notes")" -F draft=true --jq .id)
curl -fsS -X POST -H "Authorization: Bearer ${GH_TOKEN:-$(gh auth token)}" -H "Content-Type: application/vnd.android.package-archive" \
    --data-binary @"$apk" "https://uploads.github.com/repos/$repo/releases/$id/assets?name=hyper-dimension-hd-$version.apk" > /dev/null
gh api -X PATCH "repos/$repo/releases/$id" -F draft=false --jq .html_url
