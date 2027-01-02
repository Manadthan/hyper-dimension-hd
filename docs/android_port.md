# Version Android

Installer, choisir sa ROM, jouer à la manette ou au doigt, mettre à jour. `platform/android/` construit un APK pour ARM64, Android 8 ou plus récent,
visé d'abord sur la Retroid Pocket 6. L'APK ne contient rien de la ROM. Le jeu se passe de réseau ; seule la mise à jour s'en sert.

## Construire

```bash
sudo apt install openjdk-21-jdk-headless unzip
scripts/bootstrap_android.sh --accepte-licence    # une fois : SDK et NDK dans .tools/android, environ 3 Go ; lire d'abord la licence de Google
scripts/build_android.sh                          # platform/android/app/build/outputs/apk/release/app-release.apk
```

`scripts/build_android.sh release -Pabi=x86_64` sert aux émulateurs. L'APK est signé par `essai.keystore`, **une clé d'essai dont le mot de passe est
public** : elle permet de mettre à jour une installation sans la défaire, et ne prouve pas d'où vient l'APK. Une clé privée la remplacera pour la version finale.

## Employer

1. Ouvrir la [dernière version](https://github.com/Manadthan/hyper-dimension-hd/releases/latest) dans le navigateur de la console, prendre l'APK, accepter l'installation depuis cette source.
2. « Choisir la ROM » : un `.sfc`, un `.smc` avec ou sans en-tête de copieur, ou un `.zip` qui la contient. Toute autre version du jeu est refusée.
3. « Jouer ». Le bouton retour d'Android met en pause et ouvre le menu : reprendre, image, volume, boutons, redémarrer, quitter.

| Manette d'origine | Manette Android |
|---|---|
| croix | croix ou stick gauche |
| Y, X, A, B | boutons de gauche, haut, droite, bas, selon leur place |
| L, R | L1 ou L2, R1 ou R2 ; une gâchette agit à partir de la moitié de sa course |
| Start, Select | Start, Select |

**Choisir les boutons** : menu de la partie, « Choisir les boutons… », toucher une commande, puis appuyer sur le bouton voulu. Un bouton déjà pris est échangé ; une gâchette
s'ajoute au bouton de la commande. La croix ne se choisit pas. Un choix vaut pour les deux joueurs. Une ligne échange d'un coup A et B, X et Y, que certaines consoles annoncent à l'envers.

**Commandes tactiles** : sans manette (par défaut), toujours, ou jamais. Un doigt posé entre deux boutons appuie sur les deux ; un doigt posé sur la croix peut glisser
au-delà sans la lâcher. « ≡ » ouvre le menu. Pas de réglage de leur taille ni de leur place.

La première manette est au joueur 1, la deuxième au
joueur 2. Une manette qui n'a que « retour » pour Select le garde pour le jeu.

**Graphismes** : Classic (par défaut), HD ou HD sans lissage, à l'accueil ou pendant la partie. Le mode HD demande environ quatre fois plus de calcul, partagé entre quatre cœurs.

**Format** : 4/3 (par défaut) ou 16/9 en combat, en mode HD seulement ([hd_mode.md](hd_mode.md#le-169)).

**Transformations** : oui (par défaut) ou non, en mode HD seulement ; tenir L et R ensemble ([transformations.md](transformations.md)).

Le menu affiche les mesures des cinq dernières secondes de jeu : images par seconde, images répétées ou sautées, temps du moteur, coupures du son, écran, manettes.

## Mises à jour

À l'ouverture, l'accueil demande à GitHub la dernière version publiée, sans rien envoyer d'autre que cette demande. S'il y en a une plus récente, un bouton propose de l'installer.
L'application télécharge l'APK, compare son empreinte SHA-256 à celle que donne GitHub, puis Android demande confirmation. La première fois, Android fait aussi autoriser
l'installation par cette application. La ROM et les réglages restent. Sans réseau, rien ne change pour le jeu.

Publier : augmenter `versionCode` et la version dans `app/build.gradle.kts`, écrire `docs/versions/<version>.md`, pousser sur `main`, puis lancer à la main l'action
« [Publier la version Android](https://github.com/Manadthan/hyper-dimension-hd/actions/workflows/publier.yml) » (Run workflow). Elle construit l'APK et le publie.

La clé d'essai étant publique, n'importe qui peut signer un APK qu'Android acceptera comme mise à jour : **n'installez que ce qui vient de ce dépôt.** Passer à une clé privée
demandera de désinstaller une fois l'application, donc de choisir à nouveau la ROM.

## Construction interne

| Fichier | Rôle |
|---|---|
| `platform/sdl/` | fenêtre, rythme, son, manettes : commun avec la version de bureau |
| `platform/android/jni/main.c` | la partie ; reçoit les demandes du menu par la file d'événements de SDL, car il est dans un autre fil |
| `MainActivity.kt`, `GameActivity.kt` | accueil ; partie et menu |
| `PadDialog.kt`, `ButtonsDialog.kt` | fenêtres du menu, où SDL continue de recevoir la manette ; choix des boutons, fait par `controls_assign` |
| `TouchLayout.kt`, `TouchView.kt` | place des commandes tactiles et ce que touche un doigt, sans rien d'Android ; leur dessin |
| `Release.kt`, `Updater.kt` | lecture des versions de GitHub ; téléchargement, vérification, installation |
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

APK : ni ROM ni morceau de ROM (75 261 blocs de 32 octets cherchés), pas d'accès aux fichiers, bibliothèques alignées sur 16 Ko.

Version 0.2, même émulateur : choix des boutons avec une gâchette progressive, une gâchette qui n'est qu'un bouton, et un échange ; reprise du réglage de la version 0.1 ; Start
touché à l'écran ; commandes tactiles cachées à l'arrivée d'une manette et rendues à son départ ; mise à jour complète depuis un serveur local, et refus d'un téléchargement
dont l'empreinte est fausse. Sans appareil : `desktop_unit` (choix, gâchettes, tactile) et huit tests Kotlin (place des commandes sur quatre écrans, directions, versions).

Version 0.3, même émulateur : installée par-dessus la 0.2, ROM et réglages gardés ; Classic au départ ; HD choisi à l'accueil puis pendant la pause, image HD vue en jeu, choix
retenu après fermeture. Le mode HD y fait moins d'une image par seconde : ses calculs vectoriels, trois fois plus rapides sur un vrai processeur, y sont imités un par un. Moteur
ARM64 : quatre parties en Classic et quatre images HD identiques à celles du PC.

Version 0.5, même émulateur : installée par-dessus la précédente, ROM gardée, partie Classic lancée, paquet de dessins lu dans l'APK sans refus. Le mode HD n'y a pas été regardé, l'émulateur étant trop
lent ce jour-là. Le code ARM64, lancé par `qemu-aarch64-static`, rend trois images HD avec les dessins de Goku identiques à celles du PC.

Version 0.6 : APK construit, tests Kotlin passés ; pas lancée dans l'émulateur. Le code ARM64, sous qemu, rend trois parties en Classic et trois images HD en 16/9 identiques à celles du PC.

Version 0.7 : APK construit avec 27 images de Goku (24 dessins, 3 copies), tests Kotlin passés ; pas lancée dans l'émulateur. Sous qemu, une partie en Classic et deux images en 16/9 avec tous les dessins du paquet témoin, décors compris, identiques à celles du PC.

Version 0.9 : APK construit, tests Kotlin passés ; pas lancée dans l'émulateur.

Version 0.8 : APK construit, tests Kotlin passés ; pas lancée dans l'émulateur. Sous qemu, une partie en Classic et deux images en 16/9, Goku normal et transformé, identiques à celles du PC.

Retroid Pocket 6, version 0.1 : « le jeu fonctionne bien », d'après l'auteur du projet. Version 0.3, mode HD, menu de la partie : 60,11 images par
seconde, 3 répétées, 5 sautées, moteur 12,54 ms par image et 14,30 au plus, aucune coupure du son, écran 1920 × 1080 à 60 Hz.

**Pas encore essayé sur un appareil réel** : les dessins HD (version 0.5), le 16/9 (version 0.6), les dessins de décors et d'effets (version 0.7), les transformations (version 0.8), ce qu'ajoutent les versions 0.2 et 0.3, surtout le dessin HD partagé entre quatre cœurs (version 0.4), plusieurs doigts à la fois, les manettes Bluetooth et USB, l'autonomie.

## Limites

- Mode HD sans dessins : l'agrandissement provisoire de [hd_mode.md](hd_mode.md). Pas de sauvegarde (la cartouche n'en a pas).
- Au premier lancement, Android peut afficher un message sur le plein écran. Il prend les appuis tant qu'on ne l'a pas fermé.
- Maintenir la croix dans un menu fait défiler, comme partout dans Android.
