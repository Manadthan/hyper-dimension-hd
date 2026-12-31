# Carte mémoire

La carte complète de la ROM est générée localement dans `reports/memory_map.md`. Ce document décrit le matériel et
ce qui a été établi à la main.

## Cartouche

Lu dans l'en-tête et recoupé avec le comportement du code :

- 24 Mbit (3 145 728 octets), en-tête interne à l'offset `0x7FB0`, mode `$23` (SA-1).
- Puces `$34` : ROM, SA-1 et 8 Kio de RAM **sans pile**. La cartouche ne peut donc rien conserver à l'arrêt :
  les sauvegardes du futur portage seront un ajout, pas une reconstruction.
- Le S-CPU écrit `$80 $81 $82 $83` dans `$2220-$2223` : le mapping obtenu est identique à celui de la mise sous
  tension, et linéaire. Il n'y a pas de changement de banque ROM en cours de jeu dans le code suivi.
- Les 8 Mbit manquants au-delà de 24 Mbit (`$F0-$FF`) sont un miroir de `$E0-$EF`.

## Espace d'adressage

| Adresses | Banques | S-CPU | SA-1 |
|---|---|---|---|
| `$0000-$07FF` | `$00-3F`, `$80-BF` | WRAM | I-RAM |
| `$0800-$1FFF` | idem | WRAM | rien |
| `$2100-$21FF`, `$4000-$43FF` | idem | registres PPU, APU, CPU, DMA | rien |
| `$2200-$23FF` | idem | registres SA-1 | registres SA-1 |
| `$3000-$37FF` | idem | I-RAM | I-RAM |
| `$6000-$7FFF` | idem | fenêtre BW-RAM (`$2224`) | fenêtre BW-RAM (`$2225`) |
| `$8000-$FFFF` | idem | ROM | ROM |
| `$0000-$FFFF` | `$40-4F` | BW-RAM | BW-RAM |
| `$0000-$FFFF` | `$60-6F` | rien | BW-RAM en mode bitmap |
| `$0000-$FFFF` | `$7E-7F` | WRAM | rien |
| `$0000-$FFFF` | `$C0-FF` | ROM linéaire | ROM linéaire |

Sources recoupées : ares (`sfc/coprocessor/sa1`), snes9x (`Map_SA1LoROMMap`), asar (`sa1rom`) et
[wiki.superfamicom.org](https://wiki.superfamicom.org/sa-1-registers). Désaccord relevé : pour les protections d'I-RAM
(`$2229`, `$222A`), ares autorise l'écriture quand le bit vaut 1, le wiki dit l'inverse. Le jeu écrit `$FF` dans les
deux puis utilise l'I-RAM depuis les deux CPU, ce qui appuie l'interprétation d'ares.

## Zones de RAM identifiées

Les champs des combattants sont dans [gameplay.md](gameplay.md).

| Adresse | Rôle | Preuve |
|---|---|---|
| `$3000`-`$3014` (I-RAM) | Paramètres des commandes du SA-1 | routines de `$00:809A` |
| `$3020` | Boîte aux lettres S-CPU → SA-1 | chaque écriture suivie à l'exécution |
| `$3024`, `$3026` | Sprites : position d'écriture, fin de la trame précédente | `$00:80C4` |
| `$30B0`, `$30B2` | Drapeaux de combat ; pause à l'impact, en trames | `$0D:CF45`, `$0E:821C` |
| `$30BA`, `$30CA` | Rayons des deux combattants | `$2A:A36D` |
| `$3100`, `$3200` | Structures des deux combattants | `$0F:8004` |
| `$3300`-`$339F` | 10 objets de 16 octets : projectiles et effets | `$0F:B445` |
| `$33C0`-`$35DF` | Sprites prêts pour l'OAM (544 octets) | DMA de la NMI |
| `$3040` | Pointeur de la routine d'IRQ du SA-1 | `$00:94E5` |
| `$32`, `$36` (WRAM) | Mode de jeu ; mode utilisé par la NMI | `$00:92F5`, `$00:9430` |
| `$37` | Étape du combat | `$0E:836B` |
| `$62` | Générateur pseudo-aléatoire | `$00:9720` |
| `$6C`-`$72` | Manettes 1 et 2, puis nouveaux appuis | `$00:96B2` |
| `$74` | Compteur de trames | `$0D:D78D`, `$0F:A022` |
| `$8A`, `$8D`-`$BB` | Transferts demandés, et leurs paramètres | `$00:A21C` |
| `$C7`-`$CE` | Files de musique et d'effets sonores | `$00:DDC3` |
| `$DD` | Jeu de décors | `$0D:E158` |
| `$0100`-`$02FF` | Tampon des palettes | `$00:B2FC` |
| `$054E`, `$0550`, `$0552` | Décor, décor suivant, arène en vol | `$00:B667`, `$0D:EA57` |
| `$37`, `$38` | Étape du combat, trames restantes (voir [architecture.md](architecture.md#étapes-du-combat)) | `$0E:836B` |
| `$0500`, `$0502` | Combattant projeté, direction (bit 6 gauche, bit 7 haut) | `$01:8A0E` |
| `$0508`-`$0524` | Copies des registres d'affichage | `$00:9619` |
| `$0584` | Niveau d'un fondu de palette | `$0D:DF64` |
| `$0671`-`$067F` | Voix en cours : étape, reste, octets envoyés et dus, compteur | `$00:DA1D` |
| `$0570`-`$0575` | Caméra | `$00:BF6D` |
| `$1A02`, `$1B15`, `$1B28` | Type de partie, démonstration, avancement de l'histoire | observés dans chaque mode |
| `$1A04` | Sous-étape du mode, sélecteur de la plupart des tables en ligne | appels à `$00:953C` |
| `$1A55` | Pointeur de la routine d'IRQ du S-CPU (jamais déclenchée pendant les essais) | `$00:94C2` |
| `$7E:8000` | Zone de décompression | `$00:B2AB` |
| `$6010`, `$61F0`, `$63D0`, `$65B0` (BW-RAM) | Historique des manettes, 240 trames | `$0D:EDB2` |
| `$6791`, `$6917` (BW-RAM) | Tables HDMA des rayons | `$2A:A36D` |
| `$6C00` et suivantes (BW-RAM) | Images de combattants décompressées | commande 13 |

## Contenu de la ROM

`scripts/analyze.sh` calcule la place exacte de chaque donnée connue (`tools/gamedata/coverage.py`). Aucun octet n'est à
la fois du code suivi et une donnée extraite, alors que les deux analyses sont indépendantes.

| Contenu | Octets | Part |
|---|---:|---:|
| Graphismes | 1 684 055 | 53,5 % |
| Remplissage | 447 042 | 14,2 % |
| Son | 338 436 | 10,8 % |
| Sprites composés | 161 408 | 5,1 % |
| Code | 131 250 | 4,2 % |
| Rectangles de collision | 69 024 | 2,2 % |
| Tables | 65 423 | 2,1 % |
| Animations | 52 063 | 1,7 % |
| Cartes de tuiles | 38 576 | 1,2 % |
| Textes | 15 506 | 0,5 % |
| Palettes | 14 801 | 0,5 % |
| **Non identifié** | **128 068** | **4,1 %** |

Principales zones non identifiées :

| Adresse | Octets | Ce que l'on sait |
|---|---:|---|
| `$9F:8000` | 13 779 | jamais lue pendant les essais ; forte entropie, donc sans doute des données compressées |
| `$0A:C5C7` | 11 712 | à partir de `$0A:C7C7`, choix de l'ordinateur : 10 tables de 1 120 octets (`$2A:B291`) ; les 512 octets d'avant : 16 palettes du décor 12 (`$00:C1A8`) |
| `$06:D5DE`, `$02:BA40`, `$00:9B0F` | 12 525 | sprites composés des menus et de l'introduction |
| `$3D:8000`, `$3D:9D9B` | 10 159 | tables des coups et des techniques, décrites plus bas, de taille totale inconnue |
| `$01:8FD0`, `$89:C0F2` | 9 527 | jamais lues par un processeur pendant les essais ; les 56 premiers octets sont les 8 tables HDMA des bandes de vitesse (`$01:8E6D`) |
| `$06:BDC4` | 5 330 | texte du générique, non décodé |

## Tables de la ROM

| Adresse | Contenu | Index |
|---|---|---|
| `$00:9315`, `$00:944E` | code principal et routine de trame | mode `$32` / `$36` |
| `$00:BA4E` | arène en vol ou non | décor |
| `$00:82F6` | ombre ou non : un bit par image | personnage |
| `$00:98D6`, `$00:DCA8` | banque d'échantillons et bloc de partition | morceau |
| `$00:BBE0` | décors, 9 octets | décor |
| `$00:DB98` | voix | numéro |
| `$00:DC30` | blocs envoyés au processeur sonore | numéro |
| `$00:DD48` | sons d'un personnage, 9 octets | personnage |
| `$01:8304` | variante de palette des combattants | décor |
| `$01:848B`, `$01:849F` | graphismes et palette des objets d'un personnage | personnage |
| `$01:81C2` | réglages des combats de l'histoire, 8 octets | étape |
| `$01:88DE` | scripts d'animation | jeu d'animations, état |
| `$02:BDFA` | citation de victoire | gagnant, perdant |
| `$03:8140` | palettes des portraits, 2 × 16 couleurs | personnage |
| `$06:8386` | messages | numéro |
| `$08:8000`, `$09:8000` | ressources graphiques (11 octets), palettes (5 octets) | numéro |
| `$09:87D2`, `$09:87F0` | morceaux et ressource de chaque image | personnage, image |
| `$09:B258`, `$09:B26E` | sprites des objets ; ombres | genre, suite, image ; personnage, taille |
| `$0D:D68A` | reculs : durée, vitesses X et Y | réaction |
| `$0D:E11F`, `$0D:E175` | décor de départ, transitions | jeu de décors |
| `$0D:F2E6` | manipulations | numéro |
| `$0F:8075` | états des combattants | personnage, état |
| `$2A:9AA5` | 8 rectangles, 32 octets | image |
| `$2A:AE91` | actions de l'ordinateur | action, plus 256 en vol |
| `$3D:8000` | coups : borne de phase, 3 octets de réaction, dégât, étourdissement | personnage, état − `$90` |
| `$3D:9624` | projectiles : 3 octets de réaction, dégât, étourdissement | type, numéro |
| `$3D:9EEF` | techniques | personnage, puis sol, air ou vol |
