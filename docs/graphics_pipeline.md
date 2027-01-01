# Pipeline graphique

Chemin suivi par les images, de la ROM à l'écran. Les fichiers extraits sont décrits dans
[asset_formats.md](asset_formats.md), et le mode HD dans [hd_mode.md](hd_mode.md). **E** : vérifié à l'exécution. **C** : lu dans le code.

## De la ROM à l'écran

| Donnée | Table | Chemin |
|---|---|---|
| Image de combattant | `$08:8000`, 11 octets par ressource | commande 13 du SA-1 → BW-RAM → DMA vers la VRAM `$6000` (joueur 1) ou `$7000` (joueur 2) |
| Décors et interface | `$08:8000` | copie ou LZSS (`$00:D7C8`) vers `$7E:8000` → DMA |
| Palettes | `$09:8000`, 5 octets par entrée | copie ou LZSS vers le tampon `$0100` → CGRAM pendant la NMI |
| Sprites | pièces listées par image (`+$19` et `+$1C` du combattant) | commandes 3, 5 et 15 → `$33C0`-`$35DF` en I-RAM → OAM pendant la NMI |

Une taille nulle dans les tables `$08:8000` et `$09:8000` signifie « compressé en LZSS ».

Vérifié : 1 952 images de combattants décompressées par `tools/snes/compression.py` sont identiques à celles que le
jeu place en mémoire ; 5 ressources LZSS ont été retrouvées intactes en WRAM ou en VRAM.

## Formats de compression

Tous commencent par la taille décompressée sur 16 bits.

| Format | Utilisation | Codage |
|---|---|---|
| LZSS | `$00:D7C8`, commande 7 | un octet de drapeaux pour 8 éléments (1 = octet brut) ; copie = longueur − 3 sur 4 bits, distance sur 12 bits |
| LZ16 | commande 13 | mots de 16 bits : suite brute, répétition ou copie |
| RLE16 | commande 11, jamais appelée | suite brute ou répétition d'un mot |

## Combattants

- **Image** : une liste de morceaux de 8 ou 16 pixels (`$09:87D2`, 4 octets par morceau : X, Y, tuile et attributs ; fin
  `$80`) et une ressource graphique (`$09:87F0`). Le premier morceau est devant. (E)
- **Animations** : `$01:88DE`, 256 états par personnage. `$01:85FD` relit le script depuis le début à chaque trame et cherche
  la commande qui correspond au temps écoulé. Les 2 560 scripts se lisent en entier et ne citent que des images
  existantes. (E pour les images affichées)
- **Rectangles** : `$2A:9AA5`, 32 octets signés par image, pour 2 × corps, attaque, garde et touchable ; `$80` = absent. Ils
  partent de l'ancre et ne dépendent pas de la taille du dessin. Quelques images
  n'ont pas de rectangles à elles : Goku 193, Gohan 196, Freezer 215 et 216. Le jeu lit alors le début de la table du
  personnage suivant. (C)
- **Palette** : `64 + 16 × personnage + variante`, la variante venant du décor (`$01:8304` : 0, 2, 4 ou 6). Le joueur 2 prend
  la suivante quand les deux seraient identiques. (E)
- **Ombre** (SA-1, `$00:8212`) : un bit par image (`$00:82F6`) dit si elle existe ; sa taille, parmi 4 (`$09:B26E`), dépend de la
  hauteur. (C)

## Objets

`$09:B258` donne 11 genres : un par personnage et un commun. Un genre contient des suites, une suite des images, faites
de morceaux comme celles des combattants. Un objet ne connaît que des numéros de tuiles ; le dessin dépend de ce
que le jeu a chargé avant : graphismes du personnage (`$01:848B`), complément d'une technique (`$01:84B3`), effets communs, ou
image du combattant. Ces liens ont été établis en rattachant chaque chargement aux états qui l'exécutent.

10 suites n'ont aucun sprite : la plupart accompagnent un effet de fenêtre (hypothèse pour celles jamais vues).

## Décors et écrans

- Un décor (`$00:BBE0`, 9 octets) donne ses tuiles, sa palette, sa carte, le mode vidéo et la routine d'animation. Mode 1
  ou 2 : deux plans. Mode 7 (décors 6, 7 et 8) : un plan et un sol de 64 × 64 tuiles. (E, 18 décors sur 18)
- Les écrans hors combat sont des cartes et des planches LZSS, chargées par la banque `$02`. 15 plans sur 21 ont été vus et
  comparés ; les 6 autres sont composés d'après le code seul.
- Certaines couleurs viennent d'un fondu calculé par le code (`$02:93B4`) : l'extraction garde le dernier palier.

## Textes

122 messages (`$06:8386`), en numéros de glyphes de 16 × 16 pixels. La ROM ne contient aucune table vers Unicode : les
messages sont rendus en images. Une transcription devra être faite à la main.

## Contrôles

| Contrôle | Résultat |
|---|---|
| Écrans redessinés depuis la mémoire (`tools/tracing/ppu.py`) contre captures | 113 identiques au pixel près sur 113 ; 32 autres refusés (fondu, écran éteint, second écran, mosaïque) |
| Tuiles et sprites des combattants contre VRAM et OAM | 126 sur 132 ; les 6 autres sont des chargements ou des trames où le jeu a deux trames de retard, justes une fois ce retard compté |
| Objets affichés contre VRAM et couleurs | 27 sur 27 |
| Décors contre VRAM, case par case | 18 décors sur 18 |

Une partie de ces contrôles est rejouée à chaque fois par `tests/regression/test_rendering.py`.

## Effets par ligne

La NMI programme des HDMA. Ont été observés le défilement (`$210D`, `$210F`), le mode (`$2105`), les fenêtres
(`$2126`) et les plans actifs (`$212C`). La commande 14 du SA-1 calcule les fenêtres de deux rayons, décrits en
`$30BA` et `$30CA`.

## Limites

- Palettes animées pendant certaines techniques : la première seulement est utilisée pour dessiner l'objet.
- Sprites composés des menus et de l'introduction (`$06:D5DE`, `$02:BA40`, `$00:9B0F`) : leurs tuiles sont extraites, pas
  leur assemblage.
- Texte du générique (`$06:BDC4`) et de l'introduction (`$06:D800`) : non décodé.
- Rayons : dessinés par des fenêtres, sans image ; leur forme vient du code (`$2A:A36D`).
