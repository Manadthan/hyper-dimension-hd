# Pipeline graphique

L'extraction des ressources commence en phase 3. Ce document décrit le chemin suivi par les données, relevé en phase 2.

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

## Images et animations

- Le script d'animation d'un état est donné par `$01:88DE` (jeu d'animations, puis état). Il enchaîne des couples
  durée et image, et des commandes : boucle, décalage, son, création d'un objet. `$01:85FD` l'interprète.
- Les 8 rectangles de collision d'une image sont lus dans `$2A:9AA5`, 32 octets par image, par la commande 10 du SA-1.
- Le point d'ancrage est la position du combattant, corrigée par `+$0E` et `+$10`.

## Effets par ligne

La NMI programme des HDMA. Ont été observés le défilement (`$210D`, `$210F`), le mode (`$2105`), les fenêtres
(`$2126`) et les plans actifs (`$212C`). La commande 14 du SA-1 calcule les fenêtres de deux rayons, décrits en
`$30BA` et `$30CA`.

Les ressources HD ne seront conçues qu'une fois les formats d'images et d'animations extraits et vérifiés.
