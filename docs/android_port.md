# Version Android

Mode Classic, premier jalon : installer, choisir sa ROM, jouer à la manette. `platform/android/` construit un APK pour ARM64, Android 8 ou plus récent,
visé d'abord sur la Retroid Pocket 6. L'APK ne contient rien du jeu et ne demande aucune autorisation, pas même le réseau.

## Construire

```bash
sudo apt install openjdk-21-jdk-headless unzip
scripts/bootstrap_android.sh --accepte-licence    # une fois : SDK et NDK dans .tools/android, environ 3 Go ; lire d'abord la licence de Google
scripts/build_android.sh                          # platform/android/app/build/outputs/apk/release/app-release.apk
```

`scripts/build_android.sh release -Pabi=x86_64` sert aux émulateurs. L'APK est signé par `essai.keystore`, **une clé d'essai dont le mot de passe est
public** : elle permet de mettre à jour une installation sans la défaire, et ne prouve pas d'où vient l'APK. Une clé privée la remplacera pour la version finale.

## Employer

1. Copier l'APK et la ROM sur la console, ouvrir l'APK, accepter l'installation depuis cette source.
2. « Choisir la ROM » : un `.sfc`, un `.smc` avec ou sans en-tête de copieur, ou un `.zip` qui la contient. Toute autre version du jeu est refusée.
3. « Jouer ». Le bouton retour d'Android met en pause et ouvre le menu : reprendre, image, volume, boutons, redémarrer, quitter.

| Manette d'origine | Manette Android |
|---|---|
| croix | croix ou stick gauche |
| Y, X, A, B | boutons de gauche, haut, droite, bas, selon leur place |
| L, R | L1 ou L2, R1 ou R2 |
| Start, Select | Start, Select |

Certaines consoles portables annoncent A et B, X et Y à l'envers : le réglage « Boutons » les échange. La première manette est au joueur 1, la deuxième au
joueur 2. Une manette qui n'a que « retour » pour Select le garde pour le jeu.

Le menu affiche les mesures des cinq dernières secondes de jeu : images par seconde, images répétées ou sautées, temps du moteur, coupures du son, écran, manettes.

## Construction interne

| Fichier | Rôle |
|---|---|
| `platform/sdl/` | fenêtre, rythme, son, manettes : commun avec la version de bureau |
| `platform/android/jni/main.c` | la partie ; reçoit les demandes du menu par la file d'événements de SDL, car il est dans un autre fil |
| `MainActivity.kt`, `GameActivity.kt` | accueil ; partie et menu |
| `RomImport.kt` | copie de la ROM, reconnue par le moteur lui-même (`engine_knows`), sans jamais remplacer une bonne ROM par une copie incomplète |
| `Settings.kt` | réglages gardés |

Ni `engine/` ni `decomp/` ne connaissent Android. SDL 3 passe par OpenGL ES et AAudio. Les classes Java de SDL viennent de `.tools/src/sdl`, dans la version de
sa partie en C. La ROM est copiée hors de ce qu'Android sauvegarde en ligne. Le rythme et l'image sont ceux de [desktop.md](desktop.md).

## Essais

Moteur ARM64, `scripts/check_arm64.sh` : les 22 parties de `verification.engine` rejouées par le moteur compilé par le NDK, sous qemu. 115 789 images et tout leur
son, identiques à ceux du PC bit à bit. C'est le moteur entier, sans la partie Android ni SDL.

Application, dans l'émulateur Android 13 x86-64 et avec une manette simulée par `uinput` : installation, ROM prise dans un ZIP avec en-tête de copieur, autre fichier
refusé, introduction et écran-titre, Start, menu de pause parcouru à la manette, forme de l'image, volume, redémarrage, passage par l'accueil d'Android, fin de partie et
partie suivante. Mémoire : 58 Mo. L'émulateur, sans accélération, fait 5 à 20 images par seconde : **il ne dit rien de la fluidité, du son ni du délai**.

APK : ni ROM ni morceau de ROM (75 261 blocs de 32 octets cherchés), aucune autorisation, bibliothèques alignées sur 16 Ko.

**Pas encore essayé sur un appareil réel**, donc pas sur la Retroid Pocket 6 : fluidité, son, délai, disposition de ses boutons, autonomie, manettes Bluetooth et USB. Un combat n'a
pas été joué dans l'application elle-même, seulement par le moteur ARM64.

## Limites

- Pas de commandes tactiles ni de choix libre des boutons ; pas de mode HD ; pas de sauvegarde (la cartouche n'en a pas).
- Au premier lancement, Android peut afficher un message sur le plein écran. Il prend les appuis tant qu'on ne l'a pas fermé.
- Maintenir la croix dans un menu fait défiler, comme partout dans Android.
