# Version de bureau

`build/hyper_dimension`, essayée sous Linux (X11). Elle entoure le moteur d'une fenêtre, d'une sortie audio et de commandes, avec SDL 3.4. Le rythme, le son et les
manettes sont dans `platform/sdl`, communs avec [Android](android_port.md). SDL n'est pas dans
Ubuntu 24.04 : `scripts/bootstrap_sdl.sh` la construit dans `.tools/sdl`. Sans SDL, le reste du projet se compile et se teste comme avant.

## Lancer

`hyper_dimension [ROM] [--reglages FICHIER] [--graphismes classic|hd|hd_carre] [--paquet FICHIER] [--images N] [--mesures]`

La ROM est, dans l'ordre : l'argument, la ligne `rom` des réglages, la variable `HDHD_ROM`. Un en-tête de copieur de 512 octets est accepté ; toute autre
version du jeu est refusée. `--images` et `--mesures` servent aux essais : s'arrêter après N images, écrire le rythme tenu.

| Touche | Effet |
|---|---|
| `F11`, `Alt+Entrée` | plein écran ; `Échap` en sort |
| `F8` | proportions d'un téléviseur, ou points carrés |
| `F6` | 4/3, ou 16/9 en combat (mode HD) |
| `F7` | Classic, HD, HD sans lissage ([hd_mode.md](hd_mode.md)) |
| `P`, `Pause` | pause |
| `Ctrl+R` | redémarrer la console |
| `Ctrl+Q` | quitter |

## Commandes

| Manette d'origine | Joueur 1, clavier QWERTY | AZERTY | Joueur 2 | Manette |
|---|---|---|---|---|
| croix | flèches | flèches | `I` `K` `J` `L` | croix ou stick gauche |
| Y, X, A, B | `A` `W` `D` `S` | `Q` `Z` `D` `S` | pavé 4 8 6 2 | gauche, haut, droite, bas |
| L, R | `Q` `E` | `A` `E` | pavé 7 9 | épaules ou gâchettes |
| Start, Select | Entrée, Retour arrière | idem | pavé Entrée, 0 | start, back |

Les boutons vont par leur place, pas par leur nom. La première manette branchée est au joueur 1, la deuxième au joueur 2 ; on peut les brancher en
cours de partie. Clavier et manette marchent ensemble. Un appui plus court qu'une image n'est pas perdu. Gauche et droite ensemble s'annulent, comme
haut et bas : la croix de la console ne le permet pas, et le jeu n'est pas prévu pour.

## Réglages

Le fichier `reglages.txt` est créé au premier lancement ; son chemin est écrit dans la console (d'ordinaire `~/.local/share/hyper-dimension-hd/`). Le programme
ne le récrit jamais. Il règle la ROM, l'image, les graphismes, le 16/9 (`large = oui`), les [transformations](transformations.md) (`transformations = non` pour les couper) et le fichier d'images HD, le plein écran, la synchronisation, le volume et toutes les commandes. Une ligne fausse est
signalée et ignorée. La cartouche ne sauvegarde rien : le jeu oublie ses options à l'arrêt, comme l'original.

## Image

L'image entière de la console, 256 × 224, sans rien couper ni étirer pour remplir l'écran ; le reste est noir. Par défaut, chaque point est un peu plus
large que haut, 8 pour 7 : c'est la forme qu'il avait sur un téléviseur. `F8` donne des points carrés, agrandis un nombre entier de fois.

## Rythme et son

La console fait 60,099 images par seconde, les écrans 60 ou 59,94. `pace.c` suit l'écran quand il est assez proche, en changeant la vitesse de **0,4 % au plus** :
chaque image est alors montrée une fois. Sinon il garde la vitesse de la console ; des images sont répétées ou sautées. `synchro = non` garde toujours
la vitesse exacte. C'est un écart volontaire avec l'original, le seul de cette couche avec celui du son : pour que la carte son ne manque de rien et ne
prenne pas de retard, `speaker.c` joue jusqu'à 0,5 % plus vite ou plus lentement, soit moins d'un dixième de demi-ton. La réserve de son
est d'environ 25 ms, plus un paquet de la carte.

## Essais

- `tests/platform/desktop_unit.c`, sans ROM ni écran : rythme simulé devant des écrans de 50 à 144 Hz, trois manettes virtuelles, réglages relus et faux.
- `tests/regression/test_desktop.py` : le programme entier, 750 images en temps réel, son écrit dans un fichier et comparé à celui du moteur par son
  niveau tous les centièmes de seconde.
- À la main, une fois : un combat à deux joueurs, du titre aux premiers coups, tapé sur un clavier simulé dans une fenêtre X11.

Pas encore essayé : une vraie carte son, une vraie manette, un vrai écran, Wayland, Windows, macOS. Le délai entre un appui et l'image n'est pas mesuré.
