#!/usr/bin/env bash
# Télécharge dans .tools ce qu'il faut pour construire l'APK : SDK et NDK Android, Gradle, sources de SDL3 (les mêmes que pour le bureau).
# Prérequis : Java 17 ou plus, unzip, curl, git. Environ 3 Go, 9 avec l'émulateur. Le SDK et le NDK sont à Google : sa licence
# (https://developer.android.com/studio/terms) doit être acceptée. Lancez  scripts/bootstrap_android.sh --accepte-licence
# Ajoutez --emulateur pour l'image système des essais sans appareil.
set -euo pipefail
TOOLS_ZIP=commandlinetools-linux-17093898_latest.zip
TOOLS_SHA1=004febf4fc1c08a429c3a8bb9811ce5b48c69652
GRADLE=8.14.3                                      # la même dans build_android.sh
GRADLE_SHA256=bd71102213493060956ec229d946beee57158dbd89d0e62b91bca0fa2c5f3531
root="$(cd "$(dirname "$0")/.." && pwd)"
tools="$root/.tools"
sdk="$tools/android"
packages=("platform-tools" "platforms;android-35" "build-tools;35.0.0" "ndk;28.2.13676358" "cmake;3.31.6")
accepted=
for option in "$@"; do
  case "$option" in
    --accepte-licence) accepted=1 ;;
    --emulateur) packages+=("emulator" "system-images;android-33;default;x86_64") ;;
    *) echo "option inconnue : $option" >&2; exit 2 ;;
  esac
done
mkdir -p "$sdk"
manager="$sdk/cmdline-tools/latest/bin/sdkmanager"
if [ ! -x "$manager" ]; then
  curl -sfL -o "$sdk/$TOOLS_ZIP" "https://dl.google.com/android/repository/$TOOLS_ZIP"
  echo "$TOOLS_SHA1  $sdk/$TOOLS_ZIP" | sha1sum -c --quiet
  unzip -q "$sdk/$TOOLS_ZIP" -d "$sdk/cmdline-tools"
  mv "$sdk/cmdline-tools/cmdline-tools" "$sdk/cmdline-tools/latest"
fi
if [ -n "$accepted" ]; then
  (yes || true) | "$manager" --sdk_root="$sdk" --licenses > /dev/null
fi
"$manager" --sdk_root="$sdk" --install "${packages[@]}" > "$tools/android-install.log" < /dev/null || { tail -5 "$tools/android-install.log"; exit 1; }
if [ ! -x "$tools/gradle-$GRADLE/bin/gradle" ]; then
  curl -sfL -o "$tools/gradle.zip" "https://services.gradle.org/distributions/gradle-$GRADLE-bin.zip"
  echo "$GRADLE_SHA256  $tools/gradle.zip" | sha256sum -c --quiet
  unzip -q "$tools/gradle.zip" -d "$tools"
fi
"$root/scripts/bootstrap_sdl.sh" --sources
echo "Prêt : scripts/build_android.sh"
