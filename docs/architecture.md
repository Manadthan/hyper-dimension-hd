# Architecture

Première partie : le jeu d'origine, tel que relevé dans la ROM. Seconde partie : ce dépôt.

## Rôle des deux processeurs

Le S-CPU fait tourner le jeu ; le SA-1 exécute ses commandes de calcul. Le SA-1 ne prend aucune décision : entre deux
commandes, il attend, soit environ 85 % de son temps sur les parties enregistrées.

| S-CPU (3,58 MHz) | SA-1 (10,74 MHz) |
|---|---|
| entrées, ordinateur, états, déplacements, dégâts | collisions entre rectangles |
| animations, choix des images, caméra | décompression des images de combattants |
| transferts vers la VRAM, palettes, son, menus | construction de la liste des sprites, fenêtres des rayons |

Ils communiquent par l'I-RAM (`$3000-$37FF`) : une case de commande `$3020`, des paramètres en `$3000-$3014`, et les
structures des combattants et des objets, que les deux lisent et modifient. Aucune interruption n'est échangée.

### Protocole

1. Le S-CPU attend `$3020 = 0`, écrit ses paramètres, puis le numéro de commande dans `$3020`.
2. Le SA-1, qui relit `$3020` en boucle (`$00:8083`), saute à la routine par la table `$00:809A`.
3. Il remet `$3020` à 0. Le S-CPU attend cette valeur avant la commande suivante, ou tout de suite s'il a besoin du
   résultat.

| Commande | Routine | Rôle | Durée moyenne / max |
|---|---|---|---|
| 0, 1, 6, 8 | `$00:80BF`, `$80BA`, `$8865`, `$8AFE` | attente ; les autres ne sont jamais envoyées | — |
| 2 | `$00:80C4` | masque les sprites inutilisés | 16 µs / 0,3 ms |
| 3 | `$00:80E8` | sprites des 10 objets et des 2 combattants | 1,7 ms / 3,8 ms |
| 4 | `$00:85B1` | matrice de rotation et d'échelle | 0,06 ms / 0,06 ms |
| 5 | `$00:80E1` | une image composite | 0,5 ms / 1,8 ms |
| 7 | `$00:8A68` | décompression LZSS | jamais envoyée |
| 9 | `$00:8B03` | jusqu'à quatre images agrandies ou réduites, en BW-RAM ; les images sources ne sont plus dans la ROM | jamais envoyée |
| 10 | `$00:8DCC` | rectangles, contacts, coups et gardes | 1,0 ms / 1,9 ms |
| 11, 12 | `$00:8E01`, `$00:8758` | décompression par répétition ; matrice pour un angle | jamais envoyées |
| 13 | `$00:8E5A` | décompression LZ16 d'une image de combattant | 4,4 ms / 6,1 ms |
| 14 | `$2A:A36D` | tables HDMA des deux rayons | 0,9 ms / 4,2 ms |
| 15 | `$00:8EFB` | image composite coupée en haut | 0,4 ms / 1,6 ms |

Une trame dure 16,6 ms. « Jamais envoyée » : ni pendant les essais, ni dans le code connu du S-CPU.

### Une trame de combat

La NMI fait presque tout le travail ; le code principal ne fait qu'attendre en tirant des nombres au hasard (`$00:9720`).
Ordre relevé dans `$00:9342`, `$0E:821C` et `$0F:8004` :

```
NMI          transferts vers la VRAM et la palette, sprites de la trame précédente, défilement, manettes
$0E:821C     1. étape $37 ($0E:836B) ; en combat (étape 4) :
                rayons (commande 14), caméra, déplacements avec gravité, animation du décor
             2. envoi au processeur sonore (80 octets au plus)
             3. manettes ou ordinateur, historique
             4. recherche d'un K.O., conditions de chaque combattant, techniques demandées
             5. collisions (commande 10) : le S-CPU attend le résultat
             6. pour chaque combattant : script d'animation, coup bloqué, coup reçu, jauge d'étourdissement, état
             7. si l'image a changé : décompression (commande 13), transfert à la trame suivante
             8. projectiles et effets
             9. sprites (commande 3), barre de ki et jauge de recharge
fin de NMI   sprites inutilisés masqués (commande 2), files de musique et d'effets
```

Le combattant 1 passe toujours avant le combattant 2. Le moteur reconstruit devra conserver cet ordre.

### Étapes du combat

`$37` donne l'étape en cours, par la table `$0E:8387` ; `$38` compte les trames restantes. (C ; toutes jouées, sauf 24, 30 et 33)

| Étapes | Rôle |
|---|---|
| 0, 1, 2, 3 | décor de départ décompressé ; envoyé par morceaux de `$0800` octets, un par trame ; couleurs à zéro ; apparition en 17 trames |
| 4 | combat |
| 5, 6, 7, 8 | sortie par le côté : le combattant projeté quitte l'image, le nouveau décor est chargé puis envoyé pendant qu'il vole |
| 9, 10, 11 | le rideau s'ouvre de 24 points par trame, le combattant arrive |
| 12, 13, 14, 15, 16 | la même chose par le haut ou par le bas, sans rideau |
| 17 à 21 | assombrissement puis retour, combat arrêté |
| 22, 23, 24 | décor blanc pendant 16 trames ; fin d'un rayon |
| 28 à 36 | assombrissements et éclairs pendant que les combattants continuent |

## Modules du dépôt

```
tools/snes              image ROM, bus, registres, compression, tuiles, PNG, BRR  (aucune dépendance interne)
tools/disassembler      opcodes, traceur à deux CPU, SPC700, annotations, listing -> snes
tools/verification      réassemblage et comparaison binaire                       -> disassembler, snes
tools/gamedata          tables du jeu : coups, images, animations, objets, décors, écrans, textes, son, et place de
                        chaque donnée dans la ROM (coverage)                      -> disassembler, snes
tools/rom_analyzer      ligne de commande et rapports                             -> tous les précédents
tools/tracing           scénarios, traces, comparaison de l'analyse et des ressources avec le jeu en marche
                                                                                  -> tous les précédents
tools/animation_editor  visionneuse des ressources et des dessins HD               (aucune dépendance interne)
tools/sprite_converter  dessins HD : guides, contrôle, paquet, aperçu              -> animation_editor, rom_analyzer
tools/asset_extractor   écrit les ressources dans assets/classic   -> snes, disassembler, gamedata, rom_analyzer, animation_editor
tools/decompiler        ébauche une fonction C à partir d'une routine ; relue et réécrite à la main ensuite
                                                                                  -> disassembler, rom_analyzer, snes
decomp/memory         mémoires du jeu et accès, bus SA-1, noms des variables  (C11, aucune dépendance)
decomp/{main_cpu,sa1_cpu,interrupts,graphics,audio,data}   routines reconstruites -> decomp/memory et entre elles
decomp/audio/{driver,tracks,channels}.c    pilote du processeur sonore, bibliothèque à part (aucune dépendance)
tools/verification    hd_check : console de contrôle, registre et comparaison   -> decomp ; jamais l'inverse
                      spc_check : interpréteur du SPC700, comparaison du pilote    -> decomp/audio
decomp/annotations.json   entrées, tables et noms justifiés un par un
```

Les dépendances vont dans un seul sens. Les outils Python n'utilisent que la bibliothèque standard ; `pytest` ne sert
qu'aux tests. `tools/snes`, `tools/verification`, `tools/gamedata` et `tools/tracing` s'ajoutent à l'arborescence du
cahier des charges.

Le programme `hd_trace` est à part : il est construit avec le cœur de Mesen 2 (GPLv3), téléchargé et corrigé par
`scripts/bootstrap_tracer.sh`. Il n'est ni livré, ni lié au reste du projet. Le binaire obtenu relève de la GPLv3.

### Code reconstruit et matériel

Le code C garde les adresses et la disposition mémoire d'origine : `hd_r8(m, PLAYER_1 + FT_STATE)` lit `$3140`. C'est ce
qui permet de comparer toute la mémoire octet par octet. Il ne connaît du matériel que trois fonctions, dans
`hd_hardware` (`decomp/memory/machine.h`) : écrire un registre, en lire un, et faire exécuter une commande au SA-1.

Limites de la console de `hd_check` : pas de durées, la commande du SA-1 est exécutée jusqu'au bout avant de rendre la main,
une interruption n'en coupe jamais une autre, le SPC700 se réduit à ses accusés de réception. Elle ne joue pas le jeu ; elle
sert à comparer. Voir [decompilation.md](decompilation.md).

Le pilote sonore a sa propre mémoire (64 Kio) et son propre matériel (`hd_apu_hardware`, `decomp/audio/apu.h`) : lire ou écrire un des registres `$F0-$FF`.
Les deux programmes ne se parlent que par les quatre ports, comme sur la console.

### Modes et interruption d'image

`game_boot` lance le mode 5. `mode_start` prépare un mode, puis l'original attend dans une boucle sans fin ; tout le reste se passe dans
`frame_interrupt`, qui envoie à l'écran ce que la trame précédente a préparé, lit les manettes, appelle la routine de trame du mode, puis
finit les sprites et le son. Pour changer de mode, l'original vide la pile et repart de `mode_start` au milieu de l'interruption. En C, une routine de
trame rend le numéro du mode à lancer, ou `NO_MODE`, et c'est `frame_interrupt` qui le lance.

## Modules réservés

`mods/characters` contient les [transformations](transformations.md). Les autres dossiers de `mods/`, ceux de `engine/` autres que `core`, `characters`, `graphics/classic`, `graphics/hd` et `audio`, et les autres dossiers de
`tools/` sont vides à dessein.

Règle : `engine/` ne connaît ni Android ni les outils ([engine.md](engine.md)) ; `platform/` dépend de `engine/`, jamais l'inverse ([desktop.md](desktop.md)) ; le mode HD lit les états du moteur Classic sans les modifier ([hd_mode.md](hd_mode.md)), sauf les transformations, entre deux trames et seulement s'il y en a ([transformations.md](transformations.md)), et le mode Classic ne dépend pas de lui.

## Tests

| Dossier | Contrôle |
|---|---|
| `tests/cpu` | 256 opcodes × M/X contre asar et ca65 ; bus Python contre bus C ; lecture et comparaison des traces |
| `tests/sa1` | Traceur sur programmes fabriqués et sur 4 programmes SA-1 libres ; formats de compression |
| `tests/gameplay` | Code reconstruit sur des mémoires fabriquées (`decomp_unit.c`, sans la ROM), cœur du moteur (`engine_unit.c`) ; contrôles des règles de combat, sur données fabriquées : ils acceptent le bon cas et voient l'écart |
| `tests/audio` | Pilote sonore sur une mémoire fabriquée (`driver_unit.c`) ; générateur de son sur échantillons fabriqués (`dsp_unit.c`) |
| `tests/graphics` | Formats (tuiles, PNG, sprites, animations, BRR, SPC700) sur données fabriquées ; rendu du moteur sur images fabriquées (`ppu_unit.c`, et `canvas_unit.c` pour le mode HD) ; outils de dessin HD ; contenu extrait de la vraie ROM |
| `tests/platform` | Version de bureau sans écran : rythme, manettes virtuelles, réglages (`desktop_unit.c`) |
| `tests/regression` | Vraie ROM (ignorés sans elle) : faits établis, exécution confrontée à l'analyse ; ressources confrontées à la mémoire, à l'image et au son du jeu ; code C comparé à l'original ; images, rythme et son du moteur comparés à Mesen ; mode HD comparé au mode Classic ; programme de bureau entier ; absence de ROM dans Git |
